/* JSRF Decompilation: MUSASHI/MatrixStack.asm, for the 64-bit and Linux builds: Smilebit's matrix stack, written in
   x86 assembly, as C++ with real pointers. Each function does what the assembly does, in the same order of
   floating-point operations: the packed ones with SSE intrinsics as the assembly has them (a row of a matrix is
   one __m128, a coefficient is splatted over four lanes and multiplied into a row; the sums add in the same
   order), the scalar ones in float. The Pentium III's rcpss and rsqrtss are piii.h's. The x87 loads and stores of
   a float (LookAt, GetTranslate, SetTranslate) move the value unchanged, so they are float copies here.

   The matrices are rows of four floats, 16 floats a matrix; the stack's top is **g_lplpCurrentMatrix, which
   PushMatrix and PopMatrix move by 16 floats. Rotate uses the first matrix of the stack's base as its scratch
   space, and LookAt the statically allocated matrix g_lpMMatrixLookAt and g_MMatrixScratchVectors. */

#include <xtl.h>
#include <xmmintrin.h>
#include <string.h>
#include "MMatrix.hpp"
#include "MMath.hpp"
#include "piii.h"   // the Pentium III's rcpss and rsqrtss (x64/include)

extern float g_MMatrixScratchVectors[2][4];   // MUSASHI/MMatrix.cpp
extern float const g_fThrees[];   // MUSASHI/MMatrix.cpp
extern float * g_lpMatrixStackBase;   // MUSASHI/MMatrix.cpp
extern float * * g_lplpCurrentMatrix;   // MUSASHI/MMatrix.cpp

#define S g_MMatrixScratchVectors

static inline float * CurrentMatrix() { return *g_lplpCurrentMatrix; }
static inline __m128 Row(const float * m, int row) { return _mm_loadu_ps(m + row * 4); }
static inline void SetRow(float * m, int row, __m128 v) { _mm_storeu_ps(m + row * 4, v); }
static inline __m128 Splat(float f) { return _mm_set1_ps(f); }

// The sine and cosine of a 16-bit angle: the table's pair at byte offset (angle >> 1) & 0x7ff8
static inline const MGLSINCOS * SinCosOf(int angle) {
	return (const MGLSINCOS *)((const char *)s_lpSinCosTable + ((angle >> 1) & 0x7ff8));
}

// The matrix as the identity, its rows 0 to 2 (the rotation, with the zeros of the last column), or all four
static inline void SetIdentityRotation(float * m) {
	m[0] = 1.0f; m[1] = 0.0f; m[2] = 0.0f; m[3] = 0.0f;
	m[4] = 0.0f; m[5] = 1.0f; m[6] = 0.0f; m[7] = 0.0f;
	m[8] = 0.0f; m[9] = 0.0f; m[10] = 1.0f; m[11] = 0.0f;
}

// Address: 0x001BA8A0
// Replace the top of the stack with an identity matrix
void __cdecl IdentityMatrix() {
	float * m = CurrentMatrix();
	SetIdentityRotation(m);
	m[12] = 0.0f; m[13] = 0.0f; m[14] = 0.0f; m[15] = 1.0f;
}

// Address: 0x001BA8F0
// Replace the top of the stack with the given matrix
void __fastcall LoadMatrix(float * p0) {
	float * m = CurrentMatrix();
	__m128 r0 = Row(p0, 0), r1 = Row(p0, 1), r2 = Row(p0, 2), r3 = Row(p0, 3);
	SetRow(m, 0, r0); SetRow(m, 1, r1); SetRow(m, 2, r2); SetRow(m, 3, r3);
}

// Address: 0x001BA950
// Copy the top of the matrix stack to out
void __fastcall StoreMatrix(float * p0) {
	float * m = CurrentMatrix();
	__m128 r0 = Row(m, 0), r1 = Row(m, 1), r2 = Row(m, 2), r3 = Row(m, 3);
	SetRow(p0, 0, r0); SetRow(p0, 1, r1); SetRow(p0, 2, r2); SetRow(p0, 3, r3);
}

// Address: 0x001BA9B0
float * __cdecl GetCurrentMatrixPointer() {
	return CurrentMatrix();
}

