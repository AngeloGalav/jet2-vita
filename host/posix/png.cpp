// PNG files through SDL, for the units that read and write them through the Windows Imaging Component on Windows:
// the replacement textures of hd, the textures dumped for them, the picture of a report.
#include <windows.h>
#include <stdlib.h>
#include <SDL3/SDL.h>

bool HostPngLoad(const wchar_t * path, uint32_t ** bgra, UINT * width, UINT * height) {
	SDL_Surface * loaded = SDL_LoadPNG(HostNativePath(path).c_str());
	if (!loaded) return false;
	// BGRA in memory is SDL's ARGB8888 on a little-endian machine
	SDL_Surface * surface = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ARGB8888);
	SDL_DestroySurface(loaded);
	if (!surface) return false;
	*width = (UINT)surface->w;
	*height = (UINT)surface->h;
	*bgra = (uint32_t *)malloc((size_t)surface->w * surface->h * 4);
	for (int y = 0; *bgra && y < surface->h; y++)
		memcpy(*bgra + (size_t)y * surface->w, (const char *)surface->pixels + (size_t)y * surface->pitch, (size_t)surface->w * 4);
	SDL_DestroySurface(surface);
	return *bgra != nullptr;
}

bool HostPngSave(const wchar_t * path, const void * pixels, UINT width, UINT height, bool alpha) {
	SDL_Surface * surface = SDL_CreateSurfaceFrom((int)width, (int)height, alpha ? SDL_PIXELFORMAT_ARGB8888 : SDL_PIXELFORMAT_BGR24,
	                                              (void *)pixels, (int)width * (alpha ? 4 : 3));
	if (!surface) return false;
	bool saved = SDL_SavePNG(surface, HostNativePath(path).c_str());
	SDL_DestroySurface(surface);
	return saved;
}
