// The window and the system's messages, on the Vita: there is one screen, 960 by 544, and no keyboard or mouse —
// the pads (pads_vita.cpp) are the game's whole input. vitaGL owns the screen; the game's window calls are answers
// about it, mostly fixed ones.
#include <windows.h>

#include <psp2/apputil.h>
#include <psp2/power.h>
#include <psp2/kernel/sysmem.h>
#include <vitaGL.h>

#include <algorithm>

#include "host.h"
#include "video.h"

struct SDL_Window;
extern SDL_Window * g_window;   // (host/window.cpp: nothing here — vitaGL holds the display, not SDL)

// (plain C++ names, as host/sdlwindow.cpp's are on the other systems)

void HostVitaInit() {
	// (the app util lets the system know us: screenshots, the PS button's menu; the clocks, so the game gets its two
	// cores at full speed)
	SceAppUtilInitParam init = {};
	SceAppUtilBootParam boot = {};
	sceAppUtilInit(&init, &boot);
	scePowerSetArmClockFrequency(444);
	scePowerSetBusClockFrequency(222);
	scePowerSetGpuClockFrequency(222);
	scePowerSetGpuXbarClockFrequency(166);
}

void HostCreateWindow() {
	// The pools: the display's own pictures need 960x544 twice over with its depth; a third of what is free (at
	// least 8 MB, at most 32) becomes vitaGL's texture pool — a texture costs its disc size twice, once in the
	// game's arena and once here — and the rest is left for the arena itself (memory_vita.cpp).
	SceKernelFreeMemorySizeInfo free = { int(sizeof free) };
	sceKernelGetFreeMemorySize(&free);
	int ramPool = std::min(32 << 20, std::max(8 << 20, free.size_user / 3));
	// The game chains many passes and draws in a frame and the command buffers' defaults (VDM 128 KB, vertex 2 MB,
	// fragment 512 KB, USSE 16 KB) do not fit one: an overflow is a data abort inside sceGxm, as sh2-vita found.
	vglSetVDMBufferSize(1 << 20);
	vglSetVertexBufferSize(4 << 20);
	vglSetFragmentBufferSize(1 << 20);
	vglSetUSSEBufferSize(2048 * 1024);
	vglSetupRenderTargetScenesNum(1, 4);   // more scenes per surface, for a frame split between them
	vglInitWithCustomSizes(256 << 10, 960, 544, ramPool, 1 << 20, 1 << 20, 6 << 20, SCE_GXM_MULTISAMPLE_NONE);
	HostLog("vitaGL: %d MB of its texture pool of the %d MB free", ramPool >> 20, free.size_user >> 20);
	g_options.width = 960;
	g_options.height = 544;
	g_options.fullscreen = true;
	glViewport(0, 0, 960, 544);
}

void HostPumpMessages() {}
void HostResizeWindow() {}

void HostMonitorSize(int & width, int & height) { width = 960; height = 544; }
bool HostWindowRoom(int & width, int & height) { width = 960; height = 544; return true; }
bool HostWindowFront() { return true; }
void HostWindowTitle(const char *) {}
void HostErrorBox(const char * text) { HostLog("error: %s", text); }

// no keyboard, no mouse: the keys are never down, and the pointer is always over the one screen there is
bool HostKeyDown(int) { return false; }
bool HostKeyName(int, char *, int) { return false; }
bool HostPointerInWindow() { return true; }
void HostMouseHold(bool) {}

void HostDiscordFrame() {}   // (host/discord.cpp is not built here: no unix sockets on the Vita)
void HostCoverWrite() {}     // (host/cover.cpp is not built here either)
