// Xbox texture layouts and GPU textures made from them. A texture's memory belongs to the game, which may rewrite
// it at any time: each one in use is looked at once a frame (hashed, unless its memory is watched and was not written)
// and uploaded again when it changed.
//
// HD textures: a PNG in hd\ beside the executable named by a texture's hash (the first 16 hex digits of its name) is
// drawn in its place, at whatever size it is, with a full chain of mipmaps; the game's coordinates are the same, so it
// only has to keep the original's proportions. JSRF_TEXDUMP=1 saves every texture the game draws, as it decodes it,
// in texdump\ as <hash>_<width>x<height>_<format>.png: the names to give replacements.
#include "xd3d.h"
#include "video.h"
#ifdef _WIN32
#include <wincodec.h>
#include <wrl/client.h>
#endif
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "host.h"

#ifdef _WIN32
using Microsoft::WRL::ComPtr;
#endif

int HostWatchChanged(const void * data, SIZE_T bytes, uint32_t & seen);   // watch.cpp

static unsigned s_frame = 1;
unsigned g_textureEpoch = 1;   // moves on whenever a texture may have to be looked at again: what device.cpp remembers of one is of this

void HostTextureFrame() {
	s_frame++;
	g_textureEpoch++;
}

UINT XBitsPerPixel(DWORD format) {
	switch (format) {
	case 0x00: case 0x01: case 0x0B: case 0x0E: case 0x0F: case 0x13: case 0x19: case 0x1B: case 0x1F:
		return 8;
	case 0x06: case 0x07: case 0x12: case 0x1E: case 0x2A: case 0x2B: case 0x2E: case 0x2F: case 0x33: case 0x36:
	case 0x3A: case 0x3B: case 0x3C: case 0x3F: case 0x40: case 0x41:
		return 32;
	case 0x0C:
		return 4;
	default:
		return 16;
	}
}

bool XIsCompressed(DWORD format) { return format == 0x0C || format == 0x0E || format == 0x0F; }

bool XIsLinear(DWORD format) {
	switch (format) {
	case 0x10: case 0x11: case 0x12: case 0x13: case 0x16: case 0x17: case 0x1B: case 0x1C: case 0x1D: case 0x1E:
	case 0x1F: case 0x20: case 0x24: case 0x25: case 0x2E: case 0x2F: case 0x30: case 0x31: case 0x35: case 0x36:
	case 0x37: case 0x3D: case 0x3E: case 0x3F: case 0x40: case 0x41:
		return true;
	default:
		return false;
	}
}

bool XIsDepth(DWORD format) { return (format >= 0x2A && format <= 0x31); }

XTextureInfo XDecodeTexture(const XPixelContainer * t) {
	XTextureInfo info = {};
	info.format = (t->Format >> 8) & 0xFF;
	info.linear = XIsLinear(info.format);
	info.cube = (t->Format & 4) != 0;
	if (t->Size) {
		info.width = (t->Size & 0xFFF) + 1;
		info.height = ((t->Size >> 12) & 0xFFF) + 1;
		info.pitch = ((t->Size >> 24) + 1) * 64;
		info.depth = 1;
		info.levels = 1;
	} else {
		info.width = 1u << ((t->Format >> 20) & 0xF);
		info.height = 1u << ((t->Format >> 24) & 0xF);
		info.depth = 1u << ((t->Format >> 28) & 0xF);
		info.levels = (t->Format >> 16) & 0xF;
		if (!info.levels) info.levels = 1;
		info.volume = ((t->Format >> 4) & 0xF) == 3;
		info.pitch = info.width * XBitsPerPixel(info.format) / 8;
	}
	return info;
}

static UINT Max1(UINT x) { return x ? x : 1; }

UINT XLevelPitch(const XTextureInfo & info, UINT level) {
	UINT width = Max1(info.width >> level);
	if (info.linear) return info.pitch;
	if (XIsCompressed(info.format)) return ((width + 3) / 4) * (info.format == 0x0C ? 8 : 16);
	return width * XBitsPerPixel(info.format) / 8;
}

