/* Ptr32<T>: a pointer kept in four bytes, for the x64 build of Jet2.

The game keeps pointers in structures that are also laid out by other means than the compiler: read from the
game's files and relocated in place, read at fixed offsets by assembly translated with tools/asm2c.py. On x64
those fields have to stay four bytes. The x64 build links with /LARGEADDRESSAWARE:NO, so every address is below
2 GB and fits: a Ptr32 converts to and from T * and is used as one. It is trivial (no constructor of its own runs),
so it can sit in unions and in memory the game fills itself. */
#ifndef PTR32_H
#define PTR32_H

/* P32_SIZE: size_t, for the sound library's own declarations of memset and the like, which say unsigned int */
#if defined(P32_LONG_IS_INT)
#define P32_SIZE p32_size_t   /* posix.h: size_t, named before long became int */
#elif defined(__SIZE_TYPE__)
#define P32_SIZE __SIZE_TYPE__
#else
#define P32_SIZE unsigned __int64
#endif

/* INLINE_EMITTED: what build.py makes of the `inline` of a function defined at the top level of a file. clang
   emits the function whether its unit calls it or not, as other units may (build.py's X64_REWRITES). */
#ifdef __clang__
#define INLINE_EMITTED __attribute__((used)) inline
#else
#define INLINE_EMITTED inline
#endif

#ifdef __cplusplus
#include <stddef.h>
#include <type_traits>

template <class T> struct Ptr32 {
	unsigned int v;

	Ptr32() = default;
	Ptr32(T * p) : v((unsigned int)(size_t)p) {}
	Ptr32(decltype(nullptr)) : v(0) {}
	Ptr32 & operator=(T * p) { v = (unsigned int)(size_t)p; return *this; }
	operator T *() const { return (T *)(size_t)v; }
	T * operator->() const { return (T *)(size_t)v; }
	T * get() const { return (T *)(size_t)v; }
	Ptr32 & operator+=(ptrdiff_t n) { return *this = get() + n; }
	Ptr32 & operator-=(ptrdiff_t n) { return *this = get() - n; }
	Ptr32 & operator++() { return *this = get() + 1; }
	T * operator++(int) { T * p = get(); *this = p + 1; return p; }
	Ptr32 & operator--() { return *this = get() - 1; }
	T * operator--(int) { T * p = get(); *this = p - 1; return p; }
};

template <> struct Ptr32<void> {
	unsigned int v;

	Ptr32() = default;
	Ptr32(void * p) : v((unsigned int)(size_t)p) {}
	Ptr32(decltype(nullptr)) : v(0) {}
	Ptr32 & operator=(void * p) { v = (unsigned int)(size_t)p; return *this; }
	operator void *() const { return (void *)(size_t)v; }
	void * get() const { return (void *)(size_t)v; }
};

#define PTR32(T) Ptr32<T>

/* tools/x64rewrite.py makes the pointer members of the game's structures `T * __ptr32`. Their address is then a
   `T * __ptr32 *`, which a function that writes a T * cannot take:

   OUT32(&member) hands such a function a native pointer for the call and writes it back to the member when the
   call is over (a native T ** is passed through as it is). For a function that writes its result at once, not one
   that keeps the address to write later.

   PPCAST<T **>() * &x is the rewrite of the cast (T **)&x: the same cast, but refused by the compiler when x is a
   32-bit pointer, whose address a T ** would write eight bytes through. */
template <class T> struct Out32 {
	T * __ptr32 * dst;
	T * tmp;
	Out32(T * __ptr32 * d) : dst(d), tmp(*d) {}
	~Out32() { *dst = tmp; }
	template <class U> operator U **() { return (U **)&tmp; }
};
template <class T> inline T ** OUT32(T ** p) { return p; }
template <class T> inline Out32<T> OUT32(T * __ptr32 * p) { return Out32<T>(p); }

/* OUTP() * &x and OUTCAST<T **>() * &x: what build.py makes of the arguments `&x` and `(T **)&x` of the functions
   that write a pointer through one before they return (X64_OUT_FUNCTIONS): OUT32 for a 32-bit member, the
   argument as it is otherwise. */
struct OUTP {
	template <class F> F * operator*(F * p) const { return p; }
	template <class F> Out32<F> operator*(F * __ptr32 * p) const { return Out32<F>(p); }
};
template <class To> struct OUTCAST {
	template <class F> To operator*(F * p) const { return (To)p; }
	template <class F> Out32<F> operator*(F * __ptr32 * p) const { return Out32<F>(p); }
};

/* OUT32_CALL(&x, [&](auto o) { return f(..., o, ...); }): what build.py makes of a call of a function that writes
   a pointer through an argument &x before it returns (X64_OUT_FUNCTIONS). For a 32-bit member x the function is
   given a native pointer, and x is written from it as soon as the function returns (before the rest of the
   expression the call is in reads x); anything else is passed as it is. */
template <class F, class T> inline decltype(auto) OUT32_CALL(T * __ptr32 * slot, F && f) {
	T * tmp = *slot;
	if constexpr (std::is_void<decltype(f(&tmp))>::value) {
		f(&tmp);
		*slot = tmp;
	} else {
		auto result = f(&tmp);
		*slot = tmp;
		return result;
	}
}
template <class F, class P> inline decltype(auto) OUT32_CALL(P * slot, F && f) { return f(slot); }
#ifdef __clang__
/* clang: the address of a member reached through a 32-bit pointer, &p->x, is a 32-bit pointer itself (to MSVC it is
   a native one). Where x is a 32-bit pointer that address is a P32<P32<T>>, which is taken here as the native
   pointer to x it stands for. */
