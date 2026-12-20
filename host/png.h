// PNG files, read and written by SDL on every system (png.cpp): the replacement textures of hd, the textures dumped for
// them, the picture of a report, the launcher's pictures. Pixels are BGRA, not premultiplied.
#pragma once
#include <windows.h>
#include <stdint.h>
#include <vector>

bool HostPngLoad(const wchar_t * path, std::vector<uint32_t> & pixels, UINT & width, UINT & height);
bool HostPngSave(const wchar_t * path, const void * pixels, UINT width, UINT height, bool alpha);   // (no alpha: BGR, three bytes a pixel)
