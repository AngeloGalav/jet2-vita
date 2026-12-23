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
#include <atomic>
#include <algorithm>
#include <climits>
#include <cmath>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "host.h"
#include "png.h"
#include "skin.h"

int HostWatchChanged(const void * data, SIZE_T bytes, uint32_t & seen);   // watch.cpp
int HostSkinPictureOf(const uint8_t * data, size_t bytes, unsigned width, unsigned height, unsigned format);   // skins.cpp
gpu::Texture * HostSkinTexture(int picture);

static unsigned s_frame = 1;
unsigned g_textureEpoch = 1;   // moves on whenever a texture may have to be looked at again: what device.cpp remembers of one is of this

static void DropUnused();
void HostTextureFrame() {
	DropUnused();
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

// ---- a picture of the player's own as their graffiti ----
// ss.png, s.png, m.png, l.png and xl.png in mods\graffiti (beside the folders of the graffiti drawn in the game) are the
// player's graffiti of those sizes, in the story and online, where each is sent as a drawing is and the others see
// it; a size with no file is the game's. The sizes are 128 by 128 (ss and s), 384 by 256, 512 by 256 and 1024 by 256:
// a picture is scaled to fit, whole, with nothing about it where its shape is not the size's. One of more than 4096
// pixels a side or 8 MB is left out.
std::wstring HostGraffitiFolder();   // host/files.cpp
namespace {
const UINT MOD_WIDE[5] = { 128, 128, 384, 512, 1024 }, MOD_HIGH[5] = { 128, 128, 256, 256, 256 };

// The pixels (BGRA) as the game has a graffiti: blocks of 16 bytes, sixteen alphas of four bits and then two colours
// (565) and sixteen choices of the four between them (the Xbox's format 0x0E). Without alpha: DXT1 (0x0C).
void ModEncode(const std::vector<uint32_t> & pixels, UINT wide, UINT high, uint8_t * out, bool alpha = true) {
	for (UINT by = 0; by < high; by += 4)
		for (UINT bx = 0; bx < wide; bx += 4, out += alpha ? 16 : 8) {
			int c[16][3], low[3] = { 255, 255, 255 }, top[3] = { 0, 0, 0 }, seen = 0;
			uint64_t alphas = 0;
			for (int i = 0; i < 16; i++) {
				uint32_t p = pixels[(by + i / 4) * wide + bx + i % 4];
				int a = alpha ? ((p >> 24) * 15 + 127) / 255 : 15;
				alphas |= (uint64_t)a << i * 4;
				for (int k = 0; k < 3; k++) c[i][k] = p >> (16 - k * 8) & 255;   // red, green, blue
				if (!a) continue;
				seen++;
				for (int k = 0; k < 3; k++) low[k] = std::min(low[k], c[i][k]), top[k] = std::max(top[k], c[i][k]);
			}
			if (!seen) for (int k = 0; k < 3; k++) low[k] = top[k] = 0;
			// the two colours are the ends of the box's diagonal: the one that runs as red does with green and with blue
			long withGreen = 0, withBlue = 0;
			for (int i = 0; i < 16; i++) {
				if (!(alphas >> i * 4 & 15)) continue;
				int r = c[i][0] * 2 - low[0] - top[0];
				withGreen += r * (c[i][1] * 2 - low[1] - top[1]);
				withBlue += r * (c[i][2] * 2 - low[2] - top[2]);
			}
			int a[3] = { top[0], withGreen < 0 ? low[1] : top[1], withBlue < 0 ? low[2] : top[2] };
			int b[3] = { low[0], withGreen < 0 ? top[1] : low[1], withBlue < 0 ? top[2] : low[2] };
			auto pack = [](const int * v) { return (uint16_t)((v[0] * 31 + 127) / 255 << 11 | (v[1] * 63 + 127) / 255 << 5 | (v[2] * 31 + 127) / 255); };
			uint16_t c0 = pack(a), c1 = pack(b);
			int four[4][3];
			for (int k = 0; k < 3; k++) {
				int bits = k == 1 ? 63 : 31, shift = k == 0 ? 11 : k == 1 ? 5 : 0;
				four[0][k] = (c0 >> shift & bits) * 255 / bits, four[1][k] = (c1 >> shift & bits) * 255 / bits;
				four[2][k] = (2 * four[0][k] + four[1][k]) / 3, four[3][k] = (four[0][k] + 2 * four[1][k]) / 3;
			}
			uint32_t choices = 0;
			for (int i = 0; i < 16; i++) {
				int best = 0, least = INT_MAX;
				for (int n = 0; n < 4; n++) {
					int d = 0;
					for (int k = 0; k < 3; k++) d += (c[i][k] - four[n][k]) * (c[i][k] - four[n][k]);
					if (d < least) least = d, best = n;
				}
				choices |= (uint32_t)best << i * 2;
			}
			if (!alpha) {
				if (c0 < c1) std::swap(c0, c1), choices ^= 0x55555555;   // keep 4-colour mode
				if (c0 == c1) choices = 0;
				memcpy(out, &c0, 2), memcpy(out + 2, &c1, 2), memcpy(out + 4, &choices, 4);
				continue;
			}
			memcpy(out, &alphas, 8);
			memcpy(out + 8, &c0, 2), memcpy(out + 10, &c1, 2), memcpy(out + 12, &choices, 4);
		}
}

// A picture scaled into the middle of wide by high, whole: each pixel the mean of what it covers of the picture
// (colour by its alpha)
std::vector<uint32_t> ModFit(const std::vector<uint32_t> & from, UINT fromWide, UINT fromHigh, UINT wide, UINT high) {
	std::vector<uint32_t> to((size_t)wide * high, 0);
	double scale = std::min((double)wide / fromWide, (double)high / fromHigh);
	UINT w = std::max(1u, std::min(wide, (UINT)(fromWide * scale + 0.5))), h = std::max(1u, std::min(high, (UINT)(fromHigh * scale + 0.5)));
	UINT left = (wide - w) / 2, above = (high - h) / 2;
	for (UINT y = 0; y < h; y++)
		for (UINT x = 0; x < w; x++) {
			UINT x0 = (UINT)((uint64_t)x * fromWide / w), x1 = std::max(x0 + 1, (UINT)((uint64_t)(x + 1) * fromWide / w));
			UINT y0 = (UINT)((uint64_t)y * fromHigh / h), y1 = std::max(y0 + 1, (UINT)((uint64_t)(y + 1) * fromHigh / h));
			uint64_t sum[4] = {}, count = 0;
			for (UINT sy = y0; sy < y1 && sy < fromHigh; sy++)
				for (UINT sx = x0; sx < x1 && sx < fromWide; sx++, count++) {
					uint32_t p = from[(size_t)sy * fromWide + sx], a = p >> 24;
					sum[3] += a;
					for (int k = 0; k < 3; k++) sum[k] += (p >> k * 8 & 255) * a;
				}
			if (!count || !sum[3]) continue;
			uint32_t p = (uint32_t)((sum[3] + count / 2) / count) << 24;
			for (int k = 0; k < 3; k++) p |= (uint32_t)std::min<uint64_t>(255, (sum[k] + sum[3] / 2) / sum[3]) << k * 8;
			to[(size_t)(above + y) * wide + left + x] = p;
		}
	return to;
}

// The five sizes' pictures as the game has them, empty where there is none
const std::vector<uint8_t> * ModGraffiti() {
	static std::vector<uint8_t> made[5];
	static bool looked;
	if (looked) return made;
	looked = true;
	static const wchar_t * const names[5] = { L"ss.png", L"s.png", L"m.png", L"l.png", L"xl.png" };
	std::wstring folder = HostGraffitiFolder();
	for (int size = 0; size < 5; size++) {
		std::wstring path = folder + names[size];
		WIN32_FILE_ATTRIBUTE_DATA data;
		if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) || data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
		if (data.nFileSizeHigh || data.nFileSizeLow > 8 << 20) { HostLog("graffiti: %ls is more than 8 MB, and left out", names[size]); continue; }
		std::vector<uint32_t> pixels;
		UINT wide = 0, high = 0;
		if (!HostPngLoad(path.c_str(), pixels, wide, high) || !wide || !high) { HostLog("graffiti: %ls is not a picture this reads", names[size]); continue; }
		if (wide > 4096 || high > 4096) { HostLog("graffiti: %ls is more than 4096 pixels a side, and left out", names[size]); continue; }
		made[size].resize(MOD_WIDE[size] * MOD_HIGH[size]);
		ModEncode(ModFit(pixels, wide, high, MOD_WIDE[size], MOD_HIGH[size]), MOD_WIDE[size], MOD_HIGH[size], made[size].data());
		HostLog("graffiti: %ls is the player's, %u by %u", names[size], wide, high);
	}
	return made;
}
}

