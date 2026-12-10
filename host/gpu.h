// The graphics API under the Xbox device (device.cpp, textures.cpp): D3D11 (gpu_d3d11.cpp), D3D12 (gpu_d3d12.cpp) or
// Vulkan (gpu_vulkan.cpp), chosen by the launcher (jsrf.ini "renderer"). Everything is called on the game's thread,
// but CreateShader and ShaderCached, which the shader compile threads call too.
#pragma once
#include <windows.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace gpu {

struct Texture;   // a texture, a render target or a depth buffer
struct Shader;    // a vertex or pixel shader, made from HLSL
struct Geometry;  // the vertices and indices of a draw that repeats, kept on the GPU (device.cpp's geometry cache)

enum Format : uint8_t { FORMAT_BGRA8, FORMAT_BC1, FORMAT_BC2, FORMAT_BC3, FORMAT_DEPTH,
                        FORMAT_MOTION /* two 16-bit floats: a target of the draws' motion (Draw::motion) */,
                        // HDR (SetHdr): a colour target of four 16-bit floats, in place of BGRA8, which holds what is
                        // brighter than white too; and the picture as an HDR display takes it (10 bits a colour, HDR10)
                        FORMAT_FLOAT16, FORMAT_HDR10 };
enum Kind : uint8_t { KIND_2D, KIND_3D, KIND_CUBE };

struct TextureDesc {
	UINT width = 1, height = 1, depth = 1, levels = 1;
	Format format = FORMAT_BGRA8;
	Kind kind = KIND_2D;
	bool target = false;         // drawn to: a colour target (BGRA8, FLOAT16, HDR10) or a depth buffer (DEPTH)
	bool generateMips = false;   // a full chain of levels, made from the first (levels is ignored)
	UINT samples = 1;            // of a target: multisampled when more (Samples() tells what the card can do); what
	                             // samples it or copies it gets the samples' average
};

// The data of one level of one face: faces first, each with its levels (D3D11's subresource order).
struct SubData {
	const void * data;
	UINT rowPitch, slicePitch;   // bytes a row (of blocks, compressed) and a slice of a volume
};

enum Blend : uint8_t {
	BLEND_ZERO, BLEND_ONE, BLEND_SRC_COLOR, BLEND_INV_SRC_COLOR, BLEND_SRC_ALPHA, BLEND_INV_SRC_ALPHA, BLEND_DEST_ALPHA,
	BLEND_INV_DEST_ALPHA, BLEND_DEST_COLOR, BLEND_INV_DEST_COLOR, BLEND_SRC_ALPHA_SAT, BLEND_FACTOR, BLEND_INV_FACTOR
};
enum BlendOp : uint8_t { OP_ADD, OP_SUBTRACT, OP_REV_SUBTRACT, OP_MIN, OP_MAX };
enum StencilOp : uint8_t { STENCIL_KEEP, STENCIL_ZERO, STENCIL_REPLACE, STENCIL_INCR_SAT, STENCIL_DECR_SAT, STENCIL_INVERT,
                           STENCIL_INCR, STENCIL_DECR };
// comparisons: 0 never, 1 less, 2 equal, 3 less or equal, 4 greater, 5 not equal, 6 greater or equal, 7 always
enum Cull : uint8_t { CULL_NONE, CULL_FRONT, CULL_BACK };   // clockwise triangles are the front, as D3D's default
enum Topology : uint8_t { TOPOLOGY_POINTS, TOPOLOGY_LINES, TOPOLOGY_LINE_STRIP, TOPOLOGY_TRIANGLES, TOPOLOGY_TRIANGLE_STRIP };
enum Address : uint8_t { ADDRESS_WRAP, ADDRESS_MIRROR, ADDRESS_CLAMP, ADDRESS_BORDER };

// The fixed state of a draw. Compared and hashed as bytes: made zeroed, every byte set.
struct State {
	uint8_t blendEnable, srcColour, dstColour, srcAlpha, dstAlpha, blendOp, writeMask;   // writeMask: 1 r, 2 g, 4 b, 8 a
	uint8_t depthEnable, depthWrite, depthFunc;
	uint8_t stencilEnable, stencilRead, stencilWrite, stencilFail, stencilDepthFail, stencilPass, stencilFunc;
	uint8_t wireframe, cull, topology;
	int32_t depthBias;   // in units of the depth buffer's resolution
};

struct Sampler {   // compared and hashed as bytes, as State
	uint8_t minLinear, magLinear, mipLinear, anisotropic, maxAnisotropy;
	uint8_t address[3];
	float lodBias, maxLod;   // maxLod 0: the first level only
	float border[4];
};

struct Draw {
	Texture * colour;
	Texture * depth;                  // or null
	Texture * motion = nullptr;       // or null: a second target (FORMAT_MOTION) the pixel shader's SV_Target1 goes to, unblended
	Texture * textures[4];            // or null
	Sampler samplers[4];              // of the stages with a texture: the others' are not looked at
	float viewport[4];                // x, y, width, height in pixels; depth 0 to 1
	RECT scissor;
	Shader * vertexShader, * pixelShader;
	State state;
	float blendFactor[4];
	uint8_t stencilRef;
	const void * vertexConstants;     // register b0: as many bytes as the vertex shader's constants are
	UINT vertexConstantBytes;
	const void * pixelConstants;      // register b1
	UINT pixelConstantBytes;
	Geometry * geometry;              // the vertices and indices, or null: those below, sent with the draw
	const float * vertices;           // float4 a vertex shader input, as the vertex shader's attributes say; or null
	UINT stride, vertexCount;
	const uint32_t * indices;
	UINT indexCount;
};

