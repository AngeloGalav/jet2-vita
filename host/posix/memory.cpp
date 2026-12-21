// The game's memory and the program's start, on the systems that are not Windows (there: lowmem.cpp).
//
// Everything the game may be handed is allocated here, so that it can be told from the libraries' memory (HostOwns):
// its VirtualAlloc, its heap (crt.cpp's malloc) and its threads' stacks (kernel.cpp). "The arena" below is all of it.
#include <windows.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#include <deque>
#include <vector>
#include "host.h"
#include "p32.h"
#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#endif

// src/JSRF/Files/WideFiles.cpp: frees what the data-file loaders built from the block [block, block + size)
void WideBlockFreed(void * block, size_t size);
void HostStateWriting(void * at, size_t bytes);   // rollback.cpp

extern "C" {
char * g_image;   // where the program is loaded (log.cpp)
void KernelCritical(int change);   // kernel.cpp
// the C library's own heap: the program's malloc and free are crt.cpp's (build.py links with --wrap)
void * __real_malloc(size_t bytes);
void * __real_calloc(size_t count, size_t bytes);
void __real_free(void * block);
}

namespace {

// ---- the arena's pages -----------------------------------------------------------------------------------------------
//
// Memory is handed out in runs of 64 KB pieces, as Windows hands out address space.

const size_t PIECE = 0x10000;
// Each run of pieces is a mapping of its own, wherever the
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

// The runs there are, for host/rollback.cpp, which saves them all (kept with the pages' lock held)
struct Run { char * base; size_t bytes; };
const int RUNS = 1 << 16;
Run s_runs[RUNS];
int s_runCount;
void RunTaken(char * base, size_t bytes) {
	if (s_runCount < RUNS) s_runs[s_runCount++] = { base, bytes };
}
void RunGiven(char * base) {
	for (int i = 0; i < s_runCount; i++)
		if (s_runs[i].base == base) { s_runs[i] = s_runs[--s_runCount]; return; }
}
// The game's pointers are to be the same in every play of the same ticks, so the addresses of its runs are: a run
// given back is kept (mapped, zeros) in s_parked, and the next run of its size is that one; a run that the system
// was asked for is noted in s_fresh, and after the game is put back those are the ones taken, in the order they were
// (s_pool), before the system is asked again.
struct Runs {
	Run runs[4096];
	int count;
	void Add(Run run) { if (count < 4096) runs[count++] = run; }
	char * Take(size_t bytes) {
		for (int i = 0; i < count; i++)
			if (runs[i].bytes == bytes) {
				char * base = runs[i].base;
				for (int k = i; k + 1 < count; k++) runs[k] = runs[k + 1];
				count--;
				return base;
			}
		return nullptr;
	}
};
Runs s_parked, s_parkedSaved, s_fresh, s_pool;

void * TakePages(size_t bytes) {
	size_t size = (bytes + PIECE - 1) & ~(PIECE - 1);
	if (!size || size > ((size_t)1 << 40)) return nullptr;
	char * base;
	{
	Locked locked(&s_pagesLock);
	Reserve();
	base = nullptr;
	base = s_parked.Take(size);
	if (!base && (base = s_pool.Take(size))) s_fresh.Add({ base, size });
	if (!base) {
	char * raw = (char *)mmap(nullptr, size + PIECE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	if (raw == MAP_FAILED) return nullptr;
	base = (char *)(((uintptr_t)raw + PIECE - 1) & ~(uintptr_t)(PIECE - 1));
	if (base > raw) munmap(raw, (size_t)(base - raw));
	if (base + size < raw + size + PIECE) munmap(base + size, (size_t)(raw + size + PIECE - (base + size)));
	s_fresh.Add({ base, size });
	}
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	SetBits(s_taken, piece, size / PIECE, true);
	SetBits(s_first, piece, 1, true);
	RunTaken(base, size);
	}
	Note(base, size);   // (said outside the locks: logging may allocate)
	return base;
}

// The pages go back to the system, and are zeros when the address space is handed out again.
bool GivePages(void * base) {
	Locked locked(&s_pagesLock);
	size_t bytes = RunBytes(base);
	if (!bytes) return false;
	HostStateWriting(base, bytes);   // (its pages are made anew: rollback.cpp's ring is to look at them at its next keep)
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	SetBits(s_first, piece, 1, false);
	SetBits(s_taken, piece, bytes / PIECE, false);
	RunGiven((char *)base);
	if (mmap(base, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0) == base) s_parked.Add({ (char *)base, bytes });
	return true;
}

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
	if (InArena(address)) access = PROT_READ | PROT_WRITE;   // (host/rollback.cpp writes the game's memory back, and what a page may do is not saved)
	char * from = (char *)((uintptr_t)address & ~(uintptr_t)4095);
	size_t length = ((char *)address + bytes - from + 4095) & ~(size_t)4095;
	return mprotect(from, length, access) == 0;
}

static bool Mapped(const void * address) {
	if (InArena(address)) return true;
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

// For host/rollback.cpp. The runs of the arena as they are now: how many, and up to `most` of them
int HostStateRuns(void ** bases, size_t * sizes, int most) {
	Locked locked(&s_pagesLock);
	for (int i = 0; i < s_runCount && i < most; i++) bases[i] = s_runs[i].base, sizes[i] = s_runs[i].bytes;
	return s_runCount;
}
// The game is saved: what follows is played again from here
void HostStateMark(void) {
	Locked locked(&s_pagesLock);
	s_parkedSaved = s_parked;
	s_fresh.count = s_pool.count = 0;
}
// The game is put back. A run of the saved game that was given back since is taken again (it is kept, as zeros), and
// one taken since is no longer; then the runs to come are those of the play before, in their order
bool HostStateRetake(void * base, size_t bytes) {
	Locked locked(&s_pagesLock);
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	SetBits(s_taken, piece, bytes / PIECE, true);
	SetBits(s_first, piece, 1, true);
	RunTaken((char *)base, bytes);
	return true;
}
void HostStateGive(void * base) {
	Locked locked(&s_pagesLock);
	size_t bytes = RunBytes(base);
	if (!bytes) return;
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	SetBits(s_first, piece, 1, false);
	SetBits(s_taken, piece, bytes / PIECE, false);
	RunGiven((char *)base);
	mmap(base, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0);
}
void HostStateBack(void) {
	Locked locked(&s_pagesLock);
	s_parked = s_parkedSaved;
	for (int i = 0; i < s_pool.count; i++) s_fresh.Add(s_pool.runs[i]);   // (those the play before did not get to)
	s_pool = s_fresh;
	s_fresh.count = 0;
}
// The same for a session that keeps the game before each tick it may play again (rollback.cpp's ring): a mark of
// each keep, the oldest first, with the runs parked then and how many fresh ones there were. Put back to one of them,
// the runs asked of the system since are the ones taken again, in their order
struct Mark { std::vector<Run> parked; int fresh; };
static std::deque<Mark> s_marks;
void HostStateMarkPush(void) {
	Locked locked(&s_pagesLock);
	s_marks.push_back({ std::vector<Run>(s_parked.runs, s_parked.runs + s_parked.count), s_fresh.count });
}
void HostStateMarkBack(int index) {
	Locked locked(&s_pagesLock);
	if (index < 0 || index >= (int)s_marks.size()) return;
	const Mark & mark = s_marks[index];
	s_parked.count = 0;
	for (const Run & run : mark.parked) s_parked.Add(run);
	static Runs pool;
	pool.count = 0;
	for (int i = mark.fresh; i < s_fresh.count; i++) pool.Add(s_fresh.runs[i]);
	for (int i = 0; i < s_pool.count; i++) pool.Add(s_pool.runs[i]);
	s_pool = pool;
	s_fresh.count = mark.fresh;
	s_marks.erase(s_marks.begin() + index + 1, s_marks.end());
}
void HostStateMarkForget(int count) {
	Locked locked(&s_pagesLock);
	while (count-- > 0 && !s_marks.empty()) s_marks.pop_front();
	int drop = s_marks.empty() ? s_fresh.count : s_marks.front().fresh;   // (the fresh runs before the oldest mark are no longer to be taken again)
	for (int i = drop; i < s_fresh.count; i++) s_fresh.runs[i - drop] = s_fresh.runs[i];
	s_fresh.count -= drop;
	for (Mark & mark : s_marks) mark.fresh -= drop;
}
void HostStateMarkEnd(void) {
	Locked locked(&s_pagesLock);
	s_marks.clear();
	s_fresh.count = s_pool.count = 0;
}
// What the arena's heap keeps outside the arena: its lists
void HostStateHeap(void ** lists, size_t * listsBytes, void ** listed, size_t * listedBytes) {
	*lists = s_lists, *listsBytes = sizeof s_lists, *listed = s_listed, *listedBytes = sizeof s_listed;
}

void GetSystemInfo(SYSTEM_INFO * information) {
	memset(information, 0, sizeof *information);
	information->dwPageSize = (DWORD)sysconf(_SC_PAGESIZE);
	information->dwNumberOfProcessors = (DWORD)sysconf(_SC_NPROCESSORS_ONLN);
	information->dwAllocationGranularity = (DWORD)PIECE;
}

}

// Where the program is loaded, for the crash log's offsets (log.cpp); set before any constructor of the program's, with
// the maps of the memory, so that the constructors can allocate.
#ifdef __APPLE__
extern "C" const char s_imageFirst __asm("__mh_execute_header");
#elif defined(__ANDROID__)
extern "C" __attribute__((visibility("hidden"))) const char __ehdr_start;   // (the game is a library there)
#define s_imageFirst __ehdr_start
#else
extern "C" const char __executable_start;
#define s_imageFirst __executable_start
#endif
__attribute__((constructor(101))) static void Bases() {
	Locked locked(&s_pagesLock);
	Reserve();
	g_image = (char *)&s_imageFirst;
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

// The game's constructors are the program's own (no section of them), run before main; main runs the game on the
// thread's own stack
#ifdef __ANDROID__
// SDL's activity calls it, on a thread whose stack is as large as another system's first one (tools/android.py)
extern "C" int SDL_main(int, char **) { return game_main(); }
#else
int main() { return game_main(); }
#endif