// The player's picture for a size of graffiti, into out (which may be null): 1 when there is one
// (Files/FileManager.cpp's CopyTagToImage by x64/edits.py, and Graffiti/NetGraffiti.cpp, which tells the server of it)
extern "C" int HostModGraffiti(int size, void * out) {
	if (size < 0 || size >= 5) return 0;
	const std::vector<uint8_t> & picture = ModGraffiti()[size];
	if (picture.empty()) return 0;
	if (out) memcpy(out, picture.data(), picture.size());
	return 1;
}

// BGRA to DXT3 (alpha) or DXT1, for skins sent online
void HostEncodeBlocks(const std::vector<uint32_t> & pixels, UINT wide, UINT high, bool alpha, uint8_t * out) {
	ModEncode(pixels, wide, high, out, alpha);
}

// One 4x4 block of BC1/2/3 as BGRA.
void HostDecodeBlock(DWORD format, const uint8_t * block, uint32_t out[16]) { skin::DecodeBlock(format, block, out); }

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
				HostDecodeBlock(info.format, data + ((size_t)by * (width / 4) + bx) * blockBytes, block);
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
	if (!HostPngSave((folder + name).c_str(), pixels.data(), width, height, true)) HostLog("could not save %ls%ls", folder.c_str(), name);
}

