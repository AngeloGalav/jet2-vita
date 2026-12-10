// The runtime the game was built against: its exception base class, the string's throwers, and a heap that aligns to
// sixteen bytes as the Xbox's does, which the SSE code counts on.
#include <malloc.h>
#include <string.h>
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
// of it would be in the game's 2 GB. The link gives these four names to the program's own objects only (build.py:
// --wrap), and a block that is not in the arena is the C library's, allocated by a library and freed here.
#include <windows.h>
#include "p32.h"
#define malloc __wrap_malloc
#define free __wrap_free
#define calloc __wrap_calloc
#define realloc __wrap_realloc
extern "C" {
void __real_free(void * p);
void * __real_realloc(void * p, size_t bytes);
}
#ifdef JET_WIDE
static bool Foreign(void * p) { return !HostOwns(p); }
#else
static bool Foreign(void * p) { return (char *)p < p32_arena || (char *)p >= p32_arena + P32_ARENA_BYTES; }
#endif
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
// Set while the renderer is made with the space below 2 GB held (host/device.cpp): what is allocated then is the
// host's and the graphics driver's own, and comes from the process's heap, wherever that is.
volatile long g_hostHoldingLow;
}

// The heap of everything the game may be handed is below 2 GB (host/lowmem.cpp).
extern "C" void * HostLowHeapAlloc(size_t bytes, void ** heap);

// In front of every block: what HeapAlloc returned, the size asked for and a mark of ours.
struct Header {
	void * heap;   // the heap raw is of
	void * raw;
	size_t bytes;
	unsigned mark;
};
constexpr unsigned MARK = 0x31366C41;
constexpr unsigned MARK_PROCESS = 0x50366C41;   // of the process's heap (see g_hostHoldingLow)
constexpr unsigned MARK_WATCHED = 0x57366C41;   // a block of its own, write-watched (watch.cpp)
constexpr size_t LARGE = 256 * 1024;   // smaller ones come and go too often for a block each

#if defined(_WIN32) && defined(JET_WIDE)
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
#if defined(_WIN64) || !defined(_WIN32)
// src/JSRF/Files/WideFiles.cpp: frees what the data-file loaders built from the block [block, block + size)
void WideBlockFreed(void * block, size_t size);
#endif
extern "C" bool HostWatchFree(void * base);

extern "C" {

void * __cdecl malloc(size_t bytes) {
	if (bytes > 0x7FFF0000) return nullptr;
	if (Guarding() && !g_hostHoldingLow) return GuardAlloc(bytes);
	// large blocks, the files the game loads its textures from among them, are watched for writes
#ifdef _WIN32
	if (g_hostHoldingLow) {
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
	char * raw = (char *)HostLowHeapAlloc(bytes + sizeof(Header) + 16, &heap);
	if (!raw) return nullptr;
	char * p = (char *)(((size_t)raw + sizeof(Header) + 15) & ~(size_t)15);
	((Header *)p)[-1] = { heap, raw, bytes, MARK };
	return p;
}

void __cdecl free(void * p) {
	if (!p) return;
#ifndef _WIN32
	if (Foreign(p)) {
		__real_free(p);
		return;
	}
#endif
	Header * header = (Header *)p - 1;
#if defined(_WIN64) || !defined(_WIN32)
	if (header->mark == MARK || header->mark == MARK_WATCHED || header->mark == MARK_PROCESS || header->mark == MARK_GUARD)
		WideBlockFreed(p, header->bytes);
#endif
#if defined(_WIN32) && defined(JET_WIDE)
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
	header->mark = 0;
	HeapFree(header->heap, 0, header->raw);
}

void * __cdecl calloc(size_t count, size_t bytes) { return malloc(count * bytes); }

void * __cdecl realloc(void * p, size_t bytes) {
	if (!p) return malloc(bytes);
#ifndef _WIN32
	if (Foreign(p)) return __real_realloc(p, bytes);
#endif
	void * q = malloc(bytes);
	if (q) {
		size_t old = ((Header *)p - 1)->bytes;
		memcpy(q, p, old < bytes ? old : bytes);
		free(p);
	}
	return q;
}

size_t __cdecl _msize(void * p) { return p ? ((Header *)p - 1)->bytes : 0; }   // either kind

}

void * operator new(size_t bytes) { return malloc(bytes); }
void * operator new[](size_t bytes) { return malloc(bytes); }
void operator delete(void * p) noexcept { free(p); }
void operator delete[](void * p) noexcept { free(p); }
void operator delete(void * p, size_t) noexcept { free(p); }
void operator delete[](void * p, size_t) noexcept { free(p); }
