// The graphics API on macOS: Metal 4 (gpu.h), with MetalFX's temporal scaler as the anti-aliasing of AntiAlias (in
// place of DLAA) and its spatial scaler for a render scale under 100% (Upscale).
//
// Metal 4 as it is meant to be used: a MTL4CommandQueue, command buffers from a MTL4CommandAllocator of each frame,
// one argument table for every draw's bindings (buffers by their GPU address, textures and samplers by their resource
// IDs), a residency set that holds everything the renderer makes, and render pipelines made by a MTL4Compiler.
//
// The shaders device.cpp writes in HLSL are compiled by Microsoft's DirectX Shader Compiler to SPIR-V and turned into
// the Metal Shading Language by SPIRV-Cross, then compiled by Metal; the MSL is kept in shaders/ beside the game.
// Metal's clip space, viewport and texture coordinates are D3D's: nothing is flipped.
//
// As in the Vulkan renderer, a frame's draws are one command buffer, and the textures made during it are filled by a
// second (uploads) committed before it. Metal 4 tracks no hazards: every encoder begins with a barrier after all the
// queue's work before it, as gpu_vulkan.cpp puts a barrier over all memory between one target's draws and what
// follows them. A frame has a few dozen at most.
#define BOOL WIN_BOOL   // (Windows' BOOL, the host's, is not Objective-C's)
#define GetCurrentThread WinGetCurrentThread   // (nor is its GetCurrentThread Carbon's)
#include "gpu.h"
#include "host.h"
#undef BOOL
#undef GetCurrentThread
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <MetalFX/MetalFX.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>
#include <dlfcn.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <dxcapi.h>
#include <spirv_cross/spirv_cross_c.h>
#include <algorithm>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

// JSRF_GPUTRACE (Metal::Capture): Metal records only when MTL_CAPTURE_ENABLED is set before its first device, which
// SDL makes before the renderer does: so before main
__attribute__((constructor)) static void CaptureEnabled() {
	if (getenv("JSRF_GPUTRACE")) setenv("MTL_CAPTURE_ENABLED", "1", 1);
}

namespace gpu {

namespace {

const uint32_t FRAMES = 3;
const MTLPixelFormat DEPTH_FORMAT = MTLPixelFormatDepth32Float_Stencil8;   // Apple's GPUs have no 24-bit depth
const NSUInteger VERTEX_BUFFER = 2;   // the argument table's buffers: b0, b1, the vertices
const NSUInteger CONSTANT_ALIGNMENT = 256;

MTLPixelFormat PixelFormat(Format f) {
	switch (f) {
	case FORMAT_BGRA8: return MTLPixelFormatBGRA8Unorm;
	case FORMAT_BC1: return MTLPixelFormatBC1_RGBA;
	case FORMAT_BC2: return MTLPixelFormatBC2_RGBA;
	case FORMAT_BC3: return MTLPixelFormatBC3_RGBA;
	case FORMAT_DEPTH: return DEPTH_FORMAT;
	case FORMAT_MOTION: return MTLPixelFormatRG16Float;
	case FORMAT_FLOAT16: return MTLPixelFormatRGBA16Float;
	case FORMAT_HDR10: return MTLPixelFormatRGB10A2Unorm;
	}
	return MTLPixelFormatInvalid;
}

}  // namespace

struct Texture {
	id<MTLTexture> texture;   // what is sampled, copied and read: of a multisampled target, its samples' average
	id<MTLTexture> msaa;      // a multisampled colour target's samples, which its draws go to
	UINT width = 0, height = 0;
	Format format = FORMAT_BGRA8;
	MTLPixelFormat pixel = MTLPixelFormatInvalid;
	bool depth = false;
	uint8_t samples = 1;
	bool dirty = false;       // the samples were drawn to since texture was last made from them
	id<MTLTexture> Attachment() const { return msaa ? msaa : texture; }
};

struct Shader {
	id<MTLLibrary> library;
	NSString * entry;
	uint16_t attributes = 0;
};

// A part of the geometry pool's buffers (see Metal::Pool), or a buffer of its own.
struct Span {
	id<MTLBuffer> buffer;
	uint64_t offset = 0;
	uint32_t handle = 0;
	uint8_t size = 0;   // the log2 of its bytes; 0: the buffer is its own
};

struct Geometry {
	Span vertices, indices;
	uint32_t indexCount = 0;
	uint64_t vertexAt = 0;   // the first vertex's offset in vertices.buffer
	MTLIndexType indexType = MTLIndexTypeUInt16;
};

namespace {

struct Chunk {   // shared memory a frame streams vertices, indices, constants and uploads through
	id<MTLBuffer> buffer;
	uint8_t * mapped;
	uint64_t size, used;
};

struct Frame {
	id<MTL4CommandAllocator> allocator, uploadAllocator;
	uint64_t done = 0;   // the value of the frame event once its commands are done
	std::vector<Chunk> chunks;
	size_t chunk = 0;
	std::vector<Texture *> released;
	std::vector<Geometry *> releasedGeometry;
};

struct Slice {
	id<MTLBuffer> buffer;
	uint64_t offset;
	uint8_t * data;
	uint64_t Address() const { return buffer.gpuAddress + offset; }
};

// What a pipeline is made for: its shaders (or one of the renderer's own), the draw's fixed state that Metal keeps in
// a pipeline, and the pass's targets.
struct PipelineKey {
	const void * vs, * ps;
	uint8_t blendEnable, srcColour, dstColour, srcAlpha, dstAlpha, blendOp, writeMask, topologyClass;
	uint8_t motion, samples, pad[2];
	uint32_t colour;   // MTLPixelFormat
	bool operator==(const PipelineKey & o) const { return !memcmp(this, &o, sizeof *this); }
};
struct BytesHash {
	template <class T> size_t operator()(const T & k) const {
		uint64_t h = 0, words[(sizeof(T) + 7) / 8] = {};
		memcpy(words, &k, sizeof k);
		for (uint64_t w : words) {
			h = (h ^ w) * 0x9E3779B97F4A7C15ull;
			h ^= h >> 29;
		}
		return (size_t)h;
	}
};
struct DepthKey {
	uint8_t depthEnable, depthWrite, depthFunc, stencilEnable, stencilRead, stencilWrite, stencilFail, stencilDepthFail,
	        stencilPass, stencilFunc;
	bool operator==(const DepthKey & o) const { return !memcmp(this, &o, sizeof *this); }
};

// The renderer's own shaders: a triangle over the whole target, a texture drawn over it, a colour
const char * const OWN_SHADERS = R"(
#include <metal_stdlib>
using namespace metal;
struct Covered { float4 position [[position]]; float2 uv; };
vertex Covered cover(uint id [[vertex_id]]) {
	float2 p = float2((id << 1) & 2, id & 2);
	Covered o;
	o.position = float4(p * float2(2, -2) + float2(-1, 1), 0, 1);
	o.uv = p;
	return o;
}
fragment float4 picture(Covered i [[stage_in]], texture2d<float> t [[texture(0)]], sampler s [[sampler(0)]]) {
	return float4(t.sample(s, i.uv).rgb, 1);
}
fragment float4 fill(Covered i [[stage_in]], constant float4 & colour [[buffer(1)]]) { return colour; }
struct DebugIn { float4 t0 [[user(locn2)]]; float4 t1 [[user(locn3)]]; };
fragment float4 debugCoords(DebugIn i [[stage_in]]) { return float4(fract(i.t0.xy), fract(i.t1.x * 8), 1); }   // DEBUG
fragment float4 debugTex0(DebugIn i [[stage_in]], texture2d<float> t [[texture(0)]], sampler s [[sampler(0)]]) { return float4(t.sample(s, i.t0.xy).rgb, 1); }
fragment float4 debugTex1(DebugIn i [[stage_in]], texture2d<float> t [[texture(1)]], sampler s [[sampler(1)]]) { return float4(t.sample(s, i.t1.xy).rgb, 1); }
)";

class Metal : public Device {
	id<MTLDevice> device;
	id<MTL4CommandQueue> queue;
	id<MTL4Compiler> compiler;
	id<MTL4ArgumentTable> table;
	id<MTLResidencySet> resident;
	bool residencyChanged = false;
	id<MTLSharedEvent> event;
	uint64_t submitted = 0;
	CAMetalLayer * layer = nil;
	SDL_MetalView view = nullptr;
	HWND window = nullptr;
	id<CAMetalDrawable> drawable;   // EndFrame's, for Present
	// Without vsync a frame does not wait for a drawable: [layer nextDrawable] gives one when the window server has
	// let one go, which in a window is at its own pace whatever displaySyncEnabled says (200 a second, unevenly, of
	// the 240 the game made, each tick of which is a frame: the game ran slow and stuttered). So the next drawable
	// is asked for on a queue of its own, and a frame that finds none there is not shown.
	dispatch_queue_t fetchQueue = nullptr;
	std::mutex fetchLock;
	id<CAMetalDrawable> fetched;
	bool fetching = false;
	uint64_t unshown = 0;   // frames that found no drawable, for the log
	UINT outputWidth = 0, outputHeight = 0;
	CGSize drawableSize = {};
	bool vsync = false;

	void * dxc = nullptr;
	DxcCreateInstanceProc dxcCreate = nullptr;