// Whether the title menu's sheet in hd\ has the port's fourth entry lettered in its fourth place (tools/hdtitle.py):
// white letters in rows 175 to 190 of its 256. A sheet of before the entry, or none, has not, and the title names
// the entry in the game's text (src/JSRF/Menu/CTitleScreen.cpp).
extern "C" int HostTitleOnlineDrawn(void) {
	static int drawn = [] {
		auto it = Replacements().find(0x4a91a3a993ca8fd4ull);
		if (it == Replacements().end()) return 0;
		std::vector<uint32_t> pixels;
		UINT width = 0, height = 0;
		if (!HostPngLoad(it->second.c_str(), pixels, width, height) || !width || !height) return 0;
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
	if (info.cube || info.volume) return false;
	auto it = Replacements().find(hash);
	if (it == Replacements().end()) return false;
	std::vector<uint32_t> pixels;
	UINT width, height;
	if (!HostPngLoad(it->second.c_str(), pixels, width, height) || width > 16384 || height > 16384) {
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
	uint32_t sample = 0;    // what was in some places of it when it was last hashed, and
	uint8_t same = 0;       // the times running that found it the same (where writes are not watched)
	bool hd = false;        // drawn from a replacement in the hd folder
	bool solid = false;     // every texel is opaque (known on the Vita only)
	int skin = -1;          // character texture id (host/skins.cpp), or -1
	unsigned checked = 0;
	unsigned used = 0;
};
static std::unordered_map<CacheKey, CacheEntry, CacheHash> s_cache;

// A mission's file is loaded: the textures nothing drew in the one before it are let go, with the next frame. (Each
// stage's lie at addresses of their own, so those of stages gone by are never asked for again.)
static std::atomic<bool> s_newMission;
void HostTextureMission() { s_newMission = true; }
static void DropUnused() {
	static unsigned since;   // the frame the mission before began with
	if (!s_newMission.exchange(false)) return;
	size_t before = s_cache.size();
	for (auto it = s_cache.begin(); it != s_cache.end();) {
		if (it->second.checked >= since) { ++it; continue; }
		g_gpu->Release(it->second.texture);
		it = s_cache.erase(it);
	}
	HostLog("textures: %u of %u let go", (unsigned)(before - s_cache.size()), (unsigned)before);
	since = s_frame;
}

void HostTextureTouched(size_t data) {
	g_textureEpoch++;
	for (auto & [key, entry] : s_cache)
		if (key.data == data) entry.checked = 0, entry.written = ~0u, entry.same = 0;   // hashed again, written or not
}

#ifdef __vita__
// Whether nothing of these pixels (BGRA) or blocks lets anything through
static bool AllOpaque(DWORD format, const void * data, size_t bytes) {
	const uint32_t * p = (const uint32_t *)data;
	if (format == 0x0C) {   // (the fourth choice of a block whose first colour is not the larger is nothing)
		for (size_t i = 0; i + 1 < bytes / 4; i += 2)
			if ((p[i] & 0xFFFF) <= p[i] >> 16 && p[i + 1] & p[i + 1] >> 1 & 0x55555555) return false;
	} else if (format == 0x0E) {
		for (size_t i = 0; i + 3 < bytes / 4; i += 4) if (p[i] != ~0u || p[i + 1] != ~0u) return false;
	} else if (format == 0x0F) {
		return false;
	} else {
		for (size_t i = 0; i < bytes / 4; i++) if (p[i] >> 24 != 255) return false;
	}
	return true;
}
#endif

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
		// the compressed formats want whole blocks at the top level
		if ((info.width & 3) || (info.height & 3)) return false;
	}
	UINT largest = info.width > info.height ? info.width : info.height;
	if (info.volume && info.depth > largest) largest = info.depth;
	UINT possible = 1;
	while (largest >> possible) possible++;
	if (levels > possible) levels = possible;
	UINT skip = 0;   // the largest levels left out
#ifdef __vita__
	// JSRF_TEXSMALL=1: without the largest level of the world's big textures, three quarters of their memory. (Not as a
	// rule: to the chip's time it makes no difference, measured on the garage's street.)
	static const bool small = getenv("JSRF_TEXSMALL") && atoi(getenv("JSRF_TEXSMALL"));
	if (small && desc.kind == gpu::KIND_2D && !info.linear && levels > 2 && std::min(info.width, info.height) >= 256 && largest >= 512) {
		skip = 1;
		desc.width >>= 1, desc.height >>= 1;
	}
#endif
	desc.levels = levels - skip;
	std::vector<std::vector<uint8_t>> storage;
	std::vector<gpu::SubData> initial;
	storage.reserve(faces * levels);
	UINT bytes = XBitsPerPixel(info.format) / 8;
	for (UINT face = 0; face < faces; face++) {
		for (UINT level = skip; level < levels; level++) {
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
#ifdef __vita__
	entry.solid = desc.kind == gpu::KIND_2D;
	for (UINT level = 0; level < desc.levels && entry.solid; level++)
		entry.solid = AllOpaque(info.format, initial[level].data, initial[level].slicePitch);
#endif
	entry.texture = g_gpu->CreateTexture(desc, initial.data());
	if (!entry.texture) HostLog("texture %ux%u format %02lx failed", info.width, info.height, info.format);
	return entry.texture != nullptr;
}

#ifdef __vita__
// Nothing tells of the writes to memory here: a texture found the same eight times running is hashed one frame in
// 64, and in the others only looked at in 32 places. Each has a frame of its own, by its address, of which all the bits
// count: textures lie at whole pages, and by the lower ones alone they were all hashed in the same frame. (One the device writes itself it says so: HostTextureTouched.)
static uint32_t Sample(const uint8_t * data, size_t bytes) {
	uint32_t h = 0x9E3779B9u, w;
	size_t step = bytes / 32 & ~(size_t)3;
	if (!step) step = 4;
	for (size_t at = 0; at + 4 <= bytes; at += step) memcpy(&w, data + at, 4), h = (h ^ w) * 0x01000193u, h ^= h >> 15;
	return h;
}
#endif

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
#ifdef __vita__
			uint32_t sample = Sample(data, bytes);
			bool sure = entry.texture && entry.same >= 8 && sample == entry.sample && (s_frame + (uint32_t(texture->Data) * 0x9E3779B1u >> 26)) % 64;
			uint64_t hash = sure ? entry.hash : Hash(data, bytes, info.format);
			if (!entry.texture || hash != entry.hash) entry.same = 0;
			else if (!sure && entry.same < 255) entry.same++;
			entry.sample = sample;
#else
			uint64_t hash = Hash(data, bytes, info.format);
#endif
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
				entry.skin = info.cube || info.volume ? -1 : HostSkinPictureOf(data, bytes, info.width, info.height, info.format);
			}
		}
	}
	if (!entry.texture) return false;
	out.texture = entry.texture;
	out.scaleU = info.linear ? 1.0f / info.width : 1.0f;
	out.scaleV = info.linear ? 1.0f / info.height : 1.0f;
	out.dimension = info.cube ? 6 : info.volume ? 3 : 2;
	out.hd = entry.hd;
	out.solid = entry.solid && !entry.hd && entry.skin < 0;
	if (entry.skin >= 0)
		if (gpu::Texture * skin = HostSkinTexture(entry.skin)) out.texture = skin, out.hd = true;
	return true;
}
