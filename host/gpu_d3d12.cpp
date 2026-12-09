// The graphics API on D3D12 (gpu.h), and on it DLAA: NVIDIA's DLSS at the picture's own resolution, through the DLSS
// SDK's NGX library (linked in) and nvngx_dlss.dll beside the executable.
//
// One command list records a frame. Each texture's state is kept with it and changed when what uses it next needs
// another; the buffers of the geometry kept are in the common state between command lists, as D3D12 leaves them, and
// are promoted by their first use in one. The shaders are the ones D3D11 compiles (shaders\ is shared with it).
#include "gpu.h"

#ifdef _WIN64

#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>
#include <nvsdk_ngx.h>
#include <nvsdk_ngx_helpers.h>
#include "host.h"

extern "C" volatile long g_hostHoldingLow;   // host/crt.cpp: what is allocated while it is set is not the game's

namespace gpu {

namespace {

const UINT NONE = ~0u;
const UINT FRAMES = 2;
const DXGI_FORMAT COLOUR_FORMAT = DXGI_FORMAT_B8G8R8A8_UNORM;
const DXGI_FORMAT DEPTH_FORMAT = DXGI_FORMAT_D24_UNORM_S8_UINT;
const DXGI_FORMAT MOTION_FORMAT = DXGI_FORMAT_R16G16_FLOAT;
const DXGI_FORMAT FLOAT_FORMAT = DXGI_FORMAT_R16G16B16A16_FLOAT;   // HDR's colour targets
const DXGI_FORMAT HDR10_FORMAT = DXGI_FORMAT_R10G10B10A2_UNORM;    // and its window's buffers
const UINT COMPILE_FLAGS = D3DCOMPILE_OPTIMIZATION_LEVEL1;   // D3D11's: the two share the compiled shaders
const D3D12_RESOURCE_STATES SAMPLED = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
const D3D12_RESOURCE_STATES GEOMETRY = D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER | D3D12_RESOURCE_STATE_INDEX_BUFFER;

// A buffer of the geometry kept: one of the pool's, or one of a large geometry's own.
struct Page {
	ID3D12Resource * buffer = nullptr;
	D3D12_GPU_VIRTUAL_ADDRESS address = 0;
	UINT size = 0;
	D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;   // in the command list being recorded
};

}  // namespace

struct Texture {
	ID3D12Resource * resource = nullptr;   // what is sampled; of a multisampled colour target, the average of its samples
	ID3D12Resource * msaa = nullptr;       // a multisampled colour target's samples
	D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON, msaaState = D3D12_RESOURCE_STATE_COMMON;
	UINT view = NONE;      // its place among the views that are sampled
	UINT target = NONE;    // among the render target views (the samples', when it has them) or the depth views
	UINT width = 0, height = 0;
	DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
	uint8_t samples = 1;
	bool depth = false;
	bool dirty = false;    // the samples were drawn to since resource was last made from them
};

struct Shader {
	ID3DBlob * code = nullptr;
	uint16_t attributes = 0;
};

// A part of the geometry pool's pages (see D3D12::Pool), or a page of its own.
struct Span {
	Page * page = nullptr;
	UINT offset = 0;
	uint32_t handle = 0;
	uint8_t size = 0;   // the log2 of its bytes; 0: the page is its own
};

struct Geometry {
	Span vertices, indices;
	UINT stride = 0, baseVertex = 0, startIndex = 0, indexCount = 0;
	DXGI_FORMAT indexFormat = DXGI_FORMAT_R16_UINT;
};

namespace {

// Descriptors handed out one at a time.
struct Heap {
	ID3D12DescriptorHeap * heap = nullptr;
	D3D12_CPU_DESCRIPTOR_HANDLE cpu = {};
	D3D12_GPU_DESCRIPTOR_HANDLE gpu = {};
	UINT step = 0, capacity = 0, used = 0;
	std::vector<UINT> free;

	bool Init(ID3D12Device * device, D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, bool shaders) {
		D3D12_DESCRIPTOR_HEAP_DESC desc = { type, count, shaders ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0 };
		if (FAILED(device->CreateDescriptorHeap(&desc, __uuidof(ID3D12DescriptorHeap), (void **)&heap))) return false;
		cpu = heap->GetCPUDescriptorHandleForHeapStart();
		if (shaders) gpu = heap->GetGPUDescriptorHandleForHeapStart();
		step = device->GetDescriptorHandleIncrementSize(type);
		capacity = count;
		return true;
	}
	UINT Take() {
		if (!free.empty()) {
			UINT i = free.back();
			free.pop_back();
			return i;
		}
		return used < capacity ? used++ : NONE;
	}
	void Give(UINT i) { if (i != NONE) free.push_back(i); }
	D3D12_CPU_DESCRIPTOR_HANDLE Cpu(UINT i) const { return { cpu.ptr + (SIZE_T)i * step }; }
	D3D12_GPU_DESCRIPTOR_HANDLE Gpu(UINT i) const { return { gpu.ptr + (UINT64)i * step }; }
};

struct Chunk {   // CPU-written memory a frame streams vertices, indices, constants and uploads through
	ID3D12Resource * buffer;
	D3D12_GPU_VIRTUAL_ADDRESS address;
	BYTE * mapped;
	UINT64 size, used;
};

struct Slice {
	ID3D12Resource * buffer;
	UINT64 offset;
	BYTE * data;
	D3D12_GPU_VIRTUAL_ADDRESS address;   // of the chunk
};

struct Frame {
	ID3D12CommandAllocator * allocator = nullptr;
	UINT64 fenceValue = 0;
	std::vector<Chunk> chunks;
	size_t chunk = 0;
	std::vector<Texture *> released;
	std::vector<Geometry *> releasedGeometry;
	std::vector<UINT> releasedViews;       // views made for one command list (the levels of a texture, as its mipmaps are made)
	std::vector<IUnknown *> releasedObjects;
};

D3D12_HEAP_PROPERTIES HeapOf(D3D12_HEAP_TYPE type) {
	D3D12_HEAP_PROPERTIES p = {};
	p.Type = type;
	return p;
}

D3D12_RESOURCE_DESC BufferOf(UINT64 bytes) {
	D3D12_RESOURCE_DESC d = {};
	d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	d.Width = bytes;
	d.Height = d.DepthOrArraySize = d.MipLevels = 1;
	d.SampleDesc.Count = 1;
	d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	return d;
}

class D3D12 : public Device {
	ID3D12Device * device = nullptr;
	ID3D12CommandQueue * queue = nullptr;
	ID3D12GraphicsCommandList * list = nullptr;
	ID3D12Fence * fence = nullptr;
	HANDLE fenceEvent = nullptr;
	UINT64 fenceValue = 0;
	IDXGISwapChain3 * swapChain = nullptr;
	std::vector<ID3D12Resource *> swapBuffers;
	std::vector<UINT> swapTargets;
	ID3D12InfoQueue * messages = nullptr;   // JSRF_D3DDEBUG=1: what the debug layer says goes to the log
	bool tearing = false, vsync = false;
	bool hdr = false;   // the window's buffers are HDR10 (SetHdr)
	float metaPeak = 0, metaAverage = 0;   // SetHdrMetadata's, sent again when the buffers are made again
	HWND window = nullptr;
	UINT outputWidth = 0, outputHeight = 0;

	Heap views, samplerHeap, targets, depths;
	ID3D12RootSignature * rootSignature = nullptr;
	// a picture drawn over a target (scaled to the window, a level of mipmaps, DLAA's result): a pipeline a target format
	std::unordered_map<UINT, ID3D12PipelineState *> blitPipelines;
	ID3DBlob * blitVertex = nullptr, * blitPixel = nullptr;
	UINT blitSampler = NONE;
	Texture * blank = nullptr;   // what an empty texture slot reads

	struct PipelineKey {
		Shader * vs, * ps;
		State state;
		uint32_t targets;   // 1 with a depth buffer, 2 with a motion target, the samples from bit 8, the colour's format from bit 16
		bool operator==(const PipelineKey & o) const { return !memcmp(this, &o, sizeof *this); }
	};
	struct PipelineKeyHash {
		size_t operator()(const PipelineKey & k) const {
			uint64_t h = 0, words[(sizeof(PipelineKey) + 7) / 8] = {};
			memcpy(words, &k, sizeof k);
			for (uint64_t w : words) {
				h = (h ^ w) * 0x9E3779B97F4A7C15ull;
				h ^= h >> 29;
			}
			return (size_t)h;
		}
	};
	std::unordered_map<PipelineKey, ID3D12PipelineState *, PipelineKeyHash> pipelines;
	PipelineKey lastPipelineKey = {};
	ID3D12PipelineState * lastPipeline = nullptr;
	std::unordered_map<std::string, UINT> samplers;

	// Geometry kept (CreateGeometry) is in a pool: buffers of 4 MB handed out in blocks of a power of two bytes, 256 at
	// least; what is larger than a megabyte has a buffer of its own. A block let go is free once the frames that may
	// draw from it are done, and is then the next of its size asked for. The draws of a buffer differ by their offsets
	// only, so it stays bound from one to the next.
	struct Pool {
		std::vector<Page *> pages;
		UINT used = PAGE;
		std::vector<uint32_t> free[21];   // by the log2 of the size: page << 14 | offset / 256
		static const UINT PAGE = 4 << 20;
	} pool;
	std::vector<Page *> touched;   // the pages this command list uses: common again once it is sent

