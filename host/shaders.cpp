// HLSL for the three things the NV2A runs: vertex programs, the fixed function vertex pipeline and the pixel
// pipeline (register combiners or texture stages).
#include "xd3d.h"
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <string.h>
#include <algorithm>
#include "host.h"

#ifdef __vita__
// (the states of the draw being made, which may not be the game's of now: host/device.cpp)
extern DWORD * g_drawRender;
extern DWORD (* g_drawTexture)[32];
#define D3D__RenderState g_drawRender
#define D3D__TextureState g_drawTexture
#endif

static void Add(std::string & s, const char * format, ...) {
	char line[1024];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof line, format, args);
	va_end(args);
	s += line;
}

std::string ShaderCommonSource() {
	return R"(
struct V2P {
	float4 pos : SV_Position;
	float4 d0 : COLOR0;
	float4 d1 : COLOR1;
	float4 t0 : TEXCOORD0;
	float4 t1 : TEXCOORD1;
	float4 t2 : TEXCOORD2;
	float4 t3 : TEXCOORD3;
	float fog : TEXCOORD4;
};
)";
}

// The vertex shaders' constants (device.cpp's VertexHeader, ProgramConstants and FixedConstants): what every one
// reads, then a program's c registers, as many as it reads, or the fixed pipeline's matrices and, lit, its material
// and lights. A draw sends only its shader's.
static const char * VertexConstantsHead = R"(
cbuffer VSC : register(b0) {
	float4 screen;       // 2 / target width, 2 / target height, widescreen x scale, x shift after the scale
	float4 screenView;   // x, y, width, height of the guest viewport
	float4 depthRange;   // MinZ, MaxZ, 1 / target width and height in host pixels
	float4 reverse;      // the depth is reversed (ReverseDepth, device.cpp): C, D, whether they are known, the z bias
	float4 defaults[16];
)";
static const char * VertexConstantsTransform = R"(
	row_major float4x4 worldViewProjection;
	row_major float4x4 worldView;
	row_major float4x4 viewMatrix;
	row_major float4x4 textureMatrix[4];
	row_major float4x4 normalMatrix;   // the inverse of worldView's 3 x 3, transposed
)";
static const char * VertexConstantsLighting = R"(
	float4 materialDiffuse, materialAmbient, materialSpecular, materialEmissive;
	float4 materialPower; // power, fog start, fog end, fog density
	float4 ambient;
	struct Light {
		float4 diffuse, specular, ambient, position, direction, attenuation;
	} lights[8];
)";

static void InputHeader(std::string & s, uint16_t attributes) {
	s += "struct VIn {\n";
	for (int i = 0; i < 16; i++)
		if (attributes & (1 << i)) Add(s, "\tfloat4 a%d : ATTR%d;\n", i, i);
	if (!attributes) s += "\tuint id : SV_VertexID;\n";
	s += "};\n";
}

static void InputRegisters(std::string & s, uint16_t attributes) {
	for (int i = 0; i < 16; i++) {
		if (attributes & (1 << i)) Add(s, "\tfloat4 v%d = i.a%d;\n", i, i);
		else Add(s, "\tfloat4 v%d = defaults[%d];\n", i, i);
	}
}

// ---- NV2A vertex programs -------------------------------------------------------------------------------------

static uint32_t Field(uint32_t word, int low, int bits) { return (word >> low) & ((1u << bits) - 1); }

static std::string Swizzle(uint32_t swizzle) {
	// two bits a component, x in the top pair
	const char * names = "xyzw";
	std::string s = ".";
	for (int i = 0; i < 4; i++) s += names[(swizzle >> (6 - 2 * i)) & 3];
	return s;
}

static std::string Mask(uint32_t mask) {
	std::string s = ".";
	if (mask & 8) s += 'x';
	if (mask & 4) s += 'y';
	if (mask & 2) s += 'z';
	if (mask & 1) s += 'w';
	return s;
}

static std::string Operand(const uint32_t * in, uint32_t negate, uint32_t swizzle, uint32_t temp, uint32_t mux) {
	char name[64] = "float4(0,0,0,0)";
	if (mux == 1) {
		snprintf(name, sizeof name, "r%u", temp);
	} else if (mux == 2) {
		snprintf(name, sizeof name, "v%u", Field(in[1], 9, 4));
	} else if (mux == 3) {
		uint32_t index = Field(in[1], 13, 8);
		if (Field(in[3], 1, 1)) snprintf(name, sizeof name, "Constant(%u + a0)", index);
		else snprintf(name, sizeof name, "c[%u]", index < 192 ? index : 0);
	}
	std::string s = negate ? "(-" : "(";
	s += name;
	s += Swizzle(swizzle);
	s += ")";
	return s;
}

static const char * OutputName(uint32_t index) {
	static const char * names[16] = { "r12", nullptr, nullptr, "oD0", "oD1", "oFog", "oPts", "oB0", "oB1", "oT0", "oT1",
	                                  "oT2", "oT3", nullptr, nullptr, nullptr };
	return names[index & 15];
}

// The registers a program starts with and its instructions: the body of the shader, which leaves its outputs.
static std::string ProgramBody(const DWORD * program, UINT length, uint16_t attributes);

std::string ProgramVertexSource(const DWORD * program, UINT length, uint16_t attributes) {
	std::string s = ShaderCommonSource();
	UINT constants = ProgramConstantCount(program, length);
	s += VertexConstantsHead;
	Add(s, "\tfloat4 c[%u];\n", constants);
	s += "};\n";
#ifdef __vita__   // (a character's bones, a dozen of them a vertex: the asking cost more than the skinning)
	s += "float4 Constant(int index) { return c[index]; }\n";
#else
	Add(s, "float4 Constant(int index) { return (index < 0 || index > %u) ? float4(0,0,0,0) : c[index]; }\n", constants - 1);
#endif
	s += R"(
float Rcc(float x) {
	float r = x == 0 ? 1.884467e19 : 1.0 / x;
	return r > 0 ? clamp(r, 5.42101e-20, 1.884467e19) : clamp(r, -1.884467e19, -5.42101e-20);
}
)"
#ifdef __vita__   // (bounded here, for Mul's sake)
R"(
float4 Rcp(float x) { float r = x == 0 ? 1.8446e19 : 1.0 / x; return r.xxxx; }
float4 Rsq(float x) { float r = x == 0 ? 1.8446e19 : rsqrt(abs(x)); return r.xxxx; }
)"
#else
R"(
float4 Rcp(float x) { float r = x == 0 ? 1e38 : 1.0 / x; return r.xxxx; }
float4 Rsq(float x) { float r = x == 0 ? 1e38 : rsqrt(abs(x)); return r.xxxx; }
)"
#endif
R"(
float4 Expp(float x) { return float4(exp2(floor(x)), x - floor(x), exp2(x), 1); }
float4 Logp(float x) {
	float a = abs(x);
	if (a == 0) return float4(-1e38, 1, -1e38, 1);
	float e = floor(log2(a));
	return float4(e, a / exp2(e), log2(a), 1);
}
float4 Lit(float4 v) {
	float4 r = float4(1, 0, 0, 1);
	float power = clamp(v.w, -127.9961, 127.9961);
	if (v.x > 0) {
		r.y = v.x;
		if (v.y > 0) r.z = pow(v.y, power);
	}
	return r;
}
)"
#ifdef __vita__
// (Sony's compiler gives up, with "fatal internal error", on a skinned character's shader where each of the four is
// asked whether it is zero. What the asking is for is that nothing times infinity is nothing: the infinities are
// kept from being made instead, where one is divided by nothing (Rcp, Rsq). Both sides of every product were kept
// within what a float can multiply before, which was more work for the chip than all the rest of a vertex.)
R"(
float4 Mul(float4 a, float4 b) { return a * b; }
)"
#else
R"(
float4 Mul(float4 a, float4 b) { return float4(a.x == 0 || b.x == 0 ? 0 : a.x * b.x, a.y == 0 || b.y == 0 ? 0 : a.y * b.y,
	a.z == 0 || b.z == 0 ? 0 : a.z * b.z, a.w == 0 || b.w == 0 ? 0 : a.w * b.w); }
)"
#endif
R"()";
	InputHeader(s, attributes);
	s += "V2P main(VIn i) {\n";
	s += ProgramBody(program, length, attributes);
	// the program leaves screen coordinates and the w of clip space: back to clip space of the whole target
	s += R"(
	V2P o;
	float w = r12.w;
	if (w == 0) w = 1;
	if (abs(w) < 1e-10) w = 1e-10;
	float2 ndc = float2(r12.x * screen.x - 1 + depthRange.z, 1 - r12.y * screen.y - depthRange.w);
	// the depth, reversed (1 near, 0 far: device.cpp's ReverseDepth). The program's own z is 1 less a few parts in ten
	// million far away, all a float keeps of it; where it is the projection's (within what that rounding is), the
	// depth is made from w instead, which keeps it whole. What else a program did to its z stays, as a difference.
	float range = depthRange.y - depthRange.x, zr;
	if (reverse.z != 0) {
		float moved = r12.z - (depthRange.x + range * (1 - reverse.x - reverse.y / w));
		if (abs(moved) < 2e-6) moved = 0;
		zr = w * (1 - depthRange.y) + range * (reverse.x * w + reverse.y) - moved * w;
	} else zr = (1 - r12.z) * w;
	o.pos = float4((ndc.x * screen.z + screen.w) * w, ndc.y * w, zr + reverse.w * w, w);
	o.d0 = saturate(oD0);
	o.d1 = saturate(oD1);
	o.t0 = oT0; o.t1 = oT1; o.t2 = oT2; o.t3 = oT3;
	o.fog = oFog.x;
)";
	s += "\treturn o;\n}\n";
	return s;
}