template <class T> using P32 = T * __ptr32;
template <class F, class T> inline decltype(auto) OUT32_CALL(const P32<P32<T>> & slot, F && f) {
	return OUT32_CALL((T * __ptr32 *)slot, (F &&)f);
}
#endif

/* OUT32_CALLP: the same for an argument the game cast to a pointer's pointer, (T **)&x: there x may also be a 32-bit
   integer the game keeps a pointer in, which is then given to the function as a native pointer too. */
template <class F, class I> inline decltype(auto) OUT32_INT(I * slot, F && f) {
	void * tmp = (void *)(size_t)*slot;
	if constexpr (std::is_void<decltype(f(&tmp))>::value) {
		f(&tmp);
		*slot = (I)(size_t)tmp;
	} else {
		auto result = f(&tmp);
		*slot = (I)(size_t)tmp;
		return result;
	}
}
template <class F, class T> inline decltype(auto) OUT32_CALLP(T * __ptr32 * slot, F && f) { return OUT32_CALL(slot, (F &&)f); }
// (where long is a name for int, posix.h, the two are one overload)
#ifndef P32_LONG_IS_INT
template <class F> inline decltype(auto) OUT32_CALLP(unsigned long * slot, F && f) { return OUT32_INT(slot, (F &&)f); }
template <class F> inline decltype(auto) OUT32_CALLP(long * slot, F && f) { return OUT32_INT(slot, (F &&)f); }
#endif
template <class F> inline decltype(auto) OUT32_CALLP(unsigned int * slot, F && f) { return OUT32_INT(slot, (F &&)f); }
template <class F> inline decltype(auto) OUT32_CALLP(int * slot, F && f) { return OUT32_INT(slot, (F &&)f); }
template <class F, class P> inline decltype(auto) OUT32_CALLP(P * slot, F && f) { return f(slot); }
#ifdef __clang__
// (the address of a member reached through a 32-bit pointer, as OUT32_CALL's above)
template <class F, class T> inline decltype(auto) OUT32_CALLP(const P32<P32<T>> & slot, F && f) {
	return OUT32_CALL((T * __ptr32 *)slot, (F &&)f);
}
#ifdef P32_LONG_IS_INT
template <class F> inline decltype(auto) OUT32_CALLP(const P32<unsigned int> & slot, F && f) { return OUT32_INT((unsigned int *)slot, (F &&)f); }
template <class F> inline decltype(auto) OUT32_CALLP(const P32<int> & slot, F && f) { return OUT32_INT((int *)slot, (F &&)f); }
#endif
#endif

/* P32P() * &x: an argument of a function that keeps the address it is given to write through later
   (X64_KEEP_FUNCTIONS), which takes a `void * __ptr32 *`: a 32-bit pointer's address as that, refused for a native
   pointer's, which a 32-bit write later would only half fill. */
struct P32P {
	template <class F> void * __ptr32 * operator*(F * __ptr32 * p) const { return (void * __ptr32 *)p; }
	template <class F> void * __ptr32 * operator*(F * p) const = delete;
#ifdef __clang__
	template <class F> void * __ptr32 * operator*(const P32<P32<F>> & p) const { return (void * __ptr32 *)p; }
#endif
	// a pointer the game keeps in a 32-bit integer
#ifndef P32_LONG_IS_INT
	void * __ptr32 * operator*(unsigned long * p) const { return (void * __ptr32 *)p; }
#endif
	void * __ptr32 * operator*(unsigned int * p) const { return (void * __ptr32 *)p; }
};

template <class To> struct PPCAST {
	// a native pointer's address: the cast as it is
	template <class F> To operator*(F ** p) const { return (To)p; }
	template <class F> To operator*(F * const * p) const { return (To)p; }
	// anything else, a structure or array whose first word is a pointer among them, holds a 32-bit one or none
	template <class F> To operator*(F * p) const = delete;
	template <class F> To operator*(F * __ptr32 * p) const = delete;
	// a 32-bit integer the game keeps a pointer in: eight bytes would be read or written through it
#ifndef P32_LONG_IS_INT
	To operator*(unsigned long * p) const = delete;
	To operator*(long * p) const = delete;
#endif
	To operator*(unsigned int * p) const = delete;
	To operator*(int * p) const = delete;
};

/* P64(p): what build.py makes of the operand of every delete and of every cast to a pointer: a 32-bit pointer as
   the native pointer it stands for, anything else as it is. MSVC needs neither. clang refuses to delete through a
   pointer of another address space, and it casts a 32-bit pointer to a base class down to a derived class without
   widening it (x64rewrite.py's pointer_cast_operands). */
#ifdef __clang__
template <class T> constexpr T * P64(T * const & p) { return p; }
template <class T> constexpr T * P64(T * __ptr32 const & p) { return p; }
template <class T> constexpr typename std::enable_if<!std::is_pointer<T>::value, const T &>::type P64(const T & v) { return v; }
#else
#define P64(p) (p)
#endif
#else
/* C: the address as a number; the C units read such fields through their own casts */
#define PTR32(T) unsigned int
#endif

#endif