UINT XLevelSize(const XTextureInfo & info, UINT level) {
	UINT height = Max1(info.height >> level), depth = Max1(info.depth >> level);
	if (XIsCompressed(info.format)) height = (height + 3) / 4;
	return XLevelPitch(info, level) * height * depth;
}

static UINT FaceSize(const XTextureInfo & info) {
	UINT size = 0;
	for (UINT i = 0; i < info.levels; i++) size += XLevelSize(info, i);
	return info.cube ? (size + 127) & ~127u : size;
}

UINT XLevelOffset(const XTextureInfo & info, UINT face, UINT level) {
	UINT offset = face * FaceSize(info);
	for (UINT i = 0; i < level; i++) offset += XLevelSize(info, i);
	return offset;
}

UINT XTextureBytes(const XTextureInfo & info) { return FaceSize(info) * (info.cube ? 6 : 1); }

// Swizzled textures interleave the bits of x, y and z, each while its dimension has bits left.
static void SwizzleMasks(UINT width, UINT height, UINT depth, UINT & mx, UINT & my, UINT & mz) {
	mx = my = mz = 0;
	UINT bit = 1;
	for (UINT i = 1; i < width || i < height || i < depth; i <<= 1) {
		if (i < width) { mx |= bit; bit <<= 1; }
		if (i < height) { my |= bit; bit <<= 1; }
		if (i < depth) { mz |= bit; bit <<= 1; }
	}
}

static void Unswizzle(const uint8_t * src, uint8_t * dst, UINT width, UINT height, UINT depth, UINT bytes) {
	UINT mx, my, mz;
	SwizzleMasks(width, height, depth, mx, my, mz);
	UINT oz = 0;
	for (UINT z = 0; z < depth; z++, oz = (oz - mz) & mz) {
		UINT oy = 0;
		for (UINT y = 0; y < height; y++, oy = (oy - my) & my) {
			UINT ox = 0;
			uint8_t * out = dst + (size_t)(z * height + y) * width * bytes;
			if (bytes == 4) {
				for (UINT x = 0; x < width; x++, ox = (ox - mx) & mx)
					((uint32_t *)out)[x] = ((const uint32_t *)src)[ox + oy + oz];
			} else if (bytes == 2) {
				for (UINT x = 0; x < width; x++, ox = (ox - mx) & mx)
					((uint16_t *)out)[x] = ((const uint16_t *)src)[ox + oy + oz];
			} else {
				for (UINT x = 0; x < width; x++, ox = (ox - mx) & mx) out[x] = src[ox + oy + oz];
			}
		}
	}
}

static uint32_t Argb(uint32_t a, uint32_t r, uint32_t g, uint32_t b) { return a << 24 | r << 16 | g << 8 | b; }
static uint32_t E4(uint32_t v) { return v * 17; }
static uint32_t E5(uint32_t v) { return v << 3 | v >> 2; }
static uint32_t E6(uint32_t v) { return v << 2 | v >> 4; }

