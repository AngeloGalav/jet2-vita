// The Xbox D3D8 types and constants the host reads, as the XDK headers lay them out.
#pragma once
#include <windows.h>
#include <stdint.h>
#include <string>
#include <type_traits>
#include "gpu.h"

// The XDK's D3D8Types.h packs its structures by 4, and on x64 the game's units are compiled packed by 4: the
// structures the game and the host share (pointers after 4-byte fields) are laid out the same here.
#pragma pack(push, 4)

#ifdef JET_WIDE
// build.py --wide: the field is 32 bits in the game's own D3D structures (the XDK's headers, the files' resources),
// whose layout the game shares. The wide build serves the game's memory from the one window 4 GB to 8 GB (host/lowmem.cpp),
// so the field holds the low half of an address and the upper half is that window's: a stand-in until the
// structure can hold the address.
struct XAddr {
	DWORD v;
	XAddr() = default;
	template <class T> XAddr & operator=(T * p) { v = (DWORD)(size_t)p; return *this; }
	template <class I, class = typename std::enable_if<std::is_integral<I>::value>::type> XAddr & operator=(I x) { v = (DWORD)x; return *this; }
	operator size_t() const { return v ? 0x100000000ull | v : 0; }
	template <class T> operator T *() const { return (T *)(size_t)(size_t(*this)); }
	XAddr & operator+=(size_t n) { v += (DWORD)n; return *this; }
};
static_assert(sizeof(XAddr) == 4, "XAddr");
struct XResource {
	DWORD Common;
	XAddr Data;
	DWORD Lock;
};
#else
struct XResource {
	DWORD Common;
	DWORD Data;
	DWORD Lock;
};
#endif

struct XPixelContainer : XResource {
	DWORD Format;
	DWORD Size;
};

// What the host keeps behind a resource it created itself (XCOMMON_CREATED).
struct XHostResource : XPixelContainer {
	DWORD magic;
	XHostResource * parent;
	void * memory;
};

constexpr DWORD XCOMMON_REFCOUNT = 0x0000FFFF;
constexpr DWORD XCOMMON_TYPE = 0x00070000;
constexpr DWORD XCOMMON_VERTEXBUFFER = 0x00000000;
constexpr DWORD XCOMMON_INDEXBUFFER = 0x00010000;
constexpr DWORD XCOMMON_TEXTURE = 0x00040000;
constexpr DWORD XCOMMON_SURFACE = 0x00050000;
constexpr DWORD XCOMMON_CREATED = 0x01000000;
constexpr DWORD XHOST_MAGIC = 0x54534F48;

struct XMatrix { float m[4][4]; };
struct XViewport { DWORD X, Y, Width, Height; float MinZ, MaxZ; };
struct XRect { LONG x1, y1, x2, y2; };
struct XLockedRect { INT Pitch; void * pBits; };
struct XLockedBox { INT RowPitch, SlicePitch; void * pBits; };
struct XSurfaceDesc { DWORD Format, Type, Usage; UINT Size; DWORD MultiSampleType; UINT Width, Height; };
struct XDisplayMode { UINT Width, Height, RefreshRate; DWORD Flags, Format; };
struct XRasterStatus { BOOL InVBlank; UINT ScanLine; };
struct XVBlankData { DWORD VBlank, Swap, Flags; };
struct XLight {
	DWORD Type;
	float Diffuse[4], Specular[4], Ambient[4];
	float Position[3], Direction[3];
	float Range, Falloff, Attenuation0, Attenuation1, Attenuation2, Theta, Phi;
};
struct XMaterial { float Diffuse[4], Ambient[4], Specular[4], Emissive[4], Power; };
struct XPresentParameters {
	UINT BackBufferWidth, BackBufferHeight;
	DWORD BackBufferFormat;
	UINT BackBufferCount;
	DWORD MultiSampleType, SwapEffect;
	void * hDeviceWindow;
	BOOL Windowed, EnableAutoDepthStencil;
	DWORD AutoDepthStencilFormat, Flags;
	UINT RefreshRate, PresentationInterval;
};