static std::string ProgramBody(const DWORD * program, UINT length, uint16_t attributes) {
	std::string s;
	InputRegisters(s, attributes);
	for (int i = 0; i < 13; i++) Add(s, "\tfloat4 r%d = float4(0,0,0,0);\n", i);
	s += "\tfloat4 oD0 = float4(0,0,0,1), oD1 = float4(0,0,0,1), oB0 = float4(0,0,0,1), oB1 = float4(0,0,0,1);\n";
	s += "\tfloat4 oT0 = float4(0,0,0,1), oT1 = float4(0,0,0,1), oT2 = float4(0,0,0,1), oT3 = float4(0,0,0,1);\n";
	s += "\tfloat4 oFog = float4(1,1,1,1), oPts = float4(0,0,0,0);\n\tint a0 = 0;\n";

	static const char * macs[16] = { nullptr, "A", "Mul(A, B)", "A + C", "Mul(A, B) + C", "dot(A.xyz, B.xyz).xxxx",
		"(dot(A.xyz, B.xyz) + B.w).xxxx", "dot(A, B).xxxx", "float4(1, A.y * B.y, A.z, B.w)", "min(A, B)", "max(A, B)",
		"(float4)(A < B)", "(float4)(A >= B)", "A", nullptr, nullptr };
	static const char * ilus[8] = { nullptr, "C", "Rcp(C.x)", "Rcc(C.x).xxxx", "Rsq(C.x)", "Expp(C.x)", "Logp(C.x)", "Lit(C)" };

	for (UINT n = 0; n < length; n++) {
		const uint32_t * in = (const uint32_t *)program + 4 * n;
		uint32_t ilu = Field(in[1], 25, 3), mac = Field(in[1], 21, 4);
		std::string a = Operand(in, Field(in[1], 8, 1), Field(in[1], 0, 8), Field(in[2], 28, 4), Field(in[2], 26, 2));
		std::string b = Operand(in, Field(in[2], 25, 1), Field(in[2], 17, 8), Field(in[2], 13, 4), Field(in[2], 11, 2));
		std::string cc = Operand(in, Field(in[2], 10, 1), Field(in[2], 2, 8),
		                         (Field(in[2], 0, 2) << 2) | Field(in[3], 30, 2), Field(in[3], 28, 2));
		uint32_t macMask = Field(in[3], 24, 4), temp = Field(in[3], 20, 4), iluMask = Field(in[3], 16, 4);
		uint32_t outMask = Field(in[3], 12, 4), toOutput = Field(in[3], 11, 1), outAddress = Field(in[3], 3, 8);
		uint32_t outFromIlu = Field(in[3], 2, 1);
		s += "\t{\n";
		Add(s, "\t\tfloat4 A = %s, B = %s, C = %s;\n", a.c_str(), b.c_str(), cc.c_str());
		if (mac && macs[mac]) Add(s, "\t\tfloat4 M = %s;\n", macs[mac]);
		if (ilu) Add(s, "\t\tfloat4 L = %s;\n", ilus[ilu]);
		if (mac == 13) {
			s += "\t\ta0 = (int)floor(A.x + 0.001);\n";
		} else if (mac && macs[mac] && macMask) {
			std::string m = Mask(macMask);
			Add(s, "\t\tr%u%s = M%s;\n", temp, m.c_str(), m.c_str());
		}
		if (ilu && iluMask) {
			std::string m = Mask(iluMask);
			// when both units write, the second one's temporary is always r1
			Add(s, "\t\tr%u%s = L%s;\n", mac ? 1 : temp, m.c_str(), m.c_str());
		}
		if (outMask && toOutput) {
			const char * name = OutputName(outAddress);
			if (name && ((outFromIlu && ilu) || (!outFromIlu && mac && macs[mac]))) {
				std::string m = Mask(outMask);
				Add(s, "\t\t%s%s = %c%s;\n", name, m.c_str(), outFromIlu ? 'L' : 'M', m.c_str());
#ifdef __vita__
				// (Sony's compiler makes one product by a matrix of the four a position is projected with, and the one it
				// makes for a skinned vertex is wrong: the game's characters were nowhere, but for their outlines, whose
				// programs add to w. So does this, too little to change it, and the four stay as they are written.)
				if (outAddress == 0 && !outFromIlu && mac == 7 && (outMask & 1))
					s += "\t\tr12.w = depthRange.x * 1e-9 + M.w;\n";
#endif
			}
		}
		s += "\t}\n";
		if (Field(in[3], 0, 1)) break;
	}
	return s;
}

// The constants a program reads; one read through a0 may be any of them.
void ProgramConstantsRead(const DWORD * program, UINT length, bool used[192]) {
	memset(used, 0, 192);
	for (UINT n = 0; n < length; n++) {
		const uint32_t * in = (const uint32_t *)program + 4 * n;
		if (Field(in[2], 26, 2) == 3 || Field(in[2], 11, 2) == 3 || Field(in[3], 28, 2) == 3) {
			if (Field(in[3], 1, 1)) {
				memset(used, 1, 192);
				return;
			}
			uint32_t index = Field(in[1], 13, 8);
			if (index < 192) used[index] = true;
		}
		if (Field(in[3], 0, 1)) break;
	}
}