// One row to B8G8R8A8.
static void Convert(DWORD format, const uint8_t * src, uint32_t * dst, UINT width) {
	const uint16_t * w = (const uint16_t *)src;
	const uint32_t * d = (const uint32_t *)src;
	switch (format) {
	case 0x00: case 0x13: for (UINT x = 0; x < width; x++) dst[x] = Argb(255, src[x], src[x], src[x]); break;
	case 0x01: case 0x1B: for (UINT x = 0; x < width; x++) dst[x] = src[x] * 0x01010101u; break;
	case 0x19: case 0x1F: for (UINT x = 0; x < width; x++) dst[x] = Argb(src[x], 255, 255, 255); break;
	case 0x02: case 0x10: for (UINT x = 0; x < width; x++) dst[x] = Argb(w[x] & 0x8000 ? 255 : 0, E5(w[x] >> 10 & 31), E5(w[x] >> 5 & 31), E5(w[x] & 31)); break;
	case 0x03: case 0x1C: for (UINT x = 0; x < width; x++) dst[x] = Argb(255, E5(w[x] >> 10 & 31), E5(w[x] >> 5 & 31), E5(w[x] & 31)); break;
	case 0x04: case 0x1D: for (UINT x = 0; x < width; x++) dst[x] = Argb(E4(w[x] >> 12), E4(w[x] >> 8 & 15), E4(w[x] >> 4 & 15), E4(w[x] & 15)); break;
	case 0x05: case 0x11: for (UINT x = 0; x < width; x++) dst[x] = Argb(255, E5(w[x] >> 11), E6(w[x] >> 5 & 63), E5(w[x] & 31)); break;
	case 0x06: case 0x12: memcpy(dst, src, width * 4); break;
	case 0x07: case 0x1E: for (UINT x = 0; x < width; x++) dst[x] = d[x] | 0xFF000000; break;
	case 0x1A: case 0x20: for (UINT x = 0; x < width; x++) { uint32_t l = w[x] & 255; dst[x] = Argb(w[x] >> 8, l, l, l); } break;
	case 0x28: case 0x17: for (UINT x = 0; x < width; x++) { uint32_t lo = w[x] & 255, hi = w[x] >> 8; dst[x] = Argb(hi, lo, hi, lo); } break;
	case 0x29: case 0x16: for (UINT x = 0; x < width; x++) { uint32_t lo = w[x] & 255, hi = w[x] >> 8; dst[x] = Argb(lo, hi, hi, lo); } break;
	case 0x3A: case 0x3F: for (UINT x = 0; x < width; x++) dst[x] = (d[x] & 0xFF00FF00) | (d[x] >> 16 & 255) | (d[x] & 255) << 16; break;
	case 0x3B: case 0x40: for (UINT x = 0; x < width; x++) { uint32_t v = d[x]; dst[x] = Argb(v & 255, v >> 8 & 255, v >> 16 & 255, v >> 24); } break;
	case 0x3C: case 0x41: for (UINT x = 0; x < width; x++) { uint32_t v = d[x]; dst[x] = Argb(v & 255, v >> 24, v >> 16 & 255, v >> 8 & 255); } break;
	case 0x24: case 0x25:
		for (UINT x = 0; x + 1 < width; x += 2) {
			const uint8_t * p = src + x * 2;
			int y0 = format == 0x24 ? p[0] : p[1], y1 = format == 0x24 ? p[2] : p[3];
			int u = (format == 0x24 ? p[1] : p[0]) - 128, v = (format == 0x24 ? p[3] : p[2]) - 128;
			for (int k = 0; k < 2; k++) {
				int c = (k ? y1 : y0) - 16;
				auto clamp = [](int n) { return n < 0 ? 0 : n > 255 ? 255 : n; };
				dst[x + k] = Argb(255, clamp((298 * c + 409 * v + 128) >> 8), clamp((298 * c - 100 * u - 208 * v + 128) >> 8),
				                  clamp((298 * c + 516 * u + 128) >> 8));
			}
		}
		break;
	default: for (UINT x = 0; x < width; x++) dst[x] = 0xFFFF00FF; break;
	}
}

static uint64_t Hash(const void * data, size_t bytes, uint64_t seed) {
	const uint64_t * p = (const uint64_t *)data;
	uint64_t a = seed ^ 0x9E3779B97F4A7C15ull, b = seed + 0x632BE59BD9B4E019ull;
	size_t words = bytes / 8;
	size_t i = 0;
	for (; i + 2 <= words; i += 2) {
		a = (a ^ p[i]) * 0x100000001B3ull;
		b = (b ^ p[i + 1]) * 0xC2B2AE3D27D4EB4Full;
	}
	const uint8_t * tail = (const uint8_t *)(p + i);
	for (size_t n = i * 8; n < bytes; n++, tail++) a = (a ^ *tail) * 0x100000001B3ull;
	return a ^ (b >> 29) ^ (b << 35);
}

// ---- HD replacements and the dump ---------------------------------------------------------------------------------

static std::wstring ExecutableFolder() {
	wchar_t path[MAX_PATH];
	GetModuleFileNameW(nullptr, path, MAX_PATH);
	std::wstring s = path;
	return s.substr(0, s.find_last_of(L'\\') + 1);
}

