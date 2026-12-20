// The runtime the game was built against: its exception base class, the string's throwers, and a heap that aligns to
// sixteen bytes as the Xbox's does, which the SSE code counts on.
#include <malloc.h>
#include <string.h>
#include <stdio.h>
#include "host.h"

#ifdef _WIN32
class exception {
public:
	exception();
	exception(const exception & other);
	virtual ~exception();
	virtual const char * what() const;
private:
	const char * message;
	int owns;
};

exception::exception() : message(nullptr), owns(0) {}
exception::exception(const exception & other) : message(other.message), owns(0) {}
exception::~exception() {}
const char * exception::what() const { return message ? message : "exception"; }

namespace std {
class _String_base {
public:
	void _Xlen() const;
	void _Xran() const;
};
void _String_base::_Xlen() const { HostFatal("string too long"); }
void _String_base::_Xran() const { HostFatal("string position out of range"); }
}
#endif

#ifndef _WIN32
// On the other systems a program's malloc would be every library's too, the graphics driver's among them, and all
// of it would be among the game's blocks. The link gives these four names to the program's own objects only (build.py:
// --wrap), and a block that is not the game's (posix/memory.cpp) is the C library's, allocated by a library and freed here.
#include <windows.h>
#include "p32.h"
#define malloc __wrap_malloc
#define free __wrap_free
#define calloc __wrap_calloc
#define realloc __wrap_realloc
extern "C" {
void __real_free(void * p);
void * __real_realloc(void * p, size_t bytes);
void * __real_calloc(size_t count, size_t bytes);
}
static bool Foreign(void * p) { return !HostOwns(p); }
#else
static bool Foreign(void *) { return false; }
#endif

extern "C" {
#ifdef _WIN32
__declspec(dllimport) void * __stdcall GetProcessHeap();
__declspec(dllimport) void * __stdcall HeapAlloc(void * heap, unsigned long flags, size_t bytes);
__declspec(dllimport) int __stdcall HeapFree(void * heap, unsigned long flags, void * p);
__declspec(dllimport) void * __stdcall HeapCreate(unsigned long options, size_t initial, size_t maximum);
#endif
// Set while the renderer is made with the space below 4 GB held (host/device.cpp): what is allocated then is the
// host's and the graphics driver's own, and comes from the process's heap, wherever that is.
volatile long g_hostHoldingLow;
}

// The heap of everything the game may be handed is above 4 GB (host/lowmem.cpp).
extern "C" void * HostLowHeapAlloc(size_t bytes, void ** heap);

// In front of every block: what HeapAlloc returned, the size asked for and a mark of ours; for a block of the game's
// heap, who asked for it and its place in the table of them (below).
struct Header {
	void * heap;   // the heap raw is of
	void * raw;
	size_t bytes;
	unsigned mark;
	unsigned place;
	void * maker;
};
constexpr unsigned MARK = 0x31366C41;
constexpr unsigned MARK_PROCESS = 0x50366C41;   // of the process's heap (see g_hostHoldingLow)
constexpr unsigned MARK_WATCHED = 0x57366C41;   // a block of its own, write-watched (watch.cpp)
constexpr size_t LARGE = 256 * 1024;   // smaller ones come and go too often for a block each

