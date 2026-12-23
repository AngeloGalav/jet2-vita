// PNG files over libpng (host/png.cpp is SDL's, and SDL is not here): the replacement textures, the dumps, the
// report's picture. Pixels are BGRA, as png.h says.
#include "png.h"

#include <libpng16/png.h>   // (the game's png.h is the one above: this file's libpng is the SDK's)

#include <stdio.h>
#include <string>

namespace {

std::string Narrow(const wchar_t * path) {   // (the Vita's paths are ASCII; the wide ones are the game's own)
	std::string out;
	for (; *path; path++) out += (char)*path;
	return out;
}

void Warn(png_structp, png_const_charp) {}

}

bool HostPngLoad(const wchar_t * path, std::vector<uint32_t> & pixels, UINT & width, UINT & height) {
	FILE * file = fopen(Narrow(path).c_str(), "rb");
	if (!file) return false;
	unsigned char signature[8];
	bool ok = fread(signature, 1, sizeof signature, file) == sizeof signature && !png_sig_cmp(signature, 0, sizeof signature);
	png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, Warn, Warn);
	png_infop info = png ? png_create_info_struct(png) : nullptr;
	pixels.clear();
	width = height = 0;
	if (ok && png && info && !setjmp(png_jmpbuf(png))) {
		png_init_io(png, file);
		png_set_sig_bytes(png, sizeof signature);
		png_read_info(png, info);
		png_set_expand(png);                    // palettes and low depths to full bytes
		png_set_strip_16(png);
		png_set_gray_to_rgb(png);
		png_set_add_alpha(png, 0xFF, PNG_FILLER_AFTER);
		png_set_interlace_handling(png);
		png_read_update_info(png, info);
		if (png_get_color_type(png, info) == PNG_COLOR_TYPE_RGBA) {
			width = png_get_image_width(png, info);
			height = png_get_image_height(png, info);
			std::vector<unsigned char> rows((size_t)width * 4);
			pixels.resize((size_t)width * height);
			for (UINT y = 0; y < height; y++) {
				png_bytep rowp = rows.data();
				png_read_rows(png, &rowp, nullptr, 1);				uint32_t * to = pixels.data() + (size_t)y * width;
				for (UINT x = 0; x < width; x++) {   // RGBA to BGRA
					const unsigned char * p = rows.data() + (size_t)x * 4;
					to[x] = p[2] | (uint32_t)p[1] << 8 | (uint32_t)p[0] << 16 | (uint32_t)p[3] << 24;
				}
			}
		}
	}
	png_destroy_read_struct(png ? &png : nullptr, info ? &info : nullptr, nullptr);
	fclose(file);
	return width && height;
}

bool HostPngSave(const wchar_t * path, const void * pixels, UINT width, UINT height, bool alpha) {
	FILE * file = fopen(Narrow(path).c_str(), "wb");
	if (!file) return false;
	png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, Warn, Warn);
	png_infop info = png ? png_create_info_struct(png) : nullptr;
	bool ok = png && info && !setjmp(png_jmpbuf(png));
	if (ok) {
		png_init_io(png, file);
		png_set_IHDR(png, info, width, height, 8, alpha ? PNG_COLOR_TYPE_RGBA : PNG_COLOR_TYPE_RGB,
		            PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
		png_write_info(png, info);
		const unsigned char * src = (const unsigned char *)pixels;
		const int size = alpha ? 4 : 3;   // (BGRA, or BGR, as host/png.h says)
		std::vector<unsigned char> row((size_t)width * size);
		for (UINT y = 0; y < height; y++) {
			const unsigned char * from = src + (size_t)y * width * size;
			unsigned char * to = row.data();
			for (UINT x = 0; x < width; x++, from += size) {
				*to++ = from[2]; *to++ = from[1]; *to++ = from[0];
				if (alpha) *to++ = from[3];
			}
			png_write_row(png, row.data());
		}
		png_write_end(png, info);
	}
	png_destroy_write_struct(png ? &png : nullptr, info ? &info : nullptr);
	fclose(file);
	return ok;
}
