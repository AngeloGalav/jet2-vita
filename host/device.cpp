// The Xbox D3D8 device, drawn through Vulkan, or Metal on a Mac (gpu.h). The XDK's inline functions keep D3D__RenderState and D3D__TextureState up to date,
// so the state is read from them when something is drawn.
#ifdef __vita__
#ifdef __vita__
#include <arm_neon.h>
#endif
#include <psp2/kernel/threadmgr.h>
#endif
#include <chrono>
#include "net.h"
#include "xd3d.h"
#include "video.h"
#include <malloc.h>
#include <math.h>
#include <process.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <algorithm>
#include <intrin.h>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "gpu.h"
#include "host.h"
#include "png.h"
extern "C" void HostNetCancel(void);   // host/online.cpp: leaves the online world

void HostCreateWindow();
void HostSkipToMission();
void HostScriptTick();
bool HostPlaying();
// Aligned memory of the host's malloc (the runtime's _aligned_malloc has a heap of its own, anywhere in the 64-bit
// address space, and the game is handed this memory: host/lowmem.cpp).
static void * AlignedAlloc(size_t bytes, size_t alignment) {
	char * raw = (char *)malloc(bytes + alignment + sizeof(void *));
	if (!raw) return nullptr;
	char * p = (char *)(((size_t)raw + sizeof(void *) + alignment - 1) & ~(alignment - 1));
	((void **)p)[-1] = raw;
	return p;
}
static void AlignedFree(void * p) {
	if (p) free(((void **)p)[-1]);
}

// The game's own render and texture states, which the XDK's inline functions write. What draws reads them by the names
// they have there, which on the Vita may be the drawing thread's copy.
static DWORD * const s_gameRender = D3D__RenderState;
static DWORD (* const s_gameTexture)[32] = D3D__TextureState;
#ifdef __vita__
// ---- the draws on a thread of their own (vita/src/draw_queue.h; JSRF_DRAWTHREAD=0: they are not) ----
//
// In a full street the game's thread was a third of its frame finding its objects' draws and half of it making them the
// graphics thread's. The second half can be another core's: what the game asks of the device while it draws is put in a
// queue, and done by a thread from there, in order. All state below (s_transforms, s_textures...) is then that thread's,
// and what the game may ask back has a copy on this side (s_game...).
//
// It is within the frame alone. Present waits for all of it, so nothing the logic frees or moves is still being drawn.
// So does whatever makes, frees or locks a resource, or changes a target (SettleDraws). And a draw is only queued when
// its vertices and indices are known not to change or are copied with it: any other is made as ever, by the game's thread,
// after the queue is done (HowToDraw).
#include "draw_queue.h"
static DrawQueue s_queue;
static bool s_async;      // the calls are queued in this frame; it changes in Present, when nothing is
#define s_queued s_queue.Mine()   // a queued call is being done: this is the queue's thread
alignas(16) static DWORD s_drawRender[RS_MAX], s_drawTexture[4][32];   // the states as of the draw being made
DWORD * g_drawRender = D3D__RenderState;              // these, or the game's own when nothing is queued (shaders.cpp too)
DWORD (* g_drawTexture)[32] = D3D__TextureState;
#define D3D__RenderState g_drawRender
#define D3D__TextureState g_drawTexture
#define LATER(...) if (s_async && !s_queued) { s_queue.Put(__VA_ARGS__); return; }
static DWORD s_sentRender[RS_MAX], s_sentTexture[4][32];   // the game's states as of the last call queued
static void SettleDraws();
static void RestQueue();
static void ChooseQueue();
#else
#define LATER(...)
static void SettleDraws() {}
#endif
void HostSettleDraws() { SettleDraws(); }

// The stage's sky and skyline are being drawn (JSRF/Files/StageBin.cpp, DrawStatic): shells round the camera, 3700 to 5000
// units away, drawn before anything else. With the draw distance past the original's they leave no depth, or they would
// hide all of the stage that is farther than they are.
static bool s_backdrop, s_gameBackdrop;   // (the draws', and the game's: the two are apart with the draws on a thread of their own)
// With the draw distance below it they would be cut off with the rest: they are drawn as if at the far plane itself
// (ReverseDepth), and the game's own test of what is too far (g_someMax, MUSASHI's) lets them by.
extern float g_someMax;
extern "C" void HostBackdrop(int on) {
	static float farthest;
	bool was = s_gameBackdrop, now = s_gameBackdrop = on && g_options.drawDistance != 5000;
	if (g_options.drawDistance < 5000 && now && !was) farthest = g_someMax, g_someMax = std::max(g_someMax, 5000.0f);
	if (was && !now && farthest > 0) g_someMax = farthest, farthest = 0;
	LATER([now](const uint8_t *) { s_backdrop = now; });
	s_backdrop = now;
}
// What is drawn meanwhile is drawn to know how much of it is seen (the sun: JSRF/Effect/CLensFlare.cpp). 0 where the
// renderer cannot tell; HostSeen then has nothing to say either.
static bool s_counted;
static void Counted(bool on) {
	LATER([on](const uint8_t *) { s_counted = on; });
	s_counted = on;
}
extern "C" int HostCounted(int on) {
#ifdef __vita__
	Counted(on != 0);
	return 1;
#else
	return 0;
#endif
}
extern "C" float HostSeen(void) { return g_gpu ? g_gpu->Seen() : -1; }

static bool s_menu;   // the HUD of play is not up (HostPlaying), as of the last frame: the 2D stays 4:3
static bool s_stage;  // a stage is up, a menu over it or not (HostStageUp), as of the last frame
bool HostStageUp();   // host/start.cpp

extern "C" DWORD * D3D__IndexData;
extern float g_viewVolume[4][2];          // MUSASHI's culling planes
struct _D3DMATRIX { float m[4][4]; };
extern _D3DMATRIX g_projectionBuffer;     // MUSASHI's projection matrix

// ---- the device ---------------------------------------------------------------------------------------------------

gpu::Device * g_gpu;
static bool s_device;   // made (InitDevice): g_gpu draws
static UINT s_guestWidth = 640, s_guestHeight = 480;
static UINT s_backWidth, s_backHeight;    // the host size of the back buffer
static UINT s_pictureWidth, s_pictureHeight;   // the size it is shown at: smaller when supersampled (the render scale)
static float s_wideScale = 1.0f;          // what x of clip space is multiplied by on the back buffer
// How much wider than the 4:3 picture a wide window is on each side, on the 640x480 picture before it is narrowed
static float HudOut() { return 320.0f * (1 - s_wideScale) / s_wideScale; }

struct Target {
	gpu::Texture * texture = nullptr;
	gpu::Texture * copy = nullptr;             // what is sampled while the target is also drawn to
	DWORD format = 0, size = 0;
	UINT width = 0, height = 0;                // of the guest surface
	UINT hostWidth = 0, hostHeight = 0;
	UINT samples = 1;                          // multisampled when more (anti-aliasing): the targets as large as the screen
	bool wide = false;
};
static std::unordered_map<size_t, Target *> s_colourTargets;
static std::map<std::pair<size_t, unsigned long long>, Target *> s_depthTargets;
// Moves on when a target is made or let go: what a draw remembers of the targets (CurrentTargets, the textures of
// Prepare) is of this.
static unsigned s_targetEpoch = 1;
extern unsigned g_textureEpoch;   // the same of the textures (textures.cpp)

static XHostResource * s_backSurface, * s_frontSurface, * s_depthSurface;
static bool s_frontAsked;   // the game has had the front buffer (D3DDevice_GetBackBuffer): it is kept from then on
static XPixelContainer * s_renderTarget, * s_depthStencil;
static XViewport s_viewport = { 0, 0, 640, 480, 0, 1 };
static XMatrix s_transforms[TS_MAX];
static unsigned s_transformEpoch = 1;   // moves on when one of them is set
static XPixelContainer * s_textures[4];
static struct { XResource * buffer; UINT stride; } s_streams[16];
static UINT s_baseVertex;
static float s_constants[192][4];
static DWORD s_constantMode;
static float s_vertexData[16][4];
// The normal of the last vertex drawn that had one. The Xbox's chip keeps it, and a lit draw whose vertices have none is
// lit by it: the pause screen's panel of the souls and the graffiti, white by the normals of the icon drawn before it.
static float s_lastNormal[4] = { 0, 0, 0, 1 };
static XLight s_lights[32];
static bool s_lightOn[32];
static XMaterial s_material;
static float s_bump[4][6];
static const DWORD * s_pixelShader;       // the D3DPIXELSHADERDEF of the shader selected
// The game's side of what it may ask back, or a queued draw is chosen by
static XMatrix s_gameTransforms[TS_MAX];
static XPixelContainer * s_gameTextures[4];
static struct { XResource * buffer; UINT stride; } s_gameStream;   // the first
static const DWORD * s_gamePixelShader;
static DWORD s_gameVertexHandle = 2;
#ifdef __vita__
static bool s_moreStreams;   // the game has set another stream than the first
alignas(32) static volatile uint32_t s_known[4096][4];   // the draws known not to change (KnownAs): four places for each
#endif
static bool s_wideKnown;   // HostHudBar's answer about the target, asked for every part of the HUD

extern "C" int HostPlayerState(float * f, int * i);   // x64/edits.py
extern "C" unsigned HostStateHash(unsigned * parts);   // x64/edits.py
extern "C" void * HostWatchAlloc(SIZE_T bytes);   // host/watch.cpp
extern "C" bool HostWatchFree(void * base);
// The shader handles the game keeps are 32 bits (the Xbox's DWORD): an index into a table of the host's shader objects.
// Index 0 is not used, so that a handle is never 0; a vertex shader's handle has bit 0 set, as Xbox D3D tells it from an
// FVF code (the game and SetVertexShader test that bit); the objects are 16 bytes apart in the numbering, as they were in
// memory, so the handles stay apart from the FVF codes' range and a pixel shader's handle is neither 0 nor odd.
static SRWLOCK s_handleLock = SRWLOCK_INIT;
static std::vector<void *> s_handleObjects(1);
static std::vector<size_t> s_handleFree;
static unsigned s_handleEpoch;   // moves on when a handle is given or taken back (CurrentProgramObject)
static DWORD NewHandle(void * object, DWORD tag) {
	AcquireSRWLockExclusive(&s_handleLock);
	size_t index;
	if (!s_handleFree.empty()) {
		index = s_handleFree.back();
		s_handleFree.pop_back();
		s_handleObjects[index] = object;
	} else {
		index = s_handleObjects.size();
		s_handleObjects.push_back(object);
	}
	__atomic_add_fetch(&s_handleEpoch, 1, __ATOMIC_RELEASE);
	ReleaseSRWLockExclusive(&s_handleLock);
	return (DWORD)(index << 4) | tag;
}
static void * HandleObject(DWORD handle) {
	size_t index = handle >> 4;
	AcquireSRWLockShared(&s_handleLock);
	void * object = index && index < s_handleObjects.size() ? s_handleObjects[index] : nullptr;
	ReleaseSRWLockShared(&s_handleLock);
	return object;
}
static void ForgetHandle(DWORD handle) {
	size_t index = handle >> 4;
	AcquireSRWLockExclusive(&s_handleLock);
	if (index && index < s_handleObjects.size() && s_handleObjects[index]) {
		s_handleObjects[index] = nullptr;
		s_handleFree.push_back(index);
	}
	__atomic_add_fetch(&s_handleEpoch, 1, __ATOMIC_RELEASE);
	ReleaseSRWLockExclusive(&s_handleLock);
}
void HostWatchFrame();

// The memory of textures and buffers. Blocks of 8 KB and more are write-watched, page aligned (64 KB, Windows's
// granularity), so the textures in them are hashed only when written; smaller ones are cheap to hash.
static void * ContiguousAlloc(size_t bytes, size_t alignment = 4096) {
	if (bytes >= 8192 && alignment <= 65536)
		if (void * memory = HostWatchAlloc(bytes)) return memory;
	void * memory = AlignedAlloc(bytes ? bytes : 1, alignment < 16 ? 16 : alignment);
	if (!memory) HostFatal("out of memory (%zu bytes)", bytes);
	memset(memory, 0, bytes);
	return memory;
}

static void ContiguousFree(void * memory) {
	if (!HostWatchFree(memory)) AlignedFree(memory);
}

struct Target;
static void ShownForget(Target * t);   // the render scale's second back buffer, below
static void ForgetTargets(size_t data) {
	auto it = s_colourTargets.find(data);
	if (it != s_colourTargets.end()) {
		Target * t = it->second;
		ShownForget(t);
		g_gpu->Release(t->texture);
		g_gpu->Release(t->copy);
		delete t;
		s_colourTargets.erase(it);
		s_targetEpoch++;
	}
}

// Textures the game made to render into (D3DUSAGE_RENDERTARGET), by their memory: the scene goes into them, as the boost
// effect draws it into a 512x512 and a 128x128 one and lays those over the screen. The graffiti editor's targets are
// plain textures and stay as they are.
static std::unordered_map<size_t, bool> s_sceneTargets;

extern "C" volatile long g_hostHoldingLow;   // host/crt.cpp
extern "C" void HostHoldLow();                // host/lowmem.cpp

// The address space below 2 GB, which is held so that nothing the game is handed is there (host/lowmem.cpp): logged
// with JSRF_TARGETLOG.
void HostLogAddressSpace(const char * when) {
	MEMORY_BASIC_INFORMATION m;
	unsigned long long free = 0, largest = 0, reserved = 0, committed = 0;
	for (char * p = (char *)0x10000; (unsigned long long)p < 0x7FFF0000ull && VirtualQuery(p, &m, sizeof m); p = (char *)m.BaseAddress + m.RegionSize) {
		if (m.State == MEM_FREE) { free += m.RegionSize; if (m.RegionSize > largest) largest = m.RegionSize; }
		else if (m.State == MEM_RESERVE) reserved += m.RegionSize;
		else committed += m.RegionSize;
	}
	HostLog("below 2 GB %s: %llu MB free (largest %llu), %llu reserved, %llu committed", when, free >> 20, largest >> 20, reserved >> 20, committed >> 20);
}

// HDR (see HdrPicture): the colour targets are floats, which hold what is brighter than white, and the window's
// buffers HDR10 where the display shows it
static bool s_hdr, s_hdr10;
bool g_hostHdr;   // s_hdr, for the pixel shaders (shaders.cpp, MakePixelKey)

static void HostSizeOf(UINT width, UINT height, UINT & hostWidth, UINT & hostHeight, bool & screenSized, bool scene = false) {
	// whatever is as large as the screen is rendered at the window's resolution
	screenSized = width >= s_guestWidth && height >= s_guestHeight && width <= s_guestWidth * 2 && height <= s_guestHeight * 2;
	hostWidth = screenSized ? s_backWidth : width;
	hostHeight = screenSized ? s_backHeight : height;
	// a smaller target of the scene, at the window's scale and shape (and widened as the screen is), or the boost
	// stretches 512 pixels across the window
	if (scene && !screenSized) {
		hostWidth = std::max(1u, (UINT)((unsigned long long)width * s_backWidth / s_guestWidth));
		hostHeight = std::max(1u, (UINT)((unsigned long long)height * s_backHeight / s_guestHeight));
		screenSized = true;
	}
}

static Target * ColourTarget(const XPixelContainer * surface) {
	auto it = s_colourTargets.find(surface->Data);
	XTextureInfo info = XDecodeTexture(surface);
	if (it != s_colourTargets.end()) {
		if (it->second->width == info.width && it->second->height == info.height) return it->second;
		ForgetTargets(surface->Data);
	}
	Target * t = new Target;
	t->format = surface->Format;
	t->size = surface->Size;
	t->width = info.width;
	t->height = info.height;
	HostSizeOf(info.width, info.height, t->hostWidth, t->hostHeight, t->wide, s_sceneTargets.count(surface->Data) != 0);
	gpu::TextureDesc desc;
	desc.width = t->hostWidth;
	desc.height = t->hostHeight;
	desc.target = true;
	if (s_hdr) desc.format = gpu::FORMAT_FLOAT16;
	// anti-aliasing: every target of the back buffer's size has its samples, and shares its depth buffer
	if (t->hostWidth == s_backWidth && t->hostHeight == s_backHeight) t->samples = desc.samples = (UINT)std::max(g_options.msaa, 1);
	if (getenv("JSRF_TARGETLOG")) HostLogAddressSpace("before a target");
	if (getenv("JSRF_TARGETLOG")) HostLog("colour target %zX: %ux%u, %u samples", surface->Data, t->hostWidth, t->hostHeight, desc.samples);
	t->texture = g_gpu->CreateTexture(desc, nullptr);
	if (!t->texture && desc.samples > 1) {
		HostLog("render target %ux%u with %u samples failed: anti-aliasing off", t->hostWidth, t->hostHeight, desc.samples);
		g_options.msaa = t->samples = desc.samples = 1;
		t->texture = g_gpu->CreateTexture(desc, nullptr);
	}
	if (!t->texture) HostFatal("render target %ux%u failed", t->hostWidth, t->hostHeight);
	float black[4] = { 0, 0, 0, 1 };
	g_gpu->ClearColour(t->texture, black, nullptr, 0);
	s_colourTargets[surface->Data] = t;
	s_targetEpoch++;
	return t;
}

// A depth buffer as large as the colour target it is used with, with as many samples.
static Target * DepthTarget(const XPixelContainer * surface, UINT hostWidth, UINT hostHeight, UINT samples) {
	auto key = std::make_pair(surface->Data, (unsigned long long)samples << 32 | hostWidth << 16 | hostHeight);
	auto it = s_depthTargets.find(key);
	if (it != s_depthTargets.end()) return it->second;
	Target * t = new Target;
	gpu::TextureDesc desc;
	desc.width = hostWidth;
	desc.height = hostHeight;
	desc.format = gpu::FORMAT_DEPTH;
	desc.target = true;
	desc.samples = samples;
	t->texture = g_gpu->CreateTexture(desc, nullptr);
	if (!t->texture) HostFatal("depth buffer %ux%u failed", hostWidth, hostHeight);
	g_gpu->ClearDepth(t->texture, true, true, 0.0f, 0);   // (the far plane: ReverseDepth)
	s_depthTargets[key] = t;
	return t;
}

struct Bound {
	Target * colour;
	gpu::Texture * depth;
};

// The targets of the draws now: found once, and again when the game's surfaces or the targets change.
static Bound CurrentTargets() {
	static Bound bound;
	static struct { const XPixelContainer * colour, * depth; size_t colourData; DWORD colourFormat, colourSize; size_t depthData; unsigned epoch; } of;
	const XPixelContainer * c = s_renderTarget, * d = s_depthStencil;
	if (of.colour == c && of.depth == d && of.colourData == c->Data && of.colourFormat == c->Format && of.colourSize == c->Size &&
	    of.depthData == (d ? d->Data : 0) && of.epoch == s_targetEpoch)
		return bound;
	bound = {};
	bound.colour = ColourTarget(c);
	if (d) bound.depth = DepthTarget(d, bound.colour->hostWidth, bound.colour->hostHeight, bound.colour->samples)->texture;
	of = { c, d, c->Data, c->Format, c->Size, d ? d->Data : 0, s_targetEpoch };
	return bound;
}

static Target * BackTarget() {
	static Target * target;
	static unsigned epoch;
	if (epoch != s_targetEpoch) {
		target = ColourTarget(s_backSurface);
		epoch = s_targetEpoch;
	}
	return target;
}

// ---- resources ----------------------------------------------------------------------------------------------------

static UINT Log2(UINT v) {
	UINT n = 0;
	while ((1u << n) < v) n++;
	return n;
}

static void EncodeTexture(XPixelContainer * t, UINT width, UINT height, UINT depth, UINT levels, DWORD format, UINT pitch) {
	if (XIsLinear(format)) {
		if (!pitch) pitch = (width * XBitsPerPixel(format) / 8 + 63) & ~63u;
		t->Format = 1 | 2 << 4 | format << 8 | 1 << 16;
		t->Size = (width - 1) | (height - 1) << 12 | (pitch / 64 - 1) << 24;
	} else {
		UINT w = Log2(width), h = Log2(height), d = Log2(depth);
		UINT chain = 1 + std::max({ w, h, d });
		if (!levels || levels > chain) levels = chain;
		if (XIsCompressed(format) && depth == 1) {
			UINT most = 1 + (std::min(w, h) > 1 ? std::max(w, h) : 0);
			levels = std::min(levels, std::max(most, 1u));
		}
		t->Format = 1 | (depth > 1 ? 3 : 2) << 4 | format << 8 | levels << 16 | w << 20 | h << 24 | d << 28;
		t->Size = 0;
	}
}

static XHostResource * NewResource(DWORD type) {
	XHostResource * r = new XHostResource();
	r->Common = 1 | type | XCOMMON_CREATED;
	r->magic = XHOST_MAGIC;
	return r;
}

static XHostResource * NewTexture(DWORD type, UINT width, UINT height, UINT depth, UINT levels, DWORD format) {
	XHostResource * t = NewResource(type);
	EncodeTexture(t, width, height, depth, levels, format, 0);
	XTextureInfo info = XDecodeTexture(t);
	t->memory = ContiguousAlloc(XTextureBytes(info));
	t->Data = (size_t)t->memory;
	ForgetTargets(t->Data);
	s_sceneTargets.erase(t->Data);
	return t;
}

extern "C" {

ULONG __stdcall D3DResource_AddRef(XResource * r) {
	r->Common++;
	return r->Common & XCOMMON_REFCOUNT;
}

ULONG __stdcall D3DResource_Release(XResource * r) {
	if (!r) return 0;
	DWORD count = r->Common & XCOMMON_REFCOUNT;
	if (!count) return 0;
	r->Common--;
	count--;
	if (!count && (r->Common & XCOMMON_CREATED)) {
		XHostResource * host = (XHostResource *)r;
		if ((r->Common & XCOMMON_TYPE) != XCOMMON_VERTEXBUFFER && (r->Common & XCOMMON_TYPE) != XCOMMON_INDEXBUFFER) {
			if (host->magic != XHOST_MAGIC) return 0;
		}
		if (host->magic != XHOST_MAGIC) return 0;
		SettleDraws();
		for (int i = 0; i < 4; i++) {
			if (s_textures[i] == (XPixelContainer *)r) s_textures[i] = nullptr;
			if (s_gameTextures[i] == (XPixelContainer *)r) s_gameTextures[i] = nullptr;
		}
		if (host->memory) {
			ForgetTargets((size_t)host->memory);
			s_sceneTargets.erase((size_t)host->memory);
			ContiguousFree(host->memory);
		}
		XHostResource * parent = host->parent;
		host->magic = 0;
		delete host;
		if (parent) D3DResource_Release(parent);
	}
	return count;
}

DWORD __stdcall D3DResource_GetType(XResource * r) {
	switch (r->Common & XCOMMON_TYPE) {
	case XCOMMON_VERTEXBUFFER: return 6;
	case XCOMMON_INDEXBUFFER: return 7;
	case XCOMMON_SURFACE: return 1;
	case XCOMMON_TEXTURE: {
		XTextureInfo info = XDecodeTexture((XPixelContainer *)r);
		return info.cube ? 5 : info.volume ? 4 : 3;
	}
	default: return 0;
	}
}

void __stdcall D3DResource_Register(XResource * r, void * base) {
	SettleDraws();
	r->Data += (size_t)base;
	ForgetTargets(r->Data);
	HostTextureTouched(r->Data);
}

void * __stdcall D3D_AllocContiguousMemory(DWORD bytes, DWORD alignment) { return ContiguousAlloc(bytes, alignment); }

void __stdcall D3D_FreeContiguousMemory(void * memory) {
	SettleDraws();
	ForgetTargets((size_t)memory);
	ContiguousFree(memory);
}

HRESULT __stdcall D3DDevice_CreateTexture(UINT width, UINT height, UINT levels, DWORD usage, DWORD format, DWORD, XHostResource ** out) {
	SettleDraws();
	*out = NewTexture(XCOMMON_TEXTURE, width, height, 1, levels, format);
	if (usage & 1) s_sceneTargets[(*out)->Data] = true;   // D3DUSAGE_RENDERTARGET
	return S_OK;
}

HRESULT __stdcall D3DDevice_CreateVolumeTexture(UINT width, UINT height, UINT depth, UINT levels, DWORD, DWORD format, DWORD,
                                                XHostResource ** out) {
	*out = NewTexture(XCOMMON_TEXTURE, width, height, depth, levels, format);
	return S_OK;
}

HRESULT __stdcall D3DDevice_CreateImageSurface(UINT width, UINT height, DWORD format, XHostResource ** out) {
	*out = NewTexture(XCOMMON_SURFACE, width, height, 1, 1, format);
	return S_OK;
}

static HRESULT NewBuffer(DWORD type, UINT bytes, XHostResource ** out) {
	XHostResource * b = NewResource(type);
	b->memory = ContiguousAlloc(bytes);
	b->Data = (size_t)b->memory;
	b->Format = bytes;
	*out = b;
	return S_OK;
}

HRESULT __stdcall D3DDevice_CreateVertexBuffer(UINT bytes, DWORD, DWORD, DWORD, XHostResource ** out) {
	return NewBuffer(XCOMMON_VERTEXBUFFER, bytes, out);
}

HRESULT __stdcall D3DDevice_CreateIndexBuffer(UINT bytes, DWORD, DWORD, DWORD, XHostResource ** out) {
	return NewBuffer(XCOMMON_INDEXBUFFER, bytes, out);
}

static volatile DWORD s_vblankCount, s_swapCount;

#ifdef __vita__
// Whether the game is writing a vertex buffer anew all the time, as it does the quads of its texts and its HUD: what is
// drawn of one is always its copy, and never kept. (Kept while it said the same, a line of a talk was drawn once more in
// the place of the next one of as many letters.) One left alone for WRITING pictures may be kept again. Only what is
// written after it was drawn from counts: a stage's buffers are locked too, to be filled, and with those taken for the
// same the whole of the title's stage was sent anew with every picture of its first two seconds.
constexpr DWORD WRITING = 64;
static bool Rewritten(const XResource * buffer) {
	if (!(buffer->Common & XCOMMON_CREATED)) return false;
	const XHostResource * b = (const XHostResource *)buffer;
	return b->again && s_swapCount - b->lockedAt < WRITING;
}
static DWORD Locks(const XResource * buffer) { return buffer->Common & XCOMMON_CREATED ? ((const XHostResource *)buffer)->locks : 0; }
#endif

void __stdcall D3DVertexBuffer_Lock(XResource * buffer, UINT offset, UINT, BYTE ** data, DWORD) {
#ifdef __vita__
	if (buffer->Common & XCOMMON_CREATED) {
		XHostResource * b = (XHostResource *)buffer;
		b->locks++;
		if (b->drawn) {
			if (!Rewritten(buffer)) SettleDraws();   // (what is queued may read it where it is)
			b->lockedAt = s_swapCount;
			b->again = 1;
		}
	}
#endif
	*data = (BYTE *)buffer->Data + offset;
}

static XHostResource * SurfaceOfLevel(XPixelContainer * texture, UINT face, UINT level) {
	XTextureInfo info = XDecodeTexture(texture);
	XHostResource * s = NewResource(XCOMMON_SURFACE);
	UINT width = std::max(info.width >> level, 1u), height = std::max(info.height >> level, 1u);
	if (info.linear) {
		s->Format = texture->Format;
		s->Size = texture->Size;
	} else {
		EncodeTexture(s, width, height, 1, 1, info.format, 0);
	}
	s->Data = texture->Data + XLevelOffset(info, face, level);
	if (texture->Common & XCOMMON_CREATED) {
		s->parent = (XHostResource *)texture;
		D3DResource_AddRef(texture);
	}
	return s;
}

HRESULT __stdcall D3DTexture_GetSurfaceLevel(XPixelContainer * texture, UINT level, XHostResource ** out) {
	*out = SurfaceOfLevel(texture, 0, level);
	return S_OK;
}

static void Describe(const XPixelContainer * t, UINT level, XSurfaceDesc * desc) {
	XTextureInfo info = XDecodeTexture(t);
	desc->Format = info.format;
	desc->Type = 1;
	desc->Usage = 0;
	desc->Size = XLevelSize(info, level);
	desc->MultiSampleType = 0x11;
	desc->Width = std::max(info.width >> level, 1u);
	desc->Height = std::max(info.height >> level, 1u);
}

void __stdcall D3DSurface_GetDesc(XPixelContainer * surface, XSurfaceDesc * desc) { Describe(surface, 0, desc); }

HRESULT __stdcall D3DTexture_GetLevelDesc(XPixelContainer * texture, UINT level, XSurfaceDesc * desc) {
	Describe(texture, level, desc);
	return S_OK;
}

static void LockLevel(XPixelContainer * t, UINT face, UINT level, XLockedRect * locked, const RECT * rect) {
	SettleDraws();
	XTextureInfo info = XDecodeTexture(t);
	locked->Pitch = XLevelPitch(info, level);
	BYTE * bits = (BYTE *)t->Data + XLevelOffset(info, face, level);
	if (rect && info.linear) bits += rect->top * locked->Pitch + rect->left * XBitsPerPixel(info.format) / 8;
	locked->pBits = bits;
	HostTextureTouched(t->Data);
}

void __stdcall D3DSurface_LockRect(XPixelContainer * surface, XLockedRect * locked, const RECT * rect, DWORD) {
	LockLevel(surface, 0, 0, locked, rect);
}

void __stdcall D3DTexture_LockRect(XPixelContainer * texture, UINT level, XLockedRect * locked, const RECT * rect, DWORD) {
	LockLevel(texture, 0, level, locked, rect);
}

void __stdcall D3DVolumeTexture_LockBox(XPixelContainer * texture, UINT level, XLockedBox * locked, const void *, DWORD) {
	SettleDraws();
	XTextureInfo info = XDecodeTexture(texture);
	locked->RowPitch = XLevelPitch(info, level);
	locked->SlicePitch = locked->RowPitch * std::max(info.height >> level, 1u);
	locked->pBits = (BYTE *)texture->Data + XLevelOffset(info, 0, level);
	HostTextureTouched(texture->Data);
}

void __stdcall XGSetSurfaceHeader(UINT width, UINT height, DWORD format, XPixelContainer * surface, UINT offset, UINT pitch) {
	surface->Common = 1 | XCOMMON_SURFACE;
	surface->Data = offset;
	surface->Lock = 0;
	EncodeTexture(surface, width, height, 1, 1, format, pitch);
}

void __stdcall XGSetVertexBufferHeader(UINT, DWORD, DWORD, DWORD, XResource * buffer, UINT data) {
	buffer->Common = 1 | XCOMMON_VERTEXBUFFER;
	buffer->Data = data;
	buffer->Lock = 0;
}

void __stdcall XGSetIndexBufferHeader(UINT, DWORD, DWORD, DWORD, XResource * buffer, UINT data) {
	buffer->Common = 1 | XCOMMON_INDEXBUFFER;
	buffer->Data = data;
	buffer->Lock = 0;
}

}  // extern "C"

// ---- presentation -------------------------------------------------------------------------------------------------

static void(__cdecl * volatile s_vblankCallback)(XVBlankData *);
static LARGE_INTEGER s_frequency, s_start;

static double Seconds() {
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return double(now.QuadPart - s_start.QuadPart) / s_frequency.QuadPart;
}

double HostSeconds() { return Seconds(); }
double g_spent[SPENT_KINDS];
unsigned g_spentCount[SPENT_KINDS];
// what the frames since the last fps line drew: draws, their vertices and indices, and the draws whose geometry came
// from the cache (see the geometry cache)
static struct { unsigned long long draws, vertices, indices, cached, solid; } s_stats;
// JSRF_SLOW=ms: a line in the log for every frame whose work took longer, with what it did: its draws, those from
// kept geometry, the geometry newly kept, and the time in the draws themselves and in looking at what may be kept
static const double s_slow = getenv("JSRF_SLOW") ? atof(getenv("JSRF_SLOW")) / 1000 : 0;
static struct { unsigned draws, kept, made, streamed; double draw, watch, first, last, gap; ULONG64 cycles, clock, ranAtFirst, clockAtFirst; } s_frameStats;
static void GeometryFrame();
static size_t GeometryKept();

constexpr double REFRESH = 59.94;

// Sleeps on a high resolution timer to within a millisecond, then spins: frames leave on time, which a variable
// refresh display shows as they come.
static void WaitUntil(double time) {
#ifdef __vita__   // (the kernel's own delay is good to some tens of microseconds. Three threads wait here for every
	for (;;) {     // blank, the music's two and the blank's own, and the last two milliseconds spun by each were a third of a core)
		double left = time - Seconds();
		if (left <= 0) return;
		sceKernelDelayThread(std::max(1u, (unsigned)(left * 1e6)));
	}
#else
	static thread_local HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
	                                                          TIMER_ALL_ACCESS);
	for (;;) {
		double left = time - Seconds();
		if (left <= 0) break;
		if (left > 0.0015 && timer) {
			LARGE_INTEGER due;
			due.QuadPart = -(LONGLONG)((left - 0.001) * 1e7);
			SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
			WaitForSingleObject(timer, INFINITE);
		} else if (left > 0.002) {
			Sleep(1);
		} else {
			YieldProcessor();
		}
	}
#endif
}

