// <intrin.h> for the systems that are not Windows: the processor's vector instructions by Intel's names.
#pragma once
#if defined(__x86_64__)
#include <immintrin.h>
#elif defined(__aarch64__)
#include <sse2neon.h>
#include "../../x64/arm64/sse_x86.h"
#undef __int64   // sse2neon names MSVC's type, which clang -fms-extensions has as its own
#define __rdtsc _rdtsc   // sse2neon's: the system counter
#endif