#ifdef _WIN32
static IWICImagingFactory * Wic() {
	static IWICImagingFactory * factory = [] {
		CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		IWICImagingFactory * f = nullptr;
		CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
		return f;
	}();
	return factory;
}
#endif

// hd\'s PNGs by the hash their name starts with, looked for once
static const std::unordered_map<uint64_t, std::wstring> & Replacements() {
	static std::unordered_map<uint64_t, std::wstring> found = [] {
		std::unordered_map<uint64_t, std::wstring> map;
		std::wstring folder = ExecutableFolder() + L"hd\\";
		WIN32_FIND_DATAW data;
		HANDLE find = FindFirstFileW((folder + L"*.png").c_str(), &data);
		if (find == INVALID_HANDLE_VALUE) return map;
		do {
			wchar_t * end = nullptr;
			if (wcslen(data.cFileName) < 16) continue;
			wchar_t digits[17] = {};
			wcsncpy_s(digits, data.cFileName, 16);
			uint64_t hash = wcstoull(digits, &end, 16);
			if (end == digits + 16) map[hash] = folder + data.cFileName;
		} while (FindNextFileW(find, &data));
		FindClose(find);
		HostLog("hd: %zu replacement textures", map.size());
		return map;
	}();
	return found;
}

// The PNG at path as BGRA (not premultiplied).
static bool LoadPng(const std::wstring & path, std::vector<uint32_t> & pixels, UINT & width, UINT & height) {
#ifndef _WIN32
	uint32_t * bgra = nullptr;
	if (!HostPngLoad(path.c_str(), &bgra, &width, &height)) return false;
	pixels.assign(bgra, bgra + (size_t)width * height);
	free(bgra);
	return true;
#else
	IWICImagingFactory * wic = Wic();
	if (!wic) return false;
	ComPtr<IWICBitmapDecoder> decoder;
	ComPtr<IWICBitmapFrameDecode> frame;
	ComPtr<IWICFormatConverter> converter;
	if (FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) ||
	    FAILED(decoder->GetFrame(0, &frame)) || FAILED(wic->CreateFormatConverter(&converter)) ||
	    FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0,
	                                 WICBitmapPaletteTypeCustom)) ||
	    FAILED(converter->GetSize(&width, &height)))
		return false;
	pixels.resize((size_t)width * height);
	return SUCCEEDED(converter->CopyPixels(nullptr, width * 4, (UINT)pixels.size() * 4, (BYTE *)pixels.data()));
#endif
}

static void SavePng(const std::wstring & path, const uint32_t * pixels, UINT width, UINT height) {
#ifndef _WIN32
	if (!HostPngSave(path.c_str(), pixels, width, height, true)) HostLog("could not save %ls", path.c_str());
#else
	IWICImagingFactory * wic = Wic();
	if (!wic) return;
	ComPtr<IWICStream> stream;
	ComPtr<IWICBitmapEncoder> encoder;
	ComPtr<IWICBitmapFrameEncode> frame;
	WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
	if (FAILED(wic->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) ||
	    FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
	    FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
	    FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
	    FAILED(frame->SetSize(width, height)) || FAILED(frame->SetPixelFormat(&format)) ||
	    FAILED(frame->WritePixels(height, width * 4, width * height * 4, (BYTE *)pixels)) ||
	    FAILED(frame->Commit()) || FAILED(encoder->Commit()))
		HostLog("could not save %ls", path.c_str());
#endif
}

