/* The functions of Jet2's MUSASHI/MeshLists.cpp that Smilebit wrote in SSE assembly, as C++ for the x64 build, with
   SSE intrinsics where the original is packed SSE (the same operations in the same order, so every result is the
   same float; rsqrtss as the Pentium III's, piii.h), real pointers and types. build.py puts each in place of Jet2's
   function of the same name.

   The loops end when a count of vertices, rows or segments is used up. The original counted down from the count
   after the first pass, so a count of 0 (and, for the rows of CopyRows and the points of the outline edges, a count
   of 1) made it run 2^32 times: no caller passes one. */

#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
#include "piii.h"       // the Pentium III's rcpss and rsqrtss (x64/include)
#include "MMatrix.hpp"  // SMMatrixExport and MGLSINCOS: the types of the matrix library's slot and sine table

// The matrix library's slot of the current matrix, as it declares it
typedef decltype(((SMMatrixExport *)0)->m_lplpCurrentMatrix) MeshMatrixSlot;

// The 16 bytes at p as four floats, aligned as the original's movaps needed
static inline __m128 MeshLoad(const void * p) { return _mm_load_ps((const float *)p); }

// The x of a vector in all four lanes
static inline __m128 MeshSplat(const float * p) { return _mm_set1_ps(*p); }

// The first three lanes of v to three floats at p (the fourth float of the vertex is not ours to write)
static inline void MeshStore3(void * p, __m128 v) {
	float * f = (float *)p;
	_mm_store_ss(f, v);
	_mm_store_ss(f + 1, _mm_shuffle_ps(v, v, 1));
	_mm_store_ss(f + 2, _mm_shuffle_ps(v, v, 2));
}

// The point v (x, y, z) moved by the 4x4 matrix m of four rows of 16 bytes: (x * row0 + row3) + (y * row1 + z * row2)
static inline __m128 MeshPoint(const float * v, const BYTE * m) {
	__m128 x = _mm_mul_ps(MeshSplat(v), MeshLoad(m));
	__m128 y = _mm_mul_ps(MeshSplat(v + 1), MeshLoad(m + 0x10));
	__m128 z = _mm_mul_ps(MeshSplat(v + 2), MeshLoad(m + 0x20));
	x = _mm_add_ps(x, MeshLoad(m + 0x30));
	y = _mm_add_ps(y, z);
	return _mm_add_ps(x, y);
}

// The direction v turned by the matrix m, without its translation: (x * row0 + y * row1) + z * row2
static inline __m128 MeshDirection(const float * v, const BYTE * m) {
	__m128 x = _mm_mul_ps(MeshSplat(v), MeshLoad(m));
	__m128 y = _mm_mul_ps(MeshSplat(v + 1), MeshLoad(m + 0x10));
	__m128 z = _mm_mul_ps(MeshSplat(v + 2), MeshLoad(m + 0x20));
	return _mm_add_ps(_mm_add_ps(x, y), z);
}

// The 0x30 bytes of one outline segment: the corner `c` - h and c + h, with the vector m between them
static inline void MeshSegment(BYTE * d, __m128 c, __m128 h, __m128 m) {
	__m128 low = _mm_sub_ps(c, h), high = _mm_add_ps(c, h);
	_mm_storel_pi((__m64 *)d, low);
	_mm_storeh_pi((__m64 *)(d + 8), low);
	_mm_storel_pi((__m64 *)(d + 0x10), m);
	_mm_storel_pi((__m64 *)(d + 0x18), high);
	_mm_storeh_pi((__m64 *)(d + 0x20), high);
	_mm_storeh_pi((__m64 *)(d + 0x28), m);
}

// The half width of a segment: scale * 0.5 in the first lane; swapped, in the second
static inline __m128 MeshHalf(float scale) { return _mm_mul_ss(_mm_set_ss(scale), _mm_set_ss(0.5f)); }
static inline __m128 MeshHalfSwapped(float scale) { __m128 h = MeshHalf(scale); return _mm_shuffle_ps(h, h, 0xE1); }

// Copies `rows` rows of 16 bytes from `source` (`stride` bytes apart) to `dest`, two at a time (an odd count starts with one)
void __cdecl CopyRows(void *dest, const void *source, UINT rows, int stride) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	if (rows & 1) {
		_mm_store_ps((float *)d, MeshLoad(s));
		s += stride;
		d += 0x10;
		rows--;
	}
	for (; rows != 0; rows -= 2) {
		__m128 a = MeshLoad(s);
		__m128 b = MeshLoad(s + stride);
		_mm_store_ps((float *)d, a);
		_mm_store_ps((float *)(d + 0x10), b);
		s += (ptrdiff_t)stride * 2;
		d += 0x20;
	}
}

