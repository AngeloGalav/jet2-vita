#pragma once
// Character textures, shared by the launcher (exports them to mods/skins) and the game (host/skins.cpp).
// Textures are in section 8 of Media/Player/<File>.dat (see ParsePlayerDat): a 32-byte header, then the mip levels.
// Header flags: 0x100 = compressed, low 4 bits 5 = DXT1, 6 = DXT3.
#include <stdint.h>
#include <string.h>
#include <vector>

namespace skin {

const int CHARACTERS = 24, MOST = 4;   // MOST: textures per character we handle
// File names (g_pczPlayerFileNameMap) and display names
static const char * const FILE_NAME[CHARACTERS] = {
	"Beat", "Corn", "Gum", "Combo", "Bis", "Soda", "Yoyo", "YoyoB", "Galam", "Sugar", "Cube", "LShocker", "PJam", "NTank",
	"Immortal", "HellMets", "Rapid99", "Pots", "Gouji", "TypeA", "Clutch", "Jazz", "TypeB", "ZeroBeat" };
static const char * const NAME[CHARACTERS] = {
	"Beat", "Corn", "Gum", "Combo", "Rhyth", "Soda", "Yoyo", "NT-3000", "Garam", "Boogie", "Cube", "Love Shockers",
	"Poison Jam", "Noise Tank", "Immortals", "Doom Riders", "Rapid 99", "Pots", "Gouji", "Roboy", "Clutch", "Jazz",
	"A.KU.MU", "Zero Beat" };

// A texture in the file: offset and size of the top level, width, Xbox format (0x0C DXT1, 0x0E DXT3)
struct Picture { size_t at, bytes; unsigned width, format; };

inline uint32_t U32(const uint8_t * p) { uint32_t v; memcpy(&v, p, 4); return v; }

// A section's entries: offset and size of each
inline bool Section(const uint8_t * dat, size_t size, size_t at, std::vector<std::pair<size_t, size_t>> & entries) {
	if (at + 32 > size) return false;
	uint32_t count = U32(dat + at + 4);
	size_t entry = at + 16;
	for (uint32_t i = 0; i < count && i < 64; i++) {
		if (entry + 16 > size) return false;
		size_t offset = at + U32(dat + entry), length = U32(dat + entry + 8);
		if (offset > size || length > size - offset) return false;
		entries.push_back({ offset, length });
		entry = at + U32(dat + entry + 4);
	}
	return true;
}

// Size of the model section, to tell a repaint from a new model
inline size_t ModelBytes(const uint8_t * dat, size_t size) {
	std::vector<std::pair<size_t, size_t>> root;
	return Section(dat, size, 0, root) && root.size() > 1 ? root[1].second : 0;
}

// The textures of a character .dat
inline std::vector<Picture> Pictures(const uint8_t * dat, size_t size) {
	std::vector<Picture> found;
	auto section = [&](size_t at, std::vector<std::pair<size_t, size_t>> & entries) { return Section(dat, size, at, entries); };
	std::vector<std::pair<size_t, size_t>> root, textures;
	if (!section(0, root) || root.size() < 9 || !root[8].second || !section(root[8].first, textures)) return found;
	for (auto & t : textures) {
		if (t.second < 32 || found.size() >= (size_t)MOST) continue;
		unsigned width = U32(dat + t.first + 0x14) & 0xFFFF, flags = U32(dat + t.first + 0x18);
		if (!(flags & 0x100) || width < 4 || width > 4096 || (width & (width - 1))) continue;
		unsigned format = (flags & 0xF) == 5 ? 0x0C : (flags & 0xF) == 6 ? 0x0E : 0;
		size_t bytes = (size_t)width * width / (format == 0x0C ? 2 : 1);
		if (!format || t.second - 32 < bytes) continue;
		found.push_back({ t.first + 32, bytes, width, format });
	}
	return found;
}

inline uint32_t Argb(uint32_t a, uint32_t r, uint32_t g, uint32_t b) { return a << 24 | r << 16 | g << 8 | b; }

// One 4x4 DXT1/3/5 block to BGRA
inline void DecodeBlock(unsigned format, const uint8_t * block, uint32_t out[16]) {
	auto e5 = [](uint32_t v) { return v << 3 | v >> 2; };
	auto e6 = [](uint32_t v) { return v << 2 | v >> 4; };
	const uint8_t * colour = format == 0x0C ? block : block + 8;
	uint16_t c0 = colour[0] | colour[1] << 8, c1 = colour[2] | colour[3] << 8;
	uint32_t r[4], g[4], b[4], a[4] = { 255, 255, 255, 255 };
	r[0] = e5(c0 >> 11), g[0] = e6(c0 >> 5 & 63), b[0] = e5(c0 & 31);
	r[1] = e5(c1 >> 11), g[1] = e6(c1 >> 5 & 63), b[1] = e5(c1 & 31);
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
		for (int i = 0; i < 16; i++) alpha[i] = (uint8_t)((block[i / 2] >> (i & 1) * 4 & 15) * 17);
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

// Top level of a square DXT texture to BGRA
inline std::vector<uint32_t> Decode(const uint8_t * data, unsigned width, unsigned format) {
	std::vector<uint32_t> pixels((size_t)width * width);
	size_t blockBytes = format == 0x0C ? 8 : 16;
	for (unsigned by = 0; by < width / 4; by++)
		for (unsigned bx = 0; bx < width / 4; bx++) {
			uint32_t block[16];
			DecodeBlock(format, data + ((size_t)by * (width / 4) + bx) * blockBytes, block);
			for (int i = 0; i < 16; i++) pixels[(size_t)(by * 4 + i / 4) * width + bx * 4 + i % 4] = block[i];
		}
	return pixels;
}

// Character index for a file name like Beat.dat, or -1
inline int OfFile(const char * name) {
	for (int c = 0; c < CHARACTERS; c++) {
		size_t n = strlen(FILE_NAME[c]);
		bool same = true;
		for (size_t i = 0; i < n && same; i++) same = (name[i] | 0x20) == (FILE_NAME[c][i] | 0x20);
		if (same && name[n] == '.') return c;
	}
	return -1;
}

}   // namespace skin