// Address: 0x001BA9C0
// Push a new matrix onto the stack, a copy of the previous top
void __fastcall PushMatrix() {
	float * __ptr32 * slot = g_lplpCurrentMatrix;   // a 32-bit slot, whose own pointer the offset builds convert (build.py X64_REWRITES)
	float * m = *slot;
	float * pushed = m + 16;
	*slot = pushed;
	__m128 r0 = Row(m, 0), r1 = Row(m, 1), r2 = Row(m, 2), r3 = Row(m, 3);
	SetRow(pushed, 0, r0); SetRow(pushed, 1, r1); SetRow(pushed, 2, r2); SetRow(pushed, 3, r3);
}

// Address: 0x001BAA00
// Push an identity matrix onto the stack
void __cdecl PushIdentityMatrix() {
	float * __ptr32 * slot = g_lplpCurrentMatrix;   // a 32-bit slot, whose own pointer the offset builds convert (build.py X64_REWRITES)
	float * m = *slot + 16;
	*slot = m;
	SetIdentityRotation(m);
	m[12] = 0.0f; m[13] = 0.0f; m[14] = 0.0f; m[15] = 1.0f;
}

// Address: 0x001BAA50
// Remove the top of the matrix stack
void __fastcall PopMatrix() {
	float * __ptr32 * slot = g_lplpCurrentMatrix;   // a 32-bit slot, whose own pointer the offset builds convert (build.py X64_REWRITES)
	*slot = *slot - 16;
}

// Address: 0x001BAA60
// Set the translation of the current matrix to (x, y, z) taken through the matrix: row 3 + x * row 0 + (y * row 1 +
// z * row 2)
void __cdecl SetTranslateTransformed(float p0, float p1, float p2) {
	float * m = CurrentMatrix();
	__m128 x = _mm_mul_ps(Splat(p0), Row(m, 0));
	__m128 y = _mm_mul_ps(Splat(p1), Row(m, 1));
	__m128 z = _mm_mul_ps(Splat(p2), Row(m, 2));
	x = _mm_add_ps(x, Row(m, 3));
	y = _mm_add_ps(y, z);
	SetRow(m, 3, _mm_add_ps(x, y));
}

// Address: 0x001BAAA0
void __fastcall SetTranslateTransformedCoord(float * p0) {
	float * m = CurrentMatrix();
	__m128 x = Splat(p0[0]), y = Splat(p0[1]), z = Splat(p0[2]);
	x = _mm_mul_ps(x, Row(m, 0));
	y = _mm_mul_ps(y, Row(m, 1));
	z = _mm_mul_ps(z, Row(m, 2));
	x = _mm_add_ps(x, Row(m, 3));
	y = _mm_add_ps(y, z);
	SetRow(m, 3, _mm_add_ps(x, y));
}

// Address: 0x001BAAE0
// Subtract v taken through the matrix from the translation: row 3 - x * row 0 - (y * row 1 + z * row 2)
void __fastcall TranslateTransformed(float * p0) {
	float * m = CurrentMatrix();
	__m128 x = Splat(p0[0]), y = Splat(p0[1]), z = Splat(p0[2]);
	x = _mm_mul_ps(x, Row(m, 0));
	y = _mm_mul_ps(y, Row(m, 1));
	z = _mm_mul_ps(z, Row(m, 2));
	__m128 t = Row(m, 3);
	t = _mm_sub_ps(t, x);
	y = _mm_add_ps(y, z);
	SetRow(m, 3, _mm_sub_ps(t, y));
}

// Address: 0x001BAB20
// Apply the matrix to v and store the result in out. A null v is the zero vector: the translation.
void __fastcall TransformVertex(float * p0, float * p1) {
	float * m = CurrentMatrix();
	if (p1 == NULL) {
		float x = m[12], y = m[13], z = m[14];
		p0[0] = x; p0[1] = y; p0[2] = z;
		return;
	}
	__m128 x = Splat(p1[0]), y = Splat(p1[1]), z = Splat(p1[2]);
	x = _mm_mul_ps(x, Row(m, 0));
	y = _mm_mul_ps(y, Row(m, 1));
	z = _mm_mul_ps(z, Row(m, 2));
	x = _mm_add_ps(x, Row(m, 3));
	y = _mm_add_ps(y, z);
	x = _mm_add_ps(x, y);
	_mm_store_ss(p0 + 0, x);
	_mm_store_ss(p0 + 1, _mm_shuffle_ps(x, x, 0x55));
	_mm_store_ss(p0 + 2, _mm_shuffle_ps(x, x, 0xaa));
}