// Where the alpha of the first colour a program leaves comes from: a c register's component (register * 4 + component,
// + 1024 when it is negated), -1 when it is the one it has without being written, -2 when it is made in the program.
int ProgramAlpha(const DWORD * program, UINT length) {
	int from = -1;
	for (UINT n = 0; n < length; n++) {
		const uint32_t * in = (const uint32_t *)program + 4 * n;
		uint32_t ilu = Field(in[1], 25, 3), mac = Field(in[1], 21, 4), outFromIlu = Field(in[3], 2, 1);
		if ((Field(in[3], 12, 4) & 1) && Field(in[3], 11, 1) && (Field(in[3], 3, 8) & 15) == 3 && (outFromIlu ? ilu : mac)) {
			bool c = outFromIlu;   // a move by the one unit of its C, or by the other of its A
			uint32_t mux = c ? Field(in[3], 28, 2) : Field(in[2], 26, 2), index = Field(in[1], 13, 8);
			from = -2;
			if ((c ? ilu : mac) == 1 && mux == 3 && !Field(in[3], 1, 1) && index < 192)
				from = index * 4 + (c ? Field(in[2], 2, 8) & 3 : Field(in[1], 0, 8) & 3) + ((c ? Field(in[2], 10, 1) : Field(in[1], 8, 1)) ? 1024 : 0);
		}
		if (Field(in[3], 0, 1)) break;
	}
	return from;
}

// The alpha register combiners end with, where it can be told: textures[i] says that stage's texture has an alpha of
// one all over, diffuse is the first colour's (NAN: not known). As Combiners, below, writes it; 0 when it is not known.
float CombinerAlpha(const uint32_t * key, const bool textures[4], float diffuse) {
	const float no = NAN;
	const DWORD * rs = D3D__RenderState;
	float a[16] = { 0, no, no, key[2] ? no : 1, diffuse, no, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0 };
	for (int stage = 0; stage < 4; stage++) {
		uint32_t mode = (key[9] >> (5 * stage)) & 31;
		if (mode == 5) return 0;
		if (!mode || mode == 0x11) continue;
		if (mode == 4) a[8 + stage] = no;
		else if ((key[4 + stage] & 0xFF) && !textures[stage]) {
			if (key[4 + stage] & 0x100) return 0;   // (its holes are left out)
			a[8 + stage] = no;
		}
	}
	if (key[9] & 31) a[12] = a[8];
	auto input = [&](uint32_t byte) {
		float x = byte & 0x10 || !(byte & 15) ? a[byte & 15] : no, m = x > 0 ? x : 0, s = m < 1 ? m : 1;
		if (std::isnan(x)) return no;
		switch (byte & 0xE0) {
		case 0x00: return s;
		case 0x20: return 1 - s;
		case 0x40: return 2 * m - 1;
		case 0x60: return 1 - 2 * m;
		case 0x80: return m - 0.5f;
		case 0xA0: return 0.5f - m;
		case 0xC0: return x;
		default: return -x;
		}
	};
	auto product = [](float x, float y) { return x == 0 || y == 0 ? 0 : x * y; };
	uint32_t count = key[8] & 0xFF, countFlags = key[8] >> 8;
	for (uint32_t i = 0; i < count && i < 8; i++) {
		uint32_t rgbOut = key[13 + 4 * i], in = key[14 + 4 * i], out = key[15 + 4 * i], flags = out >> 12;
		a[1] = (rs[RS_PSCONSTANT0 + ((countFlags & 0x10) ? i : 0)] >> 24) / 255.0f;
		a[2] = (rs[RS_PSCONSTANT0 + 8 + ((countFlags & 0x100) ? i : 0)] >> 24) / 255.0f;
		float ab = product(input(in >> 24), input(in >> 16 & 0xFF)), cd = product(input(in >> 8 & 0xFF), input(in & 0xFF));
		float sum = !(flags & 4) ? ab + cd : std::isnan(a[12]) ? (ab == cd ? ab : no) : a[12] >= 0.5f ? cd : ab;
		auto left = [&](float x) {
			switch (flags & 0x38) {
			case 0x08: x -= 0.5f; break;
			case 0x10: x *= 2; break;
			case 0x18: x = (x - 0.5f) * 2; break;
			case 0x20: x *= 4; break;
			case 0x30: x *= 0.5f; break;
			}
			return x < -1 ? -1.0f : x > 1 ? 1.0f : x;
		};
		uint32_t rgbFlags = rgbOut >> 12;   // (the blue of a colour put in its alpha)
		if ((rgbOut >> 4 & 15) && rgbFlags & 0x80) a[rgbOut >> 4 & 15] = no;
		if ((rgbOut & 15) && rgbFlags & 0x40) a[rgbOut & 15] = no;
		if (out >> 4 & 15) a[out >> 4 & 15] = left(ab);
		if (out & 15) a[out & 15] = left(cd);
		if (out >> 8 & 15) a[out >> 8 & 15] = left(sum);
	}
	float end = a[12];
	if (key[10] || key[11]) {
		a[1] = (rs[RS_PSFINALCONSTANT0] >> 24) / 255.0f;
		a[2] = (rs[RS_PSFINALCONSTANT1] >> 24) / 255.0f;
		a[14] = a[15] = 0;
		end = input(key[11] >> 8 & 0xFF);
	}
	return std::isnan(end) ? 0 : end;
}

// How many of the c registers a program's shader has: up to the last it reads, one at least.
UINT ProgramConstantCount(const DWORD * program, UINT length) {
	bool used[192];
	ProgramConstantsRead(program, length, used);
	UINT count = 1;
	for (UINT i = 0; i < 192; i++)
		if (used[i]) count = i + 1;
	return count;
}