#ifdef _WIN32
// JSRF_GUARD=1, to find a write past the end of a block: every block has pages of its own and ends against a page
// that is only reserved, so the write that runs off its end faults where it is made, not later in the heap's checks
// (c0000374). Slow, and each block takes 64 KB of address space; the game's memory is above 4 GB, where there is room.
extern "C" void * HostLowAlloc(void * address, size_t bytes, unsigned long type, unsigned long protect);   // host/lowmem.cpp
extern "C" __declspec(dllimport) int __stdcall VirtualFree(void * address, size_t bytes, unsigned long type);
constexpr unsigned MARK_GUARD = 0x47366C41;
static bool Guarding() {
	static const bool on = getenv("JSRF_GUARD") && atoi(getenv("JSRF_GUARD"));
	return on;
}
static void * GuardAlloc(size_t bytes) {
	constexpr size_t PAGE = 4096, FRONT = (sizeof(Header) + 15) & ~(size_t)15;
	size_t body = (bytes + 15) & ~(size_t)15;   // the game's blocks are 16-aligned: a run past by less than the rounding is missed
	size_t span = (FRONT + body + PAGE - 1) & ~(PAGE - 1);
	char * raw = (char *)HostLowAlloc(nullptr, span + PAGE, 0x2000 /* MEM_RESERVE */, 0x01 /* PAGE_NOACCESS */);
	if (!raw) return nullptr;
	if (!HostLowAlloc(raw, span, 0x1000 /* MEM_COMMIT */, 0x04 /* PAGE_READWRITE */)) return nullptr;
	char * p = raw + span - body;
	((Header *)p)[-1] = { nullptr, raw, bytes, MARK_GUARD };
	return p;
}
#else
constexpr unsigned MARK_GUARD = 0x47366C41;
static bool Guarding() { return false; }
static void * GuardAlloc(size_t) { return nullptr; }
#endif

extern "C" void * HostWatchAlloc(size_t bytes);

// A write past the end of a block, named. Every block of the game's heap ends with TAIL, eight bytes that nothing
// writes, and is kept in a table with the address that asked for it. A block freed with its TAIL changed is logged
// then, and a crash's report and F12's (host/log.cpp's Recorder) look at every block there is: the one written past
// its end is the culprit of a crash that is somewhere else, in whatever lay behind it, and the log has its size and
// its maker (an offset into the program, which the build's map names: tools/symbolize.py).
#ifdef _MSC_VER
#include <intrin.h>
extern "C" char __ImageBase;
#define CALLER _ReturnAddress()
static char * Image() { return &__ImageBase; }
static void Lock(volatile long * lock) { while (_InterlockedExchange(lock, 1)) {} }
static void Unlock(volatile long * lock) { _InterlockedExchange(lock, 0); }
#else
extern "C" char * g_image;   // posix/memory.cpp
#define CALLER __builtin_return_address(0)
static char * Image() { return g_image; }
static void Lock(volatile long * lock) { while (__sync_lock_test_and_set(lock, 1)) {} }
static void Unlock(volatile long * lock) { __sync_lock_release(lock); }
#endif
static const unsigned char TAIL[8] = { 0x4A, 0x65, 0x74, 0x32, 0xE7, 0x1D, 0xB1, 0x0C };
constexpr unsigned PLACES = 1u << 20;   // more blocks than these at once are not in the table, and not looked at
static void * s_blocks[PLACES];         // a block, or (a number below PLACES) the next free place; place 0 is none
static unsigned s_freePlace, s_usedPlaces = 1;
static volatile long s_blocksLock;

static unsigned Keep(void * p) {
	Lock(&s_blocksLock);
	unsigned place = s_freePlace;
	if (place) s_freePlace = (unsigned)(size_t)s_blocks[place];
	else if (s_usedPlaces < PLACES) place = s_usedPlaces++;
	if (place) s_blocks[place] = p;
	Unlock(&s_blocksLock);
	return place;
}

static void Forget(void * p, unsigned place) {
	if (!place || place >= PLACES) return;
	Lock(&s_blocksLock);
	if (s_blocks[place] == p) {
		s_blocks[place] = (void *)(size_t)s_freePlace;
		s_freePlace = place;
	}
	Unlock(&s_blocksLock);
}

static bool Whole(const void * p, size_t bytes) { return !memcmp((const char *)p + bytes, TAIL, sizeof TAIL); }

static void Overrun(char * line, size_t size, const void * p, const Header * header) {
	const unsigned char * end = (const unsigned char *)p + header->bytes;
	snprintf(line, size, "memory: the block at %p of %llu bytes, made by image+0x%llx, was written past its end: after it "
	         "%02x %02x %02x %02x %02x %02x %02x %02x", p, (unsigned long long)header->bytes,
	         (unsigned long long)((char *)header->maker - Image()), end[0], end[1], end[2], end[3], end[4], end[5], end[6], end[7]);
}

