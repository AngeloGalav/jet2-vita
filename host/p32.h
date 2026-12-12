// The game's 32-bit pointers, for the host. The game keeps its pointers in 32 bits, as the Xbox did. In the builds
// with P32_BASED those 32 bits are an offset from one of two bases (tools/p32pass/p32pass.cpp says how, and rewrites
// the game's code to match): the arena, where everything the game is handed is allocated, and the program's image.
// Without P32_BASED they are the address itself, which is then below 2 GB (host/lowmem.cpp).
//
// The host is not rewritten. Where it takes a pointer from 32 bits the game wrote, or hands the game 32 bits that
// the game will use as a pointer, it converts by these two.
#pragma once
#include <stdint.h>

#ifdef P32_BASED
extern "C" char * p32_arena;   // the arena's base: a value from 0x10000 to 0x7FFFFFFF is an offset from it
extern "C" char * p32_image;   // the image's base: a value from 0x80000000 to 0xFFFEFFFF is 0x80000000 and an offset from it
extern "C" uint64_t p32_image_bytes;   // the image's size: what is past it is not the program's
extern "C" uint32_t p32_bad(void * pointer);

constexpr uint64_t P32_ARENA_BYTES = 0x80000000ull;

inline void * P32Decode(uint32_t value) {
	if (value - 0x10000u < 0x7FFF0000u) return p32_arena + value;
	if ((value ^ 0x80000000u) < 0x7FFF0000u) return p32_image + (value ^ 0x80000000u);
	return (void *)(intptr_t)(int32_t)value;
}

inline uint32_t P32Encode(const void * pointer) {
	uint64_t address = (uint64_t)pointer;
	uint64_t inArena = address - (uint64_t)p32_arena;
	if (inArena < 0x80000000ull) return (uint32_t)inArena;
	uint64_t inImage = address - (uint64_t)p32_image;
	if (inImage < p32_image_bytes) return (uint32_t)inImage | 0x80000000u;
	if (address + 0x10000 < 0x100010000ull) return (uint32_t)address;
	return p32_bad((void *)pointer);
}
#elif defined(JET_WIDE)
// The builds with native pointers (build.py's own; not --ptr32): the game's pointers are native, whole; nothing is converted
inline void * P32Decode(uintptr_t value) { return (void *)value; }
inline uintptr_t P32Encode(const void * pointer) { return (uintptr_t)pointer; }
extern "C" bool HostOwns(const void * address);   // host/posix/memory.cpp: is the address in memory the game's allocations were made of
#else
inline void * P32Decode(uint32_t value) { return (void *)(uintptr_t)value; }
inline uint32_t P32Encode(const void * pointer) { return (uint32_t)(uintptr_t)pointer; }
#endif