// One 4x4 block of BC1/2/3 as BGRA.
static void DecodeBlock(DWORD format, const uint8_t * block, uint32_t out[16]) {
	const uint8_t * colour = format == 0x0C ? block : block + 8;
	uint16_t c0 = colour[0] | colour[1] << 8, c1 = colour[2] | colour[3] << 8;
	uint32_t r[4], g[4], b[4], a[4] = { 255, 255, 255, 255 };
	r[0] = E5(c0 >> 11), g[0] = E6(c0 >> 5 & 63), b[0] = E5(c0 & 31);
	r[1] = E5(c1 >> 11), g[1] = E6(c1 >> 5 & 63), b[1] = E5(c1 & 31);
	if (format != 0x0C || c0 > c1) {
		r[2] = (2 * r[0] + r[1]) / 3, g[2] = (2 * g[0] + g[1]) / 3, b[2] = (2 * b[0] + b[1]) / 3;
		r[3] = (r[0] + 2 * r[1]) / 3, g[3] = (g[0] + 2 * g[1]) / 3, b[3] = (b[0] + 2 * b[1]) / 3;
	} else {
		r[2] = (r[0] + r[1]) / 2, g[2] = (g[0] + g[1]) / 2, b[2] = (b[0] + b[1]) / 2;
		r[3] = g[3] = b[3] = 0, a[3] = 0;
	}
	uint32_t bits = colour[4] | colour[5] << 8 | colour[6] << 16 | (uint32_t)colour[7] << 24;
	uint8_t alpha[16];
	if (format == 0x0E) {
		for (int i = 0; i < 16; i++) alpha[i] = (uint8_t)E4(block[i / 2] >> (i & 1) * 4 & 15);
	} else if (format == 0x0F) {
		uint32_t a0 = block[0], a1 = block[1], table[8] = { a0, a1 };
		for (int i = 2; i < 8; i++)
			table[i] = a0 > a1 ? ((8 - i) * a0 + (i - 1) * a1) / 7 : i < 6 ? ((6 - i) * a0 + (i - 1) * a1) / 5 : i == 6 ? 0 : 255;
		uint64_t indices = 0;
		for (int i = 0; i < 6; i++) indices |= (uint64_t)block[2 + i] << 8 * i;
		for (int i = 0; i < 16; i++) alpha[i] = (uint8_t)table[indices >> 3 * i & 7];
	}
	for (int i = 0; i < 16; i++) {
		int k = bits >> 2 * i & 3;
		out[i] = Argb(format == 0x0C ? a[k] : alpha[i], r[k], g[k], b[k]);
	}
}

// texdump\<hash>_<w>x<h>_<format>.png: the top level of a 2D texture, once
static void Dump(const XTextureInfo & info, const uint8_t * data, uint64_t hash) {
	static const bool on = getenv("JSRF_TEXDUMP") && atoi(getenv("JSRF_TEXDUMP"));
	static std::unordered_set<uint64_t> done;
	if (!on || info.cube || info.volume || !done.insert(hash).second) return;
	static const std::wstring folder = [] {
		std::wstring f = ExecutableFolder() + L"texdump\\";
		CreateDirectoryW(f.c_str(), nullptr);
		return f;
	}();
	UINT width = info.width, height = info.height;
	std::vector<uint32_t> pixels((size_t)width * height);
	if (XIsCompressed(info.format)) {
		UINT blockBytes = info.format == 0x0C ? 8 : 16;
		for (UINT by = 0; by < height / 4; by++)
			for (UINT bx = 0; bx < width / 4; bx++) {
				uint32_t block[16];
				DecodeBlock(info.format, data + ((size_t)by * (width / 4) + bx) * blockBytes, block);
				for (int i = 0; i < 16; i++) pixels[(size_t)(by * 4 + i / 4) * width + bx * 4 + i % 4] = block[i];
			}
	} else {
		UINT bytes = XBitsPerPixel(info.format) / 8, pitch = XLevelPitch(info, 0);
		const uint8_t * source = data;
		std::vector<uint8_t> linear;
		if (!info.linear) {
			linear.resize((size_t)width * height * bytes);
			Unswizzle(data, linear.data(), width, height, 1, bytes);
			source = linear.data();
			pitch = width * bytes;
		}
		for (UINT y = 0; y < height; y++) Convert(info.format, source + (size_t)y * pitch, &pixels[(size_t)y * width], width);
	}
	wchar_t name[64];
	swprintf_s(name, L"%016llx_%ux%u_%02x.png", (unsigned long long)hash, width, height, (unsigned)info.format);
	SavePng(folder + name, pixels.data(), width, height);
}

