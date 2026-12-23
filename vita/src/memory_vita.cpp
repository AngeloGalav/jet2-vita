// The game's memory and the program's start, on the Vita (host/posix/memory.cpp is the other systems').
//
// Everything the game may be handed is allocated here, so that it can be told from the libraries' memory (HostOwns):
// its VirtualAlloc, its heap (crt.cpp's malloc) and its threads' stacks (kernel.cpp). "The arena" below is all of it.
// The pages are the Vita's own memory blocks — the Vita's mmap is the C library's own bookkeeping over one heap, and
// the arena wants real pieces of its own, of the 64 KB the blocks are handed out in anyway.
#include <windows.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/io/fcntl.h>

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include "host.h"

// src/JSRF/Files/WideFiles.cpp: frees what the data-file loaders built from the block [block, block + size)
void WideBlockFreed(void * block, size_t size);

extern "C" {
char * g_image;   // where the program is loaded (log.cpp)
void KernelCritical(int change);   // kernel.cpp
// the C library's own heap: the program's malloc and free are crt.cpp's (build.py links with --wrap)
void * __real_malloc(size_t bytes);
void * __real_calloc(size_t count, size_t bytes);
void __real_free(void * block);
}

namespace {

// ---- the arena's pages -------------------------------------------------------------------------------------------------
//
// Memory is handed out in runs of 64 KB pieces, as Windows hands out address space; each run is one memory block.

const size_t PIECE = 0x10000;
// The Vita's addresses are 32 bits, so which pieces are the game's is two bitmaps of eight kilobytes each — one bit
// a piece that is taken, one at each run's first — and the block itself, where taken, in a word per piece.
const uint64_t PIECES = 1ull << (32 - 16);
uint8_t s_taken_bits[PIECES / 8];
uint8_t s_first_bits[PIECES / 8];
SceUID s_block[PIECES];
uint8_t * s_taken = s_taken_bits;
uint8_t * s_first = s_first_bits;
// (These two locks cannot be pthread mutexes: the first lock of a statically initialized one makes libpthread
// initialize it on the spot, and initializing one allocates — with the C library's calloc, which is the game's
// malloc (crt.cpp's, wrapped at the link), which locks these. Asked who holds what while it is being asked, it
// would be asked again, and again, forever. A spin is its own; nothing here allocates while holding one.)
volatile long s_pagesLock, s_heapLock;

struct Locked {
	volatile long * lock;
	explicit Locked(volatile long * l) : lock(l) {
		KernelCritical(1);
		while (__sync_lock_test_and_set(lock, 1)) {}
	}
	~Locked() {
		__sync_lock_release(lock);
		KernelCritical(-1);
	}
};

bool Bit(const uint8_t * map, uint64_t piece) { return piece < PIECES && (__atomic_load_n(&map[piece >> 3], __ATOMIC_RELAXED) >> (piece & 7) & 1); }
void SetBits(uint8_t * map, uint64_t piece, uint64_t count, bool on) {
	for (uint64_t i = piece; i < piece + count; i++) {
		if (on) __atomic_fetch_or(&map[i >> 3], (uint8_t)(1u << (i & 7)), __ATOMIC_RELAXED);
		else __atomic_fetch_and(&map[i >> 3], (uint8_t)~(1u << (i & 7)), __ATOMIC_RELAXED);
	}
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
	if (!size || size > (size_t)512 << 20) return nullptr;   // (the Vita's whole memory, generously)
	void * base;
	SceUID block = sceKernelAllocMemBlock("jet2", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, size, nullptr);
	if (block < 0 || sceKernelGetMemBlockBase(block, &base) < 0) {
		// (said, for the game does not: a file it finds no room for is to it a disc that cannot be read)
		static volatile int saying;   // (saying it may allocate, which may fail as this did)
		if (!__sync_lock_test_and_set(&saying, 1)) {
			SceKernelFreeMemorySizeInfo free = { int(sizeof free) };
			sceKernelGetFreeMemorySize(&free);
			HostLog("out of memory: no %u KB block (%08x), %d KB are free", (unsigned)(size >> 10), (unsigned)block, free.size_user >> 10);
			__sync_lock_release(&saying);
		}
		return nullptr;
	}
	{
	Locked locked(&s_pagesLock);
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	if (piece + size / PIECE > PIECES) { sceKernelFreeMemBlock(block); return nullptr; }
	SetBits(s_taken, piece, size / PIECE, true);
	SetBits(s_first, piece, 1, true);
	for (uint64_t i = piece; i < piece + size / PIECE; i++) s_block[i] = block;
	}
	Note(base, size);   // (said outside the locks: logging may allocate)
	memset(base, 0, size);   // (the game's pages start as zeros, as a fresh mapping would)
	return base;
}

// The pages go back to the system.
bool GivePages(void * base) {
	Locked locked(&s_pagesLock);
	size_t bytes = RunBytes(base);
	if (!bytes) return false;
	uint64_t piece = (uint64_t)(uintptr_t)base >> 16;
	SceUID block = s_block[piece];
	SetBits(s_first, piece, 1, false);
	SetBits(s_taken, piece, bytes / PIECE, false);
	for (uint64_t i = piece; i < piece + bytes / PIECE; i++) s_block[i] = 0;
	sceKernelFreeMemBlock(block);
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

// VirtualAlloc in the arena.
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
	// decommitted: zeros when it is next used — and here they are made zeros now
	char * from = (char *)((uintptr_t)address & ~(uintptr_t)4095);
	size_t length = ((char *)address + bytes - from + 4095) & ~(size_t)4095;
	memset(from, 0, length);
	return TRUE;
}

// The Vita's user memory is readable, writable and executable as it is; the game's protections are noted and kept.
BOOL VirtualProtect(void * address, SIZE_T bytes, DWORD protect, DWORD * old) {
	if (old) *old = PAGE_READWRITE;
	return TRUE;
}

SIZE_T VirtualQuery(const void * address, MEMORY_BASIC_INFORMATION * information, SIZE_T size) {
	memset(information, 0, sizeof *information);
	information->BaseAddress = (void *)((uintptr_t)address & ~(uintptr_t)4095);
	information->RegionSize = 4096;
	information->State = InArena(address) ? MEM_COMMIT : MEM_FREE;
	information->Protect = PAGE_READWRITE;
	return sizeof *information;
}

BOOL IsBadReadPtr(const void * address, UINT_PTR bytes) {
	return InArena((const char *)address) || InArena((const char *)address + bytes - 1) ? FALSE : TRUE;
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
	information->dwPageSize = 4096;
	information->dwNumberOfProcessors = 2;   // (the Cortex-A9's two)
	information->dwAllocationGranularity = (DWORD)PIECE;
}

}

