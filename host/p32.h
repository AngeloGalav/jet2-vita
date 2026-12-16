// The game's pointers, for the host: native pointers of 64 bits, whole. Where the host takes one from a field the game
// wrote, or hands the game one, it says so by these two.
#pragma once
#include <stdint.h>

inline void * P32Decode(uintptr_t value) { return (void *)value; }
inline uintptr_t P32Encode(const void * pointer) { return (uintptr_t)pointer; }
extern "C" bool HostOwns(const void * address);   // host/posix/memory.cpp: is the address in memory the game's allocations were made of
