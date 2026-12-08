// The icon is the game's own title image, the 128x128 DXT1 picture in default.xbe's $$XTIMAGE section that the Xbox
// dashboard shows beside the game's saves. A release carries nothing of the game: the picture comes from the player's
// unpacked disc, and the launcher's window and the game's each make their icon of it as they start
// (launcher/launcher.cpp, GiveIcons; host/window.cpp). It is never written into an executable.
#pragma once
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

static std::vector<BYTE> s_title;   // the title image, 3 bytes a pixel
static int s_titleSide;

// Reads it from the game's executable (default.xbe); false if it has none.
static bool ReadTitleImage(const std::wstring & path) {
	std::vector<BYTE> d;
	if (FILE * f = _wfopen(path.c_str(), L"rb")) {
		BYTE buffer[65536];
		size_t n;
		while ((n = fread(buffer, 1, sizeof buffer, f))) d.insert(d.end(), buffer, buffer + n);
		fclose(f);
	}
	auto u32 = [&](size_t at) { DWORD v = 0; if (at + 4 <= d.size()) memcpy(&v, &d[at], 4); return v; };
	if (u32(0) != 0x48454258) return false;   // XBEH
	DWORD base = u32(0x104), count = u32(0x11C), headers = u32(0x120) - base;
	for (DWORD i = 0; i < count && i < 64; i++) {
		size_t h = headers + i * 0x38, raw = u32(h + 12), size = u32(h + 16), name = u32(h + 20) - base;
		if (name + 10 > d.size() || memcmp(&d[name], "$$XTIMAGE", 10) || raw + size > d.size()) continue;
		// an XPR0 with one texture: its format word has the format (0x0C, DXT1) and the sizes' logarithms
		DWORD header = u32(raw + 8), format = u32(raw + 24);
		int side = 1 << ((format >> 20) & 15);
		if (u32(raw) != 0x30525058 || ((format >> 8) & 0xFF) != 0x0C || ((format >> 24) & 15) != ((format >> 20) & 15)
		    || side < 16 || header + side * side / 2 > size) return false;
		s_title.assign(side * side * 3, 255);
		s_titleSide = side;
		const BYTE * block = &d[raw + header];
		for (int by = 0; by < side; by += 4) {
			for (int bx = 0; bx < side; bx += 4, block += 8) {
				WORD c0 = block[0] | block[1] << 8, c1 = block[2] | block[3] << 8;
				int c[4][3];
				for (int k = 0; k < 3; k++) {
					static const int shift[3] = { 11, 5, 0 }, bits[3] = { 5, 6, 5 };
					int a = (c0 >> shift[k] & ((1 << bits[k]) - 1)) * 255 / ((1 << bits[k]) - 1);
					int b = (c1 >> shift[k] & ((1 << bits[k]) - 1)) * 255 / ((1 << bits[k]) - 1);
					c[0][k] = a, c[1][k] = b;
					c[2][k] = c0 > c1 ? (2 * a + b) / 3 : (a + b) / 2;
					c[3][k] = c0 > c1 ? (a + 2 * b) / 3 : 0;
				}
				for (int p = 0; p < 16; p++)
					for (int k = 0; k < 3; k++)
						s_title[((by + p / 4) * side + bx + p % 4) * 3 + k] = (BYTE)c[block[4 + p / 4] >> (p % 4 * 2) & 3][k];
			}
		}
		return true;
	}
	return false;
}

// The icon at one size, as an icon resource holds it (a 32-bit DIB, bottom up, with its empty mask): the logo on its
// white ground, cut square around what is drawn, the corners rounded. At 32 pixels and below the letters under the
// mascot are mush: the mascot alone, to the first empty row under it, the tips of its spikes cut.
static std::vector<BYTE> IconImage(int size) {
	int side = s_titleSide, bottom = side;
	auto texel = [&](int x, int y, int k) { return x < 0 || y < 0 || x >= side || y >= bottom ? 255 : (int)s_title[(y * side + x) * 3 + k]; };
	auto inked = [&](int y) {
		for (int x = 0; x < side; x++) if (texel(x, y, 1) < 215) return true;
		return false;
	};
	bool mascot = size <= 32;
	int top = 0;
	while (top < side - 1 && !inked(top)) top++;
	if (mascot) {
		int y = top;
		while (y < side && inked(y)) y++;
		bottom = y;
	}
	else while (bottom > top + 1 && !inked(bottom - 1)) bottom--;
	int left = side, right = 0;
	for (int y = top; y < bottom; y++)
		for (int x = 0; x < side; x++)
			if (texel(x, y, 1) < 215) left = (std::min)(left, x), right = (std::max)(right, x + 1);
	float span = (std::max)(right - left, bottom - top) * (mascot ? 0.86f : 1.08f);
	float x0 = (left + right - span) / 2, y0 = (top + bottom - span) / 2, radius = size * 0.16f;

	std::vector<BYTE> dib(40 + size * size * 4 + (size + 31) / 32 * 4 * size);
	BITMAPINFOHEADER header = { 40, size, size * 2, 1, 32 };
	memcpy(dib.data(), &header, 40);
	const int N = 8;   // samples a pixel, each way
	for (int y = 0; y < size; y++) {
		for (int x = 0; x < size; x++) {
			float sum[3] = {};
			int inside = 0;
			for (int j = 0; j < N; j++) {
				for (int i = 0; i < N; i++) {
					float px = x + (i + 0.5f) / N, py = y + (j + 0.5f) / N;
					// in the rounded square: within the radius of the nearest corner's centre
					float cx = (std::max)(radius - px, px - (size - radius)), cy = (std::max)(radius - py, py - (size - radius));
					if (cx > 0 && cy > 0 && cx * cx + cy * cy > radius * radius) continue;
					inside++;
					float sx = x0 + px * span / size - 0.5f, sy = y0 + py * span / size - 0.5f;
					int ix = (int)floorf(sx), iy = (int)floorf(sy);
					float fx = sx - ix, fy = sy - iy;
					for (int k = 0; k < 3; k++)
						sum[k] += (texel(ix, iy, k) * (1 - fx) + texel(ix + 1, iy, k) * fx) * (1 - fy)
						        + (texel(ix, iy + 1, k) * (1 - fx) + texel(ix + 1, iy + 1, k) * fx) * fy;
				}
			}
			BYTE * out = &dib[40 + ((size - 1 - y) * size + x) * 4];
			for (int k = 0; k < 3; k++) out[2 - k] = inside ? (BYTE)(sum[k] / inside + 0.5f) : 0;
			out[3] = (BYTE)(inside * 255 / (N * N));
		}
	}
	return dib;
}

#ifdef _WIN32
// The icon at one size as a window takes it, or null
static HICON TitleIcon(int size) {
	std::vector<BYTE> image = IconImage(size);
	return CreateIconFromResourceEx(image.data(), (DWORD)image.size(), TRUE, 0x00030000, size, size, 0);
}
#endif
