/* The experiment: every pointer the game keeps is a native pointer of 64 bits. */
#ifndef PTR32_H
#define PTR32_H
#define __ptr32
#if defined(__SIZE_TYPE__)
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
template <class F> inline decltype(auto) OUT32_CALLP(unsigned long * slot, F && f) = delete;
template <class F> inline decltype(auto) OUT32_CALLP(long * slot, F && f) = delete;
template <class F> inline decltype(auto) OUT32_CALLP(unsigned int * slot, F && f) = delete;
template <class F> inline decltype(auto) OUT32_CALLP(int * slot, F && f) = delete;
template <class F, class P> inline decltype(auto) OUT32_CALLP(P * slot, F && f) { return f(slot); }
struct P32P {
	template <class F> void ** operator*(F ** p) const { return (void **)p; }
	void ** operator*(unsigned long * p) const = delete;
	void ** operator*(unsigned int * p) const = delete;
};
template <class To> struct PPCAST {
	template <class F> To operator*(F ** p) const { return (To)p; }
	template <class F> To operator*(F * const * p) const { return (To)p; }
	template <class F> To operator*(F * p) const = delete;
	To operator*(unsigned long * p) const = delete;
	To operator*(long * p) const = delete;
	To operator*(unsigned int * p) const = delete;
	To operator*(int * p) const = delete;
};
template <class T> constexpr const T & P64(const T & v) { return v; }
/* The XDK's D3DResource::Data is 32 bits (the structure is shared with the host and the files' resource headers). The wide
   build serves the game's memory from the window 4 GB to 8 GB (host/lowmem.cpp), so the field holds the low half of an
   address and the upper half is the window's: a stand-in (build.py --wide patches D3D8.h to use it; host/xd3d.h's XAddr is its twin). */
struct D3DAddr {
	unsigned int v;
	template <class T> D3DAddr & operator=(T * p) { v = (unsigned int)(size_t)p; return *this; }
	template <class I, class = typename std::enable_if<std::is_integral<I>::value>::type> D3DAddr & operator=(I x) { v = (unsigned int)x; return *this; }
	operator size_t() const { return v ? 0x100000000ull | v : 0; }
	template <class T> operator T *() const { return (T *)(size_t)(size_t(*this)); }
};
#else
#define PTR32(T) T *
#endif
#endif