// Whether the title menu's sheet in hd\ has the port's fourth entry lettered in its fourth place (tools/hdtitle.py):
// white letters in rows 175 to 190 of its 256. A sheet of before the entry, or none, has not, and the title names
// the entry in the game's text (src/JSRF/Menu/CTitleScreen.cpp).
extern "C" int HostTitleOnlineDrawn(void) {
	static int drawn = [] {
		if (g_options.authentic) return 0;
		auto it = Replacements().find(0x4a91a3a993ca8fd4ull);
		if (it == Replacements().end()) return 0;
		std::vector<uint32_t> pixels;
		UINT width = 0, height = 0;
		if (!LoadPng(it->second, pixels, width, height) || !width || !height) return 0;
		UINT white = 0, all = 0;
		for (UINT y = height * 175 / 256; y < height * 190 / 256; y += 2)
			for (UINT x = width * 70 / 256; x < width * 190 / 256; x += 2, all++) {
				uint32_t p = pixels[(size_t)y * width + x];
				if ((p & 0xFF) > 200 && (p >> 8 & 0xFF) > 200 && (p >> 16 & 0xFF) > 200 && p >> 24 > 200) white++;
			}
		return white * 10 > all ? 1 : 0;
	}();
	return drawn;
}

// The HD replacement of the texture of that hash, if hd\ has one: a 2D BGRA texture with all its mipmaps.
static bool CreateReplacement(const XTextureInfo & info, uint64_t hash, gpu::Texture *& texture) {
	if (info.cube || info.volume || g_options.authentic) return false;
	auto it = Replacements().find(hash);
	if (it == Replacements().end()) return false;
	std::vector<uint32_t> pixels;
	UINT width, height;
	if (!LoadPng(it->second, pixels, width, height) || width > 16384 || height > 16384) {
		HostLog("hd: could not load %ls", it->second.c_str());
		return false;
	}
	gpu::TextureDesc desc;
	desc.width = width;
	desc.height = height;
	desc.generateMips = true;
	gpu::SubData initial = { pixels.data(), width * 4, width * height * 4 };
	texture = g_gpu->CreateTexture(desc, &initial);
	if (!texture) return false;
	HostLog("hd: %016llx (%ux%u) drawn as %ux%u", (unsigned long long)hash, info.width, info.height, width, height);
	return true;
}

struct CacheKey {
	size_t data;
	DWORD format, size;
	bool operator==(const CacheKey & o) const { return data == o.data && format == o.format && size == o.size; }
};
struct CacheHash {
	// the low bits are those a table looks at: addresses are whole pages apart and the formats few, so they are mixed
	size_t operator()(const CacheKey & k) const {
		uint64_t h = (k.data ^ (uint64_t)k.format << 32 ^ (uint64_t)k.size << 13) * 0x9E3779B97F4A7C15ull;
		return (size_t)(h ^ h >> 29);
	}
};
struct CacheEntry {
	gpu::Texture * texture = nullptr;
	uint64_t hash = 0;
	uint32_t written = 0;   // the generation of its pages last seen (HostWatchChanged)
	bool hd = false;        // drawn from a replacement in the hd folder
	unsigned checked = 0;
	unsigned used = 0;
};
static std::unordered_map<CacheKey, CacheEntry, CacheHash> s_cache;

void HostTextureTouched(size_t data) {
	g_textureEpoch++;
	for (auto & [key, entry] : s_cache)
		if (key.data == data) entry.checked = 0, entry.written = ~0u;   // hashed again, written or not
}

