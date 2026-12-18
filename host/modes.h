// modes.h: the resolutions the game offers, in the launcher and in the pause screen's settings.
//
// Not the display's own modes: a system lists what its driver happens to (a Mac the scaled desktops it draws larger
// than the screen, 4112 x 2658 of a 3456 x 2234 one), and none of it matters, as the game draws at any size and the
// window shows it whole. The common sizes of the common shapes, 4:3, 3:2, 16:10, 16:9, 21:9 and 32:9, as far as they
// fit the desktop, and the desktop's own size, whatever it is.
#pragma once
#include <algorithm>
#include <utility>
#include <vector>

namespace modes {

inline const struct Shape { const char * name; double ratio; std::vector<std::pair<int, int>> sizes; } SHAPES[] = {
	{ "4:3", 4.0 / 3, { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 960 }, { 1600, 1200 }, { 1920, 1440 }, { 2048, 1536 } } },
	{ "3:2", 3.0 / 2, { { 1440, 960 }, { 1920, 1280 }, { 2160, 1440 }, { 2256, 1504 }, { 2880, 1920 }, { 3000, 2000 } } },
	{ "16:10", 16.0 / 10, { { 1280, 800 }, { 1440, 900 }, { 1680, 1050 }, { 1920, 1200 }, { 2560, 1600 }, { 2880, 1800 }, { 3840, 2400 } } },
	{ "16:9", 16.0 / 9, { { 1280, 720 }, { 1366, 768 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 }, { 3200, 1800 }, { 3840, 2160 }, { 5120, 2880 }, { 7680, 4320 } } },
	{ "21:9", 21.0 / 9, { { 2560, 1080 }, { 3440, 1440 }, { 3840, 1600 }, { 5120, 2160 } } },
	{ "32:9", 32.0 / 9, { { 3840, 1080 }, { 5120, 1440 }, { 7680, 2160 } } },
};

// The list for a desktop of that size, smallest first: every common size that fits it, and its own
inline std::vector<std::pair<int, int>> List(int desktopWidth, int desktopHeight) {
	std::vector<std::pair<int, int>> list;
	for (const Shape & shape : SHAPES)
		for (const auto & size : shape.sizes)
			if (size.first <= desktopWidth && size.second <= desktopHeight) list.push_back(size);
	if (desktopWidth > 0 && desktopHeight > 0) list.push_back({ desktopWidth, desktopHeight });
	list.push_back({ 640, 480 });   // the Xbox's
	std::sort(list.begin(), list.end());
	list.erase(std::unique(list.begin(), list.end()), list.end());
	return list;
}

// A size's shape, "16:9", or null: what are called 21:9 are 2.37 to 2.4 to 1, and 1366 x 768 is 16:9
inline const char * ShapeOf(int width, int height) {
	if (width <= 0 || height <= 0) return nullptr;
	double ratio = (double)width / height;
	for (const Shape & shape : SHAPES)
		if (ratio > shape.ratio * 0.975 && ratio < shape.ratio * 1.035) return shape.name;
	return nullptr;
}

}