// The program run on the CPU for one vertex, as the source above runs it: the position it leaves (screen x, y, z, w).
void RunVertexProgram(const DWORD * program, UINT length, const float v[16][4], const float c[192][4], float pos[4]) {
	float r[13][4] = {};
	int a0 = 0;
	auto operand = [&](const uint32_t * in, uint32_t negate, uint32_t swizzle, uint32_t temp, uint32_t mux, float * out) {
		static const float zero[4] = {};
		const float * from = zero;
		if (mux == 1) {
			from = r[temp < 13 ? temp : 0];
		} else if (mux == 2) {
			from = v[Field(in[1], 9, 4)];
		} else if (mux == 3) {
			int index = (int)Field(in[1], 13, 8);
			if (Field(in[3], 1, 1)) index += a0;
			if (index >= 0 && index < 192) from = c[index];
		}
		for (int i = 0; i < 4; i++) out[i] = negate ? -from[(swizzle >> (6 - 2 * i)) & 3] : from[(swizzle >> (6 - 2 * i)) & 3];
	};
	auto write = [](float * to, const float * from, uint32_t mask) {
		for (int i = 0; i < 4; i++)
			if (mask & (8 >> i)) to[i] = from[i];
	};
	for (UINT n = 0; n < length; n++) {
		const uint32_t * in = (const uint32_t *)program + 4 * n;
		uint32_t ilu = Field(in[1], 25, 3), mac = Field(in[1], 21, 4);
		float A[4], B[4], C[4], M[4] = {}, L[4] = {};
		operand(in, Field(in[1], 8, 1), Field(in[1], 0, 8), Field(in[2], 28, 4), Field(in[2], 26, 2), A);
		operand(in, Field(in[2], 25, 1), Field(in[2], 17, 8), Field(in[2], 13, 4), Field(in[2], 11, 2), B);
		operand(in, Field(in[2], 10, 1), Field(in[2], 2, 8), (Field(in[2], 0, 2) << 2) | Field(in[3], 30, 2), Field(in[3], 28, 2), C);
		float d3 = A[0] * B[0] + A[1] * B[1] + A[2] * B[2];
		for (int i = 0; i < 4; i++) {
			switch (mac) {
			case 1: case 13: M[i] = A[i]; break;
			case 2: M[i] = A[i] * B[i]; break;
			case 3: M[i] = A[i] + C[i]; break;
			case 4: M[i] = A[i] * B[i] + C[i]; break;
			case 5: M[i] = d3; break;
			case 6: M[i] = d3 + B[3]; break;
			case 7: M[i] = d3 + A[3] * B[3]; break;
			case 8: M[i] = i == 0 ? 1 : i == 1 ? A[1] * B[1] : i == 2 ? A[2] : B[3]; break;
			case 9: M[i] = std::min(A[i], B[i]); break;
			case 10: M[i] = std::max(A[i], B[i]); break;
			case 11: M[i] = A[i] < B[i] ? 1.0f : 0.0f; break;
			case 12: M[i] = A[i] >= B[i] ? 1.0f : 0.0f; break;
			}
		}
		float x = C[0];
		switch (ilu) {
		case 1: memcpy(L, C, sizeof L); break;
		case 2: case 3: L[0] = L[1] = L[2] = L[3] = x == 0 ? 1e38f : 1.0f / x; break;
		case 4: L[0] = L[1] = L[2] = L[3] = x == 0 ? 1e38f : 1.0f / sqrtf(fabsf(x)); break;
		case 5: L[0] = exp2f(floorf(x)); L[1] = x - floorf(x); L[2] = exp2f(x); L[3] = 1; break;
		case 6: {
			float a = fabsf(x), e = a == 0 ? -1e38f : floorf(log2f(a));
			L[0] = e; L[1] = a == 0 ? 1 : a / exp2f(e); L[2] = a == 0 ? -1e38f : log2f(a); L[3] = 1;
			break;
		}
		case 7:
			L[0] = 1; L[1] = C[0] > 0 ? C[0] : 0;
			L[2] = C[0] > 0 && C[1] > 0 ? powf(C[1], std::clamp(C[3], -127.9961f, 127.9961f)) : 0; L[3] = 1;
			break;
		}
		uint32_t macMask = Field(in[3], 24, 4), temp = Field(in[3], 20, 4), iluMask = Field(in[3], 16, 4);
		uint32_t outMask = Field(in[3], 12, 4), toOutput = Field(in[3], 11, 1), outAddress = Field(in[3], 3, 8);
		uint32_t outFromIlu = Field(in[3], 2, 1);
		if (mac == 13) a0 = (int)floorf(A[0] + 0.001f);
		else if (mac && mac < 13 && macMask && temp < 13) write(r[temp], M, macMask);
		if (ilu && iluMask) write(r[mac ? 1 : temp < 13 ? temp : 0], L, iluMask);
		if (outMask && toOutput && (outAddress & 15) == 0 && ((outFromIlu && ilu) || (!outFromIlu && mac && mac < 13)))
			write(r[12], outFromIlu ? L : M, outMask);
		if (Field(in[3], 0, 1)) break;
	}
	memcpy(pos, r[12], sizeof r[12]);
}

// ---- the fixed function pipeline --------------------------------------------------------------------------------

// fixed[0]: FIXED_* flags and, from bit 8, the number of lights; fixed[1]: the texture coordinate index and
// generation of each stage (4 x 8 bits: index in the low nibble, generation in the high one); fixed[2]: the texture
// transform flags of each stage (4 x 8 bits); fixed[3]: the sources of the material colours (2 bits each) and the
// light types (2 bits each, from bit 8).
std::string FixedVertexSource(const uint32_t fixed[4], uint16_t attributes) {
	uint32_t flags = fixed[0];
	int lightCount = (flags >> 8) & 15;
	std::string s = ShaderCommonSource();
	s += VertexConstantsHead;
	if (!(flags & FIXED_TRANSFORMED)) {
		s += VertexConstantsTransform;
		if (flags & FIXED_LIGHTING) s += VertexConstantsLighting;
	}
	s += "};\n";
	InputHeader(s, attributes);
	s += "V2P main(VIn i) {\n";
	InputRegisters(s, attributes);
	s += "\tV2P o;\n";
	if (flags & FIXED_TRANSFORMED) {
		s += R"(
	// the 1/rhw that only makes the interpolation perspective correct: the Xbox puts a vertex at its x and y whatever
	// its rhw, where a negative w here sent a triangle through w = 0 and over half the screen (99th Street's scene: a
	// mesh drawn with a stale 2D vertex format, its normals read as rhw)
	float w = v0.w == 0 ? 1 : 1.0 / abs(v0.w);
	// the half pixel of the target, but not for a vertex on or past the picture's top or left edge: it would put the
	// edge on the middle of the first row or column, which antialiasing then covers by half (a light line over the top
	// of the event scenes' black bars)
	float2 ndc = float2(v0.x * screen.x - 1 + (v0.x <= 0 ? 0 : depthRange.z), 1 - v0.y * screen.y - (v0.y <= 0 ? 0 : depthRange.w));
	o.pos = float4((ndc.x * screen.z + screen.w) * w, ndc.y * w, (1 - saturate(v0.z) + reverse.w) * w, w);
	o.d0 = v3;
	o.d1 = v4;
	o.fog = v4.a;
	float3 eyePosition = float3(0, 0, w);
	float3 eyeNormal = float3(0, 0, 1);
)";
	} else {
		s += R"(
	float4 position = float4(v0.xyz, 1);
	float4 clip = mul(position, worldViewProjection);
	float3 eyePosition = mul(position, worldView).xyz;
	float3 eyeNormal = mul(v2.xyz, (float3x3)normalMatrix);   // as Direct3D: unnormalized unless NORMALIZENORMALS
	// the guest viewport inside the whole target, then the widescreen scale about its centre
	float sx = clip.x * screenView.z * 0.5 + clip.w * (screenView.x + screenView.z * 0.5);
	float sy = -clip.y * screenView.w * 0.5 + clip.w * (screenView.y + screenView.w * 0.5);
	float cx = sx * screen.x - clip.w;
	float cy = clip.w - sy * screen.y;
	// the depth, reversed (device.cpp's ReverseDepth): of a perspective projection from w, as a program's
	float zr = reverse.z != 0 ? reverse.x * clip.w + reverse.y : clip.w - clip.z;
	float z = clip.w * (1 - depthRange.y) + (depthRange.y - depthRange.x) * zr + reverse.w * clip.w;
	o.pos = float4(cx * screen.z + screen.w * clip.w, cy, z, clip.w);
)";
		if (flags & FIXED_NORMALIZE) s += "\teyeNormal = normalize(eyeNormal);\n";
		if (flags & FIXED_LIGHTING) {
			auto source = [&](int shift, const char * material) -> const char * {
				if (!(flags & FIXED_COLORVERTEX)) return material;
				switch ((fixed[3] >> shift) & 3) {
				case 1: return (attributes & 8) ? "v3" : material;
				case 2: return (attributes & 16) ? "v4" : material;
				default: return material;
				}
			};
			Add(s, "\tfloat4 md = %s;\n", source(0, "materialDiffuse"));
			Add(s, "\tfloat4 ma = %s;\n", source(2, "materialAmbient"));
			Add(s, "\tfloat4 ms = %s;\n", source(4, "materialSpecular"));
			Add(s, "\tfloat4 me = %s;\n", source(6, "materialEmissive"));
			s += "\tfloat3 diffuse = me.rgb + ma.rgb * ambient.rgb;\n\tfloat3 specular = 0;\n";
			for (int n = 0; n < lightCount; n++) {
				uint32_t type = (fixed[3] >> (8 + 2 * n)) & 3;   // 1 point, 2 spot, 3 directional
				s += "\t{\n";
				if (type == 3) {
					Add(s, "\t\tfloat3 l = normalize(-mul(lights[%d].direction.xyz, (float3x3)viewMatrix));\n", n);
					s += "\t\tfloat atten = 1;\n";
				} else {
					Add(s, "\t\tfloat3 d = mul(float4(lights[%d].position.xyz, 1), viewMatrix).xyz - eyePosition;\n", n);
					s += "\t\tfloat dist = length(d);\n\t\tfloat3 l = d / max(dist, 1e-6);\n";
					Add(s, "\t\tfloat atten = dist > lights[%d].position.w ? 0 : 1.0 / max(dot(lights[%d].attenuation.xyz, float3(1, dist, dist * dist)), 1e-6);\n", n, n);
				}
				s += "\t\tfloat nl = max(dot(eyeNormal, l), 0);\n";
				Add(s, "\t\tdiffuse += atten * (md.rgb * lights[%d].diffuse.rgb * nl + ma.rgb * lights[%d].ambient.rgb);\n", n, n);
				if (flags & FIXED_SPECULAR) {
					s += (flags & FIXED_LOCALVIEWER) ? "\t\tfloat3 h = normalize(l - normalize(eyePosition));\n"
					                                 : "\t\tfloat3 h = normalize(l + float3(0, 0, -1));\n";
					Add(s, "\t\tif (nl > 0) specular += atten * lights[%d].specular.rgb * pow(max(dot(eyeNormal, h), 0), max(materialPower.x, 0.0001));\n", n);
				}
				s += "\t}\n";
			}
			s += "\to.d0 = saturate(float4(diffuse, md.a));\n\to.d1 = saturate(float4(specular * ms.rgb, 0));\n";
		} else {
			s += "\to.d0 = v3;\n\to.d1 = v4;\n";
		}
		if (flags & FIXED_FOG) {
			s += (flags & FIXED_RANGEFOG) ? "\to.fog = length(eyePosition);\n" : "\to.fog = abs(eyePosition.z);\n";
		} else {
			s += "\to.fog = v4.a;\n";
		}
	}
	for (int stage = 0; stage < 4; stage++) {
		uint32_t select = (fixed[1] >> (8 * stage)) & 0xFF;
		uint32_t transform = (fixed[2] >> (8 * stage)) & 0xFF;
		int index = select & 7, generate = select >> 4, count = transform & 7;
		Add(s, "\t{\n\t\tfloat4 t = v%d;\n", 9 + (index & 3));
		if (!(flags & FIXED_TRANSFORMED)) {
			if (generate == 1) s += "\t\tt = float4(eyeNormal, 1);\n";
			else if (generate == 2) s += "\t\tt = float4(eyePosition, 1);\n";
			else if (generate == 3) s += "\t\tt = float4(reflect(normalize(eyePosition), eyeNormal), 1);\n";
		}
		if (count && !(flags & FIXED_TRANSFORMED)) {
			// a coordinate of two or three values is extended with a one, as the matrix expects
			if (generate == 0) {
				int size = (fixed[1 + 0] >> 0, 2);
				(void)size;
				s += "\t\tt = float4(t.xy, 1, 0);\n";
			}
			Add(s, "\t\tt = mul(t, textureMatrix[%d]);\n", stage);
			if (transform & 0x80) {
				// projected: the pixel pipeline divides by w
				if (count == 2) s += "\t\tt.w = t.y; t.y = 0;\n";
				else if (count == 3) s += "\t\tt.w = t.z;\n";
			} else {
				s += "\t\tt.w = 1;\n";
			}
		} else {
			s += "\t\tt.w = 1;\n";
		}
		Add(s, "\t\to.t%d = t;\n\t}\n", stage);
	}
	s += "\treturn o;\n}\n";
	return s;
}