enum Stage { STAGE_VERTEX, STAGE_PIXEL };

class Device {
public:
	virtual ~Device() {}
	virtual const char * Name() = 0;

	virtual Texture * CreateTexture(const TextureDesc & desc, const SubData * initial) = 0;   // null when it fails
	virtual void Release(Texture * texture) = 0;    // once the draws recorded with it are done
	virtual void ClearColour(Texture * target, const float rgba[4], const RECT * rects, UINT count) = 0;   // rects null: all
	virtual void ClearDepth(Texture * target, bool depth, bool stencil, float z, uint8_t s) = 0;
	virtual void Copy(Texture * to, Texture * from) = 0;   // the same size and format
	// The pixels of a colour target, BGRA, top row first; waits for the GPU. Of a FLOAT16 target, what is brighter
	// than white is white.
	virtual bool Read(Texture * texture, std::vector<uint8_t> & pixels, UINT & width, UINT & height) = 0;

	// attributes: the vertex shader's inputs (ATTRn, a float4 each, in order); shaders are cached in shaders\.
	virtual Shader * CreateShader(Stage stage, const std::string & source, uint16_t attributes) = 0;   // null when it fails
	virtual bool ShaderCached(Stage stage, const std::string & source) = 0;

	// Vertices (stride bytes each, float4 an input) and indices kept for the draws to come; null when it fails.
	virtual Geometry * CreateGeometry(const float * vertices, UINT stride, UINT vertexCount, const uint32_t * indices,
	                                  UINT indexCount) = 0;
	virtual void Release(Geometry * geometry) = 0;   // once the draws recorded with it are done

	virtual void Submit(const Draw & draw) = 0;

	// The most samples a target can have, wanted at most.
	virtual UINT Samples(UINT wanted) = 0;
	// Temporal anti-aliasing (DLAA, on D3D12 with an NVIDIA RTX card): whether there is any, and a frame of it. colour
	// is the scene drawn moved by jitter (in pixels, x right and y down), depth its depth buffer and motion where each
	// pixel was in the frame before less where it is, in shares of the picture's size; reset when the frame before is
	// not the picture before this one. colour is left the smoothed picture. False when it was not done.
	virtual bool CanAntiAlias() { return false; }
	virtual bool AntiAlias(Texture * colour, Texture * depth, Texture * motion, float jitterX, float jitterY, bool reset) { return false; }
	// The renderer's own upscaler (MetalFX's spatial scaler on Metal): from, a scene drawn smaller than it is shown
	// (a render scale under 100%), brought up to the size of to and drawn into it. False when it was not done: the
	// caller then scales it itself.
	virtual bool Upscale(Texture * to, Texture * from) { return false; }
	// HDR: the window's buffers as an HDR display takes them (HDR10: 10 bits a colour, the PQ curve, BT.2020's
	// colours), or as before. True when they are HDR10 now: EndFrame's picture is then a FORMAT_HDR10 one. False
	// where the display (DisplayHdr) or the card has no HDR.
	virtual bool SetHdr(bool on) { return false; }
	// The mastering information sent with HDR10 pictures, which the display's own tone mapping reads: the brightest
	// the picture goes (also the brightest of any one scene), and the average of a frame at its brightest, in nits. The
	// colours are BT.2020's, the darkest 0.0001 nits. Kept and sent again whenever the window's buffers are made
	// again or HDR is switched on; none is sent while HDR is off.
	virtual void SetHdrMetadata(float maxNits, float maxAverageNits) {}
	// The end of a frame: back's picture, width by height (scaled to that when it is larger: supersampling), in the
	// middle of the window's (black around it), sent to the GPU; Present then shows it.
	virtual void EndFrame(Texture * back, UINT width, UINT height) = 0;
	virtual void Present() = 0;
	virtual void SetVSync(bool on) = 0;   // Present waits for the display's refresh
	virtual void Resize(UINT width, UINT height) = 0;   // of the window's buffers
};

Device * CreateD3D11(HWND window, UINT width, UINT height);
Device * CreateD3D12(HWND window, UINT width, UINT height);    // null when the machine has no D3D12
Device * CreateVulkan(HWND window, UINT width, UINT height);   // null when Vulkan or dxcompiler.dll is missing
Device * CreateMetal(HWND window, UINT width, UINT height);    // macOS: Metal 4 (gpu_metal.mm); null without it

// Whether the display the window is on shows HDR now (Windows' "Use HDR" is on), and the brightest it shows, in nits.
bool DisplayHdr(HWND window, float * peak);
// HDR10's static metadata on a DXGI swap chain (D3D11's and D3D12's): with hdr, BT.2020's primaries, the white D65, the
// darkest 0.0001 nits and the brightest maxNits (also the brightest of any one frame) with the frame average
// averageNits; without it (or with no brightest yet, 0) none. Not an error where the system has no such call.
void SendDxgiHdrMetadata(void * swapChain, bool hdr, float maxNits, float averageNits);
// The pixels of a FORMAT_FLOAT16 picture (rows of rowPitch bytes) as BGRA, for Read.
void FloatToBgra(const void * data, UINT rowPitch, UINT width, UINT height, std::vector<uint8_t> & pixels);

// shaders\ beside the executable: the file a compiled shader of source is kept in
std::wstring ShaderCachePath(const std::string & source, const char * profile, uint32_t flags);

}  // namespace gpu

extern gpu::Device * g_gpu;