#pragma pack(pop)

// Render states (D3DRENDERSTATETYPE).
enum {
	RS_PSALPHAINPUTS0 = 0, RS_PSFINALABCD = 8, RS_PSFINALEFG = 9, RS_PSCONSTANT0 = 10, RS_PSCONSTANT1 = 18,
	RS_PSALPHAOUTPUTS0 = 26, RS_PSRGBINPUTS0 = 34, RS_PSFINALCONSTANT0 = 43, RS_PSFINALCONSTANT1 = 44,
	RS_PSRGBOUTPUTS0 = 45, RS_PSCOMBINERCOUNT = 53, RS_PSDOTMAPPING = 55, RS_PSINPUTTEXTURE = 56,
	RS_ZFUNC = 57, RS_ALPHAFUNC, RS_ALPHABLENDENABLE, RS_ALPHATESTENABLE, RS_ALPHAREF, RS_SRCBLEND, RS_DESTBLEND,
	RS_ZWRITEENABLE, RS_DITHERENABLE, RS_SHADEMODE, RS_COLORWRITEENABLE, RS_STENCILZFAIL, RS_STENCILPASS,
	RS_STENCILFUNC, RS_STENCILREF, RS_STENCILMASK, RS_STENCILWRITEMASK, RS_BLENDOP, RS_BLENDCOLOR,
	RS_FOGENABLE = 82, RS_FOGTABLEMODE, RS_FOGSTART, RS_FOGEND, RS_FOGDENSITY, RS_RANGEFOGENABLE,
	RS_LIGHTING = 92, RS_SPECULARENABLE, RS_LOCALVIEWER, RS_COLORVERTEX,
	RS_SPECULARMATERIALSOURCE = 100, RS_DIFFUSEMATERIALSOURCE, RS_AMBIENTMATERIALSOURCE, RS_EMISSIVEMATERIALSOURCE,
	RS_AMBIENT = 105,
	RS_PSTEXTUREMODES = 117, RS_VERTEXBLEND, RS_FOGCOLOR, RS_FILLMODE, RS_BACKFILLMODE, RS_TWOSIDEDLIGHTING,
	RS_NORMALIZENORMALS, RS_ZENABLE, RS_STENCILENABLE, RS_STENCILFAIL, RS_FRONTFACE, RS_CULLMODE,
	RS_TEXTUREFACTOR, RS_ZBIAS, RS_LOGICOP, RS_EDGEANTIALIAS, RS_MULTISAMPLEANTIALIAS, RS_MULTISAMPLEMASK,
	RS_MULTISAMPLEMODE, RS_MULTISAMPLERTMODE, RS_SHADOWFUNC, RS_LINEWIDTH, RS_DXT1NOISE, RS_YUVENABLE,
	RS_OCCLUSIONCULL, RS_STENCILCULL, RS_ROPZCMPALWAYSREAD, RS_ROPZREAD, RS_DONOTCULLUNCOMPRESSED,
	RS_MAX = 146
};

// Texture stage states (D3DTEXTURESTAGESTATETYPE).
enum {
	TSS_ADDRESSU, TSS_ADDRESSV, TSS_ADDRESSW, TSS_MAGFILTER, TSS_MINFILTER, TSS_MIPFILTER, TSS_MIPMAPLODBIAS,
	TSS_MAXMIPLEVEL, TSS_MAXANISOTROPY, TSS_COLORKEYOP, TSS_COLORSIGN, TSS_ALPHAKILL, TSS_COLOROP, TSS_COLORARG0,
	TSS_COLORARG1, TSS_COLORARG2, TSS_ALPHAOP, TSS_ALPHAARG0, TSS_ALPHAARG1, TSS_ALPHAARG2, TSS_RESULTARG,
	TSS_TEXTURETRANSFORMFLAGS, TSS_BUMPENVMAT00, TSS_BUMPENVMAT01, TSS_BUMPENVMAT11, TSS_BUMPENVMAT10,
	TSS_BUMPENVLSCALE, TSS_BUMPENVLOFFSET, TSS_TEXCOORDINDEX, TSS_BORDERCOLOR, TSS_COLORKEYCOLOR
};