	std::unordered_map<PipelineKey, id<MTLRenderPipelineState>, BytesHash> pipelines;
	PipelineKey lastPipelineKey = {};
	id<MTLRenderPipelineState> lastPipeline;
	std::unordered_map<DepthKey, id<MTLDepthStencilState>, BytesHash> depthStates;
	std::unordered_map<std::string, id<MTLSamplerState>> samplers;
	id<MTLLibrary> own;
	Shader coverShader, pictureShader, fillShader;
	id<MTLSamplerState> nearest, linear;

	// Geometry kept (CreateGeometry) is in a pool, as gpu_vulkan.cpp's: buffers of 4 MB handed out in blocks of a power
	// of two bytes, 256 at least; what is larger than a megabyte has a buffer of its own. A block let go is free once
	// the frames that may draw from it are done. The memory is shared: the CPU writes it where the GPU reads it.
	struct Pool {
		std::vector<id<MTLBuffer>> pages;
		uint32_t used = PAGE;
		std::vector<uint32_t> free[21];
		static const uint32_t PAGE = 4 << 20;
	} pool;

	// What the encoder being recorded has, so that a draw sets only what differs from the one before
	struct Bound {
		id<MTLRenderPipelineState> pipeline;
		id<MTLDepthStencilState> depthState;
		uint64_t constants[2];
		uint64_t vertices;
		MTLResourceID textures[4];
		Sampler samplerOf[4];
		id<MTLSamplerState> samplerFor[4];
		MTLResourceID samplers[4];
		bool any;          // something was bound since the encoder began
		MTLViewport viewport;
		MTLScissorRect scissor;
		float blendFactor[4];
		uint32_t stencilRef;
		uint8_t cull, fill;
		int32_t depthBias;
		uint32_t vertexConstantBytes, pixelConstantBytes;
	} bound;
	alignas(16) uint8_t lastVertexConstants[4096], lastPixelConstants[1024];
	Texture * blank = nullptr;

	Frame frames[FRAMES];
	uint32_t frameIndex = 0;
	Frame & frame() { return frames[frameIndex]; }

	// the recording
	id<MTL4CommandBuffer> cb, uploads;
	id<MTL4RenderCommandEncoder> encoder;
	id<MTL4ComputeCommandEncoder> uploadEncoder;
	std::vector<id<MTLTexture>> mipmaps;   // made this frame, their levels made from the first after the uploads
	Texture * renderColour = nullptr, * renderDepth = nullptr, * renderMotion = nullptr;

	// MetalFX
	id<MTL4FXTemporalScaler> temporal;
	id<MTLTexture> temporalOutput, temporalDepth;
	id<MTL4FXSpatialScaler> spatial;
	id<MTLTexture> spatialOutput;
	id<MTLFence> fxFence;

	// ---- setup ----------------------------------------------------------------------------------------------------

	bool Fail(const char * what, NSError * error = nil) {
		HostLog("metal: %s%s%s", what, error ? ": " : "", error ? error.localizedDescription.UTF8String : "");
		return false;
	}

	bool LoadDxc() {
		// (beside the program itself: in Jet2.app, of a release)
		std::string folder = HostRealExecutable();
		folder = folder.substr(0, folder.find_last_of('/') + 1);
		dxc = dlopen((folder + "libdxcompiler.dylib").c_str(), RTLD_NOW | RTLD_LOCAL);
		if (!dxc) return Fail("libdxcompiler.dylib is missing beside the executable");
		dxcCreate = (DxcCreateInstanceProc)dlsym(dxc, "DxcCreateInstance");
		return dxcCreate != nullptr;
	}

	void Resident(id<MTLAllocation> allocation) {
		[resident addAllocation:allocation];
		residencyChanged = true;
	}
	void NotResident(id<MTLAllocation> allocation) {
		if (!allocation) return;
		[resident removeAllocation:allocation];
		residencyChanged = true;
	}

	bool CreateObjects() {
		device = MTLCreateSystemDefaultDevice();
		if (!device) return Fail("no Metal device");
		if (![device supportsFamily:MTLGPUFamilyMetal4]) return Fail("the GPU has no Metal 4");
		if (!device.supportsBCTextureCompression) return Fail("the GPU has no BC texture compression");
		queue = [device newMTL4CommandQueue];
		NSError * error = nil;
		compiler = [device newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:&error];
		if (!queue || !compiler) return Fail("no Metal 4 command queue or compiler", error);
		MTL4ArgumentTableDescriptor * td = [MTL4ArgumentTableDescriptor new];
		td.maxBufferBindCount = VERTEX_BUFFER + 1;
		td.maxTextureBindCount = 4;
		td.maxSamplerStateBindCount = 4;
		table = [device newArgumentTableWithDescriptor:td error:&error];
		if (!table) return Fail("argument table", error);
		MTLResidencySetDescriptor * rd = [MTLResidencySetDescriptor new];
		rd.initialCapacity = 4096;
		resident = [device newResidencySetWithDescriptor:rd error:&error];
		if (!resident) return Fail("residency set", error);
		[queue addResidencySet:resident];
		event = [device newSharedEvent];
		fxFence = [device newFence];
		for (Frame & f : frames) {
			f.allocator = [device newCommandAllocator];
			f.uploadAllocator = [device newCommandAllocator];
		}

		// the window's layer
		view = SDL_Metal_CreateView((SDL_Window *)window);
		if (!view) return Fail(SDL_GetError());
		layer = (__bridge CAMetalLayer *)SDL_Metal_GetLayer(view);
		layer.device = device;
		layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
		layer.framebufferOnly = YES;
		layer.maximumDrawableCount = 3;
		layer.displaySyncEnabled = vsync;
		fetchQueue = dispatch_queue_create("jet2.drawable", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0));
		// (the thread that draws is the game's: of the class that has the performance cores first, whatever started the game)
		pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
		[queue addResidencySet:layer.residencySet];
		SizeLayer();

		MTLCompileOptions * options = [MTLCompileOptions new];
		options.mathMode = MTLMathModeSafe;
		own = [device newLibraryWithSource:@(OWN_SHADERS) options:options error:&error];
		if (!own) return Fail("the renderer's own shaders", error);
		coverShader = { own, @"cover", 0 };
		pictureShader = { own, @"picture", 0 };
		fillShader = { own, @"fill", 0 };
		MTLSamplerDescriptor * sd = [MTLSamplerDescriptor new];
		sd.supportArgumentBuffers = YES;
		sd.sAddressMode = sd.tAddressMode = MTLSamplerAddressModeClampToEdge;
		nearest = [device newSamplerStateWithDescriptor:sd];
		sd.minFilter = sd.magFilter = MTLSamplerMinMagFilterLinear;
		linear = [device newSamplerStateWithDescriptor:sd];
		HostLog("metal: %s, Metal 4%s%s", device.name.UTF8String,
		        [MTLFXTemporalScalerDescriptor supportsMetal4FX:device] ? ", MetalFX temporal" : "",
		        [MTLFXSpatialScalerDescriptor supportsMetal4FX:device] ? ", MetalFX spatial" : "");
		return true;
	}

	// The layer's drawables are the window's size, in pixels
	void SizeLayer() {
		int w = 0, h = 0;
		SDL_GetWindowSizeInPixels((SDL_Window *)window, &w, &h);
		if (w <= 0 || h <= 0) w = outputWidth, h = outputHeight;
		CGSize size = CGSizeMake(w, h);
		if (size.width != drawableSize.width || size.height != drawableSize.height) {
			layer.drawableSize = size;
			drawableSize = size;
		}
	}

	// ---- memory -----------------------------------------------------------------------------------------------------

	Slice Stream(uint64_t bytes, uint64_t alignment) {
		Frame & f = frame();
		for (;;) {
			if (f.chunk < f.chunks.size()) {
				Chunk & c = f.chunks[f.chunk];
				uint64_t start = (c.used + alignment - 1) / alignment * alignment;
				if (start + bytes <= c.size) {
					c.used = start + bytes;
					return { c.buffer, start, c.mapped + start };
				}
				f.chunk++;
				continue;
			}
			Chunk c = {};
			c.size = std::max<uint64_t>(32ull << 20, bytes + alignment);
			c.buffer = [device newBufferWithLength:c.size options:MTLResourceStorageModeShared | MTLResourceHazardTrackingModeUntracked];
			if (!c.buffer) HostFatal("metal: buffer of %llu bytes", (unsigned long long)c.size);
			c.mapped = (uint8_t *)c.buffer.contents;
			Resident(c.buffer);
			f.chunks.push_back(c);
			f.chunk = f.chunks.size() - 1;
		}
	}

	id<MTLBuffer> GeometryBuffer(uint64_t bytes) {
		id<MTLBuffer> b = [device newBufferWithLength:bytes options:MTLResourceStorageModeShared | MTLResourceHazardTrackingModeUntracked];
		if (b) Resident(b);
		return b;
	}

	bool AllocateBlock(uint64_t bytes, Span & block) {
		uint32_t size = 8;
		while (size <= 20 && (1u << size) < bytes) size++;
		block = {};
		if (size > 20) {
			block.buffer = GeometryBuffer(bytes);
			return block.buffer != nil;
		}
		if (!pool.free[size].empty()) {
			block.handle = pool.free[size].back();
			pool.free[size].pop_back();
		} else {
			if (pool.used + (1u << size) > Pool::PAGE) {
				id<MTLBuffer> page = GeometryBuffer(Pool::PAGE);
				if (!page) return false;
				pool.pages.push_back(page);
				pool.used = 0;
			}
			block.handle = (uint32_t)(pool.pages.size() - 1) << 14 | pool.used >> 8;
			pool.used += 1u << size;
		}
		block.size = (uint8_t)size;
		block.buffer = pool.pages[block.handle >> 14];
		block.offset = (uint64_t)(block.handle & 0x3FFF) << 8;
		return true;
	}