// Address: 0x001BABA0
// Transform n 3D vectors from the src member to the dst member: four floats a vertex are written (the last one is
// the matrix's own, 1 for an affine one), the members stepping by their strides in bytes. The assembly counts n
// down before it tests, so that 0 is 2^32 vertices.
void __fastcall TransformVertices(MGLTRANSFORMVERTICES * p0, DWORD p1) {
	char * dst = (char *)p0->m_lpfDst;
	const char * src = (const char *)p0->m_lpfSrc;
	INT_PTR dstStride = (int)(size_t)p0->m_lpfDstStrideBytes;
	INT_PTR srcStride = (int)(size_t)p0->m_lpfSrcStrideBytes;
	const float * m = CurrentMatrix();
	DWORD n = p1;
	do {
		const float * v = (const float *)src;
		__m128 x = Splat(v[0]), y = Splat(v[1]), z = Splat(v[2]);
		x = _mm_mul_ps(x, Row(m, 0));
		y = _mm_mul_ps(y, Row(m, 1));
		z = _mm_mul_ps(z, Row(m, 2));
		x = _mm_add_ps(x, Row(m, 3));
		y = _mm_add_ps(y, z);
		x = _mm_add_ps(x, y);
		_mm_storeu_ps((float *)dst, x);
		src += srcStride;
		dst += dstStride;
	} while (--n != 0);
}

// Address: 0x001BAC00
// Apply the linear part of the current matrix to v, storing the result in out
void __fastcall TransformNormal(float * p0, float * p1) {
	float * m = CurrentMatrix();
	__m128 x = Splat(p1[0]), y = Splat(p1[1]), z = Splat(p1[2]);
	x = _mm_mul_ps(x, Row(m, 0));
	y = _mm_mul_ps(y, Row(m, 1));
	z = _mm_mul_ps(z, Row(m, 2));
	x = _mm_add_ps(x, y);
	x = _mm_add_ps(x, z);
	_mm_store_ss(p0 + 0, x);
	_mm_store_ss(p0 + 1, _mm_shuffle_ps(x, x, 0x55));
	_mm_store_ss(p0 + 2, _mm_shuffle_ps(x, x, 0xaa));
}

// Address: 0x001BAC50
// Rotate the current matrix by three 16-bit angles (about z, then y, then x)
void __fastcall RotateCoord(int * p0, int p1) {
	int ax = p0[0], ay = p0[1], az = p0[2];
	RotateZ(az);
	RotateY(ay);
	RotateX(ax);
}

