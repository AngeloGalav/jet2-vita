// The graphics API on D3D11 (gpu.h).
#include "gpu.h"
#include <d3d11_1.h>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>
#include "host.h"

namespace gpu {

struct Texture {
	ID3D11Resource * resource = nullptr;
	ID3D11ShaderResourceView * view = nullptr;
	ID3D11RenderTargetView * colour = nullptr;
	ID3D11DepthStencilView * depth = nullptr;
	UINT width = 0, height = 0;
	DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
	ID3D11Texture2D * msaa = nullptr;   // a multisampled target's samples: colour draws to them, resource is their average
	bool dirty = false;                 // the samples were drawn to since resource was last made from them
};

struct Shader {
	ID3D11VertexShader * vertex = nullptr;
	ID3D11PixelShader * pixel = nullptr;
	ID3D11InputLayout * layout = nullptr;
};

// A block of a pool's buffer (see Pool), or a buffer of its own.
struct Block {
	ID3D11Buffer * buffer = nullptr;
	UINT offset = 0;
	uint32_t handle = 0;
	uint8_t size = 0;   // the log2 of its bytes; 0: the buffer is its own
};

struct Geometry {
	Block vertices, indices;
	UINT stride = 0, baseVertex = 0, startIndex = 0, indexCount = 0;
	DXGI_FORMAT indexFormat = DXGI_FORMAT_R16_UINT;
};

bool DisplayHdr(HWND window, float * peak) {
	IDXGIFactory1 * factory = nullptr;
	if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void **)&factory))) return false;
	HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
	bool hdr = false;
	IDXGIAdapter1 * adapter = nullptr;
	for (UINT a = 0; !hdr && factory->EnumAdapters1(a, &adapter) != DXGI_ERROR_NOT_FOUND; a++) {
		IDXGIOutput * output = nullptr;
		for (UINT o = 0; !hdr && adapter->EnumOutputs(o, &output) != DXGI_ERROR_NOT_FOUND; o++) {
			IDXGIOutput6 * output6 = nullptr;
			DXGI_OUTPUT_DESC1 desc;
			if (SUCCEEDED(output->QueryInterface(__uuidof(IDXGIOutput6), (void **)&output6))) {
				if (SUCCEEDED(output6->GetDesc1(&desc)) && desc.Monitor == monitor &&
				    desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020) {
					hdr = true;
					if (peak) *peak = desc.MaxLuminance;
				}
				output6->Release();
			}
			output->Release();
		}
		adapter->Release();
	}
	factory->Release();
	return hdr;
}

void SendDxgiHdrMetadata(void * swapChain, bool hdr, float maxNits, float averageNits) {
	IDXGISwapChain4 * chain = nullptr;
	if (FAILED(((IUnknown *)swapChain)->QueryInterface(__uuidof(IDXGISwapChain4), (void **)&chain))) return;
	if (hdr && maxNits > 0) {
		DXGI_HDR_METADATA_HDR10 data = {};
		data.RedPrimary[0] = 35400;     // BT.2020's primaries and D65's white, in units of 0.00002
		data.RedPrimary[1] = 14600;
		data.GreenPrimary[0] = 8500;
		data.GreenPrimary[1] = 39850;
		data.BluePrimary[0] = 6550;
		data.BluePrimary[1] = 2300;
		data.WhitePoint[0] = 15635;
		data.WhitePoint[1] = 16450;
		data.MaxMasteringLuminance = (UINT)(maxNits + 0.5f);   // nits
		data.MinMasteringLuminance = 1;                        // in units of 0.0001 nits
		data.MaxContentLightLevel = (UINT16)std::min(maxNits + 0.5f, 65535.0f);
		data.MaxFrameAverageLightLevel = (UINT16)std::min(averageNits + 0.5f, 65535.0f);
		chain->SetHDRMetaData(DXGI_HDR_METADATA_TYPE_HDR10, sizeof data, &data);
	} else {
		chain->SetHDRMetaData(DXGI_HDR_METADATA_TYPE_NONE, 0, nullptr);
	}
	chain->Release();
}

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

namespace {

void Check(HRESULT hr, const char * what) {
	if (FAILED(hr)) HostFatal("%s failed: %08lx", what, hr);
}

template <class S> S *& StateSlot(std::unordered_map<std::string, S *> & states, const void * desc, size_t bytes) {
	static std::string key;
	key.assign((const char *)desc, bytes);
	auto it = states.find(key);
	return it != states.end() ? it->second : states[key];
}

const UINT COMPILE_FLAGS = D3DCOMPILE_OPTIMIZATION_LEVEL1;

class D3D11 : public Device {
	ID3D11Device * device = nullptr;
	ID3D11DeviceContext * context = nullptr;
	ID3D11DeviceContext1 * context1 = nullptr;
	IDXGISwapChain1 * swapChain = nullptr;
	HWND window = nullptr;
	bool hdr = false;   // the window's buffers are HDR10 (SetHdr)
	float metaPeak = 0, metaAverage = 0;   // SetHdrMetadata's, sent again when the buffers are made again
	ID3D11Texture2D * swapBuffer = nullptr;
	ID3D11RenderTargetView * swapTarget = nullptr;
	bool tearing = false, vsync = false;
	UINT outputWidth = 0, outputHeight = 0;
	// the picture scaled into the window's buffers (EndFrame): a triangle over the target, sampled smoothly
	ID3D11VertexShader * scaleVertex = nullptr;
	ID3D11PixelShader * scalePixel = nullptr;
	ID3D11SamplerState * scaleSampler = nullptr;
	ID3D11RasterizerState * scaleRaster = nullptr;