// Writes the six corner pairs of one outline segment (centre `source` -+ `scale` * 0.5, the vector table[selector & 1] in the middle)
void __cdecl WriteOutlineSegment(float *dest, const float *source, UINT selector, const float *table, float scale) {
	__m128 m = MeshLoad((const BYTE *)table + ((selector & 1) << 4));
	MeshSegment((BYTE *)dest, MeshLoad(source), MeshHalf(scale), m);
}

void __cdecl WriteOutlineSegmentSwapped(float *dest, const float *source, UINT selector, const float *table, float scale) {
	__m128 m = MeshLoad((const BYTE *)table + ((selector & 1) << 4));
	MeshSegment((BYTE *)dest, MeshLoad(source), MeshHalfSwapped(scale), m);
}

// Like WriteOutlineSegment with table[0], which it then advances by table[1]
void __cdecl WriteOutlineSegmentAdvance(float *dest, const float *source, UINT selector, const float *table, float scale) {
	__m128 m = MeshLoad(table);
	MeshSegment((BYTE *)dest, MeshLoad(source), MeshHalf(scale), m);
	_mm_store_ps((float *)table, _mm_add_ps(m, MeshLoad((const BYTE *)table + 0x10)));
}

void __cdecl WriteOutlineSegmentAdvanceSwapped(float *dest, const float *source, UINT selector, const float *table, float scale) {
	__m128 m = MeshLoad(table);
	MeshSegment((BYTE *)dest, MeshLoad(source), MeshHalfSwapped(scale), m);
	_mm_store_ps((float *)table, _mm_add_ps(m, MeshLoad((const BYTE *)table + 0x10)));
}

// `count` outline segments, the middle vector alternating between table[0] and table[1]
void __cdecl WriteOutlineSegments(float *dest, const float *source, UINT count, int stride, const float *table, float scale) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	__m128 h = MeshHalf(scale);
	__m128 m[2] = { MeshLoad(table), MeshLoad((const BYTE *)table + 0x10) };
	for (UINT i = 0; i < count; i++) {
		MeshSegment(d, MeshLoad(s), h, m[i & 1]);
		s += stride;
		d += 0x30;
	}
}

void __cdecl WriteOutlineSegmentsSwapped(float *dest, const float *source, UINT count, int stride, const float *table, float scale) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	__m128 h = MeshHalfSwapped(scale);
	__m128 m[2] = { MeshLoad(table), MeshLoad((const BYTE *)table + 0x10) };
	for (UINT i = 0; i < count; i++) {
		MeshSegment(d, MeshLoad(s), h, m[i & 1]);
		s += stride;
		d += 0x30;
	}
}

// `count` outline segments, the middle vector table[0] advanced by table[1] after each
void __cdecl WriteOutlineSegmentsAdvance(float *dest, const float *source, UINT count, int stride, const float *table, float scale) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	__m128 h = MeshHalf(scale);
	__m128 m = MeshLoad(table);
	__m128 step = MeshLoad((const BYTE *)table + 0x10);
	for (UINT i = 0; i < count; i++) {
		MeshSegment(d, MeshLoad(s), h, m);
		m = _mm_add_ps(m, step);
		s += stride;
		d += 0x30;
	}
}

void __cdecl WriteOutlineSegmentsAdvanceSwapped(float *dest, const float *source, UINT count, int stride, const float *table, float scale) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	__m128 h = MeshHalfSwapped(scale);
	__m128 m = MeshLoad(table);
	__m128 step = MeshLoad((const BYTE *)table + 0x10);
	for (UINT i = 0; i < count; i++) {
		MeshSegment(d, MeshLoad(s), h, m);
		m = _mm_add_ps(m, step);
		s += stride;
		d += 0x30;
	}
}

// The outline of a polyline of `count` points: two segments (the point and the next one) for each of its count - 1 edges,
// the half width along x, or along y where the edge runs more in x than in y; the middle vectors table[0] and table[1]
void __cdecl WriteOutlineEdges(float *dest, const float *source, UINT count, int stride, const float *table, float scale) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	__m128 along = MeshHalf(scale), across = MeshHalfSwapped(scale);
	__m128 m0 = MeshLoad(table), m1 = MeshLoad((const BYTE *)table + 0x10);
	for (UINT i = 1; i < count; i++) {
		const float * p = (const float *)s;
		const float * q = (const float *)(s + stride);
		__m128 h = fabsf(q[0] - p[0]) > fabsf(q[1] - p[1]) ? across : along;
		MeshSegment(d, MeshLoad(p), h, m0);
		MeshSegment(d + 0x30, MeshLoad(q), h, m1);
		s += stride;
		d += 0x60;
	}
}