// ---- the pixel pipeline -------------------------------------------------------------------------------------------

// The key: [0] 1 for register combiners, 0 for texture stages; [1] the alpha test (0 off, else the compare function
// 1..8); [2] the fog mode (0 off, 1 factor from the vertex, 2 exp, 3 exp2, 4 linear); [3] specular enable;
// [4..7] per stage: the dimension of the bound texture (0 none, 2, 3, 6 cube), bit 8 alpha kill, bit 9 projected,
// bit 10 (PIXEL_OPAQUE, from the host) a texture without alpha that the host keeps with it: alpha read as 1.
// Combiners: [8] count word, [9] texture modes, [10] final ABCD, [11] final EFG, then 8 x (rgb in, rgb out,
// alpha in, alpha out) from [12]; [44] input texture, [45] dot mapping. [47] is the host's (PIXEL_KEY_HDR: with HDR the light added last, the specular colour and the final combiner's sum, goes on past white).
// Texture stages: from [8], 4 x (colour op, arg0, arg1, arg2, alpha op, arg0, arg1, arg2, result).
void MakePixelKey(uint32_t * key, bool combiners, const int * dimensions) {
	memset(key, 0, PIXEL_KEY_SIZE * sizeof *key);
	const DWORD * rs = D3D__RenderState;
	key[0] = combiners;
	key[PIXEL_KEY_HDR] = g_hostHdr;
	if (rs[RS_ALPHATESTENABLE]) key[1] = (rs[RS_ALPHAFUNC] & 7) + 1;
	if (rs[RS_FOGENABLE]) {
		DWORD mode = rs[RS_FOGTABLEMODE];
		key[2] = mode == 0 ? 1 : mode == 1 ? 2 : mode == 2 ? 3 : 4;
	}
	key[3] = rs[RS_SPECULARENABLE] != 0;
	for (int i = 0; i < 4; i++) {
		key[4 + i] = dimensions[i];
		if (dimensions[i] && D3D__TextureState[i][TSS_ALPHAKILL]) key[4 + i] |= 0x100;
		if (!combiners && (D3D__TextureState[i][TSS_TEXTURETRANSFORMFLAGS] & 0x100)) key[4 + i] |= 0x200;
	}
	if (combiners) {
		key[8] = rs[RS_PSCOMBINERCOUNT];
		key[9] = rs[RS_PSTEXTUREMODES];
		key[10] = rs[RS_PSFINALABCD];
		key[11] = rs[RS_PSFINALEFG];
		for (int i = 0; i < 8 && i < (int)(key[8] & 0xFF); i++) {
			key[12 + 4 * i] = rs[RS_PSRGBINPUTS0 + i];
			key[13 + 4 * i] = rs[RS_PSRGBOUTPUTS0 + i];
			key[14 + 4 * i] = rs[RS_PSALPHAINPUTS0 + i];
			key[15 + 4 * i] = rs[RS_PSALPHAOUTPUTS0 + i];
		}
		key[44] = rs[RS_PSINPUTTEXTURE];
		key[45] = rs[RS_PSDOTMAPPING];
	} else {
		for (int i = 0; i < 4; i++) {
			const DWORD * t = D3D__TextureState[i];
			uint32_t * k = key + 8 + 9 * i;
			if (t[TSS_COLOROP] <= 1) break;
			k[0] = t[TSS_COLOROP];
			k[1] = t[TSS_COLORARG0];
			k[2] = t[TSS_COLORARG1];
			k[3] = t[TSS_COLORARG2];
			k[4] = t[TSS_ALPHAOP];
			k[5] = t[TSS_ALPHAARG0];
			k[6] = t[TSS_ALPHAARG1];
			k[7] = t[TSS_ALPHAARG2];
			k[8] = t[TSS_RESULTARG];
		}
	}
}