// Vblanks pause while the app is in the background (Android), or CRI's stall check stops the music after 5 s.
static HANDLE FrontEvent() {
	static HANDLE front = CreateEventA(nullptr, TRUE, TRUE, nullptr);
	return front;
}

void HostInFront(bool front) {
	if (front) SetEvent(FrontEvent());
	else ResetEvent(FrontEvent());
}

static void WaitInFront() { WaitForSingleObject(FrontEvent(), INFINITE); }

static unsigned __stdcall VBlankThread(void *) {
	for (;;) {
		double next = (floor(Seconds() * REFRESH) + 1) / REFRESH;
		WaitUntil(next);
		WaitInFront();
		s_vblankCount = s_vblankCount + 1;
		auto callback = s_vblankCallback;
		if (callback) {
			XVBlankData data = { s_vblankCount, s_swapCount, 0 };
			callback(&data);
		}
	}
}

// Saves the picture in texture as a PNG (host/png.cpp), without its alpha.
static void SavePng(gpu::Texture * texture, const wchar_t * path) {
	std::vector<uint8_t> bgra;
	UINT width, height;
	if (!g_gpu->Read(texture, bgra, width, height)) return;
	std::vector<BYTE> rgb((size_t)width * height * 3);
	for (size_t i = 0; i < (size_t)width * height; i++) {
		// the back buffer is BGRA, and the file's pixels are given as BGR: the alpha goes
		rgb[i * 3] = bgra[i * 4];
		rgb[i * 3 + 1] = bgra[i * 4 + 1];
		rgb[i * 3 + 2] = bgra[i * 4 + 2];
	}
	if (!HostPngSave(path, rgb.data(), width, height, false)) HostLog("could not save %ls", path);
}

// F12: a report of the next frame in reports\ beside the executable, for a picture that looks wrong. reportNNN.png is
// the frame as shown; reportNNN.txt the settings, whether the game is in play, the last lines logged, and every draw
// of the frame with where widescreen put it (see DumpDraw).
static FILE * s_report;
static long s_reportFrame = -1;     // the frame the open report is of
static wchar_t s_reportPath[MAX_PATH];

static const char * PlaceName(int place);

// At the end of each frame, before the swap count moves on: finishes a report of this frame, or starts one of the next.
static void ReportFrameEnd(gpu::Texture * texture) {
	if (s_report && (long)s_swapCount == s_reportFrame) {
		fprintf(s_report, "\n-- end of frame %ld\n", s_reportFrame);
		fclose(s_report);
		s_report = nullptr;
		SavePng(texture, (std::wstring(s_reportPath) + L".png").c_str());
		HostLog("report saved: %ls.png and .txt", s_reportPath);
		MessageBeep(MB_OK);
	}
	extern double HostGameSeconds();
	extern double HostTestTime(const char * text);
	// JSRF_REPORT=s1,s2,...: reports at those seconds after start, as F12 would, for testing; "p1.5" is on the game's
	// clock, 1.5 s after play begins (as JSRF_INPUT's times)
	if (const char * at = getenv("JSRF_REPORT")) {
		static int done;
		int index = 0;
		for (const char * p = at; p; p = strchr(p, ','), p = p ? p + 1 : p, index++)
			if (index == done && (*p == 'p' ? HostGameSeconds() >= HostTestTime(p) : Seconds() >= atof(p))) {
				g_dumpRequested = true;
				done++;
				break;
			}
	}
	if (!g_dumpRequested || s_report) return;
	g_dumpRequested = false;
	wchar_t folder[MAX_PATH];
	GetModuleFileNameW(nullptr, folder, MAX_PATH);
	*(wcsrchr(folder, L'\\') + 1) = 0;
	wcscat_s(folder, L"reports");
	CreateDirectoryW(folder, nullptr);
	for (int n = 0; n < 1000; n++) {
		swprintf_s(s_reportPath, L"%ls\\report%03d", folder, n);
		if (GetFileAttributesW((std::wstring(s_reportPath) + L".txt").c_str()) == INVALID_FILE_ATTRIBUTES) break;
	}
	s_report = _wfopen((std::wstring(s_reportPath) + L".txt").c_str(), L"w");
	if (!s_report) return;
	s_reportFrame = (long)s_swapCount + 1;
	SYSTEMTIME now;
	GetLocalTime(&now);
	fprintf(s_report, "Jet2 report, %04d-%02d-%02d %02d:%02d:%02d, frame %ld\n", now.wYear, now.wMonth, now.wDay, now.wHour,
	        now.wMinute, now.wSecond, s_reportFrame);
	fprintf(s_report, "window %dx%d%s, widescreen %d (2D scale %.4f), logic %d Hz, \n",
	        g_options.width, g_options.height, g_options.fullscreen ? " fullscreen" : "", g_options.widescreen, s_wideScale,
	        g_options.logic);
	fprintf(s_report, "in play (the HUD keeps to the edges): %s\n", s_menu ? "no, 2D stays 4:3" : "yes");
	{
		// where the first player is
		float f[5];
		int i[5];
		if (HostPlayerState(f, i))
			fprintf(s_report, "player %.2f %.2f %.2f angle %d (at %.2f,%.2f,%.2f,%d)\n", f[0], f[1], f[2], i[1],
			        f[0], f[1], f[2], i[1]);
	}
	fprintf(s_report, "\n-- the last lines logged\n");
	HostRecentLog(s_report);
	fprintf(s_report, "\n-- the draws of frame %ld: place, x and y on the 640x480 picture (-1: 3D, not placed)\n", s_reportFrame);
}

double HostGameSeconds();
static bool s_shotNow;   // a shot is wanted of this frame (the last one, at JSRF_EXIT)
void HostShotNow() { s_shotNow = true; }   // (a script's, host/script.cpp)

double HostTestTime(const char * text);

// JSRF_CAPTURE="p1,p4": every frame drawn from the first time of the game's clock to the second (as JSRF_EXIT's) goes
// to capture.bin: the width and height (two 32-bit words), then each frame's BGRA pixels, top row first. With
// a fast run every tick is drawn, so a capture at 240 Hz has 240 frames a second.
static void Capture(gpu::Texture * texture) {
	static const char * range = getenv("JSRF_CAPTURE");
	static FILE * file;
	if (!range) return;
	const char * comma = strchr(range, ',');
	double now = HostGameSeconds();
	if (!comma || now < HostTestTime(range) || now >= HostTestTime(comma + 1)) return;
	std::vector<uint8_t> pixels;
	UINT width, height;
	if (!g_gpu->Read(texture, pixels, width, height)) return;
	if (!file) {
		if (!(file = fopen("capture.bin", "wb"))) { range = nullptr; return; }
		UINT size[2] = { width, height };
		fwrite(size, sizeof size, 1, file);
	}
	fwrite(pixels.data(), 1, pixels.size(), file);
	fflush(file);
}

// F10: the next BURST frames drawn, one after another, as reports/burstNNN.bin, for a fault that shows only in motion:
// the width, height and count (three 32-bit words), then each frame's BGRA pixels, top row first. Kept in memory and
// written at the end, so the frames are the ones the player saw.
volatile bool g_burstRequested;
static void Burst(gpu::Texture * texture) {
	enum { BURST = 90 };
	static std::vector<std::vector<uint8_t>> frames;
	static UINT width, height;
	// JSRF_BURST=seconds: a burst at that time of the game's clock, as F10 would, for testing
	static const char * at = getenv("JSRF_BURST");
	if (at && HostGameSeconds() >= atof(at)) at = nullptr, g_burstRequested = true;
	if (g_burstRequested && frames.empty()) frames.reserve(BURST);
	if (!g_burstRequested) return;
	frames.emplace_back();
	if (!g_gpu->Read(texture, frames.back(), width, height)) frames.pop_back();
	if (frames.size() < BURST) return;
	g_burstRequested = false;
	wchar_t folder[MAX_PATH], path[MAX_PATH];
	GetModuleFileNameW(nullptr, folder, MAX_PATH);
	*(wcsrchr(folder, L'\\') + 1) = 0;
	wcscat_s(folder, L"reports");
	CreateDirectoryW(folder, nullptr);
	for (int n = 0; n < 1000; n++) {
		swprintf_s(path, L"%ls\\burst%03d.bin", folder, n);
		if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) break;
	}
	if (FILE * file = _wfopen(path, L"wb")) {
		UINT head[3] = { width, height, (UINT)frames.size() };
		fwrite(head, sizeof head, 1, file);
		for (auto & frame : frames) fwrite(frame.data(), 1, frame.size(), file);
		fclose(file);
		HostLog("burst saved: %ls", path);
		MessageBeep(MB_OK);
	}
	frames.clear();
	frames.shrink_to_fit();
}

// JSRF_SHOT=n saves the picture every n seconds of the game's clock as shotNNN.bmp.
static void Screenshot(gpu::Texture * texture) {
	ReportFrameEnd(texture);
	Burst(texture);
	Capture(texture);
	static double every = -1, next;
	static int number;
	if (every < 0) {
		const char * value = getenv("JSRF_SHOT");
		every = value ? atof(value) : 0;
		next = every;
	}
	if (!s_shotNow && (!every || HostGameSeconds() < next)) return;
	s_shotNow = false;
	if (every) next = HostGameSeconds() + every;
	std::vector<uint8_t> pixels;
	UINT width, height;
	if (!g_gpu->Read(texture, pixels, width, height)) return;
	char name[32];
	snprintf(name, sizeof name, "shot%03d.bmp", number++);
	if (FILE * file = fopen(name, "wb")) {
		BITMAPFILEHEADER head = { 0x4D42 };
		BITMAPINFOHEADER info = { sizeof info, (LONG)width, -(LONG)height, 1, 32 };
		head.bfOffBits = sizeof head + sizeof info;
		head.bfSize = head.bfOffBits + width * height * 4;
		fwrite(&head, sizeof head, 1, file);
		fwrite(&info, sizeof info, 1, file);
		fwrite(pixels.data(), 1, pixels.size(), file);
		fclose(file);
	}
}

static HANDLE s_gameThread;
static volatile DWORD s_lastPresent;

// The game waits on purpose (a network session, for the other players: host/net.cpp)
void HostKeepAlive() { s_lastPresent = GetTickCount(); }

static unsigned __stdcall Watchdog(void *) {
#ifdef __vita__
	// JSRF_HANGDUMP=s: with no frame for s seconds the game is made to crash, for the dump the console writes then has
	// every thread as it stood, which nothing else there tells
	sceKernelChangeThreadPriority(sceKernelGetThreadId(), 66);
	const char * hang = getenv("JSRF_HANGDUMP");
	for (const int most = hang ? atoi(hang) : 0; most; Sleep(500))
		if (GetTickCount() - s_lastPresent > DWORD(most) * 1000) __builtin_trap();
#endif
	for (int reports = 0; reports < 3;) {
		Sleep(1000);
		if (GetTickCount() - s_lastPresent > 8000) {
			HostLog("no frame for 8 seconds:");
			HostDumpThread(s_gameThread);
			HostDumpOtherThreads();
			s_lastPresent = GetTickCount();
			reports++;
		}
	}
	return 0;
}

// ---- fullscreen ----------------------------------------------------------------------------------------------------
// Fullscreen is a borderless window over the whole monitor; the display keeps its mode and the swap chain is the same
// one as in a window, so switching changes nothing but sizes. The swap chain's buffers have the monitor's proportions
// around the game's picture, which they hold in the middle at the resolution chosen, and Windows scales them to the
// monitor (DXGI_SCALING_STRETCH): the picture fills it as far as its proportions allow, without being distorted.

void HostResizeWindow();
void HostSaveDisplayOptions();
void HostMonitorSize(int & width, int & height);   // host/window.cpp
static void ApplyDisplaySettings();
extern "C" void HostCycleResolution(int direction);   // host/window.cpp

static void OutputSize(UINT & width, UINT & height) {
	width = (UINT)g_options.width;
	height = (UINT)g_options.height;
	if (!g_options.fullscreen) return;
	int mw, mh;
	HostMonitorSize(mw, mh);
	if (mw <= 0 || mh <= 0) return;
	if ((double)mw / mh > (double)width / height) width = (UINT)((double)height * mw / mh + 0.5);
	else height = (UINT)((double)width * mh / mw + 0.5);
}
static UINT OutputWidth() { UINT w, h; OutputSize(w, h); return w; }
static UINT OutputHeight() { UINT w, h; OutputSize(w, h); return h; }

// The window's buffers to the output size, after the resolution or fullscreen changed.
static void ResizeSwapBuffers() { g_gpu->Resize(OutputWidth(), OutputHeight()); }

// ---- testing ----------------------------------------------------------------------------------------
// The game's clock: its ticks so far over the tick rate. Scripted input, screenshots and the exit go by it, so a test
// does the same at any speed, and a load the game waits through does not move its presses.
// JSRF_EXIT=s: the game exits at s seconds of its clock (or s after play begins, as "p5"; "m5": after the Load Game
// menu came up).
static unsigned long s_ticks;
static bool s_ticked;   // HostSkipDraw counted this frame's tick (the port's ActMan); without it Present does
static double s_playStart = -1;   // the game's clock when play first began (HostPlaying), -1 before
#ifdef JET2_TESTS
#include "speed.inc"
#else
static bool s_fast;
static const int s_fastTimes = 0;
#endif

double HostGameSeconds() { return s_ticks / (double)g_options.logic; }
unsigned long HostTicks() { return s_ticks; }   // the ticks of the game's logic so far (host/inputlog.cpp)
extern "C" unsigned long HostFrameNumber(void) { return (unsigned long)s_swapCount; }   // the frames shown so far

static double s_next;   // when the next frame of the game is due on the screen: a tick of its logic after the last one

// The update rate changed in play (the pause screen's settings, host/window.cpp): taken at the end of a 60 Hz frame,
// with the tick count scaled so the game's clock (HostGameSeconds) goes on from where it was.
static int s_newTickRate;
void HostSetTickRate(int rate) { s_newTickRate = rate; }
int HostPendingTickRate() { return s_newTickRate ? s_newTickRate : g_options.logic; }
static void ApplyTickRate() {
	int per = g_options.logic / 60;
	if (!s_newTickRate || s_ticks % per) return;
	if (s_newTickRate != g_options.logic) {
		s_ticks = s_ticks / per * (s_newTickRate / 60);
		g_options.logic = s_newTickRate;
		s_next = Seconds();
		HostLog("update rate %d Hz", g_options.logic);
	}
	s_newTickRate = 0;
}
extern "C" int HostFast(void) { return s_fast; }
// A replay handed over to the player (host/inputlog.cpp): the real pace from here on
void HostFastOff() { s_fast = false; }

// The time a test names, as the game's clock: "12" or "p3" (three seconds after play begins). Not yet: a huge time.
// A test's time: seconds of the game's clock ("12"), after play first began ("p2"), or after the title's Load Game menu
// came up ("m1.5", host/start.cpp); a time whose mark has not come yet is never reached
extern "C" double HostLoadMenuSeconds(void);
double HostTestTime(const char * text) {
	if (*text != 'p' && *text != 'm') return atof(text);
	double mark = *text == 'p' ? s_playStart : HostLoadMenuSeconds();
	return mark < 0 ? 1e30 : mark + atof(text + 1);
}

// JSRF_TRACE=1: trace.txt has the first player's state (src/JSRF/Event/HostGlue.cpp) at the end of each 60 Hz frame
// from play on, numbered from the start of play, to compare the builds and the update rates frame by frame
// (JSRF_TRACE=2: at the end of every tick)
extern "C" int HostTraceOn(void) { static int on = getenv("JSRF_TRACE") && atoi(getenv("JSRF_TRACE")); return on; }
static void Trace(unsigned long ticks) {
	static FILE * file = getenv("JSRF_TRACE") && atoi(getenv("JSRF_TRACE")) ? fopen("trace.txt", "w") : nullptr;
	static const bool everyTick = file && atoi(getenv("JSRF_TRACE")) == 2;   // 2: a line a tick, numbered in ticks
	int per = everyTick ? 1 : g_options.logic / 60;
	if (!file || s_playStart < 0 || ticks % per) return;
	long frame = (long)(ticks / per) - (long)(s_playStart * (everyTick ? g_options.logic : 60) + 0.5);
	float f[5];
	int i[5];
	if (!HostPlayerState(f, i)) return;
	fprintf(file, "%ld %.9g %.9g %.9g %.9g %.9g %d %d %d %d %08X\n", frame, f[0], f[1], f[2], f[3], f[4], i[0], i[1],
	        i[2], i[3], (unsigned)i[4]);
}

// The game's state after the ticks done, hashed at the end of each 60 Hz frame: a network session compares it between
// its machines (host/net.cpp); JSRF_HASHLOG=file writes each, with its parts (the random numbers, the game's globals,
// the players, the count of actions, the flow), to find where two runs part
int HostFlowState();   // host/start.cpp
static void StateHash(unsigned long ticks) {
	static FILE * file = getenv("JSRF_HASHLOG") ? fopen(getenv("JSRF_HASHLOG"), "w") : nullptr;
	void HostDumpGlobals(unsigned long tick);
	HostDumpGlobals(ticks);
	if ((!file && !net::Session()) || ticks % (g_options.logic / 60)) return;
	unsigned parts[6] = {};
	unsigned hash = HostStateHash(parts);
	if (file) {
		fprintf(file, "%lu %08X random %08X globals %08X players %08X actions %u flow %d\n", ticks, hash, parts[0], parts[1],
		        parts[2], parts[3], HostFlowState());
		if (ticks % 600 == 0) fflush(file);
	}
	net::Checkpoint(ticks, hash);
}

void InputLogFrame();
void HostLogWhere();   // host/start.cpp
void HostDiscordFrame();   // host/discord.cpp
void HostSyncFrame();      // host/sync.cpp
void HostFrameRecord();
extern "C" int HostPlayerCans(int n);
extern "C" int HostPlayerPlace(const float * at, int angleY);
extern "C" void HostGraphicsChange(int item, int direction);   // host/window.cpp
void HostCrashTest(const char * how);
static void TestFrame() {
	// JSRF_CRASH=how: the game crashes as that once play begins (host/log.cpp HostCrashTest)
	static const char * crashHow = getenv("JSRF_CRASH");
	if (crashHow && s_playStart >= 0 && HostGameSeconds() > s_playStart + 1) HostCrashTest(crashHow);
#ifdef __vita__
	// JSRF_AT=x,y,z,angle,turn: the player is put there two seconds into play, and with a turn again every four seconds,
	// that much further each time (the tests have a switch of their own)
	static const char * standAt = getenv("JSRF_AT");
	static int stood;
	if (standAt && s_playStart >= 0 && HostGameSeconds() > s_playStart + 2 + 4.0 * stood) {
		float at[3] = {};
		int angle = 0, turn = 0;
		if (sscanf(standAt, "%f,%f,%f,%d,%d", at, at + 1, at + 2, &angle, &turn) >= 3) HostPlayerPlace(at, (angle + turn * stood) & 0xFFFF);
		stood = turn ? stood + 1 : 1000000;
	}
#endif
#ifdef JET2_TESTS
#include "frame.inc"
#endif
	// JSRF_TESTRES=s: the next resolution every s seconds, as the settings' row chooses it
	static const char * resolutions = getenv("JSRF_TESTRES");
	static double nextResolution;
	if (resolutions && s_playStart >= 0 && Seconds() >= nextResolution) {
		if (nextResolution) HostCycleResolution(1);
		nextResolution = Seconds() + std::max(atof(resolutions), 0.5);
	}
	if (s_playStart < 0 && !s_menu) {
		// at the end of a 60 Hz frame, so that a test's times are on the same ticks at every update rate
		unsigned long per = g_options.logic / 60;
		s_playStart = (s_ticks + per - 1) / per * per / (double)g_options.logic;
		HostLog("play at %.2f s", s_playStart);
	}
	// JSRF_SETTING="9,1@p2": a graphics setting of the pause screen's changed then (HostGraphicsChange's item and
	// direction), once
	static const char * setting = getenv("JSRF_SETTING");
	if (setting && strchr(setting, '@') && HostGameSeconds() >= HostTestTime(strchr(setting, '@') + 1)) {
		int item = 0, direction = 1;
		sscanf(setting, "%d,%d", &item, &direction);
		HostGraphicsChange(item, direction);
		setting = nullptr;
	}
	// JSRF_EXIT="p8,60": at whichever of the times comes first
	static const char * exitAt = getenv("JSRF_EXIT");
	static bool lastShot;
	bool due = false;
	for (const char * p = exitAt; p && *p; p = strchr(p, ','), p = p ? p + 1 : p)
		due |= HostGameSeconds() >= HostTestTime(p);
	if (due) {
		// with shots, the next frame is the last one shot
		if (getenv("JSRF_SHOT") && !lastShot) {
			lastShot = s_shotNow = true;
			return;
		}
		HostLog("exit at %.2f s (JSRF_EXIT)", HostGameSeconds());
		HostNetCancel();   // the server is told this player has gone
		HostLogEnded("JSRF_EXIT");
		fflush(nullptr);
		TerminateProcess(GetCurrentProcess(), 0);
	}
}


// Whether the game should run this tick's logic without drawing it: when the frames fall more than a tick behind (the
// GPU or the draws cannot keep up with the tick rate), the logic keeps to its clock and frames are left out instead,
// or the game itself slows down with the frame rate. At least 30 frames a second are drawn.
bool HostActionUp(unsigned id);   // host/start.cpp
#ifdef __vita__
static double s_workLately;           // the game's own time of the last frames drawn, about
bool g_hostHalfRate;                  // each picture stays for two refreshes (gpu_vita.cpp)
extern volatile float g_hostGpuBusy;   // the graphics thread's time a frame, about (gpu_thread.cpp)
void HostShownFor(unsigned shown[4]);  // gpu_vita.cpp
extern volatile float g_hostSlack;      // and how long before its refresh a picture was ready
static double s_slackSum, s_slackLeast = 1, s_slackMost;   // the same since the last word of it in the log
#endif
extern "C" int HostLoadingShown(void);   // src/JSRF/Event/HostGlue.cpp
extern "C" int HostSkipDraw(void) {
	static int skipped;
	// every tick, not only those drawn: at 240 Hz a hitch at boot left the one tick of the logos' load undrawn, and a
	// test went into the intros
	HostSkipToMission();
	HostScriptTick();   // host/script.cpp: a test's script, a step at a time
	Trace(s_ticks);   // the state after the ticks done
	StateHash(s_ticks);
	s_ticks++;
	s_ticked = true;
	ApplyTickRate();
	// a network session draws every tick: what is drawn decides what a player can touch (below), and which frames
	// are late is each machine's own. A machine that cannot keep up slows the game down for everyone instead.
	if (!s_device || s_fast || net::Session()) return 0;
	// The loading screen draws one tick of five by itself and leaves the picture as it is in the others (CProgress). One
	// of its ticks left out here is a picture cleared and not drawn, which the next tick shows: at a capped thirty a
	// second, which leaves out every other tick, the screen was black.
	if (HostLoadingShown()) {
#ifdef __vita__
		g_hostHalfRate = false;
#endif
		skipped = 0;
		return 0;
	}
	// Above 60 Hz one tick of every 60 Hz frame is drawn whatever the delay: stage objects, pickups and doors take part
	// in a frame's collisions only if the frame before drew them (they set a flag in their draw and clear it in their
	// step), so a 60 Hz frame with none of its ticks drawn took the ground from under a player and the barrels out of reach
	static bool drawn;
	int per = g_options.logic / 60, phase = (int)((s_ticks - 1) % per);
	if (phase == 0) drawn = false;
	double period = 1.0 / (REFRESH * g_options.logic / 60), now = Seconds();
#ifdef __vita__
	if (g_options.logic == 60) {
		// Sixty frames a second where they can be held, and an even thirty where they cannot: a frame left out now and
		// then, whenever one was late, showed one picture for a refresh and the next for two, and looked worse than thirty
		// that all stay as long. The title, with its street full of people behind the menu, is always drawn at thirty.
		// (JSRF_PACE=0: as many as it can, everywhere)
		static const bool uneven = getenv("JSRF_PACE") && !atoi(getenv("JSRF_PACE"));
		const bool any = uneven || g_options.frameRate == 2;   // (the settings' Frame Rate)
		static bool half;
		static unsigned ticks, late;
		static double since, hold = 3;   // when it last changed; how long it stays at thirty before it tries sixty again
		if (now > s_next + period) late++;
		if (++ticks >= 40) {
			if (!half && late >= 4) {
				// (sixty tried and lost at once: the next try waits longer)
				hold = now - since < 6 ? std::min(hold * 2, 24.0) : 3;
				half = true, since = now;
			} else if (half && now - since > hold && s_workLately < 0.0150 && g_hostGpuBusy < 0.0150f) half = false, since = now;
			ticks = late = 0;
		}
		g_hostHalfRate = !any && (half || g_options.frameRate == 1 || HostActionUp(0x1DD9));   // eACTID_TITLESCREEN
		if (g_hostHalfRate && !skipped) {
			s_next += period;
			skipped++;
			return 1;
		}
	}
#endif
	if (now > s_next + period && skipped + 1 < g_options.logic / 30 && !(per > 1 && phase == per - 1 && !drawn)) {
		s_next += period;   // the tick Present would have counted
		skipped++;
		return 1;
	}
	skipped = 0;
	drawn = true;
	return 0;
}

// The window's title, twice a second: the frames a second over the last half second, the 1% lows (the frame rate of
// the slowest one in a hundred of the last two seconds' frames), the size the game is drawn at and its update rate.
static void WindowTitle(double now, double interval) {
	static std::vector<double> intervals;   // of the last two seconds, oldest first
	static std::vector<double> times;
	static double lastTitle;
	intervals.push_back(interval);
	times.push_back(now);
	size_t old = 0;
	while (old < times.size() && times[old] < now - 2) old++;
	intervals.erase(intervals.begin(), intervals.begin() + old);
	times.erase(times.begin(), times.begin() + old);
	if (now - lastTitle < 0.5 || !g_window) return;
	lastTitle = now;
	size_t recent = 0;
	for (double t : times) recent += t >= now - 0.5;
	std::vector<double> sorted = intervals;
	size_t slowest = sorted.size() / 100;
	std::nth_element(sorted.begin(), sorted.begin() + slowest, sorted.end(), std::greater<double>());
	double low = sorted[slowest] > 0 ? 1 / sorted[slowest] : 0;
	Target * back = ColourTarget(s_backSurface);
	char title[160];
	snprintf(title, sizeof title, "Jet2 - %.0f fps (1%% low %.0f) - %ux%u - %d Hz update - %s", recent / 0.5, low,
	         back->hostWidth, back->hostHeight, g_options.logic, g_gpu->Name());
	HostWindowTitle(title);
}

static void NextScene();

// ---- HDR ------------------------------------------------------------------------------------------------------------
// The game draws 8 bits a colour, and whatever is brighter than white is white: a light added over a bright wall, the
// sparks of a grind over the sky. With HDR (jsrf.ini "hdr=1", Modern only) its targets are 16-bit floats instead, where
// light added to light goes on past white (and the shaders leave their added highlights unclamped, shaders.cpp), and
// the picture is shown through an HDR display's range: the game's white at the brightness chosen ("paperwhite", in
// nits), what is brighter above it, eased into the display's peak. Nothing below white changes.
//
// The picture's values are the game's own (gamma 2.2: its blends are done on them as they were). HdrPicture turns them
// into light, white at the paper white, and into HDR10 (BT.2020's colours, the PQ curve) for the window's buffers.
// JSRF_HDR=1 has the float targets on a display without HDR, shown clamped to white as before (a test of them).
// JSRF_HDRVIEW=1: the screenshots show what is brighter than white, by how much (green to red), over the picture in
// grey; what is below black is purple.
//
// The peak (jsrf.ini "hdrpeak", the pause screen's HDR Peak) is the brightest the display shows, in nits: 0 takes what
// the display says, which is its EDID's and often higher than what it really shows. HdrPicture maps the light above
// what the game makes (its highlights) into the peak with BT.2390's curve (the ITU's tone mapping for HDR10): the
// largest of a pixel's three parts is taken in PQ (the perceptual curve, in which the curve is drawn) and kept as it is
// up to the curve's knee, then rolled off so that the brightest light there can be (srcMax) lands on the peak, the
// pixel's colour kept. While the HDR Peak row of the settings is selected and for PEAK_PATTERN_SECONDS after the peak was
// last changed (not all the while it is selected: the pattern hides the scene), HdrPicture draws a calibration pattern over
// the picture, in PQ with no mapping: a square of 10000 nits (PQ 1) with a square of the chosen peak in it, half its
// side. Where the display shows less than the peak the inner square can not be told from the outer; the peak to set is
// the lowest at which they look the same.
//
// HDR10's static metadata (Device::SetHdrMetadata) tells the display what the picture's brightest light is, for the
// tone mapping it does itself when its own settings leave that on. It follows the peak, the white and the highlights.
static float s_hdrPeak = 1000;   // the brightest the display shows, nits: the peak chosen, or the display's
static float s_hdrAuto = 1000;   // what the display says it shows
static int s_hdrShowing = -1;    // the pause settings' selected item this frame (HostGraphicsShowing), or -1
static const double PEAK_PATTERN_SECONDS = 4.0;
static std::chrono::steady_clock::time_point s_peakChanged;   // when the settings last changed the peak
static bool s_peakChangedAny;

// The settings changed the peak: its pattern is shown a while (host/window.cpp)
void HostHdrPeakChanged() {
	s_peakChanged = std::chrono::steady_clock::now();
	s_peakChangedAny = true;
}

static bool PeakPatternShown() {
	if (s_hdrShowing != 16 || !s_peakChangedAny) return false;
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - s_peakChanged).count() < PEAK_PATTERN_SECONDS;
}

// The pause screen's settings say which item is selected, every frame they are drawn: the calibration pattern is shown
// for the peak's. Present forgets it after each frame, so the pattern is gone when the settings close.
extern "C" void HostGraphicsShowing(int item) { s_hdrShowing = item; }
float HostHdrPeak() { return s_hdrPeak; }

static void ForgetColourTargets() {
	std::vector<size_t> all;
	for (auto & target : s_colourTargets) all.push_back(target.first);
	for (size_t data : all) ForgetTargets(data);
}

static gpu::Texture * s_hdrPicture, * s_hdrView;
static UINT s_hdrPictureWidth, s_hdrPictureHeight;
static bool s_hdrPicture10;

// The HUD's and the menus' white, in nits: the chosen one, or the scene's
static float HdrUiWhite() {
	return (float)(g_options.hdrUiWhite ? g_options.hdrUiWhite : g_options.paperWhite);
}

// The peak from the settings, and HDR10's metadata with it when that changed (one line in the log). With HDR off nothing is
// sent, and the next time it is on the metadata is told again.
static void HdrSettle() {
	s_hdrPeak = g_options.hdrPeak > 0 ? (float)g_options.hdrPeak : s_hdrAuto;
	static float sentPeak, sentAverage;
	if (!s_hdr10) {
		sentPeak = sentAverage = 0;
		return;
	}
	float average = std::min(s_hdrPeak, (float)g_options.paperWhite);
	// the brightest of the picture: the highlights' peak, or without them the brighter of the two whites
	float brightest = g_options.hdrHighlights ? s_hdrPeak : std::max((float)g_options.paperWhite, HdrUiWhite());
	if (sentPeak == brightest && sentAverage == average) return;
	sentPeak = brightest;
	sentAverage = average;
	g_gpu->SetHdrMetadata(brightest, average);
	HostLog("hdr: metadata, mastering peak %.0f nits, content light level %.0f nits, frame average %.0f nits", brightest, brightest, average);
}

// The peak, the white or the highlights changed in the settings: takes effect at once.
void HostHdrChanged() {
	if (g_gpu) HdrSettle();
}

// Whether HDR is on, after the settings or the window changed: the window's buffers and the targets are made for it.
static void UpdateHdr() {
	static const bool forced = getenv("JSRF_HDR") && atoi(getenv("JSRF_HDR"));
	bool wanted = g_options.hdr;
	bool was = s_hdr;
	s_hdr10 = g_gpu->SetHdr(wanted);
	s_hdr = s_hdr10 || forced;
	g_hostHdr = s_hdr && g_options.hdrHighlights;   // (without the highlights the shaders' light ends at white, as with HDR off)
	if (s_hdr10) {
		float peak = 0;
		gpu::DisplayHdr(g_window, &peak);
		s_hdrAuto = peak >= 100 ? peak : 1000;
	}
	HdrSettle();
	static int said = -1;
	if (said != (int)s_hdr10 + 2 * (int)wanted) {
		said = (int)s_hdr10 + 2 * (int)wanted;
		if (s_hdr10) HostLog("hdr: HDR10, white at %d nits, the display's peak %.0f nits, the peak used %.0f nits", g_options.paperWhite, s_hdrAuto, s_hdrPeak);
		else if (wanted) HostLog("hdr: the display does not show HDR now (Windows' Use HDR is off, or it has none)");
	}
	if (s_hdr != was) ForgetColourTargets();
}