// The same with the middle vector advanced by table[1] after each segment
void __cdecl WriteOutlineEdgesAdvance(float *dest, const float *source, UINT count, int stride, const float *table, float scale) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	__m128 along = MeshHalf(scale), across = MeshHalfSwapped(scale);
	__m128 m = MeshLoad(table), step = MeshLoad((const BYTE *)table + 0x10);
	for (UINT i = 1; i < count; i++) {
		const float * p = (const float *)s;
		const float * q = (const float *)(s + stride);
		__m128 h = fabsf(q[0] - p[0]) > fabsf(q[1] - p[1]) ? across : along;
		MeshSegment(d, MeshLoad(p), h, m);
		m = _mm_add_ps(m, step);
		MeshSegment(d + 0x30, MeshLoad(q), h, m);
		m = _mm_add_ps(m, step);
		s += stride;
		d += 0x60;
	}
}

// Builds the four vertices (0x18 bytes: position, colour, two more words) of a quad at `dest` from the block
// desc->block (four vertices of 0x18 bytes) of `memory`: x and y scaled by (scaleX, scaleY), turned when desc->angle is
// not zero ((angle >> 1) & 0x7FF8 is the byte offset of a (sin, cos) pair of the sine table), and moved by desc->xyz
// transformed with the matrix that the matrix library's current matrix slot points to
void __fastcall BuildQuadVertices(DWORD *dest, const QuadDesc *desc, const BYTE *memory) {
	// the current matrix, through the type the matrix library declares for its slot
	MeshMatrixSlot slot = (MeshMatrixSlot)g_currentMatrixSlot;
	const BYTE * matrix = (const BYTE *)*slot;
	__m128 moved = MeshPoint(&desc->x, matrix);
	float tx = _mm_cvtss_f32(moved);
	float ty = _mm_cvtss_f32(_mm_shuffle_ps(moved, moved, 1));
	float tz = _mm_cvtss_f32(_mm_shuffle_ps(moved, moved, 2));
	const BYTE * block = memory + (size_t)desc->block * 0x60;
	const float scaleX = desc->scaleX, scaleY = desc->scaleY;
	BYTE * out = (BYTE *)dest;
	if (desc->angle == 0) {
		for (int i = 0; i < 4; i++, block += 0x18, out += 0x18) {
			const float * v = (const float *)block;
			((float *)out)[0] = v[0] * scaleX + tx;
			((float *)out)[1] = v[1] * scaleY + ty;
			((float *)out)[2] = v[2] + tz;
			((DWORD *)out)[3] = desc->color;
			((DWORD *)out)[4] = ((const DWORD *)block)[3];
			((DWORD *)out)[5] = ((const DWORD *)block)[4];
		}
	} else {
		const MGLSINCOS * angle = (const MGLSINCOS *)((const BYTE *)g_sinCosTable + ((((int)desc->angle >> 1)) & 0x7ff8));
		const float sine = angle->sin, cosine = angle->cos;
		for (int i = 0; i < 4; i++, block += 0x18, out += 0x18) {
			const float * v = (const float *)block;
			float px = v[0] * scaleX, py = v[1] * scaleY;
			((float *)out)[0] = (px * cosine - py * sine) + tx;
			((float *)out)[1] = (py * cosine + px * sine) + ty;
			((float *)out)[2] = v[2] + tz;
			((DWORD *)out)[3] = desc->color;
			((DWORD *)out)[4] = ((const DWORD *)block)[3];
			((DWORD *)out)[5] = ((const DWORD *)block)[4];
		}
	}
}

// Skins `count` vertices: the position (with the matrix of the first bone index, translation included) and the
// direction (without it) of each are blended with those of the second bone by the weight at +0xC. A source vertex
// is position, weight, the two bone indices (one byte each at +0x10 and +0x11), direction: `stride` bytes; the
// result, position and direction, is 8 bytes shorter
void __cdecl SkinVertices(float *dest, const float *source, const float *matrices, UINT count, int stride) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	const BYTE * bones = (const BYTE *)matrices;
	for (UINT i = 0; i < count; i++) {
		const float * v = (const float *)s;
		UINT index = ((const DWORD *)s)[4];
		const BYTE * first = bones + ((index & 0xff) << 6);
		const BYTE * second = bones + (((index >> 8) & 0xff) << 6);
		__m128 position0 = MeshPoint(v, first);
		__m128 direction0 = MeshDirection(v + 5, first);
		__m128 position1 = MeshPoint(v, second);
		__m128 direction1 = MeshDirection(v + 5, second);
		__m128 weight = MeshSplat(v + 3);
		position1 = _mm_add_ps(position1, _mm_mul_ps(_mm_sub_ps(position0, position1), weight));
		MeshStore3(d, position1);
		direction1 = _mm_add_ps(direction1, _mm_mul_ps(_mm_sub_ps(direction0, direction1), weight));
		MeshStore3(d + 0xc, direction1);
		d += (ptrdiff_t)stride - 8;
		s += stride;
	}
}

