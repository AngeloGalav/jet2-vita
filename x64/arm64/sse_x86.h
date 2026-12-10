// What sse2neon does not do as the Pentium III and every x86 since: a float converted to an integer that is not a
// number or is out of range is 0x80000000 (the "integer indefinite"), where ARM's conversion saturates or gives 0. The
// game converts angles and positions this way (rint, its tables' indexes). Included after <sse2neon.h>.
#pragma once
#include <math.h>
static inline int jet2_cvtss_si32(__m128 a) {
	float f = vgetq_lane_f32(vreinterpretq_f32_m128(a), 0);
	if (!(f >= -2147483648.0f && f < 2147483648.0f)) return (int)0x80000000;
	return (int)lrintf(f);   // in the current rounding mode, as cvtss2si
}
static inline int jet2_cvttss_si32(__m128 a) {
	float f = vgetq_lane_f32(vreinterpretq_f32_m128(a), 0);
	if (!(f >= -2147483648.0f && f < 2147483648.0f)) return (int)0x80000000;
	return (int)f;
}
#undef _mm_cvtss_si32
#undef _mm_cvt_ss2si
#undef _mm_cvttss_si32
#undef _mm_cvtt_ss2si
#define _mm_cvtss_si32 jet2_cvtss_si32
#define _mm_cvt_ss2si jet2_cvtss_si32
#define _mm_cvttss_si32 jet2_cvttss_si32
#define _mm_cvtt_ss2si jet2_cvttss_si32