	void FreeBlock(Span & block) {
		if (block.size) pool.free[block.size].push_back(block.handle);
		else NotResident(block.buffer);
		block = {};
	}

	void Destroy(Texture * t) {
		NotResident(t->texture);
		NotResident(t->msaa);
		delete t;
	}

	// ---- recording --------------------------------------------------------------------------------------------------

	// Every encoder waits for all the queue's work before it (gpu_vulkan.cpp's barrier over all memory)
	void AfterAll(id<MTL4CommandEncoder> e, MTLStages before) {
		[e barrierAfterQueueStages:MTLStageAll beforeStages:before visibilityOptions:MTL4VisibilityOptionDevice];
	}

	void EndEncoder() {
		if (encoder) {
			[encoder endEncoding];
			encoder = nil;
		}
		renderColour = renderDepth = renderMotion = nullptr;
	}

	id<MTL4ComputeCommandEncoder> Compute() {
		EndEncoder();
		id<MTL4ComputeCommandEncoder> e = [cb computeCommandEncoder];
		AfterAll(e, MTLStageBlit | MTLStageDispatch);
		return e;
	}

	// A pass over the targets, from what they have (or cleared, as the actions say)
	void BeginPass(Texture * colour, Texture * depth, Texture * motion, const float * clearColour = nullptr, bool clearDepth = false,
	               bool clearStencil = false, float z = 1, uint8_t s = 0) {
		EndEncoder();
		MTL4RenderPassDescriptor * pass = [MTL4RenderPassDescriptor new];
		Texture * size = colour ? colour : depth;
		pass.renderTargetWidth = size->width;
		pass.renderTargetHeight = size->height;
		if (colour) {
			MTLRenderPassColorAttachmentDescriptor * a = pass.colorAttachments[0];
			a.texture = colour->Attachment();
			a.loadAction = clearColour ? MTLLoadActionClear : MTLLoadActionLoad;
			if (clearColour) a.clearColor = MTLClearColorMake(clearColour[0], clearColour[1], clearColour[2], clearColour[3]);
			a.storeAction = MTLStoreActionStore;
			if (colour->msaa) colour->dirty = true;
		}
		if (motion) {
			MTLRenderPassColorAttachmentDescriptor * a = pass.colorAttachments[1];
			a.texture = motion->texture;
			a.loadAction = MTLLoadActionLoad;
			a.storeAction = MTLStoreActionStore;
		}
		if (depth) {
			pass.depthAttachment.texture = depth->texture;
			pass.depthAttachment.loadAction = clearDepth ? MTLLoadActionClear : MTLLoadActionLoad;
			pass.depthAttachment.clearDepth = z;
			pass.depthAttachment.storeAction = MTLStoreActionStore;
			pass.stencilAttachment.texture = depth->texture;
			pass.stencilAttachment.loadAction = clearStencil ? MTLLoadActionClear : MTLLoadActionLoad;
			pass.stencilAttachment.clearStencil = s;
			pass.stencilAttachment.storeAction = MTLStoreActionStore;
		}
		encoder = [cb renderCommandEncoderWithDescriptor:pass];
		AfterAll(encoder, MTLStageVertex | MTLStageFragment);
		[encoder setArgumentTable:table atStages:MTLRenderStageVertex | MTLRenderStageFragment];
		[encoder setFrontFacingWinding:MTLWindingClockwise];   // D3D's front
		renderColour = colour;
		renderDepth = depth;
		renderMotion = motion;
		Bound fresh = {};
		bound = fresh;
	}

	void Render(Texture * colour, Texture * depth, Texture * motion) {
		if (encoder && renderColour == colour && renderDepth == depth && renderMotion == motion) return;
		BeginPass(colour, depth, motion);
	}

	void BeginCommands() {
		cb = [device newCommandBuffer];
		[cb beginCommandBufferWithAllocator:frame().allocator];
		encoder = nil;
		renderColour = renderDepth = renderMotion = nullptr;
	}

	id<MTL4ComputeCommandEncoder> Uploads() {
		if (!uploads) {
			uploads = [device newCommandBuffer];
			[uploads beginCommandBufferWithAllocator:frame().uploadAllocator];
			uploadEncoder = [uploads computeCommandEncoder];
			AfterAll(uploadEncoder, MTLStageBlit | MTLStageDispatch);
		}
		return uploadEncoder;
	}

	// Sends what is recorded: the uploads, then the frame's commands; then the frame event's next value.
	void SubmitCommands(id<CAMetalDrawable> wait = nil) {
		EndEncoder();
		id<MTL4CommandBuffer> list[2];
		NSUInteger count = 0;
		if (uploads) {
			[uploadEncoder endEncoding];
			if (!mipmaps.empty()) {
				// (after the copies: a barrier on the queue, as one within an encoder orders nothing between two)
				id<MTL4ComputeCommandEncoder> e = [uploads computeCommandEncoder];
				AfterAll(e, MTLStageBlit | MTLStageDispatch);
				for (id<MTLTexture> t : mipmaps) [e generateMipmapsForTexture:t];
				[e endEncoding];
				mipmaps.clear();
			}
			[uploads endCommandBuffer];
			list[count++] = uploads;
			uploads = nil;
			uploadEncoder = nil;
		}
		[cb endCommandBuffer];
		list[count++] = cb;
		cb = nil;
		if (residencyChanged) {
			[resident commit];
			residencyChanged = false;
		}
		if (wait) [queue waitForDrawable:wait];
		[queue commit:list count:count];
		if (wait) [queue signalDrawable:wait];
		[queue signalEvent:event value:++submitted];
		frame().done = submitted;
	}

	// Waits for the frame's commands, then starts it again: its memory and what it let go are free.
	void Restart(bool resetStream) {
		Frame & f = frame();
		if (f.done && ![event waitUntilSignaledValue:f.done timeoutMS:10000]) HostLog("metal: a frame took over ten seconds");
		for (Texture * t : f.released) Destroy(t);
		f.released.clear();
		for (Geometry * g : f.releasedGeometry) {
			FreeBlock(g->vertices);
			FreeBlock(g->indices);
			delete g;
		}
		f.releasedGeometry.clear();
		if (resetStream) {
			for (Chunk & c : f.chunks) c.used = 0;
			f.chunk = 0;
		}
		[f.allocator reset];
		[f.uploadAllocator reset];
		BeginCommands();
	}