static bool Create(const XTextureInfo & info, const uint8_t * data, CacheEntry & entry) {
	UINT faces = info.cube ? 6 : 1;
	bool compressed = XIsCompressed(info.format);
	gpu::TextureDesc desc;
	desc.width = info.width;
	desc.height = info.height;
	desc.depth = info.depth;
	desc.levels = info.levels;
	desc.kind = info.volume ? gpu::KIND_3D : info.cube ? gpu::KIND_CUBE : gpu::KIND_2D;
	desc.format = info.format == 0x0C ? gpu::FORMAT_BC1 : info.format == 0x0E ? gpu::FORMAT_BC2
		: info.format == 0x0F ? gpu::FORMAT_BC3 : gpu::FORMAT_BGRA8;
	UINT levels = info.levels;
	if (compressed) {
		// D3D11 wants whole blocks at the top level
		if ((info.width & 3) || (info.height & 3)) return false;
	}
	UINT largest = info.width > info.height ? info.width : info.height;
	if (info.volume && info.depth > largest) largest = info.depth;
	UINT possible = 1;
	while (largest >> possible) possible++;
	if (levels > possible) levels = possible;
	desc.levels = levels;
	std::vector<std::vector<uint8_t>> storage;
	std::vector<gpu::SubData> initial;
	storage.reserve(faces * levels);
	UINT bytes = XBitsPerPixel(info.format) / 8;
	for (UINT face = 0; face < faces; face++) {
		for (UINT level = 0; level < levels; level++) {
			const uint8_t * source = data + XLevelOffset(info, face, level);
			UINT width = Max1(info.width >> level), height = Max1(info.height >> level);
			UINT depth = info.volume ? Max1(info.depth >> level) : 1;
			gpu::SubData sub = {};
			if (compressed) {
				sub.data = source;
				sub.rowPitch = XLevelPitch(info, level);
				sub.slicePitch = sub.rowPitch * ((height + 3) / 4);
			} else {
				std::vector<uint8_t> linear;
				UINT pitch = XLevelPitch(info, level);
				if (!info.linear) {
					linear.resize((size_t)width * height * depth * bytes);
					Unswizzle(source, linear.data(), width, height, depth, bytes);
					source = linear.data();
					pitch = width * bytes;
				}
				storage.emplace_back((size_t)width * height * depth * 4);
				uint32_t * out = (uint32_t *)storage.back().data();
				for (UINT y = 0; y < height * depth; y++)
					Convert(info.format, source + (size_t)y * pitch, out + (size_t)y * width, width);
				sub.data = out;
				sub.rowPitch = width * 4;
				sub.slicePitch = width * height * 4;
			}
			initial.push_back(sub);
		}
	}
	entry.texture = g_gpu->CreateTexture(desc, initial.data());
	if (!entry.texture) HostLog("texture %ux%u format %02lx failed", info.width, info.height, info.format);
	return entry.texture != nullptr;
}

bool HostGetTexture(const XPixelContainer * texture, HostTexture & out) {
	if (!texture->Data) return false;
	XTextureInfo info = XDecodeTexture(texture);
	if (XIsDepth(info.format) || info.width > 4096 || info.height > 4096) return false;
	CacheKey key = { texture->Data, texture->Format & ~3u, texture->Size };
	CacheEntry & entry = s_cache[key];
	if (entry.checked != s_frame) {
		entry.checked = s_frame;
		const uint8_t * data = (const uint8_t *)texture->Data;
		UINT bytes = XTextureBytes(info);
		// in watched memory with none of its pages written since it was last looked at, it is the same; the writes
		// are taken before it is read, so one during the read is seen next time
		int written = HostWatchChanged(data, bytes, entry.written);
		if (!entry.texture || written != 0) {
			if (IsBadReadPtr(data, bytes)) return false;
			double start = HostSeconds();
			uint64_t hash = Hash(data, bytes, info.format);
			g_spent[SPENT_HASH] += HostSeconds() - start;
			if (!entry.texture || hash != entry.hash) {
				g_gpu->Release(entry.texture);
				entry.texture = nullptr;
				start = HostSeconds();
				Dump(info, data, hash);
				entry.hd = CreateReplacement(info, hash, entry.texture);
				bool made = entry.hd || Create(info, data, entry);
				g_spent[SPENT_CREATE] += HostSeconds() - start;
				g_spentCount[SPENT_CREATE]++;
				if (!made) return false;
				entry.hash = hash;
			}
		}
	}
	if (!entry.texture) return false;
	out.texture = entry.texture;
	out.scaleU = info.linear ? 1.0f / info.width : 1.0f;
	out.scaleV = info.linear ? 1.0f / info.height : 1.0f;
	out.dimension = info.cube ? 6 : info.volume ? 3 : 2;
	out.hd = entry.hd;
	return true;
}
