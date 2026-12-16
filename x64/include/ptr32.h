/* Every pointer the game keeps is a native pointer of 64 bits: __ptr32, which Jet2 and src/ still write, is nothing. */
#ifndef PTR32_H
#define PTR32_H
#define __ptr32
#if defined(P32_LONG_IS_INT)
#define P32_SIZE p32_size_t   /* posix.h: size_t, named before long became int */
#elif defined(__SIZE_TYPE__)
#define P32_SIZE __SIZE_TYPE__
#else
#define P32_SIZE unsigned __int64
#endif
#ifdef __clang__
#define INLINE_EMITTED __attribute__((used)) inline
#else
#define INLINE_EMITTED inline
#endif
#ifdef __cplusplus
#include <stddef.h>
#include <type_traits>
#define PTR32(T) T *
template <class T> inline T ** OUT32(T ** p) { return p; }
struct OUTP { template <class F> F * operator*(F * p) const { return p; } };
template <class To> struct OUTCAST { template <class F> To operator*(F * p) const { return (To)p; } };
template <class F, class I> inline decltype(auto) OUT32_INT(I * slot, F && f) {
	void * tmp = (void *)(size_t)*slot;
	if constexpr (std::is_void<decltype(f(&tmp))>::value) { f(&tmp); *slot = (I)(size_t)tmp; }
	else { auto result = f(&tmp); *slot = (I)(size_t)tmp; return result; }
}
template <class F, class P> inline decltype(auto) OUT32_CALL(P * slot, F && f) { return f(slot); }
#ifndef P32_LONG_IS_INT
template <class F> inline decltype(auto) OUT32_CALLP(unsigned long * slot, F && f) = delete;
#endif
#ifndef P32_LONG_IS_INT
template <class F> inline decltype(auto) OUT32_CALLP(long * slot, F && f) = delete;
#endif
template <class F> inline decltype(auto) OUT32_CALLP(unsigned int * slot, F && f) = delete;
template <class F> inline decltype(auto) OUT32_CALLP(int * slot, F && f) = delete;
template <class F, class P> inline decltype(auto) OUT32_CALLP(P * slot, F && f) { return f(slot); }
struct P32P {
	template <class F> void ** operator*(F ** p) const { return (void **)p; }
#ifndef P32_LONG_IS_INT
	void ** operator*(unsigned long * p) const = delete;
#endif
	void ** operator*(unsigned int * p) const = delete;
};
template <class To> struct PPCAST {
	template <class F> To operator*(F ** p) const { return (To)p; }
	template <class F> To operator*(F * const * p) const { return (To)p; }
	template <class F> To operator*(F * p) const = delete;
#ifndef P32_LONG_IS_INT
	To operator*(unsigned long * p) const = delete;
#endif
#ifndef P32_LONG_IS_INT
	To operator*(long * p) const = delete;
#endif
	To operator*(unsigned int * p) const = delete;
	To operator*(int * p) const = delete;
};
template <class T> constexpr const T & P64(const T & v) { return v; }

#else
#define PTR32(T) T *
#endif
#endif