static const char * PixelConstants = R"(
cbuffer PSC : register(b1) {
	float4 constant0[8];
	float4 constant1[8];
	float4 finalConstant0, finalConstant1;
	float4 fogColor;
	float4 textureFactor;
	float4 alphaReference;  // reference, fog start, fog end, fog density
	float4 textureScale[4];  // xy: the coordinates' scale; zw: the blur's step, 0 for none
	float4 bumpMatrix[4];
	float4 bumpLuminance[4];
};
SamplerState sampler0 : register(s0);
SamplerState sampler1 : register(s1);
SamplerState sampler2 : register(s2);
SamplerState sampler3 : register(s3);
)";

static std::string Register(uint32_t index) {
	static const char * names[16] = { "zero", "c0", "c1", "fogReg", "v0", "v1", "zero", "zero", "t0", "t1", "t2", "t3",
	                                  "r0", "r1", "v1r0", "efProduct" };
	return names[index & 15];
}

static std::string Mapped(const std::string & x, uint32_t mapping) {
	switch (mapping & 0xE0) {
	case 0x00: return "saturate(" + x + ")";
	case 0x20: return "(1 - saturate(" + x + "))";
	case 0x40: return "(2 * max(0, " + x + ") - 1)";
	case 0x60: return "(1 - 2 * max(0, " + x + "))";
	case 0x80: return "(max(0, " + x + ") - 0.5)";
	case 0xA0: return "(0.5 - max(0, " + x + "))";
	case 0xC0: return "(" + x + ")";
	default: return "(-(" + x + "))";
	}
}

static std::string Input(uint32_t byte, bool alpha) {
	std::string x = Register(byte);
	if (alpha) x += (byte & 0x10) ? ".a" : ".b";
	else x += (byte & 0x10) ? ".aaa" : ".rgb";
	return Mapped(x, byte);
}

static std::string OutputOp(const char * x, uint32_t flags) {
	std::string s = x;
	switch (flags & 0x38) {
	case 0x08: s = "(" + s + " - 0.5)"; break;
	case 0x10: s = "(" + s + " * 2)"; break;
	case 0x18: s = "((" + s + " - 0.5) * 2)"; break;
	case 0x20: s = "(" + s + " * 4)"; break;
	case 0x30: s = "(" + s + " * 0.5)"; break;
	}
	return "clamp(" + s + ", -1, 1)";
}

static void TextureFetch(std::string & s, int stage, int dimension, const char * coordinate, bool projected) {
	if (dimension == 3 || dimension == 6)
		Add(s, "texture%d.Sample(sampler%d, (%s).xyz%s)", stage, stage, coordinate, "");
	else if (projected)
		Add(s, "Fetch%d((%s).xy / (%s).w * textureScale[%d].xy)", stage, coordinate, coordinate, stage);
	else
		Add(s, "Fetch%d((%s).xy * textureScale[%d].xy)", stage, coordinate, stage);
}

static void Combiners(std::string & s, const uint32_t * key) {
	uint32_t count = key[8] & 0xFF, countFlags = key[8] >> 8;
	for (int stage = 0; stage < 4; stage++) {
		uint32_t mode = (key[9] >> (5 * stage)) & 31;
		int dimension = key[4 + stage] & 0xFF;
		char in[16], previous[8];
		snprintf(in, sizeof in, "i.t%d", stage);
		// the stage a dependent mode reads from
		int source = 0;
		if (stage == 2) source = (key[44] >> 16) & 1;
		if (stage == 3) source = (key[44] >> 20) & 3;
		snprintf(previous, sizeof previous, "t%d", source);
		Add(s, "\tfloat4 t%d = float4(0, 0, 0, 1);\n", stage);
		if (mode == 0) continue;
		if (mode == 4) {
			Add(s, "\tt%d = saturate(%s);\n", stage, in);
		} else if (mode == 5) {
			Add(s, "\tclip(%s.x); clip(%s.y); clip(%s.z); clip(%s.w);\n", in, in, in, in);
		} else if (mode == 0x11) {
			Add(s, "\tfloat dot%d = dot(i.t%d.xyz, %s.rgb);\n", stage, stage, previous);
			Add(s, "\tt%d = float4(dot%d.xxx, 1);\n", stage, stage);
		} else if (!dimension) {
			Add(s, "\tt%d = float4(1, 1, 1, 1);\n", stage);
		} else {
			if (mode == 6 || mode == 7) {
				Add(s, "\tfloat2 offset%d = float2(dot(bumpMatrix[%d].xy, %s.bg * 2 - 1), dot(bumpMatrix[%d].zw, %s.bg * 2 - 1));\n",
				    stage, stage, previous, stage, previous);
				char coordinate[80];
				snprintf(coordinate, sizeof coordinate, "float4(i.t%d.xy + offset%d, 0, 1)", stage, stage);
				Add(s, "\tt%d = ", stage);
				TextureFetch(s, stage, dimension, coordinate, false);
				s += ";\n";
				if (mode == 7)
					Add(s, "\tt%d.rgb *= saturate(%s.r * bumpLuminance[%d].x + bumpLuminance[%d].y);\n", stage, previous, stage, stage);
			} else if (mode == 0x0F || mode == 0x10) {
				char coordinate[64];
				snprintf(coordinate, sizeof coordinate, "float4(%s.%s, 0, 1)", previous, mode == 0x0F ? "ar" : "gb");
				Add(s, "\tt%d = ", stage);
				TextureFetch(s, stage, dimension, coordinate, false);
				s += ";\n";
			} else {
				Add(s, "\tt%d = ", stage);
				TextureFetch(s, stage, dimension, in, mode == 1);
				s += ";\n";
			}
		}
		if (key[4 + stage] & 0x100) Add(s, "\tif (t%d.a == 0) discard;\n", stage);
	}
	s += "\tfloat4 r0 = float4(0, 0, 0, 1), r1 = float4(0, 0, 0, 0);\n";
	if ((key[9] & 31) != 0) s += "\tr0.a = t0.a;\n";
	s += "\tfloat4 c0, c1, v1r0 = 0, efProduct = 0;\n";
	for (uint32_t i = 0; i < count && i < 8; i++) {
		uint32_t rgbIn = key[12 + 4 * i], rgbOut = key[13 + 4 * i], alphaIn = key[14 + 4 * i], alphaOut = key[15 + 4 * i];
		Add(s, "\t{\n\t\tc0 = constant0[%u];\n\t\tc1 = constant1[%u];\n", (countFlags & 0x10) ? i : 0, (countFlags & 0x100) ? i : 0);
		const char * mux = "r0.a >= 0.5";
		for (int part = 0; part < 2; part++) {
			bool alpha = part == 1;
			uint32_t word = alpha ? alphaIn : rgbIn, out = alpha ? alphaOut : rgbOut;
			uint32_t flags = out >> 12;
			const char * type = alpha ? "float" : "float3";
			const char * p = alpha ? "a" : "c";
			std::string a = Input(word >> 24, alpha), b = Input((word >> 16) & 0xFF, alpha);
			std::string cc = Input((word >> 8) & 0xFF, alpha), d = Input(word & 0xFF, alpha);
			bool abDot = !alpha && (flags & 2), cdDot = !alpha && (flags & 1);
			if (abDot) Add(s, "\t\t%s %sab = dot(%s, %s).xxx;\n", type, p, a.c_str(), b.c_str());
			else Add(s, "\t\t%s %sab = %s * %s;\n", type, p, a.c_str(), b.c_str());
			if (cdDot) Add(s, "\t\t%s %scd = dot(%s, %s).xxx;\n", type, p, cc.c_str(), d.c_str());
			else Add(s, "\t\t%s %scd = %s * %s;\n", type, p, cc.c_str(), d.c_str());
			if (flags & 4) Add(s, "\t\t%s %ssum = (%s) ? %scd : %sab;\n", type, p, mux, p, p);
			else Add(s, "\t\t%s %ssum = %sab + %scd;\n", type, p, p, p);
		}
		// both halves are computed from the registers as they were before the stage writes
		for (int part = 0; part < 2; part++) {
			bool alpha = part == 1;
			uint32_t out = alpha ? alphaOut : rgbOut, flags = out >> 12;
			const char * channels = alpha ? ".a" : ".rgb";
			char p = alpha ? 'a' : 'c';
			uint32_t cdReg = out & 15, abReg = (out >> 4) & 15, sumReg = (out >> 8) & 15;
			char name[8];
			if (abReg) {
				snprintf(name, sizeof name, "%cab", p);
				Add(s, "\t\t%s%s = %s;\n", Register(abReg).c_str(), channels, OutputOp(name, flags).c_str());
				if (!alpha && (flags & 0x80)) Add(s, "\t\t%s.a = %s.b;\n", Register(abReg).c_str(), Register(abReg).c_str());
			}
			if (cdReg) {
				snprintf(name, sizeof name, "%ccd", p);
				Add(s, "\t\t%s%s = %s;\n", Register(cdReg).c_str(), channels, OutputOp(name, flags).c_str());
				if (!alpha && (flags & 0x40)) Add(s, "\t\t%s.a = %s.b;\n", Register(cdReg).c_str(), Register(cdReg).c_str());
			}
			if (sumReg) {
				snprintf(name, sizeof name, "%csum", p);
				Add(s, "\t\t%s%s = %s;\n", Register(sumReg).c_str(), channels, OutputOp(name, flags).c_str());
			}
		}
		s += "\t}\n";
	}
	uint32_t abcd = key[10], efg = key[11];
	if (abcd == 0 && efg == 0) {
		if (key[3]) s += key[PIXEL_KEY_HDR] ? "\tr0.rgb = max(r0.rgb + v1.rgb, 0);\n" : "\tr0.rgb = saturate(r0.rgb + v1.rgb);\n";
		if (key[2]) s += "\tr0.rgb = lerp(fogColor.rgb, r0.rgb, fogFactor);\n";
		s += "\tfloat4 result = r0;\n";
	} else {
		uint32_t settings = efg & 0xFF;
		s += "\tc0 = finalConstant0;\n\tc1 = finalConstant1;\n";
		std::string r1term = (settings & 0x40) ? "(1 - saturate(v1.rgb))" : "v1.rgb";
		std::string r0term = (settings & 0x20) ? "(1 - saturate(r0.rgb))" : "r0.rgb";
		Add(s, "\tv1r0 = float4(%s + %s, 0);\n", r1term.c_str(), r0term.c_str());
		if (settings & 0x80) s += "\tv1r0 = saturate(v1r0);\n";
		Add(s, "\tefProduct = float4(%s * %s, 0);\n", Input(efg >> 24, false).c_str(), Input((efg >> 16) & 0xFF, false).c_str());
		Add(s, "\tfloat3 fa = %s, fb = %s, fc = %s, fd = %s;\n", Input(abcd >> 24, false).c_str(),
		    Input((abcd >> 16) & 0xFF, false).c_str(), Input((abcd >> 8) & 0xFF, false).c_str(), Input(abcd & 0xFF, false).c_str());
		Add(s, "\tfloat4 result = float4(%s, %s);\n", key[PIXEL_KEY_HDR] ? "max(lerp(fc, fb, fa) + fd, 0)" : "saturate(lerp(fc, fb, fa) + fd)",
		    Input((efg >> 8) & 0xFF, true).c_str());
	}
}