// Address: 0x001BAC70
// Rotate the current matrix by the given 16-bit angle about the axis (Rodrigues' formula). The stack's base
// holds the rotation as it is made (its first matrix), and the cosine goes to scratchVectors[0][0]. The four
// floats read at the rotation are its axis and its angle as a bit pattern, so the fourth lane is nonsense that is
// written to the base's last column, as the assembly does.
void __fastcall Rotate(MGLROTATE * p0) {
	const D3DVECTOR4 * one = g_lpMMatrix1Vector;
	const MGLSINCOS * sc = SinCosOf(p0->angle);
	float cs = sc->cos, sn = sc->sin;
	float * b = g_lpMatrixStackBase;
	S[0][0] = cs;

	__m128 oneMinusCos = _mm_loadu_ps(&one->x);
	__m128 axis = _mm_loadu_ps((const float *)p0);
	__m128 sine = Splat(sn);
	oneMinusCos = _mm_sub_ps(oneMinusCos, Splat(cs));
	sine = _mm_mul_ps(sine, axis);
	oneMinusCos = _mm_mul_ps(oneMinusCos, axis);
	SetRow(b, 3, sine);
	__m128 ax = _mm_shuffle_ps(axis, axis, 0x00), ay = _mm_shuffle_ps(axis, axis, 0x55), az = _mm_shuffle_ps(axis, axis, 0xaa);
	ax = _mm_mul_ps(ax, oneMinusCos);
	ay = _mm_mul_ps(ay, oneMinusCos);
	az = _mm_mul_ps(az, oneMinusCos);
	SetRow(b, 0, ax);
	SetRow(b, 1, ay);
	SetRow(b, 2, az);

	float * m = CurrentMatrix();
	__m128 a, c, d;
	a = Splat(b[0] + S[0][0]);
	c = Splat(b[1] + b[14]);
	d = Splat(b[2] - b[13]);
	a = _mm_mul_ps(a, Row(m, 0));
	c = _mm_mul_ps(c, Row(m, 1));
	d = _mm_mul_ps(d, Row(m, 2));
	a = _mm_add_ps(a, c);
	a = _mm_add_ps(a, d);

	__m128 e, f, g;
	e = Splat(b[4] - b[14]);
	f = Splat(b[5] + S[0][0]);
	g = Splat(b[6] + b[12]);
	e = _mm_mul_ps(e, Row(m, 0));
	f = _mm_mul_ps(f, Row(m, 1));
	g = _mm_mul_ps(g, Row(m, 2));
	e = _mm_add_ps(e, f);
	e = _mm_add_ps(e, g);

	__m128 h, i, j;
	h = Splat(b[8] + b[13]);
	i = Splat(b[9] - b[12]);
	j = Splat(b[10] + S[0][0]);
	h = _mm_mul_ps(h, Row(m, 0));
	i = _mm_mul_ps(i, Row(m, 1));
	j = _mm_mul_ps(j, Row(m, 2));
	h = _mm_add_ps(h, i);
	h = _mm_add_ps(h, j);

	SetRow(m, 0, a);
	SetRow(m, 1, e);
	SetRow(m, 2, h);
}

// Address: 0x001BADB0
// Multiply m and the matrix at the top of the stack, replacing the latter: each row of m (a, b, c) makes
// a * row 0 + b * row 1 + c * row 2 of the old top, the translation row also + d * row 3
void __fastcall MultiMatrix(float * p0) {
	float * m = CurrentMatrix();
	__m128 r0 = Row(m, 0), r1 = Row(m, 1), r2 = Row(m, 2), r3 = Row(m, 3);
	for (int k = 0; k < 3; k++) {
		__m128 x = Splat(p0[k * 4 + 0]), y = Splat(p0[k * 4 + 1]), z = Splat(p0[k * 4 + 2]);
		x = _mm_mul_ps(x, r0);
		y = _mm_mul_ps(y, r1);
		z = _mm_mul_ps(z, r2);
		x = _mm_add_ps(x, y);
		x = _mm_add_ps(x, z);
		SetRow(m, k, x);
	}
	__m128 x = Splat(p0[12]), y = Splat(p0[13]), z = Splat(p0[14]), w = Splat(p0[15]);
	x = _mm_mul_ps(x, r0);
	y = _mm_mul_ps(y, r1);
	z = _mm_mul_ps(z, r2);
	w = _mm_mul_ps(w, r3);
	x = _mm_add_ps(x, y);
	z = _mm_add_ps(z, w);
	x = _mm_add_ps(x, z);
	SetRow(m, 3, x);
}

// Address: 0x001BAE90
// Multiply the matrix at the top of the stack and m, replacing the former (MultiMatrix with the order swapped): each
// row of the old top (a, b, c) makes a * row 0 + b * row 1 + c * row 2 of m, the translation row also + d * row 3
void __fastcall MultiMatrixReverse(float * p0) {
	float * m = CurrentMatrix();
	__m128 r0 = Row(p0, 0), r1 = Row(p0, 1), r2 = Row(p0, 2), r3 = Row(p0, 3);
	for (int k = 0; k < 3; k++) {
		__m128 x = Splat(m[k * 4 + 0]), y = Splat(m[k * 4 + 1]), z = Splat(m[k * 4 + 2]);
		x = _mm_mul_ps(x, r0);
		y = _mm_mul_ps(y, r1);
		z = _mm_mul_ps(z, r2);
		x = _mm_add_ps(x, y);
		x = _mm_add_ps(x, z);
		SetRow(m, k, x);
	}
	__m128 x = Splat(m[12]), y = Splat(m[13]), z = Splat(m[14]), w = Splat(m[15]);
	x = _mm_mul_ps(x, r0);
	y = _mm_mul_ps(y, r1);
	z = _mm_mul_ps(z, r2);
	w = _mm_mul_ps(w, r3);
	x = _mm_add_ps(x, y);
	z = _mm_add_ps(z, w);
	x = _mm_add_ps(x, z);
	SetRow(m, 3, x);
}