// What HdrPicture and HdrView draw with: a triangle over the target, the picture on it.
static void DrawOver(gpu::Texture * to, UINT width, UINT height, gpu::Texture * from, gpu::Shader * ps, const float constants[],
                     bool multiply = false, UINT constantBytes = 16) {
	static gpu::Shader * vs;
	if (!vs) {
		static const char vertex[] =
			"struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n"
			"V2P main(uint id : SV_VertexID) {\n"
			"  V2P o; o.uv = float2((id << 1) & 2, id & 2); o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1); return o; }\n";
		vs = g_gpu->CreateShader(gpu::STAGE_VERTEX, vertex, 0);
	}
	if (!vs || !ps) return;
	static const uint32_t indices[3] = { 0, 1, 2 };
	gpu::Draw d;
	memset(&d, 0, sizeof d);
	d.colour = to;
	d.textures[0] = from;
	for (gpu::Sampler & s : d.samplers) {
		s.minLinear = s.magLinear = 1;
		s.address[0] = s.address[1] = s.address[2] = gpu::ADDRESS_CLAMP;
		s.maxAnisotropy = 1;
	}
	d.viewport[2] = (float)width;
	d.viewport[3] = (float)height;
	d.scissor = { 0, 0, (LONG)width, (LONG)height };
	d.vertexShader = vs;
	d.pixelShader = ps;
	d.state.writeMask = 15;
	if (multiply) {   // the colours there times the shader's
		d.state.blendEnable = 1;
		d.state.srcColour = gpu::BLEND_DEST_COLOR;
		d.state.dstColour = gpu::BLEND_ZERO;
		d.state.srcAlpha = gpu::BLEND_ZERO;   // (the alpha is not written)
		d.state.dstAlpha = gpu::BLEND_ONE;
		d.state.writeMask = 7;
	}
	d.state.depthFunc = 7;
	d.state.stencilFunc = 7;
	d.state.topology = gpu::TOPOLOGY_TRIANGLES;
	d.vertexConstants = d.pixelConstants = constants;
	d.vertexConstantBytes = d.pixelConstantBytes = constantBytes;
	d.indices = indices;
	d.indexCount = 3;
	g_gpu->Submit(d);
}

// BT.2390's curve (ITU-R BT.2390, the EETF for HDR10) for light brighter than the display shows. srcMax is the brightest
// light in the picture: twice what the highlights reach, but no less than the peak and at most 10000 nits (the PQ
// curve's top). Where that is no more than the peak nothing is mapped. In PQ, E is the light as a share of srcMax's, maxLum
// the peak as one, and the knee KS = 1.5 maxLum - 0.5: below it E stays; from it to 1 a cubic Hermite curve (tangent
// 1 at the knee, 0 at the end) runs from KS to maxLum, so that srcMax lands exactly on the peak.
struct HdrTone {
	float srcMax, srcPq, maxLum, knee;
	bool on;
};

static float PqOf(float nits) {   // SMPTE ST 2084's inverse EOTF: nits to 0..1
	float y = powf(std::max(nits, 0.0f) / 10000, 0.1593017578125f);
	return powf((0.8359375f + 18.8515625f * y) / (1 + 18.6875f * y), 78.84375f);
}

static HdrTone HdrToneFor(float peak, float highlights) {
	HdrTone t;
	t.srcMax = std::min(std::max(2 * highlights, peak), 10000.0f);
	t.on = g_options.hdrHighlights && t.srcMax > peak;   // (the white alone is shown as bright as it was chosen)
	t.srcPq = PqOf(t.srcMax);
	t.maxLum = PqOf(peak) / t.srcPq;
	t.knee = 1.5f * t.maxLum - 0.5f;
	return t;
}

// The light the highlights reach, in nits: the strength times the white, but no more than the peak (the white itself when
// the highlights are off)
static float HdrHighlightNits() {
	float white = (float)g_options.paperWhite;
	return g_options.hdrHighlights ? std::min(white * g_options.hdrHighlights, s_hdrPeak) : white;
}

// The colour matrices in HdrPicture's shader. Each is BT.2020's RGB-to-XYZ matrix inverted, times the source's RGB-to-XYZ
// matrix; both spaces have D65's white (x 0.3127, y 0.3290), so white stays white and each row sums to 1. A matrix takes
// RGB-to-XYZ columns of (x/y, 1, (1-x-y)/y) for the primaries, scaled so that they add up to the white. BT.2020's primaries
// are R (0.708, 0.292), G (0.170, 0.797), B (0.131, 0.046); BT.709's R (0.640, 0.330), G (0.300, 0.600), B (0.150, 0.060);
// DCI-P3's R (0.680, 0.320), G (0.265, 0.690), B (0.150, 0.060). That gives BT.2020 to XYZ
// [0.636958 0.144617 0.168881; 0.262700 0.677998 0.059302; 0 0.028073 1.060985] and DCI-P3 (D65) to XYZ
// [0.486571 0.265668 0.198217; 0.228975 0.691739 0.079287; 0 0.045113 1.043944], so P3 to BT.2020 is
// [0.753833 0.198597 0.047570; 0.045744 0.941777 0.012479; -0.001210 0.017602 0.983609]. BT.709's to BT.2020 is
// [0.627404 0.329283 0.043313; 0.069097 0.919541 0.011362; 0.016391 0.088013 0.895595].

// The picture for the window's buffers, of the size it is shown at (a larger one, supersampling, is scaled to it, its
// pixels averaged): HDR10, or 8 bits clamped to white where the display has no HDR (JSRF_HDR).
// The constants k, four float4s: k[0] the white (the HUD's) and the peak, nits, then srcMax (nits) and its PQ value;
// k[1] maxLum, the knee, 1 for the vivid colours and 1 when the mapping is on; k[2] the half sides of the calibration
// pattern's squares in pixels, the inner one's PQ value and 1 when the pattern is shown; k[3] the pattern's middle, then
// the brightest of the game's values shown (without the highlights its white: light added to light ends there).
static gpu::Texture * HdrPicture(gpu::Texture * back) {
	static gpu::Shader * hdr10, * clamped;
	if (!hdr10) {
		static const char head[] =
			"Texture2D t : register(t0); SamplerState s : register(s0);\n"
			"cbuffer K : register(b1) { float4 k[4]; };\n"
			"struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n"
			"float4 main(V2P i) : SV_Target {\n"
			"  float3 c = max(t.Sample(s, i.uv).rgb, 0);\n";
		static const std::string to10 = std::string(
			// the PQ curve (SMPTE ST 2084) and its inverse, and a hash of a number to 0..1 for the dither
			"Texture2D t : register(t0); SamplerState s : register(s0);\n"
			"cbuffer K : register(b1) { float4 k[4]; };\n"
			"struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n"
			"float3 Pq(float3 nits) {\n"
			"  float3 y = pow(max(nits, 0) / 10000, 0.1593017578125);\n"
			"  return pow((0.8359375 + 18.8515625 * y) / (1 + 18.6875 * y), 78.84375); }\n"
			"float PqInverse(float e) {\n"
			"  float p = pow(max(e, 0), 1 / 78.84375);\n"
			"  return 10000 * pow(max(p - 0.8359375, 0) / (18.8515625 - 18.6875 * p), 1 / 0.1593017578125); }\n"
			"float Hash(uint x) {\n"
			"  x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;\n"
			"  return (x >> 8) * (1.0 / 16777216.0); }\n"
			"float4 main(V2P i) : SV_Target {\n"
			// the calibration pattern: raw PQ, nothing mapped or dithered
			"  if (k[2].w > 0) {\n"
			"    float2 d = abs(i.pos.xy - k[3].xy);\n"
			"    float e = max(d.x, d.y);\n"
			"    if (e < k[2].y) return float4(k[2].z, k[2].z, k[2].z, 1);\n"
			"    if (e < k[2].x) return float4(1, 1, 1, 1);\n"
			"  }\n"
			"  float3 c = clamp(t.Sample(s, i.uv).rgb, 0, k[3].z);\n"
			// the game's values to light (gamma 2.2), in nits
			"  float3 l = pow(c, 2.2) * k[0].x;\n"
			// the colours: BT.709's in BT.2020's, or DCI-P3's with D65's white in them (the vivid ones)
			"  if (k[1].z > 0)\n"
			"    l = float3(dot(l, float3(0.753833, 0.198597, 0.047570)), dot(l, float3(0.045744, 0.941777, 0.012479)),\n"
			"               dot(l, float3(-0.001210, 0.017602, 0.983609)));\n"
			"  else\n"
			"    l = float3(dot(l, float3(0.627404, 0.329283, 0.043313)), dot(l, float3(0.069097, 0.919541, 0.011362)),\n"
			"               dot(l, float3(0.016391, 0.088013, 0.895595)));\n"
			// BT.2390: the largest part of the light, in PQ as a share of srcMax's, is kept below the knee and rolled off above
			// it, and the colour is scaled with it
			"  float m = max(l.r, max(l.g, l.b));\n"
			"  if (k[1].w > 0 && m > 0) {\n"
			"    float e = Pq(min(m, k[0].z)).x / k[0].w;\n"
			"    if (e > k[1].y) {\n"
			"      float u = (e - k[1].y) / (1 - k[1].y), u2 = u * u, u3 = u2 * u;\n"
			"      e = (2 * u3 - 3 * u2 + 1) * k[1].y + (u3 - 2 * u2 + u) * (1 - k[1].y) + (-2 * u3 + 3 * u2) * k[1].x;\n"
			"      l *= PqInverse(e * k[0].w) / m;\n"
			"    }\n"
			"  }\n"
			// to PQ, then dithered by a triangle of plus or minus one 10-bit step from the pixel's place
			"  float3 q = Pq(l);\n"
			"  uint2 p = uint2(i.pos.xy);\n"
			"  uint seed = p.x * 0x9E3779B1u ^ p.y * 0x85EBCA6Bu;\n"
			"  float3 n = float3(Hash(seed), Hash(seed + 0x68bc21ebu), Hash(seed + 0x02e5be93u))\n"
			"           + float3(Hash(seed ^ 0x1b873593u), Hash(seed + 0x7f4a7c15u), Hash(seed ^ 0x2545f491u)) - 1;\n"
			"  return float4(saturate(q + n / 1023), 1);\n}\n");
		static const std::string to8 = std::string(head) + "  return float4(saturate(c), 1);\n}\n";
		hdr10 = g_gpu->CreateShader(gpu::STAGE_PIXEL, to10, 0);
		clamped = g_gpu->CreateShader(gpu::STAGE_PIXEL, to8, 0);
	}
	if (!s_hdrPicture || s_hdrPictureWidth != s_pictureWidth || s_hdrPictureHeight != s_pictureHeight || s_hdrPicture10 != s_hdr10) {
		if (s_hdrPicture) g_gpu->Release(s_hdrPicture);
		gpu::TextureDesc desc;
		desc.width = s_hdrPictureWidth = s_pictureWidth;
		desc.height = s_hdrPictureHeight = s_pictureHeight;
		desc.format = s_hdr10 ? gpu::FORMAT_HDR10 : gpu::FORMAT_BGRA8;
		desc.target = true;
		s_hdrPicture10 = s_hdr10;
		s_hdrPicture = g_gpu->CreateTexture(desc, nullptr);
		if (!s_hdrPicture) return back;
	}
	HdrTone tone = HdrToneFor(s_hdrPeak, HdrHighlightNits());
	// the pattern's outer square is a tenth of the picture's area and no wider than a quarter of it (outer is half its
	// side), by the picture's right edge: in the middle it covered the settings' values, the peak's among them
	float outer = std::min(sqrtf(0.1f * s_pictureWidth * s_pictureHeight) / 2, 0.12f * s_pictureWidth);
	static float k[16];
	k[0] = HdrUiWhite();
	k[1] = s_hdrPeak;
	k[2] = tone.srcMax;
	k[3] = tone.srcPq;
	k[4] = tone.maxLum;
	k[5] = tone.knee;
	k[6] = g_options.hdrColour ? 1.0f : 0.0f;
	k[7] = tone.on ? 1.0f : 0.0f;
	k[8] = outer;
	k[9] = outer / 2;
	k[10] = PqOf(s_hdrPeak);
	k[11] = s_hdr10 && PeakPatternShown() ? 1.0f : 0.0f;
	k[12] = s_pictureWidth - outer - 0.02f * s_pictureWidth;
	k[13] = s_pictureHeight / 2.0f;
	k[14] = g_options.hdrHighlights ? 65504.0f : std::max(powf((float)g_options.paperWhite / HdrUiWhite(), 1 / 2.2f), 1.0f);
	DrawOver(s_hdrPicture, s_pictureWidth, s_pictureHeight, back, s_hdr10 ? hdr10 : clamped, k, false, sizeof k);
	return s_hdrPicture;
}

// The scene's highlights. The game draws nothing brighter than white: its lamps, flames, neon and sky end where its
// white does. So when the scene is drawn and before the HUD is laid over it (HostEndScene), its brightest part is
// spread over the range above white, up to the display's peak: a colour whose largest part is below 0.7 stays as it
// is, and from there to 1 it grows to "gain" times itself (the peak over the white, in the game's values); what is
// already brighter than white (light added to light) is left there. The scene's own samples are multiplied, so
// anti-aliased edges stay. The HUD and the menus keep their own white (the HUD's, jsrf.ini "hdruiwhite", which is the
// scene's unless set): the scene is multiplied by the share of its white over the HUD's, in the game's values, to the
// same end. hdrHighlights (host/video.h; the game's look, not a setting) is how many times the white's light the
// brightest of the scene reaches (0 leaves it out, at most the display's peak).
// The scene ends at the first 2D draw of one of the game's objects over it, or when the game says.
static bool s_hdrSceneDrawn, s_hdrSceneEnded;
static bool s_hdrOverlay;   // the draw prepared is the first of what is laid over the scene (see Prepare)

static void HdrEndScene() {
	if (!s_hdr || !s_hdrSceneDrawn || s_hdrSceneEnded) return;
	s_hdrSceneEnded = true;
	// the scene's white over the HUD's, in the game's values (gamma 2.2)
	float hud = powf((float)g_options.paperWhite / HdrUiWhite(), 1 / 2.2f);
	if (!s_hdr10 || (!g_options.hdrHighlights && hud == 1.0f)) return;
	static gpu::Shader * ps;
	if (!ps) {
		static const char pixel[] =
			"Texture2D t : register(t0); SamplerState s : register(s0);\n"
			"cbuffer K : register(b1) { float4 k; };\n"
			"struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n"
			"float4 main(V2P i) : SV_Target {\n"
			"  float3 c = t.Sample(s, i.uv).rgb;\n"
			"  if (k.z == 0) return float4(k.y / max(c, 1), 1);\n"   // no highlights: each colour ends at white
			"  float m = max(c.r, max(c.g, c.b));\n"
			"  float x = saturate((m - 0.7) / 0.3);\n"
			"  float gain = (m > 1 ? max(k.x / m, 1) : 1 + (k.x - 1) * x * x) * k.y;\n"
			"  return float4(gain, gain, gain, 1);\n}\n";
		ps = g_gpu->CreateShader(gpu::STAGE_PIXEL, pixel, 0);
	}
	Target * back = BackTarget();
	if (!back->copy) {
		gpu::TextureDesc desc;
		desc.width = back->hostWidth;
		desc.height = back->hostHeight;
		desc.target = true;
		desc.format = gpu::FORMAT_FLOAT16;
		back->copy = g_gpu->CreateTexture(desc, nullptr);
		if (!back->copy) return;
	}
	g_gpu->Copy(back->copy, back->texture);
	// k.x: the light the highlights reach over the white's, as a factor of the game's values (gamma 2.2); k.y: the HUD's
	// factor, which everything of the scene is multiplied by
	static float k[4];
	k[0] = powf(std::max(HdrHighlightNits() / (float)g_options.paperWhite, 1.0f), 1 / 2.2f);
	k[1] = hud;
	k[2] = g_options.hdrHighlights ? 1.0f : 0.0f;
	DrawOver(back->texture, back->hostWidth, back->hostHeight, back->copy, ps, k, true);
}

// JSRF_HDRVIEW: what of the picture is brighter than white, for a screenshot.
static gpu::Texture * HdrView(gpu::Texture * back, UINT width, UINT height) {
	static gpu::Shader * ps;
	static UINT madeWidth, madeHeight;
	if (!ps) {
		static const char pixel[] =
			"Texture2D t : register(t0); SamplerState s : register(s0);\n"
			"cbuffer K : register(b1) { float4 k; };\n"
			"struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n"
			"float4 main(V2P i) : SV_Target {\n"
			"  float3 c = t.Sample(s, i.uv).rgb;\n"
			"  float m = max(c.r, max(c.g, c.b)), n = min(c.r, min(c.g, c.b));\n"
			"  if (n < -0.002) return float4(1, 0, 1, 1);\n"
			"  if (m <= 1.002) return float4((dot(saturate(c), 1.0 / 3) * 0.5).xxx, 1);\n"
			"  if (m <= 1.25) return float4(0, 1, 0, 1);\n"
			"  if (m <= 1.5) return float4(1, 1, 0, 1);\n"
			"  if (m <= 2) return float4(1, 0.5, 0, 1);\n"
			"  return float4(1, 0, 0, 1);\n}\n";
		ps = g_gpu->CreateShader(gpu::STAGE_PIXEL, pixel, 0);
	}
	if (!s_hdrView || madeWidth != width || madeHeight != height) {
		if (s_hdrView) g_gpu->Release(s_hdrView);
		gpu::TextureDesc desc;
		desc.width = madeWidth = width;
		desc.height = madeHeight = height;
		desc.target = true;
		s_hdrView = g_gpu->CreateTexture(desc, nullptr);
		if (!s_hdrView) return back;
	}
	static float k[4];
	DrawOver(s_hdrView, width, height, back, ps, k);
	return s_hdrView;
}

// ---- the render scale is the scene's ---------------------------------------------------------------------------------
// With a render scale other than 100 the back buffer is that much larger or smaller than the picture shown. That is for
// the scene: when the game has drawn it (HostEndScene) the picture so far is scaled to the picture's own size, into a
// second texture that is the back buffer's from then until the frame is shown, and the HUD, the text and the menus
// are drawn on it at the window's resolution, sharp whatever the scale. The depth buffer of that size starts empty (the
// game clears it for what it lays over the scene). The next frame's scene is drawn at the scale again.
static struct {
	gpu::Texture * texture, * copy;      // the picture-sized back buffer, and its copy for a draw that samples it
	UINT width, height, samples;
	bool hdr;
	Target * target;                     // the back buffer while it is this one, else null
	gpu::Texture * sceneTexture, * sceneCopy;   // what it had: the scaled one
} s_shown;
// In play the game does not say where the scene ends before its HUD: it ends, as HDR's does, at the first 2D
// draw of one of the game's objects over a scene that was drawn (s_scaleScene: a draw with depth to the back buffer).
static bool s_scaleScene, s_scaleOverlay;

// From one target's picture to another of another size. Made smaller, each pixel is the mean of the ones it stands
// for: as many taps a side as the scale is (two at 200%, four at 400%, rounded up between), each at the middle of
// its share of the pixel, which at the whole scales is the middle of a pixel of the larger picture, so nothing of the
// neighbours comes in. (It was 16 taps whatever the scale: at 200% they fell between the pixels and each took in a
// quarter of the next one over, a picture softer than the one drawn at 100%.) Made larger, the sampler's own.
static void ScaledCopy(gpu::Texture * to, UINT toWidth, UINT toHeight, gpu::Texture * from, UINT fromWidth, UINT fromHeight) {
#ifdef __vita__   // (never made smaller here: its copy smooths what it enlarges, without a shader of the game's kind)
	g_gpu->Copy(to, from);
	return;
#endif
	static gpu::Shader * ps;
	if (!ps) {
		static const char pixel[] =
			"Texture2D t : register(t0); SamplerState s : register(s0);\n"
			"cbuffer K : register(b1) { float4 k; };\n"
			"struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n"
			"float4 main(V2P i) : SV_Target {\n"
			"  float4 c = 0;\n"
			"  int n = (int)k.z;\n"
			"  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++)\n"
			"    c += t.Sample(s, i.uv + ((float2(x, y) + 0.5) / n - 0.5) * k.xy);\n"
			"  return float4(c.rgb / (n * n), 1);\n}\n";
		ps = g_gpu->CreateShader(gpu::STAGE_PIXEL, pixel, 0);
	}
	static float k[4];
	k[0] = fromWidth > toWidth ? 1.0f / toWidth : 0;
	k[1] = fromHeight > toHeight ? 1.0f / toHeight : 0;
	k[2] = (float)std::clamp((int)std::max((fromWidth + toWidth - 1) / toWidth, (fromHeight + toHeight - 1) / toHeight), 1, 4);
	DrawOver(to, toWidth, toHeight, from, ps, k);
}

static void ShowAtPictureSize() {
	if (s_shown.target || (s_backWidth == s_pictureWidth && s_backHeight == s_pictureHeight)) return;
	Target * back = BackTarget();
	if (back->hostWidth != s_backWidth || back->hostHeight != s_backHeight) return;
	if (!s_shown.texture || s_shown.width != s_pictureWidth || s_shown.height != s_pictureHeight || s_shown.samples != back->samples ||
	    s_shown.hdr != s_hdr) {
		if (s_shown.texture) g_gpu->Release(s_shown.texture);
		if (s_shown.copy) g_gpu->Release(s_shown.copy);
		s_shown.copy = nullptr;
		gpu::TextureDesc desc;
		desc.width = s_shown.width = s_pictureWidth;
		desc.height = s_shown.height = s_pictureHeight;
		desc.target = true;
		desc.samples = s_shown.samples = back->samples;
		s_shown.hdr = s_hdr;
		if (s_hdr) desc.format = gpu::FORMAT_FLOAT16;
		s_shown.texture = g_gpu->CreateTexture(desc, nullptr);
		if (!s_shown.texture) return;
	}
	ScaledCopy(s_shown.texture, s_pictureWidth, s_pictureHeight, back->texture, back->hostWidth, back->hostHeight);
	s_shown.target = back;
	s_shown.sceneTexture = back->texture;
	s_shown.sceneCopy = back->copy;
	back->texture = s_shown.texture;
	back->copy = s_shown.copy;
	back->hostWidth = s_pictureWidth;
	back->hostHeight = s_pictureHeight;
	s_targetEpoch++;
	Bound b = CurrentTargets();
	if (b.colour == back && b.depth) g_gpu->ClearDepth(b.depth, true, true, 0.0f, 0);
}

// The target has its own textures again (it is let go, or the frame is shown)
static void ShownForget(Target * t) {
	if (!t || t != s_shown.target) return;
	s_shown.target = nullptr;
	s_shown.copy = t->copy;
	t->texture = s_shown.sceneTexture;
	t->copy = s_shown.sceneCopy;
}

// The frame is shown: the back buffer is the scaled one again
static void ShowAtRenderScale() {
	Target * back = s_shown.target;
	if (!back) return;
	ShownForget(back);
	back->hostWidth = s_backWidth;
	back->hostHeight = s_backHeight;
	s_targetEpoch++;
}

#ifdef __vita__
// JSRF_PROFILE: what the draws take of the game's thread, by part, in the log with the frame rate's line. Each part
// is timed without what is timed inside it.
extern "C" unsigned sceKernelGetProcessTimeLow(void);
struct DrawPart {
	enum { OTHER, HASH, PREPARE, HAND_OVER, FETCH, TEXTURES, KEYS, REST, PARTS };
	static inline unsigned spent[PARTS], at;
	static inline int now = -1;
	static inline const bool on = getenv("JSRF_PROFILE") != nullptr;
	int before;
	DrawPart(int part) : before(now) { if (on) Turn(part); }
	~DrawPart() { if (on) Turn(before); }
	static void Turn(int part) {
		unsigned time = sceKernelGetProcessTimeLow();
		if (now >= 0) spent[now] += time - at;
		at = time, now = part;
	}
};
#endif

// Where the frames since the last fps line spent their time, in seconds: the draws' calls, and Present's own parts
static struct { double draws, blank, copy, end, wait, swap; } s_parts;

#ifdef __vita__
void HostProfileFrame();   // vita/src/prof_vita.cpp
#endif
static DWORD s_presenter;   // the thread that presents

static void Present() {
	s_lastPresent = GetTickCount();
	s_presenter = GetCurrentThreadId();
	double & next = s_next;
	double now = Seconds();
	if (next < now - 0.1) next = now;
	NextScene();
	Target * back = BackTarget();
	static const bool view = getenv("JSRF_HDRVIEW") && atoi(getenv("JSRF_HDRVIEW"));
	Screenshot(s_hdr && view ? HdrView(back->texture, back->hostWidth, back->hostHeight) : back->texture);
#ifdef __vita__   // (a pass over the whole picture, for a game that never asks for the front buffer)
	if (!s_frontAsked) {} else
#endif
	if (Target * front = ColourTarget(s_frontSurface); front->hostWidth == back->hostWidth && front->hostHeight == back->hostHeight) g_gpu->Copy(front->texture, back->texture);
	else ScaledCopy(front->texture, front->hostWidth, front->hostHeight, back->texture, back->hostWidth, back->hostHeight);
	double copied = Seconds();
	g_gpu->EndFrame(s_hdr ? HdrPicture(back->texture) : back->texture, s_pictureWidth, s_pictureHeight);
	ShowAtRenderScale();
	double ended = Seconds();
	{   // JSRF_TEST_SLOWDRAW=ms (a test): a machine whose every frame takes that much longer to draw
		static const char * slow = getenv("JSRF_TEST_SLOWDRAW");
		if (slow) Sleep(atoi(slow));
	}
	if (!s_fast || s_fastTimes > 1) WaitUntil(next);
	double waited = Seconds();
	g_gpu->Present();
	s_parts.copy += copied - now, s_parts.end += ended - copied, s_parts.wait += waited - ended, s_parts.swap += Seconds() - waited;
	s_hdrShowing = -1;
	// a frame a tick of the game's logic, at the same pace the Xbox's 59.94 Hz has to 60
	next += 1.0 / (REFRESH * g_options.logic / 60) * net::Pace() / (s_fast && s_fastTimes > 1 ? s_fastTimes : 1);   // (a network session keeps its machines together)
#ifdef __vita__
	// The game's clock keeps in step with the screen's: beside it, pictures were ready now just before a refresh and now
	// just after. It is moved by a tenth of a millisecond at most, until they are ready some six before.
	double slack = g_hostSlack;
	s_slackSum += slack, s_slackLeast = std::min(s_slackLeast, slack), s_slackMost = std::max(s_slackMost, slack);
	if (!s_fast && !net::Session()) next += std::clamp((slack - 0.006) * 0.05, -0.0001, 0.0001);
#endif
	s_swapCount = s_swapCount + 1;
	if (s_fast) {
		// a blank a frame, as the game's waits for one count them (CActMan::IdleSub)
		s_vblankCount = s_vblankCount + 1;
		if (auto callback = s_vblankCallback) {
			XVBlankData data = { s_vblankCount, s_swapCount, 0 };
			callback(&data);
		}
	}
#ifdef __vita__
	HostProfileFrame();
#endif
	HostTextureFrame();
	HostWatchFrame();
	GeometryFrame();
	HostSkipToMission();
	s_menu = !HostPlaying();
	s_stage = HostStageUp();
	if (!s_ticked) {
		s_ticks++;
		Trace(s_ticks);
	}
	s_ticked = false;
	TestFrame();
	InputLogFrame();   // host/inputlog.cpp
	HostLogWhere();    // host/start.cpp: where the player is, when it changes
	HostDiscordFrame();   // host/discord.cpp: what Discord shows of the game, and a friend's Join
	HostSyncFrame();      // host/sync.cpp: the story's save, the same on every device of the player's
#ifndef PORT_RELEASE
	HostFrameRecord(); // host/log.cpp: the flight recorder's line of this frame
#endif
	HostPumpMessages();
	ApplyDisplaySettings();
	// a frame that took longer than two refreshes, and what it spent its time on
	static double lastFrame, lastPresent;
#ifndef PORT_RELEASE
#ifdef __vita__   // (a frame of two refreshes is an ordinary one there)
	if (lastFrame && now - lastFrame > 0.25)
#else
	if (lastFrame && now - lastFrame > 2.0 / REFRESH)
#endif
		HostLog("hitch %.1f ms (game %.1f): %u shaders queued, texture hash %.1f ms, texture create %.1f ms x%u",
		        (now - lastFrame) * 1000, (now - lastPresent) * 1000, g_spentCount[SPENT_COMPILE],
		        g_spent[SPENT_HASH] * 1000, g_spent[SPENT_CREATE] * 1000, g_spentCount[SPENT_CREATE]);
#endif
	if (lastFrame) WindowTitle(now, now - lastFrame);
	lastFrame = now;
	double took = lastPresent ? now - lastPresent : 0;   // the game's work since the last Present
	lastPresent = Seconds();
#ifdef __vita__
	if (took < 0.2) s_workLately += (took - s_workLately) * 0.05;
#endif
	if (s_slow && took > s_slow)
		HostLog("slow frame %.2f ms (logic %.2f of which running %.0f%%, drawing %.2f, longest between draws %.2f, after %.2f, present %.2f): %u draws, %u kept, %u newly kept, %u vertices sent, draws %.2f ms, watch %.2f ms, texture hash %.2f ms, create %.2f ms x%u",
		        took * 1000, (s_frameStats.first - (now - took)) * 1000,
		        100.0 * (s_frameStats.ranAtFirst - s_frameStats.cycles) / std::max<ULONG64>(1, s_frameStats.clockAtFirst - s_frameStats.clock), (s_frameStats.last - s_frameStats.first) * 1000,
		        s_frameStats.gap * 1000, (now - s_frameStats.last) * 1000, (lastPresent - now) * 1000, s_frameStats.draws, s_frameStats.kept, s_frameStats.made, s_frameStats.streamed,
		        s_frameStats.draw * 1000, s_frameStats.watch * 1000, g_spent[SPENT_HASH] * 1000, g_spent[SPENT_CREATE] * 1000, g_spentCount[SPENT_CREATE]);
	s_frameStats = {};
	if (s_slow) {
		QueryThreadCycleTime(GetCurrentThread(), &s_frameStats.cycles);
		s_frameStats.clock = __rdtsc();
	}
	memset(g_spent, 0, sizeof g_spent);
	memset(g_spentCount, 0, sizeof g_spentCount);
	static unsigned frames;
	static double last, work, worst;   // the time the game and its draws took a frame, from Present to Present
	frames++;
	work += took;
	worst = std::max(worst, took);
	if (now - last >= 2) {
#ifndef PORT_RELEASE   // (a released Vita build measures nothing for a log)
		HostKeepCrashFilter();
		HostLog("%.1f fps, work %.2f ms a frame, at most %.2f; a frame %llu draws (%llu kept), %llu vertices, %llu indices; %zu MB kept",
		        frames / (now - last), work / frames * 1000, worst * 1000, s_stats.draws / frames, s_stats.cached / frames,
		        s_stats.vertices / frames, s_stats.indices / frames, GeometryKept() >> 20);
#ifdef __vita__
#ifdef __vita__
		unsigned shown[4];
		HostShownFor(shown);
		HostLog("   pictures on the screen for one refresh: %u, two: %u, three: %u, longer: %u%s; ready %.1f ms before (%.1f to %.1f)", shown[0], shown[1], shown[2], shown[3], g_hostHalfRate ? " (thirty a second)" : "",
		        s_slackSum / frames * 1000, s_slackLeast * 1000, s_slackMost * 1000);
		s_slackSum = s_slackMost = 0, s_slackLeast = 1;
#endif
#ifdef __vita__
		if (DrawPart::on) {
			auto ms = [&](int part) { float x = DrawPart::spent[part] / 1000.0f / frames; DrawPart::spent[part] = 0; return x; };
			float other = ms(DrawPart::OTHER), hash = ms(DrawPart::HASH), prepare = ms(DrawPart::PREPARE), hand = ms(DrawPart::HAND_OVER), fetch = ms(DrawPart::FETCH);
			HostLog("profile: of their state, ms: textures %.1f, the pixel shader %.1f, its constants and the chip's state %.1f, the rest above", ms(DrawPart::TEXTURES), ms(DrawPart::KEYS), ms(DrawPart::REST));
			extern unsigned g_textureCounts[5];
			unsigned from = sceKernelGetProcessTimeLow();
			for (int i = 0; i < 999; i++) sceKernelGetProcessTimeLow();
			HostLog("profile: textures a frame: %.1f looked up, %.1f first, %.1f sampled, %.1f hashed, %.1f touched; asking the time takes %.2f us", g_textureCounts[0] / (float)frames,
			        g_textureCounts[1] / (float)frames, g_textureCounts[2] / (float)frames, g_textureCounts[3] / (float)frames, g_textureCounts[4] / (float)frames,
			        (sceKernelGetProcessTimeLow() - from) / 1000.0f);
			memset(g_textureCounts, 0, sizeof g_textureCounts);
			HostLog("profile: of a frame's draws, ms: finding them %.1f, looking for changes %.1f, their state %.1f, handing over %.1f, those made anew %.1f", other, hash, prepare, hand, fetch);
		}
#endif
		HostLog("   of a frame's ms: %llu draws solid, %.1f game, %.1f blank, %.1f draws, %.1f copy, %.1f end, %.1f wait, %.1f swap", s_stats.solid / frames, (work - s_parts.draws - s_parts.blank) / frames * 1000, s_parts.blank / frames * 1000,
		        s_parts.draws / frames * 1000, s_parts.copy / frames * 1000, s_parts.end / frames * 1000, s_parts.wait / frames * 1000, s_parts.swap / frames * 1000);
#endif
#endif
		s_parts = {};
		s_stats = {};
		work = worst = 0;
		frames = 0;
		last = now;
	}
}