// Every block of the game's heap, looked at: a line for each written past its end or with its header written over
// (by what is in front of it), the first sixteen of them, and the count. Without the lock: this is a crash's report
// too, and the thread that crashed may hold it.
extern "C" void HostHeapCheck(void (*put)(const char * line)) {
	char line[200];
	unsigned blocks = 0, broken = 0;
	unsigned long long total = 0;
	for (unsigned place = 1; place < s_usedPlaces && place < PLACES; place++) {
		void * p = s_blocks[place];
		if ((size_t)p < PLACES) continue;
		const Header * header = (const Header *)p - 1;
		blocks++;
		if (header->mark != MARK || header->place != place) {
			if (broken++ < 16) {
				snprintf(line, sizeof line, "memory: the block at %p has its header written over (by what is in front of it)", p);
				put(line);
			}
			continue;
		}
		total += header->bytes;
		if (Whole(p, header->bytes)) continue;
		if (broken++ < 16) {
			Overrun(line, sizeof line, p, header);
			put(line);
		}
	}
	snprintf(line, sizeof line, "memory: %u blocks of the game's heap, %llu bytes; %u written past their end or over", blocks, total, broken);
	put(line);
}

// src/JSRF/Files/WideFiles.cpp: frees what the data-file loaders built from the block [block, block + size)
void WideBlockFreed(void * block, size_t size);
extern "C" bool HostWatchFree(void * base);

extern "C" {

// A block is the game's only if the game's own code asked for it. What the host allocates is the C
// library's, so that the arena is the game's state and nothing else, to save and put back (host/rollback.cpp)
extern "C" bool HostStateGame(const void * code);
extern "C" void HostStateBlocks(void ** blocks, size_t * bytes, void ** places, size_t * placesBytes);

static void * Allocate(size_t bytes, void * maker) {
	if (bytes > 0x7FFF0000) return nullptr;
#ifndef _WIN32
	if (!HostStateGame(maker) && maker != (void *)1) return __real_calloc(1, bytes ? bytes : 1);
#endif
	if (Guarding() && !g_hostHoldingLow) return GuardAlloc(bytes);
	// large blocks, the files the game loads its textures from among them, are watched for writes
#ifdef _WIN32
	if (g_hostHoldingLow || (!HostStateGame(maker) && maker != (void *)1)) {   // (the host's are the process's heap's)
		char * raw = (char *)HeapAlloc(GetProcessHeap(), 8, bytes + sizeof(Header) + 16);
		if (!raw) return nullptr;
		char * p = (char *)(((size_t)raw + sizeof(Header) + 15) & ~(size_t)15);
		((Header *)p)[-1] = { GetProcessHeap(), raw, bytes, MARK_PROCESS };
		return p;
	}
#endif
	if (bytes >= LARGE) {
		// the header's room in front, a multiple of sixteen
		constexpr size_t FRONT = (sizeof(Header) + 15) & ~(size_t)15;
		if (char * raw = (char *)HostWatchAlloc(bytes + FRONT)) {
			char * p = raw + FRONT;
			((Header *)p)[-1] = { nullptr, raw, bytes, MARK_WATCHED };
			return p;
		}
	}
	void * heap = nullptr;
	char * raw = (char *)HostLowHeapAlloc(bytes + sizeof(Header) + 16 + sizeof TAIL, &heap);
	if (!raw) return nullptr;
	char * p = (char *)(((size_t)raw + sizeof(Header) + 15) & ~(size_t)15);
	memcpy(p + bytes, TAIL, sizeof TAIL);
	((Header *)p)[-1] = { heap, raw, bytes, MARK, 0, maker };
	((Header *)p)[-1].place = Keep(p);
	return p;
}

void * __cdecl malloc(size_t bytes) { return Allocate(bytes, CALLER); }

void __cdecl free(void * p) {
	if (!p) return;
#ifndef _WIN32
	if (Foreign(p)) {
		__real_free(p);
		return;
	}
#endif
	Header * header = (Header *)p - 1;
	if (header->mark == MARK || header->mark == MARK_WATCHED || header->mark == MARK_PROCESS || header->mark == MARK_GUARD)
		WideBlockFreed(p, header->bytes);
#ifdef _WIN32
	if (header->mark == MARK_GUARD) {
		header->mark = 0;
		VirtualFree(header->raw, 0, 0x8000 /* MEM_RELEASE */);
		return;
	}
#endif
	if (header->mark == MARK_WATCHED) {
		header->mark = 0;
		HostWatchFree(header->raw);
		return;
	}
	if (header->mark == MARK_PROCESS) {
		header->mark = 0;
		HeapFree(GetProcessHeap(), 0, header->raw);
		return;
	}
	if (header->mark != MARK) {
		HeapFree(GetProcessHeap(), 0, p);
		return;
	}
	if (!Whole(p, header->bytes)) {
		static int told;
		if (told < 16) {
			told++;
			char line[200];
			Overrun(line, sizeof line, p, header);
			HostLog("%s (seen as it is freed)", line);
		}
	}
	Forget(p, header->place);
	header->mark = 0;
	HeapFree(header->heap, 0, header->raw);
}

void * __cdecl calloc(size_t count, size_t bytes) { return Allocate(count * bytes, CALLER); }

void * __cdecl realloc(void * p, size_t bytes) {
	if (!p) return Allocate(bytes, CALLER);
#ifndef _WIN32
	if (Foreign(p)) return __real_realloc(p, bytes);
#endif
	void * q = Allocate(bytes, CALLER);
	if (q) {
		size_t old = ((Header *)p - 1)->bytes;
		memcpy(q, p, old < bytes ? old : bytes);
		free(p);
	}
	return q;
}

size_t __cdecl _msize(void * p) { return p ? ((Header *)p - 1)->bytes : 0; }   // either kind

}

