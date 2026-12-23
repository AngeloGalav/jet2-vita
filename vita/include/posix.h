// The first thing a unit of the game sees when it is compiled for the Vita (vita/build.py includes it ahead of
// ptr32.h). It is x64/include/posix.h retuned for a 32-bit ARM: the Vita's long is already 32 bits and its pointers
// are already 4, so the Xbox's layouts are its own; what the header still does is say so to the XDK's headers,
// which know the x86 only, and give the game the C library's names as the Xbox's compiler had them.
//
// The system's own headers are included first, as they are; after them long is a name for int (the Vita's int and
// long are both 32 bits, so this changes nothing of size — it only keeps the game's and the host's sources, written
// for posix.h, saying the same thing here).
#pragma once
#define JET2_VITA 1   // (the game's units that differ on the Vita ask for it: src/CRI/adx_mwin.c)

// wchar_t is a name for unsigned short, as the game's compiler had it (build.py: -fno-wchar): a wide string is an
// array of unsigned short to the game
#ifdef __cplusplus
typedef unsigned short wchar_t;
#endif

// The game's structures are packed by four (-fpack-struct=4); the system's are as the system's libraries were compiled
#pragma pack(push, 8)
// MS mode stringifies a # the way MSVC does, without expanding its argument — and newlib renames a couple of its
// names through exactly that (__bsd_qsort_r and friends). The game calls them by their own names anyway.
#include <sys/cdefs.h>
#ifdef __ASMNAME
#undef __ASMNAME
#define __ASMNAME(cname) cname
#endif
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#if defined(__arm__)
// the Vita's NEON stands in for the Xbox's SSE, as on Android's arm64 (sse2neon, exact in min/max/sqrt/div, and
// x86's float-to-integer conversions from x64/arm64/sse_x86.h, which is NEON of any width)
#include <sse2neon.h>
#include <sse_x86.h>
#undef __int64   // sse2neon names MSVC's type, which clang -fms-extensions has as its own
// The clock: the system's microseconds. (Not __builtin_readcyclecounter: that is the processor's own counter, PMCCNTR,
// which an app may not read on the Vita — an undefined instruction, the game's end — and which the emulator lets it.)
#ifdef __cplusplus
extern "C"
#endif
uint64_t sceKernelGetProcessTimeWide(void);
#define __rdtsc sceKernelGetProcessTimeWide
#endif
#ifdef __cplusplus
#include <algorithm>
#include <list>
#include <new>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>
#endif
#pragma pack(pop)

typedef __SIZE_TYPE__ p32_size_t;

// MSVC's C library has it: a number as text, with so many significant digits (the host defines it)
#ifdef __cplusplus
extern "C"
#endif
char * _gcvt(double value, int digits, char * text);

#define long int

// The game has functions of its own by three of the math library's names (int rint(float), which rounds as the
// Xbox's processor was set to): the library's were declared above, and from here the names are the game's
#define rint game_rint
#define fmin game_fmin
#define fmax game_fmax
#define P32_LONG_IS_INT 1

// The library's functions that take or give a long, which is the game's int: the host has them (host/posix/kernel.cpp).
// Its sprintf and vsprintf read a format as Windows' do, where %ld is 32 bits.
#ifdef __cplusplus
extern "C" {
#endif
int game_sprintf(char * out, const char * format, ...);
int game_vsprintf(char * out, const char * format, va_list arguments);
struct game_ldiv_t { int quot, rem; };
struct game_ldiv_t game_ldiv(int numerator, int denominator);
#ifdef __cplusplus
}
#endif
#define sprintf game_sprintf
#define vsprintf game_vsprintf
#define ldiv_t game_ldiv_t
#define ldiv game_ldiv

// The program's main is the Vita's (vita/src/memory_vita.cpp), which calls the game's
#define main game_main

// The XDK's sockets have the names of the system's, with other shapes. The system's were declared above; from here
// the names are the XDK's own, under these
#define fd_set xbox_fd_set
#define timeval xbox_timeval
#define select xbox_select
#define u_long xbox_u_long
#define u_int xbox_u_int
#define u_short xbox_u_short
#define u_char xbox_u_char

// What the XDK's headers ask of the compiler: a 32-bit Windows one, of the x86 the Xbox had. The Vita is 32-bit
// too, so the XDK's 32-bit paths are its own: pointers of 4, longs of 4, the same layouts.
#define _WIN32 1
#define _X86_ 1
#define _M_IX86 300
#ifndef _MSC_VER
#define _MSC_VER 1300
#endif
#define _INTEGRAL_MAX_BITS 64
