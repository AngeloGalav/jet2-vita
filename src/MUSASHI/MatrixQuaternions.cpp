/* JSRF Decompilation: MUSASHI/MatrixQuaternions.asm, for the 64-bit and Linux builds: Smilebit's quaternion rotation
   and axis scales, written in x86 assembly, as C++ with real pointers. As in MatrixStack.cpp, the floating-point
   operations are the assembly's, in its order: the scalar ones in float, the packed ones with SSE intrinsics. */

#include <xtl.h>
#include <xmmintrin.h>
#include "MMatrix.hpp"

extern float * g_lpMatrixStackBase;   // MUSASHI/MMatrix.cpp
extern float * * g_lplpCurrentMatrix;   // MUSASHI/MMatrix.cpp

static inline __m128 Row(const float * m, int row) { return _mm_loadu_ps(m + row * 4); }
static inline void SetRow(float * m, int row, __m128 v) { _mm_storeu_ps(m + row * 4, v); }
static inline __m128 Splat(float f) { return _mm_set1_ps(f); }

// Address: 0x001BB7C0
// Rotate the current matrix by a quaternion (w, x, y, z): the rotation matrix it makes is built in the first
// matrix of the stack's base (nine of its floats, the others kept), and the current matrix's three rows become
// the rows of that matrix's combinations of them.
void __fastcall Quaternion(MGLQUATERNION * p0) {
	float * m = *g_lplpCurrentMatrix;
	float * b = g_lpMatrixStackBase;
	const float * q = (const float *)p0;

	// the diagonal: 1 - 2y^2 - 2z^2, 1 - 2z^2 - 2x^2, 1 - 2x^2 - 2y^2
	float x2 = q[1] * q[1], y2 = q[2] * q[2], z2 = q[3] * q[3];
	x2 = x2 + x2;
	y2 = y2 + y2;
	z2 = z2 + z2;
	float d0 = 1.0f, d1 = 1.0f, d2 = 1.0f;
	d0 = d0 - y2;
	d1 = d1 - z2;
	d2 = d2 - x2;
	d0 = d0 - z2;
	d1 = d1 - x2;
	d2 = d2 - y2;
	b[0] = d0;
	b[5] = d1;
	b[10] = d2;

	// the pairs about the diagonal: 2xy -+ 2wz, 2xz +- 2wy, 2yz -+ 2wx
	float w = q[0], x = q[1], y = q[2], z = q[3];
	float p = x * y, s = z * w;
	p = p + p;
	s = s + s;
	b[1] = p - s;
	b[4] = p + s;
	p = z * x;
	s = y * w;
	p = p + p;
	s = s + s;
	b[8] = p - s;
	b[2] = p + s;
	p = y * z;
	s = x * w;
	p = p + p;
	s = s + s;
	b[6] = p - s;
	b[9] = p + s;

	// the current matrix's rows 0 to 2, each as the combination of the old rows 0 to 2 the base's row gives
	__m128 r[3];
	for (int k = 0; k < 3; k++) {
		__m128 u = Splat(b[k * 4 + 0]), v = Splat(b[k * 4 + 1]), t = Splat(b[k * 4 + 2]);
		u = _mm_mul_ps(u, Row(m, 0));
		v = _mm_mul_ps(v, Row(m, 1));
		t = _mm_mul_ps(t, Row(m, 2));
		u = _mm_add_ps(u, v);
		u = _mm_add_ps(u, t);
		r[k] = u;
	}
	SetRow(m, 0, r[0]);
	SetRow(m, 1, r[1]);
	SetRow(m, 2, r[2]);
}

// Address: 0x001BB960
// Scale the current matrix's row 0, 1 or 2 (the x, y or z axis) by a
static inline void ScaleRow(float a, int k) {
	float * m = *g_lplpCurrentMatrix;
	SetRow(m, k, _mm_mul_ps(Splat(a), Row(m, k)));
}

void __cdecl ScaleX(float p0) { ScaleRow(p0, 0); }   // Address: 0x001BB960
void __cdecl ScaleY(float p0) { ScaleRow(p0, 1); }   // Address: 0x001BB980
void __cdecl ScaleZ(float p0) { ScaleRow(p0, 2); }   // Address: 0x001BB9A0