// Two things every renderer does the same way (gpu.h): a picture of 16-bit floats as BGRA bytes, and where a compiled
// shader is kept.
namespace gpu {

void FloatToBgra(const void * data, UINT rowPitch, UINT width, UINT height, std::vector<uint8_t> & pixels) {
	// a 16-bit float to 0..255, what is less than black or more than white (or not a number) clamped
	auto byte = [](uint16_t h) -> uint8_t {
		if (h & 0x8000) return 0;
		int e = (h >> 10) & 31, m = h & 1023;
		if (e == 31) return m ? 0 : 255;
		float f = e ? ldexpf((float)(m | 1024), e - 25) : ldexpf((float)m, -24);
		return f >= 1 ? 255 : (uint8_t)(f * 255 + 0.5f);
	};
	pixels.resize((size_t)width * height * 4);
	for (UINT y = 0; y < height; y++) {
		const uint16_t * from = (const uint16_t *)((const BYTE *)data + (size_t)y * rowPitch);
		uint8_t * to = &pixels[(size_t)y * width * 4];
		for (UINT x = 0; x < width; x++, from += 4, to += 4) {
			to[0] = byte(from[2]);
			to[1] = byte(from[1]);
			to[2] = byte(from[0]);
			to[3] = byte(from[3]);
		}
	}
}

std::wstring ShaderCachePath(const std::string & source, const char * profile, uint32_t flags) {
	static std::wstring folder = [] {
		wchar_t path[MAX_PATH];
		GetModuleFileNameW(nullptr, path, MAX_PATH);
		std::wstring s = path;
		s = s.substr(0, s.find_last_of(L'\\') + 1) + L"shaders";
		CreateDirectoryW(s.c_str(), nullptr);
		return s + L"\\";
	}();
	uint64_t hash = 14695981039346656037ull;
	for (const char * p = profile; *p; p++) hash = (hash ^ (uint8_t)*p) * 1099511628211ull;
	hash = (hash ^ flags) * 1099511628211ull;
	for (char c : source) hash = (hash ^ (uint8_t)c) * 1099511628211ull;
	wchar_t name[32];
	swprintf(name, 32, L"%016llx.bin", hash);
	return folder + name;
}

}

void HostProfileStart(HANDLE gameThread);   // host/profile.cpp

static void UpdateHdr();

static void InitDevice() {
	if (s_device) return;
	HostCreateWindow();
	QueryPerformanceFrequency(&s_frequency);
	QueryPerformanceCounter(&s_start);
	if (getenv("JSRF_TARGETLOG")) HostLogAddressSpace("before the renderer");
	// From here on the free space below 4 GB is held, so that no address the game is handed has an upper half of zero
	// (host/lowmem.cpp), and the host's own allocations while the renderer is made are the process heap's (host/crt.cpp).
	HostHoldLow();
	g_hostHoldingLow = 1;
#if defined(__APPLE__)
	// macOS has the one renderer, Metal 4 (JSRF_RENDERER=vulkan: the Vulkan one through MoltenVK, to compare them)
	if (getenv("JSRF_RENDERER") && !strcmp(getenv("JSRF_RENDERER"), "vulkan")) g_gpu = gpu::CreateVulkan(g_window, OutputWidth(), OutputHeight());
	else g_gpu = gpu::CreateMetal(g_window, OutputWidth(), OutputHeight());
	const char * why = "Metal 4 could not be started. Jet2 needs a Mac whose graphics have it. The log says what was missing.";
#else
	g_gpu = gpu::CreateVulkan(g_window, OutputWidth(), OutputHeight());
#ifdef __ANDROID__
	const char * why = "Vulkan could not be started. Jet2 needs a phone or tablet whose graphics driver has Vulkan 1.1.";
#else
	const char * why = "Vulkan could not be started. Jet2 needs a graphics card with Vulkan 1.1: try updating its driver. The log says what was missing.";
#endif
#endif
	if (!g_gpu) {
		HostErrorBox(why);
		HostFatal("%s", why);
	}
	g_hostHoldingLow = 0;
	HostLog("renderer %s", g_gpu->Name());
	if (getenv("JSRF_TARGETLOG")) HostLogAddressSpace("after the renderer");
	if (g_options.msaa > 1) {
		UINT can = g_gpu->Samples(g_options.msaa);
		if (can != (UINT)g_options.msaa) HostLog("anti-aliasing: %ux MSAA is the most this card does (asked for %dx)", can, g_options.msaa);
		g_options.msaa = can;
	}
	g_gpu->SetVSync(g_options.vsync);
	UpdateHdr();
	HostLog("anti-aliasing %dx MSAA, render scale %d%%, vsync %d", g_options.msaa, g_options.renderScale, g_options.vsync);
	s_device = true;
	_beginthreadex(nullptr, 0, VBlankThread, nullptr, 0, nullptr);
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_gameThread, 0, FALSE, DUPLICATE_SAME_ACCESS);
	s_lastPresent = GetTickCount();
#ifndef PORT_RELEASE
	_beginthreadex(nullptr, 0, Watchdog, nullptr, 0, nullptr);
#endif
#ifdef _WIN32
	HostProfileStart(s_gameThread);
#endif
}

static void UpdateBackBufferSize() {
	if (g_options.widescreen) {
		s_backWidth = g_options.width;
		s_backHeight = g_options.height;
		float aspect = (float)g_options.width / g_options.height;
		s_wideScale = std::min(1.0f, (4.0f / 3.0f) / aspect);
	} else {
		s_backWidth = std::min(g_options.width, g_options.height * 4 / 3);
		s_backHeight = std::min(g_options.height, g_options.width * 3 / 4);
		s_wideScale = 1.0f;
	}
	// the render scale, 50 to 400 percent: the picture drawn larger than it is shown and scaled down to it
	// (supersampling), or below 100 smaller and scaled up, as far as
	// the card's largest texture
	s_pictureWidth = s_backWidth;
	s_pictureHeight = s_backHeight;
	int scale = g_options.renderScale;
	while (scale > 100 && ((unsigned long long)s_pictureWidth * scale / 100 > 16384 || (unsigned long long)s_pictureHeight * scale / 100 > 16384)) scale -= 100;
	s_backWidth = s_pictureWidth * scale / 100;
	s_backHeight = s_pictureHeight * scale / 100;
#ifdef __vita__
	if (scale == 88) s_backWidth = 848, s_backHeight = 480;   // (HostCycleResolution's)
#endif
}

static void ResetSizes(const XPresentParameters * pp) {
	s_guestWidth = pp->BackBufferWidth ? pp->BackBufferWidth : 640;
	s_guestHeight = pp->BackBufferHeight ? pp->BackBufferHeight : 480;
	UpdateBackBufferSize();
	DWORD colourFormat = 0x12;
	if (!s_backSurface) {
		s_backSurface = NewTexture(XCOMMON_SURFACE, s_guestWidth, s_guestHeight, 1, 1, colourFormat);
		s_frontSurface = NewTexture(XCOMMON_SURFACE, s_guestWidth, s_guestHeight, 1, 1, colourFormat);
		s_depthSurface = NewTexture(XCOMMON_SURFACE, s_guestWidth, s_guestHeight, 1, 1, 0x2E);
	}
	s_renderTarget = s_backSurface;
	s_depthStencil = s_depthSurface;
	D3DResource_AddRef((XResource *)s_renderTarget);   // the device's own references (see D3DDevice_SetRenderTarget)
	D3DResource_AddRef((XResource *)s_depthStencil);
	s_viewport = { 0, 0, s_guestWidth, s_guestHeight, 0, 1 };
}

// The menu's resolution and fullscreen (JSRF/Input/RoboyMenuInput.cpp) change them during the game's frame, while its
// back buffer is drawn to; they are made at the end of it, after it is shown (ApplyDisplaySettings).
static struct { bool pending; int width, height; bool fullscreen; } s_display;

extern "C" void HostApplyDisplaySettings(int width, int height, bool fullscreen) {
	if (width < 640 || height < 480) return;
	s_display = { true, width, height, fullscreen };
}

// Anti-aliasing or the render scale changed (the settings, host/window.cpp): the targets are made again, as for a
// new resolution.
void HostRemakeTargets() {
	SettleDraws();
	if (!s_display.pending) s_display = { true, g_options.width, g_options.height, g_options.fullscreen };
}
void HostSetVSync(bool on) { SettleDraws(); if (g_gpu) g_gpu->SetVSync(on); }
bool HostHdrShown() { return s_hdr10; }
int HostMaxSamples() { return g_gpu ? (int)g_gpu->Samples(8) : 8; }

static void ApplyDisplaySettings() {
	if (!s_display.pending || !g_gpu) return;
	s_display.pending = false;
	g_options.width = s_display.width;
	g_options.height = s_display.height;
	g_options.fullscreen = s_display.fullscreen;
	HostResizeWindow();
	UpdateBackBufferSize();
	ForgetTargets(s_backSurface->Data);
	ForgetTargets(s_frontSurface->Data);
	// the depth buffers are kept by size and the pictures of the scene (the boost's, character select's) are sized by
	// the window: let them all go, to be made again at the new size; kept, each resolution tried added its own, and
	// going through the list in the pause screen's settings ran the graphics card out of memory ("map failed")
	for (auto & depth : s_depthTargets) {
		g_gpu->Release(depth.second->texture);
		delete depth.second;
	}
	s_depthTargets.clear();
	s_targetEpoch++;
	std::vector<size_t> scenes;
	for (auto & target : s_colourTargets) if (s_sceneTargets.count(target.first) || target.second->wide) scenes.push_back(target.first);
	for (size_t data : scenes) ForgetTargets(data);
	ResizeSwapBuffers();
	UpdateHdr();
	HostSaveDisplayOptions();
	HostLog("display %dx%d%s, %dx MSAA, render scale %d%%", g_options.width, g_options.height, g_options.fullscreen ? ", fullscreen" : "",
	        g_options.msaa, g_options.renderScale);
}


static void InitState() {
	static const DWORD initial[89] = {
		0x203, 0x207, 0, 0, 0, 1, 0, 1, 0, 0x1d01, 0x01010101, 0x1e00, 0x1e00, 0x207, 0, 0xffffffff,
		0xffffffff, 0x8006, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0x3f800000, 0x3f800000, 0, 0,
		0, 0, 0, 1, 0, 1, 1, 2, 1, 0, 0, 2, 1, 0, 0, 0,
		0, 0x3f800000, 0, 0, 0, 0x3f800000, 0, 0, 0x42800000, 0, 0x3f800000, 0, 0, 0, 0, 0x1b02,
		0x1b02, 0, 0, 2, 0, 0x1e00, 0x900, 0x901, 0xffffffff, 0, 0, 0, 1, 0xffffffff, 0, 0,
		0x200, 0x3f800000, 1, 0, 1, 1, 0, 0, 0 };
	static const BYTE stage[32] = { 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 2, 1, 1, 1, 2, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	memcpy(&D3D__RenderState[57], initial, sizeof initial);
	D3D__RenderState[RS_ZENABLE] = 1;
	for (int s = 0; s < 4; s++) {
		for (int i = 0; i < 32; i++) D3D__TextureState[s][i] = stage[i];
		D3D__TextureState[s][TSS_TEXCOORDINDEX] = s;
		// the order of the Xbox's states, not of the byte table
		D3D__TextureState[s][TSS_ADDRESSU] = 1;
		D3D__TextureState[s][TSS_ADDRESSV] = 1;
		D3D__TextureState[s][TSS_ADDRESSW] = 1;
		D3D__TextureState[s][TSS_MAGFILTER] = 1;
		D3D__TextureState[s][TSS_MINFILTER] = 1;
		D3D__TextureState[s][TSS_MIPFILTER] = 0;
		D3D__TextureState[s][TSS_COLOROP] = 1;
		D3D__TextureState[s][TSS_COLORARG1] = 2;
		D3D__TextureState[s][TSS_COLORARG2] = 1;
		D3D__TextureState[s][TSS_ALPHAOP] = 1;
		D3D__TextureState[s][TSS_ALPHAARG1] = 2;
		D3D__TextureState[s][TSS_ALPHAARG2] = 1;
		D3D__TextureState[s][TSS_RESULTARG] = 1;
	}
	D3D__TextureState[0][TSS_COLOROP] = 4;
	D3D__TextureState[0][TSS_ALPHAOP] = 2;
	for (int i = 0; i < TS_MAX; i++) {
		memset(&s_transforms[i], 0, sizeof(XMatrix));
		for (int k = 0; k < 4; k++) s_transforms[i].m[k][k] = 1;
		s_gameTransforms[i] = s_transforms[i];
	}
	for (int i = 0; i < 16; i++) s_vertexData[i][3] = 1;
	for (int i = 0; i < 4; i++) s_vertexData[3][i] = 1;
	for (int i = 0; i < 4; i++) s_material.Diffuse[i] = 1;
}

extern "C" {

void * __stdcall Direct3DCreate8(UINT) {
	static int direct3d;
	return &direct3d;
}

void __stdcall Direct3D_SetPushBufferSize(DWORD, DWORD) {}

UINT __stdcall Direct3D_GetAdapterModeCount(UINT) { return 4; }

HRESULT __stdcall Direct3D_EnumAdapterModes(UINT, UINT index, XDisplayMode * mode) {
	static const DWORD formats[4] = { 0x1E, 0x11, 0x12, 0x1C };
	if (index >= 4) return E_FAIL;
	*mode = { 640, 480, 60, 0, formats[index] };
	return S_OK;
}

HRESULT __stdcall Direct3D_CheckDeviceFormat(UINT, DWORD, DWORD, DWORD, DWORD, DWORD) { return S_OK; }
HRESULT __stdcall Direct3D_CheckDepthStencilMatch(UINT, DWORD, DWORD, DWORD, DWORD) { return S_OK; }

HRESULT __stdcall Direct3D_GetDeviceCaps(UINT, DWORD, void * out) {
	struct Caps {
		DWORD deviceType, adapter, caps, caps2, caps3, intervals, cursor, devCaps, misc, raster, zcmp, srcBlend, dstBlend,
		      alphaCmp, shade, texture, filter, cubeFilter, volumeFilter, address, volumeAddress, line, maxWidth, maxHeight,
		      maxVolume, maxRepeat, maxAspect, maxAnisotropy;
		float maxVertexW, guard[4], extents;
		DWORD stencil, fvf, textureOp, stages, textures, vertexProcessing, lights, clipPlanes, blendMatrices, blendIndex;
		float maxPointSize;
		DWORD maxPrimitives, maxVertexIndex, maxStreams, maxStride, vsVersion, vsConstants, psVersion;
		float maxPsValue;
	} c;
	memset(&c, 0xFF, sizeof c);
	c.deviceType = 1;
	c.adapter = 0;
	c.maxWidth = c.maxHeight = 4096;
	c.maxVolume = 512;
	c.maxRepeat = 8192;
	c.maxAspect = 4096;
	c.maxAnisotropy = 4;
	c.maxVertexW = 1e10f;
	c.guard[0] = c.guard[1] = -1e8f;
	c.guard[2] = c.guard[3] = 1e8f;
	c.extents = 0;
	c.fvf = 4;
	c.stages = c.textures = 4;
	c.lights = 8;
	c.clipPlanes = 0;
	c.blendMatrices = 4;
	c.blendIndex = 0;
	c.maxPointSize = 64.0f;
	c.maxPrimitives = c.maxVertexIndex = 0xFFFF;
	c.maxStreams = 16;
	c.maxStride = 255;
	c.vsVersion = 0xFFFE0101;
	c.vsConstants = 192;
	c.psVersion = 0xFFFF0101;
	c.maxPsValue = 1.0f;
	memcpy(out, &c, sizeof c);
	return S_OK;
}

HRESULT __stdcall Direct3D_CreateDevice(UINT, DWORD, void *, DWORD, XPresentParameters * pp, void ** device) {
	HostLog("CreateDevice %ux%u", pp->BackBufferWidth, pp->BackBufferHeight);
	InitDevice();
	ResetSizes(pp);
	InitState();
	HostLog("device ready");
	if (getenv("JSRF_TARGETLOG")) HostLogAddressSpace("device ready");
	static int dummy[16];
	*device = dummy;
	return S_OK;
}

HRESULT __stdcall D3DDevice_Reset(XPresentParameters * pp) {
	SettleDraws();
	ResetSizes(pp);
	return S_OK;
}

ULONG __stdcall D3DDevice_AddRef() { return 2; }
ULONG __stdcall D3DDevice_Release() { return 0; }

void __stdcall D3DDevice_Swap(DWORD flags) {
	// 2 flips without showing: the finish (4) that follows presents
	if (flags == 2) return;
#ifdef __vita__
	RestQueue();   // (what presents is no draw of the game's: it is this thread's, and nothing of it is queued)
#endif
	Present();
#ifdef __vita__
	ChooseQueue();
#endif
}

void __stdcall D3DDevice_SetVerticalBlankCallback(void(__cdecl * callback)(XVBlankData *)) { s_vblankCallback = callback; }

void __stdcall D3DDevice_BlockUntilVerticalBlank() {
	double from = Seconds();
	if (!s_fast) WaitUntil((floor(Seconds() * REFRESH) + 1) / REFRESH);
	WaitInFront();
	if (GetCurrentThreadId() == s_presenter)   // (the music's two wait for blanks as well)
		 s_parts.blank += Seconds() - from;
}

void __stdcall D3DDevice_GetRasterStatus(XRasterStatus * status) {
	double phase = Seconds() * REFRESH;
	phase -= floor(phase);
	status->InVBlank = phase > 0.9;
	status->ScanLine = phase > 0.9 ? 0 : (UINT)(phase / 0.9 * 480) + 1;
}

void __stdcall D3DDevice_GetBackBuffer(INT index, DWORD, XHostResource ** out) {
	XHostResource * surface = index == -1 ? s_frontSurface : s_backSurface;
	if (index == -1) s_frontAsked = true;
	D3DResource_AddRef(surface);
	*out = surface;
}

LONG __stdcall D3DDevice_GetDepthStencilSurface(XHostResource ** out) {
	D3DResource_AddRef(s_depthSurface);
	*out = s_depthSurface;
	return 0;
}

// The device holds a reference to its targets, as the Xbox's does: the game releases a surface of a texture right
// after making it the target, and only this keeps it alive.
void __stdcall D3DDevice_SetRenderTarget(XPixelContainer * colour, XPixelContainer * depth) {
	SettleDraws();
	s_wideKnown = false;
	if (colour && colour != s_renderTarget) {
		D3DResource_AddRef((XResource *)colour);
		XPixelContainer * old = s_renderTarget;
		s_renderTarget = colour;
		if (old) D3DResource_Release((XResource *)old);
	}
	if (depth != s_depthStencil) {
		if (depth) D3DResource_AddRef((XResource *)depth);
		XPixelContainer * old = s_depthStencil;
		s_depthStencil = depth;
		if (old) D3DResource_Release((XResource *)old);
	}
	XTextureInfo info = XDecodeTexture(s_renderTarget);
	s_viewport = { 0, 0, info.width, info.height, 0, 1 };
}

void __stdcall D3DDevice_SetViewport(const XViewport * viewport) {
	LATER([v = *viewport](const uint8_t *) { s_viewport = v; });
	s_viewport = *viewport;
}

void __stdcall D3DDevice_Clear(DWORD count, const XRect * rects, DWORD flags, DWORD colour, float z, DWORD stencil) {
	LATER([=](const uint8_t * list) { D3DDevice_Clear(count, (const XRect *)list, flags, colour, z, stencil); }, rects, count * sizeof(XRect));
	Bound b = CurrentTargets();
	if (flags & 0xF0) {
		std::array<float, 4> rgba = { ((colour >> 16) & 255) / 255.0f, ((colour >> 8) & 255) / 255.0f, (colour & 255) / 255.0f,
		                              (colour >> 24) / 255.0f };
		bool whole = !count && s_viewport.X == 0 && s_viewport.Y == 0 && s_viewport.Width >= b.colour->width &&
		             s_viewport.Height >= b.colour->height;
		if (whole) {
			g_gpu->ClearColour(b.colour->texture, rgba.data(), nullptr, 0);
		} else {
			float sx = (float)b.colour->hostWidth / b.colour->width, sy = (float)b.colour->hostHeight / b.colour->height;
			std::vector<RECT> list;
			XRect view = { (LONG)s_viewport.X, (LONG)s_viewport.Y, (LONG)(s_viewport.X + s_viewport.Width),
			               (LONG)(s_viewport.Y + s_viewport.Height) };
			for (DWORD i = 0; i < (count ? count : 1); i++) {
				XRect r = count ? rects[i] : view;
				list.push_back({ (LONG)(r.x1 * sx), (LONG)(r.y1 * sy), (LONG)(r.x2 * sx), (LONG)(r.y2 * sy) });
			}
			g_gpu->ClearColour(b.colour->texture, rgba.data(), list.data(), (UINT)list.size());
		}
	}
	if ((flags & 3) && b.depth) g_gpu->ClearDepth(b.depth, (flags & 1) != 0, (flags & 2) != 0, 1 - z, (uint8_t)stencil);
}

void __stdcall D3DDevice_CopyRects(XPixelContainer * source, const RECT * rects, UINT count, XPixelContainer * destination,
                                   const POINT * points) {
	SettleDraws();
	auto from = s_colourTargets.find(source->Data);
	if (from != s_colourTargets.end()) {
		Target * s = from->second;
		Target * d = ColourTarget(destination);
		s = from->second = s_colourTargets[source->Data];
		if (s != d && s->hostWidth == d->hostWidth && s->hostHeight == d->hostHeight) {
			g_gpu->Copy(d->texture, s->texture);
		} else if (s != d && s->wide && d->wide) {
			// the two are the screen's, one of them the back buffer at the picture's size (the render scale)
			ScaledCopy(d->texture, d->hostWidth, d->hostHeight, s->texture, s->hostWidth, s->hostHeight);
		}
		return;
	}
	XTextureInfo si = XDecodeTexture(source), di = XDecodeTexture(destination);
	if (si.format != di.format || !si.linear || !di.linear) return;
	UINT bytes = XBitsPerPixel(si.format) / 8;
	RECT all = { 0, 0, (LONG)si.width, (LONG)si.height };
	for (UINT i = 0; i < (count ? count : 1); i++) {
		RECT r = rects ? rects[i] : all;
		POINT p = points ? points[i] : POINT{ r.left, r.top };
		for (LONG y = r.top; y < r.bottom; y++)
			memcpy((BYTE *)destination->Data + (p.y + y - r.top) * di.pitch + p.x * bytes,
			       (BYTE *)source->Data + y * si.pitch + r.left * bytes, (r.right - r.left) * bytes);
	}
	HostTextureTouched(destination->Data);
}

// ---- state --------------------------------------------------------------------------------------------------------

void __fastcall D3DDevice_SetRenderState_Simple(DWORD, DWORD) {}

#define STATE_SETTER(name, index) \
	void __stdcall D3DDevice_SetRenderState_##name(DWORD value) { s_gameRender[index] = value; }
STATE_SETTER(PSTextureModes, RS_PSTEXTUREMODES)
STATE_SETTER(VertexBlend, RS_VERTEXBLEND)
STATE_SETTER(FogColor, RS_FOGCOLOR)
STATE_SETTER(FillMode, RS_FILLMODE)
STATE_SETTER(BackFillMode, RS_BACKFILLMODE)
STATE_SETTER(TwoSidedLighting, RS_TWOSIDEDLIGHTING)
STATE_SETTER(NormalizeNormals, RS_NORMALIZENORMALS)
STATE_SETTER(ZEnable, RS_ZENABLE)
STATE_SETTER(StencilEnable, RS_STENCILENABLE)
STATE_SETTER(StencilFail, RS_STENCILFAIL)
STATE_SETTER(FrontFace, RS_FRONTFACE)
STATE_SETTER(CullMode, RS_CULLMODE)
STATE_SETTER(TextureFactor, RS_TEXTUREFACTOR)
STATE_SETTER(ZBias, RS_ZBIAS)
STATE_SETTER(LogicOp, RS_LOGICOP)
STATE_SETTER(EdgeAntiAlias, RS_EDGEANTIALIAS)
STATE_SETTER(MultiSampleAntiAlias, RS_MULTISAMPLEANTIALIAS)
STATE_SETTER(MultiSampleMask, RS_MULTISAMPLEMASK)
STATE_SETTER(MultiSampleMode, RS_MULTISAMPLEMODE)
STATE_SETTER(MultiSampleRenderTargetMode, RS_MULTISAMPLERTMODE)
STATE_SETTER(ShadowFunc, RS_SHADOWFUNC)
STATE_SETTER(LineWidth, RS_LINEWIDTH)
STATE_SETTER(Dxt1NoiseEnable, RS_DXT1NOISE)
STATE_SETTER(YuvEnable, RS_YUVENABLE)
STATE_SETTER(OcclusionCullEnable, RS_OCCLUSIONCULL)
STATE_SETTER(StencilCullEnable, RS_STENCILCULL)
STATE_SETTER(RopZCmpAlwaysRead, RS_ROPZCMPALWAYSREAD)
STATE_SETTER(RopZRead, RS_ROPZREAD)
STATE_SETTER(DoNotCullUncompressed, RS_DONOTCULLUNCOMPRESSED)

void __stdcall D3DDevice_SetTextureState_TexCoordIndex(DWORD stage, DWORD value) { s_gameTexture[stage][TSS_TEXCOORDINDEX] = value; }
void __stdcall D3DDevice_SetTextureState_BorderColor(DWORD stage, DWORD value) { s_gameTexture[stage][TSS_BORDERCOLOR] = value; }
void __stdcall D3DDevice_SetTextureState_ColorKeyColor(DWORD stage, DWORD value) { s_gameTexture[stage][TSS_COLORKEYCOLOR] = value; }
void __stdcall D3DDevice_SetTextureState_BumpEnv(DWORD stage, DWORD type, DWORD value) { s_gameTexture[stage][type] = value; }

void __stdcall D3DDevice_SetTransform(DWORD state, const XMatrix * matrix) {
	if (state >= TS_MAX) return;
	// (the stage sets the same again for each of its parts: nothing of it is made anew then. The projection is the
	// game's view volume too, below.)
	if (state != TS_PROJECTION && !memcmp(&s_gameTransforms[state], matrix, sizeof *matrix)) return;
	s_gameTransforms[state] = *matrix;
	// the game culls against the 4:3 view it asked for: widen its two side planes to what the window shows
	if (state == TS_PROJECTION && (const void *)matrix == (const void *)&g_projectionBuffer && s_wideScale < 1.0f) {
		float tangent = matrix->m[2][3] / s_wideScale;
		float length = sqrtf(1.0f + tangent * tangent);
		g_viewVolume[1][0] = length;
		g_viewVolume[1][1] = -tangent;
		g_viewVolume[2][0] = length;
		g_viewVolume[2][1] = tangent;
	}
	LATER([state, m = *matrix](const uint8_t *) { s_transforms[state] = m; s_transformEpoch++; });
	s_transforms[state] = *matrix;
	s_transformEpoch++;
}

void __stdcall D3DDevice_GetTransform(DWORD state, XMatrix * matrix) {
	if (state < TS_MAX) *matrix = s_gameTransforms[state];
}

void __stdcall D3DDevice_SetTexture(DWORD stage, XPixelContainer * texture) {
	if (stage >= 4) return;
	if (s_gameTextures[stage] == texture) return;
	s_gameTextures[stage] = texture;
	LATER([=](const uint8_t *) { s_textures[stage] = texture; });
	s_textures[stage] = texture;
}

void __stdcall D3DDevice_GetTexture2(DWORD stage, XPixelContainer ** out) {
	*out = stage < 4 ? s_gameTextures[stage] : nullptr;
	if (*out) D3DResource_AddRef(*out);
}

void __stdcall D3DDevice_SetStreamSource(UINT stream, XResource * buffer, UINT stride) {
	if (stream >= 16) return;
#ifdef __vita__
	if (!s_queued && buffer && buffer->Common & XCOMMON_CREATED) ((XHostResource *)buffer)->drawn = 1;
#endif
	if (!stream && s_gameStream.buffer == buffer && s_gameStream.stride == stride) return;
	if (!stream) s_gameStream = { buffer, stride };
#ifdef __vita__
	else if (buffer) s_moreStreams = true;
#endif
	LATER([=](const uint8_t *) { s_streams[stream] = { buffer, stride }; });
	s_streams[stream] = { buffer, stride };
}

void __stdcall D3DDevice_SetIndices(XResource * indices, UINT base) {
	D3D__IndexData = indices ? (DWORD *)indices->Data : nullptr;
	s_baseVertex = base;
}

void __stdcall D3DDevice_SetShaderConstantMode(DWORD mode) {
	LATER([=](const uint8_t *) { s_constantMode = mode; });
	s_constantMode = mode;
}

void __stdcall D3DDevice_SetVertexShaderConstant(INT index, const void * data, DWORD count) {
	int first = index + 96;
	if (first < 0 || first >= 192) return;
	if (first + count > 192) count = 192 - first;
	LATER([=](const uint8_t * values) { memcpy(s_constants[first], values, count * 16); }, data, count * 16);
	memcpy(s_constants[first], data, count * 16);
}

static void SetLight(DWORD index, const XLight & light) {
	LATER([=](const uint8_t *) { s_lights[index] = light; });
	s_lights[index] = light;
}
static void SetLightOn(DWORD index, bool on) {
	LATER([=](const uint8_t *) { s_lightOn[index] = on; });
	s_lightOn[index] = on;
}

// S_OK, as the XDK declares them: the game reads the answer
LONG __stdcall D3DDevice_SetLight(DWORD index, const XLight * light) {
	if (index < 32) SetLight(index, *light);
	return 0;
}

LONG __stdcall D3DDevice_LightEnable(DWORD index, BOOL enable) {
	if (index < 32) SetLightOn(index, enable != 0);
	return 0;
}

void __stdcall D3DDevice_SetMaterial(const XMaterial * material) {
	LATER([m = *material](const uint8_t *) { s_material = m; });
	s_material = *material;
}

void __stdcall D3DDevice_SetGammaRamp(DWORD, const void *) {}

void __stdcall D3DDevice_GetGammaRamp(BYTE * ramp) {
	for (int c = 0; c < 3; c++)
		for (int i = 0; i < 256; i++) ramp[c * 256 + i] = (BYTE)i;
}

void __stdcall D3DDevice_SetTile(DWORD, const void *) {}
void __stdcall D3DDevice_GetTile(DWORD, void * tile) { memset(tile, 0, 24); }

}  // extern "C"

// ---- pixel shaders ------------------------------------------------------------------------------------------------

struct PixelShaderObject {
	DWORD definition[60];     // D3DPIXELSHADERDEF
};

extern "C" {

HRESULT __stdcall D3DDevice_CreatePixelShader(const DWORD * definition, DWORD * handle) {
	PixelShaderObject * shader = new PixelShaderObject;
	memcpy(shader->definition, definition, sizeof shader->definition);
	*handle = NewHandle(shader, 8);
	return S_OK;
}

void __stdcall D3DDevice_DeletePixelShader(DWORD handle) {
	PixelShaderObject * shader = (PixelShaderObject *)HandleObject(handle);
	SettleDraws();
	if (shader && s_pixelShader == shader->definition) s_pixelShader = nullptr;
	if (shader && s_gamePixelShader == shader->definition) s_gamePixelShader = nullptr;
	if (shader) ForgetHandle(handle);
	delete shader;
}

void __stdcall D3DDevice_SetPixelShader(DWORD handle) {
	PixelShaderObject * shader = (PixelShaderObject *)HandleObject(handle);
	s_gamePixelShader = shader ? shader->definition : nullptr;
	if (shader) {
		// the definition's leading words are the render states of the same order
		memcpy(s_gameRender, shader->definition, 57 * sizeof(DWORD));
		s_gameRender[RS_PSTEXTUREMODES] = shader->definition[54];
		s_gameRender[RS_PSDOTMAPPING] = shader->definition[55];
		s_gameRender[RS_PSINPUTTEXTURE] = shader->definition[56];
	}
	LATER([definition = s_gamePixelShader](const uint8_t *) { s_pixelShader = definition; });
	s_pixelShader = s_gamePixelShader;
}

static DWORD PackColour(const float * f) {
	auto byte = [](float v) { return (DWORD)(std::min(std::max(v, 0.0f), 1.0f) * 255.0f + 0.5f); };
	return byte(f[3]) << 24 | byte(f[0]) << 16 | byte(f[1]) << 8 | byte(f[2]);
}

void __stdcall D3DDevice_SetPixelShaderConstant(DWORD index, const float * data, DWORD count) {
	if (!s_gamePixelShader) return;
	DWORD mapping0 = s_gamePixelShader[57], mapping1 = s_gamePixelShader[58], mappingFinal = s_gamePixelShader[59];
	for (DWORD n = 0; n < count; n++, index++, data += 4) {
		DWORD colour = PackColour(data);
		for (int stage = 0; stage < 8; stage++) {
			if (((mapping0 >> (4 * stage)) & 15) == index) s_gameRender[RS_PSCONSTANT0 + stage] = colour;
			if (((mapping1 >> (4 * stage)) & 15) == index) s_gameRender[RS_PSCONSTANT1 + stage] = colour;
		}
		if ((mappingFinal & 15) == index) s_gameRender[RS_PSFINALCONSTANT0] = colour;
		if (((mappingFinal >> 4) & 15) == index) s_gameRender[RS_PSFINALCONSTANT1] = colour;
	}
}

}  // extern "C"

// ---- vertex shaders -----------------------------------------------------------------------------------------------

struct Slot {
	BYTE stream, type;
	WORD offset;
};

struct VertexLayout {
	Slot slot[16] = {};
	uint16_t attributes = 0;
	uint16_t streams = 0;   // the streams its attributes are read from, a bit each
};

struct VertexShaderObject {
	VertexLayout layout;
	std::vector<DWORD> program;
	std::vector<std::pair<DWORD, std::vector<float>>> constants;
	uint64_t id = 0;
	uint64_t serial = 0;        // of this object: no other has it, as one made later may have its address
	UINT constantCount = 1;     // the c registers its shader has (ProgramConstantCount)
	int alphaFrom = -2;         // where its colour's alpha comes from (ProgramAlpha)
	// its shader on the host for the attributes a draw supplies: found once (see ProgramShader)
	struct { uint16_t attributes; gpu::Shader * shader; } shaders[4] = {};
	int shaderCount = 0;
};

static DWORD s_vertexHandle = 2;
static VertexLayout s_fvfLayout;
static DWORD s_fvfOfLayout = 0xFFFFFFFF;

static UINT TypeSize(BYTE type) {
	UINT count = type >> 4;
	switch (type & 15) {
	case 0: return 4;                               // D3DCOLOR
	case 1: case 5: return 2 * count;               // shorts
	case 4: return count;                           // bytes
	case 6: return 4;                               // packed 11,11,10
	case 2: return type == 0x72 ? 12 : 4 * count;   // floats
	default: return 0;
	}
}

static void ParseDeclaration(const DWORD * token, VertexShaderObject & shader) {
	UINT stream = 0, offset = 0;
	for (; *token != 0xFFFFFFFF; token++) {
		DWORD t = *token;
		switch (t >> 29) {
		case 1:
			stream = t & 15;
			offset = 0;
			break;
		case 2:
			if (t & 0x10000000) {
				UINT n = (t >> 16) & 15;
				offset += (t & 0x08000000) ? n : 4 * n;
			} else {
				UINT reg = t & 31;
				BYTE type = (BYTE)(t >> 16);
				if (type != 0x02 && reg < 16) {
					shader.layout.slot[reg] = { (BYTE)stream, type, (WORD)offset };
					shader.layout.attributes |= 1 << reg;
					shader.layout.streams |= 1 << stream;
				}
				offset += TypeSize(type);
			}
			break;
		case 4: {
			UINT n = (t >> 25) & 15;
			shader.constants.push_back({ t & 255, std::vector<float>((const float *)(token + 1), (const float *)(token + 1 + 4 * n)) });
			token += 4 * n;
			break;
		}
		}
	}
}

static void LayoutFromFvf(DWORD fvf, VertexLayout & layout) {
	layout = VertexLayout();
	WORD offset = 0;
	auto add = [&](int reg, BYTE type) {
		layout.slot[reg] = { 0, type, offset };
		layout.attributes |= 1 << reg;
		layout.streams = 1;
		offset += (WORD)TypeSize(type);
	};
	DWORD position = fvf & 0xE;
	if (position == 4) {
		add(0, 0x42);
	} else if (position) {
		add(0, 0x32);
		if (position >= 6) {
			int weights = (position - 4) / 2;
			add(1, (BYTE)(weights << 4 | 2));
		}
	}
	if (fvf & 0x10) add(2, 0x32);
	if (fvf & 0x40) add(3, 0x40);
	if (fvf & 0x80) add(4, 0x40);
	int count = (fvf >> 8) & 15;
	static const BYTE sizes[4] = { 0x22, 0x32, 0x42, 0x12 };
	for (int i = 0; i < count && i < 4; i++) add(9 + i, sizes[(fvf >> (16 + 2 * i)) & 3]);
}

static VertexShaderObject * CurrentProgramObject() {
	if (!(s_vertexHandle & 1)) return nullptr;
	// (a draw asks this half a dozen times, and the table is behind a lock: the last answer is kept. The game's own
	// thread alone asks.)
	static DWORD handle;
	static unsigned epoch;
	static VertexShaderObject * object;
#ifdef __vita__   // (that being so, no barrier: half a dozen a draw were a good part of it)
	unsigned now = __atomic_load_n(&s_handleEpoch, __ATOMIC_RELAXED);
	// (and the last answers, not only the last)
	static struct { DWORD handle; unsigned epoch; VertexShaderObject * object; } had[64];
	if (handle == s_vertexHandle && epoch == now) return object;
	auto & h = had[s_vertexHandle >> 4 & 63];
	if (h.handle != s_vertexHandle || h.epoch != now) h = { s_vertexHandle, now, (VertexShaderObject *)HandleObject(s_vertexHandle - 1) };
	return handle = s_vertexHandle, epoch = now, object = h.object;
#else
	unsigned now = __atomic_load_n(&s_handleEpoch, __ATOMIC_ACQUIRE);
	if (handle != s_vertexHandle || epoch != now) object = (VertexShaderObject *)HandleObject(s_vertexHandle - 1), handle = s_vertexHandle, epoch = now;
	return object;
#endif
}

static const VertexLayout & CurrentLayout() {
	if (VertexShaderObject * object = CurrentProgramObject()) return object->layout;
	if (s_fvfOfLayout != s_vertexHandle) {
		LayoutFromFvf(s_vertexHandle, s_fvfLayout);
		s_fvfOfLayout = s_vertexHandle;
	}
	return s_fvfLayout;
}

static void SetVertexShaderNow(DWORD handle);

extern "C" {

HRESULT __stdcall D3DDevice_CreateVertexShader(const DWORD * declaration, const DWORD * function, DWORD * handle, DWORD) {
	VertexShaderObject * shader = new (AlignedAlloc(sizeof(VertexShaderObject), 16)) VertexShaderObject;
	static uint64_t serials;
	shader->serial = ++serials;
	if (declaration) ParseDeclaration(declaration, *shader);
	if (function) {
		UINT length = function[0] >> 16;
		shader->program.assign(function + 1, function + 1 + 4 * length);
		uint64_t hash = 0xCBF29CE484222325ull;
		for (DWORD word : shader->program) hash = (hash ^ word) * 0x100000001B3ull;
		shader->id = hash;
		shader->constantCount = ProgramConstantCount(shader->program.data(), length);
		shader->alphaFrom = ProgramAlpha(shader->program.data(), length);
	}
	*handle = NewHandle(shader, 0) | 1;
	return S_OK;
}

void __stdcall D3DDevice_DeleteVertexShader(DWORD handle) {
	VertexShaderObject * shader = (VertexShaderObject *)HandleObject(handle - 1);
	if (!shader) return;
	SettleDraws();
	ForgetHandle(handle - 1);
	if (s_vertexHandle == handle) s_vertexHandle = 2;
	if (s_gameVertexHandle == handle) s_gameVertexHandle = 2;
#ifdef __vita__
	memset((void *)s_known, 0, sizeof s_known);   // (another may get its handle)
#endif
	shader->~VertexShaderObject();
	AlignedFree(shader);
}

void __stdcall D3DDevice_SetVertexShader(DWORD handle) {
	s_gameVertexHandle = handle;
	SetVertexShaderNow(handle);
}

}  // extern "C"

static void SetVertexShaderNow(DWORD handle) {
	LATER([=](const uint8_t *) { SetVertexShaderNow(handle); });
	s_vertexHandle = handle;
	if (VertexShaderObject * shader = CurrentProgramObject())
		for (auto & [address, values] : shader->constants)
			if (address + values.size() / 4 <= 192) memcpy(s_constants[address], values.data(), values.size() * 4);
	// as the Xbox's SetVertexShader does for the fixed pipeline: the colours the vertices do not carry are white
	// diffuse and black specular, front and back, whatever SetVertexData left in those registers
	VertexShaderObject * object = CurrentProgramObject();
	if (object && !object->program.empty()) return;
	uint16_t attributes = CurrentLayout().attributes;
	static const float white[4] = { 1, 1, 1, 1 }, black[4] = { 0, 0, 0, 0 };
	if (!(attributes & 1 << 3)) memcpy(s_vertexData[3], white, 16);
	if (!(attributes & 1 << 4)) memcpy(s_vertexData[4], black, 16);
	if (!(attributes & 1 << 7)) memcpy(s_vertexData[7], white, 16);
	if (!(attributes & 1 << 8)) memcpy(s_vertexData[8], black, 16);
}

// ---- shaders on the host ------------------------------------------------------------------------------------------

// A shader that does not compile: in the log, and its source as shaderN.hlsl.
void HostShaderFailed(const std::string & source, const char * errors) {
	HostLog("shader failed:\n%.1500s", errors);
	static volatile LONG dumps;
	char name[32];
	snprintf(name, sizeof name, "shader%ld.hlsl", InterlockedIncrement(&dumps) - 1);
	if (FILE * file = fopen(name, "w")) {
		fputs(source.c_str(), file);
		fclose(file);
	}
}

// Shaders compile on worker threads, so a new one never holds up a frame: until it is ready its draws are skipped. One
// compiled before (in shaders\) is loaded at once instead, and its first draw is not lost: the boost's first frame
// lays the scene over the screen with a shader of its own, and skipping that draw left the frame black.
// The device is free threaded; the maps are shared under s_shaderLock.
static SRWLOCK s_shaderLock = SRWLOCK_INIT;
static std::unordered_map<std::string, gpu::Shader *> s_vertexShaders;
static std::unordered_map<std::string, gpu::Shader *> s_pixelShaders;
static std::vector<std::function<void()>> s_compileJobs;
static CONDITION_VARIABLE s_compileReady = CONDITION_VARIABLE_INIT;

static unsigned __stdcall CompileThread(void *) {
	for (;;) {
		AcquireSRWLockExclusive(&s_shaderLock);
		while (s_compileJobs.empty()) SleepConditionVariableSRW(&s_compileReady, &s_shaderLock, INFINITE, 0);
		std::function<void()> job = std::move(s_compileJobs.back());
		s_compileJobs.pop_back();
		ReleaseSRWLockExclusive(&s_shaderLock);
		job();
	}
}

// Called with s_shaderLock held.
static void QueueCompile(std::function<void()> job) {
	static bool started = [] {
		SYSTEM_INFO info;
		GetSystemInfo(&info);
		int threads = std::clamp((int)info.dwNumberOfProcessors - 2, 1, 8);
		for (int i = 0; i < threads; i++) {
			HANDLE thread = (HANDLE)_beginthreadex(nullptr, 0, CompileThread, nullptr, 0, nullptr);
			SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
			CloseHandle(thread);
		}
		return true;
	}();
	s_compileJobs.push_back(std::move(job));
	g_spentCount[SPENT_COMPILE]++;
	WakeConditionVariable(&s_compileReady);
}

static gpu::Shader * ShaderFor(std::unordered_map<std::string, gpu::Shader *> & shaders, const std::string & key,
                               gpu::Stage stage, uint16_t attributes, const std::function<std::string()> & write) {
	AcquireSRWLockExclusive(&s_shaderLock);
	auto it = shaders.find(key);
	if (it != shaders.end()) {
		gpu::Shader * shader = it->second;
		ReleaseSRWLockExclusive(&s_shaderLock);
		return shader;
	}
	shaders[key] = nullptr;
	std::string source = write();
	auto job = [&shaders, key, source, stage, attributes] {
		gpu::Shader * shader = g_gpu->CreateShader(stage, source, attributes);
		if (!shader) return;
		AcquireSRWLockExclusive(&s_shaderLock);
		shaders[key] = shader;
		ReleaseSRWLockExclusive(&s_shaderLock);
	};
	if (!g_gpu->ShaderCached(stage, source)) {
		QueueCompile(std::move(job));
		ReleaseSRWLockExclusive(&s_shaderLock);
		return nullptr;
	}
	ReleaseSRWLockExclusive(&s_shaderLock);
	job();
	AcquireSRWLockShared(&s_shaderLock);
	gpu::Shader * shader = shaders[key];
	ReleaseSRWLockShared(&s_shaderLock);
	return shader;
}

static gpu::Shader * VertexShaderFor(const std::string & key, uint16_t attributes, const VertexShaderObject * program,
                                     const uint32_t * fixed) {
	return ShaderFor(s_vertexShaders, key, gpu::STAGE_VERTEX, attributes, [&] {
		return program ? ProgramVertexSource(program->program.data(), (UINT)program->program.size() / 4, attributes)
		               : FixedVertexSource(fixed, attributes);
	});
}

static gpu::Shader * PixelShaderFor(const uint32_t * key) {
	static std::string name;
	name.assign((const char *)key, PIXEL_KEY_SIZE * 4);
	return ShaderFor(s_pixelShaders, name, gpu::STAGE_PIXEL, 0, [&] { return PixelSource(key, PIXEL_KEY_SIZE); });
}

// The above takes a lock and hashes a string: every draw asks, so a shader once made is found here first, by the game
// thread alone. A program's is kept with its object; the fixed pipeline's and the pixel shaders by their keys, the
// last one asked for first (most draws use the shaders of the draw before).
static uint64_t Mix(uint64_t h) {
	h ^= h >> 32;
	h *= 0x9E3779B97F4A7C15ull;
	return h ^ h >> 29;
}

static gpu::Shader * ProgramShader(VertexShaderObject * object, uint16_t attributes) {
	auto & shaders = object->shaders;
	int & count = object->shaderCount;
	for (int i = 0; i < count; i++)
		if (shaders[i].attributes == attributes) return shaders[i].shader;
	static std::string key;
	key.assign("p");
	key.append((const char *)&object->id, sizeof object->id);
	key.append((const char *)&attributes, sizeof attributes);
	gpu::Shader * shader = VertexShaderFor(key, attributes, object, nullptr);
	if (shader && count < 4) shaders[count++] = { attributes, shader };
	return shader;
}

struct FixedKey {
	uint32_t fixed[4], attributes;
	bool operator==(const FixedKey & o) const { return !memcmp(this, &o, sizeof *this); }
};
struct FixedKeyHash {
	size_t operator()(const FixedKey & k) const {
		return (size_t)Mix(Mix(Mix(k.fixed[0] | (uint64_t)k.fixed[1] << 32) ^ (k.fixed[2] | (uint64_t)k.fixed[3] << 32)) ^ k.attributes);
	}
};

static gpu::Shader * FixedShader(const uint32_t * fixed, uint16_t attributes) {
	static std::unordered_map<FixedKey, gpu::Shader *, FixedKeyHash> found;
	static FixedKey last;
	static gpu::Shader * lastShader;
	FixedKey k = { { fixed[0], fixed[1], fixed[2], fixed[3] }, attributes };
	if (lastShader && k == last) return lastShader;
	auto it = found.find(k);
	gpu::Shader * shader;
	if (it != found.end()) {
		shader = it->second;
	} else {
		static std::string key;
		key.assign("f");
		key.append((const char *)fixed, 16);
		key.append((const char *)&attributes, sizeof attributes);
		shader = VertexShaderFor(key, attributes, nullptr, fixed);
		if (!shader) return nullptr;
		found[k] = shader;
	}
	last = k;
	lastShader = shader;
	return shader;
}

// A pixel key's words past these are not used (shaders.cpp, MakePixelKey).
constexpr int PIXEL_KEY_USED = 48;
struct PixelKey {
	uint32_t words[PIXEL_KEY_USED];
	bool operator==(const PixelKey & o) const { return !memcmp(words, o.words, sizeof words); }
};
struct PixelKeyHash {
	size_t operator()(const PixelKey & k) const {
#ifdef __vita__   // (by 32 bits, which is what it multiplies at once)
		uint32_t n = 0x9E3779B9u;
		for (int i = 0; i < PIXEL_KEY_USED; i++) n = (n ^ k.words[i]) * 0x01000193u, n ^= n >> 15;
		return n;
#endif
		uint64_t h = 0;
		for (int i = 0; i < PIXEL_KEY_USED; i += 2) h = Mix(h ^ (k.words[i] | (uint64_t)k.words[i + 1] << 32));
		return (size_t)h;
	}
};

static gpu::Shader * PixelShader(const uint32_t * key) {
	static std::unordered_map<PixelKey, gpu::Shader *, PixelKeyHash> found;
	static PixelKey last;
	static gpu::Shader * lastShader;
	if (lastShader && !memcmp(key, last.words, sizeof last.words)) return lastShader;
	PixelKey k;
	memcpy(k.words, key, sizeof k.words);
	auto it = found.find(k);
	gpu::Shader * shader;
	if (it != found.end()) {
		shader = it->second;
	} else {
		shader = PixelShaderFor(key);
		if (!shader) return nullptr;
		found[k] = shader;
	}
	last = k;
	lastShader = shader;
	return shader;
}

// ---- draws ------------------------------------------------------------------------------------------------------

// The constants of the vertex shaders, as shaders.cpp declares them: what every one has, then a program's c
// registers or the fixed pipeline's. A draw sends its shader's part: a program's registers as far as it reads them,
// the fixed pipeline's matrices only when it transforms and its material and lights only when it lights.
struct VertexHeader {
	float screen[4];
	float screenView[4];
	float depthRange[4];
	float reverse[4];
	float defaults[16][4];
};

struct ProgramConstants {
	VertexHeader head;
	float c[192][4];
};

struct FixedConstants {
	VertexHeader head;
	XMatrix worldViewProjection, worldView, view, texture[4];
	XMatrix normal;   // NormalMatrix of worldView
	float materialDiffuse[4], materialAmbient[4], materialSpecular[4], materialEmissive[4];
	float materialPower[4];
	float ambient[4];
	struct { float diffuse[4], specular[4], ambient[4], position[4], direction[4], attenuation[4]; } lights[8];
};

struct PixelConstants {
	float constant0[8][4], constant1[8][4];
	float finalConstant0[4], finalConstant1[4];
	float fogColour[4], textureFactor[4], alphaReference[4];
	float textureScale[4][4];
	float bumpMatrix[4][4], bumpLuminance[4][4];
};

// One draw, as Prepare fills it in. Its constants are in s_programConstants or s_fixedConstants and s_pixelConstants,
// which the next draw overwrites: it is sent before.
struct DrawRecord {
	gpu::Draw draw;
	gpu::Texture * copyTo, * copyFrom;   // a target sampled while drawn to is sampled from a copy made first
};
static ProgramConstants s_programConstants;
static FixedConstants s_fixedConstants;
static PixelConstants s_pixelConstants;

static void Unpack(DWORD colour, float * out) {
#ifdef __vita__   // (no division: there are seventy of these in a draw whose constants changed)
	static const struct Shares { float of[256]; Shares() { for (int i = 0; i < 256; i++) of[i] = i / 255.0f; } } shares;
	out[0] = shares.of[colour >> 16 & 255], out[1] = shares.of[colour >> 8 & 255], out[2] = shares.of[colour & 255], out[3] = shares.of[colour >> 24];
	return;
#endif
	out[0] = ((colour >> 16) & 255) / 255.0f;
	out[1] = ((colour >> 8) & 255) / 255.0f;
	out[2] = (colour & 255) / 255.0f;
	out[3] = (colour >> 24) / 255.0f;
}

static float AsFloat(DWORD v) {
	float f;
	memcpy(&f, &v, 4);
	return f;
}

static XMatrix Multiply(const XMatrix & a, const XMatrix & b) {
	XMatrix r;
#ifdef __vita__   // (the compiler is told that no float is where it should be, vita/build.py, and does these one at a time)
	float32x4_t b0 = vld1q_f32(b.m[0]), b1 = vld1q_f32(b.m[1]), b2 = vld1q_f32(b.m[2]), b3 = vld1q_f32(b.m[3]);
	for (int i = 0; i < 4; i++) {
		float32x4_t row = vld1q_f32(a.m[i]);
		float32x4_t sum = vmulq_lane_f32(b0, vget_low_f32(row), 0);
		sum = vmlaq_lane_f32(sum, b1, vget_low_f32(row), 1);
		sum = vmlaq_lane_f32(sum, b2, vget_high_f32(row), 0);
		sum = vmlaq_lane_f32(sum, b3, vget_high_f32(row), 1);
		vst1q_f32(r.m[i], sum);
	}
	return r;
#endif
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 4; j++)
			r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
	return r;
}