	// The average of a multisampled target's samples, for what reads it: a pass that only resolves them
	void Resolve(Texture * t) {
		if (!t->msaa || !t->dirty) return;
		EndEncoder();
		MTL4RenderPassDescriptor * pass = [MTL4RenderPassDescriptor new];
		pass.renderTargetWidth = t->width;
		pass.renderTargetHeight = t->height;
		MTLRenderPassColorAttachmentDescriptor * a = pass.colorAttachments[0];
		a.texture = t->msaa;
		a.loadAction = MTLLoadActionLoad;
		a.storeAction = MTLStoreActionStoreAndMultisampleResolve;
		a.resolveTexture = t->texture;
		id<MTL4RenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:pass];
		AfterAll(e, MTLStageVertex | MTLStageFragment);
		[e endEncoding];
		t->dirty = false;
	}

	id<MTLSamplerState> SamplerFor(const Sampler & s) {
		static std::string key;
		key.assign((const char *)&s, sizeof s);
		__strong id<MTLSamplerState> & sampler = samplers[key];
		if (sampler) return sampler;
		static const MTLSamplerAddressMode address[] = { MTLSamplerAddressModeRepeat, MTLSamplerAddressModeMirrorRepeat,
		                                                 MTLSamplerAddressModeClampToEdge, MTLSamplerAddressModeClampToBorderColor };
		MTLSamplerDescriptor * d = [MTLSamplerDescriptor new];
		d.supportArgumentBuffers = YES;
		d.minFilter = s.minLinear || s.anisotropic ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
		d.magFilter = s.magLinear || s.anisotropic ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
		d.mipFilter = s.mipLinear || s.anisotropic ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNearest;
		d.sAddressMode = address[s.address[0]];
		d.tAddressMode = address[s.address[1]];
		d.rAddressMode = address[s.address[2]];
		d.maxAnisotropy = s.anisotropic ? std::clamp<NSUInteger>(s.maxAnisotropy, 1, 16) : 1;
		d.lodMinClamp = 0;
		d.lodMaxClamp = s.maxLod;
		d.lodBias = std::clamp(s.lodBias, -16.0f, 15.99f);
		// Metal's borders are black, clear or white: the nearest
		float luminance = (s.border[0] + s.border[1] + s.border[2]) / 3;
		d.borderColor = s.border[3] < 0.5f ? MTLSamplerBorderColorTransparentBlack
		              : luminance < 0.5f ? MTLSamplerBorderColorOpaqueBlack : MTLSamplerBorderColorOpaqueWhite;
		sampler = [device newSamplerStateWithDescriptor:d];
		return sampler;
	}

	id<MTLDepthStencilState> DepthStateFor(const State & s, bool hasDepth) {
		DepthKey k = {};
		if (hasDepth) {
			k = { s.depthEnable, (uint8_t)(s.depthEnable && s.depthWrite), s.depthFunc, s.stencilEnable, s.stencilRead,
			      s.stencilWrite, s.stencilFail, s.stencilDepthFail, s.stencilPass, s.stencilFunc };
			if (!k.depthEnable) k.depthFunc = 0, k.depthWrite = 0;
			if (!k.stencilEnable) k.stencilRead = k.stencilWrite = k.stencilFail = k.stencilDepthFail = k.stencilPass = k.stencilFunc = 0;
		}
		__strong id<MTLDepthStencilState> & state = depthStates[k];
		if (state) return state;
		MTLDepthStencilDescriptor * d = [MTLDepthStencilDescriptor new];
		d.depthCompareFunction = k.depthEnable ? (MTLCompareFunction)k.depthFunc : MTLCompareFunctionAlways;
		d.depthWriteEnabled = k.depthWrite;
		if (k.stencilEnable) {
			MTLStencilDescriptor * st = [MTLStencilDescriptor new];
			st.stencilCompareFunction = (MTLCompareFunction)k.stencilFunc;   // gpu.h's comparisons are Metal's, in order
			st.stencilFailureOperation = (MTLStencilOperation)k.stencilFail;   // and its stencil operations
			st.depthFailureOperation = (MTLStencilOperation)k.stencilDepthFail;
			st.depthStencilPassOperation = (MTLStencilOperation)k.stencilPass;
			st.readMask = k.stencilRead;
			st.writeMask = k.stencilWrite;
			d.frontFaceStencil = st;
			d.backFaceStencil = st;
		}
		state = [device newDepthStencilStateWithDescriptor:d];
		return state;
	}

	MTL4FunctionDescriptor * Function(const Shader * s) {
		MTL4LibraryFunctionDescriptor * f = [MTL4LibraryFunctionDescriptor new];
		f.library = s->library;
		f.name = s->entry;
		return f;
	}

	id<MTLRenderPipelineState> PipelineFor(const PipelineKey & k, const Shader * vs, const Shader * ps) {
		if (lastPipeline && k == lastPipelineKey) return lastPipeline;   // most draws are of the pipeline of the draw before
		__strong id<MTLRenderPipelineState> & pipeline = pipelines[k];
		if (!pipeline) {
			MTL4RenderPipelineDescriptor * d = [MTL4RenderPipelineDescriptor new];
			d.vertexFunctionDescriptor = Function(vs);
			d.fragmentFunctionDescriptor = Function(ps);
			int count = 0;
			for (int i = 0; i < 16; i++) count += (vs->attributes >> i) & 1;
			if (count) {
				// DXC numbers the inputs densely in their order, and the vertices hold them so, a float4 each
				MTLVertexDescriptor * v = [MTLVertexDescriptor vertexDescriptor];
				for (int i = 0; i < count; i++) {
					v.attributes[i].format = MTLVertexFormatFloat4;
					v.attributes[i].offset = i * 16;
					v.attributes[i].bufferIndex = VERTEX_BUFFER;
				}
				v.layouts[VERTEX_BUFFER].stride = count * 16;
				d.vertexDescriptor = v;
			}
			d.rasterSampleCount = k.samples;
			// the vertex shaders write a point's size (a point is a pixel, as D3D's), which Metal takes for a pipeline of any
			// primitive only when it is not told which
			d.inputPrimitiveTopology = MTLPrimitiveTopologyClassUnspecified;
			static const MTLBlendFactor factors[] = {
				MTLBlendFactorZero, MTLBlendFactorOne, MTLBlendFactorSourceColor, MTLBlendFactorOneMinusSourceColor,
				MTLBlendFactorSourceAlpha, MTLBlendFactorOneMinusSourceAlpha, MTLBlendFactorDestinationAlpha,
				MTLBlendFactorOneMinusDestinationAlpha, MTLBlendFactorDestinationColor, MTLBlendFactorOneMinusDestinationColor,
				MTLBlendFactorSourceAlphaSaturated, MTLBlendFactorBlendColor, MTLBlendFactorOneMinusBlendColor };
			MTL4RenderPipelineColorAttachmentDescriptor * c = d.colorAttachments[0];
			c.pixelFormat = (MTLPixelFormat)k.colour;
			c.blendingState = k.blendEnable ? MTL4BlendStateEnabled : MTL4BlendStateDisabled;
			c.sourceRGBBlendFactor = factors[k.srcColour];
			c.destinationRGBBlendFactor = factors[k.dstColour];
			c.sourceAlphaBlendFactor = factors[k.srcAlpha];
			c.destinationAlphaBlendFactor = factors[k.dstAlpha];
			c.rgbBlendOperation = c.alphaBlendOperation = (MTLBlendOperation)k.blendOp;   // (gpu.h's operations are Metal's)
			// D3D's mask is 1 r 2 g 4 b 8 a, Metal's 8 r 4 g 2 b 1 a
			c.writeMask = (k.writeMask & 1 ? MTLColorWriteMaskRed : 0) | (k.writeMask & 2 ? MTLColorWriteMaskGreen : 0) |
			              (k.writeMask & 4 ? MTLColorWriteMaskBlue : 0) | (k.writeMask & 8 ? MTLColorWriteMaskAlpha : 0);
			if (k.motion) {
				MTL4RenderPipelineColorAttachmentDescriptor * m = d.colorAttachments[1];
				m.pixelFormat = MTLPixelFormatRG16Float;
				m.writeMask = k.motion == 2 ? MTLColorWriteMaskAll : MTLColorWriteMaskNone;   // 1: in the pass, not written
			}
			NSError * error = nil;
			double start = HostSeconds();
			pipeline = [compiler newRenderPipelineStateWithDescriptor:d compilerTaskOptions:nil error:&error];
			g_spent[SPENT_COMPILE] += HostSeconds() - start;
			if (!pipeline) {
				static int logged;
				if (logged++ < 5) Fail("pipeline failed", error);
				return nil;
			}
		}
		lastPipelineKey = k;
		lastPipeline = pipeline;
		return pipeline;
	}

	// One of the renderer's own pipelines (a picture or a colour drawn over the pass's target), for the pass begun
	id<MTLRenderPipelineState> OwnPipeline(const Shader & ps, bool blendless = true) {
		PipelineKey k = {};
		k.vs = &coverShader;
		k.ps = &ps;
		k.writeMask = 15;
		k.topologyClass = 2;
		k.motion = renderMotion ? 1 : 0;
		k.samples = renderColour->samples;
		k.colour = (uint32_t)renderColour->Attachment().pixelFormat;
		return PipelineFor(k, &coverShader, &ps);
	}

	// A draw of the renderer's own, with what it binds: forgets the draws' bindings
	void OwnDraw(id<MTLRenderPipelineState> pipeline, id<MTLTexture> texture, id<MTLSamplerState> sampler, const float * colour,
	             MTLViewport viewport, MTLScissorRect scissor) {
		[encoder setRenderPipelineState:pipeline];
		[encoder setDepthStencilState:DepthStateFor(State{}, false)];
		[encoder setCullMode:MTLCullModeNone];
		[encoder setTriangleFillMode:MTLTriangleFillModeFill];
		[encoder setDepthBias:0 slopeScale:0 clamp:0];
		[encoder setViewport:viewport];
		[encoder setScissorRect:scissor];
		if (texture) {
			[table setTexture:texture.gpuResourceID atIndex:0];
			[table setSamplerState:sampler.gpuResourceID atIndex:0];
		}
		if (colour) {
			Slice c = Stream(16, CONSTANT_ALIGNMENT);
			memcpy(c.data, colour, 16);
			[table setAddress:c.Address() atIndex:1];
		}
		[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		Bound fresh = {};
		bound = fresh;
	}

	// A picture drawn over the whole of a target (MetalFX's results into the game's targets)
	void DrawPicture(Texture * to, id<MTLTexture> from) {
		Render(to, nullptr, nullptr);
		MTLViewport v = { 0, 0, (double)to->width, (double)to->height, 0, 1 };
		MTLScissorRect s = { 0, 0, to->width, to->height };
		OwnDraw(OwnPipeline(pictureShader), from, nearest, nullptr, v, s);
	}

	// A copy into a texture of the renderer's (MetalFX's)
	void CopyTexture(id<MTLTexture> to, id<MTLTexture> from) {
		id<MTL4ComputeCommandEncoder> e = Compute();
		[e copyFromTexture:from sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
		        sourceSize:MTLSizeMake(std::min(to.width, from.width), std::min(to.height, from.height), 1)
		         toTexture:to destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
		[e endEncoding];
	}

	// MetalFX's scalers encode their own work: they wait for fxFence, which an encoder after all that is before updates
	void FenceForFx() {
		id<MTL4ComputeCommandEncoder> e = Compute();
		[e updateFence:fxFence afterEncoderStages:MTLStageBlit | MTLStageDispatch];
		[e endEncoding];
	}

public:
	bool Init(HWND w, UINT width, UINT height) {
		window = w;
		outputWidth = width;
		outputHeight = height;
		@autoreleasepool {
			if (!LoadDxc() || !CreateObjects()) return false;
			BeginCommands();
			uint32_t white = 0xFFFFFFFF;
			TextureDesc d;
			SubData sub = { &white, 4, 4 };
			blank = CreateTexture(d, &sub);
		}
		return blank != nullptr;
	}

	const char * Name() override { return "Metal 4"; }

	Texture * CreateTexture(const TextureDesc & d, const SubData * initial) override {
		@autoreleasepool {
		Texture * t = new Texture;
		t->format = d.format;
		t->pixel = PixelFormat(d.format);
		t->width = d.width;
		t->height = d.height;
		t->depth = d.format == FORMAT_DEPTH;
		NSUInteger levels = d.levels;
		if (d.generateMips) {
			levels = 1;
			while (std::max(d.width, d.height) >> levels) levels++;
		}
		UINT samples = d.target && d.kind == KIND_2D ? std::max(d.samples, 1u) : 1;
		MTLTextureDescriptor * td = [MTLTextureDescriptor new];
		td.textureType = d.kind == KIND_3D ? MTLTextureType3D : d.kind == KIND_CUBE ? MTLTextureTypeCube : MTLTextureType2D;
		td.pixelFormat = t->pixel;
		td.width = d.width;
		td.height = d.height;
		td.depth = d.kind == KIND_3D ? d.depth : 1;
		td.mipmapLevelCount = levels;
		static bool cpuUpload = getenv("JSRF_MTL_CPU") != nullptr;   // DEBUG
		bool cpu = cpuUpload && initial && !d.target && !d.generateMips && d.format >= FORMAT_BC1 && d.format <= FORMAT_BC3;
		td.storageMode = cpu ? MTLStorageModeShared : MTLStorageModePrivate;
		td.hazardTrackingMode = MTLHazardTrackingModeUntracked;
		td.usage = MTLTextureUsageShaderRead;
		if (d.target || t->depth) td.usage |= MTLTextureUsageRenderTarget;
		if (t->depth) {
			td.usage |= MTLTextureUsagePixelFormatView;   // (its depth alone, for MetalFX)
			if (samples > 1) {
				td.textureType = MTLTextureType2DMultisample;
				td.sampleCount = samples;
			}
		}
		t->texture = [device newTextureWithDescriptor:td];
		if (!t->texture) {
			HostLog("metal: texture %ux%u format %d failed", d.width, d.height, d.format);
			delete t;
			return nullptr;
		}
		Resident(t->texture);
		t->samples = t->depth ? (uint8_t)samples : 1;
		if (d.target && !t->depth && samples > 1) {
			MTLTextureDescriptor * md = [MTLTextureDescriptor new];
			md.textureType = MTLTextureType2DMultisample;
			md.pixelFormat = t->pixel;
			md.width = d.width;
			md.height = d.height;
			md.sampleCount = samples;
			md.storageMode = MTLStorageModePrivate;
			md.hazardTrackingMode = MTLHazardTrackingModeUntracked;
			md.usage = MTLTextureUsageRenderTarget;
			t->msaa = [device newTextureWithDescriptor:md];
			if (t->msaa) {
				Resident(t->msaa);
				t->samples = (uint8_t)samples;
			}
		}
		if (initial) {
			bool compressed = d.format >= FORMAT_BC1 && d.format <= FORMAT_BC3;
			UINT blockBytes = d.format == FORMAT_BC1 ? 8 : 16;
			UINT layers = d.kind == KIND_CUBE ? 6 : 1;
			NSUInteger dataLevels = d.generateMips ? 1 : levels;
			id<MTL4ComputeCommandEncoder> up = Uploads();
			for (UINT face = 0; face < layers; face++)
				for (NSUInteger level = 0; level < dataLevels; level++) {
					const SubData & s = initial[face * dataLevels + level];
					UINT w = std::max(d.width >> level, 1u), h = std::max(d.height >> level, 1u);
					UINT z = d.kind == KIND_3D ? std::max(d.depth >> level, 1u) : 1;
					UINT rowBytes = compressed ? (w + 3) / 4 * blockBytes : w * 4;
					UINT rows = compressed ? (h + 3) / 4 : h;
					if (cpu) {
						[t->texture replaceRegion:MTLRegionMake3D(0, 0, 0, w, h, z) mipmapLevel:level slice:face withBytes:s.data
						              bytesPerRow:s.rowPitch bytesPerImage:d.kind == KIND_3D ? s.slicePitch : 0];
						continue;
					}
					Slice slice = Stream((uint64_t)rowBytes * rows * z, 16);
					for (UINT k = 0; k < z; k++)
						for (UINT y = 0; y < rows; y++)
							memcpy(slice.data + ((size_t)k * rows + y) * rowBytes,
							       (const uint8_t *)s.data + (size_t)k * s.slicePitch + (size_t)y * s.rowPitch, rowBytes);
					[up copyFromBuffer:slice.buffer sourceOffset:slice.offset sourceBytesPerRow:rowBytes
					 sourceBytesPerImage:d.kind == KIND_3D ? (NSUInteger)rowBytes * rows : 0 sourceSize:MTLSizeMake(w, h, z)
					           toTexture:t->texture destinationSlice:face destinationLevel:level destinationOrigin:MTLOriginMake(0, 0, 0)];
				}
			if (d.generateMips && levels > 1) mipmaps.push_back(t->texture);
		}
		return t;
		}
	}

	void Release(Texture * t) override {
		if (t) frame().released.push_back(t);
	}

	void ClearColour(Texture * target, const float rgba[4], const RECT * rects, UINT count) override {
		@autoreleasepool {
		if (!rects && !(encoder && renderColour == target)) {
			BeginPass(target, nullptr, nullptr, rgba);   // a pass that begins cleared
			return;
		}
		if (!(encoder && renderColour == target)) Render(target, nullptr, nullptr);
		target->dirty = target->msaa != nil;
		RECT all = { 0, 0, (LONG)target->width, (LONG)target->height };
		MTLViewport v = { 0, 0, (double)target->width, (double)target->height, 0, 1 };
		for (UINT i = 0; i < (rects ? count : 1); i++) {
			RECT r = rects ? rects[i] : all;
			r.left = std::max(r.left, (LONG)0);
			r.top = std::max(r.top, (LONG)0);
			r.right = std::min(r.right, (LONG)target->width);
			r.bottom = std::min(r.bottom, (LONG)target->height);
			if (r.right <= r.left || r.bottom <= r.top) continue;
			MTLScissorRect s = { (NSUInteger)r.left, (NSUInteger)r.top, (NSUInteger)(r.right - r.left), (NSUInteger)(r.bottom - r.top) };
			OwnDraw(OwnPipeline(fillShader), nil, nil, rgba, v, s);
		}
		}
	}

	void ClearDepth(Texture * target, bool depth, bool stencil, float z, uint8_t s) override {
		if (!depth && !stencil) return;
		@autoreleasepool {
		// the pass begun again, the depth buffer's parts cleared as it begins
		if (encoder && renderDepth == target) BeginPass(renderColour, target, renderMotion, nullptr, depth, stencil, z, s);
		else BeginPass(nullptr, target, nullptr, nullptr, depth, stencil, z, s);
		}
	}

	void Copy(Texture * to, Texture * from) override {
		@autoreleasepool {
		bool samples = to->msaa && from->msaa && to->samples == from->samples && to->width == from->width && to->height == from->height;
		if (!samples) Resolve(from);
		id<MTL4ComputeCommandEncoder> e = Compute();
		if (samples) {
			[e copyFromTexture:from->msaa toTexture:to->msaa];
			to->dirty = true;
		} else {
			if (to->msaa) {
				static bool logged;
				if (!logged) logged = true, HostLog("metal: copy of a plain picture into a multisampled target");
			}
			[e copyFromTexture:from->texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
			        sourceSize:MTLSizeMake(std::min(to->width, from->width), std::min(to->height, from->height), 1)
			         toTexture:to->texture destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0, 0, 0)];
		}
		[e endEncoding];
		}
	}

	UINT Samples(UINT wanted) override {
		UINT samples = 1;
		for (UINT n = 2; n <= wanted && n <= 8; n *= 2)
			if ([device supportsTextureSampleCount:n]) samples = n;
		return samples;
	}

	bool Read(Texture * texture, std::vector<uint8_t> & pixels, UINT & width, UINT & height) override {
		@autoreleasepool {
		Resolve(texture);
		width = texture->width;
		height = texture->height;
		UINT bytes = texture->format == FORMAT_FLOAT16 ? 8 : 4;
		Slice slice = Stream((uint64_t)width * height * bytes, 16);
		id<MTL4ComputeCommandEncoder> e = Compute();
		[e copyFromTexture:texture->texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
		        sourceSize:MTLSizeMake(width, height, 1) toBuffer:slice.buffer destinationOffset:slice.offset
		 destinationBytesPerRow:width * bytes destinationBytesPerImage:(NSUInteger)width * height * bytes];
		[e endEncoding];
		SubmitCommands();
		[event waitUntilSignaledValue:frame().done timeoutMS:10000];
		if (bytes == 8) FloatToBgra(slice.data, width * 8, width, height, pixels);
		else pixels.assign(slice.data, slice.data + (size_t)width * height * 4);
		Restart(false);
		return true;
		}
	}

	bool ShaderCached(Stage stage, const std::string & source) override {
		return GetFileAttributesW(ShaderCachePath(source, stage == STAGE_VERTEX ? "msl_vs" : "msl_ps", 1).c_str()) !=
		       INVALID_FILE_ATTRIBUTES;
	}

	// HLSL to SPIR-V (DXC), with gpu.h's registers as the Vulkan renderer binds them: b0 and b1 are 0 and 1, t0-t3 2-5,
	// s0-s3 6-9. Empty when it fails.
	std::vector<uint32_t> Spirv(Stage stage, const std::string & source) {
		thread_local IDxcCompiler3 * dxcCompiler;
		if (!dxcCompiler && FAILED(dxcCreate(CLSID_DxcCompiler, __uuidof(IDxcCompiler3), (void **)&dxcCompiler))) return {};
		std::vector<LPCWSTR> args = { L"-E", L"main", L"-T", stage == STAGE_VERTEX ? L"vs_6_0" : L"ps_6_0", L"-spirv",
		                              L"-fvk-t-shift", L"2", L"0", L"-fvk-s-shift", L"6", L"0", L"-fvk-use-dx-layout",
		                              L"-fspv-target-env=vulkan1.1" };
		if (stage == STAGE_PIXEL) args.push_back(L"-fvk-use-dx-position-w");
		DxcBuffer buffer = { source.data(), source.size(), DXC_CP_UTF8 };
		IDxcResult * result = nullptr;
		if (FAILED(dxcCompiler->Compile(&buffer, args.data(), (UINT32)args.size(), nullptr, __uuidof(IDxcResult), (void **)&result)))
			return {};
		HRESULT status = E_FAIL;
		result->GetStatus(&status);
		IDxcBlob * object = nullptr;
		if (SUCCEEDED(status)) result->GetOutput(DXC_OUT_OBJECT, __uuidof(IDxcBlob), (void **)&object, nullptr);
		std::vector<uint32_t> words;
		if (!object || !object->GetBufferSize()) {
			IDxcBlobUtf8 * errors = nullptr;
			result->GetOutput(DXC_OUT_ERRORS, __uuidof(IDxcBlobUtf8), (void **)&errors, nullptr);
			HostShaderFailed(source, errors ? errors->GetStringPointer() : "");
			if (errors) errors->Release();
		} else {
			words.resize(object->GetBufferSize() / 4);
			memcpy(words.data(), object->GetBufferPointer(), words.size() * 4);
		}
		if (object) object->Release();
		result->Release();
		return words;
	}

	// SPIR-V to the Metal Shading Language (SPIRV-Cross): the bindings as the argument table has them
	std::string Msl(Stage stage, const std::vector<uint32_t> & words) {
		spvc_context context = nullptr;
		if (spvc_context_create(&context) != SPVC_SUCCESS) return {};
		std::string out;
		spvc_parsed_ir ir = nullptr;
		spvc_compiler msl = nullptr;
		spvc_compiler_options options = nullptr;
		const char * text = nullptr;
		SpvExecutionModel model = stage == STAGE_VERTEX ? SpvExecutionModelVertex : SpvExecutionModelFragment;
		if (spvc_context_parse_spirv(context, words.data(), words.size(), &ir) == SPVC_SUCCESS &&
		    spvc_context_create_compiler(context, SPVC_BACKEND_MSL, ir, SPVC_CAPTURE_MODE_TAKE_OWNERSHIP, &msl) == SPVC_SUCCESS &&
		    spvc_compiler_create_compiler_options(msl, &options) == SPVC_SUCCESS) {
			spvc_compiler_options_set_uint(options, SPVC_COMPILER_OPTION_MSL_VERSION, SPVC_MAKE_MSL_VERSION(3, 2, 0));
			spvc_compiler_options_set_uint(options, SPVC_COMPILER_OPTION_MSL_PLATFORM, SPVC_MSL_PLATFORM_MACOS);
			// a point drawn is a pixel, as D3D's
			spvc_compiler_options_set_bool(options, SPVC_COMPILER_OPTION_MSL_ENABLE_POINT_SIZE_BUILTIN, SPVC_TRUE);
			spvc_compiler_options_set_bool(options, SPVC_COMPILER_OPTION_MSL_ENABLE_POINT_SIZE_DEFAULT, SPVC_TRUE);
			spvc_compiler_install_compiler_options(msl, options);
			for (unsigned b = 0; b < 10; b++) {
				spvc_msl_resource_binding_2 binding;
				spvc_msl_resource_binding_init_2(&binding);
				binding.stage = model;
				binding.desc_set = 0;
				binding.binding = b;
				binding.count = 1;
				binding.msl_buffer = b < 2 ? b : 0;
				binding.msl_texture = b >= 2 && b < 6 ? b - 2 : 0;
				binding.msl_sampler = b >= 6 ? b - 6 : 0;
				spvc_compiler_msl_add_resource_binding_2(msl, &binding);
			}
			spvc_compiler_rename_entry_point(msl, "main", stage == STAGE_VERTEX ? "jet2_vertex" : "jet2_pixel", model);
			if (spvc_compiler_compile(msl, &text) == SPVC_SUCCESS && text) out = text;
		}
		if (out.empty()) {
			static int logged;
			if (logged++ < 5) HostLog("metal: SPIRV-Cross: %s", spvc_context_get_last_error_string(context));
		}
		spvc_context_destroy(context);
		return out;
	}

	Shader * CreateShader(Stage stage, const std::string & source, uint16_t attributes) override {
		@autoreleasepool {
		std::wstring cached = ShaderCachePath(source, stage == STAGE_VERTEX ? "msl_vs" : "msl_ps", 1);
		std::string msl;
		if (FILE * f = _wfopen(cached.c_str(), L"rb")) {
			fseek(f, 0, SEEK_END);
			msl.resize(ftell(f));
			fseek(f, 0, SEEK_SET);
			msl.resize(fread(msl.data(), 1, msl.size(), f));
			fclose(f);
		}
		if (msl.empty()) {
			std::vector<uint32_t> words = Spirv(stage, source);
			if (words.empty()) return nullptr;
			msl = Msl(stage, words);
			if (msl.empty()) return nullptr;
			if (FILE * f = _wfopen(cached.c_str(), L"wb")) {
				fwrite(msl.data(), 1, msl.size(), f);
				fclose(f);
			}
		}
		// the game's arithmetic as written: no fast math
		MTLCompileOptions * options = [MTLCompileOptions new];
		options.mathMode = MTLMathModeSafe;
		options.languageVersion = MTLLanguageVersion3_2;
		NSError * error = nil;
		id<MTLLibrary> library = [device newLibraryWithSource:[NSString stringWithUTF8String:msl.c_str()] options:options error:&error];
		if (!library) {
			HostShaderFailed(source, error.localizedDescription.UTF8String);
			DeleteFileW(cached.c_str());
			return nullptr;
		}
		Shader * shader = new Shader;
		shader->library = library;
		shader->entry = stage == STAGE_VERTEX ? @"jet2_vertex" : @"jet2_pixel";
		shader->attributes = stage == STAGE_VERTEX ? attributes : 0;
		return shader;
		}
	}

	Geometry * CreateGeometry(const float * vertices, UINT stride, UINT vertexCount, const uint32_t * indices,
	                          UINT indexCount) override {
		Geometry * g = new Geometry;
		g->indexCount = indexCount;
		// 16-bit indices below Metal's restart index (0xFFFF), which it always keeps for strips
		bool wide = vertexCount >= 0xFFFF;
		uint64_t indexBytes = (uint64_t)indexCount * (wide ? 4 : 2);
		if (!AllocateBlock(indexBytes, g->indices)) {
			delete g;
			return nullptr;
		}
		uint8_t * to = (uint8_t *)g->indices.buffer.contents + g->indices.offset;
		if (wide) memcpy(to, indices, indexBytes);
		else for (UINT i = 0; i < indexCount; i++) ((uint16_t *)to)[i] = (uint16_t)indices[i];
		g->indexType = wide ? MTLIndexTypeUInt32 : MTLIndexTypeUInt16;
		uint64_t vertexBytes = (uint64_t)vertexCount * stride;
		if (vertexBytes) {
			if (!AllocateBlock(vertexBytes, g->vertices)) {
				FreeBlock(g->indices);
				delete g;
				return nullptr;
			}
			memcpy((uint8_t *)g->vertices.buffer.contents + g->vertices.offset, vertices, vertexBytes);
			g->vertexAt = g->vertices.offset;
		}
		return g;
	}

	void Release(Geometry * g) override {
		if (g) frame().releasedGeometry.push_back(g);
	}

	void Submit(const Draw & r) override {
		RECT s = r.scissor;
		s.left = std::max(s.left, (LONG)0);
		s.top = std::max(s.top, (LONG)0);
		s.right = std::min(s.right, (LONG)r.colour->width);
		s.bottom = std::min(s.bottom, (LONG)r.colour->height);
		if (s.right <= s.left || s.bottom <= s.top || (!r.geometry && !r.indexCount)) return;
		@autoreleasepool {
		const State & st = r.state;
		PipelineKey k = {};
		k.vs = r.vertexShader;
		k.ps = r.pixelShader;
		static int debugMode = getenv("JSRF_MTL_TC") ? atoi(getenv("JSRF_MTL_TC")) : 0;   // DEBUG
		static Shader debugShader = { own, debugMode == 2 ? @"debugTex0" : debugMode == 3 ? @"debugTex1" : @"debugCoords", 0 };
		static bool debugCoords = debugMode != 0;
		const Shader * pixelShader = debugCoords ? &debugShader : r.pixelShader;
		if (debugCoords) k.ps = &debugShader;
		k.blendEnable = st.blendEnable;
		if (k.blendEnable) {
			k.srcColour = st.srcColour;
			k.dstColour = st.dstColour;
			k.srcAlpha = st.srcAlpha;
			k.dstAlpha = st.dstAlpha;
			k.blendOp = st.blendOp;
		}
		k.writeMask = st.writeMask;
		k.topologyClass = st.topology == TOPOLOGY_POINTS ? 0 : st.topology <= TOPOLOGY_LINE_STRIP ? 1 : 2;
		k.motion = r.motion ? 2 : 0;
		k.samples = r.colour->samples;
		k.colour = (uint32_t)r.colour->Attachment().pixelFormat;
		for (Texture * t : r.textures)
			if (t && t->dirty) Resolve(t);
		Render(r.colour, r.depth, r.motion);
		id<MTLRenderPipelineState> pipeline = PipelineFor(k, r.vertexShader, pixelShader);
		if (!pipeline) return;
		if (r.colour->msaa) r.colour->dirty = true;
		Bound & b = bound;
		if (pipeline != b.pipeline) {
			[encoder setRenderPipelineState:pipeline];
			b.pipeline = pipeline;
		}
		id<MTLDepthStencilState> depthState = DepthStateFor(st, r.depth != nullptr);
		if (depthState != b.depthState) {
			[encoder setDepthStencilState:depthState];
			b.depthState = depthState;
		}
		uint8_t cull = st.cull, fill = st.wireframe ? 1 : 0;
		if (!b.any || cull != b.cull) {
			[encoder setCullMode:cull == CULL_FRONT ? MTLCullModeFront : cull == CULL_BACK ? MTLCullModeBack : MTLCullModeNone];
			b.cull = cull;
		}
		if (!b.any || fill != b.fill) {
			[encoder setTriangleFillMode:fill ? MTLTriangleFillModeLines : MTLTriangleFillModeFill];
			b.fill = fill;
		}
		if (!b.any || st.depthBias != b.depthBias) {
			[encoder setDepthBias:(float)st.depthBias slopeScale:0 clamp:0];
			b.depthBias = st.depthBias;
		}
		MTLViewport viewport = { r.viewport[0], r.viewport[1], r.viewport[2], r.viewport[3], 0, 1 };
		if (!b.any || memcmp(&viewport, &b.viewport, sizeof viewport)) {
			[encoder setViewport:viewport];
			b.viewport = viewport;
		}
		MTLScissorRect scissor = { (NSUInteger)s.left, (NSUInteger)s.top, (NSUInteger)(s.right - s.left), (NSUInteger)(s.bottom - s.top) };
		if (!b.any || memcmp(&scissor, &b.scissor, sizeof scissor)) {
			[encoder setScissorRect:scissor];
			b.scissor = scissor;
		}
		if (!b.any || memcmp(r.blendFactor, b.blendFactor, sizeof b.blendFactor)) {
			[encoder setBlendColorRed:r.blendFactor[0] green:r.blendFactor[1] blue:r.blendFactor[2] alpha:r.blendFactor[3]];
			memcpy(b.blendFactor, r.blendFactor, sizeof b.blendFactor);
		}
		if (!b.any || r.stencilRef != b.stencilRef) {
			[encoder setStencilReferenceValue:r.stencilRef];
			b.stencilRef = r.stencilRef;
		}

		// the constants: those that differ from the last draw's (the table keeps the rest from draw to draw)
		bool vertexNew = !b.any || r.vertexConstantBytes != b.vertexConstantBytes || r.vertexConstantBytes > sizeof lastVertexConstants ||
		                 memcmp(r.vertexConstants, lastVertexConstants, r.vertexConstantBytes);
		bool pixelNew = !b.any || r.pixelConstantBytes != b.pixelConstantBytes || r.pixelConstantBytes > sizeof lastPixelConstants ||
		                memcmp(r.pixelConstants, lastPixelConstants, r.pixelConstantBytes);
		if (vertexNew) {
			Slice c = Stream(std::max(r.vertexConstantBytes, 16u), CONSTANT_ALIGNMENT);
			memcpy(c.data, r.vertexConstants, r.vertexConstantBytes);
			[table setAddress:c.Address() atIndex:0];
			b.vertexConstantBytes = r.vertexConstantBytes <= sizeof lastVertexConstants ? r.vertexConstantBytes : 0;
			if (b.vertexConstantBytes) memcpy(lastVertexConstants, r.vertexConstants, r.vertexConstantBytes);
		}
		if (pixelNew) {
			Slice c = Stream(std::max(r.pixelConstantBytes, 16u), CONSTANT_ALIGNMENT);
			memcpy(c.data, r.pixelConstants, r.pixelConstantBytes);
			[table setAddress:c.Address() atIndex:1];
			b.pixelConstantBytes = r.pixelConstantBytes <= sizeof lastPixelConstants ? r.pixelConstantBytes : 0;
			if (b.pixelConstantBytes) memcpy(lastPixelConstants, r.pixelConstants, r.pixelConstantBytes);
		}
		for (int i = 0; i < 4; i++) {
			MTLResourceID texture = (r.textures[i] ? r.textures[i] : blank)->texture.gpuResourceID;
			if (!b.any || texture._impl != b.textures[i]._impl) {
				[table setTexture:texture atIndex:i];
				b.textures[i] = texture;
			}
			// a stage without a texture keeps the sampler it has
			if (r.textures[i] || !b.any) {
				if (!r.textures[i]) {
					// the blank's sampler is not the one its settings make: they are not kept, or a stage with a texture and
					// the same settings would take it for its own (the sky, the first draw, left Shibuya's tiled ground
					// clamped to the edge of its texture, one colour)
					b.samplerFor[i] = nearest;
					memset(&b.samplerOf[i], 0xFF, sizeof(Sampler));
				} else if (!b.samplerFor[i] || memcmp(&r.samplers[i], &b.samplerOf[i], sizeof(Sampler))) {
					b.samplerOf[i] = r.samplers[i];
					b.samplerFor[i] = SamplerFor(r.samplers[i]);
				}
				MTLResourceID sampler = b.samplerFor[i].gpuResourceID;
				if (!b.any || sampler._impl != b.samplers[i]._impl) {
					[table setSamplerState:sampler atIndex:i];
					b.samplers[i] = sampler;
				}
			}
		}

		// the vertices and indices: kept, or sent with the draw
		uint64_t vertices = 0, indexAddress, indexBytes;
		MTLIndexType indexType;
		uint32_t indexCount;
		if (const Geometry * g = r.geometry) {
			if (g->vertices.buffer) vertices = g->vertices.buffer.gpuAddress + g->vertexAt;
			indexAddress = g->indices.buffer.gpuAddress + g->indices.offset;
			indexType = g->indexType;
			indexCount = g->indexCount;
			indexBytes = (uint64_t)indexCount * (indexType == MTLIndexTypeUInt32 ? 4 : 2);
		} else {
			Slice in = Stream((uint64_t)r.indexCount * 4, 4);
			memcpy(in.data, r.indices, (size_t)r.indexCount * 4);
			indexAddress = in.Address();
			indexType = MTLIndexTypeUInt32;
			indexCount = r.indexCount;
			indexBytes = (uint64_t)indexCount * 4;
			if (r.vertices && r.stride) {
				Slice v = Stream((uint64_t)r.vertexCount * r.stride, 16);
				memcpy(v.data, r.vertices, (size_t)r.vertexCount * r.stride);
				vertices = v.Address();
			}
		}
		if (vertices && vertices != b.vertices) {
			[table setAddress:vertices atIndex:VERTEX_BUFFER];
			b.vertices = vertices;
		}
		b.any = true;
		static const MTLPrimitiveType types[] = { MTLPrimitiveTypePoint, MTLPrimitiveTypeLine, MTLPrimitiveTypeLineStrip,
		                                          MTLPrimitiveTypeTriangle, MTLPrimitiveTypeTriangleStrip };
		[encoder drawIndexedPrimitives:types[st.topology] indexCount:indexCount indexType:indexType indexBuffer:indexAddress
		             indexBufferLength:indexBytes];
		}
	}

	// ---- MetalFX ----------------------------------------------------------------------------------------------------

	bool CanAntiAlias() override { return [MTLFXTemporalScalerDescriptor supportsMetal4FX:device]; }

	// MetalFX's temporal scaler at the picture's own size: its anti-aliasing, as Windows' DLAA
	bool AntiAlias(Texture * colour, Texture * depth, Texture * motion, float jitterX, float jitterY, bool reset) override {
		if (!colour || !depth || !motion || colour->msaa || depth->samples > 1) return false;
		@autoreleasepool {
		if (!temporal || temporal.inputWidth != colour->width || temporal.inputHeight != colour->height ||
		    temporal.colorTextureFormat != colour->pixel) {
			MTLFXTemporalScalerDescriptor * d = [MTLFXTemporalScalerDescriptor new];
			d.colorTextureFormat = colour->pixel;
			d.depthTextureFormat = DEPTH_FORMAT;   // (no view of the depth alone: Metal cannot make one of a depth-stencil)
			d.motionTextureFormat = MTLPixelFormatRG16Float;
			d.outputTextureFormat = colour->pixel;
			d.inputWidth = d.outputWidth = colour->width;
			d.inputHeight = d.outputHeight = colour->height;
			d.inputContentMinScale = d.inputContentMaxScale = 1;
			temporal = [d newTemporalScalerWithDevice:device compiler:compiler];
			if (!temporal) {
				static bool logged;
				if (!logged) logged = true, HostLog("metal: MetalFX's temporal scaler could not be made for %ux%u", colour->width, colour->height);
				return false;
			}
			NotResident(temporalOutput);
			MTLTextureDescriptor * td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:colour->pixel width:colour->width
			                                                                              height:colour->height mipmapped:NO];
			td.storageMode = MTLStorageModePrivate;
			td.usage = temporal.outputTextureUsage | MTLTextureUsageShaderRead;
			temporalOutput = [device newTextureWithDescriptor:td];
			Resident(temporalOutput);
			temporalDepth = nil;
			reset = true;
			HostLog("metal: MetalFX temporal anti-aliasing at %ux%u", colour->width, colour->height);
		}
		temporalDepth = depth->texture;
		FenceForFx();
		temporal.colorTexture = colour->texture;
		temporal.depthTexture = temporalDepth;
		temporal.motionTexture = motion->texture;
		temporal.outputTexture = temporalOutput;
		temporal.inputContentWidth = colour->width;
		temporal.inputContentHeight = colour->height;
		temporal.jitterOffsetX = jitterX;
		temporal.jitterOffsetY = jitterY;
		// the motion is in shares of the picture's size
		temporal.motionVectorScaleX = (float)colour->width;
		temporal.motionVectorScaleY = (float)colour->height;
		temporal.reset = reset;
		temporal.depthReversed = YES;   // (device.cpp ReverseDepth)
		temporal.fence = fxFence;
		[temporal encodeToCommandBuffer:cb];
		CopyTexture(colour->texture, temporalOutput);   // the smoothed picture is the scene's
		return true;
		}
	}

	// MetalFX's spatial scaler: a scene drawn smaller than it is shown (a render scale under 100%) brought up to it
	bool Upscale(Texture * to, Texture * from) override {
		if (!to || !from || to->depth || from->depth || to->width <= from->width || to->height <= from->height) return false;
		if (![MTLFXSpatialScalerDescriptor supportsMetal4FX:device]) return false;
		@autoreleasepool {
		Resolve(from);
		if (!spatial || spatial.inputWidth != from->width || spatial.inputHeight != from->height || spatial.outputWidth != to->width ||
		    spatial.outputHeight != to->height || spatial.colorTextureFormat != from->pixel) {
			MTLFXSpatialScalerDescriptor * d = [MTLFXSpatialScalerDescriptor new];
			d.colorTextureFormat = from->pixel;
			d.outputTextureFormat = from->pixel;
			d.inputWidth = from->width;
			d.inputHeight = from->height;
			d.outputWidth = to->width;
			d.outputHeight = to->height;
			d.colorProcessingMode = from->format == FORMAT_FLOAT16 ? MTLFXSpatialScalerColorProcessingModeHDR
			                                                       : MTLFXSpatialScalerColorProcessingModePerceptual;
			spatial = [d newSpatialScalerWithDevice:device compiler:compiler];
			if (!spatial) return false;
			NotResident(spatialOutput);
			MTLTextureDescriptor * td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:from->pixel width:to->width
			                                                                              height:to->height mipmapped:NO];
			td.storageMode = MTLStorageModePrivate;
			td.usage = spatial.outputTextureUsage | MTLTextureUsageShaderRead;
			spatialOutput = [device newTextureWithDescriptor:td];
			Resident(spatialOutput);
			HostLog("metal: MetalFX spatial upscaling %ux%u to %ux%u", from->width, from->height, to->width, to->height);
		}
		FenceForFx();
		spatial.colorTexture = from->texture;
		spatial.outputTexture = spatialOutput;
		spatial.inputContentWidth = from->width;
		spatial.inputContentHeight = from->height;
		spatial.fence = fxFence;
		[spatial encodeToCommandBuffer:cb];
		DrawPicture(to, spatialOutput);   // into the target as it is (its samples too)
		return true;
		}
	}

	// ---- the window ---------------------------------------------------------------------------------------------------

	// The drawable to show the frame in: with vsync the next one, waited for; without, the one that was fetched since
	// the last frame, or none
	id<CAMetalDrawable> NextDrawable() {
		id<CAMetalDrawable> have = nil;
		{
			std::lock_guard<std::mutex> lock(fetchLock);
			have = fetched;
			fetched = nil;
			// (one of the size the window had before is no use)
			if (have && (have.texture.width != (NSUInteger)drawableSize.width || have.texture.height != (NSUInteger)drawableSize.height)) have = nil;
			if (!vsync && !fetching) {
				fetching = true;
				CAMetalLayer * from = layer;
				Metal * self = this;
				dispatch_async(fetchQueue, ^{
					@autoreleasepool {
						id<CAMetalDrawable> next = [from nextDrawable];
						std::lock_guard<std::mutex> lock(self->fetchLock);
						self->fetched = next;
						self->fetching = false;
					}
				});
			}
		}
		if (have) return have;
		if (vsync) return [layer nextDrawable];
		unshown++;
		return nil;
	}

	void EndFrame(Texture * back, UINT pictureWidth, UINT pictureHeight) override {
		@autoreleasepool {
		Resolve(back);
		EndEncoder();
		drawable = drawableSize.width > 0 ? NextDrawable() : nil;
		if (!drawable) {
			SubmitCommands();
			return;
		}
		// the picture in the middle of the output size, which the window's drawables are stretched over
		double sx = drawableSize.width / outputWidth, sy = drawableSize.height / outputHeight;
		// (a picture larger than it is shown, supersampling, is scaled to its size there)
		UINT width = std::min(pictureWidth, outputWidth), height = std::min(pictureHeight, outputHeight);
		UINT dstX = (outputWidth - width) / 2, dstY = (outputHeight - height) / 2;
		MTLViewport v = { std::round(dstX * sx), std::round(dstY * sy), std::round((dstX + width) * sx) - std::round(dstX * sx),
		                  std::round((dstY + height) * sy) - std::round(dstY * sy), 0, 1 };
		bool whole = v.originX == 0 && v.originY == 0 && v.width == drawableSize.width && v.height == drawableSize.height;
		MTL4RenderPassDescriptor * pass = [MTL4RenderPassDescriptor new];
		pass.colorAttachments[0].texture = drawable.texture;
		pass.colorAttachments[0].loadAction = whole ? MTLLoadActionDontCare : MTLLoadActionClear;
		pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
		pass.colorAttachments[0].storeAction = MTLStoreActionStore;
		encoder = [cb renderCommandEncoderWithDescriptor:pass];
		AfterAll(encoder, MTLStageVertex | MTLStageFragment);
		[encoder setArgumentTable:table atStages:MTLRenderStageVertex | MTLRenderStageFragment];
		PipelineKey k = {};
		k.vs = &coverShader;
		k.ps = &pictureShader;
		k.writeMask = 15;
		k.topologyClass = 2;
		k.samples = 1;
		k.colour = (uint32_t)layer.pixelFormat;
		bool scaled = v.width != back->width || v.height != back->height;
		MTLScissorRect all = { 0, 0, (NSUInteger)drawableSize.width, (NSUInteger)drawableSize.height };
		OwnDraw(PipelineFor(k, &coverShader, &pictureShader), back->texture, scaled ? linear : nearest, nullptr, v, all);
		[encoder endEncoding];
		encoder = nil;
		SubmitCommands(drawable);
		}
	}

	void Present() override {
		@autoreleasepool {
		if (drawable) [drawable present];
		drawable = nil;
		SizeLayer();   // the window's size changed
		frameIndex = (frameIndex + 1) % FRAMES;
		Restart(true);
		Capture();
		}
	}

	// JSRF_GPUTRACE=N: the Nth frame shown is recorded to jsrf-frameN.gputrace in the working folder, every command of it,
	// for Xcode (open it: each draw with its textures, samplers, shaders, vertices and the target after it). Run from a
	// terminal, not a test's background, if the file is to be opened at once.
	void Capture() {
		static long frame = getenv("JSRF_GPUTRACE") ? atol(getenv("JSRF_GPUTRACE")) : -1;
		static long shown;
		if (frame < 0) return;
		shown++;
		MTLCaptureManager * manager = [MTLCaptureManager sharedCaptureManager];
		if (shown == frame) {
			MTLCaptureDescriptor * d = [MTLCaptureDescriptor new];
			d.captureObject = device;
			d.destination = MTLCaptureDestinationGPUTraceDocument;
			NSString * path = [NSString stringWithFormat:@"%@/jsrf-frame%ld.gputrace", NSFileManager.defaultManager.currentDirectoryPath, frame];
			[NSFileManager.defaultManager removeItemAtPath:path error:nil];
			d.outputURL = [NSURL fileURLWithPath:path];
			NSError * error = nil;
			if ([manager startCaptureWithDescriptor:d error:&error]) HostLog("metal: recording frame %ld to %s", frame, path.UTF8String);
			else HostLog("metal: frame %ld cannot be recorded: %s", frame, error.localizedDescription.UTF8String);
		} else if (shown == frame + 1 && manager.isCapturing) {
			[manager stopCapture];
			HostLog("metal: frame %ld recorded", frame);
		}
	}

	void SetVSync(bool on) override {
		vsync = on;
		layer.displaySyncEnabled = on;
	}

	void Resize(UINT width, UINT height) override {
		outputWidth = width;
		outputHeight = height;
		SizeLayer();
	}
};

}  // namespace

Device * CreateMetal(HWND window, UINT width, UINT height) {
	Metal * m = new Metal;
	if (!m->Init(window, width, height)) {
		HostLog("metal: not available");
		return nullptr;
	}
	return m;
}

}  // namespace gpu