	// What the command list being recorded has, so that a draw sets only what differs from the one before; all is
	// forgotten when the next is begun.
	struct Bound {
		bool targetsSet, dynamic;
		Texture * colour, * depth, * motion;
		ID3D12PipelineState * pipeline;
		UINT topology;
		UINT views[4], samplers[4];
		Sampler samplerOf[4];       // the state last looked up for the stage, and what it gave
		UINT samplerFor[4];
		float viewport[4];
		RECT scissor;
		float blendFactor[4];
		UINT stencilRef;
		D3D12_GPU_VIRTUAL_ADDRESS vertexBuffer, indexBuffer;
		UINT stride;
		DXGI_FORMAT indexFormat;
		UINT vertexConstantBytes, pixelConstantBytes;   // of the last sent, 0 for none
	} bound = {};
	alignas(16) BYTE lastVertexConstants[4096], lastPixelConstants[1024];

	Frame frames[FRAMES];
	UINT frameIndex = 0;
	Frame & frame() { return frames[frameIndex]; }

	// DLAA
	bool ngxTried = false, ngxReady = false;
	NVSDK_NGX_Parameter * ngxParameters = nullptr;
	NVSDK_NGX_Handle * dlss = nullptr;
	Texture * dlssOutput = nullptr;
	UINT dlssWidth = 0, dlssHeight = 0;
	DXGI_FORMAT dlssFormat = DXGI_FORMAT_UNKNOWN;   // of the pictures it is made for

	// ---- the command list -------------------------------------------------------------------------------------------

	void Transition(ID3D12Resource * resource, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to, UINT subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES) {
		D3D12_RESOURCE_BARRIER b = {};
		b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		b.Transition.pResource = resource;
		b.Transition.Subresource = subresource;
		b.Transition.StateBefore = from;
		b.Transition.StateAfter = to;
		list->ResourceBarrier(1, &b);
	}

	void Use(Texture * t, D3D12_RESOURCE_STATES state) {
		if (t->state == state) return;
		Transition(t->resource, t->state, state);
		t->state = state;
	}

	void UseSamples(Texture * t, D3D12_RESOURCE_STATES state) {
		if (t->msaaState == state) return;
		Transition(t->msaa, t->msaaState, state);
		t->msaaState = state;
	}

	// What a colour target's draws and clears go to: its samples, or the texture itself.
	void UseTarget(Texture * t) {
		if (t->msaa) UseSamples(t, D3D12_RESOURCE_STATE_RENDER_TARGET);
		else Use(t, D3D12_RESOURCE_STATE_RENDER_TARGET);
	}

	void UsePage(Page * p, D3D12_RESOURCE_STATES state) {
		if (p->state == state) return;
		if (p->state == D3D12_RESOURCE_STATE_COMMON) touched.push_back(p);   // promoted by this use
		else Transition(p->buffer, p->state, state);
		p->state = state;
	}

	void Forget() {
		memset(&bound, 0, sizeof bound);
		for (int i = 0; i < 4; i++) bound.views[i] = bound.samplers[i] = bound.samplerFor[i] = NONE;
		bound.topology = NONE;
	}

	// The heaps and the layout every draw uses: at the start of a command list, and after NGX recorded into it.
	void Bind() {
		ID3D12DescriptorHeap * heaps[2] = { views.heap, samplerHeap.heap };
		list->SetDescriptorHeaps(2, heaps);
		list->SetGraphicsRootSignature(rootSignature);
		Forget();
	}

	void Begin() {
		HRESULT hr = list->Reset(frame().allocator, nullptr);
		if (FAILED(hr)) HostFatal("d3d12: the command list could not be begun (%08lx)", (unsigned long)hr);
		Bind();
	}

	// Sends what is recorded.
	void Execute() {
		HRESULT hr = list->Close();
		if (FAILED(hr)) Removed("the command list", hr);
		ID3D12CommandList * lists[1] = { list };
		queue->ExecuteCommandLists(1, lists);
		queue->Signal(fence, ++fenceValue);
		frame().fenceValue = fenceValue;
		for (Page * p : touched) p->state = D3D12_RESOURCE_STATE_COMMON;
		touched.clear();
	}

	void Wait(UINT64 value) {
		if (fence->GetCompletedValue() >= value) return;
		fence->SetEventOnCompletion(value, fenceEvent);
		WaitForSingleObject(fenceEvent, INFINITE);
	}

	[[noreturn]] void Removed(const char * what, HRESULT hr) {
		Messages();
		HRESULT reason = device->GetDeviceRemovedReason();
		HostFatal("d3d12: %s failed (%08lx; the device: %08lx)", what, (unsigned long)hr, (unsigned long)reason);
	}

	void Messages() {
		if (!messages) return;
		static int logged;
		UINT64 count = messages->GetNumStoredMessages();
		for (UINT64 i = 0; i < count && logged < 200; i++) {
			SIZE_T bytes = 0;
			messages->GetMessage(i, nullptr, &bytes);
			std::vector<BYTE> memory(bytes);
			D3D12_MESSAGE * m = (D3D12_MESSAGE *)memory.data();
			if (SUCCEEDED(messages->GetMessage(i, m, &bytes))) {
				logged++;
				HostLog("d3d12: %s", m->pDescription);
			}
		}
		messages->ClearStoredMessages();
	}

	// Waits for the frame's commands, then starts it again: its memory and what it let go are free.
	void Restart() {
		Frame & f = frame();
		Wait(f.fenceValue);
		for (Texture * t : f.released) Destroy(t);
		f.released.clear();
		for (Geometry * g : f.releasedGeometry) {
			FreeBlock(g->vertices);
			FreeBlock(g->indices);
			delete g;
		}
		f.releasedGeometry.clear();
		for (UINT view : f.releasedViews) views.Give(view);
		f.releasedViews.clear();
		for (IUnknown * object : f.releasedObjects) object->Release();
		f.releasedObjects.clear();
		for (Chunk & c : f.chunks) c.used = 0;
		f.chunk = 0;
		f.allocator->Reset();
		Begin();
	}

	// Room in this frame's CPU-written memory.
	Slice Stream(UINT64 bytes, UINT64 alignment) {
		Frame & f = frame();
		for (;;) {
			if (f.chunk < f.chunks.size()) {
				Chunk & c = f.chunks[f.chunk];
				UINT64 start = (c.used + alignment - 1) / alignment * alignment;
				if (start + bytes <= c.size) {
					c.used = start + bytes;
					return { c.buffer, start, c.mapped + start, c.address };
				}
				f.chunk++;
				continue;
			}
			Chunk c = {};
			c.size = std::max<UINT64>(32ull << 20, bytes + alignment);
			D3D12_HEAP_PROPERTIES heap = HeapOf(D3D12_HEAP_TYPE_UPLOAD);
			D3D12_RESOURCE_DESC desc = BufferOf(c.size);
			HRESULT hr = device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
			                                             __uuidof(ID3D12Resource), (void **)&c.buffer);
			if (FAILED(hr)) HostFatal("d3d12: out of memory for buffers (%llu bytes, %zu chunks, %08lx)", (unsigned long long)bytes, f.chunks.size(), (unsigned long)hr);
			D3D12_RANGE none = { 0, 0 };
			c.buffer->Map(0, &none, (void **)&c.mapped);
			c.address = c.buffer->GetGPUVirtualAddress();
			f.chunks.push_back(c);
			f.chunk = f.chunks.size() - 1;
		}
	}

	// ---- the geometry pool --------------------------------------------------------------------------------------------

