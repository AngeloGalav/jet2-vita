// The first thing a unit of the game sees when it is compiled for a system other than Windows (build.py includes it
// ahead of ptr32.h).
//
// The game and the XDK's headers were written for a compiler whose long is 32 bits, and say so everywhere: DWORD is
// an unsigned long, a file offset a long. On these systems a long is 64 bits. The system's own headers are included
// here, as they are, and after them long is a name for int: every structure and every sum of the game's is then as
// the Xbox has it. A header of the system's that a unit includes later was read here already.
#pragma once

// wchar_t is a name for unsigned short, as the game's compiler had it (build.py: -fno-wchar): a wide string is an
// array of unsigned short to the game
#ifdef __cplusplus
typedef unsigned short wchar_t;
#endif

// The game's structures are packed by four (build.py: -fpack-struct=4); the system's are as the system's libraries
// were compiled
#pragma pack(push, 8)
// glibc defines its inline functions of C++ (strchr and the like, when optimizing) with a word it only sets for
// compilers it knows the inline rules of, which clang as MSVC is not
#if defined(__GLIBC__) || defined(__linux__)
#define __extern_always_inline extern __always_inline __attribute__((__gnu_inline__))
#define __extern_inline extern __inline __attribute__((__gnu_inline__))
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
#if defined(__x86_64__)
#include <x86intrin.h>
#elif defined(__aarch64__)
#include <sse2neon.h>
#include <sse_x86.h>
#undef __int64   // sse2neon names MSVC's type, which clang -fms-extensions has as its own
#define __rdtsc _rdtsc   // sse2neon's: the system counter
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

#ifdef __APPLE__
// macOS has the byte order's functions as macros; the XDK declares them as the functions they are (kernel.cpp)
#undef htons
#undef ntohs
#undef htonl
#undef ntohl
#endif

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

// The library's functions that take or give a long, which is the game's int: the host has them for the game
// (host/posix/kernel.cpp). Its sprintf and vsprintf read a format as Windows' do, where %ld is 32 bits.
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

// The program's main is the host's (host/posix/memory.cpp), which calls the game's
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

// What the XDK's headers ask of the compiler: an x64 Windows one
#define _WIN32 1
#define _WIN64 1
#define _M_X64 100
#define _M_AMD64 100
#define _AMD64_ 1
#ifndef _MSC_VER
#define _MSC_VER 1300
#endif
#define _INTEGRAL_MAX_BITS 64