// The matrix of g_lpMMatrixLookAt: nine of its floats set (the others kept), then multiplied into the current one
static void LookAtRotation(float a, float b, float c, float d, float e, float f, float g, float h, float i) {
	float * l = g_lpMMatrixLookAt;
	l[0] = a; l[1] = b; l[2] = c;
	l[4] = d; l[5] = e; l[6] = f;
	l[8] = g; l[9] = h; l[10] = i;
	MultiMatrixReverse(l);
}

// Address: 0x001BAF70
// Subtracts from from the translation of the current matrix, then multiplies in two or three rotations made in
// g_lpMMatrixLookAt (which turn the direction to - from toward an axis, by the Pentium III's reciprocal square
// roots of the squares, kept in the scratch vectors), then the angle about z
void __fastcall LookAt(float * p0, float * p1, int p2) {
	float * m = CurrentMatrix();
	{
		float x = m[12], y = m[13], z = m[14];
		x = x - p0[0];
		y = y - p0[1];
		z = z - p0[2];
		m[12] = x; m[13] = y; m[14] = z;
	}
	float dx = p1[0] - p0[0], dy = p1[1] - p0[1], dz = p1[2] - p0[2];
	S[1][2] = dx; S[0][1] = dy; S[1][0] = dz;
	float xx = dx * dx, yy = dy * dy, zz = dz * dz;
	S[1][3] = xx; S[0][2] = yy; S[1][1] = zz;

	float r = PiiiRsqrt(xx + zz);
	if (!(r > g_fThrees[0])) {
		// the direction turns about y first
		S[0][3] = PiiiRcp(r);
		float u = r * S[1][2], w = r * S[1][0];
		LookAtRotation(w, 0.0f, u, 0.0f, 1.0f, 0.0f, -u, 0.0f, w);
		float t = S[1][3];
		t = t + S[0][2];
		t = t + S[1][1];
		float r2 = PiiiRsqrt(t);
		float v = r2 * S[0][1], q = r2 * S[0][3];
		LookAtRotation(1.0f, 0.0f, 0.0f, 0.0f, q, v, 0.0f, -v, q);
	} else {
		// the direction turns about x first, from the squares of y and z
		r = PiiiRsqrt(yy + zz);
		S[0][3] = PiiiRcp(r);
		float u = r * S[0][1], w = r * S[1][0];
		LookAtRotation(1.0f, 0.0f, 0.0f, 0.0f, w, u, 0.0f, -u, w);
		float t = S[1][3];
		t = t + S[0][2];
		t = t + S[1][1];
		float r2 = PiiiRsqrt(t);
		float v = r2 * S[1][2], q = r2 * S[0][3];
		LookAtRotation(q, 0.0f, v, 0.0f, 1.0f, 0.0f, -v, 0.0f, q);
	}

	if (p2 == 0)
		return;
	const MGLSINCOS * sc = SinCosOf(p2);
	float sn = sc->sin, cs = sc->cos;
	float * l = g_lpMMatrixLookAt;
	l[2] = 0.0f; l[6] = 0.0f; l[8] = 0.0f; l[9] = 0.0f; l[10] = 1.0f;
	l[0] = cs;
	l[5] = cs;
	l[4] = sn;
	l[1] = -sn;
	MultiMatrixReverse(l);
}

// Address: 0x001BB230
// Scale the current matrix by the given value in each dimension
void __cdecl Scale(float p0, float p1, float p2) {
	float * m = CurrentMatrix();
	__m128 x = Splat(p0), y = Splat(p1), z = Splat(p2);
	x = _mm_mul_ps(x, Row(m, 0));
	y = _mm_mul_ps(y, Row(m, 1));
	z = _mm_mul_ps(z, Row(m, 2));
	SetRow(m, 0, x); SetRow(m, 1, y); SetRow(m, 2, z);
}