// What the host makes for the game and the game then keeps (a texture, a buffer: host/device.cpp) is the game's
extern "C" void * HostStateAlloc(size_t bytes) { return Allocate(bytes, (void *)1); }
// And what the game asks for but is no part of what is saved and put back: the streams' work areas, which CRI's thread
// plays from (src/JSRF/Sound/CTrtADXStreamManagerXbox.cpp)
#ifdef _WIN32
extern "C" void * HostStateOutside(unsigned bytes) { return Allocate(bytes, nullptr); }
#else
extern "C" void * HostStateOutside(unsigned bytes) { return __real_calloc(1, bytes ? bytes : 1); }
#endif
// The table of the blocks, which the heap keeps outside the arena
static unsigned s_places[2];
extern "C" void HostStateBlocks(void ** blocks, size_t * bytes, void ** places, size_t * placesBytes) {
	s_places[0] = s_freePlace, s_places[1] = s_usedPlaces;
	*blocks = s_blocks, *bytes = (size_t)s_usedPlaces * sizeof *s_blocks, *places = s_places, *placesBytes = sizeof s_places;
}
extern "C" void HostStateBlocksBack(void) { s_freePlace = s_places[0], s_usedPlaces = s_places[1]; }
// Who asked for the block that address is in (an offset into the program, 0 when it is in none) and where in it
extern "C" size_t HostStateMaker(const void * address, size_t * offset, size_t * bytes) {
	for (unsigned place = 1; place < s_usedPlaces; place++) {
		char * p = (char *)s_blocks[place];
		if ((size_t)p < PLACES) continue;
		Header * header = (Header *)p - 1;
		if ((const char *)address < p || (const char *)address >= p + header->bytes) continue;
		*offset = (size_t)((const char *)address - p), *bytes = header->bytes;
		return (size_t)((char *)header->maker - Image());
	}
	return 0;
}

void * operator new(size_t bytes) { return Allocate(bytes, CALLER); }
void * operator new[](size_t bytes) { return Allocate(bytes, CALLER); }
void operator delete(void * p) noexcept { free(p); }
void operator delete[](void * p) noexcept { free(p); }
void operator delete(void * p, size_t) noexcept { free(p); }
void operator delete[](void * p, size_t) noexcept { free(p); }