// Where the program is loaded, for the crash log's offsets (log.cpp).
extern "C" const char __executable_start;
__attribute__((constructor(101))) static void Bases() { g_image = (char *)&__executable_start; }

int game_main();   // the game's main (x64/include/posix.h)
void HostVitaInit();   // vita/src/window_vita.cpp: the app util and the clocks

// The game runs on a thread of its own, of a stack the game's recursion fits: the Vita's first thread's is small.
// The game's folder becomes the working folder before any constructor opens a file there — the log's opening
// (host/log.cpp's) is the first, and it comes even before libpthread's setup (priority 00101): the arena logs
// its first pages, and that is what opens the log. The same trick as the Android build's Home(), earlier still.
__attribute__((constructor(1))) static void Workroom() {
	if (chdir("ux0:/data/jet2")) {}
	// The switches a computer's run is given in its environment (JSRF_SLOW=1 and the like) are read here from env.txt,
	// a NAME=value a line, before anything asks for one. (By the kernel's own calls: there is no log or heap yet.)
	SceUID file = sceIoOpen("ux0:/data/jet2/env.txt", SCE_O_RDONLY, 0);
	if (file < 0) return;
	static char text[2048];
	int got = sceIoRead(file, text, sizeof text - 1);
	sceIoClose(file);
	for (char * line = got > 0 ? text : nullptr; line && *line;) {
		char * end = line + strcspn(line, "\r\n"), * next = end + strspn(end, "\r\n");
		*end = 0;
		if (char * equals = strchr(line, '=')) *equals = 0, setenv(line, equals + 1, 1);
		line = next;
	}
}

int main() {
	HostVitaInit();
	// the disc's files, where mkdata.py unpacked them, and a save folder of its own (host/files.cpp's drives)
	setenv("JSRF_DATA", "ux0:/data/jet2", 0);
	setenv("JSRF_SAVE", "ux0:/data/jet2/save", 0);
	SceKernelFreeMemorySizeInfo free = { int(sizeof free) };
	sceKernelGetFreeMemorySize(&free);
	HostLog("free memory at the start: %d MB", free.size_user >> 20);
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setstacksize(&attr, 8 << 20);
	pthread_t game;
	if (pthread_create(&game, &attr, [](void *) -> void * { game_main(); return nullptr; }, nullptr)) return game_main();
	pthread_join(game, nullptr);
	return 0;
}