// Address: 0x001BB270
void __fastcall ScaleCoord(float * p0) {
	float * m = CurrentMatrix();
	__m128 x = Splat(p0[0]), y = Splat(p0[1]), z = Splat(p0[2]);
	x = _mm_mul_ps(x, Row(m, 0));
	y = _mm_mul_ps(y, Row(m, 1));
	z = _mm_mul_ps(z, Row(m, 2));
	SetRow(m, 0, x); SetRow(m, 1, y); SetRow(m, 2, z);
}

// Address: 0x001BB2B0
// Scale the current matrix's three rows by the given value
void __cdecl ProportionalScale(float p0) {
	float * m = CurrentMatrix();
	__m128 x = Splat(p0), y = x, z = x;
	x = _mm_mul_ps(x, Row(m, 0));
	y = _mm_mul_ps(y, Row(m, 1));
	z = _mm_mul_ps(z, Row(m, 2));
	SetRow(m, 0, x); SetRow(m, 1, y); SetRow(m, 2, z);
}

// Address: 0x001BB2E0
// Rotate the current matrix by the given 16-bit angle about the x-axis: row 1 = cos * row 1 + sin * row 2, row 2 =
// cos * row 2 - sin * row 1. Zero is no rotation.
void __fastcall RotateX(int p0) {
	if (p0 == 0)
		return;
	const MGLSINCOS * sc = SinCosOf(p0);
	float * m = CurrentMatrix();
	__m128 cs = Splat(sc->cos), sn = Splat(sc->sin);
	__m128 cs2 = cs, sn2 = sn;
	cs = _mm_mul_ps(cs, Row(m, 1));
	sn = _mm_mul_ps(sn, Row(m, 2));
	cs2 = _mm_mul_ps(cs2, Row(m, 2));
	sn2 = _mm_mul_ps(sn2, Row(m, 1));
	cs = _mm_add_ps(cs, sn);
	cs2 = _mm_sub_ps(cs2, sn2);
	SetRow(m, 1, cs);
	SetRow(m, 2, cs2);
}

// Address: 0x001BB330
// About the y-axis: row 0 = cos * row 0 - sin * row 2, row 2 = cos * row 2 + sin * row 0
void __fastcall RotateY(int p0) {
	if (p0 == 0)
		return;
	const MGLSINCOS * sc = SinCosOf(p0);
	float * m = CurrentMatrix();
	__m128 cs = Splat(sc->cos), sn = Splat(sc->sin);
	__m128 cs2 = cs, sn2 = sn;
	cs = _mm_mul_ps(cs, Row(m, 0));
	sn = _mm_mul_ps(sn, Row(m, 2));
	cs2 = _mm_mul_ps(cs2, Row(m, 2));
	sn2 = _mm_mul_ps(sn2, Row(m, 0));
	cs = _mm_sub_ps(cs, sn);
	cs2 = _mm_add_ps(cs2, sn2);
	SetRow(m, 0, cs);
	SetRow(m, 2, cs2);
}

// Address: 0x001BB380
// About the z-axis: row 0 = cos * row 0 + sin * row 1, row 1 = cos * row 1 - sin * row 0
void __fastcall RotateZ(int p0) {
	if (p0 == 0)
		return;
	const MGLSINCOS * sc = SinCosOf(p0);
	float * m = CurrentMatrix();
	__m128 cs = Splat(sc->cos), sn = Splat(sc->sin);
	__m128 cs2 = cs, sn2 = sn;
	cs = _mm_mul_ps(cs, Row(m, 0));
	sn = _mm_mul_ps(sn, Row(m, 1));
	cs2 = _mm_mul_ps(cs2, Row(m, 1));
	sn2 = _mm_mul_ps(sn2, Row(m, 0));
	cs = _mm_add_ps(cs, sn);
	cs2 = _mm_sub_ps(cs2, sn2);
	SetRow(m, 0, cs);
	SetRow(m, 1, cs2);
}

// Address: 0x001BB3D0
// Set the non-translation part of the current matrix (its first three rows) to the identity
void __cdecl IdentityRotate() {
	SetIdentityRotation(CurrentMatrix());
}