// What Direct3D's fixed pipeline turns a normal with: the inverse of the world-view matrix's 3 x 3, transposed (the
// normal a row vector on its left). Not normalized after unless the game asks (NORMALIZENORMALS): a model drawn at a
// scale is lit by its normals' new length, as the Xbox lit it (the race markers' portraits at 0.3 have normals of
// 3.3 and are lit white; turned by the matrix itself they were 0.3 long and drawn at a third of their brightness).
static XMatrix NormalMatrix(const XMatrix & a) {
	const float (*m)[4] = a.m;
	float c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1], c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2],
	      c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
	float det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02;
	XMatrix r = {};
	r.m[3][3] = 1;
	if (det == 0) {   // flat: nothing to invert, the matrix itself as before
		for (int i = 0; i < 3; i++)
			for (int j = 0; j < 3; j++) r.m[i][j] = m[i][j];
		return r;
	}
	float k = 1 / det;
	// the cofactors over the determinant: the inverse's transpose
	r.m[0][0] = c00 * k;
	r.m[0][1] = c01 * k;
	r.m[0][2] = c02 * k;
	r.m[1][0] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * k;
	r.m[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * k;
	r.m[1][2] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * k;
	r.m[2][0] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * k;
	r.m[2][1] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * k;
	r.m[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * k;
	return r;
}

// ---- pipeline state -----------------------------------------------------------------------------------------------

static uint8_t BlendFactor(DWORD v, bool alpha) {
	switch (v) {
	case 0: return gpu::BLEND_ZERO;
	case 1: return gpu::BLEND_ONE;
	case 0x300: return alpha ? gpu::BLEND_SRC_ALPHA : gpu::BLEND_SRC_COLOR;
	case 0x301: return alpha ? gpu::BLEND_INV_SRC_ALPHA : gpu::BLEND_INV_SRC_COLOR;
	case 0x302: return gpu::BLEND_SRC_ALPHA;
	case 0x303: return gpu::BLEND_INV_SRC_ALPHA;
	case 0x304: return gpu::BLEND_DEST_ALPHA;
	case 0x305: return gpu::BLEND_INV_DEST_ALPHA;
	case 0x306: return alpha ? gpu::BLEND_DEST_ALPHA : gpu::BLEND_DEST_COLOR;
	case 0x307: return alpha ? gpu::BLEND_INV_DEST_ALPHA : gpu::BLEND_INV_DEST_COLOR;
	case 0x308: return gpu::BLEND_SRC_ALPHA_SAT;
	case 0x8001: case 0x8003: return gpu::BLEND_FACTOR;
	case 0x8002: case 0x8004: return gpu::BLEND_INV_FACTOR;
	default: return gpu::BLEND_ONE;
	}
}

static uint8_t BlendOp(DWORD v) {
	switch (v) {
	case 0x800A: return gpu::OP_SUBTRACT;
	case 0x800B: case 0xF005: return gpu::OP_REV_SUBTRACT;
	case 0x8007: return gpu::OP_MIN;
	case 0x8008: return gpu::OP_MAX;
	default: return gpu::OP_ADD;
	}
}

static uint8_t Compare(DWORD v) { return (uint8_t)(v & 7); }

// The depth is reversed: 1 at the near plane and 0 at the far one, in a buffer of floats where the card has one
// (Metal's). The Xbox's depth, 0 near and 1 far in 24 bits, has all but a few parts in ten million of its range
// behind the first hundred units, so two walls a tenth of a unit apart are one depth a thousand units away, and which
// of them is seen changes with every move of the camera: a building's windows flicker between its layers. Reversed, a
// float's own precision near 0 is where the far depths are, and the layers stay apart at any distance. A projection
// with a perspective takes clip z = a w + b, so the reversed depth times w is C w + D with C = 1 - m33 / m34 and
// D = -m43: the shaders make it from w (shaders.cpp), the fixed pipeline's and a program's alike. The comparisons turn
// with it, a clear to z is one to 1 - z, and the z bias, which the Xbox counts in steps of its 24 bits, is added by
// the shaders as that much depth (towards the viewer).
static uint8_t ReverseCompare(uint8_t f) { return f == 1 ? 4 : f == 4 ? 1 : f == 3 ? 6 : f == 6 ? 3 : f; }   // less and greater
static void ReverseDepth(float out[4]) {
	const XMatrix & p = s_transforms[TS_PROJECTION];
	bool perspective = p.m[0][2] == 0 && p.m[1][2] == 0 && p.m[0][3] == 0 && p.m[1][3] == 0 && p.m[3][3] == 0 && p.m[2][3] != 0;
	out[0] = perspective ? (float)(1.0 - (double)p.m[2][2] / p.m[2][3]) : 0;
	out[1] = perspective ? -p.m[3][2] : 0;
	out[2] = perspective;
	if (perspective && s_backdrop && g_options.drawDistance < 5000) out[0] = out[1] = 0;   // (HostBackdrop: at the far plane)
	out[3] = (float)((int32_t)D3D__RenderState[RS_ZBIAS] * 16 / 16777216.0);
}

static uint8_t StencilOp(DWORD v) {
	switch (v) {
	case 0: return gpu::STENCIL_ZERO;
	case 0x1E01: return gpu::STENCIL_REPLACE;
	case 0x1E02: return gpu::STENCIL_INCR_SAT;
	case 0x1E03: return gpu::STENCIL_DECR_SAT;
	case 0x150A: return gpu::STENCIL_INVERT;
	case 0x8507: return gpu::STENCIL_INCR;
	case 0x8508: return gpu::STENCIL_DECR;
	default: return gpu::STENCIL_KEEP;
	}
}

static void FixedState(bool hasDepth, bool programmed, gpu::Draw & r) {
	const DWORD * rs = D3D__RenderState;
	gpu::State & s = r.state;
	memset(&s, 0, sizeof s);
	s.blendEnable = rs[RS_ALPHABLENDENABLE] != 0;
	s.srcColour = BlendFactor(rs[RS_SRCBLEND], false);
	s.dstColour = BlendFactor(rs[RS_DESTBLEND], false);
	s.srcAlpha = BlendFactor(rs[RS_SRCBLEND], true);
	s.dstAlpha = BlendFactor(rs[RS_DESTBLEND], true);
	s.blendOp = BlendOp(rs[RS_BLENDOP]);
	DWORD mask = rs[RS_COLORWRITEENABLE];
	s.writeMask = (mask & (1 << 16) ? 1 : 0) | (mask & (1 << 8) ? 2 : 0) | (mask & 1 ? 4 : 0) | (mask & (1 << 24) ? 8 : 0);
	Unpack(rs[RS_BLENDCOLOR], r.blendFactor);
	s.depthEnable = hasDepth && rs[RS_ZENABLE] != 0;
	s.depthWrite = rs[RS_ZWRITEENABLE] != 0 && !s_backdrop;
	// an additive draw of the stage's own geometry (fixed function, blended onto the screen with ONE) adds light and
	// hides nothing, so it leaves the depth as it is: Skyscraper District's searchlight beams are drawn so with z
	// write on, before the chain-link floor and the buildings behind them, which then failed the depth test and were
	// missing wherever a beam was in front. A model's additive part (a vertex program) keeps its depth: the gold case
	// of a mystery tape and the shell of a graffiti soul are drawn so before their dark outline hull, which without
	// that depth covered them and left a black box
	if (!programmed && rs[RS_ALPHABLENDENABLE] && rs[RS_DESTBLEND] == 1 /* D3DBLEND_ONE */)
		s.depthWrite = 0;
	s.depthFunc = ReverseCompare(Compare(rs[RS_ZFUNC]));
	s.stencilEnable = hasDepth && rs[RS_STENCILENABLE] != 0;
	s.stencilRead = (uint8_t)rs[RS_STENCILMASK];
	s.stencilWrite = (uint8_t)rs[RS_STENCILWRITEMASK];
	s.stencilFail = StencilOp(rs[RS_STENCILFAIL]);
	s.stencilDepthFail = StencilOp(rs[RS_STENCILZFAIL]);
	s.stencilPass = StencilOp(rs[RS_STENCILPASS]);
	s.stencilFunc = Compare(rs[RS_STENCILFUNC]);
	r.stencilRef = (uint8_t)(rs[RS_STENCILREF] & 255);
	s.wireframe = rs[RS_FILLMODE] == 0x1B01;
	s.cull = rs[RS_CULLMODE] == 0x900 ? gpu::CULL_FRONT : rs[RS_CULLMODE] == 0x901 ? gpu::CULL_BACK : gpu::CULL_NONE;
	s.depthBias = 0;   // (the shaders': ReverseDepth)
}

// hd: an HD replacement (textures.cpp), larger than the game's texture: filtered, and minified through its mipmaps,
// as the original would be drawn at its own size, whatever the game's filter
static gpu::Sampler SamplerOf(int stage, bool smooth, bool hd) {
	const DWORD * t = D3D__TextureState[stage];
	auto address = [](DWORD v) -> uint8_t {
		switch (v) {
		case 2: return gpu::ADDRESS_MIRROR;
		case 3: case 5: return gpu::ADDRESS_CLAMP;
		case 4: return gpu::ADDRESS_BORDER;
		default: return gpu::ADDRESS_WRAP;
		}
	};
	gpu::Sampler s;
#ifdef __vita__   // (most draws' are those of the draw before)
	static struct Memo { DWORD of[10]; gpu::Sampler made; } memos[4];
	const DWORD of[10] = { t[TSS_MINFILTER], t[TSS_MAGFILTER], t[TSS_MIPFILTER], t[TSS_ADDRESSU], t[TSS_ADDRESSV], t[TSS_ADDRESSW],
	                       t[TSS_MIPMAPLODBIAS], t[TSS_MAXANISOTROPY], t[TSS_BORDERCOLOR], DWORD(smooth | hd << 1 | 4) };
	Memo & memo = memos[stage];
	if (!memcmp(of, memo.of, sizeof of)) return memo.made;
#endif
	memset(&s, 0, sizeof s);
	bool minLinear = smooth || t[TSS_MINFILTER] >= 2, magLinear = smooth || t[TSS_MAGFILTER] >= 2, mipLinear = t[TSS_MIPFILTER] >= 2;
	s.minLinear = minLinear;
	s.magLinear = magLinear;
	s.mipLinear = mipLinear;
	// the launcher's Anisotropic filtering: what the game smooths is filtered anisotropically (the game itself only
	// ever asks for bilinear; the Xbox could do 4x)
	s.anisotropic = t[TSS_MINFILTER] == 3 || (minLinear && g_options.anisotropy > 1);
	s.address[0] = address(t[TSS_ADDRESSU]);
	s.address[1] = address(t[TSS_ADDRESSV]);
	s.address[2] = address(t[TSS_ADDRESSW]);
	s.lodBias = std::clamp(AsFloat(t[TSS_MIPMAPLODBIAS]), -8.0f, 8.0f);
	if (!(s.lodBias == s.lodBias)) s.lodBias = 0;
	s.maxAnisotropy = (uint8_t)std::clamp<UINT>(std::max<UINT>(t[TSS_MAXANISOTROPY], g_options.anisotropy), 1, 16);
	Unpack(t[TSS_BORDERCOLOR], s.border);
	s.maxLod = t[TSS_MIPFILTER] == 0 ? 0 : 1000.0f;
	if (hd) {
		s.minLinear = s.magLinear = s.mipLinear = 1;
		s.maxLod = 1000.0f;
	}
#ifdef __vita__
	memcpy(memo.of, of, sizeof of);
	memo.made = s;
#endif
	return s;
}

// ---- drawing ------------------------------------------------------------------------------------------------------

// Where widescreen puts a draw of the 4:3 picture: in the middle, stretched across the window, or at one of its sides.
// PLACE_EXTEND, a picture across the whole width outside play: in the middle, its outer columns drawn out over the bars
// at the sides (PLACE_BAR_LEFT and _RIGHT), so a menu's backdrop reaches the edges while what is drawn on it lines up.
enum Place { PLACE_MIDDLE, PLACE_STRETCH, PLACE_EXTEND, PLACE_BAR_LEFT, PLACE_BAR_RIGHT,
             PLACE_UNKNOWN /* PlaceQuick: only the vertices tell */ };
// In play, only the HUD keeps to a side (see PlaceOf).
static const float BAR_COLUMN = 8.0f;   // the column of a picture extended over the bars, in pixels from its edge
static float s_placeMove;   // how far the draw being placed moves (a part of the title, see TitleDraw), in the target's pixels before it is narrowed
static float s_placeLow, s_placeHigh, s_placeTop, s_placeBottom;   // the extent of the last draw placed, for a dump
static float s_placeW;   // the w of the last draw placed, for a dump   // the last draw placed is 2D: in the middle, it is cut at the 4:3 picture's edges

static const char * PlaceName(int place) {
	static const char * names[] = { "middle", "stretch", "extend", "bar-left", "bar-right" };
	return place >= 0 && place < (int)(sizeof names / sizeof *names) ? names[place] : "?";
}

static std::vector<float> s_fetched;      // the vertices of the draw, one float4 an attribute
static std::vector<uint32_t> s_expanded;   // its indices, as lists

// A line of a dump: to the open report (F12) or to the log (JSRF_DUMP).
static bool s_dumpToReport;
static void out(const char * format, ...) {
	char line[2048];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof line, format, args);
	va_end(args);
	if (s_dumpToReport) fprintf(s_report, "%s\n", line);
	else HostLog("%s", line);
}