	Page * CreatePage(UINT bytes) {
		Page * p = new Page;
		D3D12_HEAP_PROPERTIES heap = HeapOf(D3D12_HEAP_TYPE_DEFAULT);
		D3D12_RESOURCE_DESC desc = BufferOf(bytes);
		if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COMMON, nullptr,
		                                           __uuidof(ID3D12Resource), (void **)&p->buffer))) {
			delete p;
			return nullptr;
		}
		p->address = p->buffer->GetGPUVirtualAddress();
		p->size = bytes;
		return p;
	}

	bool AllocateBlock(UINT bytes, Span & block) {
		UINT size = 8;
		while (size <= 20 && (1u << size) < bytes) size++;
		block = {};
		if (size > 20) {
			block.page = CreatePage(bytes);
			return block.page != nullptr;
		}
		if (!pool.free[size].empty()) {
			block.handle = pool.free[size].back();
			pool.free[size].pop_back();
		} else {
			if (pool.used + (1u << size) > Pool::PAGE) {
				Page * page = CreatePage(Pool::PAGE);
				if (!page) return false;
				pool.pages.push_back(page);
				pool.used = 0;
			}
			block.handle = (uint32_t)(pool.pages.size() - 1) << 14 | pool.used >> 8;
			pool.used += 1u << size;
		}
		block.size = (uint8_t)size;
		block.page = pool.pages[block.handle >> 14];
		block.offset = (block.handle & 0x3FFF) << 8;
		return true;
	}

	void FreeBlock(Span & block) {
		if (block.size) {
			pool.free[block.size].push_back(block.handle);
		} else if (block.page) {
			// (not among the pages touched: the command lists that used it are done)
			block.page->buffer->Release();
			delete block.page;
		}
		block = {};
	}

	// Data into a page, copied there before the draws that follow.
	void Upload(Page * page, UINT offset, const void * data, UINT bytes) {
		Slice staged = Stream(bytes, 4);
		memcpy(staged.data, data, bytes);
		UsePage(page, D3D12_RESOURCE_STATE_COPY_DEST);
		list->CopyBufferRegion(page->buffer, offset, staged.buffer, staged.offset, bytes);
	}

	// ---- textures -------------------------------------------------------------------------------------------------------

	void Destroy(Texture * t) {
		if (t->depth) depths.Give(t->target);
		else targets.Give(t->target);
		views.Give(t->view);
		if (t->resource) t->resource->Release();
		if (t->msaa) t->msaa->Release();
		delete t;
	}

	// The average of a multisampled target's samples, for what reads it.
	void Resolve(Texture * t) {
		if (!t->msaa || !t->dirty) return;
		UseSamples(t, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
		Use(t, D3D12_RESOURCE_STATE_RESOLVE_DEST);
		list->ResolveSubresource(t->resource, 0, t->msaa, 0, t->format);
		t->dirty = false;
	}

	UINT SamplerFor(const Sampler & s) {
		static std::string key;
		key.assign((const char *)&s, sizeof s);
		auto it = samplers.find(key);
		if (it != samplers.end()) return it->second;
		static const D3D12_TEXTURE_ADDRESS_MODE address[] = { D3D12_TEXTURE_ADDRESS_MODE_WRAP, D3D12_TEXTURE_ADDRESS_MODE_MIRROR,
		                                                      D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_BORDER };
		D3D12_SAMPLER_DESC desc = {};
		desc.Filter = s.anisotropic ? D3D12_FILTER_ANISOTROPIC : D3D12_ENCODE_BASIC_FILTER(s.minLinear, s.magLinear, s.mipLinear, 0);
		desc.AddressU = address[s.address[0]];
		desc.AddressV = address[s.address[1]];
		desc.AddressW = address[s.address[2]];
		desc.MipLODBias = s.lodBias;
		desc.MaxAnisotropy = std::clamp<UINT>(s.maxAnisotropy, 1, 16);
		desc.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
		memcpy(desc.BorderColor, s.border, sizeof desc.BorderColor);
		desc.MaxLOD = s.maxLod;
		UINT index = samplerHeap.Take();
		if (index == NONE) {
			// the heap of samplers is full (2048 kinds): the first one made stands in
			static bool logged;
			if (!logged) logged = true, HostLog("d3d12: more kinds of samplers than the heap has room for");
			return 0;
		}
		device->CreateSampler(&desc, samplerHeap.Cpu(index));
		samplers[key] = index;
		return index;
	}

	// The picture of a view over a part of a target, filtered: three vertices, no buffers.
	ID3D12PipelineState * BlitPipeline(DXGI_FORMAT format) {
		ID3D12PipelineState *& pipeline = blitPipelines[format];
		if (pipeline) return pipeline;
		D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
		desc.pRootSignature = rootSignature;
		desc.VS = { blitVertex->GetBufferPointer(), blitVertex->GetBufferSize() };
		desc.PS = { blitPixel->GetBufferPointer(), blitPixel->GetBufferSize() };
		desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		desc.SampleMask = 0xFFFFFFFF;
		desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
		desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
		desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		desc.NumRenderTargets = 1;
		desc.RTVFormats[0] = format;
		desc.SampleDesc.Count = 1;
		HRESULT hr = device->CreateGraphicsPipelineState(&desc, __uuidof(ID3D12PipelineState), (void **)&pipeline);
		if (FAILED(hr)) Fail("the pipeline of a copy", hr);
		return pipeline;
	}

	void Blit(UINT view, D3D12_CPU_DESCRIPTOR_HANDLE target, DXGI_FORMAT format, float x, float y, float width, float height) {
		ID3D12PipelineState * pipeline = BlitPipeline(format);
		if (!pipeline) return;
		list->OMSetRenderTargets(1, &target, FALSE, nullptr);
		list->SetPipelineState(pipeline);
		D3D12_VIEWPORT viewport = { x, y, width, height, 0, 1 };
		D3D12_RECT scissor = { (LONG)x, (LONG)y, (LONG)ceilf(x + width), (LONG)ceilf(y + height) };
		list->RSSetViewports(1, &viewport);
		list->RSSetScissorRects(1, &scissor);
		list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		list->SetGraphicsRootDescriptorTable(2, views.Gpu(view));
		list->SetGraphicsRootDescriptorTable(6, samplerHeap.Gpu(blitSampler));
		list->DrawInstanced(3, 1, 0, 0);
		Forget();
	}

	// The levels of a texture below its first, each drawn from the one above.
	void MakeMipmaps(Texture * t, UINT width, UINT height, UINT levels) {
		Transition(t->resource, D3D12_RESOURCE_STATE_COPY_DEST, SAMPLED, 0);
		for (UINT level = 1; level < levels; level++) {
			UINT from = views.Take(), to = targets.Take();
			if (from == NONE || to == NONE) {
				views.Give(from);
				targets.Give(to);
				Transition(t->resource, D3D12_RESOURCE_STATE_COPY_DEST, SAMPLED, level);
				continue;
			}
			D3D12_SHADER_RESOURCE_VIEW_DESC sv = {};
			sv.Format = COLOUR_FORMAT;
			sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
			sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
			sv.Texture2D.MostDetailedMip = level - 1;
			sv.Texture2D.MipLevels = 1;
			device->CreateShaderResourceView(t->resource, &sv, views.Cpu(from));
			D3D12_RENDER_TARGET_VIEW_DESC tv = {};
			tv.Format = COLOUR_FORMAT;
			tv.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
			tv.Texture2D.MipSlice = level;
			device->CreateRenderTargetView(t->resource, &tv, targets.Cpu(to));
			Transition(t->resource, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET, level);
			Blit(from, targets.Cpu(to), COLOUR_FORMAT, 0, 0, (float)std::max(width >> level, 1u), (float)std::max(height >> level, 1u));
			Transition(t->resource, D3D12_RESOURCE_STATE_RENDER_TARGET, SAMPLED, level);
			frame().releasedViews.push_back(from);   // read when the commands run
			targets.Give(to);                        // read when they were recorded
		}
		t->state = SAMPLED;
	}

	// ---- pipelines ------------------------------------------------------------------------------------------------------

	static D3D12_BLEND Blend(uint8_t v) {
		static const D3D12_BLEND map[] = {
			D3D12_BLEND_ZERO, D3D12_BLEND_ONE, D3D12_BLEND_SRC_COLOR, D3D12_BLEND_INV_SRC_COLOR, D3D12_BLEND_SRC_ALPHA,
			D3D12_BLEND_INV_SRC_ALPHA, D3D12_BLEND_DEST_ALPHA, D3D12_BLEND_INV_DEST_ALPHA, D3D12_BLEND_DEST_COLOR,
			D3D12_BLEND_INV_DEST_COLOR, D3D12_BLEND_SRC_ALPHA_SAT, D3D12_BLEND_BLEND_FACTOR, D3D12_BLEND_INV_BLEND_FACTOR };
		return map[v];
	}
	static D3D12_STENCIL_OP StencilOp(uint8_t v) {
		static const D3D12_STENCIL_OP map[] = {
			D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_ZERO, D3D12_STENCIL_OP_REPLACE, D3D12_STENCIL_OP_INCR_SAT,
			D3D12_STENCIL_OP_DECR_SAT, D3D12_STENCIL_OP_INVERT, D3D12_STENCIL_OP_INCR, D3D12_STENCIL_OP_DECR };
		return map[v];
	}

	ID3D12PipelineState * PipelineFor(const Draw & r) {
		PipelineKey k;
		memset(&k, 0, sizeof k);
		k.vs = r.vertexShader;
		k.ps = r.pixelShader;
		k.state = r.state;
		// strips and lists of the same kind of primitive are one pipeline
		k.state.topology = r.state.topology == TOPOLOGY_LINE_STRIP ? TOPOLOGY_LINES
		                 : r.state.topology == TOPOLOGY_TRIANGLE_STRIP ? TOPOLOGY_TRIANGLES : r.state.topology;
		k.targets = (r.depth != nullptr) | (r.motion != nullptr) << 1 | (uint32_t)r.colour->samples << 8 | (uint32_t)r.colour->format << 16;
		// most draws are of the pipeline of the draw before
		if (lastPipeline && k == lastPipelineKey) return lastPipeline;
		auto it = pipelines.find(k);
		if (it != pipelines.end()) {
			lastPipelineKey = k;
			lastPipeline = it->second;
			return it->second;
		}
		const State & s = r.state;
		D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
		desc.pRootSignature = rootSignature;
		desc.VS = { r.vertexShader->code->GetBufferPointer(), r.vertexShader->code->GetBufferSize() };
		desc.PS = { r.pixelShader->code->GetBufferPointer(), r.pixelShader->code->GetBufferSize() };
		D3D12_INPUT_ELEMENT_DESC elements[16];
		UINT count = 0;
		for (int i = 0; i < 16; i++)
			if (r.vertexShader->attributes & (1 << i)) {
				elements[count] = { "ATTR", (UINT)i, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, count * 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 };
				count++;
			}
		desc.InputLayout = { elements, count };
		desc.BlendState.IndependentBlendEnable = r.motion != nullptr;
		auto & t = desc.BlendState.RenderTarget[0];
		t.BlendEnable = s.blendEnable;
		t.SrcBlend = Blend(s.srcColour);
		t.DestBlend = Blend(s.dstColour);
		t.SrcBlendAlpha = Blend(s.srcAlpha);
		t.DestBlendAlpha = Blend(s.dstAlpha);
		t.BlendOp = t.BlendOpAlpha = (D3D12_BLEND_OP)(s.blendOp + 1);
		t.LogicOp = D3D12_LOGIC_OP_NOOP;
		t.RenderTargetWriteMask = s.writeMask;
		// the motion of what is drawn replaces that of what it covers
		auto & m = desc.BlendState.RenderTarget[1];
		m.SrcBlend = m.SrcBlendAlpha = D3D12_BLEND_ONE;
		m.DestBlend = m.DestBlendAlpha = D3D12_BLEND_ZERO;
		m.BlendOp = m.BlendOpAlpha = D3D12_BLEND_OP_ADD;
		m.LogicOp = D3D12_LOGIC_OP_NOOP;
		m.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
		desc.SampleMask = 0xFFFFFFFF;
		desc.RasterizerState.FillMode = s.wireframe ? D3D12_FILL_MODE_WIREFRAME : D3D12_FILL_MODE_SOLID;
		desc.RasterizerState.CullMode = s.cull == CULL_FRONT ? D3D12_CULL_MODE_FRONT : s.cull == CULL_BACK ? D3D12_CULL_MODE_BACK : D3D12_CULL_MODE_NONE;
		desc.RasterizerState.DepthBias = s.depthBias;
		desc.RasterizerState.DepthClipEnable = TRUE;
		desc.RasterizerState.MultisampleEnable = r.colour->samples > 1;
		desc.DepthStencilState.DepthEnable = s.depthEnable;
		desc.DepthStencilState.DepthWriteMask = s.depthWrite ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
		desc.DepthStencilState.DepthFunc = (D3D12_COMPARISON_FUNC)(s.depthFunc + 1);
		desc.DepthStencilState.StencilEnable = s.stencilEnable;
		desc.DepthStencilState.StencilReadMask = s.stencilRead;
		desc.DepthStencilState.StencilWriteMask = s.stencilWrite;
		desc.DepthStencilState.FrontFace.StencilFailOp = StencilOp(s.stencilFail);
		desc.DepthStencilState.FrontFace.StencilDepthFailOp = StencilOp(s.stencilDepthFail);
		desc.DepthStencilState.FrontFace.StencilPassOp = StencilOp(s.stencilPass);
		desc.DepthStencilState.FrontFace.StencilFunc = (D3D12_COMPARISON_FUNC)(s.stencilFunc + 1);
		desc.DepthStencilState.BackFace = desc.DepthStencilState.FrontFace;
		desc.PrimitiveTopologyType = s.topology == TOPOLOGY_POINTS ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT
		                           : s.topology == TOPOLOGY_LINES || s.topology == TOPOLOGY_LINE_STRIP ? D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE
		                           : D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		desc.NumRenderTargets = r.motion ? 2 : 1;
		desc.RTVFormats[0] = r.colour->format;
		if (r.motion) desc.RTVFormats[1] = MOTION_FORMAT;
		desc.DSVFormat = r.depth ? DEPTH_FORMAT : DXGI_FORMAT_UNKNOWN;
		desc.SampleDesc.Count = r.colour->samples;
		double start = HostSeconds();
		ID3D12PipelineState * pipeline = nullptr;
		HRESULT hr = device->CreateGraphicsPipelineState(&desc, __uuidof(ID3D12PipelineState), (void **)&pipeline);
		g_spent[SPENT_COMPILE] += HostSeconds() - start;
		if (FAILED(hr)) {
			static int logged;
			if (logged++ < 5) HostLog("d3d12: pipeline failed (%08lx)", (unsigned long)hr);
			pipeline = nullptr;
		}
		pipelines[k] = pipeline;
		return pipeline;
	}

	// ---- setup ----------------------------------------------------------------------------------------------------------

	bool Fail(const char * what, HRESULT hr = S_OK) {
		HostLog("d3d12: %s (%08lx)", what, (unsigned long)hr);
		return false;
	}

	bool CreateDevice(IDXGIFactory4 * factory) {
		// d3d12.dll is delay-loaded (build.py): calling into it where Windows has none would end the game
		if (!LoadLibraryW(L"d3d12.dll")) return Fail("this Windows has no d3d12.dll");
		if (getenv("JSRF_D3DDEBUG") && atoi(getenv("JSRF_D3DDEBUG"))) {
			ID3D12Debug * debug = nullptr;
			if (SUCCEEDED(D3D12GetDebugInterface(__uuidof(ID3D12Debug), (void **)&debug))) {
				debug->EnableDebugLayer();
				debug->Release();
				HostLog("d3d12: the debug layer is on");
			} else {
				HostLog("d3d12: no debug layer (Windows' Graphics Tools are not installed)");
			}
		}
		// the fastest card of the machine
		IDXGIAdapter1 * adapter = nullptr;
		IDXGIFactory6 * factory6 = nullptr;
		if (SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory6), (void **)&factory6))) {
			for (UINT i = 0; factory6->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1),
			                                                     (void **)&adapter) != DXGI_ERROR_NOT_FOUND; i++) {
				DXGI_ADAPTER_DESC1 desc;
				adapter->GetDesc1(&desc);
				if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) &&
				    SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), nullptr)))
					break;
				adapter->Release();
				adapter = nullptr;
			}
			factory6->Release();
		}
		HRESULT hr = D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), (void **)&device);
		if (adapter) {
			DXGI_ADAPTER_DESC1 desc;
			adapter->GetDesc1(&desc);
			if (SUCCEEDED(hr)) {
				// the driver's version (the user-mode driver's, as Windows shows it) and the card's memory
				LARGE_INTEGER umd = {};
				adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd);
				HostLog("d3d12: %ls, driver %u.%u.%u.%u, %llu MB of video memory, vendor %04x device %04x", desc.Description,
				        HIWORD(umd.HighPart), LOWORD(umd.HighPart), HIWORD(umd.LowPart), LOWORD(umd.LowPart),
				        (unsigned long long)desc.DedicatedVideoMemory >> 20, desc.VendorId, desc.DeviceId);
			}
			adapter->Release();
		}
		if (FAILED(hr)) return Fail("no device", hr);
		device->QueryInterface(__uuidof(ID3D12InfoQueue), (void **)&messages);
		D3D12_COMMAND_QUEUE_DESC qd = {};
		qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
		if (FAILED(hr = device->CreateCommandQueue(&qd, __uuidof(ID3D12CommandQueue), (void **)&queue))) return Fail("command queue", hr);
		for (Frame & f : frames)
			if (FAILED(hr = device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), (void **)&f.allocator)))
				return Fail("command allocator", hr);
		if (FAILED(hr = device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames[0].allocator, nullptr,
		                                          __uuidof(ID3D12GraphicsCommandList), (void **)&list)))
			return Fail("command list", hr);
		list->Close();
		if (FAILED(hr = device->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), (void **)&fence))) return Fail("fence", hr);
		fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
		return true;
	}

	bool CreateSwapChain(IDXGIFactory4 * factory, HWND window) {
		IDXGIFactory5 * factory5 = nullptr;
		BOOL allowTearing = FALSE;
		if (SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory5), (void **)&factory5))) {
			factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowTearing, sizeof allowTearing);
			factory5->Release();
		}
		// with a variable refresh display or none, frames leave when they are done (fullscreen is a window too)
		tearing = allowTearing != 0;
		DXGI_SWAP_CHAIN_DESC1 desc = {};
		desc.Width = outputWidth;
		desc.Height = outputHeight;
		desc.Format = COLOUR_FORMAT;
		desc.SampleDesc.Count = 1;
		desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		desc.BufferCount = 3;
		desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		desc.Flags = SwapChainFlags();
		IDXGISwapChain1 * chain = nullptr;
		HRESULT hr = factory->CreateSwapChainForHwnd(queue, window, &desc, nullptr, nullptr, &chain);
		if (FAILED(hr)) return Fail("swap chain", hr);
		factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
		hr = chain->QueryInterface(__uuidof(IDXGISwapChain3), (void **)&swapChain);
		chain->Release();
		if (FAILED(hr)) return Fail("swap chain 3", hr);
		return GetSwapBuffers();
	}

	UINT SwapChainFlags() { return tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0; }

	bool GetSwapBuffers() {
		DXGI_SWAP_CHAIN_DESC1 desc;
		swapChain->GetDesc1(&desc);
		for (UINT i = 0; i < desc.BufferCount; i++) {
			ID3D12Resource * buffer = nullptr;
			if (FAILED(swapChain->GetBuffer(i, __uuidof(ID3D12Resource), (void **)&buffer))) return Fail("swap chain buffer");
			swapBuffers.push_back(buffer);
			if (swapTargets.size() <= i) swapTargets.push_back(targets.Take());
			device->CreateRenderTargetView(buffer, nullptr, targets.Cpu(swapTargets[i]));
		}
		return true;
	}

	bool CreateObjects() {
		if (!views.Init(device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 1 << 16, true) ||
		    !samplerHeap.Init(device, D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, 2048, true) ||
		    !targets.Init(device, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 4096, false) ||
		    !depths.Init(device, D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1024, false))
			return Fail("descriptor heaps");
		// gpu.h's layout: the constants b0 (vertex) and b1 (pixel), then a table each for t0-t3 and s0-s3
		D3D12_DESCRIPTOR_RANGE ranges[8] = {};
		D3D12_ROOT_PARAMETER parameters[10] = {};
		for (UINT i = 0; i < 2; i++) {
			parameters[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
			parameters[i].Descriptor.ShaderRegister = i;
			parameters[i].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
		}
		for (UINT i = 0; i < 8; i++) {
			ranges[i].RangeType = i < 4 ? D3D12_DESCRIPTOR_RANGE_TYPE_SRV : D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER;
			ranges[i].NumDescriptors = 1;
			ranges[i].BaseShaderRegister = i & 3;
			parameters[2 + i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
			parameters[2 + i].DescriptorTable = { 1, &ranges[i] };
			parameters[2 + i].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
		}
		D3D12_ROOT_SIGNATURE_DESC rd = { 10, parameters, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
		ID3DBlob * blob = nullptr, * errors = nullptr;
		HRESULT hr = D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors);
		if (FAILED(hr)) return Fail(errors ? (const char *)errors->GetBufferPointer() : "root signature", hr);
		hr = device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), __uuidof(ID3D12RootSignature), (void **)&rootSignature);
		blob->Release();
		if (FAILED(hr)) return Fail("root signature", hr);

		static const char vs[] = "void main(uint id : SV_VertexID, out float4 p : SV_Position, out float2 uv : TEXCOORD0) {"
		                         " uv = float2((id << 1) & 2, id & 2); p = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1); }";
		static const char ps[] = "Texture2D t : register(t0); SamplerState s : register(s0);"
		                         " float4 main(float4 p : SV_Position, float2 uv : TEXCOORD0) : SV_Target { return t.Sample(s, uv); }";
		if (FAILED(D3DCompile(vs, sizeof vs - 1, nullptr, nullptr, nullptr, "main", "vs_5_0", 0, 0, &blitVertex, nullptr)) ||
		    FAILED(D3DCompile(ps, sizeof ps - 1, nullptr, nullptr, nullptr, "main", "ps_5_0", 0, 0, &blitPixel, nullptr)))
			return Fail("the shaders of a copy");
		if (!BlitPipeline(COLOUR_FORMAT)) return false;
		Sampler smooth;
		memset(&smooth, 0, sizeof smooth);
		smooth.minLinear = smooth.magLinear = 1;
		smooth.address[0] = smooth.address[1] = smooth.address[2] = ADDRESS_CLAMP;
		smooth.maxAnisotropy = 1;
		smooth.maxLod = 1000.0f;
		blitSampler = SamplerFor(smooth);
		return true;
	}

	// A texture of ours, not of the game's draws: DLAA's result.
	Texture * CreateOutput(UINT width, UINT height, DXGI_FORMAT format) {
		Texture * t = new Texture;
		t->width = width;
		t->height = height;
		t->format = format;
		D3D12_HEAP_PROPERTIES heap = HeapOf(D3D12_HEAP_TYPE_DEFAULT);
		D3D12_RESOURCE_DESC desc = {};
		desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		desc.Width = width;
		desc.Height = height;
		desc.DepthOrArraySize = desc.MipLevels = 1;
		desc.Format = format;
		desc.SampleDesc.Count = 1;
		desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
		t->state = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
		t->view = views.Take();
		if (t->view == NONE || FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, t->state, nullptr,
		                                                              __uuidof(ID3D12Resource), (void **)&t->resource))) {
			views.Give(t->view);
			delete t;
			return nullptr;
		}
		device->CreateShaderResourceView(t->resource, nullptr, views.Cpu(t->view));
		return t;
	}

	bool StartNgx() {
		if (ngxTried) return ngxReady;
		ngxTried = true;
		wchar_t path[MAX_PATH];
		GetModuleFileNameW(nullptr, path, MAX_PATH);
		std::wstring folder = path;
		folder = folder.substr(0, folder.find_last_of(L'\\') + 1);
		if (GetFileAttributesW((folder + L"nvngx_dlss.dll").c_str()) == INVALID_FILE_ATTRIBUTES) {
			HostLog("dlaa: nvngx_dlss.dll is missing beside the executable");
			return false;
		}
		std::wstring logs = folder + L"logs";
		CreateDirectoryW(logs.c_str(), nullptr);
		// NGX's own memory is not the game's (host/crt.cpp)
		long held = g_hostHoldingLow;
		g_hostHoldingLow = 1;
		NVSDK_NGX_Result r = NVSDK_NGX_D3D12_Init_with_ProjectID("7c1d4e52-3b0a-4f6e-9a57-2e8f0c6b41d3", NVSDK_NGX_ENGINE_TYPE_CUSTOM,
		                                                         JET2_VERSION, logs.c_str(), device);
		if (NVSDK_NGX_SUCCEED(r)) r = NVSDK_NGX_D3D12_GetCapabilityParameters(&ngxParameters);
		g_hostHoldingLow = held;
		if (NVSDK_NGX_FAILED(r) || !ngxParameters) {
			HostLog("dlaa: NGX did not start (%08x): an NVIDIA RTX card and a current driver are needed", (unsigned)r);
			return false;
		}
		int available = 0, driver = 0, reason = 0;
		ngxParameters->Get(NVSDK_NGX_Parameter_SuperSampling_Available, &available);
		ngxParameters->Get(NVSDK_NGX_Parameter_SuperSampling_NeedsUpdatedDriver, &driver);
		ngxParameters->Get(NVSDK_NGX_Parameter_SuperSampling_FeatureInitResult, &reason);
		if (!available) {
			HostLog("dlaa: DLSS is not available on this card (%08x)%s", (unsigned)reason, driver ? ": the driver is too old" : "");
			return false;
		}
		ngxReady = true;
		return true;
	}

	// DLSS for pictures of that size, made again when the size changes.
	bool MakeDlss(UINT width, UINT height, DXGI_FORMAT format) {
		if (dlss && dlssWidth == width && dlssHeight == height && dlssFormat == format) return true;
		if (dlss || dlssOutput) {
			// what the commands sent so far use of them is done first
			Execute();
			Wait(fenceValue);
			Begin();
			if (dlss) NVSDK_NGX_D3D12_ReleaseFeature(dlss);
			if (dlssOutput) Destroy(dlssOutput);
			dlss = nullptr;
			dlssOutput = nullptr;
		}
		// HDR's pictures are floats, with what is brighter than white: the result holds as much
		dlssOutput = CreateOutput(width, height, format == FLOAT_FORMAT ? FLOAT_FORMAT : DXGI_FORMAT_R8G8B8A8_UNORM);
		if (!dlssOutput) return false;
		// DLAA: the picture comes out at the size it goes in; preset K is DLSS 4's transformer model
		NVSDK_NGX_DLSS_Create_Params create = {};
		create.Feature.InWidth = create.Feature.InTargetWidth = width;
		create.Feature.InHeight = create.Feature.InTargetHeight = height;
		create.Feature.InPerfQualityValue = NVSDK_NGX_PerfQuality_Value_DLAA;
		create.InFeatureCreateFlags = NVSDK_NGX_DLSS_Feature_Flags_MVLowRes;
		static const char * linear = getenv("JSRF_DLSS_HDR");
		if (format == FLOAT_FORMAT && !(linear && !atoi(linear))) create.InFeatureCreateFlags |= NVSDK_NGX_DLSS_Feature_Flags_IsHDR;
		NVSDK_NGX_Parameter_SetUI(ngxParameters, NVSDK_NGX_Parameter_DLSS_Hint_Render_Preset_DLAA, NVSDK_NGX_DLSS_Hint_Render_Preset_K);
		long held = g_hostHoldingLow;
		g_hostHoldingLow = 1;
		NVSDK_NGX_Result r = NGX_D3D12_CREATE_DLSS_EXT(list, 1, 1, &dlss, ngxParameters, &create);
		g_hostHoldingLow = held;
		Bind();
		if (NVSDK_NGX_FAILED(r)) {
			HostLog("dlaa: DLSS could not be made for %ux%u (%08x)", width, height, (unsigned)r);
			dlss = nullptr;
			return false;
		}
		dlssWidth = width;
		dlssHeight = height;
		dlssFormat = format;
		HostLog("dlaa: DLSS %ux%u", width, height);
		return true;
	}