static std::string StageArgument(uint32_t argument, int stage) {
	std::string x;
	switch (argument & 0xF) {
	case 0: x = "v0"; break;
	case 1: x = "current"; break;
	case 2: x = "t" + std::to_string(stage); break;
	case 3: x = "textureFactor"; break;
	case 4: x = "v1"; break;
	default: x = "temporary"; break;
	}
	if (argument & 0x20) x = "(" + x + ").aaaa";
	if (argument & 0x10) x = "(1 - " + x + ")";
	return x;
}

static std::string StageOp(uint32_t op, const std::string & a0, const std::string & a1, const std::string & a2, int stage) {
	std::string t = "t" + std::to_string(stage);
	switch (op) {
	case 2: return a1;
	case 3: return a2;
	case 4: return a1 + " * " + a2;
	case 5: return a1 + " * " + a2 + " * 2";
	case 6: return a1 + " * " + a2 + " * 4";
	case 7: return a1 + " + " + a2;
	case 8: return a1 + " + " + a2 + " - 0.5";
	case 9: return "(" + a1 + " + " + a2 + " - 0.5) * 2";
	case 10: return a1 + " - " + a2;
	case 11: return a1 + " + " + a2 + " - " + a1 + " * " + a2;
	case 12: return "lerp(" + a2 + ", " + a1 + ", v0.a)";
	case 13: return "lerp(" + a2 + ", " + a1 + ", current.a)";
	case 14: return "lerp(" + a2 + ", " + a1 + ", " + t + ".a)";
	case 15: return "lerp(" + a2 + ", " + a1 + ", textureFactor.a)";
	case 16: return a1 + " + " + a2 + " * (1 - " + t + ".a)";
	case 17: return a1;
	case 18: return a1 + " + (" + a1 + ").a * " + a2;
	case 19: return a1 + " * " + a2 + " + (" + a1 + ").a";
	case 20: return "(1 - (" + a1 + ").a) * " + a2 + " + " + a1;
	case 21: return "(1 - " + a1 + ") * " + a2 + " + (" + a1 + ").a";
	case 22: return "(float4)saturate(4 * dot((" + a1 + ").rgb - 0.5, (" + a2 + ").rgb - 0.5))";
	case 23: return a0 + " + " + a1 + " * " + a2;
	case 24: return "lerp(" + a2 + ", " + a1 + ", " + a0 + ")";
	default: return "current";
	}
}