	// What a frame's draws send goes through rings: buffers written from one end to the other without waiting for the
	// GPU (no overwrite), and begun again (discard) at the end. One has the vertices and indices of the draws that
	// bring their own, bound once and drawn from by offset; one the constants, of which each draw's shaders are given
	// their part (D3D11.1), where a buffer a stage was mapped and discarded twice a draw.
	struct Ring {
		ID3D11Buffer * buffer = nullptr;
		UINT size, position = 0;
		UINT bind;
	};
	Ring streamRing = { nullptr, 32 << 20, 0, D3D11_BIND_VERTEX_BUFFER | D3D11_BIND_INDEX_BUFFER };
	Ring constantRing = { nullptr, 8 << 20, 0, D3D11_BIND_CONSTANT_BUFFER };
	bool offsetting = false;   // the constants go through the ring
	ID3D11Buffer * vertexConstants = nullptr, * pixelConstants = nullptr;   // without it: a buffer a stage
	UINT vertexConstantSize = 0, pixelConstantSize = 0;
	std::unordered_map<std::string, ID3D11BlendState *> blends;
	std::unordered_map<std::string, ID3D11DepthStencilState *> depths;
	std::unordered_map<std::string, ID3D11RasterizerState *> rasters;
	std::unordered_map<std::string, ID3D11SamplerState *> samplers;

	// Geometry kept (CreateGeometry) is in pools: buffers of 4 MB handed out in blocks of a power of two bytes, 256 at
	// least, a freed block being the next of its size asked for; what is larger than a megabyte has a buffer of its own.
	// The draws of a pool's buffer differ by their offsets only, so it stays bound from one to the next.
	struct Pool {
		UINT bind;
		std::vector<ID3D11Buffer *> pages;
		UINT used = PAGE;
		std::vector<uint32_t> free[21];   // by the log2 of the size: page << 14 | offset / 256
		static const UINT PAGE = 4 << 20;
	};
	Pool vertexPool = { D3D11_BIND_VERTEX_BUFFER }, indexPool = { D3D11_BIND_INDEX_BUFFER };

	// What the context has, so that a draw sets only what differs from the one before. A view, a buffer or a state is
	// alive while it is bound, so its address tells it apart; a Texture of ours is not (see Release).
	static constexpr uintptr_t UNKNOWN = ~(uintptr_t)0;
	struct Bound {
		Texture * colour, * depth;
		ID3D11ShaderResourceView * views[4];
		Sampler samplers[4];
		bool samplerSet[4];
		float viewport[4];
		RECT scissor;
		Shader * vertexShader, * pixelShader;
		State state;
		bool stateSet;
		ID3D11BlendState * blend, * blendSet;
		ID3D11DepthStencilState * depthState, * depthStateSet;
		float blendFactor[4];
		UINT stencilRef;
		ID3D11Buffer * vertexBuffer, * indexBuffer;
		UINT stride;
		DXGI_FORMAT indexFormat;
		UINT vertexConstantBytes, pixelConstantBytes;   // of the last sent, 0 for none
	} bound;
	alignas(16) BYTE lastVertexConstants[4096], lastPixelConstants[1024];

	void Forget() {
		memset(&bound, 0, sizeof bound);
		for (auto & view : bound.views) view = (ID3D11ShaderResourceView *)UNKNOWN;
		bound.viewport[2] = -1;
		bound.scissor.right = -1;
		bound.blendSet = (ID3D11BlendState *)UNKNOWN;
		bound.depthStateSet = (ID3D11DepthStencilState *)UNKNOWN;
	}

	UINT SwapChainFlags() { return tearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0; }

	// The average of a multisampled target's samples, for what reads it.
	void Resolve(Texture * t) {
		if (!t->msaa || !t->dirty) return;
		context->ResolveSubresource(t->resource, 0, t->msaa, 0, t->format);
		t->dirty = false;
	}

