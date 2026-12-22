// The window and the system's messages, on the Vita: there is one screen, 960 by 544, and no keyboard or mouse —
// the pads (pads_vita.cpp) are the game's whole input. vitaGL owns the screen; the game's window calls are answers
// about it, mostly fixed ones.
#include <windows.h>

#include <psp2/apputil.h>
#include <psp2/power.h>
#include <vitaGL.h>

#include "host.h"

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
	scePowerSetBusClockFrequency(444);
	scePowerSetGpuClockFrequency(222);
	scePowerSetGpuXbarClockFrequency(111);
}

void HostCreateWindow() {
	vglInit(800);   // (960x544, the Vita's own screen)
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
