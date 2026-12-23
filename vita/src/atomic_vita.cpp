// The compiler's atomics as calls. With no pointer trusted to be aligned (build.py's -fmax-type-align=1) clang will not
// use the processor's ldrex and strex of its own accord, and calls libatomic, which vitasdk has not. An atomic is always
// aligned, whatever the game's data is, so here they are; this file alone is compiled without that flag.
#include <psp2/kernel/threadmgr.h>
#include <stddef.h>
#include <stdint.h>

namespace {

typedef uint8_t A1;
typedef uint16_t A2 __attribute__((aligned(2)));
typedef uint32_t A4 __attribute__((aligned(4)));
typedef uint64_t A8 __attribute__((aligned(8)));

template <class A> void Load(const volatile void * from, void * to) {
	A value = __atomic_load_n((const volatile A *)from, __ATOMIC_SEQ_CST);
	__builtin_memcpy(to, &value, sizeof value);
}
template <class A> void Store(volatile void * to, const void * from) {
	A value;
	__builtin_memcpy(&value, from, sizeof value);
	__atomic_store_n((volatile A *)to, value, __ATOMIC_SEQ_CST);
}
template <class A> void Exchange(volatile void * at, const void * from, void * old) {
	A value;
	__builtin_memcpy(&value, from, sizeof value);
	value = __atomic_exchange_n((volatile A *)at, value, __ATOMIC_SEQ_CST);
	__builtin_memcpy(old, &value, sizeof value);
}
template <class A> bool Compare(volatile void * at, void * expected, const void * from) {
	A was, value;
	__builtin_memcpy(&was, expected, sizeof was);
	__builtin_memcpy(&value, from, sizeof value);
	bool done = __atomic_compare_exchange_n((volatile A *)at, &was, value, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
	if (!done) __builtin_memcpy(expected, &was, sizeof was);
	return done;
}

}

#define BY_SIZE(call, ...) \
	switch (size) { \
	case 1: return call<A1>(__VA_ARGS__); \
	case 2: return call<A2>(__VA_ARGS__); \
	case 4: return call<A4>(__VA_ARGS__); \
	case 8: return call<A8>(__VA_ARGS__); \
	default: __builtin_trap(); \
	}

// (the names are builtins', which a program may not define but by another)
extern "C" {
void VitaLoad(size_t size, const volatile void * from, void * to, int) __asm__("__atomic_load");
void VitaLoad(size_t size, const volatile void * from, void * to, int) { BY_SIZE(Load, from, to) }
void VitaStore(size_t size, volatile void * to, const void * from, int) __asm__("__atomic_store");
void VitaStore(size_t size, volatile void * to, const void * from, int) { BY_SIZE(Store, to, from) }
void VitaExchange(size_t size, volatile void * at, const void * from, void * old, int) __asm__("__atomic_exchange");
void VitaExchange(size_t size, volatile void * at, const void * from, void * old, int) { BY_SIZE(Exchange, at, from, old) }
bool VitaCompare(size_t size, volatile void * at, void * expected, const void * from, int, int) __asm__("__atomic_compare_exchange");
bool VitaCompare(size_t size, volatile void * at, void * expected, const void * from, int, int) { BY_SIZE(Compare, at, expected, from) }
}

// The first use of a function's static, made once whoever comes: the C++ library's own is built for one thread, and
// throws when a second comes while the first is making it (two threads waiting for their first blank ended the game so).
// The guard's first byte is what the compiled code looks at itself: 1 once it is made. The second is ours: being made.
extern "C" int __cxa_guard_acquire(int * guard) {
	for (;;) {
		int is = __atomic_load_n(guard, __ATOMIC_ACQUIRE);
		if (is & 1) return 0;
		if (!is && __atomic_compare_exchange_n(guard, &is, 0x100, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return 1;
		if (is & 0x100) sceKernelDelayThread(50);
	}
}
extern "C" void __cxa_guard_release(int * guard) { __atomic_store_n(guard, 1, __ATOMIC_RELEASE); }
extern "C" void __cxa_guard_abort(int * guard) { __atomic_store_n(guard, 0, __ATOMIC_RELEASE); }