	bool MakeScaler() {
		if (scaleVertex) return true;
		static const char vs[] = "void main(uint id : SV_VertexID, out float4 p : SV_Position, out float2 uv : TEXCOORD0) {"
		                         " uv = float2((id << 1) & 2, id & 2); p = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1); }";
		static const char ps[] = "Texture2D t : register(t0); SamplerState s : register(s0);"
		                         " float4 main(float4 p : SV_Position, float2 uv : TEXCOORD0) : SV_Target { return t.Sample(s, uv); }";
		ID3DBlob * code = nullptr;
		if (FAILED(D3DCompile(vs, sizeof vs - 1, nullptr, nullptr, nullptr, "main", "vs_5_0", 0, 0, &code, nullptr))) return false;
		device->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &scaleVertex);
		code->Release();
		if (FAILED(D3DCompile(ps, sizeof ps - 1, nullptr, nullptr, nullptr, "main", "ps_5_0", 0, 0, &code, nullptr))) return false;
		device->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &scalePixel);
		code->Release();
		D3D11_SAMPLER_DESC sampler = {};
		sampler.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
		sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		device->CreateSamplerState(&sampler, &scaleSampler);
		D3D11_RASTERIZER_DESC raster = {};
		raster.FillMode = D3D11_FILL_SOLID;
		raster.CullMode = D3D11_CULL_NONE;
		device->CreateRasterizerState(&raster, &scaleRaster);
		return scaleVertex && scalePixel;
	}

	bool Allocate(Pool & pool, UINT bytes, const void * data, Block & block) {
		UINT size = 8;
		while (size <= 20 && (1u << size) < bytes) size++;
		if (size > 20) {
			D3D11_BUFFER_DESC desc = { bytes, D3D11_USAGE_IMMUTABLE, pool.bind, 0, 0, 0 };
			D3D11_SUBRESOURCE_DATA initial = { data, 0, 0 };
			block = {};
			return SUCCEEDED(device->CreateBuffer(&desc, &initial, &block.buffer));
		}
		if (!pool.free[size].empty()) {
			block.handle = pool.free[size].back();
			pool.free[size].pop_back();
		} else {
			if (pool.used + (1u << size) > Pool::PAGE) {
				D3D11_BUFFER_DESC desc = { Pool::PAGE, D3D11_USAGE_DEFAULT, pool.bind, 0, 0, 0 };
				ID3D11Buffer * page = nullptr;
				if (FAILED(device->CreateBuffer(&desc, nullptr, &page))) return false;
				pool.pages.push_back(page);
				pool.used = 0;
			}
			block.handle = (uint32_t)(pool.pages.size() - 1) << 14 | pool.used >> 8;
			pool.used += 1u << size;
		}
		block.size = (uint8_t)size;
		block.buffer = pool.pages[block.handle >> 14];
		block.offset = (block.handle & 0x3FFF) << 8;
		return true;
	}

	void Free(Pool & pool, Block & block) {
		if (block.size) pool.free[block.size].push_back(block.handle);
		else if (block.buffer) block.buffer->Release();
		block = {};
	}

	// Room for bytes at an offset that is a multiple of alignment; Unmap after.
	void * Take(Ring & ring, UINT bytes, UINT alignment, UINT & offset) {
		if (!ring.buffer || bytes > ring.size) {
			if (ring.buffer) ring.buffer->Release();
			while (bytes > ring.size) ring.size *= 2;
			D3D11_BUFFER_DESC desc = { ring.size, D3D11_USAGE_DYNAMIC, ring.bind, D3D11_CPU_ACCESS_WRITE, 0, 0 };
			Check(device->CreateBuffer(&desc, nullptr, &ring.buffer), "dynamic buffer");
			ring.position = ring.size;
		}
		UINT start = (ring.position + alignment - 1) / alignment * alignment;
		D3D11_MAP map = D3D11_MAP_WRITE_NO_OVERWRITE;
		if (start + bytes > ring.size) {
			start = 0;
			map = D3D11_MAP_WRITE_DISCARD;
		}
		D3D11_MAPPED_SUBRESOURCE mapped;
		// a failed map (out of memory) loses the one draw, not the game
		HRESULT hr = context->Map(ring.buffer, 0, map, 0, &mapped);
		if (FAILED(hr)) {
			static int logged;
			if (logged++ < 5) HostLog("map failed: %08lx", (unsigned long)hr);
			return nullptr;
		}
		ring.position = start + bytes;
		offset = start;
		return (BYTE *)mapped.pData + start;
	}

	ID3D11Buffer * Constants(ID3D11Buffer *& buffer, UINT & size, const void * data, UINT bytes) {
		UINT rounded = (bytes + 15) & ~15u;
		if (buffer && size < rounded) buffer->Release(), buffer = nullptr;
		if (!buffer) {
			D3D11_BUFFER_DESC desc = { rounded, D3D11_USAGE_DYNAMIC, D3D11_BIND_CONSTANT_BUFFER, D3D11_CPU_ACCESS_WRITE, 0, 0 };
			Check(device->CreateBuffer(&desc, nullptr, &buffer), "constant buffer");
			size = rounded;
		}
		D3D11_MAPPED_SUBRESOURCE mapped;
		context->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
		memcpy(mapped.pData, data, bytes);
		context->Unmap(buffer, 0);
		return buffer;
	}

	static D3D11_BLEND Blend(uint8_t v) {
		static const D3D11_BLEND map[] = {
			D3D11_BLEND_ZERO, D3D11_BLEND_ONE, D3D11_BLEND_SRC_COLOR, D3D11_BLEND_INV_SRC_COLOR, D3D11_BLEND_SRC_ALPHA,
			D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_DEST_ALPHA, D3D11_BLEND_INV_DEST_ALPHA, D3D11_BLEND_DEST_COLOR,
			D3D11_BLEND_INV_DEST_COLOR, D3D11_BLEND_SRC_ALPHA_SAT, D3D11_BLEND_BLEND_FACTOR, D3D11_BLEND_INV_BLEND_FACTOR };
		return map[v];
	}
	static D3D11_STENCIL_OP StencilOp(uint8_t v) {
		static const D3D11_STENCIL_OP map[] = {
			D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_ZERO, D3D11_STENCIL_OP_REPLACE, D3D11_STENCIL_OP_INCR_SAT,
			D3D11_STENCIL_OP_DECR_SAT, D3D11_STENCIL_OP_INVERT, D3D11_STENCIL_OP_INCR, D3D11_STENCIL_OP_DECR };
		return map[v];
	}

	ID3D11SamplerState * SamplerFor(const Sampler & s) {
		ID3D11SamplerState *& state = StateSlot(samplers, &s, sizeof s);
		if (state) return state;
		static const D3D11_TEXTURE_ADDRESS_MODE address[] = { D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_MIRROR,
		                                                      D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_BORDER };
		D3D11_SAMPLER_DESC desc = {};
		desc.Filter = s.anisotropic ? D3D11_FILTER_ANISOTROPIC
		                            : D3D11_ENCODE_BASIC_FILTER(s.minLinear, s.magLinear, s.mipLinear, 0);
		desc.AddressU = address[s.address[0]];
		desc.AddressV = address[s.address[1]];
		desc.AddressW = address[s.address[2]];
		desc.MipLODBias = s.lodBias;
		desc.MaxAnisotropy = std::clamp<UINT>(s.maxAnisotropy, 1, 16);
		desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
		memcpy(desc.BorderColor, s.border, sizeof desc.BorderColor);
		desc.MaxLOD = s.maxLod;
		device->CreateSamplerState(&desc, &state);
		return state;
	}