// Fills in everything but the vertices. attributes: what the vertices supply; place: where widescreen puts the draw.
// JSRF_DUMP=n (or tSECONDS): the state of every draw of that frame in the log, and each shader once as dumpNNN.hlsl. F12: the same in
// the report of the next frame (see ReportFrameEnd), without the shaders.
extern "C" int HostCurrentDrawAction(void ** vtable);   // src/JSRF/Event/HostGlue.cpp

// Whether this frame's draws are written down (JSRF_DUMP, F12): they are then drawn the long way, with their vertices
// at hand.
static bool Dumping() {
	static long frame = [] { const char * v = getenv("JSRF_DUMP"); return v && *v != 't' ? atol(v) : -1; }();
	// JSRF_DUMP=t47: the first frame begun 47 seconds after the game started
	static double after = [] { const char * v = getenv("JSRF_DUMP"); return v && *v == 't' ? atof(v + 1) : -1.0; }();
	if (after >= 0 && frame < 0 && Seconds() >= after) frame = (long)s_swapCount + 1;
	return (long)s_swapCount == frame || (s_report && (long)s_swapCount == s_reportFrame);
}

static gpu::Topology s_dumpTopology;   // of the draw being made
static void DumpDraw(const VertexShaderObject * program, const uint32_t * fixed, uint16_t attributes,
                     const uint32_t * pixelKey, Place place) {
	if (!Dumping()) return;
	bool report = s_report && (long)s_swapCount == s_reportFrame;
	s_dumpToReport = report;
	static std::map<std::string, int> written;
	auto save = [&](const std::string & source) {
		auto it = written.find(source);
		if (it != written.end()) return it->second;
		int n = (int)written.size();
		written[source] = n;
		char name[32];
		snprintf(name, sizeof name, "dump%03d.hlsl", n);
		if (FILE * file = fopen(name, "w")) {
			fputs(source.c_str(), file);
			fclose(file);
		}
		return n;
	};
	int vs = -1, ps = -1;
	if (!report) {
		vs = save(program ? ProgramVertexSource(program->program.data(), (UINT)program->program.size() / 4, attributes)
		                  : FixedVertexSource(fixed, attributes));
		ps = save(PixelSource(pixelKey, PIXEL_KEY_SIZE));
	}
	const DWORD * rs = D3D__RenderState;
	void * vtable;
	int action = HostCurrentDrawAction(&vtable);
	out("action %x vtable %p w %g", action, vtable, s_placeW);
	out("draw %s vs%d ps%d place %s x %.0f-%.0f y %.0f-%.0f attr %04x fixed %08x %08x tex %d%d%d%d light %d amb %08x tf %08x",
	        program ? "prog" : "fixed", vs, ps, PlaceName(place), s_placeLow, s_placeHigh, s_placeTop, s_placeBottom, attributes, fixed[0], fixed[3], pixelKey[4] & 0xFF, pixelKey[5] & 0xFF, pixelKey[6] & 0xFF,
	        pixelKey[7] & 0xFF, rs[RS_LIGHTING], rs[RS_AMBIENT], rs[RS_TEXTUREFACTOR]);
	XTextureInfo target = XDecodeTexture(s_renderTarget);
	out("  target %p %ux%u viewport %u %u %u %u z %g-%g", s_renderTarget ? (void *)s_renderTarget->Data : nullptr, target.width,
	        target.height, s_viewport.X, s_viewport.Y, s_viewport.Width, s_viewport.Height, s_viewport.MinZ, s_viewport.MaxZ);
	{
		// the state that decides how it lands: blending, the tests, the texture stages and what each samples, and the
		// first vertex as the game gave it
		out("  blend %u %x %x op %x | alpha test %u %x ref %u | z %u %x write %u | stencil %u %x ref %u pass %x | cull %x | write mask %x | combiners %s",
		        rs[RS_ALPHABLENDENABLE], rs[RS_SRCBLEND], rs[RS_DESTBLEND], rs[RS_BLENDOP], rs[RS_ALPHATESTENABLE],
		        rs[RS_ALPHAFUNC], rs[RS_ALPHAREF], rs[RS_ZENABLE], rs[RS_ZFUNC], rs[RS_ZWRITEENABLE], rs[RS_STENCILENABLE],
		        rs[RS_STENCILFUNC], rs[RS_STENCILREF], rs[RS_STENCILPASS], rs[RS_CULLMODE], rs[RS_COLORWRITEENABLE],
		        s_pixelShader ? "yes" : "no");
		for (int i = 0; i < 4; i++) {
			const XPixelContainer * t = s_textures[i];
			const DWORD * ts = D3D__TextureState[i];
			if (!t && ts[TSS_COLOROP] <= 1) continue;
			XTextureInfo info = t ? XDecodeTexture(t) : XTextureInfo{};
			auto it = t ? s_colourTargets.find(t->Data) : s_colourTargets.end();
			char what[96] = "none";
			if (t && it != s_colourTargets.end())
				snprintf(what, sizeof what, "render target %ux%u (drawn at %ux%u%s)", it->second->width, it->second->height,
				         it->second->hostWidth, it->second->hostHeight, it->second->wide ? ", widened" : "");
			else if (t)
				snprintf(what, sizeof what, "texture %ux%u format %x%s levels %u filter %u %u %u bias %g", info.width, info.height, info.format, info.linear ? " linear" : "", info.levels,
				         (unsigned)ts[TSS_MINFILTER], (unsigned)ts[TSS_MAGFILTER], (unsigned)ts[TSS_MIPFILTER], AsFloat(ts[TSS_MIPMAPLODBIAS]));
			out("  stage %d %s | colour %u %x %x alpha %u %x %x | address %u %u | coordinates %x transform %x | bump %g %g %g %g",
			        i, what, ts[TSS_COLOROP], ts[TSS_COLORARG1], ts[TSS_COLORARG2], ts[TSS_ALPHAOP], ts[TSS_ALPHAARG1],
			        ts[TSS_ALPHAARG2], ts[TSS_ADDRESSU], ts[TSS_ADDRESSV], ts[TSS_TEXCOORDINDEX], ts[TSS_TEXTURETRANSFORMFLAGS],
			        AsFloat(ts[TSS_BUMPENVMAT00]), AsFloat(ts[TSS_BUMPENVMAT01]), AsFloat(ts[TSS_BUMPENVMAT10]), AsFloat(ts[TSS_BUMPENVMAT11]));
			if (ts[TSS_TEXTURETRANSFORMFLAGS]) {
				const XMatrix & m = s_transforms[TS_TEXTURE0 + i];
				out("    texture matrix %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g", m.m[0][0], m.m[0][1], m.m[0][2], m.m[0][3],
				    m.m[1][0], m.m[1][1], m.m[1][2], m.m[1][3], m.m[2][0], m.m[2][1], m.m[2][2], m.m[2][3], m.m[3][0], m.m[3][1], m.m[3][2], m.m[3][3]);
			}
		}
		std::string line = "  vertex 0:";
		const float * v = s_fetched.data();
		for (int i = 0; i < 16 && !s_fetched.empty(); i++) {
			if (!(attributes & (1 << i))) continue;
			char part[96];
			snprintf(part, sizeof part, " v%d %g %g %g %g", i, v[0], v[1], v[2], v[3]);
			line += part;
			v += 4;
		}
		out("%s", line.c_str());
		// how many of what, and the colours of the vertices (each once, up to twelve)
		UINT width = 0, colour = 0;
		for (int i = 0; i < 16; i++) {
			if (!(attributes & (1 << i))) continue;
			if (i == 3) colour = width + 1;
			width += 4;
		}
		UINT count = width ? (UINT)(s_fetched.size() / width) : 0;
		line = "  colours:";
		std::vector<uint32_t> seen;
		for (UINT n = 0; colour && n < count && seen.size() < 12; n++) {
			const float * c = s_fetched.data() + (size_t)n * width + colour - 1;
			uint32_t key = (uint32_t)(c[3] * 255 + .5f) << 24 | (uint32_t)(c[0] * 255 + .5f) << 16 | (uint32_t)(c[1] * 255 + .5f) << 8 | (uint32_t)(c[2] * 255 + .5f);
			if (std::find(seen.begin(), seen.end(), key) != seen.end()) continue;
			seen.push_back(key);
			char part[12];
			snprintf(part, sizeof part, " %08x", key);
			line += part;
		}
		if (rs[RS_STENCILENABLE] && !rs[RS_SRCBLEND] && !program && rs[RS_STENCILPASS] == 0x1E02) {   // a shadow's volume, whole
			for (UINT n = 0; n < count; n++) out("  sv %g %g %g", s_fetched[(size_t)n * width], s_fetched[(size_t)n * width + 1], s_fetched[(size_t)n * width + 2]);
			line.clear();
			for (uint32_t index : s_expanded) line += " " + std::to_string(index);
			for (size_t at = 0; at < line.size(); at += 200) out("  si%s", (" " + std::to_string(at) + "|" + line.substr(at, 200)).c_str());
			line = "";
		}
		out("  topology %d, %u vertices%s", (int)s_dumpTopology, count, colour ? line.c_str() : "");
	}
	if (program) {
		const float (* c)[4] = s_programConstants.c;
		for (UINT i = 0; i < program->constantCount; i++)
			if (c[i][0] || c[i][1] || c[i][2] || c[i][3])
				out("  c%d %g %g %g %g", (int)i - 96, c[i][0], c[i][1], c[i][2], c[i][3]);
	} else {
		static const char * names[3] = { "world", "view", "projection" };
		static const int states[3] = { TS_WORLD, TS_VIEW, TS_PROJECTION };
		for (int k = 0; k < 3; k++) {
			const XMatrix & m = s_transforms[states[k]];
			out("  %s %g %g %g %g | %g %g %g %g | %g %g %g %g | %g %g %g %g", names[k], m.m[0][0], m.m[0][1],
			        m.m[0][2], m.m[0][3], m.m[1][0], m.m[1][1], m.m[1][2], m.m[1][3], m.m[2][0], m.m[2][1], m.m[2][2],
			        m.m[2][3], m.m[3][0], m.m[3][1], m.m[3][2], m.m[3][3]);
		}
	}
}

// What a texture the game set is on the host, kept while the textures and the targets stay as they are (their
// epochs): a draw's four stages are then looked up without the texture cache's table.
struct TextureMemo {
	const XPixelContainer * texture;
	size_t data;
	DWORD format, size;
	unsigned textureEpoch, targetEpoch;
	bool found;
	HostTexture host;
};
static TextureMemo s_textureMemo[1024];

extern "C" void * HostDrawActionObject(void);   // src/JSRF/Event/HostGlue.cpp
#ifdef __vita__
// The action of the draw being made: the game may be at another's by now
static struct { void * object; int id; } s_action, s_actionSent;
static void * DrawActionObject() { return s_async ? s_action.object : HostDrawActionObject(); }
#else
static void * DrawActionObject() { return HostDrawActionObject(); }
#endif

// The scene is drawn: what follows is drawn over it
extern "C" void HostEndScene(void) {
	s_wideKnown = false;
	LATER([](const uint8_t *) { HostEndScene(); });
	HdrEndScene();
	ShowAtPictureSize();
}

// A frame is done
static void NextScene() {
	s_hdrSceneDrawn = s_hdrSceneEnded = false;
	s_scaleScene = false;
}

#ifdef __vita__
// The game draws all but everything blended by its alpha and tested for it, the walls with the glass. On a chip that
// finds what is hidden before it is coloured that is dear: of a draw that blends or leaves pixels out it colours
// every one, whatever comes to lie in front. So a draw whose alpha is one all over (its texture's, its vertices', the
// constants') is drawn as what it is, a solid one: to blend it, or test it, changes nothing.
static bool s_geometryNow;   // the draw at hand is of kept geometry
static float s_colourLeast;   // the least alpha of the vertices' colours of the draw at hand
static uint16_t s_firstRow;   // its texture coordinates (bits 9 to 12) whose second number is 0 at every vertex

// The least alpha a pixel of the draw may have, as far as it is known (0 where it is not)
static float LeastAlpha(const uint32_t * key, const uint32_t fixed[4], bool transformed, uint16_t attributes, const float textures[4],
                        const VertexShaderObject * program) {
	const DWORD * rs = D3D__RenderState;
	float diffuse = attributes & 8 ? s_colourLeast : s_vertexData[3][3];
	bool known = true;
	if (program) {
		int from = program->alphaFrom;
		known = from != -2;
		diffuse = from == -1 ? 1 : from == -2 ? 0 : ((const float *)s_constants)[from & 1023] * (from & 1024 ? -1 : 1);
	}
	// (the least of the vertices' is not what each pixel has, but where it is one)
	const bool opaque[4] = { textures[0] >= 1, textures[1] >= 1, textures[2] >= 1, textures[3] >= 1 };
	if (key[0]) return CombinerAlpha(key, opaque, known && diffuse >= 1 ? 1 : NAN);
	if (!transformed && fixed[0] & FIXED_LIGHTING) {
		int source = fixed[0] & FIXED_COLORVERTEX ? fixed[3] & 3 : 0;
		if (source == 2) return 0;
		if (source != 1 || !(attributes & 8)) diffuse = s_material.Diffuse[3];
	}
	diffuse = std::clamp(diffuse, 0.0f, 1.0f);
	float current = diffuse;
	for (int stage = 0; stage < 4; stage++) {
		const uint32_t * k = key + 8 + 9 * stage;
		if (key[4 + stage] & 0xFF && textures[stage] <= 0 && key[4 + stage] & 0x100) return 0;   // (its holes are left out)
		if (!k[0]) break;
		if ((k[8] & 0xF) == 5) return 0;
		if (k[4] <= 1) continue;
		auto least = [&](uint32_t argument) -> float {
			if (argument & 0x10) return 0;
			switch (argument & 0xF) {
			case 0: return diffuse;
			case 1: return current;
			case 2: return key[4 + stage] & 0xFF ? textures[stage] : 0;
			case 3: return (rs[RS_TEXTUREFACTOR] >> 24) / 255.0f;
			default: return 0;
			}
		};
		// (a stage that reads the texture it has not got leaves the colour as it was: shaders.cpp's readsMissing)
		if (!(key[4 + stage] & 0xFF) && ((k[4] != 3 && (k[6] & 0xF) == 2) || (k[4] != 2 && (k[7] & 0xF) == 2))) continue;
		switch (k[4]) {
		case 2: current = least(k[6]); break;
		case 3: current = least(k[7]); break;
		case 4: current = least(k[6]) * least(k[7]); break;
		default: return 0;
		}
	}
	return current;
}
#endif

static bool Prepare(uint16_t attributes, Place place, DrawRecord & r) {
#ifdef __vita__
	DrawPart part(DrawPart::PREPARE);
#endif
	const DWORD * rs = D3D__RenderState;
	Bound b = CurrentTargets();

	// textures first: a target that is both drawn to and sampled is sampled from a copy
	gpu::Texture * views[4] = {};
	int dimensions[4] = {};
	float scales[4][2] = { { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 } };
	bool smooth[4] = {}, hd[4] = {}, opaque[4] = {};
	float least[4] = {};   // the least alpha of any texel
	float blur[4][2] = {};   // the blur's step on the texture, 0 for none (textureScale.zw in the pixel shader)
	for (int i = 0; i < 4; i++) {
		XPixelContainer * t = s_textures[i];
		if (!t) continue;
		TextureMemo & memo = s_textureMemo[(uint32_t)((size_t)t >> 2) * 0x9E3779B1u >> 22];
		if (memo.texture != t || memo.data != t->Data || memo.format != t->Format || memo.size != t->Size ||
		    memo.textureEpoch != g_textureEpoch || memo.targetEpoch != s_targetEpoch) {
			auto it = s_colourTargets.find(t->Data);
			if (it != s_colourTargets.end()) {
				Target * target = it->second;
				XTextureInfo info = XDecodeTexture(t);
				if (target->width == info.width && target->height == info.height) {
					if (target == b.colour) {
						if (!target->copy) {
							gpu::TextureDesc desc;
							desc.width = target->hostWidth;
							desc.height = target->hostHeight;
							desc.target = true;
							if (s_hdr) desc.format = gpu::FORMAT_FLOAT16;
							target->copy = g_gpu->CreateTexture(desc, nullptr);
						}
						r.copyTo = target->copy;
						r.copyFrom = target->texture;
						views[i] = target->copy;
					} else {
						views[i] = target->texture;
					}
					dimensions[i] = 2;
					// a target of a format without alpha (the boost's pictures of the scene are R5G6B5) reads alpha 1, as on
					// the Xbox; the host's target keeps the alpha its draws wrote, and the boost's picture, blended by its
					// texture's alpha with white, washed the screen out white
					switch (info.format) {
					case 0x03: case 0x05: case 0x07: case 0x11: case 0x1C: case 0x1E: dimensions[i] |= PIXEL_OPAQUE; break;
					}
					if (info.linear) {
						scales[i][0] = 1.0f / info.width;
						scales[i][1] = 1.0f / info.height;
					}
					// a picture of the scene is filtered, and one much smaller than the screen (the boost's 128x128 ghost of
					// the frame before, stretched over the screen) is blurred too, where point sampling drew it in blocks
					if (s_sceneTargets.count(t->Data)) {
						smooth[i] = true;
						if (info.width * 2 <= s_guestWidth) {
							blur[i][0] = 1.0f / target->hostWidth;
							blur[i][1] = 1.0f / target->hostHeight;
						}
					}
					continue;
				}
			}
			{
#ifdef __vita__
				DrawPart part(DrawPart::TEXTURES);
#endif
				memo.found = HostGetTexture(t, memo.host);
			}
			memo.texture = t;
			memo.data = t->Data;
			memo.format = t->Format;
			memo.size = t->Size;
			memo.textureEpoch = g_textureEpoch;
			memo.targetEpoch = s_targetEpoch;
		}
		if (memo.found) {
			views[i] = memo.host.texture;
			dimensions[i] = memo.host.dimension;
			scales[i][0] = memo.host.scaleU;
			scales[i][1] = memo.host.scaleV;
			hd[i] = memo.host.hd;
			least[i] = memo.host.least;
			// The stage's shades are a picture of which only the first row is read: its walls' coordinates for it are
			// how light they are, and 0. Holes further down are none of theirs.
			const DWORD * ts = D3D__TextureState[i];
			if (least[i] <= 0 && memo.host.leastRow > 0 && ts[TSS_ADDRESSV] == 3 && ts[TSS_TEXCOORDINDEX] < 4 && !ts[TSS_TEXTURETRANSFORMFLAGS] &&
			    !(CurrentProgramObject() && !CurrentProgramObject()->program.empty())) {
				int from = 9 + ts[TSS_TEXCOORDINDEX];
				if (attributes & 1 << from && s_firstRow & 1 << from) least[i] = memo.host.leastRow;
			}
			if (D3D__TextureState[i][TSS_ADDRESSU] == 4 || D3D__TextureState[i][TSS_ADDRESSV] == 4)   // (its border too)
				least[i] = std::min(least[i], (D3D__TextureState[i][TSS_BORDERCOLOR] >> 24) / 255.0f);
			opaque[i] = least[i] >= 1;
		}
	}
	gpu::Draw & d = r.draw;
	d.colour = b.colour->texture;
	d.depth = b.depth;
	for (int i = 0; i < 4; i++) d.textures[i] = views[i];
	d.viewport[0] = d.viewport[1] = 0;
	d.viewport[2] = (float)b.colour->hostWidth;
	d.viewport[3] = (float)b.colour->hostHeight;
	float wide = (b.colour->wide && place != PLACE_STRETCH) ? s_wideScale : 1.0f;
	// a picture of the scene drawn in a corner of its texture (character select's second view: 256x256 of a 512x512,
	// laid in a panel as a 4:3 picture is) is not widened: narrowed about the texture's middle, the scene moved right
	// inside its corner and left a black wedge down the panel's left side
	if (b.colour != BackTarget() && s_sceneTargets.count(s_renderTarget->Data) &&
	    (s_viewport.X != 0 || s_viewport.Y != 0 || s_viewport.Width < b.colour->width || s_viewport.Height < b.colour->height))
		wide = 1.0f;
	// x of clip space moved after the scale: the left or right edge of the 4:3 picture onto that of the window
	float shift = 0;
	if (wide < 1.0f && place == PLACE_MIDDLE) shift = s_placeMove * 2.0f / b.colour->width * wide;   // a part of the title
	// a bar: one column of pixels of the picture, a few in from its edge on that side (the outermost are often a darker
	// border), stretched across the bar
	bool bar = wide < 1.0f && (place == PLACE_BAR_LEFT || place == PLACE_BAR_RIGHT);
	if (bar) {
		const float in = 2.0f * BAR_COLUMN / b.colour->width;   // that column's distance from the edge, in clip x
		float across = (1 - wide) * b.colour->width * 0.5f;
		shift = place == PLACE_BAR_LEFT ? across * (1 - in) - 1 : 1 - across * (1 - in);
		wide = across;
	}
	{
		float sx = (float)b.colour->hostWidth / b.colour->width, sy = (float)b.colour->hostHeight / b.colour->height;
		RECT scissor = { (LONG)(s_viewport.X * sx), (LONG)(s_viewport.Y * sy),
		                       (LONG)ceilf((s_viewport.X + s_viewport.Width) * sx), (LONG)ceilf((s_viewport.Y + s_viewport.Height) * sy) };
		bool fullWidth = s_viewport.X == 0 && s_viewport.Width >= b.colour->width;
		if (bar) {
			LONG inner = (LONG)(b.colour->hostWidth * (1 - s_wideScale) * 0.5f);
			if (place == PLACE_BAR_LEFT) scissor.left = 0, scissor.right = inner;
			else scissor.left = (LONG)b.colour->hostWidth - inner, scissor.right = (LONG)b.colour->hostWidth;
		} else if (!fullWidth && wide < 1.0f) {
			float centre = b.colour->hostWidth * 0.5f, moved = centre * shift;
			scissor.left = (LONG)(centre + (scissor.left - centre) * wide + moved);
			scissor.right = (LONG)ceilf(centre + (scissor.right - centre) * wide + moved);
		}
		d.scissor = scissor;
	}

	VertexShaderObject * object = CurrentProgramObject();
	bool programmed = object && !object->program.empty();
	bool transformed = !object && (s_vertexHandle & 0xE) == 4;

	VertexHeader & head = programmed ? s_programConstants.head : s_fixedConstants.head;
	head.screen[0] = 2.0f / b.colour->width;
	head.screen[1] = 2.0f / b.colour->height;
	head.screen[2] = wide;
	head.screen[3] = shift;
	head.screenView[0] = (float)s_viewport.X;
	head.screenView[1] = (float)s_viewport.Y;
	head.screenView[2] = (float)s_viewport.Width;
	head.screenView[3] = (float)s_viewport.Height;
	head.depthRange[0] = s_viewport.MinZ;
	head.depthRange[1] = s_viewport.MaxZ;
	// screen coordinates name pixel centres: half a pixel of the target as drawn, not of the guest's 640x480, or the
	// whole picture moves down and right and leaves a gap at the top and left
	head.depthRange[2] = 1.0f / b.colour->hostWidth;
	head.depthRange[3] = 1.0f / b.colour->hostHeight;
	ReverseDepth(head.reverse);
	memcpy(head.defaults, s_vertexData, sizeof head.defaults);

	uint32_t fixed[4] = {};
	gpu::Shader * vertex;
	if (programmed) {
		// the registers the program's shader has
		UINT count = object->constantCount;
		memcpy(s_programConstants.c, s_constants, count * 16);
		if (!(s_constantMode & 0x10)) {
			// the reserved constants the compiler's viewport code reads
			float scale[4] = { s_viewport.Width * 0.5f, s_viewport.Height * -0.5f, s_viewport.MaxZ - s_viewport.MinZ, 0 };
			float offset[4] = { s_viewport.X + s_viewport.Width * 0.5f, s_viewport.Y + s_viewport.Height * 0.5f, s_viewport.MinZ, 0 };
			if (count > 58) memcpy(s_programConstants.c[58], scale, 16);
			if (count > 59) memcpy(s_programConstants.c[59], offset, 16);
		}
		d.vertexConstants = &s_programConstants;
		d.vertexConstantBytes = sizeof(VertexHeader) + count * 16;
		vertex = ProgramShader(object, attributes);
	} else {
		FixedConstants & vc = s_fixedConstants;
		d.vertexConstants = &vc;
		d.vertexConstantBytes = sizeof(VertexHeader);
		if (transformed) {
			fixed[0] = FIXED_TRANSFORMED;
		} else {
			if (rs[RS_LIGHTING]) {
				fixed[0] |= FIXED_LIGHTING;
				if (!(attributes & 4)) memcpy(head.defaults[2], s_lastNormal, 16);
			}
			if (rs[RS_NORMALIZENORMALS]) fixed[0] |= FIXED_NORMALIZE;
			if (rs[RS_COLORVERTEX]) fixed[0] |= FIXED_COLORVERTEX;
			if (rs[RS_SPECULARENABLE]) fixed[0] |= FIXED_SPECULAR;
			if (rs[RS_FOGENABLE] && rs[RS_FOGTABLEMODE]) fixed[0] |= FIXED_FOG;
			if (rs[RS_RANGEFOGENABLE]) fixed[0] |= FIXED_RANGEFOG;
			if (rs[RS_LOCALVIEWER]) fixed[0] |= FIXED_LOCALVIEWER;
			for (int s = 0; s < 4; s++) {
				DWORD index = D3D__TextureState[s][TSS_TEXCOORDINDEX];
				fixed[1] |= ((index & 7) | ((index >> 16) & 15) << 4) << (8 * s);
				DWORD flags = D3D__TextureState[s][TSS_TEXTURETRANSFORMFLAGS];
				fixed[2] |= ((flags & 7) | (flags & 0x100 ? 0x80 : 0)) << (8 * s);
			}
			d.vertexConstantBytes = offsetof(FixedConstants, materialDiffuse);
			if (rs[RS_LIGHTING]) {
				int count = 0;
				for (int i = 0; i < 32 && count < 8; i++) {
					if (!s_lightOn[i]) continue;
					const XLight & l = s_lights[i];
					auto & out = vc.lights[count];
					memcpy(out.diffuse, l.Diffuse, 16);
					memcpy(out.specular, l.Specular, 16);
					memcpy(out.ambient, l.Ambient, 16);
					memcpy(out.position, l.Position, 12);
					out.position[3] = l.Range;
					memcpy(out.direction, l.Direction, 12);
					out.attenuation[0] = l.Attenuation0;
					out.attenuation[1] = l.Attenuation1;
					out.attenuation[2] = l.Attenuation2;
					fixed[3] |= (l.Type & 3) << (8 + 2 * count);
					count++;
				}
				fixed[0] |= count << 8;
				fixed[3] |= (rs[RS_DIFFUSEMATERIALSOURCE] & 3) | (rs[RS_AMBIENTMATERIALSOURCE] & 3) << 2 |
				            (rs[RS_SPECULARMATERIALSOURCE] & 3) << 4 | (rs[RS_EMISSIVEMATERIALSOURCE] & 3) << 6;
				memcpy(vc.materialDiffuse, s_material.Diffuse, 16);
				memcpy(vc.materialAmbient, s_material.Ambient, 16);
				memcpy(vc.materialSpecular, s_material.Specular, 16);
				memcpy(vc.materialEmissive, s_material.Emissive, 16);
				vc.materialPower[0] = s_material.Power;
				Unpack(rs[RS_AMBIENT], vc.ambient);
				d.vertexConstantBytes = sizeof(FixedConstants);
			}
#ifdef __vita__
			// (made again only when a matrix was set since; the normals' only for a draw whose shader looks at its normals)
			static unsigned made, madeNormal;
			bool normals = rs[RS_LIGHTING];
			for (int s = 0; s < 4; s++) normals |= (fixed[1] >> (8 * s + 4) & 15) == 1 || (fixed[1] >> (8 * s + 4) & 15) == 3;
			if (made != s_transformEpoch) {
				made = s_transformEpoch;
				vc.worldView = Multiply(s_transforms[TS_WORLD], s_transforms[TS_VIEW]);
				vc.view = s_transforms[TS_VIEW];
				vc.worldViewProjection = Multiply(vc.worldView, s_transforms[TS_PROJECTION]);
				for (int s = 0; s < 4; s++) vc.texture[s] = s_transforms[TS_TEXTURE0 + s];
			}
			if (normals && madeNormal != s_transformEpoch) madeNormal = s_transformEpoch, vc.normal = NormalMatrix(vc.worldView);
#else
			XMatrix worldView = Multiply(s_transforms[TS_WORLD], s_transforms[TS_VIEW]);
			vc.worldView = worldView;
			vc.normal = NormalMatrix(worldView);
			vc.view = s_transforms[TS_VIEW];
			vc.worldViewProjection = Multiply(worldView, s_transforms[TS_PROJECTION]);
			for (int s = 0; s < 4; s++) vc.texture[s] = s_transforms[TS_TEXTURE0 + s];
#endif
		}
		vertex = FixedShader(fixed, attributes);
	}
	if (!vertex) return false;

#ifdef __vita__
	if (DrawPart::on) DrawPart::Turn(DrawPart::KEYS);
#endif
	uint32_t pixelKey[PIXEL_KEY_SIZE];
	MakePixelKey(pixelKey, s_pixelShader != nullptr, dimensions);
#ifdef __vita__
	// (the shadows' volumes, which only count in the stencil: they are blended so that none of their colour is left,
	// and coloured all the same, all over the screen, several deep, they were two thirds of the chip's frame. No colour is made
	// of them, and the alpha they are tested by is that of their vertices, never zero.)
	bool unseen = rs[RS_ALPHABLENDENABLE] && rs[RS_SRCBLEND] == 0 && rs[RS_DESTBLEND] == 1 && rs[RS_BLENDOP] == 0x8006 &&
	              rs[RS_STENCILENABLE] && !views[0] && !views[1] && !views[2] && !views[3];
	if (unseen) memset(pixelKey, 0, sizeof pixelKey);
	// (asked only where something hangs on it: a test, or blending)
	float alpha = unseen || (!pixelKey[1] && !rs[RS_ALPHABLENDENABLE] && !Dumping()) ? 0 : LeastAlpha(pixelKey, fixed, transformed, attributes, least, programmed ? object : nullptr) * 255;
	static const bool asked = getenv("JSRF_NOSOLID") != nullptr;   // (a test: everything as the game asks for it)
	if (asked) alpha = 0;
	// JSRF_ALPHATEST=s: the alpha test left out altogether every other s seconds, to see what it costs the chip
	static const int turns = getenv("JSRF_ALPHATEST") ? atoi(getenv("JSRF_ALPHATEST")) : 0;
	if (turns && (int)(Seconds() / turns) & 1) pixelKey[1] = 0;
	float reference = (float)(rs[RS_ALPHAREF] & 255);
	// (a test every pixel passes is left out, blended or not: it keeps the chip from what it could tell before colouring)
	if (pixelKey[1] == 8 || (pixelKey[1] == 5 && alpha >= reference + 0.51f) || (pixelKey[1] == 7 && alpha >= reference - 0.49f)) pixelKey[1] = 0;
	for (int i = 0; i < 4; i++) if (least[i] > 0) pixelKey[4 + i] &= ~0x100u;
	bool plain = rs[RS_SRCBLEND] == 0x302 && rs[RS_DESTBLEND] == 0x303 && rs[RS_BLENDOP] == 0x8006;
	if (Dumping()) {   // (a report: whether the test is left, and how much of the first texture is holes or half through)
		size_t holes = 0, half = 0, all = 0;
		if (s_textures[0]) {
			XTextureInfo info = XDecodeTexture(s_textures[0]);
			const uint32_t * p = (const uint32_t *)s_textures[0]->Data;
			size_t blocks = (size_t)(info.width / 4) * (info.height / 4);
			if (info.format == 0x0E) for (size_t i = 0; i < blocks; i++) for (int k = 0; k < 16; k++, all++) {
				unsigned v = p[i * 4 + (k >> 3)] >> (k & 7) * 4 & 15;
				holes += !v, half += v && v != 15;
			}
			if (info.format == 0x0C) for (size_t i = 0; i < blocks; i++) for (int k = 0; k < 16; k++, all++)
				holes += (p[i * 2] & 0xFFFF) <= p[i * 2] >> 16 && (p[i * 2 + 1] >> k * 2 & 3) == 3;
		}
		out("  alpha: test %s, least %.2f, textures least %.2f %.2f %.2f %.2f, first texture %.2f%% holes %.2f%% half %p", pixelKey[1] ? "LEFT" : "dropped", alpha, least[0], least[1], least[2], least[3],
		    100.0 * holes / std::max<size_t>(all, 1), 100.0 * half / std::max<size_t>(all, 1), s_textures[0] ? (void *)s_textures[0]->Data : nullptr);
	}
	bool solid = !unseen && !pixelKey[1] && !rs[RS_ALPHABLENDENABLE];
	if (!solid && !pixelKey[1] && plain && alpha >= 254.9f) solid = true;
	s_stats.solid += solid;
	// The sky's layers are blended and come first, and then most of a street is drawn over them. They are kept back
	// (gpu_vita.cpp) until something else is blended, and what is hidden of them by then is not drawn at all.
	static unsigned sceneOf;
	static bool begun;   // something of the world has been drawn in this frame
	if (sceneOf != s_swapCount) sceneOf = s_swapCount, begun = false;
	bool layer = !begun && !solid && !unseen && !programmed && !transformed && plain && rs[RS_ALPHABLENDENABLE] && rs[RS_ZENABLE] &&
	             !rs[RS_STENCILENABLE] && s_geometryNow && b.colour == BackTarget() && b.depth && !r.copyTo && !asked;
	if (!layer && views[0]) begun = true;
	d.later = layer;
#endif
	gpu::Shader * pixel = PixelShader(pixelKey);
	if (!pixel) return false;
#ifdef __vita__
	if (DrawPart::on) DrawPart::Turn(DrawPart::REST);
#endif

	// the pixel constants, made again only when what they are made from differs from the last draw's
	static struct PixelInputs {
		DWORD constants[16], finals[2], fog, factor, alphaReference, fogStart, fogEnd, fogDensity;
		DWORD bump[4][6];
		float scales[4][2], blur[4][2];
	} inputs;
	static bool made;
	PixelInputs now;
	memcpy(now.constants, &rs[RS_PSCONSTANT0], sizeof now.constants);
	now.finals[0] = rs[RS_PSFINALCONSTANT0];
	now.finals[1] = rs[RS_PSFINALCONSTANT1];
	now.fog = rs[RS_FOGCOLOR];
	now.factor = rs[RS_TEXTUREFACTOR];
	now.alphaReference = rs[RS_ALPHAREF] & 255;
	now.fogStart = rs[RS_FOGSTART];
	now.fogEnd = rs[RS_FOGEND];
	now.fogDensity = rs[RS_FOGDENSITY];
	for (int i = 0; i < 4; i++) {
		const DWORD * t = D3D__TextureState[i];
		now.bump[i][0] = t[TSS_BUMPENVMAT00];
		now.bump[i][1] = t[TSS_BUMPENVMAT10];
		now.bump[i][2] = t[TSS_BUMPENVMAT01];
		now.bump[i][3] = t[TSS_BUMPENVMAT11];
		now.bump[i][4] = t[TSS_BUMPENVLSCALE];
		now.bump[i][5] = t[TSS_BUMPENVLOFFSET];
	}
	memcpy(now.scales, scales, sizeof now.scales);
	memcpy(now.blur, blur, sizeof now.blur);
	if (!made || memcmp(&now, &inputs, sizeof now)) {
		inputs = now;
		made = true;
		PixelConstants & pc = s_pixelConstants;
		for (int i = 0; i < 8; i++) {
			Unpack(rs[RS_PSCONSTANT0 + i], pc.constant0[i]);
			Unpack(rs[RS_PSCONSTANT1 + i], pc.constant1[i]);
		}
		Unpack(rs[RS_PSFINALCONSTANT0], pc.finalConstant0);
		Unpack(rs[RS_PSFINALCONSTANT1], pc.finalConstant1);
		Unpack(rs[RS_FOGCOLOR], pc.fogColour);
		Unpack(rs[RS_TEXTUREFACTOR], pc.textureFactor);
		pc.alphaReference[0] = (float)(rs[RS_ALPHAREF] & 255);
		pc.alphaReference[1] = AsFloat(rs[RS_FOGSTART]);
		pc.alphaReference[2] = AsFloat(rs[RS_FOGEND]);
		pc.alphaReference[3] = AsFloat(rs[RS_FOGDENSITY]);
		for (int i = 0; i < 4; i++) {
			pc.textureScale[i][0] = scales[i][0];
			pc.textureScale[i][1] = scales[i][1];
			pc.textureScale[i][2] = blur[i][0];
			pc.textureScale[i][3] = blur[i][1];
			const DWORD * t = D3D__TextureState[i];
			pc.bumpMatrix[i][0] = AsFloat(t[TSS_BUMPENVMAT00]);
			pc.bumpMatrix[i][1] = AsFloat(t[TSS_BUMPENVMAT10]);
			pc.bumpMatrix[i][2] = AsFloat(t[TSS_BUMPENVMAT01]);
			pc.bumpMatrix[i][3] = AsFloat(t[TSS_BUMPENVMAT11]);
			pc.bumpLuminance[i][0] = AsFloat(t[TSS_BUMPENVLSCALE]);
			pc.bumpLuminance[i][1] = AsFloat(t[TSS_BUMPENVLOFFSET]);
		}
	}
	d.pixelConstants = &s_pixelConstants;
	d.pixelConstantBytes = sizeof s_pixelConstants;

	d.vertexShader = vertex;
	d.pixelShader = pixel;
	for (int i = 0; i < 4; i++)
		if (views[i]) d.samplers[i] = SamplerOf(i, smooth[i], hd[i]);
	FixedState(b.depth != nullptr, programmed, d);
#ifdef __vita__
	if (solid || unseen) d.state.blendEnable = 0;
	if (unseen) d.state.writeMask = 0;
#endif
	// (the game's own 2D draws in the scene, the shadows' quad over the screen, are no action's)
	s_hdrOverlay = s_hdr && s_hdrSceneDrawn && !s_hdrSceneEnded && transformed && b.colour == BackTarget() && DrawActionObject();
	s_scaleOverlay = s_scaleScene && !s_shown.target && transformed && b.colour == BackTarget() && DrawActionObject();
	DumpDraw(programmed ? object : nullptr, fixed, attributes, pixelKey, place);
	return true;
}