enum { TS_VIEW, TS_PROJECTION, TS_TEXTURE0, TS_WORLD = 6, TS_MAX = 10 };

extern "C" DWORD D3D__RenderState[RS_MAX];
extern "C" DWORD D3D__TextureState[4][32];

// A texture or surface header, decoded.
struct XTextureInfo {
	DWORD format;
	UINT width, height, depth, levels, pitch;
	bool linear, cube, volume;
};

XTextureInfo XDecodeTexture(const XPixelContainer * texture);
UINT XBitsPerPixel(DWORD format);
bool XIsCompressed(DWORD format);
bool XIsLinear(DWORD format);
bool XIsDepth(DWORD format);
UINT XLevelPitch(const XTextureInfo & info, UINT level);
UINT XLevelSize(const XTextureInfo & info, UINT level);
UINT XLevelOffset(const XTextureInfo & info, UINT face, UINT level);
UINT XTextureBytes(const XTextureInfo & info);

struct HostTexture {
	gpu::Texture * texture;
	float scaleU, scaleV;   // what multiplies a coordinate: 1/size for the linear formats, which count texels
	int dimension;          // 2, 3, or 6 for a cube
	bool hd;                // an HD replacement (the hd folder): filtered, through its mipmaps
};
bool HostGetTexture(const XPixelContainer * texture, HostTexture & out);
void HostTextureTouched(DWORD data);
void HostTextureFrame();

// Shader generation (shaders.cpp).
struct VertexKey {
	const DWORD * program;  // NV2A instructions, null for the fixed function pipeline
	UINT programLength;
	uint16_t attributes;    // the inputs the vertex supplies; the others come from the defaults
	uint32_t fixed[4];      // the fixed function switches, see FixedVertexSource
};
std::string ProgramVertexSource(const DWORD * program, UINT length, uint16_t attributes, bool velocity = false);
std::string FixedVertexSource(const uint32_t fixed[4], uint16_t attributes);
void RunVertexProgram(const DWORD * program, UINT length, const float v[16][4], const float c[192][4], float pos[4]);
void ProgramConstantsRead(const DWORD * program, UINT length, bool used[192]);
UINT ProgramConstantCount(const DWORD * program, UINT length);
std::string PixelSource(const uint32_t * key, size_t count);
std::string ShaderCommonSource(bool velocity = false);

constexpr int PIXEL_KEY_SIZE = 128;
constexpr int PIXEL_KEY_VELOCITY = 46;   // a word of the pixel key, from the host: 1 for the shader that writes the motion too (DLAA)
constexpr int PIXEL_KEY_HDR = 47;        // and 1 with HDR (g_hostHdr): the highlights added at a shader's end are not clamped to white
extern bool g_hostHdr;                   // host/device.cpp
constexpr int PIXEL_OPAQUE = 0x400;   // a stage of the pixel key: a texture without alpha whose host texture has it (shaders.cpp)
void MakePixelKey(uint32_t * key, bool combiners, const int * dimensions);

constexpr uint32_t FIXED_TRANSFORMED = 1, FIXED_LIGHTING = 2, FIXED_NORMALIZE = 4, FIXED_COLORVERTEX = 8,
                   FIXED_SPECULAR = 16, FIXED_FOG = 32, FIXED_RANGEFOG = 64, FIXED_LOCALVIEWER = 128,
                   FIXED_VELOCITY = 1 << 16;   // the shader of the scene under DLAA (the lights' count is from bit 8)