public:
	bool Init(HWND w, UINT width, UINT height) {
		window = w;
		D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
		Check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &level, 1, D3D11_SDK_VERSION, &device,
		                        nullptr, &context), "D3D11CreateDevice");
		context->QueryInterface(__uuidof(ID3D11DeviceContext1), (void **)&context1);
		D3D11_FEATURE_DATA_D3D11_OPTIONS options = {};
		if (context1 && SUCCEEDED(device->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS, &options, sizeof options)))
			offsetting = options.ConstantBufferOffsetting && options.MapNoOverwriteOnDynamicConstantBuffer;
		Forget();
		IDXGIDevice * dxgi;
		IDXGIAdapter * adapter;
		IDXGIFactory2 * factory;
		device->QueryInterface(__uuidof(IDXGIDevice), (void **)&dxgi);
		dxgi->GetAdapter(&adapter);
		{   // the card, its driver's version (the user-mode driver's, as Windows shows it) and its memory
			DXGI_ADAPTER_DESC desc = {};
			LARGE_INTEGER umd = {};
			adapter->GetDesc(&desc);
			adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd);
			HostLog("d3d11: %ls, driver %u.%u.%u.%u, %llu MB of video memory, vendor %04x device %04x", desc.Description,
			        HIWORD(umd.HighPart), LOWORD(umd.HighPart), HIWORD(umd.LowPart), LOWORD(umd.LowPart),
			        (unsigned long long)desc.DedicatedVideoMemory >> 20, desc.VendorId, desc.DeviceId);
		}
		adapter->GetParent(__uuidof(IDXGIFactory2), (void **)&factory);
		IDXGIFactory5 * factory5 = nullptr;
		BOOL allowTearing = FALSE;
		if (SUCCEEDED(factory->QueryInterface(__uuidof(IDXGIFactory5), (void **)&factory5)))
			factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowTearing, sizeof allowTearing);
		// with a variable refresh display or none, frames leave when they are done (fullscreen is a window too)
		tearing = allowTearing != 0;
		DXGI_SWAP_CHAIN_DESC1 desc = {};
		desc.Width = outputWidth = width;
		desc.Height = outputHeight = height;
		desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		desc.BufferCount = 2;
		desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		desc.Flags = SwapChainFlags();
		Check(factory->CreateSwapChainForHwnd(device, window, &desc, nullptr, nullptr, &swapChain), "swap chain");
		factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
		swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&swapBuffer);
		device->CreateRenderTargetView(swapBuffer, nullptr, &swapTarget);
		return true;
	}

	const char * Name() override { return "D3D11"; }

	Texture * CreateTexture(const TextureDesc & d, const SubData * initial) override {
		static const DXGI_FORMAT formats[] = { DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_BC1_UNORM, DXGI_FORMAT_BC2_UNORM,
		                                       DXGI_FORMAT_BC3_UNORM, DXGI_FORMAT_D24_UNORM_S8_UINT, DXGI_FORMAT_R16G16_FLOAT,
		                                       DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R10G10B10A2_UNORM };
		DXGI_FORMAT format = formats[d.format];
		Texture * t = new Texture;
		t->format = format;
		t->width = d.width;
		t->height = d.height;
		HRESULT hr;
		bool depth = d.format == FORMAT_DEPTH;
		if (d.kind == KIND_3D) {
			D3D11_TEXTURE3D_DESC desc = {};
			desc.Width = d.width;
			desc.Height = d.height;
			desc.Depth = d.depth;
			desc.MipLevels = d.levels;
			desc.Format = format;
			desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			ID3D11Texture3D * texture = nullptr;
			hr = device->CreateTexture3D(&desc, (const D3D11_SUBRESOURCE_DATA *)initial, &texture);
			t->resource = texture;
		} else {
			D3D11_TEXTURE2D_DESC desc = {};
			desc.Width = d.width;
			desc.Height = d.height;
			desc.MipLevels = d.generateMips ? 0 : d.levels;
			desc.ArraySize = d.kind == KIND_CUBE ? 6 : 1;
			desc.Format = format;
			desc.SampleDesc.Count = depth ? std::max(d.samples, 1u) : 1;
			desc.BindFlags = depth ? D3D11_BIND_DEPTH_STENCIL
			                       : D3D11_BIND_SHADER_RESOURCE | (d.target || d.generateMips ? D3D11_BIND_RENDER_TARGET : 0);
			desc.MiscFlags = (d.kind == KIND_CUBE ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0) |
			                 (d.generateMips ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0);
			ID3D11Texture2D * texture = nullptr;
			hr = device->CreateTexture2D(&desc, d.generateMips ? nullptr : (const D3D11_SUBRESOURCE_DATA *)initial, &texture);
			t->resource = texture;
			if (SUCCEEDED(hr) && d.generateMips && initial)
				context->UpdateSubresource(texture, 0, nullptr, initial[0].data, initial[0].rowPitch, 0);
		}
		if (FAILED(hr)) {
			HostLog("texture %ux%u format %d failed: %08lx", d.width, d.height, d.format, hr);
			delete t;
			return nullptr;
		}
		if (depth) {
			device->CreateDepthStencilView(t->resource, nullptr, &t->depth);
		} else {
			device->CreateShaderResourceView(t->resource, nullptr, &t->view);
			if (d.target && d.samples > 1) {
				D3D11_TEXTURE2D_DESC desc = {};
				desc.Width = d.width;
				desc.Height = d.height;
				desc.MipLevels = desc.ArraySize = 1;
				desc.Format = format;
				desc.SampleDesc.Count = d.samples;
				desc.BindFlags = D3D11_BIND_RENDER_TARGET;
				if (SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &t->msaa))) device->CreateRenderTargetView(t->msaa, nullptr, &t->colour);
			}
			if (d.target && !t->colour) device->CreateRenderTargetView(t->resource, nullptr, &t->colour);
			if (d.generateMips) context->GenerateMips(t->view);
		}
		return t;
	}

	void Release(Texture * t) override {
		if (!t) return;
		// the next Texture may be made where this one was: not the one bound
		if (t == bound.colour || t == bound.depth) bound.colour = bound.depth = nullptr;
		if (t->view) t->view->Release();
		if (t->colour) t->colour->Release();
		if (t->depth) t->depth->Release();
		if (t->resource) t->resource->Release();
		if (t->msaa) t->msaa->Release();
		delete t;
	}

	void ClearColour(Texture * target, const float rgba[4], const RECT * rects, UINT count) override {
		if (!target->colour) return;
		target->dirty = true;
		if (!rects || !context1) {
			context->ClearRenderTargetView(target->colour, rgba);
			return;
		}
		context1->ClearView(target->colour, rgba, rects, count);
	}

	void ClearDepth(Texture * target, bool depth, bool stencil, float z, uint8_t s) override {
		if (!target->depth) return;
		context->ClearDepthStencilView(target->depth, (depth ? D3D11_CLEAR_DEPTH : 0) | (stencil ? D3D11_CLEAR_STENCIL : 0), z, s);
	}

	void Copy(Texture * to, Texture * from) override {
		if (to->msaa && from->msaa) {
			context->CopyResource(to->msaa, from->msaa);
			to->dirty = true;
			return;
		}
		Resolve(from);
		if (to->msaa) {
			// its samples keep what they had: only what reads it sees the copy, until it is drawn to again
			static bool logged;
			if (!logged) logged = true, HostLog("copy of a plain picture into a multisampled target");
		}
		context->CopyResource(to->resource, from->resource);
	}

	UINT Samples(UINT wanted) override {
		UINT samples = 1;
		for (UINT n = 2; n <= wanted && n <= 8; n *= 2) {
			UINT colour = 0, depth = 0;
			device->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, n, &colour);
			device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, n, &depth);
			if (colour && depth) samples = n;
		}
		return samples;
	}

	bool Read(Texture * texture, std::vector<uint8_t> & pixels, UINT & width, UINT & height) override {
		Resolve(texture);
		D3D11_TEXTURE2D_DESC desc;
		((ID3D11Texture2D *)texture->resource)->GetDesc(&desc);
		desc.Usage = D3D11_USAGE_STAGING;
		desc.BindFlags = 0;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		desc.MiscFlags = 0;
		desc.MipLevels = 1;
		ID3D11Texture2D * staging;
		if (FAILED(device->CreateTexture2D(&desc, nullptr, &staging))) return false;
		context->CopySubresourceRegion(staging, 0, 0, 0, 0, texture->resource, 0, nullptr);
		D3D11_MAPPED_SUBRESOURCE mapped;
		bool done = SUCCEEDED(context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped));
		if (done) {
			width = desc.Width;
			height = desc.Height;
			pixels.resize((size_t)width * height * 4);
			if (desc.Format == DXGI_FORMAT_R16G16B16A16_FLOAT) FloatToBgra(mapped.pData, mapped.RowPitch, width, height, pixels);
			else
				for (UINT y = 0; y < height; y++)
					memcpy(&pixels[(size_t)y * width * 4], (BYTE *)mapped.pData + (size_t)y * mapped.RowPitch, width * 4);
			context->Unmap(staging, 0);
		}
		staging->Release();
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
			HRESULT hr = D3DCompile(source.data(), source.size(), nullptr, nullptr, nullptr, "main", profile, COMPILE_FLAGS, 0,
			                        &code, &errors);
			if (FAILED(hr)) {
				HostShaderFailed(source, errors ? (const char *)errors->GetBufferPointer() : "");
				if (errors) errors->Release();
				return nullptr;
			}
			if (errors) errors->Release();
			D3DWriteBlobToFile(code, cached.c_str(), TRUE);
		}
		Shader * shader = new Shader;
		if (stage == STAGE_VERTEX) {
			device->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shader->vertex);
			D3D11_INPUT_ELEMENT_DESC elements[16];
			UINT count = 0;
			for (int i = 0; i < 16; i++)
				if (attributes & (1 << i)) {
					elements[count] = { "ATTR", (UINT)i, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, count * 16, D3D11_INPUT_PER_VERTEX_DATA, 0 };
					count++;
				}
			if (count) device->CreateInputLayout(elements, count, code->GetBufferPointer(), code->GetBufferSize(), &shader->layout);
		} else {
			device->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &shader->pixel);
		}
		code->Release();
		return shader;
	}

	Geometry * CreateGeometry(const float * vertices, UINT stride, UINT vertexCount, const uint32_t * indices,
	                          UINT indexCount) override {
		Geometry * g = new Geometry;
		g->stride = stride;
		g->indexCount = indexCount;
		// the vertices at a multiple of their size, so that the block's draws name them by number
		UINT vertexBytes = vertexCount * stride, slack = stride;
		bool wide = vertexCount > 0x10000;
		static std::vector<BYTE> staged;
		const void * indexData = indices;
		UINT indexBytes = indexCount * 4;
		if (!wide) {
			indexBytes = indexCount * 2;
			staged.resize(std::max<size_t>(indexBytes, vertexBytes + slack));
			uint16_t * narrow = (uint16_t *)staged.data();
			for (UINT i = 0; i < indexCount; i++) narrow[i] = (uint16_t)indices[i];
			indexData = narrow;
		}
		g->indexFormat = wide ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT;
		if (!Allocate(indexPool, indexBytes, indexData, g->indices)) {
			delete g;
			return nullptr;
		}
		if (g->indices.size) {
			D3D11_BOX box = { g->indices.offset, 0, 0, g->indices.offset + indexBytes, 1, 1 };
			context->UpdateSubresource(g->indices.buffer, 0, &box, indexData, 0, 0);
		}
		g->startIndex = g->indices.offset / (wide ? 4 : 2);
		if (vertexBytes) {
			if (!Allocate(vertexPool, vertexBytes + slack, vertices, g->vertices)) {
				Free(indexPool, g->indices);
				delete g;
				return nullptr;
			}
			UINT at = (g->vertices.offset + stride - 1) / stride * stride;
			if (g->vertices.size) {
				D3D11_BOX box = { at, 0, 0, at + vertexBytes, 1, 1 };
				context->UpdateSubresource(g->vertices.buffer, 0, &box, vertices, 0, 0);
			}
			g->baseVertex = at / stride;
		}
		return g;
	}

	void Release(Geometry * g) override {
		if (!g) return;
		Free(vertexPool, g->vertices);
		Free(indexPool, g->indices);
		delete g;
	}

	void Submit(const Draw & r) override {
		Bound & b = bound;
		if (r.colour != b.colour || r.depth != b.depth) {
			context->OMSetRenderTargets(1, &r.colour->colour, r.depth ? r.depth->depth : nullptr);
			b.colour = r.colour;
			b.depth = r.depth;
			// a texture that becomes the target is taken off the stages by D3D11: they are all set again
			for (auto & view : b.views) view = (ID3D11ShaderResourceView *)UNKNOWN;
		}
		r.colour->dirty = true;
		ID3D11ShaderResourceView * views[4];
		bool differ = false;
		for (int i = 0; i < 4; i++) {
			if (r.textures[i] && r.textures[i]->dirty) Resolve(r.textures[i]);
			views[i] = r.textures[i] ? r.textures[i]->view : nullptr;
			differ |= views[i] != b.views[i];
		}
		if (differ) {
			context->PSSetShaderResources(0, 4, views);
			memcpy(b.views, views, sizeof views);
		}
		for (int i = 0; i < 4; i++) {
			if (!r.textures[i] || (b.samplerSet[i] && !memcmp(&r.samplers[i], &b.samplers[i], sizeof(Sampler)))) continue;
			ID3D11SamplerState * state = SamplerFor(r.samplers[i]);
			context->PSSetSamplers(i, 1, &state);
			b.samplers[i] = r.samplers[i];
			b.samplerSet[i] = true;
		}
		if (memcmp(r.viewport, b.viewport, sizeof b.viewport)) {
			D3D11_VIEWPORT viewport = { r.viewport[0], r.viewport[1], r.viewport[2], r.viewport[3], 0, 1 };
			context->RSSetViewports(1, &viewport);
			memcpy(b.viewport, r.viewport, sizeof b.viewport);
		}
		if (memcmp(&r.scissor, &b.scissor, sizeof b.scissor)) {
			context->RSSetScissorRects(1, &r.scissor);
			b.scissor = r.scissor;
		}
		if (r.vertexShader != b.vertexShader) {
			context->VSSetShader(r.vertexShader->vertex, nullptr, 0);
			context->IASetInputLayout(r.vertexShader->layout);
			b.vertexShader = r.vertexShader;
		}
		if (r.pixelShader != b.pixelShader) {
			context->PSSetShader(r.pixelShader->pixel, nullptr, 0);
			b.pixelShader = r.pixelShader;
		}

		const State & s = r.state;
		if (!b.stateSet || memcmp(&s, &b.state, sizeof s)) {
			bool first = !b.stateSet;
			if (first || memcmp(&s.blendEnable, &b.state.blendEnable, 7)) {
				D3D11_BLEND_DESC desc = {};
				auto & t = desc.RenderTarget[0];
				t.BlendEnable = s.blendEnable;
				t.SrcBlend = Blend(s.srcColour);
				t.DestBlend = Blend(s.dstColour);
				t.SrcBlendAlpha = Blend(s.srcAlpha);
				t.DestBlendAlpha = Blend(s.dstAlpha);
				t.BlendOp = t.BlendOpAlpha = (D3D11_BLEND_OP)(s.blendOp + 1);
				t.RenderTargetWriteMask = s.writeMask;
				ID3D11BlendState *& state = StateSlot(blends, &desc, sizeof desc);
				if (!state) device->CreateBlendState(&desc, &state);
				b.blend = state;
			}
			if (first || memcmp(&s.depthEnable, &b.state.depthEnable, 10)) {
				D3D11_DEPTH_STENCIL_DESC desc;
				memset(&desc, 0, sizeof desc);
				desc.DepthEnable = s.depthEnable;
				desc.DepthWriteMask = s.depthWrite ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
				desc.DepthFunc = (D3D11_COMPARISON_FUNC)(s.depthFunc + 1);
				desc.StencilEnable = s.stencilEnable;
				desc.StencilReadMask = s.stencilRead;
				desc.StencilWriteMask = s.stencilWrite;
				desc.FrontFace.StencilFailOp = StencilOp(s.stencilFail);
				desc.FrontFace.StencilDepthFailOp = StencilOp(s.stencilDepthFail);
				desc.FrontFace.StencilPassOp = StencilOp(s.stencilPass);
				desc.FrontFace.StencilFunc = (D3D11_COMPARISON_FUNC)(s.stencilFunc + 1);
				desc.BackFace = desc.FrontFace;
				ID3D11DepthStencilState *& state = StateSlot(depths, &desc, sizeof desc);
				if (!state) device->CreateDepthStencilState(&desc, &state);
				b.depthState = state;
			}
			if (first || s.wireframe != b.state.wireframe || s.cull != b.state.cull || s.depthBias != b.state.depthBias) {
				D3D11_RASTERIZER_DESC desc = {};
				desc.FillMode = s.wireframe ? D3D11_FILL_WIREFRAME : D3D11_FILL_SOLID;
				desc.CullMode = s.cull == CULL_FRONT ? D3D11_CULL_FRONT : s.cull == CULL_BACK ? D3D11_CULL_BACK : D3D11_CULL_NONE;
				desc.DepthClipEnable = TRUE;
				desc.ScissorEnable = TRUE;
				desc.DepthBias = s.depthBias;
				ID3D11RasterizerState *& state = StateSlot(rasters, &desc, sizeof desc);
				if (!state) device->CreateRasterizerState(&desc, &state);
				context->RSSetState(state);
			}
			if (first || s.topology != b.state.topology) {
				static const D3D11_PRIMITIVE_TOPOLOGY topologies[] = {
					D3D11_PRIMITIVE_TOPOLOGY_POINTLIST, D3D11_PRIMITIVE_TOPOLOGY_LINELIST, D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP,
					D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP };
				context->IASetPrimitiveTopology(topologies[s.topology]);
			}
			b.state = s;
			b.stateSet = true;
		}
		if (b.blend != b.blendSet || memcmp(r.blendFactor, b.blendFactor, sizeof b.blendFactor)) {
			context->OMSetBlendState(b.blend, r.blendFactor, 0xFFFFFFFF);
			b.blendSet = b.blend;
			memcpy(b.blendFactor, r.blendFactor, sizeof b.blendFactor);
		}
		if (b.depthState != b.depthStateSet || r.stencilRef != b.stencilRef) {
			context->OMSetDepthStencilState(b.depthState, r.stencilRef);
			b.depthStateSet = b.depthState;
			b.stencilRef = r.stencilRef;
		}

		// the constants: those that differ from the last draw's
		bool vertexNew = r.vertexConstantBytes != b.vertexConstantBytes || r.vertexConstantBytes > sizeof lastVertexConstants ||
		                 memcmp(r.vertexConstants, lastVertexConstants, r.vertexConstantBytes);
		bool pixelNew = r.pixelConstantBytes != b.pixelConstantBytes || r.pixelConstantBytes > sizeof lastPixelConstants ||
		                memcmp(r.pixelConstants, lastPixelConstants, r.pixelConstantBytes);
		if (offsetting && (vertexNew || pixelNew)) {
			// each stage's part of the ring is whole runs of 16 constants (256 bytes)
			UINT vertexRoom = (r.vertexConstantBytes + 255) & ~255u, pixelRoom = (r.pixelConstantBytes + 255) & ~255u;
			UINT room = (vertexNew ? vertexRoom : 0) + (pixelNew ? pixelRoom : 0);
			if (constantRing.buffer && ((constantRing.position + 255) & ~255u) + room > constantRing.size) {
				// the ring begins again and what the stages have of it is gone: both are sent
				vertexNew = pixelNew = true;
				room = vertexRoom + pixelRoom;
			}
			UINT offset;
			BYTE * out = (BYTE *)Take(constantRing, room, 256, offset);
			if (!out) return;
			if (vertexNew) memcpy(out, r.vertexConstants, r.vertexConstantBytes);
			if (pixelNew) memcpy(out + (vertexNew ? vertexRoom : 0), r.pixelConstants, r.pixelConstantBytes);
			context->Unmap(constantRing.buffer, 0);
			if (vertexNew) {
				UINT first = offset / 16, count = vertexRoom / 16;
				context1->VSSetConstantBuffers1(0, 1, &constantRing.buffer, &first, &count);
				offset += vertexRoom;
			}
			if (pixelNew) {
				UINT first = offset / 16, count = pixelRoom / 16;
				context1->PSSetConstantBuffers1(1, 1, &constantRing.buffer, &first, &count);
			}
		} else if (!offsetting) {
			if (vertexNew) {
				ID3D11Buffer * v = Constants(vertexConstants, vertexConstantSize, r.vertexConstants, r.vertexConstantBytes);
				context->VSSetConstantBuffers(0, 1, &v);
			}
			if (pixelNew) {
				ID3D11Buffer * p = Constants(pixelConstants, pixelConstantSize, r.pixelConstants, r.pixelConstantBytes);
				context->PSSetConstantBuffers(1, 1, &p);
			}
		}
		if (vertexNew && r.vertexConstantBytes <= sizeof lastVertexConstants) {
			memcpy(lastVertexConstants, r.vertexConstants, r.vertexConstantBytes);
			b.vertexConstantBytes = r.vertexConstantBytes;
		} else if (vertexNew) {
			b.vertexConstantBytes = 0;
		}
		if (pixelNew && r.pixelConstantBytes <= sizeof lastPixelConstants) {
			memcpy(lastPixelConstants, r.pixelConstants, r.pixelConstantBytes);
			b.pixelConstantBytes = r.pixelConstantBytes;
		} else if (pixelNew) {
			b.pixelConstantBytes = 0;
		}

		ID3D11Buffer * vertexBuffer, * indexBuffer;
		UINT stride, baseVertex = 0, startIndex, indexCount;
		DXGI_FORMAT indexFormat;
		if (const Geometry * g = r.geometry) {
			vertexBuffer = g->vertices.buffer;
			indexBuffer = g->indices.buffer;
			stride = g->stride;
			baseVertex = g->baseVertex;
			startIndex = g->startIndex;
			indexCount = g->indexCount;
			indexFormat = g->indexFormat;
		} else {
			// the vertices, at a multiple of their size (of 16 bytes) so that they are named by number, then the indices
			stride = r.vertices ? r.stride : 0;
			UINT vertexBytes = stride ? r.vertexCount * stride : 0, indexBytes = r.indexCount * 4, offset;
			UINT indexAt = (vertexBytes + 3) & ~3u;
			BYTE * out = (BYTE *)Take(streamRing, indexAt + indexBytes, stride ? stride : 4, offset);
			if (!out) return;
			if (vertexBytes) memcpy(out, r.vertices, vertexBytes);
			memcpy(out + indexAt, r.indices, indexBytes);
			context->Unmap(streamRing.buffer, 0);
			vertexBuffer = stride ? streamRing.buffer : nullptr;
			indexBuffer = streamRing.buffer;
			if (stride) baseVertex = offset / stride;
			startIndex = (offset + indexAt) / 4;
			indexCount = r.indexCount;
			indexFormat = DXGI_FORMAT_R32_UINT;
		}
		if (vertexBuffer && (vertexBuffer != b.vertexBuffer || stride != b.stride)) {
			UINT none = 0;
			context->IASetVertexBuffers(0, 1, &vertexBuffer, &stride, &none);
			b.vertexBuffer = vertexBuffer;
			b.stride = stride;
		}
		if (indexBuffer != b.indexBuffer || indexFormat != b.indexFormat) {
			context->IASetIndexBuffer(indexBuffer, indexFormat, 0);
			b.indexBuffer = indexBuffer;
			b.indexFormat = indexFormat;
		}
		context->DrawIndexed(indexCount, startIndex, baseVertex);
	}

	void EndFrame(Texture * back, UINT width, UINT height) override {
		ID3D11RenderTargetView * none = nullptr;
		context->OMSetRenderTargets(1, &none, nullptr);
		bound.colour = bound.depth = nullptr;
		Resolve(back);
		if (back->width == outputWidth && back->height == outputHeight) {
			context->CopyResource(swapBuffer, back->resource);
			return;
		}
		float black[4] = { 0, 0, 0, 1 };
		context->ClearRenderTargetView(swapTarget, black);
		width = std::min(width, outputWidth);
		height = std::min(height, outputHeight);
		UINT dstX = (outputWidth - width) / 2, dstY = (outputHeight - height) / 2;
		if (back->width == width && back->height == height) {
			context->CopySubresourceRegion(swapBuffer, 0, dstX, dstY, 0, back->resource, 0, nullptr);
			return;
		}
		// a picture larger than it is shown (supersampling): scaled, its pixels averaged
		if (!MakeScaler()) return;
		D3D11_VIEWPORT viewport = { (float)dstX, (float)dstY, (float)width, (float)height, 0, 1 };
		context->OMSetRenderTargets(1, &swapTarget, nullptr);
		context->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
		context->OMSetDepthStencilState(nullptr, 0);
		context->RSSetState(scaleRaster);
		context->RSSetViewports(1, &viewport);
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(scaleVertex, nullptr, 0);
		context->PSSetShader(scalePixel, nullptr, 0);
		context->PSSetShaderResources(0, 1, &back->view);
		context->PSSetSamplers(0, 1, &scaleSampler);
		context->Draw(3, 0);
		ID3D11ShaderResourceView * noView = nullptr;
		context->PSSetShaderResources(0, 1, &noView);
		context->OMSetRenderTargets(1, &none, nullptr);
		Forget();   // the next frame's first draw sets everything again
	}

	void Present() override {
		HRESULT hr = swapChain->Present(vsync ? 1 : 0, !vsync && tearing ? DXGI_PRESENT_ALLOW_TEARING : 0);
		// a device the driver reset or removed (a display or GPU change while the game was behind another window) shows
		// nothing more: said, not left frozen on its last picture as if the game had hung
		if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
			HostFatal("d3d11: showing a frame failed (%08lx; the device: %08lx)", (unsigned long)hr, (unsigned long)device->GetDeviceRemovedReason());
	}
	void SetVSync(bool on) override { vsync = on; }

	// The window's buffers made again: of that size, HDR10's 10 bits or the 8 as before.
	void MakeBuffers(UINT width, UINT height) {
		context->OMSetRenderTargets(0, nullptr, nullptr);
		context->ClearState();
		context->Flush();
		Forget();
		if (swapTarget) swapTarget->Release(), swapTarget = nullptr;
		if (swapBuffer) swapBuffer->Release(), swapBuffer = nullptr;
		outputWidth = width;
		outputHeight = height;
		HRESULT hr = swapChain->ResizeBuffers(0, width, height, hdr ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_B8G8R8A8_UNORM,
		                                      SwapChainFlags());
		if (FAILED(hr)) HostLog("display: ResizeBuffers failed (%08lx)", (unsigned long)hr);
		SendDxgiHdrMetadata(swapChain, hdr, metaPeak, metaAverage);
		swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&swapBuffer);
		device->CreateRenderTargetView(swapBuffer, nullptr, &swapTarget);
	}

	void Resize(UINT width, UINT height) override { MakeBuffers(width, height); }

	bool SetHdr(bool on) override {
		IDXGISwapChain3 * chain = nullptr;
		if (FAILED(swapChain->QueryInterface(__uuidof(IDXGISwapChain3), (void **)&chain))) return false;
		UINT support = 0;
		bool can = on && DisplayHdr(window, nullptr) &&
		           SUCCEEDED(chain->CheckColorSpaceSupport(DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020, &support)) &&
		           (support & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT);
		if (can != hdr) {
			hdr = can;
			MakeBuffers(outputWidth, outputHeight);
			chain->SetColorSpace1(hdr ? DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020 : DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709);
			SendDxgiHdrMetadata(swapChain, hdr, metaPeak, metaAverage);
		}
		chain->Release();
		return hdr;
	}

	void SetHdrMetadata(float maxNits, float maxAverageNits) override {
		metaPeak = maxNits;
		metaAverage = maxAverageNits;
		SendDxgiHdrMetadata(swapChain, hdr, metaPeak, metaAverage);
	}
};

}  // namespace

Device * CreateD3D11(HWND window, UINT width, UINT height) {
	D3D11 * d = new D3D11;
	d->Init(window, width, height);
	return d;
}

}  // namespace gpu

gpu::Device * g_gpu;