// One attribute of count vertices to four floats each; out advances stride floats a vertex. A loop for each format, as
// this runs for every vertex of every draw.
static void FetchAttribute(const BYTE * source, UINT sourceStride, BYTE type, float * out, UINT stride, UINT count) {
	int n = type >> 4;
	if (n > 4) n = 4;
	switch (type & 15) {
	case 2:
		if (type == 0x72) {
			for (UINT i = 0; i < count; i++, source += sourceStride, out += stride) {
				const float * f = (const float *)source;
				out[0] = f[0]; out[1] = f[1]; out[2] = 0; out[3] = f[2];
			}
		} else if (n == 3) {
			for (UINT i = 0; i < count; i++, source += sourceStride, out += stride) {
				const float * f = (const float *)source;
				out[0] = f[0]; out[1] = f[1]; out[2] = f[2]; out[3] = 1;
			}
		} else if (n == 2) {
			for (UINT i = 0; i < count; i++, source += sourceStride, out += stride) {
				const float * f = (const float *)source;
				out[0] = f[0]; out[1] = f[1]; out[2] = 0; out[3] = 1;
			}
		} else if (n == 4) {
			for (UINT i = 0; i < count; i++, source += sourceStride, out += stride) memcpy(out, source, 16);
		} else {
			for (UINT i = 0; i < count; i++, source += sourceStride, out += stride) {
				const float * f = (const float *)source;
				out[0] = n > 0 ? f[0] : 0; out[1] = 0; out[2] = 0; out[3] = 1;
			}
		}
		return;
	case 0:
		for (UINT i = 0; i < count; i++, source += sourceStride, out += stride) {
			DWORD c = *(const DWORD *)source;
			out[0] = ((c >> 16) & 255) * (1.0f / 255);
			out[1] = ((c >> 8) & 255) * (1.0f / 255);
			out[2] = (c & 255) * (1.0f / 255);
			out[3] = (c >> 24) * (1.0f / 255);
		}
		return;
	case 1:
	case 5:
	case 4: {
		// up to four signed shorts, normalised (1) or not (5), or unsigned bytes normalised (4)
		int kind = type & 15;
		for (UINT i = 0; i < count; i++, source += sourceStride, out += stride) {
			float v[4] = { 0, 0, 0, 1 };
			for (int k = 0; k < n; k++)
				v[k] = kind == 1 ? std::max(((const SHORT *)source)[k] * (1.0f / 32767), -1.0f)
				     : kind == 5 ? (float)((const SHORT *)source)[k] : source[k] * (1.0f / 255);
			out[0] = v[0]; out[1] = v[1]; out[2] = v[2]; out[3] = v[3];
		}
		return;
	}
	case 6:
		for (UINT i = 0; i < count; i++, source += sourceStride, out += stride) {
			int32_t p = *(const int32_t *)source;
			out[0] = (float)(p << 21 >> 21) * (1.0f / 1023);
			out[1] = (float)(p << 10 >> 21) * (1.0f / 1023);
			out[2] = (float)(p >> 22) * (1.0f / 511);
			out[3] = 1;
		}
		return;
	default:
		for (UINT i = 0; i < count; i++, out += stride) { out[0] = 0; out[1] = 0; out[2] = 0; out[3] = 1; }
		return;
	}
}

// Turns what Vulkan and Metal have no topology for into lists: index(i) is the vertex the i-th of the draw names.
template <class F> static gpu::Topology Expand(DWORD type, UINT count, std::vector<uint32_t> & out, F index) {
	// sized once and written through a pointer: this runs for every draw
	auto room = [&](size_t n) { out.resize(n); return out.data(); };
	switch (type) {
	case 1: case 2: case 4: case 5: case 6: {
		uint32_t * o = room(count);
		for (UINT i = 0; i < count; i++) o[i] = index(i);
		return type == 1 ? gpu::TOPOLOGY_POINTS : type == 2 ? gpu::TOPOLOGY_LINES : type == 4 ? gpu::TOPOLOGY_LINE_STRIP
			: type == 5 ? gpu::TOPOLOGY_TRIANGLES : gpu::TOPOLOGY_TRIANGLE_STRIP;
	}
	case 3: {
		uint32_t * o = room(count ? count + 1 : 0);
		for (UINT i = 0; i < count; i++) o[i] = index(i);
		if (count) o[count] = index(0);
		return gpu::TOPOLOGY_LINE_STRIP;
	}
	case 7: case 10: {
		uint32_t * o = room(count > 2 ? (size_t)(count - 2) * 3 : 0);
		for (UINT i = 2; i < count; i++, o += 3) { o[0] = index(0); o[1] = index(i - 1); o[2] = index(i); }
		break;
	}
	case 8: {
		uint32_t * o = room((size_t)(count / 4) * 6);
		for (UINT i = 0; i + 3 < count; i += 4, o += 6) {
			o[0] = index(i); o[1] = index(i + 1); o[2] = index(i + 2);
			o[3] = index(i); o[4] = index(i + 2); o[5] = index(i + 3);
		}
		break;
	}
	case 9: {
		uint32_t * o = room(count >= 4 ? (size_t)((count - 2) / 2) * 6 : 0);
		for (UINT i = 0; i + 3 < count; i += 2, o += 6) {
			o[0] = index(i); o[1] = index(i + 1); o[2] = index(i + 2);
			o[3] = index(i + 2); o[4] = index(i + 1); o[5] = index(i + 3);
		}
		break;
	}
	default:
		out.clear();
		break;
	}
	return gpu::TOPOLOGY_TRIANGLES;
}


// Where widescreen puts a 2D draw. The HUD of play is drawn from the window's edges by the game itself, each part by
// its own draw (src/JSRF/Hud/HudEdge.hpp): to the host it is drawn past the 4:3 picture's sides, as it comes. A single
// quad of one colour across the width (a fade, an event scene's bars) or the
// boost's picture of the scene over the whole screen (a flat 3D quad unprojected to the viewport's corners) is
// stretched to the window's. Everything else, menus, message boxes, text, stays 4:3 in the middle,
// as it is drawn: what the game draws beyond the 4:3 picture's edges shows in the bars.
// The HUD of play is the game's own to place (src/JSRF/Hud/HudEdge.hpp): how much wider than the 4:3 picture the
// window is on each side, on the 640x480 picture; 0 in a menu, whose pictures stay 4:3, and on a target that is not wide.
static bool WideTarget() {
	static bool wide;
#ifdef __vita__
	if (s_async && s_queued) return CurrentTargets().colour->wide;
	if (s_async && s_wideKnown) return wide;
#endif
	SettleDraws();
	s_wideKnown = true;
	return wide = CurrentTargets().colour->wide;
}
extern "C" float HostHudBar(void) {
	if (s_menu || s_wideScale >= 1.0f || !WideTarget()) return 0;
	return HudOut();
}

// The HUD hidden (H, host/input.cpp): how far aside of the picture its parts and the port's own are drawn, out of any
// window; 0 in a menu, which is not hidden
extern "C" int HostHudHidden(void);
extern "C" float HostHudAway(void) { return !s_menu && HostHudHidden() ? 8000.0f : 0; }

// And whatever is on the screen, for what the port itself draws at a side of the window (the chat, the prompt to skip an
// event scene)
extern "C" float HostWindowBar(void) {
	if (s_wideScale >= 1.0f || !WideTarget()) return 0;
	return HudOut();
}
// Where PlaceOf puts a draw of count vertices, when the state alone decides it; PLACE_UNKNOWN when it depends on where
// the vertices are. Nearly every draw of the scene is decided here: it is in the middle whatever it covers, unless it
// has no texture or draws a picture of the scene, and its vertices need not be at hand (the geometry cache) or
// transformed here.
// The title screen's animation (src/JSRF/Menu/CTitleScreen.cpp) sweeps strips across the picture and leaves them just
// outside the 4:3 picture's sides, where a wide window showed them standing for as long as the title was up. A flat
// part of the title that is wholly outside the 4:3 picture goes on outward, as it is, by its distance from the
// picture's side: TITLE_OUT of the 640 beyond that side, and it is past the window's (the nearest stands 55 out).
static const float TITLE_OUT = 40.0f;
static bool TitleDraw() {
	void * vtable;
#ifdef __vita__
	if (s_async) return s_action.id == 0x1DD9;
#endif
	return HostCurrentDrawAction(&vtable) == 0x1DD9;   // eACTID_TITLESCREEN
}

static Place PlaceQuick(UINT count) {
	s_placeMove = 0;
	if (s_wideScale >= 1.0f || !count || !CurrentTargets().colour->wide) return PLACE_MIDDLE;
	if (count <= 24 && TitleDraw()) return PLACE_UNKNOWN;
	if (count > 24) return PLACE_MIDDLE;
	if (D3D__TextureState[0][TSS_COLOROP] > 1 && s_textures[0]) {
		// textured: stretched only as a picture of the scene over the whole target
		for (int i = 0; i < 4; i++)
			if (s_textures[i] && D3D__TextureState[i][TSS_COLOROP] > 1 && s_sceneTargets.count(s_textures[i]->Data)) return PLACE_UNKNOWN;
		return PLACE_MIDDLE;
	}
	// of one colour: stretched or extended only over the whole viewport of the whole target, unlit (or lit in a menu)
	XTextureInfo target = XDecodeTexture(s_renderTarget);
	bool fullView = s_viewport.X == 0 && s_viewport.Y == 0 && s_viewport.Width >= target.width && s_viewport.Height >= target.height;
	if (!fullView) return PLACE_MIDDLE;
	bool transformed = !CurrentProgramObject() && (s_vertexHandle & 0xE) == 4;
	if (!transformed && D3D__RenderState[RS_LIGHTING] && !s_menu) return PLACE_MIDDLE;
	return PLACE_UNKNOWN;
}

static Place PlaceOf(uint16_t attributes, UINT count) {
	s_placeLow = s_placeHigh = s_placeTop = s_placeBottom = -1;
	s_placeMove = 0;
	if (s_wideScale >= 1.0f || !count || !CurrentTargets().colour->wide) return PLACE_MIDDLE;
	// what the port put at a side keeps to it; the rest is looked at only for a few quads: those across the screen may be stretched
	if (count > 24) return PLACE_MIDDLE;   // a few quads: the bars of an event scene are two in one draw
	UINT floats = 0;
	int at[16];
	for (int i = 0; i < 16; i++) {
		at[i] = attributes & (1 << i) ? (int)floats : -1;
		if (at[i] >= 0) floats += 4;
	}
	if (at[0] < 0) return PLACE_MIDDLE;
	VertexShaderObject * object = CurrentProgramObject();
	bool programmed = object && !object->program.empty();
	bool transformed = !object && (s_vertexHandle & 0xE) == 4;

	static float c[192][4];
	XMatrix all;
	if (programmed) {
		memcpy(c, s_constants, sizeof c);
		if (!(s_constantMode & 0x10)) {
			float scale[4] = { s_viewport.Width * 0.5f, s_viewport.Height * -0.5f, s_viewport.MaxZ - s_viewport.MinZ, 0 };
			float offset[4] = { s_viewport.X + s_viewport.Width * 0.5f, s_viewport.Y + s_viewport.Height * 0.5f, s_viewport.MinZ, 0 };
			memcpy(c[58], scale, 16);
			memcpy(c[59], offset, 16);
		}
	} else if (!transformed) {
		all = Multiply(Multiply(s_transforms[TS_WORLD], s_transforms[TS_VIEW]), s_transforms[TS_PROJECTION]);
	}
	float low = 1e30f, high = -1e30f, top = 1e30f, bottom = -1e30f, first = 0;
	for (UINT n = 0; n < count; n++) {
		const float * vertex = s_fetched.data() + (size_t)n * floats;
		float x, y, w;
		if (transformed) {
			x = vertex[at[0]];
			y = vertex[at[0] + 1];
			w = 1;
		} else if (programmed) {
			float v[16][4], pos[4];
			for (int i = 0; i < 16; i++) memcpy(v[i], at[i] >= 0 ? vertex + at[i] : s_vertexData[i], 16);
			RunVertexProgram(object->program.data(), (UINT)object->program.size() / 4, v, c, pos);
			x = pos[0];
			y = pos[1];
			w = pos[3];
		} else {
			const float * p = vertex + at[0];
			float cx = p[0] * all.m[0][0] + p[1] * all.m[1][0] + p[2] * all.m[2][0] + all.m[3][0];
			float cy = p[0] * all.m[0][1] + p[1] * all.m[1][1] + p[2] * all.m[2][1] + all.m[3][1];
			w = p[0] * all.m[0][3] + p[1] * all.m[1][3] + p[2] * all.m[2][3] + all.m[3][3];
			x = s_viewport.X + (cx / (w ? w : 1) + 1) * s_viewport.Width * 0.5f;
			y = s_viewport.Y + (1 - cy / (w ? w : 1)) * s_viewport.Height * 0.5f;
		}
		// a flat picture facing the screen has the same w at every corner
		if (n == 0) first = w;
		else if (fabsf(w - first) > fabsf(first) * 1e-4f) return PLACE_MIDDLE;
		low = std::min(low, x);
		high = std::max(high, x);
		top = std::min(top, y);
		bottom = std::max(bottom, y);
	}
	XTextureInfo target = XDecodeTexture(s_renderTarget);
	s_placeLow = low;
	s_placeHigh = high;
	s_placeTop = top;
	s_placeBottom = bottom;
	s_placeW = first;
	if (count <= 24 && TitleDraw() && (high <= 0 || low >= target.width)) {
		float bar = target.width * 0.5f * (1 / s_wideScale - 1);   // a side bar's width, in the target's pixels
		s_placeMove = (high <= 0 ? high : low - target.width) * bar / (TITLE_OUT * target.width / 640.0f);
		return PLACE_MIDDLE;
	}
	float edge = transformed ? 1.0f : 2.0f;
	bool across = low <= edge && high >= target.width - edge;
	bool whole = across && top <= edge && bottom >= target.height - edge;
	// a quad of one colour across the width (a fade, the bars of an event scene) is stretched to the window's, and the
	// boost's picture of the scene over the whole screen; a picture of the game's own (a menu's backdrop, a strip of
	// text) keeps its proportions
	// (a texture left set on a stage that is disabled is not drawn: one colour all the same)
	XPixelContainer * t = D3D__TextureState[0][TSS_COLOROP] > 1 ? s_textures[0] : nullptr;
	// only a flat quad over the whole target: a lit mesh across it (character select's grey backdrop, whose black backing
	// of the two pictures of the stage then stood out past the panels as black boxes) or a quad in a smaller viewport
	// (the shadows in those pictures) keeps its proportions
	bool fullView = s_viewport.X == 0 && s_viewport.Y == 0 && s_viewport.Width >= target.width && s_viewport.Height >= target.height;
	// a lit mesh over the whole screen in a menu (character select's grey backdrop) keeps its proportions in the middle
	// and its edge colour is drawn out over the bars, so the window is grey to its edges and not black at the sides
	if (!t && whole && fullView && s_menu && !transformed && D3D__RenderState[RS_LIGHTING]) return PLACE_EXTEND;
	if (!t) return across && fullView && (transformed || !D3D__RenderState[RS_LIGHTING]) ? PLACE_STRETCH : PLACE_MIDDLE;
	// the picture of the scene on any stage: the boost's ghost of the frame before is on stage 1, under its ripples
	bool scene = false;
	for (int i = 0; i < 4; i++)
		if (s_textures[i] && D3D__TextureState[i][TSS_COLOROP] > 1 && s_sceneTargets.count(s_textures[i]->Data)) scene = true;
	return whole && scene ? PLACE_STRETCH : PLACE_MIDDLE;
}

// The boost at full frame rate (src/JSRF/Event/PlayerCameraModes.cpp): the scene's picture of this frame, shrunk into
// the small picture its ripple reads the frame after, where the Xbox drew the scene into that one every other frame
// instead of into the screen's. Four bilinear taps a pixel, a box over 4x4 of the larger picture, keep it as soft as
// a scene drawn small. Each draw sets its whole state, so this one leaves none behind that matters.
extern "C" void HostShrinkScene(void * from, void * to) {
	if (!s_device || !from || !to) return;
	LATER([=](const uint8_t *) { HostShrinkScene(from, to); });
	Target * src = ColourTarget((XPixelContainer *)from), * dst = ColourTarget((XPixelContainer *)to);
	if (!src || !dst || src == dst) return;
	static gpu::Shader * vs, * ps;
	if (!vs) {
		static const char vertex[] =
			"struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n"
			"V2P main(uint id : SV_VertexID) {\n"
			"  V2P o; o.uv = float2((id << 1) & 2, id & 2); o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1); return o; }\n";
		static const char pixel[] =
			"Texture2D t : register(t0); SamplerState s : register(s0); cbuffer K : register(b1) { float4 texel; };\n"
			"struct V2P { float4 pos : SV_Position; float2 uv : TEXCOORD0; };\n"
			"float4 main(V2P i) : SV_Target {\n"
			"  float2 d = texel.xy * 0.25, uv = i.uv;\n"
			"  return 0.25 * (t.Sample(s, uv + float2(-d.x, -d.y)) + t.Sample(s, uv + float2(d.x, -d.y))\n"
			"              + t.Sample(s, uv + float2(-d.x, d.y)) + t.Sample(s, uv + float2(d.x, d.y))); }\n";
		vs = g_gpu->CreateShader(gpu::STAGE_VERTEX, vertex, 0);
		ps = g_gpu->CreateShader(gpu::STAGE_PIXEL, pixel, 0);
	}
	if (!vs || !ps) return;
	// the smaller picture's pixel, as a share of its size: the taps half of it apart
	static float texel[4];
	texel[0] = 1.0f / dst->hostWidth;
	texel[1] = 1.0f / dst->hostHeight;
	static const uint32_t indices[3] = { 0, 1, 2 };
	gpu::Draw d;
	memset(&d, 0, sizeof d);
	d.colour = dst->texture;
	d.textures[0] = src->texture;
	for (gpu::Sampler & s : d.samplers) {
		s.minLinear = s.magLinear = s.mipLinear = 1;
		s.address[0] = s.address[1] = s.address[2] = gpu::ADDRESS_CLAMP;
		s.maxLod = 1000.0f;
		s.maxAnisotropy = 1;
	}
	d.viewport[2] = (float)dst->hostWidth;
	d.viewport[3] = (float)dst->hostHeight;
	d.scissor = { 0, 0, (LONG)dst->hostWidth, (LONG)dst->hostHeight };
	d.vertexShader = vs;
	d.pixelShader = ps;
	d.state.writeMask = 15;
	d.state.depthFunc = 7;
	d.state.stencilFunc = 7;
	d.state.topology = gpu::TOPOLOGY_TRIANGLES;
	d.vertexConstants = d.pixelConstants = texel;
	d.vertexConstantBytes = d.pixelConstantBytes = sizeof texel;
	d.indices = indices;
	d.indexCount = 3;
	g_gpu->Submit(d);
}

// Draws a draw at its place: from geometry kept on the GPU, or the vertices in s_fetched (one float4 an attribute)
// through the indices in s_expanded.
static void DrawPlaced(Place place, uint16_t attributes, gpu::Topology topology, gpu::Geometry * geometry, UINT vertexCount,
                       UINT indexCount) {
	s_dumpTopology = topology;
#ifdef __vita__
	// Points are left out. A point is as big as its vertex shader says, and ours say nothing, as the other renderers
	// draw one pixel then; this chip takes whatever was left there, and the one stray point in the model of a red can
	// was a yellow square under it, of another shape with every move of the camera. (A size in the shaders would have
	// all of them compiled anew, for a pixel.)
	if (topology == gpu::TOPOLOGY_POINTS) return;
#endif
	UINT width = 0;
	for (int i = 0; i < 16; i++)
		if (attributes & (1 << i)) width += 4;
#ifdef __vita__
	s_geometryNow = geometry != nullptr;
	if (!geometry && attributes & 8) {   // (kept geometry's is known since it was kept: DrawKept)
		s_colourLeast = 1;
		for (size_t at = __builtin_popcount(attributes & 7) * 4 + 3; at < (size_t)width * vertexCount; at += width)
			s_colourLeast = std::min(s_colourLeast, s_fetched[at]);
	}
	if (!geometry) {
		s_firstRow = 0;
		for (int i = 9, offset = __builtin_popcount(attributes & 0x1FF) * 4; i <= 12; i++) {
			if (!(attributes & 1 << i)) continue;
			size_t at = offset + 1, end = (size_t)width * vertexCount;
			while (at < end && s_fetched[at] == 0) at += width;
			if (at >= end) s_firstRow |= 1 << i;
			offset += 4;
		}
	}
#endif
	// a picture extended to the edges is drawn three times: in the middle, then over each bar
	Place passes[3] = { place, PLACE_BAR_LEFT, PLACE_BAR_RIGHT };
	int count = place == PLACE_EXTEND ? 3 : 1;
	for (int i = 0; i < count; i++) {
		static DrawRecord r;
		r.copyTo = r.copyFrom = nullptr;
		// the launcher's No fog: the game's fog left off
		DWORD fog = D3D__RenderState[RS_FOGENABLE];
		if (g_options.noFog) D3D__RenderState[RS_FOGENABLE] = 0;
		bool prepared = Prepare(attributes, passes[i], r);
		D3D__RenderState[RS_FOGENABLE] = fog;
		if (!prepared) return;
		gpu::Draw & d = r.draw;
		// (a stage behind the pause screen is the scene as in play, with the scene's white: the HUD's white, set in those
		// settings, would otherwise take the whole picture with it)
		if (s_hdr && !s_hdrSceneDrawn && (!s_menu || s_stage) && d.depth && d.colour == BackTarget()->texture)
			s_hdrSceneDrawn = true;
		if (s_hdrOverlay) HdrEndScene();
		if (!s_scaleScene && !s_menu && d.depth && d.colour == BackTarget()->texture) s_scaleScene = true;
		if (s_scaleOverlay) {
			// the first of the HUD: the scene goes to the picture's size, and this draw is prepared again for it
			ShowAtPictureSize();
			if (g_options.noFog) D3D__RenderState[RS_FOGENABLE] = 0;
			prepared = Prepare(attributes, passes[i], r);
			D3D__RenderState[RS_FOGENABLE] = fog;
			if (!prepared) return;
		}
		d.geometry = geometry;
		d.vertices = geometry ? nullptr : s_fetched.data();
		d.stride = width * 4;
		d.vertexCount = vertexCount;
		d.indices = geometry ? nullptr : s_expanded.data();
		d.indexCount = indexCount;
		d.state.topology = topology;
		d.counted = s_counted && !geometry && d.depth;
		if (d.counted) d.state.depthEnable = 1, d.state.depthWrite = 0, d.state.depthFunc = 6;   // (greater or equal: ReverseDepth)
		s_stats.draws++;
		s_stats.cached += geometry != nullptr;
		s_stats.vertices += vertexCount;
		s_stats.indices += indexCount;
		s_frameStats.draws++;
		s_frameStats.kept += geometry != nullptr;
		if (!geometry) s_frameStats.streamed += vertexCount;
		if (r.copyTo) g_gpu->Copy(r.copyTo, r.copyFrom);
#ifdef __vita__
		DrawPart part(DrawPart::HAND_OVER);
		double start = s_slow || DrawPart::on ? Seconds() : 0;   // (asking the time twice a draw is a millisecond of a frame)
#else
		double start = Seconds();
#endif
		// DEBUG: JSRF_SKIP=a-b leaves out the frame's draws a to b-1 (of those drawn here)
		static long skipA = -1, skipB = -1;
		static bool skipRead = (sscanf(getenv("JSRF_SKIP") ? getenv("JSRF_SKIP") : "", "%ld-%ld", &skipA, &skipB), true);
		static DWORD skipFrame;
		static long skipIndex;
		if (skipFrame != s_swapCount) skipFrame = s_swapCount, skipIndex = 0;
		long drawIndex = skipIndex++;
		if (Dumping()) out("  (draw index %ld)", drawIndex);
		static long only = getenv("JSRF_ONLY") ? atol(getenv("JSRF_ONLY")) : -1;   // DEBUG: that draw of the scene alone
		if (!(drawIndex >= skipA && drawIndex < skipB) && (only < 0 || drawIndex == only || drawIndex < 3))
		g_gpu->Submit(d);
#ifdef __vita__
		double end = start ? Seconds() : 0;
#else
		double end = Seconds();
#endif
		s_parts.draws += end - start;
		if (s_slow) {
			s_frameStats.draw += end - start;
			if (!s_frameStats.first) {
				s_frameStats.first = start;
				QueryThreadCycleTime(GetCurrentThread(), &s_frameStats.ranAtFirst);
				s_frameStats.clockAtFirst = __rdtsc();
			}
			else s_frameStats.gap = std::max(s_frameStats.gap, start - s_frameStats.last);
			s_frameStats.last = end;
		}
	}
}

// Draws the vertices in s_fetched through the indices in s_expanded.
static void Submit(gpu::Topology topology, uint16_t attributes, UINT vertexCount) {
	if (s_expanded.empty() || !vertexCount) return;
	if (attributes & 4) {
		const UINT at = ((attributes & 1) + (attributes >> 1 & 1)) * 4;
		memcpy(s_lastNormal, &s_fetched[s_expanded.back() * (s_fetched.size() / vertexCount) + at], 16);
	}
	Place place = Dumping() ? PLACE_UNKNOWN : PlaceQuick(vertexCount);
	if (place == PLACE_UNKNOWN) place = PlaceOf(attributes, vertexCount);
	DrawPlaced(place, attributes, topology, nullptr, vertexCount, (UINT)s_expanded.size());
}

// Fetches vertices [first, first + count) of the layout; up/upStride: the memory of a Draw*UP call.
static uint16_t Fetch(UINT first, UINT count, const BYTE * up, UINT upStride) {
	const VertexLayout & layout = CurrentLayout();
	uint16_t attributes = 0;
	for (int i = 0; i < 16; i++) {
		if (!(layout.attributes & (1 << i))) continue;
		if (!up && !s_streams[layout.slot[i].stream].buffer) continue;
		attributes |= 1 << i;
	}
	UINT width = 0;
	for (int i = 0; i < 16; i++)
		if (attributes & (1 << i)) width += 4;
	s_fetched.resize((size_t)width * count);
	UINT at = 0;
	for (int i = 0; i < 16; i++) {
		if (!(attributes & (1 << i))) continue;
		const Slot & slot = layout.slot[i];
		UINT stride = up ? upStride : s_streams[slot.stream].stride;
		const BYTE * base = up ? up : (const BYTE *)s_streams[slot.stream].buffer->Data;
		FetchAttribute(base + (size_t)first * stride + slot.offset, stride, slot.type, s_fetched.data() + at, width, count);
		at += 4;
	}
	return attributes;
}

// ---- the geometry cache -----------------------------------------------------------------------------------------------
// The game draws the stage from vertex and index buffers it wrote once, with the same calls every frame. Converting
// those vertices and sending them with every draw was most of a frame's work (some 200,000 vertices a frame on 99th
// Street), so a draw that repeats is kept on the GPU: by the memory it reads (index data, vertex data of stream 0, the
// counts, the layout), once that memory was seen the same for a few frames. The memory stays the game's, which may
// write it whenever it likes, so a kept draw is drawn only while what it was made from is still there:
// - the pages of its indices and vertices were not written (host/watch.cpp; their writes are read once a frame), and
// - the first and last words of each are as they were (a write later in the same frame, which the pages only tell
//   the frame after);
// - otherwise, or in memory that is not watched, its hash is the same (a write to a neighbour on the same page).
// What changed is let go and drawn as before; what keeps changing (vertices the game animates itself) is left alone
// for a while, longer each time. What was not drawn for a while is let go too.

