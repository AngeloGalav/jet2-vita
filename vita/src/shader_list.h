// The list of the shaders the game draws with, which comes with it (app0:shaders.list), and the picture that is up while
// they are compiled at the first start (Vita::Prepare, gpu_vita.cpp). vita/shaderlist.py makes the list of what a test
// build has recorded (JSRF_RECORDSHADERS).
//
// The list: "JSL1", how many texts and how many pairs there are; each text, its length before it; each pair, the numbers
// of its vertex shader's text and its pixel shader's.
#pragma once
#include <stdint.h>
#include <string.h>

#include <string>
#include <utility>
#include <vector>

namespace shader_list {

struct List {
	std::vector<std::string> texts;
	std::vector<std::pair<uint32_t, uint32_t>> pairs;
	uint64_t sum = 0;   // of the whole file
};

// False, and then list is empty, of what is not a whole list
inline bool Read(const uint8_t * data, size_t bytes, List & list) {
	list = List();
	size_t at = 4;
	auto word = [&](uint32_t & to) {
		if (bytes < 4 || at > bytes - 4) return false;
		memcpy(&to, data + at, 4), at += 4;
		return true;
	};
	uint32_t texts, pairs;
	bool good = bytes >= 12 && !memcmp(data, "JSL1", 4) && word(texts) && word(pairs) && texts <= bytes / 4 && pairs <= bytes / 8;
	for (uint32_t i = 0; good && i < texts; i++) {
		uint32_t length;
		good = word(length) && length <= bytes - at;
		if (good) list.texts.emplace_back((const char *)data + at, length), at += length;
	}
	for (uint32_t i = 0; good && i < pairs; i++) {
		uint32_t vertex, pixel;
		good = word(vertex) && word(pixel) && vertex < texts && pixel < texts;
		if (good) list.pairs.push_back({ vertex, pixel });
	}
	if (!good || at != bytes) { list = List(); return false; }
	list.sum = 14695981039346656037ull;
	for (size_t i = 0; i < bytes; i++) list.sum = (list.sum ^ data[i]) * 1099511628211ull;
	return true;
}

// The picture: 480 by 272, a line of text, a bar and a line under it. There is no font yet, the game's being on the disc
constexpr int WIDE = 480, HIGH = 272;

inline const uint8_t * Letter(char c) {   // seven rows of five
	static const struct { char c; uint8_t rows[7]; } letters[] = {
		{ 'A', { 14, 17, 17, 31, 17, 17, 17 } }, { 'C', { 14, 17, 16, 16, 16, 17, 14 } }, { 'D', { 30, 17, 17, 17, 17, 17, 30 } },
		{ 'E', { 31, 16, 16, 30, 16, 16, 31 } }, { 'F', { 31, 16, 16, 30, 16, 16, 16 } }, { 'G', { 14, 17, 16, 23, 17, 17, 15 } },
		{ 'H', { 17, 17, 17, 31, 17, 17, 17 } }, { 'I', { 14, 4, 4, 4, 4, 4, 14 } }, { 'L', { 16, 16, 16, 16, 16, 16, 31 } },
		{ 'M', { 17, 27, 21, 21, 17, 17, 17 } }, { 'N', { 17, 25, 21, 19, 17, 17, 17 } }, { 'O', { 14, 17, 17, 17, 17, 17, 14 } },
		{ 'P', { 30, 17, 17, 30, 16, 16, 16 } }, { 'R', { 30, 17, 17, 30, 20, 18, 17 } }, { 'S', { 15, 16, 16, 14, 1, 1, 30 } },
		{ 'T', { 31, 4, 4, 4, 4, 4, 4 } }, { 'U', { 17, 17, 17, 17, 17, 17, 14 } }, { 'Y', { 17, 17, 10, 4, 4, 4, 4 } },
		{ '0', { 14, 17, 19, 21, 25, 17, 14 } }, { '1', { 4, 12, 4, 4, 4, 4, 14 } }, { '2', { 14, 17, 1, 2, 4, 8, 31 } },
		{ '3', { 31, 2, 4, 2, 1, 17, 14 } }, { '4', { 2, 6, 10, 18, 31, 2, 2 } }, { '5', { 31, 16, 30, 1, 1, 17, 14 } },
		{ '6', { 6, 8, 16, 30, 17, 17, 14 } }, { '7', { 31, 1, 2, 4, 8, 8, 8 } }, { '8', { 14, 17, 17, 14, 17, 17, 14 } },
		{ '9', { 14, 17, 17, 15, 1, 2, 12 } }, { '/', { 1, 1, 2, 4, 8, 16, 16 } } };
	for (const auto & l : letters) if (l.c == c) return l.rows;
	return nullptr;   // (a space)
}

inline void Paint(std::vector<uint32_t> & picture, uint32_t done, uint32_t all) {
	picture.assign(WIDE * HIGH, 0xFF000000);
	auto box = [&](int x, int y, int wide, int high, uint32_t colour) {
		for (int v = y; v < y + high; v++)
			for (int u = x; u < x + wide; u++)
				if (u >= 0 && u < WIDE && v >= 0 && v < HIGH) picture[size_t(v) * WIDE + u] = colour;
	};
	auto text = [&](const std::string & s, int y, int size, uint32_t colour) {
		int x = (WIDE - (int(s.size()) * 6 - 1) * size) / 2;
		for (char c : s) {
			if (const uint8_t * rows = Letter(c))
				for (int v = 0; v < 7; v++)
					for (int u = 0; u < 5; u++)
						if (rows[v] >> (4 - u) & 1) box(x + u * size, y + v * size, size, size, colour);
			x += 6 * size;
		}
	};
	text("PREPARING SHADERS", 96, 2, 0xFFFFFFFF);
	box(90, 128, 300, 10, 0xFF606060);
	box(91, 129, 298, 8, 0xFF000000);
	box(92, 130, all ? int(296ull * done / all) : 296, 6, 0xFF20C8F0);
	text(std::to_string(done) + " / " + std::to_string(all), 148, 1, 0xFFFFFFFF);
	text("THIS IS DONE ONLY ONCE", 168, 1, 0xFFA0A0A0);
}

}  // namespace shader_list