static void TextureStages(std::string & s, const uint32_t * key) {
	for (int stage = 0; stage < 4; stage++) {
		int dimension = key[4 + stage] & 0xFF;
		Add(s, "\tfloat4 t%d = float4(1, 1, 1, 1);\n", stage);
		if (!dimension || !key[8 + 9 * stage]) continue;
		char in[8];
		snprintf(in, sizeof in, "i.t%d", stage);
		Add(s, "\tt%d = ", stage);
		TextureFetch(s, stage, dimension, in, (key[4 + stage] & 0x200) != 0);
		s += ";\n";
		if (key[4 + stage] & 0x100) Add(s, "\tif (t%d.a == 0) discard;\n", stage);
	}
	s += "\tfloat4 current = v0, temporary = 0;\n";
	// As the Xbox's runtime builds its combiners (XDK/D3D/combiner.cpp, CombinerInput): a half of a stage (colour or
	// alpha) that reads the texture of a stage without one selects the current colour instead, the diffuse in stage 0.
	// White in its place drew the cars' shadow meshes white, their second stage left reading a texture taken away.
	auto readsMissing = [&](int stage, uint32_t op, const uint32_t * args) {
		if (key[4 + stage] & 0xFF) return false;
		if (op == 14 || op == 16) return true;   // blended by the texture's alpha
		bool use0 = op == 23 || op == 24, use1 = op != 3, use2 = op != 2 && op != 17;
		auto texture = [](uint32_t a) { return (a & 0xF) == 2; };
		return (use0 && texture(args[0])) || (use1 && texture(args[1])) || (use2 && texture(args[2]));
	};
	for (int stage = 0; stage < 4; stage++) {
		const uint32_t * k = key + 8 + 9 * stage;
		if (!k[0]) break;
		std::string colour = readsMissing(stage, k[0], k + 1) ? std::string("current")
			: StageOp(k[0], StageArgument(k[1], stage), StageArgument(k[2], stage), StageArgument(k[3], stage), stage);
		std::string alpha = k[4] <= 1 || readsMissing(stage, k[4], k + 5) ? std::string("current")
			: StageOp(k[4], StageArgument(k[5], stage), StageArgument(k[6], stage), StageArgument(k[7], stage), stage);
		const char * target = (k[8] & 0xF) == 5 ? "temporary" : "current";
		Add(s, "\t{\n\t\tfloat4 colour = %s;\n\t\tfloat4 alpha = %s;\n\t\t%s = saturate(float4(colour.rgb, alpha.a));\n\t}\n",
		    colour.c_str(), alpha.c_str(), target);
	}
	s += "\tfloat4 result = current;\n";
	if (key[3]) s += key[PIXEL_KEY_HDR] ? "\tresult.rgb = result.rgb + v1.rgb;\n" : "\tresult.rgb = saturate(result.rgb + v1.rgb);\n";
	if (key[2]) s += "\tresult.rgb = lerp(fogColor.rgb, result.rgb, fogFactor);\n";
}

std::string PixelSource(const uint32_t * key, size_t) {
	std::string s = ShaderCommonSource();
	s += PixelConstants;
	for (int i = 0; i < 4; i++) {
		int dimension = key[4 + i] & 0xFF;
		const char * type = dimension == 3 ? "Texture3D" : dimension == 6 ? "TextureCube" : "Texture2D";
		Add(s, "%s texture%d : register(t%d);\n", type, i, i);
		// a 2D fetch, blurred where the host asks (textureScale.zw: a small picture of the scene stretched over the
		// screen, the boost's ghost of the frame before): the middle and two rings of eight bilinear taps, 1.5 and 3
		// texels out, weighted as a tent
#ifdef __vita__   // (never blurred there: asked for every texel of every draw, the asking alone was most of the frame)
		if (dimension != 3 && dimension != 6)
			Add(s, "float4 Fetch%d(float2 uv) { return texture%d.Sample(sampler%d, uv); }\n", i, i, i);
#else
		if (dimension != 3 && dimension != 6)
			Add(s, "float4 Fetch%d(float2 uv) {\n"
			       "\tfloat2 step = textureScale[%d].zw;\n"
			       "\tfloat4 sum = texture%d.Sample(sampler%d, uv);\n"
			       "\tif (step.x == 0) return sum;\n"
			       "\tsum *= 4;\n"
			       "\t[unroll] for (int k = 0; k < 8; k++) {\n"
			       "\t\tfloat a = k * 0.785398, b = a + 0.392699;\n"
			       "\t\tsum += texture%d.SampleLevel(sampler%d, uv + float2(cos(a), sin(a)) * step * 1.5, 0) * 2;\n"
			       "\t\tsum += texture%d.SampleLevel(sampler%d, uv + float2(cos(b), sin(b)) * step * 3.0, 0);\n"
			       "\t}\n"
			       "\treturn sum / 28;\n"
			       "}\n", i, i, i, i, i, i, i, i);
#endif
		// a texture without alpha (PIXEL_OPAQUE: the boost's R5G6B5 pictures of the scene, kept by the host with the
		// alpha its draws wrote) reads alpha 1
		if (dimension != 3 && dimension != 6 && (key[4 + i] & PIXEL_OPAQUE)) {
			std::string from = "float4 Fetch" + std::to_string(i) + "(float2 uv) {";
			s.replace(s.rfind(from), from.size(), "float4 FetchRaw" + std::to_string(i) + "(float2 uv) {");
			Add(s, "float4 Fetch%d(float2 uv) { return float4(FetchRaw%d(uv).rgb, 1); }\n", i, i);
		}
	}
	s += "float4 main(V2P i) : SV_Target {\n";
	s += "\tfloat4 zero = 0, v0 = i.d0, v1 = i.d1;\n";
	switch (key[2]) {
	case 1: s += "\tfloat fogFactor = saturate(i.fog);\n"; break;
	case 2: s += "\tfloat fogFactor = saturate(exp(-i.fog * alphaReference.w));\n"; break;
	case 3: s += "\tfloat fogFactor = saturate(exp(-pow(i.fog * alphaReference.w, 2)));\n"; break;
	case 4: s += "\tfloat fogFactor = saturate((alphaReference.z - i.fog) / (alphaReference.z - alphaReference.y));\n"; break;
	default: s += "\tfloat fogFactor = 1;\n"; break;
	}
	s += "\tfloat4 fogReg = float4(fogColor.rgb, fogFactor);\n";
	if (key[0]) Combiners(s, key);
	else TextureStages(s, key);
	if (key[1]) {
		static const char * tests[8] = { "false", "a < r", "a == r", "a <= r", "a > r", "a != r", "a >= r", "true" };
#ifdef __vita__   // (the same, without whole numbers, which its pixel processor makes of floats the long way)
		static const char * reals[8] = { "false", "a < r - 0.5", "abs(a - r) <= 0.5", "a < r + 0.5", "a >= r + 0.5", "abs(a - r) > 0.5", "a >= r - 0.5", "true" };
		if (key[1] != 8) Add(s, "\t{\n\t\tfloat a = result.a * 255, r = alphaReference.x;\n\t\tif (!(%s)) discard;\n\t}\n", reals[(key[1] - 1) & 7]);
		(void)tests;
#else
		Add(s, "\t{\n\t\tint a = (int)round(saturate(result.a) * 255), r = (int)alphaReference.x;\n\t\tif (!(%s)) discard;\n\t}\n",
		    tests[(key[1] - 1) & 7]);
#endif
	}
	// JSRF_VIEW=t0, t1, v0 or v1: draws that one input of the texture stages in place of the result
	static const char * view = getenv("JSRF_VIEW");
	if (view && !key[0] && (key[4] & 0xFF) == 2 && (key[5] & 0xFF) == 2) Add(s, "\tresult = float4(%s.rgb, 1);\n", view);
	s += "\treturn result;\n}\n";
#ifdef __vita__
	// a colour nothing reads is not asked of the vertex shader (gpu_vita.cpp's LinkFor leaves out what is not)
	for (const char * colour : { "v0", "v1" }) {
		size_t body = s.find("float4 main(V2P i)"), uses = 0;
		for (size_t at = body; (at = s.find(colour, at)) != std::string::npos; at += 2)
			uses += !isalnum((unsigned char)s[at - 1]) && s[at - 1] != '_' && !isalnum((unsigned char)s[at + 2]);
		std::string made = std::string(colour) + " = i.d" + colour[1];
		if (uses == 1) s.replace(s.find(made, body), made.size(), std::string(colour) + " = 0");
	}
#endif
	return s;
}