// As SkinVertices for vertices that have only a position
void __cdecl SkinPositions(float *dest, const float *source, const float *matrices, UINT count, int stride) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	const BYTE * bones = (const BYTE *)matrices;
	for (UINT i = 0; i < count; i++) {
		const float * v = (const float *)s;
		UINT index = ((const DWORD *)s)[4];
		const BYTE * first = bones + ((index & 0xff) << 6);
		const BYTE * second = bones + (((index >> 8) & 0xff) << 6);
		__m128 position0 = MeshPoint(v, first);
		__m128 position1 = MeshPoint(v, second);
		__m128 weight = MeshSplat(v + 3);
		position1 = _mm_add_ps(position1, _mm_mul_ps(_mm_sub_ps(position0, position1), weight));
		MeshStore3(d, position1);
		d += (ptrdiff_t)stride - 8;
		s += stride;
	}
}

// Transforms the position and the direction (at +0x10) of each vertex by the matrix its bone index (the low byte
// of the word at +0xC) selects; the result is 4 bytes shorter than the source vertex
void __cdecl TransformVerticesByBone(float *dest, const float *source, const float *matrices, UINT count, int stride) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	const BYTE * bones = (const BYTE *)matrices;
	for (UINT i = 0; i < count; i++) {
		const float * v = (const float *)s;
		const BYTE * m = bones + ((((const DWORD *)s)[3] & 0xff) << 6);
		__m128 position = MeshPoint(v, m);
		__m128 direction = MeshDirection(v + 4, m);
		MeshStore3(d, position);
		MeshStore3(d + 0xc, direction);
		d += (ptrdiff_t)stride - 4;
		s += stride;
	}
}

// As TransformVerticesByBone for vertices that have only a position
void __cdecl TransformPositionsByBone(float *dest, const float *source, const float *matrices, UINT count, int stride) {
	BYTE * d = (BYTE *)dest;
	const BYTE * s = (const BYTE *)source;
	const BYTE * bones = (const BYTE *)matrices;
	for (UINT i = 0; i < count; i++) {
		const float * v = (const float *)s;
		const BYTE * m = bones + ((((const DWORD *)s)[3] & 0xff) << 6);
		MeshStore3(d, MeshPoint(v, m));
		d += (ptrdiff_t)stride - 4;
		s += stride;
	}
}

// Interpolates the positions of two vertex arrays by t: from + (to - from) * t
void __cdecl InterpolatePositions(float *dest, const float *from, const float *to, UINT count, int stride, float t) {
	BYTE * d = (BYTE *)dest;
	const BYTE * a = (const BYTE *)from;
	const BYTE * b = (const BYTE *)to;
	__m128 factor = _mm_set1_ps(t);
	for (UINT i = 0; i < count; i++) {
		__m128 f = _mm_loadu_ps((const float *)a);
		__m128 r = _mm_add_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps((const float *)b), f), factor), f);
		MeshStore3(d, r);
		a += stride;
		b += stride;
		d += stride;
	}
}

// Interpolates the positions of two vertex arrays by t, and the directions at directionOffset, which it normalises
void __cdecl InterpolateVertices(float *dest, const float *from, const float *to, UINT count, int stride, float t, int directionOffset) {
	BYTE * d = (BYTE *)dest;
	const BYTE * a = (const BYTE *)from;
	const BYTE * b = (const BYTE *)to;
	__m128 factor = _mm_set1_ps(t);
	for (UINT i = 0; i < count; i++) {
		__m128 fromPosition = _mm_loadu_ps((const float *)a);
		__m128 toPosition = _mm_loadu_ps((const float *)b);
		__m128 fromDirection = _mm_loadu_ps((const float *)(a + directionOffset));
		__m128 toDirection = _mm_loadu_ps((const float *)(b + directionOffset));
		_mm_prefetch((const char *)d, _MM_HINT_NTA);
		__m128 position = _mm_add_ps(fromPosition, _mm_mul_ps(_mm_sub_ps(toPosition, fromPosition), factor));
		__m128 direction = _mm_add_ps(_mm_mul_ps(_mm_sub_ps(toDirection, fromDirection), factor), fromDirection);
		float x = _mm_cvtss_f32(direction);
		float y = _mm_cvtss_f32(_mm_shuffle_ps(direction, direction, 1));
		float z = _mm_cvtss_f32(_mm_shuffle_ps(direction, direction, 2));
		float r = PiiiRsqrt((x * x + y * y) + z * z);
		MeshStore3(d, position);
		float * out = (float *)(d + directionOffset);
		out[0] = x * r;
		out[1] = y * r;
		out[2] = z * r;
		a += stride;
		b += stride;
		d += stride;
	}
}