// Address: 0x001BB410
// Pull the translation vector from the current matrix
void __fastcall GetTranslate(float * p0) {
	const float * m = CurrentMatrix();
	float x = m[12], y = m[13], z = m[14];
	p0[0] = x; p0[1] = y; p0[2] = z;
}

// Address: 0x001BB430
// Set the translation part of the current matrix (the zero vector for null)
void __fastcall SetTranslate(float * p0) {
	float * m = CurrentMatrix();
	if (p0 == NULL) {
		m[12] = 0.0f; m[13] = 0.0f; m[14] = 0.0f;
		return;
	}
	float x = p0[0], y = p0[1], z = p0[2];
	m[12] = x; m[13] = y; m[14] = z;
}

// One step of InverseMatrix's elimination: row k of the matrix, its lanes in the order the shuffle gives, is made
// -(its first lane * pivot) from its other lanes and zero, and put back in the order it came
template <int ORDER>
static inline void Eliminate(float * m, int k, __m128 pivot, __m128 zero) {
	__m128 row = _mm_shuffle_ps(Row(m, k), Row(m, k), ORDER);
	__m128 first = _mm_shuffle_ps(row, row, 0);
	row = _mm_move_ss(row, zero);
	first = _mm_mul_ps(first, pivot);
	row = _mm_sub_ps(row, first);
	SetRow(m, k, _mm_shuffle_ps(row, row, ORDER));
}

// The pivot row of the elimination: the row in the order the shuffle gives, scaled by the Pentium III's reciprocal
// of its first lane, which replaces that lane
template <int ORDER>
static inline __m128 Pivot(__m128 row) {
	row = _mm_shuffle_ps(row, row, ORDER);
	__m128 r = Splat(PiiiRcp(_mm_cvtss_f32(row)));
	row = _mm_mul_ps(row, r);
	return _mm_move_ss(row, r);
}

// Address: 0x001BB460
// Invert the current matrix in place, by Gauss-Jordan elimination on three lane orders (the Pentium III's reciprocals
// for the pivots, so the result is an estimate)
void __cdecl InverseMatrix() {
	float * m = CurrentMatrix();
	__m128 zero = _mm_setzero_ps();

	__m128 p = Pivot<0xe4>(Row(m, 0));
	SetRow(m, 0, p);
	Eliminate<0xe4>(m, 1, p, zero);
	Eliminate<0xe4>(m, 2, p, zero);
	Eliminate<0xe4>(m, 3, p, zero);

	p = Pivot<0xe1>(Row(m, 1));
	Eliminate<0xe1>(m, 0, p, zero);
	Eliminate<0xe1>(m, 2, p, zero);
	Eliminate<0xe1>(m, 3, p, zero);
	SetRow(m, 1, _mm_shuffle_ps(p, p, 0xe1));

	p = Pivot<0xc6>(Row(m, 2));
	Eliminate<0xc6>(m, 0, p, zero);
	Eliminate<0xc6>(m, 1, p, zero);
	Eliminate<0xc6>(m, 3, p, zero);
	SetRow(m, 2, _mm_shuffle_ps(p, p, 0xc6));
}

// Address: 0x001BB5E0
// Turn the current matrix into its transpose
void __cdecl TransposeMatrix() {
	float * m = CurrentMatrix();
	for (int i = 0; i < 4; i++) {
		for (int j = i + 1; j < 4; j++) {
			float a = m[i * 4 + j], b = m[j * 4 + i];
			m[j * 4 + i] = a;
			m[i * 4 + j] = b;
		}
	}
}

// Address: 0x001BB630
// Shift the current matrix's translation by a along its x, y or z axis: row 3 = a * row k + row 3
static inline void TranslateAlong(float a, int k) {
	float * m = CurrentMatrix();
	__m128 v = _mm_mul_ps(Splat(a), Row(m, k));
	SetRow(m, 3, _mm_add_ps(v, Row(m, 3)));
}

void __cdecl TranslateX(float p0) { TranslateAlong(p0, 0); }   // Address: 0x001BB630
void __cdecl TranslateY(float p0) { TranslateAlong(p0, 1); }   // Address: 0x001BB650
void __cdecl TranslateZ(float p0) { TranslateAlong(p0, 2); }   // Address: 0x001BB670
