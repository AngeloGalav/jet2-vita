// <intrin.h> for the Vita: x64/posix/intrin.h's, with the Xbox's SSE met by the Vita's NEON (sse2neon, whose
// headers x64/arm64 puts under Intel's names; build.py's includes). The interlocked ones are the compiler's
// atomics, 32 bits wide here as the game's counts are.
#pragma once

#include <stdint.h>

#if defined(__arm__)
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

static inline int P32InterlockedIncrement(int volatile * value) { return __sync_add_and_fetch(value, 1); }
static inline int P32InterlockedDecrement(int volatile * value) { return __sync_sub_and_fetch(value, 1); }
static inline int P32InterlockedExchange(int volatile * value, int to) { return __atomic_exchange_n(value, to, __ATOMIC_SEQ_CST); }
static inline int P32InterlockedExchangeAdd(int volatile * value, int by) { return __sync_fetch_and_add(value, by); }
static inline int P32InterlockedCompareExchange(int volatile * value, int to, int from) { return __sync_val_compare_and_swap(value, from, to); }
static inline void * P32InterlockedExchangePointer(void * volatile * value, void * to) { return __atomic_exchange_n(value, to, __ATOMIC_SEQ_CST); }
static inline void * P32InterlockedCompareExchangePointer(void * volatile * value, void * to, void * from) { return __sync_val_compare_and_swap(value, from, to); }

#define _InterlockedIncrement(value) P32InterlockedIncrement((int volatile *)(value))
#define _InterlockedDecrement(value) P32InterlockedDecrement((int volatile *)(value))
#define _InterlockedExchange(value, to) P32InterlockedExchange((int volatile *)(value), (to))
#define _InterlockedExchangeAdd(value, by) P32InterlockedExchangeAdd((int volatile *)(value), (by))
#define _InterlockedCompareExchange(value, to, from) P32InterlockedCompareExchange((int volatile *)(value), (to), (from))
#define _InterlockedExchangePointer(value, to) P32InterlockedExchangePointer((void * volatile *)(value), (to))
#define _InterlockedCompareExchangePointer(value, to, from) P32InterlockedCompareExchangePointer((void * volatile *)(value), (to), (from))

#define __nop() ((void)0)