static uint64_t Rotate(uint64_t v, int n) { return v << n | v >> (64 - n); }

static uint64_t HashBytes(const void * data, size_t bytes) {
	const BYTE * p = (const BYTE *)data;
#ifdef __vita__   // (the below multiplies by 64 bits, which this processor does in five steps: four times 32 here, sixteen at once)
	uint32x4_t h[4] = { vdupq_n_u32(0x9E3779B9u ^ (uint32_t)bytes), vdupq_n_u32(0xC2B2AE3Du), vdupq_n_u32(0x27D4EB2Fu), vdupq_n_u32(0x165667B1u) };
	static const uint32_t lanes[4] = { 0x01000193u, 0x9E3779B1u, 0x85EBCA77u, 0xC2B2AE35u };
	uint32x4_t by = vld1q_u32(lanes);
	for (; bytes >= 64; bytes -= 64, p += 64) {
		__builtin_prefetch(p + 256);
		__builtin_prefetch(p + 288);   // (its cache's lines are of 32 bytes)
		for (int i = 0; i < 4; i++) {
			uint32x4_t x = vmulq_u32(veorq_u32(h[i], vreinterpretq_u32_u8(vld1q_u8(p + 16 * i))), by);
			h[i] = veorq_u32(x, vshrq_n_u32(x, 15));
		}
	}
	uint32_t all[16], sum[2] = { 0x9E3779B9u, 0x85EBCA77u };
	for (int i = 0; i < 4; i++) vst1q_u32(all + 4 * i, h[i]);
	auto add = [&](uint32_t w) {
		sum[0] = (sum[0] ^ w) * 0x01000193u, sum[0] ^= sum[0] >> 15;
		sum[1] = (sum[1] + w) * 0x9E3779B1u, sum[1] ^= sum[1] >> 13;
	};
	for (uint32_t w : all) add(w);
	for (; bytes >= 4; bytes -= 4, p += 4) { uint32_t w; memcpy(&w, p, 4); add(w); }
	uint32_t last = 0;
	memcpy(&last, p, bytes);
	add(last);
	return (uint64_t)sum[0] << 32 | sum[1];
#endif
	uint64_t a = 0x9E3779B97F4A7C15ull ^ bytes, b = 0xC2B2AE3D27D4EB4Full, c = 0x165667B19E3779F9ull, d = 0x27D4EB2F165667C5ull;
	for (; bytes >= 32; bytes -= 32, p += 32) {
		uint64_t w[4];
		memcpy(w, p, 32);
		a = Rotate((a ^ w[0]) * 0x9FB21C651E98DF25ull, 29);
		b = Rotate((b ^ w[1]) * 0xD6E8FEB86659FD93ull, 31);
		c = Rotate((c ^ w[2]) * 0xFF51AFD7ED558CCDull, 27);
		d = Rotate((d ^ w[3]) * 0xC4CEB9FE1A85EC53ull, 33);
	}
	for (; bytes >= 8; bytes -= 8, p += 8) {
		uint64_t w;
		memcpy(&w, p, 8);
		a = Rotate((a ^ w) * 0x9FB21C651E98DF25ull, 29);
	}
	uint64_t tail = 0;
	memcpy(&tail, p, bytes);
	a ^= tail;
	return Mix(a ^ Mix(b ^ Mix(c ^ Mix(d))));
}

#ifdef __vita__
// Nothing keeps track of the writes to memory here (watch.cpp has only Windows' way), and to hash all a frame draws, a
// hundred thousand vertices, is a good part of the frame. So what was found the same SURE times running is hashed one
// frame in EVERY, each thing in a frame of its own, and looked at in some places in the others: Sample.
constexpr uint8_t SURE = 8;
constexpr unsigned EVERY = 64;
uint64_t HostHashBytes(const void * data, size_t bytes) { return HashBytes(data, bytes); }   // (textures.cpp)
static uint64_t Sample(const void * data, size_t bytes) {
	const BYTE * p = (const BYTE *)data;
	uint32_t h = 0x9E3779B9u ^ (uint32_t)bytes, w = 0;
	if (bytes < 64) {
		for (size_t i = 0; i + 4 <= bytes; i += 4) memcpy(&w, p + i, 4), h = (h ^ w) * 0x01000193u, h ^= h >> 15;
		return h;
	}
	size_t step = (bytes - 8) / 15 & ~(size_t)3;
	for (int i = 0; i < 16; i++) {
		const BYTE * at = i < 15 ? p + i * step : p + ((bytes - 8) & ~(size_t)3);
		for (int k = 0; k < 8; k += 4) memcpy(&w, at + k, 4), h = (h ^ w) * 0x01000193u, h ^= h >> 15;
	}
	return h;
}
#else
// The first and last eight bytes.
static uint64_t Sample(const void * data, size_t bytes) {
	uint64_t first = 0, last = 0;
	if (bytes >= 8) {
		memcpy(&first, data, 8);
		memcpy(&last, (const BYTE *)data + bytes - 8, 8);
	} else {
		memcpy(&first, data, bytes);
	}
	return first * 0x9E3779B97F4A7C15ull ^ Rotate(last, 32);
}
#endif

uint32_t HostWatchGeneration(const void * data, SIZE_T bytes);   // host/watch.cpp

struct GeometryKey {
	size_t indices, vertices;   // the game's index data (0 for a draw without) and the data of stream 0
	uint64_t layout;           // the vertex shader object (its serial, odd) or the FVF (even)
	UINT count, first;         // the indices (or vertices) drawn; the first vertex, or the base of the indices
	UINT stride, type;
	bool operator==(const GeometryKey & o) const { return !memcmp(this, &o, sizeof *this); }
};
struct GeometryKeyHash {
	size_t operator()(const GeometryKey & k) const {
#ifdef __vita__
		uint32_t n = 0x9E3779B9u;
		for (uint32_t w : { (uint32_t)k.indices, (uint32_t)k.vertices, (uint32_t)k.layout, (uint32_t)k.count, (uint32_t)k.first, (uint32_t)(k.stride << 8 | k.type) })
			n = (n ^ w) * 0x01000193u, n ^= n >> 15;
		return n;
#endif
		uint64_t h = Mix(k.indices ^ Mix(k.vertices));
		h = Mix(h ^ k.layout);
		h = Mix(h ^ (k.count | (uint64_t)k.first << 32));
		return (size_t)Mix(h ^ (k.stride | (uint64_t)k.type << 32));
	}
};
struct GeometryEntry {
	gpu::Geometry * geometry = nullptr;
	uint64_t indexHash = 0, vertexHash = 0, sample = 0;
	uint32_t indexWritten = 0, vertexWritten = 0;   // the generations of their pages (HostWatchGeneration)
	UINT low = 0, vertexCount = 0, indexCount = 0, bytes = 0;
	uint16_t attributes = 0;
	uint8_t topology = 0;
	uint8_t stable = 0;     // the frames in a row it was seen the same
	uint8_t changes = 0;    // the times it was found changed
	uint8_t same = 0;       // the times running its hashes were found the same (SURE)
	bool seen = false;      // its hashes are of a draw
	uint32_t tag = 0;       // under what it is told to be unchanging (HowToDraw), 0: it was not yet
	uint16_t slot = 0;
	float colourLeast = 0;  // the least alpha of its vertices' colours
	float lastNormal[4] = {};   // the last one's normal, if they have any (s_lastNormal)
	DWORD locks = 0;        // the times its vertex buffer had been locked when it was last compared (Locks)
	uint16_t firstRow = 0;  // and which of their texture coordinates keep to the first row (s_firstRow)
	unsigned seenFrame = 0;
	unsigned frame = 0;     // the frame it was last drawn
	unsigned retry = 0;     // the frame it is looked at again, after changing too often
};
static std::unordered_map<GeometryKey, GeometryEntry, GeometryKeyHash> s_geometry;
static unsigned s_drawFrame = 1;
static size_t s_geometryBytes;
constexpr UINT KEEP_A_FRAME = 2 << 20;   // the bytes of geometry newly kept in one frame, about: a stage coming into view is kept over a few
static UINT s_keepRoom = KEEP_A_FRAME;
#ifdef __vita__
// A draw queued with its vertices and indices (DrawCopy): it goes by where they are in the game's memory, as any, but
// what is read of them is the copy, the game being free to write there by now. vertices: from the lowest, low, on
static struct Given { const BYTE * vertices; const WORD * indices; UINT low, count; } s_given;
#endif
static GeometryEntry * s_watching;      // the entry of the draw being drawn the long way, for Watch

static size_t GeometryKept() { return s_geometryBytes; }

#ifdef __vita__
// What the draws' thread knows not to change (SURE of it), for the game's to look up: a mark of each key, in a table by
// another part of its hash. The key is the game's: the shader by its handle. (With one place for each some twenty of a
// street's five hundred took another's, and for each of them the two threads waited for each other.)
static uint32_t KnownAs(DWORD type, UINT count, const WORD * indices, UINT first, size_t vertices, UINT stride, DWORD shader, uint16_t & slot) {
	uint32_t a = 0x9E3779B9u, b = 0x85EBCA77u;
	for (uint32_t w : { (uint32_t)(size_t)indices, (uint32_t)vertices, (uint32_t)shader, (uint32_t)count, (uint32_t)first, (uint32_t)(stride << 8 | type) }) {
		a = (a ^ w) * 0x01000193u, a ^= a >> 15;
		b = (b + w) * 0x9E3779B1u, b ^= b >> 13;
	}
	slot = b & 4095;
	return a | 1;
}
static bool Known(uint32_t tag, uint16_t slot) {
	const volatile uint32_t * set = s_known[slot];
	return set[0] == tag || set[1] == tag || set[2] == tag || set[3] == tag;
}
static void MakeKnown(uint32_t tag, uint16_t slot) {
	if (Known(tag, slot)) return;
	for (volatile uint32_t & place : s_known[slot])
		if (!place) { place = tag; return; }
	s_known[slot][tag >> 8 & 3] = tag;
}
static void Forget(GeometryEntry & e) {
	if (!e.tag) return;
	for (volatile uint32_t & place : s_known[e.slot])
		if (place == e.tag) place = 0;
}
#endif

static void Drop(GeometryEntry & e) {
#ifdef __vita__
	Forget(e);
#endif
	g_gpu->Release(e.geometry);
	e.geometry = nullptr;
	s_geometryBytes -= e.bytes;
	e.bytes = 0;
}

// What changed too often is left alone: for a second (of 240 Hz frames) the first time, to half a minute.
static void Changed(GeometryEntry & e) {
#ifdef __vita__
	Forget(e);
#endif
	e.stable = 0;
	e.same = 0;
	e.seen = false;
	if (e.changes < 255) e.changes++;
	if (e.changes >= 3) e.retry = s_drawFrame + (240u << std::min(e.changes - 3, 5));
}

// The end of a frame: now and then, what was not drawn for a while is let go (sooner when a lot is kept).
static void GeometryFrame() {
	s_drawFrame++;
	s_keepRoom = KEEP_A_FRAME;
	if (s_drawFrame % 512) return;
	unsigned age = s_geometryBytes > (768u << 20) ? 512 : 8192;
	for (auto it = s_geometry.begin(); it != s_geometry.end();) {
		GeometryEntry & e = it->second;
		if (s_drawFrame - e.frame > age) {
			if (e.geometry) Drop(e);
			it = s_geometry.erase(it);
		} else {
			++it;
		}
	}
}

// Draws count indices (or, without indices, vertices from first) of the streams from the cache, if the draw is kept
// and what it was made from is still in the game's memory. If not it is drawn the long way, and s_watching is its
// entry for Watch to look at after.
static bool DrawKept(DWORD type, UINT count, const WORD * indices, UINT first) {
	s_watching = nullptr;
#ifdef __vita__
	DrawPart part(DrawPart::OTHER);
#endif
	if (Dumping()) return false;
	const VertexLayout & layout = CurrentLayout();
	const XResource * buffer = s_streams[0].buffer;
	UINT stride = s_streams[0].stride;
	if (layout.streams != 1 || !buffer || !stride) return false;
#ifdef __vita__
	if (Rewritten(buffer)) return false;
#endif
	const WORD * content = indices;   // where the indices are read
	GeometryKey key = { (size_t)indices, buffer->Data, (s_vertexHandle & 1) ? CurrentProgramObject()->serial << 1 | 1 : (uint64_t)s_vertexHandle << 1,
	                    count, first, stride, type };
	GeometryEntry & e = s_geometry[key];
	e.frame = s_drawFrame;
	if (!e.geometry) {
		if (e.retry <= s_drawFrame) s_watching = &e;
		return false;
	}
	const BYTE * vertices = (const BYTE *)(size_t)buffer->Data + (size_t)(first + e.low) * stride;
	size_t vertexBytes = (size_t)e.vertexCount * stride, indexBytes = (size_t)count * 2;
#ifdef __vita__
	if (s_given.vertices) {
		if (e.low != s_given.low || e.vertexCount != s_given.count) {   // (its indices are others)
			Drop(e);
			Changed(e);
			if (e.retry <= s_drawFrame) s_watching = &e;
			return false;
		}
		vertices = s_given.vertices;
		if (indices) content = s_given.indices;
	}
#endif
#ifdef __vita__
	// (even Sample's places are dear, each a line of memory the cache has not got: what is SURE is sampled in every
	// fourth frame, each thing in a frame of its own)
	uint32_t turn = s_drawFrame + ((uint32_t)(size_t)&e * 0x9E3779B1u >> 16);
	const DWORD locks = Locks(buffer);
	bool rests = e.same >= SURE && turn % 4 && locks == e.locks;
#else
	const bool rests = false;
#endif
	uint32_t indexWritten = rests ? e.indexWritten : content ? HostWatchGeneration(content, indexBytes) : 1;
	uint32_t vertexWritten = rests ? e.vertexWritten : HostWatchGeneration(vertices, vertexBytes);
	uint64_t sample = rests ? e.sample : Sample(vertices, vertexBytes) ^ (content ? Sample(content, indexBytes) * 3 : 0);
	bool look = !rests && ( !indexWritten || !vertexWritten || indexWritten != e.indexWritten || vertexWritten != e.vertexWritten || sample != e.sample);
#ifdef __vita__
	if (sample == e.sample && e.same >= SURE && turn % EVERY) look = false;
	if (locks != e.locks) look = true;
#endif
	if (look) {
#ifdef __vita__
		DrawPart part(DrawPart::HASH);
#endif
		if ((content && HashBytes(content, indexBytes) != e.indexHash) || HashBytes(vertices, vertexBytes) != e.vertexHash) {
#ifdef __vita__
			if (s_queued && !s_given.vertices) {
				// (written since, perhaps right now by the game: it is not read again here. What is kept of it is drawn
				// once more, and from the next frame on the game's thread draws it.)
				Place place = PlaceQuick(e.vertexCount);
				s_colourLeast = e.colourLeast;
				s_firstRow = e.firstRow;
				if (place != PLACE_UNKNOWN) DrawPlaced(place, e.attributes, (gpu::Topology)e.topology, e.geometry, e.vertexCount, e.indexCount);
				Drop(e);
				Changed(e);
				return true;
			}
#endif
			Drop(e);
			Changed(e);
			if (e.retry <= s_drawFrame) s_watching = &e;
			return false;
		}
		e.indexWritten = indexWritten;
		e.vertexWritten = vertexWritten;
		e.sample = sample;
#ifdef __vita__
		e.locks = locks;
#endif
		if (e.same < 255) e.same++;
	}
#ifdef __vita__
	if (s_async && e.same >= SURE) {
		if (!e.tag) e.tag = KnownAs(type, count, indices, first, buffer->Data, stride, s_vertexHandle, e.slot);
		MakeKnown(e.tag, e.slot);
	}
#endif
	if (e.attributes & 4) memcpy(s_lastNormal, e.lastNormal, 16);
	Place place = PlaceQuick(e.vertexCount);
	if (place == PLACE_UNKNOWN) return false;   // its place depends on its vertices: the long way
#ifdef __vita__
	s_colourLeast = e.colourLeast;
	s_firstRow = e.firstRow;
#endif
	DrawPlaced(place, e.attributes, (gpu::Topology)e.topology, e.geometry, e.vertexCount, e.indexCount);
	return true;
}

// After a draw went the long way: its entry is given what was drawn, and once that was the same for a few frames the
// vertices and indices just made (s_fetched, s_expanded) are kept. low: the first vertex the indices name.
static void Watch(GeometryEntry & e, const WORD * indices, UINT count, UINT first, UINT low, UINT vertexCount, uint16_t attributes,
                  gpu::Topology topology) {
	if (s_expanded.empty() || !vertexCount || !attributes) return;
	struct Timed {
		double start = s_slow ? Seconds() : 0;
		~Timed() { if (s_slow) s_frameStats.watch += Seconds() - start; }
	} timed;
	UINT stride = s_streams[0].stride;
	const BYTE * vertices = (const BYTE *)(size_t)s_streams[0].buffer->Data + (size_t)(first + low) * stride;
#ifdef __vita__
	if (s_given.vertices) vertices = s_given.vertices;
#endif
	size_t vertexBytes = (size_t)vertexCount * stride, indexBytes = (size_t)count * 2;
	// the pages' generations before the memory is read: a write after is seen
	uint32_t indexWritten = indices ? HostWatchGeneration(indices, indexBytes) : 1;
	uint32_t vertexWritten = HostWatchGeneration(vertices, vertexBytes);
	uint64_t indexHash = indices ? HashBytes(indices, indexBytes) : 0, vertexHash = HashBytes(vertices, vertexBytes);
	if (e.seen && indexHash == e.indexHash && vertexHash == e.vertexHash) {
		if (e.seenFrame != s_drawFrame && e.stable < 255) e.stable++;
	} else {
		if (e.seen) Changed(e);
		e.indexHash = indexHash;
		e.vertexHash = vertexHash;
		e.seen = e.retry <= s_drawFrame;
	}
	e.seenFrame = s_drawFrame;
	if (e.stable < 2 || !s_keepRoom) return;
	UINT width = 0;
	for (int i = 0; i < 16; i++)
		if (attributes & (1 << i)) width += 4;
	UINT bytes = (UINT)(s_fetched.size() + s_expanded.size()) * 4;
	e.geometry = g_gpu->CreateGeometry(s_fetched.data(), width * 4, vertexCount, s_expanded.data(), (UINT)s_expanded.size());
	if (!e.geometry) return;
#ifdef __vita__
	e.colourLeast = attributes & 8 ? s_colourLeast : 0;   // (of the draw just made from the same)
	e.firstRow = s_firstRow;
#endif
	s_keepRoom -= std::min(s_keepRoom, bytes);
	s_frameStats.made++;
	s_geometryBytes += bytes;
	e.bytes = bytes;
	e.indexWritten = indexWritten;
	e.vertexWritten = vertexWritten;
	e.sample = Sample(vertices, vertexBytes) ^ (indices ? Sample(indices, indexBytes) * 3 : 0);
	memcpy(e.lastNormal, s_lastNormal, 16);
#ifdef __vita__
	e.locks = Locks(s_streams[0].buffer);
#endif
	e.low = low;
	e.vertexCount = vertexCount;
	e.indexCount = (UINT)s_expanded.size();
	e.attributes = attributes;
	e.topology = (uint8_t)topology;
}

static void DrawIndices(DWORD type, UINT count, const WORD * indices, UINT base, const BYTE * up, UINT stride) {
	if (!count) return;
	GeometryEntry * watching = nullptr;
	if (!up) {
		if (DrawKept(type, count, indices, base)) return;
		watching = s_watching;
	}
#ifdef __vita__
	DrawPart part(DrawPart::FETCH);
	if (!up && s_given.vertices) {
		indices = s_given.indices;
		stride = s_streams[0].stride;
		up = s_given.vertices - size_t(base + s_given.low) * stride;
	}
#endif
	UINT low = 0xFFFFFFFF, high = 0;
	for (UINT i = 0; i < count; i++) {
		low = std::min<UINT>(low, indices[i]);
		high = std::max<UINT>(high, indices[i]);
	}
	UINT vertices = high - low + 1;
	uint16_t attributes = Fetch(base + low, vertices, up, stride);
	gpu::Topology topology = Expand(type, count, s_expanded, [&](UINT i) { return (uint32_t)(indices[i] - low); });
	Submit(topology, attributes, vertices);
	if (watching) Watch(*watching, indices, count, base, low, vertices, attributes, topology);
}

// Immediate mode (Begin, SetVertexData, End): every vertex carries all sixteen registers; the ones set inside the
// brackets or part of the vertex shader's declaration are sent.
#ifdef __vita__
static unsigned s_draws, s_drawsHere, s_drawsCopied;   // of the queue's frames, since last said: queued, made by the game's thread, queued with their vertices
static uint32_t s_waitedAtEnd;   // microseconds, of the queue's waited

// The game's states as of the next draw, as far as they are not those of the last
static void SendState() {
	static struct { uint16_t at[RS_MAX + 128]; DWORD to[RS_MAX + 128]; } news;
	UINT count = 0;
	auto compare = [&](const DWORD * game, DWORD * sent, UINT words, UINT from) {
		for (UINT i = 0; i < words; i += 8) {
			const UINT end = std::min(i + 8, words);
			DWORD other = 0;
			for (UINT k = i; k < end; k++) other |= game[k] ^ sent[k];
			if (!other) continue;
			for (UINT k = i; k < end; k++)
				if (game[k] != sent[k]) news.at[count] = uint16_t(from + k), news.to[count++] = sent[k] = game[k];
		}
	};
	compare(s_gameRender, s_sentRender, RS_MAX, 0);
	compare(&s_gameTexture[0][0], &s_sentTexture[0][0], 128, RS_MAX);
	if (count) {
		struct Change { DWORD at, to; } list[RS_MAX + 128];
		for (UINT i = 0; i < count; i++) list[i] = { news.at[i], news.to[i] };
		s_queue.Put([count](const uint8_t * p) {
			const Change * c = (const Change *)p;
			for (UINT i = 0; i < count; i++)
				if (c[i].at < RS_MAX) s_drawRender[c[i].at] = c[i].to;
				else (&s_drawTexture[0][0])[c[i].at - RS_MAX] = c[i].to;
		}, list, count * sizeof(Change));
	}
	void * object = HostDrawActionObject();
	if (object != s_actionSent.object) {
		void * vtable;
		s_actionSent = { object, HostCurrentDrawAction(&vtable) };
		s_queue.Put([action = s_actionSent](const uint8_t *) { s_action = action; });
	}
	s_draws++;
}

// Until all that is queued is done; then the game's thread may do itself what the queue's did, with the states as they are
static void SettleDraws() {
	if (!s_async || s_queued) return;
	static const SceUID game = sceKernelGetThreadId();   // (the first to come here is the game's: ChooseQueue)
	if (sceKernelGetThreadId() != game) { if (!s_queue.Mine()) s_queue.WaitElsewhere(); return; }
	s_queue.Wait();
	memcpy(s_drawRender, s_gameRender, sizeof s_drawRender);
	memcpy(s_sentRender, s_gameRender, sizeof s_sentRender);
	memcpy(s_drawTexture, s_gameTexture, sizeof s_drawTexture);
	memcpy(s_sentTexture, s_gameTexture, sizeof s_sentTexture);
	void * vtable;
	s_action = { HostDrawActionObject(), 0 };
	if (s_action.object) s_action.id = HostCurrentDrawAction(&vtable);
	s_actionSent = s_action;
}

static void RestQueue() {
	const uint32_t waited = s_queue.waited;
	SettleDraws();
	s_waitedAtEnd += s_queue.waited - waited;
	s_async = false;
	g_drawRender = s_gameRender;
	g_drawTexture = s_gameTexture;
}

// Whether the next frame's calls are queued, after a frame is presented
static void ChooseQueue() {
	static const bool wanted = !getenv("JSRF_DRAWTHREAD") || atoi(getenv("JSRF_DRAWTHREAD"));
	static const bool dumped = getenv("JSRF_DUMP") || getenv("JSRF_SKIP") || getenv("JSRF_ONLY");
	s_wideKnown = false;
	if (!wanted) return;
	const bool now = !dumped && !s_report && s_queue.Start();
	static bool said;
	if (now && !said) {
		said = true;
		HostLog("the draws have a thread of their own");
		sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);   // (the draws' is on 2)
	}
	s_async = now;
	g_drawRender = now ? s_drawRender : s_gameRender;
	g_drawTexture = now ? s_drawTexture : s_gameTexture;
	if (now) SettleDraws();
#ifndef PORT_RELEASE
	static double last;
	static unsigned frames;
	frames++;
	if (Seconds() - last < 2) return;
	if (last && now) HostLog("   the draws' thread: %.1f ms a frame, the game waited for it %.1f, %.1f of it at the end; %u draws queued, %u of them with their vertices, %.1f made by the game's",
		s_queue.busy / 1e3 / frames, s_queue.waited / 1e3 / frames, s_waitedAtEnd / 1e3 / frames, s_draws / frames, s_drawsCopied / frames, s_drawsHere / double(frames));
	last = Seconds(), frames = s_draws = s_drawsHere = s_drawsCopied = 0, s_queue.busy = s_queue.waited = s_waitedAtEnd = 0;
#endif
}

extern "C" void __stdcall D3DDevice_DrawVertices(DWORD type, UINT first, UINT count);
extern "C" void __stdcall D3DDevice_DrawVerticesUP(DWORD type, UINT count, const BYTE * data, UINT stride);

// How a draw is made: by the queue from the game's own memory, when it is known that what it reads there keeps the same;
// by the queue from a copy, of which it also learns whether it does (s_given); or, when it is of more than one stream or
// too large to copy, by the game's thread, the queue being waited for.
enum How { FROM_GAMES, FROM_COPY, HERE };
static How HowToDraw(DWORD type, UINT count, const WORD * indices, UINT first) {
	if (!s_gameStream.buffer || !s_gameStream.stride) return HERE;
	uint16_t slot;
	uint32_t tag = KnownAs(type, count, indices, first, s_gameStream.buffer->Data, s_gameStream.stride, s_gameVertexHandle, slot);
	if (!Rewritten(s_gameStream.buffer) && Known(tag, slot)) return FROM_GAMES;
	return s_moreStreams ? HERE : FROM_COPY;
}

static void DrawIndices(DWORD type, UINT count, const WORD * indices, UINT base, const BYTE * up, UINT stride);

// Queued with a copy of the indices and of the vertices they reach; false when that is too much
static bool DrawCopy(DWORD type, UINT count, const WORD * indices, UINT first) {
	const UINT stride = s_gameStream.stride;
	UINT low = 0, high = count - 1;
	if (indices) {
		low = 0xFFFF, high = 0;
		for (UINT i = 0; i < count; i++) low = std::min<UINT>(low, indices[i]), high = std::max<UINT>(high, indices[i]);
	}
	const size_t indexBytes = indices ? (count * 2 + 15) & ~15u : 0, vertexBytes = size_t(high - low + 1) * stride;
	if (indexBytes + vertexBytes > DrawQueue::MOST / 2) return false;
	static std::vector<BYTE> both;
	if (both.size() < indexBytes + vertexBytes) both.resize(indexBytes + vertexBytes);
	if (indices) memcpy(both.data(), indices, count * 2);
	memcpy(both.data() + indexBytes, (const BYTE *)(size_t)s_gameStream.buffer->Data + size_t(first + low) * stride, vertexBytes);
	SendState();
	s_drawsCopied++;
	s_queue.Put([=, vertexCount = high - low + 1](const uint8_t * copy) {
		s_given = { copy + indexBytes, indices ? (const WORD *)copy : nullptr, low, vertexCount };
		if (indices) DrawIndices(type, count, indices, first, nullptr, 0);
		else D3DDevice_DrawVertices(type, first, count);
		s_given = {};
	}, both.data(), uint32_t(indexBytes + vertexBytes));
	return true;
}
#endif

static DWORD s_immediateType;
static std::vector<float> s_immediate;
static uint16_t s_immediateSet;

static void SetVertexData(INT index, float a, float b, float c, float d) {
	LATER([=](const uint8_t *) { SetVertexData(index, a, b, c, d); });
	int reg = index == -1 ? 0 : index;
	if (reg < 0 || reg > 15) return;
	float * v = s_vertexData[reg];
	v[0] = a; v[1] = b; v[2] = c; v[3] = d;
	if (reg == 2) memcpy(s_lastNormal, v, 16);
	if (s_immediateType) {
		s_immediateSet |= 1 << reg;
		if (index == -1 || index == 0)
			s_immediate.insert(s_immediate.end(), &s_vertexData[0][0], &s_vertexData[0][0] + 64);
	}
}

extern "C" {

void __stdcall D3DDevice_DrawVertices(DWORD type, UINT first, UINT count) {
	if (!count) return;
#ifdef __vita__
	if (s_async && !s_queued) {
		const How how = HowToDraw(type, count, nullptr, first);
		if (how == FROM_COPY && DrawCopy(type, count, nullptr, first)) return;
		if (how == FROM_GAMES) {
			SendState();
			s_queue.Put([=](const uint8_t *) { D3DDevice_DrawVertices(type, first, count); });
			return;
		}
		SettleDraws();
		s_drawsHere++;
	}
#endif
	if (DrawKept(type, count, nullptr, first)) return;
	GeometryEntry * watching = s_watching;
	const BYTE * up = nullptr;
	UINT stride = 0;
#ifdef __vita__
	if (s_given.vertices) {
		stride = s_streams[0].stride;
		up = s_given.vertices - size_t(first) * stride;
	}
#endif
	uint16_t attributes = Fetch(first, count, up, stride);
	gpu::Topology topology = Expand(type, count, s_expanded, [](UINT i) { return i; });
	Submit(topology, attributes, count);
	if (watching) Watch(*watching, nullptr, count, first, 0, count, attributes, topology);
}

void __stdcall D3DDevice_DrawVerticesUP(DWORD type, UINT count, const BYTE * data, UINT stride) {
	if (!count) return;
#ifdef __vita__
	if (s_async && !s_queued) {
		if (count * stride <= DrawQueue::MOST / 2) {
			SendState();
			s_queue.Put([=](const uint8_t * copy) { D3DDevice_DrawVerticesUP(type, count, copy, stride); }, data, count * stride);
			return;
		}
		SettleDraws();
	}
#endif
	uint16_t attributes = Fetch(0, count, data, stride);
	gpu::Topology topology = Expand(type, count, s_expanded, [](UINT i) { return i; });
	Submit(topology, attributes, count);
}

void __stdcall D3DDevice_DrawIndexedVertices(DWORD type, UINT count, const WORD * indices) {
#ifdef __vita__
	if (s_async && !s_queued) {
		const How how = count ? HowToDraw(type, count, indices, s_baseVertex) : HERE;
		if (how == FROM_COPY && DrawCopy(type, count, indices, s_baseVertex)) return;
		if (how == FROM_GAMES) {
			SendState();
			s_queue.Put([=, base = s_baseVertex](const uint8_t *) { DrawIndices(type, count, indices, base, nullptr, 0); });
			return;
		}
		SettleDraws();
		s_drawsHere++;
	}
#endif
	DrawIndices(type, count, indices, s_baseVertex, nullptr, 0);
}

void __stdcall D3DDevice_DrawIndexedVerticesUP(DWORD type, UINT count, const WORD * indices, const BYTE * data, UINT stride) {
	SettleDraws();
	DrawIndices(type, count, indices, 0, data, stride);
}

void __stdcall D3DDevice_Begin(DWORD type) {
	LATER([=](const uint8_t *) { D3DDevice_Begin(type); });
	s_immediateType = type;
	s_immediate.clear();
	s_immediateSet = 0;
}

void __stdcall D3DDevice_SetVertexData2f(INT index, float a, float b) { SetVertexData(index, a, b, 0, 1); }
void __stdcall D3DDevice_SetVertexData4f(INT index, float a, float b, float c, float d) { SetVertexData(index, a, b, c, d); }

void __stdcall D3DDevice_End() {
#ifdef __vita__
	if (s_async && !s_queued) {
		SendState();
		s_queue.Put([](const uint8_t *) { D3DDevice_End(); });
		return;
	}
#endif
	DWORD type = s_immediateType;
	s_immediateType = 0;
	UINT count = (UINT)(s_immediate.size() / 64);
	if (!type || !count) return;
	uint16_t attributes = s_immediateSet | CurrentLayout().attributes | 1;
	UINT width = 0;
	for (int i = 0; i < 16; i++)
		if (attributes & (1 << i)) width += 4;
	s_fetched.resize((size_t)width * count);
	float * out = s_fetched.data();
	for (UINT n = 0; n < count; n++)
		for (int i = 0; i < 16; i++)
			if (attributes & (1 << i)) {
				memcpy(out, &s_immediate[(size_t)n * 64 + 4 * i], 16);
				out += 4;
			}
	gpu::Topology topology = Expand(type, count, s_expanded, [](UINT i) { return i; });
	Submit(topology, attributes, count);
}

}  // extern "C"