public:
	bool Init(HWND w, UINT width, UINT height) {
		window = w;
		outputWidth = width;
		outputHeight = height;
		IDXGIFactory4 * factory = nullptr;
		HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory4), (void **)&factory);
		if (FAILED(hr)) return Fail("DXGI", hr);
		bool made = CreateDevice(factory) && CreateObjects() && CreateSwapChain(factory, window);
		factory->Release();
		if (!made) return false;
		Begin();
		uint32_t white = 0xFFFFFFFF;
		TextureDesc d;
		SubData sub = { &white, 4, 4 };
		blank = CreateTexture(d, &sub);
		return blank != nullptr;
	}

	const char * Name() override { return "D3D12"; }

	Texture * CreateTexture(const TextureDesc & d, const SubData * initial) override {
		static const DXGI_FORMAT formats[] = { COLOUR_FORMAT, DXGI_FORMAT_BC1_UNORM, DXGI_FORMAT_BC2_UNORM, DXGI_FORMAT_BC3_UNORM,
		                                       DXGI_FORMAT_R24G8_TYPELESS, MOTION_FORMAT, FLOAT_FORMAT, HDR10_FORMAT };
		bool depth = d.format == FORMAT_DEPTH, target = d.target || d.generateMips;
		UINT levels = d.kind == KIND_2D && d.target ? 1 : d.levels;
		if (d.generateMips) {
			levels = 1;
			while (std::max(d.width, d.height) >> levels) levels++;
		}
		UINT samples = d.target && d.kind == KIND_2D ? std::max(d.samples, 1u) : 1;
		Texture * t = new Texture;
		t->width = d.width;
		t->height = d.height;
		t->depth = depth;
		t->format = formats[d.format];
		t->samples = (uint8_t)samples;
		D3D12_HEAP_PROPERTIES heap = HeapOf(D3D12_HEAP_TYPE_DEFAULT);
		D3D12_RESOURCE_DESC desc = {};
		desc.Dimension = d.kind == KIND_3D ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		desc.Width = d.width;
		desc.Height = d.height;
		desc.DepthOrArraySize = (UINT16)(d.kind == KIND_3D ? d.depth : d.kind == KIND_CUBE ? 6 : 1);
		desc.MipLevels = (UINT16)levels;
		desc.Format = formats[d.format];
		desc.SampleDesc.Count = depth ? samples : 1;
		desc.Flags = depth ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL : target ? D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET : D3D12_RESOURCE_FLAG_NONE;
		D3D12_CLEAR_VALUE clear = {};
		clear.Format = depth ? DEPTH_FORMAT : desc.Format;
		if (depth) clear.DepthStencil.Depth = 1;
		else if (d.format == FORMAT_BGRA8 || d.format == FORMAT_FLOAT16 || d.format == FORMAT_HDR10) clear.Color[3] = 1;
		t->state = depth ? D3D12_RESOURCE_STATE_DEPTH_WRITE : initial ? D3D12_RESOURCE_STATE_COPY_DEST : SAMPLED;
		HRESULT hr = device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, t->state, depth || d.target ? &clear : nullptr,
		                                             __uuidof(ID3D12Resource), (void **)&t->resource);
		if (SUCCEEDED(hr)) {
			if (depth) t->target = depths.Take();
			else t->view = views.Take();
			if (!depth && d.target) t->target = targets.Take();
			if ((depth ? t->target : t->view) == NONE || (!depth && d.target && t->target == NONE)) hr = E_OUTOFMEMORY;
		}
		if (FAILED(hr)) {
			HostLog("d3d12: texture %ux%u format %d failed: %08lx", d.width, d.height, d.format, (unsigned long)hr);
			Destroy(t);
			return nullptr;
		}
		if (depth) {
			D3D12_DEPTH_STENCIL_VIEW_DESC dv = {};
			dv.Format = DEPTH_FORMAT;
			dv.ViewDimension = samples > 1 ? D3D12_DSV_DIMENSION_TEXTURE2DMS : D3D12_DSV_DIMENSION_TEXTURE2D;
			device->CreateDepthStencilView(t->resource, &dv, depths.Cpu(t->target));
			return t;
		}
		if (d.kind == KIND_CUBE) {
			D3D12_SHADER_RESOURCE_VIEW_DESC sv = {};
			sv.Format = desc.Format;
			sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
			sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
			sv.TextureCube.MipLevels = levels;
			device->CreateShaderResourceView(t->resource, &sv, views.Cpu(t->view));
		} else {
			device->CreateShaderResourceView(t->resource, nullptr, views.Cpu(t->view));
		}
		if (d.target && samples > 1) {
			D3D12_RESOURCE_DESC md = desc;
			md.SampleDesc.Count = samples;
			t->msaaState = D3D12_RESOURCE_STATE_RENDER_TARGET;
			if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &md, t->msaaState, &clear, __uuidof(ID3D12Resource),
			                                           (void **)&t->msaa))) {
				// (the caller makes it again without samples)
				Destroy(t);
				return nullptr;
			}
		}
		if (d.target) device->CreateRenderTargetView(t->msaa ? t->msaa : t->resource, nullptr, targets.Cpu(t->target));
		if (initial) {
			UINT layers = d.kind == KIND_CUBE ? 6 : 1, count = d.generateMips ? 1 : layers * levels;
			std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> footprints(count);
			std::vector<UINT> rows(count);
			std::vector<UINT64> rowBytes(count);
			UINT64 total = 0;
			device->GetCopyableFootprints(&desc, 0, count, 0, footprints.data(), rows.data(), rowBytes.data(), &total);
			Slice staged = Stream(total, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
			for (UINT i = 0; i < count; i++) {
				const D3D12_PLACED_SUBRESOURCE_FOOTPRINT & f = footprints[i];
				const SubData & s = initial[i];
				for (UINT z = 0; z < f.Footprint.Depth; z++)
					for (UINT y = 0; y < rows[i]; y++)
						memcpy(staged.data + f.Offset + ((size_t)z * rows[i] + y) * f.Footprint.RowPitch,
						       (const BYTE *)s.data + (size_t)z * s.slicePitch + (size_t)y * s.rowPitch, (size_t)rowBytes[i]);
				D3D12_TEXTURE_COPY_LOCATION to = {}, from = {};
				to.pResource = t->resource;
				to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
				to.SubresourceIndex = i;
				from.pResource = staged.buffer;
				from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
				from.PlacedFootprint = f;
				from.PlacedFootprint.Offset += staged.offset;
				list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
			}
			if (d.generateMips) MakeMipmaps(t, d.width, d.height, levels);
		}
		return t;
	}

	void Release(Texture * t) override {
		if (t) frame().released.push_back(t);
	}

	void ClearColour(Texture * target, const float rgba[4], const RECT * rects, UINT count) override {
		if (target->target == NONE || target->depth) return;
		target->dirty = true;
		UseTarget(target);
		if (!rects) {
			list->ClearRenderTargetView(targets.Cpu(target->target), rgba, 0, nullptr);
			return;
		}
		std::vector<D3D12_RECT> clipped;
		for (UINT i = 0; i < count; i++) {
			D3D12_RECT r = { std::max(rects[i].left, 0L), std::max(rects[i].top, 0L), std::min(rects[i].right, (LONG)target->width),
			                 std::min(rects[i].bottom, (LONG)target->height) };
			if (r.right > r.left && r.bottom > r.top) clipped.push_back(r);
		}
		if (!clipped.empty()) list->ClearRenderTargetView(targets.Cpu(target->target), rgba, (UINT)clipped.size(), clipped.data());
	}

	void ClearDepth(Texture * target, bool depth, bool stencil, float z, uint8_t s) override {
		if (!target->depth || !(depth || stencil)) return;
		Use(target, D3D12_RESOURCE_STATE_DEPTH_WRITE);
		list->ClearDepthStencilView(depths.Cpu(target->target),
		                            (depth ? D3D12_CLEAR_FLAG_DEPTH : (D3D12_CLEAR_FLAGS)0) | (stencil ? D3D12_CLEAR_FLAG_STENCIL : (D3D12_CLEAR_FLAGS)0),
		                            z, s, 0, nullptr);
	}

	void CopyPicture(ID3D12Resource * to, ID3D12Resource * from, UINT width, UINT height, UINT x = 0, UINT y = 0) {
		D3D12_TEXTURE_COPY_LOCATION dst = {}, src = {};
		dst.pResource = to;
		src.pResource = from;
		D3D12_BOX box = { 0, 0, 0, width, height, 1 };
		list->CopyTextureRegion(&dst, x, y, 0, &src, &box);
	}

	void Copy(Texture * to, Texture * from) override {
		if (to == from) return;
		UINT width = std::min(to->width, from->width), height = std::min(to->height, from->height);
		if (to->msaa && from->msaa && to->samples == from->samples) {
			if (to->width != from->width || to->height != from->height) return;   // samples are copied whole
			UseSamples(from, D3D12_RESOURCE_STATE_COPY_SOURCE);
			UseSamples(to, D3D12_RESOURCE_STATE_COPY_DEST);
			list->CopyResource(to->msaa, from->msaa);
			to->dirty = true;
			return;
		}
		Resolve(from);
		if (to->msaa) {
			// its samples keep what they had: only what reads it sees the copy, until it is drawn to again
			static bool logged;
			if (!logged) logged = true, HostLog("d3d12: copy of a plain picture into a multisampled target");
		}
		Use(from, D3D12_RESOURCE_STATE_COPY_SOURCE);
		Use(to, D3D12_RESOURCE_STATE_COPY_DEST);
		CopyPicture(to->resource, from->resource, width, height);
	}

	UINT Samples(UINT wanted) override {
		UINT samples = 1;
		for (UINT n = 2; n <= wanted && n <= 8; n *= 2) {
			D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS colour = { COLOUR_FORMAT, n }, depth = { DEPTH_FORMAT, n };
			if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &colour, sizeof colour)) &&
			    SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &depth, sizeof depth)) &&
			    colour.NumQualityLevels && depth.NumQualityLevels)
				samples = n;
		}
		return samples;
	}

	bool Read(Texture * texture, std::vector<uint8_t> & pixels, UINT & width, UINT & height) override {
		if (texture->depth) return false;
		Resolve(texture);
		D3D12_RESOURCE_DESC desc = texture->resource->GetDesc();
		D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint;
		UINT64 total = 0;
		device->GetCopyableFootprints(&desc, 0, 1, 0, &footprint, nullptr, nullptr, &total);
		D3D12_HEAP_PROPERTIES heap = HeapOf(D3D12_HEAP_TYPE_READBACK);
		D3D12_RESOURCE_DESC bd = BufferOf(total);
		ID3D12Resource * buffer = nullptr;
		if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
		                                           __uuidof(ID3D12Resource), (void **)&buffer)))
			return false;
		Use(texture, D3D12_RESOURCE_STATE_COPY_SOURCE);
		D3D12_TEXTURE_COPY_LOCATION to = {}, from = {};
		to.pResource = buffer;
		to.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
		to.PlacedFootprint = footprint;
		from.pResource = texture->resource;
		list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
		Execute();
		Wait(fenceValue);
		BYTE * mapped = nullptr;
		bool done = SUCCEEDED(buffer->Map(0, nullptr, (void **)&mapped));
		if (done) {
			width = texture->width;
			height = texture->height;
			pixels.resize((size_t)width * height * 4);
			if (texture->format == FLOAT_FORMAT) FloatToBgra(mapped + footprint.Offset, footprint.Footprint.RowPitch, width, height, pixels);
			else
				for (UINT y = 0; y < height; y++)
					memcpy(&pixels[(size_t)y * width * 4], mapped + footprint.Offset + (size_t)y * footprint.Footprint.RowPitch, (size_t)width * 4);
			D3D12_RANGE none = { 0, 0 };
			buffer->Unmap(0, &none);
		}
		buffer->Release();
		Begin();
		return done;
	}

	bool ShaderCached(Stage stage, const std::string & source) override {
		return GetFileAttributesW(ShaderCachePath(source, stage == STAGE_VERTEX ? "vs_5_0" : "ps_5_0", COMPILE_FLAGS).c_str()) !=
		       INVALID_FILE_ATTRIBUTES;
	}

	Shader * CreateShader(Stage stage, const std::string & source, uint16_t attributes) override {
		const char * profile = stage == STAGE_VERTEX ? "vs_5_0" : "ps_5_0";
		ID3DBlob * code = nullptr, * errors = nullptr;
		std::wstring cached = ShaderCachePath(source, profile, COMPILE_FLAGS);
		if (FAILED(D3DReadFileToBlob(cached.c_str(), &code))) {
			HRESULT hr = D3DCompile(source.data(), source.size(), nullptr, nullptr, nullptr, "main", profile, COMPILE_FLAGS, 0, &code, &errors);
			if (FAILED(hr)) {
				HostShaderFailed(source, errors ? (const char *)errors->GetBufferPointer() : "");
				if (errors) errors->Release();
				return nullptr;
			}
			if (errors) errors->Release();
			D3DWriteBlobToFile(code, cached.c_str(), TRUE);
		}
		Shader * shader = new Shader;
		shader->code = code;
		shader->attributes = stage == STAGE_VERTEX ? attributes : 0;
		return shader;
	}

	Geometry * CreateGeometry(const float * vertices, UINT stride, UINT vertexCount, const uint32_t * indices, UINT indexCount) override {
		Geometry * g = new Geometry;
		g->stride = stride;
		g->indexCount = indexCount;
		bool wide = vertexCount > 0x10000;
		static std::vector<uint16_t> narrow;
		const void * indexData = indices;
		UINT indexBytes = indexCount * 4;
		if (!wide) {
			narrow.resize(indexCount);
			for (UINT i = 0; i < indexCount; i++) narrow[i] = (uint16_t)indices[i];
			indexData = narrow.data();
			indexBytes = indexCount * 2;
		}
		g->indexFormat = wide ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT;
		if (!AllocateBlock(indexBytes, g->indices)) {
			delete g;
			return nullptr;
		}
		Upload(g->indices.page, g->indices.offset, indexData, indexBytes);
		g->startIndex = g->indices.offset / (wide ? 4 : 2);
		UINT vertexBytes = vertexCount * stride;
		if (vertexBytes) {
			// the vertices at a multiple of their size from the buffer's start, so that its draws name them by number
			if (!AllocateBlock(vertexBytes + stride, g->vertices)) {
				FreeBlock(g->indices);
				delete g;
				return nullptr;
			}
			UINT at = (g->vertices.offset + stride - 1) / stride * stride;
			Upload(g->vertices.page, at, vertices, vertexBytes);
			g->baseVertex = at / stride;
		}
		return g;
	}

	void Release(Geometry * g) override {
		if (g) frame().releasedGeometry.push_back(g);
	}

	void Submit(const Draw & r) override {
		RECT s = r.scissor;
		s.left = std::max(s.left, 0L);
		s.top = std::max(s.top, 0L);
		s.right = std::min(s.right, (LONG)r.colour->width);
		s.bottom = std::min(s.bottom, (LONG)r.colour->height);
		if (s.right <= s.left || s.bottom <= s.top || (!r.geometry && !r.indexCount) || r.colour->target == NONE) return;
		ID3D12PipelineState * pipeline = PipelineFor(r);
		if (!pipeline) return;
		Bound & b = bound;

		// the states of what the draw reads and writes
		Texture * textures[4];
		for (int i = 0; i < 4; i++) {
			Texture * t = r.textures[i];
			// (a target cannot be read while it is drawn to: device.cpp reads a copy)
			if (!t || t->view == NONE || (t == r.colour && !t->msaa) || t == r.motion) t = blank;
			if (t->dirty) Resolve(t);
			Use(t, SAMPLED);
			textures[i] = t;
		}
		UseTarget(r.colour);
		r.colour->dirty = true;
		if (r.motion) UseTarget(r.motion);
		if (r.depth) Use(r.depth, D3D12_RESOURCE_STATE_DEPTH_WRITE);

		// the vertices and indices: kept, or sent with the draw
		D3D12_VERTEX_BUFFER_VIEW vertexBuffer = {};
		D3D12_INDEX_BUFFER_VIEW indexBuffer = {};
		UINT indexCount, startIndex, baseVertex = 0;
		if (const Geometry * g = r.geometry) {
			UsePage(g->indices.page, GEOMETRY);
			indexBuffer = { g->indices.page->address, g->indices.page->size, g->indexFormat };
			if (g->vertices.page) {
				UsePage(g->vertices.page, GEOMETRY);
				vertexBuffer = { g->vertices.page->address, g->vertices.page->size, g->stride };
			}
			indexCount = g->indexCount;
			startIndex = g->startIndex;
			baseVertex = g->baseVertex;
		} else {
			Slice indices = Stream((UINT64)r.indexCount * 4, 4);
			memcpy(indices.data, r.indices, (size_t)r.indexCount * 4);
			indexBuffer = { indices.address, (UINT)std::min<UINT64>(indices.buffer->GetDesc().Width, 0xFFFFFFFCu), DXGI_FORMAT_R32_UINT };
			indexCount = r.indexCount;
			startIndex = (UINT)(indices.offset / 4);
			if (r.vertices && r.stride) {
				// at a multiple of their size, so that they are named by number
				Slice vertices = Stream((UINT64)r.vertexCount * r.stride, r.stride);
				memcpy(vertices.data, r.vertices, (size_t)r.vertexCount * r.stride);
				vertexBuffer = { vertices.address, (UINT)std::min<UINT64>(vertices.buffer->GetDesc().Width, 0xFFFFFFFCu) / r.stride * r.stride, r.stride };
				baseVertex = (UINT)(vertices.offset / r.stride);
			}
		}

		if (!b.targetsSet || r.colour != b.colour || r.depth != b.depth || r.motion != b.motion) {
			D3D12_CPU_DESCRIPTOR_HANDLE colours[2] = { targets.Cpu(r.colour->target), r.motion ? targets.Cpu(r.motion->target) : D3D12_CPU_DESCRIPTOR_HANDLE{} };
			D3D12_CPU_DESCRIPTOR_HANDLE depth = r.depth ? depths.Cpu(r.depth->target) : D3D12_CPU_DESCRIPTOR_HANDLE{};
			list->OMSetRenderTargets(r.motion ? 2 : 1, colours, FALSE, r.depth ? &depth : nullptr);
			b.colour = r.colour;
			b.depth = r.depth;
			b.motion = r.motion;
			b.targetsSet = true;
		}
		if (pipeline != b.pipeline) {
			list->SetPipelineState(pipeline);
			b.pipeline = pipeline;
		}
		if (r.state.topology != b.topology) {
			static const D3D_PRIMITIVE_TOPOLOGY topologies[] = {
				D3D_PRIMITIVE_TOPOLOGY_POINTLIST, D3D_PRIMITIVE_TOPOLOGY_LINELIST, D3D_PRIMITIVE_TOPOLOGY_LINESTRIP,
				D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST, D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP };
			list->IASetPrimitiveTopology(topologies[r.state.topology]);
			b.topology = r.state.topology;
		}

		// the constants: those that differ from the last draw's
		bool vertexNew = !b.vertexConstantBytes || r.vertexConstantBytes != b.vertexConstantBytes ||
		                 memcmp(r.vertexConstants, lastVertexConstants, r.vertexConstantBytes);
		bool pixelNew = !b.pixelConstantBytes || r.pixelConstantBytes != b.pixelConstantBytes ||
		                memcmp(r.pixelConstants, lastPixelConstants, r.pixelConstantBytes);
		if (vertexNew && r.vertexConstantBytes) {
			Slice vc = Stream((r.vertexConstantBytes + 255) & ~255u, 256);
			memcpy(vc.data, r.vertexConstants, r.vertexConstantBytes);
			list->SetGraphicsRootConstantBufferView(0, vc.address + vc.offset);
			b.vertexConstantBytes = r.vertexConstantBytes <= sizeof lastVertexConstants ? r.vertexConstantBytes : 0;
			if (b.vertexConstantBytes) memcpy(lastVertexConstants, r.vertexConstants, r.vertexConstantBytes);
		}
		if (pixelNew && r.pixelConstantBytes) {
			Slice pc = Stream((r.pixelConstantBytes + 255) & ~255u, 256);
			memcpy(pc.data, r.pixelConstants, r.pixelConstantBytes);
			list->SetGraphicsRootConstantBufferView(1, pc.address + pc.offset);
			b.pixelConstantBytes = r.pixelConstantBytes <= sizeof lastPixelConstants ? r.pixelConstantBytes : 0;
			if (b.pixelConstantBytes) memcpy(lastPixelConstants, r.pixelConstants, r.pixelConstantBytes);
		}
		for (UINT i = 0; i < 4; i++) {
			UINT view = textures[i]->view;
			if (view != b.views[i]) {
				list->SetGraphicsRootDescriptorTable(2 + i, views.Gpu(view));
				b.views[i] = view;
			}
			// a stage without a texture keeps the sampler it has
			UINT sampler = b.samplers[i];
			if (r.textures[i]) {
				if (b.samplerFor[i] == NONE || memcmp(&r.samplers[i], &b.samplerOf[i], sizeof(Sampler))) {
					b.samplerOf[i] = r.samplers[i];
					b.samplerFor[i] = SamplerFor(r.samplers[i]);
				}
				sampler = b.samplerFor[i];
			} else if (sampler == NONE) {
				sampler = blitSampler;
			}
			if (sampler != b.samplers[i]) {
				list->SetGraphicsRootDescriptorTable(6 + i, samplerHeap.Gpu(sampler));
				b.samplers[i] = sampler;
			}
		}

		if (!b.dynamic || memcmp(r.viewport, b.viewport, sizeof b.viewport)) {
			D3D12_VIEWPORT viewport = { r.viewport[0], r.viewport[1], r.viewport[2], r.viewport[3], 0, 1 };
			list->RSSetViewports(1, &viewport);
			memcpy(b.viewport, r.viewport, sizeof b.viewport);
		}
		if (!b.dynamic || memcmp(&s, &b.scissor, sizeof s)) {
			list->RSSetScissorRects(1, &s);
			b.scissor = s;
		}
		if (!b.dynamic || memcmp(r.blendFactor, b.blendFactor, sizeof b.blendFactor)) {
			list->OMSetBlendFactor(r.blendFactor);
			memcpy(b.blendFactor, r.blendFactor, sizeof b.blendFactor);
		}
		if (!b.dynamic || r.stencilRef != b.stencilRef) {
			list->OMSetStencilRef(r.stencilRef);
			b.stencilRef = r.stencilRef;
		}
		b.dynamic = true;
		if (vertexBuffer.BufferLocation && (vertexBuffer.BufferLocation != b.vertexBuffer || vertexBuffer.StrideInBytes != b.stride)) {
			list->IASetVertexBuffers(0, 1, &vertexBuffer);
			b.vertexBuffer = vertexBuffer.BufferLocation;
			b.stride = vertexBuffer.StrideInBytes;
		}
		if (indexBuffer.BufferLocation != b.indexBuffer || indexBuffer.Format != b.indexFormat) {
			list->IASetIndexBuffer(&indexBuffer);
			b.indexBuffer = indexBuffer.BufferLocation;
			b.indexFormat = indexBuffer.Format;
		}
		list->DrawIndexedInstanced(indexCount, 1, startIndex, baseVertex, 0);
	}

	bool CanAntiAlias() override { return StartNgx(); }

	bool AntiAlias(Texture * colour, Texture * depth, Texture * motion, float jitterX, float jitterY, bool reset) override {
		if (!ngxReady || colour->msaa || !MakeDlss(colour->width, colour->height, colour->format)) return false;
		Use(colour, SAMPLED);
		Use(depth, SAMPLED);
		Use(motion, SAMPLED);
		Use(dlssOutput, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		NVSDK_NGX_D3D12_DLSS_Eval_Params eval = {};
		eval.Feature.pInColor = colour->resource;
		eval.Feature.pInOutput = dlssOutput->resource;
		eval.pInDepth = depth->resource;
		eval.pInMotionVectors = motion->resource;
		eval.InJitterOffsetX = jitterX;
		eval.InJitterOffsetY = jitterY;
		eval.InRenderSubrectDimensions = { colour->width, colour->height };
		eval.InReset = reset;
		// the motion is in shares of the picture's size
		eval.InMVScaleX = (float)colour->width;
		eval.InMVScaleY = (float)colour->height;
		NVSDK_NGX_Result r = NGX_D3D12_EVALUATE_DLSS_EXT(list, dlss, ngxParameters, &eval);
		Bind();
		if (NVSDK_NGX_FAILED(r)) {
			static int logged;
			if (logged++ < 5) HostLog("dlaa: DLSS failed (%08x)", (unsigned)r);
			return false;
		}
		// its result over the picture it was made from
		Use(dlssOutput, SAMPLED);
		Use(colour, D3D12_RESOURCE_STATE_RENDER_TARGET);
		Blit(dlssOutput->view, targets.Cpu(colour->target), colour->format, 0, 0, (float)colour->width, (float)colour->height);
		return true;
	}

	void EndFrame(Texture * back, UINT width, UINT height) override {
		Resolve(back);
		UINT index = swapChain->GetCurrentBackBufferIndex();
		ID3D12Resource * buffer = swapBuffers[index];
		if (back->width == outputWidth && back->height == outputHeight) {
			Use(back, D3D12_RESOURCE_STATE_COPY_SOURCE);
			Transition(buffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST);
			CopyPicture(buffer, back->resource, back->width, back->height);
			Transition(buffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PRESENT);
		} else {
			Transition(buffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
			float black[4] = { 0, 0, 0, 1 };
			list->ClearRenderTargetView(targets.Cpu(swapTargets[index]), black, 0, nullptr);
			width = std::min(width, outputWidth);
			height = std::min(height, outputHeight);
			UINT dstX = (outputWidth - width) / 2, dstY = (outputHeight - height) / 2;
			if (back->width == width && back->height == height) {
				Use(back, D3D12_RESOURCE_STATE_COPY_SOURCE);
				Transition(buffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST);
				CopyPicture(buffer, back->resource, width, height, dstX, dstY);
				Transition(buffer, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PRESENT);
			} else {
				// a picture larger than it is shown (supersampling): scaled, its pixels averaged
				Use(back, SAMPLED);
				Blit(back->view, targets.Cpu(swapTargets[index]), hdr ? HDR10_FORMAT : COLOUR_FORMAT, (float)dstX, (float)dstY, (float)width, (float)height);
				Transition(buffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
			}
		}
		Execute();
	}

	void Present() override {
		HRESULT hr = swapChain->Present(vsync ? 1 : 0, !vsync && tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);
		if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) Removed("showing a frame", hr);
		Messages();
		frameIndex = (frameIndex + 1) % FRAMES;
		Restart();
	}

	void SetVSync(bool on) override { vsync = on; }

	void Resize(UINT width, UINT height) override {
		// what is recorded and sent is done before the window's buffers go
		Execute();
		Wait(fenceValue);
		for (ID3D12Resource * buffer : swapBuffers) buffer->Release();
		swapBuffers.clear();
		outputWidth = width;
		outputHeight = height;
		HRESULT hr = swapChain->ResizeBuffers(0, width, height, hdr ? HDR10_FORMAT : COLOUR_FORMAT, SwapChainFlags());
		if (FAILED(hr)) HostLog("display: ResizeBuffers failed (%08lx)", (unsigned long)hr);
		SendDxgiHdrMetadata(swapChain, hdr, metaPeak, metaAverage);
		GetSwapBuffers();
		Begin();
	}

	bool SetHdr(bool on) override {
		UINT support = 0;
		bool can = on && DisplayHdr(window, nullptr) &&
		           SUCCEEDED(swapChain->CheckColorSpaceSupport(DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020, &support)) &&
		           (support & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT);
		if (can != hdr) {
			hdr = can;
			Resize(outputWidth, outputHeight);
			swapChain->SetColorSpace1(hdr ? DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020 : DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709);
			SendDxgiHdrMetadata(swapChain, hdr, metaPeak, metaAverage);
		}
		return hdr;
	}

	void SetHdrMetadata(float maxNits, float maxAverageNits) override {
		metaPeak = maxNits;
		metaAverage = maxAverageNits;
		SendDxgiHdrMetadata(swapChain, hdr, metaPeak, metaAverage);
	}
};

}  // namespace

Device * CreateD3D12(HWND window, UINT width, UINT height) {
	D3D12 * d = new D3D12;
	if (!d->Init(window, width, height)) {
		HostLog("d3d12: not available, drawing with D3D11");
		return nullptr;   // what it made is left: the game goes on with D3D11
	}
	return d;
}

}  // namespace gpu

#else

namespace gpu {
Device * CreateD3D12(HWND, UINT, UINT) { return nullptr; }   // jsrf_x86.exe (Classic) draws with D3D11
}

#endif
