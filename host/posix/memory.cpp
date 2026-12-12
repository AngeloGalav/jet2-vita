// The game's memory and the program's start, on the systems that are not Windows (there: lowmem.cpp and p32.cpp).
//
// The game's 32-bit pointers are offsets from two bases (p32.h): the arena and the program's image. The arena is
// 2 GB of address space reserved when the program starts, wherever the system puts it. Everything the game may be
// handed is allocated in it: its VirtualAlloc, its heap (crt.cpp's malloc), its threads' stacks (kernel.cpp) and the
// stack its main runs on.
#include <windows.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#include "host.h"
#include "p32.h"
#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#endif

// src/JSRF/Files/WideFiles.cpp: frees what the data-file loaders built from the block [block, block + size)
void WideBlockFreed(void * block, size_t size);

extern "C" {
char * p32_arena;
char * p32_image;
uint64_t p32_image_bytes;
void KernelCritical(int change);   // kernel.cpp
// the C library's own heap: the program's malloc and free are crt.cpp's (build.py links with --wrap)
void * __real_malloc(size_t bytes);
void * __real_calloc(size_t count, size_t bytes);
void __real_free(void * block);
}

namespace {

// ---- the arena's pages -----------------------------------------------------------------------------------------------
//
// The arena is handed out in runs of 64 KB pieces, as Windows hands out address space. The first piece is never
// used: an offset below 64 KB is a number, not a pointer (p32.h).

const size_t PIECE = 0x10000;
#ifdef JET_WIDE
// The build with native pointers (build.py's own, JET_WIDE): no arena. Each run of pieces is a mapping of its own, wherever the
// system puts it (above 4 GB, from the top of the address space down). Which pieces are the game's is two bitmaps
// over the 47 bits of address (mapped when first used): one bit a piece that is taken, one at each run's first.
const uint64_t PIECES = 1ull << (47 - 16);
uint8_t * s_taken;   // PIECES bits
uint8_t * s_first;   // PIECES bits
uint32_t s_from = 1;
pthread_mutex_t s_pagesLock = PTHREAD_MUTEX_INITIALIZER;

bool Bit(const uint8_t * map, uint64_t piece) { return map && piece < PIECES && (__atomic_load_n(&map[piece >> 3], __ATOMIC_RELAXED) >> (piece & 7) & 1); }
void SetBits(uint8_t * map, uint64_t piece, uint64_t count, bool on) {
	for (uint64_t i = piece; i < piece + count; i++) {
		if (on) __atomic_fetch_or(&map[i >> 3], (uint8_t)(1u << (i & 7)), __ATOMIC_RELAXED);
		else __atomic_fetch_and(&map[i >> 3], (uint8_t)~(1u << (i & 7)), __ATOMIC_RELAXED);
	}
}
#else
const uint32_t PIECES = (uint32_t)(P32_ARENA_BYTES / PIECE);
uint32_t s_run[PIECES];     // at a run's first piece, its length in pieces
uint8_t s_taken[PIECES];
uint32_t s_from = 1;        // where the search starts
pthread_mutex_t s_pagesLock = PTHREAD_MUTEX_INITIALIZER;
#endif

struct Locked {
	pthread_mutex_t * lock;
	explicit Locked(pthread_mutex_t * l) : lock(l) {
		KernelCritical(1);
		pthread_mutex_lock(lock);
	}
	~Locked() {
		pthread_mutex_unlock(lock);
		KernelCritical(-1);
	}
};

#ifdef JET_WIDE
void Reserve() {
	if (s_first) return;
	const size_t BYTES = (size_t)PIECES / 8;
	void * taken = mmap(nullptr, BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	void * first = mmap(nullptr, BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	if (taken == MAP_FAILED || first == MAP_FAILED) {
		fprintf(stderr, "no room for the maps of the game's memory (%d)\n", errno);
		_exit(3);
	}
	s_taken = (uint8_t *)taken;
	__atomic_store_n(&s_first, (uint8_t *)first, __ATOMIC_RELEASE);
}

bool InArena(const void * address) { return Bit(s_taken, (uint64_t)(uintptr_t)address >> 16); }
extern "C" bool HostOwns(const void * address) { return InArena(address); }

// the bytes of the run that starts at base, 0 when none does
size_t RunBytes(const void * base) {
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	if ((uintptr_t)base & (PIECE - 1) || !Bit(s_first, piece)) return 0;
	uint64_t end = piece + 1;
	while (Bit(s_taken, end) && !Bit(s_first, end)) end++;
	return (size_t)(end - piece) * PIECE;
}

// The lowest and the highest address handed out (logged when either goes further, by more than a megabyte)
// Said by NoteSay, outside the heap's lock: the heap takes pages with it held (HeapTake), and the first line logged opens
// the log, which prunes the old ones and allocates: the heap's lock was waited for by the thread that held it, and the
// game stopped as it started, now and then (whenever the heap first grew before the log was open).
static char s_notes[2][96];
static volatile int s_noted;
void Note(void * p, size_t bytes) {
	static volatile unsigned long long lowest = ~0ull, highest = 0;
	unsigned long long a = (unsigned long long)(uintptr_t)p;
	bool low = a + (1ull << 20) < lowest, high = a + bytes > highest + (1ull << 20);
	if (low) lowest = a;
	if (high) highest = a + bytes;
	if (low) snprintf(s_notes[0], sizeof s_notes[0], "wide: lowest address handed out 0x%llx (%llu bytes)", a, (unsigned long long)bytes);
	if (high) snprintf(s_notes[1], sizeof s_notes[1], "wide: highest address handed out 0x%llx (%llu bytes)", a + bytes, (unsigned long long)bytes);
	if (low || high) s_noted = 1;
}

static void NoteSay() {
	if (!s_noted) return;
	s_noted = 0;
	for (char * line : s_notes)
		if (line[0]) {
			char said[96];
			memcpy(said, line, sizeof said);
			line[0] = 0;
			HostLog("%s", said);
		}
}

void * TakePages(size_t bytes) {
	size_t size = (bytes + PIECE - 1) & ~(PIECE - 1);
	if (!size || size > ((size_t)1 << 40)) return nullptr;
	char * base;
	{
	Locked locked(&s_pagesLock);
	Reserve();
	char * raw = (char *)mmap(nullptr, size + PIECE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	if (raw == MAP_FAILED) return nullptr;
	base = (char *)(((uintptr_t)raw + PIECE - 1) & ~(uintptr_t)(PIECE - 1));
	if (base > raw) munmap(raw, (size_t)(base - raw));
	if (base + size < raw + size + PIECE) munmap(base + size, (size_t)(raw + size + PIECE - (base + size)));
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	SetBits(s_taken, piece, size / PIECE, true);
	SetBits(s_first, piece, 1, true);
	}
	Note(base, size);   // (said outside the locks: logging may allocate)
	return base;
}
#else
void Reserve() {
	if (p32_arena) return;
	void * arena = mmap(nullptr, P32_ARENA_BYTES, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	if (arena == MAP_FAILED) {
		fprintf(stderr, "no room for the game's 2 GB of address space (%d)\n", errno);
		_exit(3);
	}
	p32_arena = (char *)arena;
}

bool InArena(const void * address) { return (const char *)address >= p32_arena && (const char *)address < p32_arena + P32_ARENA_BYTES; }

size_t RunBytes(const void * base) { return InArena(base) ? (size_t)s_run[((const char *)base - p32_arena) / PIECE] * PIECE : 0; }

void * TakePages(size_t bytes) {
	uint32_t count = (uint32_t)((bytes + PIECE - 1) / PIECE);
	if (!count || count >= PIECES) return nullptr;
	Locked locked(&s_pagesLock);
	Reserve();
	for (int pass = 0; pass < 2; pass++) {
		uint32_t free = 0;
		for (uint32_t i = pass ? 1 : s_from; i < PIECES; i++) {
			free = s_taken[i] ? 0 : free + 1;
			if (free < count) continue;
			uint32_t first = i + 1 - count;
			memset(s_taken + first, 1, count);
			s_run[first] = count;
			s_from = i + 1 < PIECES ? i + 1 : 1;
			char * base = p32_arena + (size_t)first * PIECE;
			if (mprotect(base, (size_t)count * PIECE, PROT_READ | PROT_WRITE)) {
				memset(s_taken + first, 0, count);
				s_run[first] = 0;
				return nullptr;
			}
			return base;
		}
	}
	return nullptr;
}

#endif

// The pages go back to the system, and are zeros when the address space is handed out again.
#ifdef JET_WIDE
bool GivePages(void * base) {
	Locked locked(&s_pagesLock);
	size_t bytes = RunBytes(base);
	if (!bytes) return false;
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	SetBits(s_first, piece, 1, false);
	SetBits(s_taken, piece, bytes / PIECE, false);
	munmap(base, bytes);
	return true;
}
#else
bool GivePages(void * base) {
	Locked locked(&s_pagesLock);
	size_t first = ((char *)base - p32_arena) / PIECE;
	if (!InArena(base) || ((char *)base - p32_arena) % PIECE || !s_run[first]) return false;
	uint32_t count = s_run[first];
	mmap(base, (size_t)count * PIECE, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0);
	memset(s_taken + first, 0, count);
	s_run[first] = 0;
	if (first < s_from) s_from = (uint32_t)first;
	return true;
}
#endif

// ---- the arena's heap --------------------------------------------------------------------------------------------------
//
// The small blocks of the game's malloc (crt.cpp). Blocks lie end to end in chunks of the arena's pages, each with
// its size and the size of the one before it in front, so a freed block joins its free neighbours; the free ones
// are in lists by size, 8 lists to each power of two, and a block is taken from the first list whose every block is
// large enough.

struct Block {
	size_t size;     // with this header; the lowest bit set when it is free
	size_t before;   // the size of the block before it in the chunk, 0 for the first
};
struct FreeBlock : Block {
	FreeBlock * next, * back;
};
const size_t FREE = 1, HEADER = sizeof(Block), SMALLEST = 32, CHUNK = 4u << 20;
const int LISTS = 256;
FreeBlock * s_lists[LISTS];
uint64_t s_listed[LISTS / 64];
pthread_mutex_t s_heapLock = PTHREAD_MUTEX_INITIALIZER;

int ListOf(size_t size) {
	int power = 63 - __builtin_clzll(size);
	return (power - 5) * 8 + (int)((size >> (power - 3)) & 7);
}

Block * After(Block * block) { return (Block *)((char *)block + (block->size & ~FREE)); }

void Insert(Block * block) {
	FreeBlock * free = (FreeBlock *)block;
	int list = ListOf(block->size);
	block->size |= FREE;
	free->back = nullptr;
	free->next = s_lists[list];
	if (free->next) free->next->back = free;
	s_lists[list] = free;
	s_listed[list / 64] |= 1ull << (list % 64);
}

void Remove(Block * block) {
	FreeBlock * free = (FreeBlock *)block;
	int list = ListOf(block->size & ~FREE);
	if (free->back) free->back->next = free->next;
	else s_lists[list] = free->next;
	if (free->next) free->next->back = free->back;
	if (!s_lists[list]) s_listed[list / 64] &= ~(1ull << (list % 64));
	block->size &= ~FREE;
}

static void * HeapTakeLocked(size_t bytes);
void * HeapTake(size_t bytes) {
	void * taken = HeapTakeLocked(bytes);
	NoteSay();   // (the heap's lock let go)
	return taken;
}

static void * HeapTakeLocked(size_t bytes) {
	if (bytes > 0x7FF00000) return nullptr;
	size_t size = (bytes + HEADER + 15) & ~(size_t)15;
	if (size < SMALLEST) size = SMALLEST;
	// the first list all of whose blocks are size or more
	int power = 63 - __builtin_clzll(size);
	int from = ListOf(size + ((size_t)1 << (power - 3)) - 1);
	Locked locked(&s_heapLock);
	Block * found = nullptr;
	for (int word = from / 64; word < LISTS / 64 && !found; word++) {
		uint64_t bits = s_listed[word];
		if (word == from / 64) bits &= ~0ull << (from % 64);
		if (bits) found = s_lists[word * 64 + __builtin_ctzll(bits)];
	}
	if (found) {
		Remove(found);
	} else {
		// another chunk: one free block, which is large enough whatever list it would be on, and a block of no size
		// after it that ends the chunk
		size_t chunk = size + 2 * HEADER + SMALLEST > CHUNK ? (size + 2 * HEADER + SMALLEST + PIECE - 1) & ~(PIECE - 1) : CHUNK;
		found = (Block *)TakePages(chunk);
		if (!found) return nullptr;
		found->size = chunk - HEADER;
		found->before = 0;
		Block * end = After(found);
		end->size = 0;
		end->before = found->size;
	}
	size_t rest = found->size - size;
	if (rest >= SMALLEST) {
		found->size = size;
		Block * split = After(found);
		split->size = rest;
		split->before = size;
		After(split)->before = rest;
		Insert(split);
	}
	memset(found + 1, 0, found->size - HEADER);
	return found + 1;
}

void HeapGive(void * memory) {
	Block * block = (Block *)memory - 1;
	Locked locked(&s_heapLock);
	Block * after = After(block);
	if (after->size & FREE) {
		Remove(after);
		block->size += after->size;
	}
	if (block->before) {
		Block * before = (Block *)((char *)block - block->before);
		if (before->size & FREE) {
			Remove(before);
			before->size += block->size;
			block = before;
		}
	}
	after = After(block);
	after->before = block->size;
	// a chunk made for one large block goes back whole
	if (!block->before && !after->size && block->size + HEADER > CHUNK) {
		GivePages(block);
		return;
	}
	Insert(block);
}

void * const ARENA_HEAP = (void *)2;

}  // namespace

extern "C" {

// ---- what lowmem.cpp is to the Windows build -------------------------------------------------------------------------

void HostHoldLow() {}
void HostLowThread(LPTHREAD_START_ROUTINE *, void **) {}   // a thread's stack is the arena's from the start (kernel.cpp)

// VirtualAlloc in the arena. Memory whose writes the system keeps track of is not to be had here: the caller looks
// at the memory itself (watch.cpp).
void * HostLowAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect) {
	if (type & MEM_WRITE_WATCH) return nullptr;
	if (address) return address;   // a commit inside what was reserved, which is memory already
	return TakePages(bytes);
}

void * HostLowHeapAlloc(SIZE_T bytes, void ** heap) {
	*heap = ARENA_HEAP;
	return HeapTake(bytes);
}

// ---- the kernel's memory functions (posix/windows.h) -------------------------------------------------------------------

void * KernelVirtualAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect) { return HostLowAlloc(address, bytes, type, protect); }

BOOL KernelVirtualFree(void * address, SIZE_T bytes, DWORD type) {
	if (type & MEM_RELEASE) {
		if (size_t run = RunBytes(address)) WideBlockFreed(address, run);
		return GivePages(address);
	}
	if (!InArena(address)) return FALSE;
	// decommitted: zeros when it is next used
	char * from = (char *)((uintptr_t)address & ~(uintptr_t)4095);
	size_t length = ((char *)address + bytes - from + 4095) & ~(size_t)4095;
	return mmap(from, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) != MAP_FAILED;
}

BOOL VirtualProtect(void * address, SIZE_T bytes, DWORD protect, DWORD * old) {
	if (old) *old = PAGE_READWRITE;
	int access = protect == PAGE_NOACCESS ? PROT_NONE : protect == PAGE_READONLY ? PROT_READ : PROT_READ | PROT_WRITE;
	char * from = (char *)((uintptr_t)address & ~(uintptr_t)4095);
	size_t length = ((char *)address + bytes - from + 4095) & ~(size_t)4095;
	return mprotect(from, length, access) == 0;
}

static bool Mapped(const void * address) {
#ifdef JET_WIDE
	if (InArena(address)) return true;
#else
	if (InArena(address)) return s_taken[((const char *)address - p32_arena) / PIECE] != 0;
#endif
	void * page = (void *)((uintptr_t)address & ~(uintptr_t)4095);
#ifdef __APPLE__
	char in;
#else
	unsigned char in;
#endif
	return mincore(page, 4096, &in) == 0;
}

SIZE_T VirtualQuery(const void * address, MEMORY_BASIC_INFORMATION * information, SIZE_T size) {
	memset(information, 0, sizeof *information);
	information->BaseAddress = (void *)((uintptr_t)address & ~(uintptr_t)4095);
	information->RegionSize = 4096;
	information->State = Mapped(address) ? MEM_COMMIT : MEM_FREE;
	information->Protect = PAGE_READWRITE;
	return sizeof *information;
}

BOOL IsBadReadPtr(const void * address, UINT_PTR bytes) {
	for (uintptr_t page = (uintptr_t)address & ~(uintptr_t)4095; page < (uintptr_t)address + bytes; page += 4096)
		if (!Mapped((void *)page)) return TRUE;
	return FALSE;
}

UINT GetWriteWatch(DWORD, void *, SIZE_T, void **, ULONG_PTR *, ULONG *) { return 1; }

// A heap is the arena's (HostLowHeapAlloc's blocks) or the C library's own, for what is the host's alone.
HANDLE GetProcessHeap(void) { return (HANDLE)1; }
void * KernelHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
	if (heap == ARENA_HEAP) return HeapTake(bytes);
	return __real_calloc(1, bytes ? bytes : 1);
}
BOOL KernelHeapFree(HANDLE heap, DWORD, void * block) {
	if (!block) return TRUE;
	if (heap == ARENA_HEAP) HeapGive(block);
	else __real_free(block);
	return TRUE;
}
BOOL HeapDestroy(HANDLE) { return TRUE; }

void GetSystemInfo(SYSTEM_INFO * information) {
	memset(information, 0, sizeof *information);
	information->dwPageSize = (DWORD)sysconf(_SC_PAGESIZE);
	information->dwNumberOfProcessors = (DWORD)sysconf(_SC_NPROCESSORS_ONLN);
	information->dwAllocationGranularity = (DWORD)PIECE;
}

// ---- the 32-bit pointers' runtime (p32.h; p32.cpp on Windows) --------------------------------------------------------

static void Trace(const char * what) {
#if defined(__GLIBC__) || defined(__APPLE__)
	void * frames[12];
	int got = backtrace(frames, 12);
	// as the program's symbols have them: the image is loaded elsewhere each run
	for (int i = 1; i < got; i++) HostLog("p32:   from %p (%s)", (void *)((char *)frames[i] - p32_image), what);
#endif
}

// A pointer the game put in 32 bits that is in neither the arena nor the image: something it was handed that the
// host allocated elsewhere. The first of each are logged; the low 32 bits go on, which are wrong.
uint32_t p32_bad(void * pointer) {
	static volatile LONG count;
	if (InterlockedIncrement(&count) <= 32) {
		HostLog("p32: %p is outside the arena and the image", pointer);
		Trace("image offset");
	}
	return (uint32_t)(uintptr_t)pointer;
}

// A 64-bit integer cast to a pointer (p32pass calls this for each such cast it cannot see the source of). A number
// from 64 KB to 4 GB that is the address of nothing is 32 bits of the game's that were widened as a number: it is
// decoded.
void * p32_wide(uint64_t value) {
	if (value - 0x10000 >= 0xFFFF0000ull) return (void *)value;
	if ((char *)value >= p32_image && (char *)value < p32_image + p32_image_bytes) return (void *)value;
	if (InArena((void *)value)) return (void *)value;
	static volatile LONG count;
	if (InterlockedIncrement(&count) <= 64) {
		HostLog("p32: the number %08x was cast to a pointer", (unsigned)value);
		Trace("image offset");
	}
	return P32Decode((uint32_t)value);
}

}

// The records of the static tables' 32-bit pointers (p32pass's p32.fixups of every unit) and the game's static
// constructors (its p32.constructors), each a section the linker gives the bounds of.
#ifdef __APPLE__
extern const void * const s_fixupsFirst[] __asm("section$start$__DATA$__p32fix");
extern const void * const s_fixupsLast[] __asm("section$end$__DATA$__p32fix");
extern void (* const s_constructorsFirst[])() __asm("section$start$__DATA$__p32init");
extern void (* const s_constructorsLast[])() __asm("section$end$__DATA$__p32init");
extern "C" const char s_imageFirst __asm("__mh_execute_header");
#else
extern "C" {
#ifndef JET_WIDE
extern const void * const __start_p32fix[], * const __stop_p32fix[];
extern void (* const __start_p32init[])(), (* const __stop_p32init[])();
#endif
extern const char __executable_start, _end;
}
#ifndef JET_WIDE
#define s_fixupsFirst __start_p32fix
#define s_fixupsLast __stop_p32fix
#define s_constructorsFirst __start_p32init
#define s_constructorsLast __stop_p32init
#endif
#endif

// Before any constructor of the program's: the bases are set and the tables' pointers filled in, so the host's own
// constructors can allocate and the game's code can run.
__attribute__((constructor(101))) static void Bases() {
	{
		Locked locked(&s_pagesLock);
		Reserve();
	}
#ifdef JET_WIDE
#ifdef __APPLE__
	p32_image = (char *)&s_imageFirst;   // (for the crash log's offsets)
	p32_image_bytes = 0x7FFF0000;
#else
	p32_image = (char *)&__executable_start;   // (for the crash log's offsets)
	p32_image_bytes = (uint64_t)(&_end - &__executable_start);
#endif
	return;
#endif
#ifdef __APPLE__
	p32_image = (char *)&s_imageFirst;
	p32_image_bytes = 0x7FFF0000;   // the image's segments follow its header
#else
	p32_image = (char *)&__executable_start;
	p32_image_bytes = (uint64_t)(&_end - &__executable_start);
#endif
#ifndef JET_WIDE
	for (const void * const * at = s_fixupsFirst; at + 1 < s_fixupsLast; at += 2) *(uint32_t *)at[0] = P32Encode(at[1]);
#endif
}

int game_main();   // the game's main (x64/include/posix.h)

// HostCallOnStack(top, routine, parameter, result): runs routine(parameter) on the stack ending at top and stores
// what it returns.
extern "C" void HostCallOnStack(void * top, DWORD (* routine)(void *), void * parameter, DWORD * result);
#if defined(__x86_64__)
__asm__(R"(
	.text
	.globl HostCallOnStack
HostCallOnStack:
	pushq %rbp
	pushq %rbx
	movq %rsp, %rbp
	movq %rcx, %rbx
	movq %rdi, %rsp
	andq $-16, %rsp
	movq %rdx, %rdi
	callq *%rsi
	movl %eax, (%rbx)
	movq %rbp, %rsp
	popq %rbx
	popq %rbp
	retq
)");
#elif defined(__aarch64__)
__asm__(R"(
	.text
	.globl HostCallOnStack
	.globl _HostCallOnStack
HostCallOnStack:
_HostCallOnStack:
	stp x29, x30, [sp, #-32]!
	str x19, [sp, #16]
	mov x29, sp
	mov x19, x3
	and x9, x0, #-16
	mov sp, x9
	mov x0, x2
	blr x1
	str w0, [x19]
	mov sp, x29
	ldr x19, [sp, #16]
	ldp x29, x30, [sp], #32
	ret
)");
#endif

#ifdef JET_WIDE
// The game's constructors are the program's own (no section of them), run before main; main runs the game on the
// thread's own stack
int main() { return game_main(); }
#else
static DWORD Game(void *) {
	for (void (* const * constructor)() = s_constructorsFirst; constructor < s_constructorsLast; constructor++) (*constructor)();
	return (DWORD)game_main();
}

// The game's constructors and its main run on a stack in the arena: the game keeps pointers to what is on its stack.
int main() {
	const size_t STACK_BYTES = 1 << 20;
	char * stack = (char *)TakePages(STACK_BYTES);
	if (!stack) return 3;
	DWORD result = 0;
	HostCallOnStack(stack + STACK_BYTES - 64, Game, nullptr, &result);
	return (int)result;
}
#endif
