// PNG files by SDL (png.h).
#include <windows.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "native.h"
#include "png.h"

bool HostPngLoad(const wchar_t * path, std::vector<uint32_t> & pixels, UINT & width, UINT & height) {
	SDL_Surface * loaded = SDL_LoadPNG(HostNativePath(path).c_str());
	if (!loaded) return false;
	// BGRA in memory is SDL's ARGB8888 on a little-endian machine
	SDL_Surface * surface = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ARGB8888);
	SDL_DestroySurface(loaded);
	if (!surface) return false;
	width = (UINT)surface->w;
	height = (UINT)surface->h;
	pixels.resize((size_t)width * height);
	for (UINT y = 0; y < height; y++)
		memcpy(pixels.data() + (size_t)y * width, (const char *)surface->pixels + (size_t)y * surface->pitch, (size_t)width * 4);
	SDL_DestroySurface(surface);
	return true;
}

bool HostPngSave(const wchar_t * path, const void * pixels, UINT width, UINT height, bool alpha) {
	SDL_Surface * surface = SDL_CreateSurfaceFrom((int)width, (int)height, alpha ? SDL_PIXELFORMAT_ARGB8888 : SDL_PIXELFORMAT_BGR24,
	                                              (void *)pixels, (int)width * (alpha ? 4 : 3));
	if (!surface) return false;
	bool saved = SDL_SavePNG(surface, HostNativePath(path).c_str());
	SDL_DestroySurface(surface);
	return saved;
}
