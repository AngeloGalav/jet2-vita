#include "net.h"
#include "video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <vector>
#include <string>
#include "host.h"
#include "modes.h"
#ifdef _WIN32
#include <dxgi1_6.h>
#include "gpu.h"
#endif

HostOptions g_options;
HWND g_window;
volatile bool g_dumpRequested;

void HostResizeWindow();
void HostMonitorSize(int & width, int & height);

// The window itself is Windows' here, and SDL's on the other systems (host/posix/window.cpp), which has its own
// HostCreateWindow, HostResizeWindow, HostPumpMessages and HostMonitorSize, and tells this file what it asks the
// system for:
#ifndef _WIN32
bool HostWindowRoom(int & width, int & height);                    // the largest picture a window on the desktop holds
#endif

#ifdef _WIN32
// The monitor the game's window is on (the primary one before there is a window).
static RECT MonitorRect() {
	POINT point = { 0, 0 };
	HMONITOR monitor = g_window ? MonitorFromWindow(g_window, MONITOR_DEFAULTTONEAREST)
	                            : MonitorFromPoint(point, MONITOR_DEFAULTTOPRIMARY);
	MONITORINFO info = { sizeof info };
	if (!GetMonitorInfoA(monitor, &info))
		return { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
	return info.rcMonitor;
}

void HostMonitorSize(int & width, int & height) {
	RECT r = MonitorRect();
	width = r.right - r.left;
	height = r.bottom - r.top;
}

// Whether that monitor shows HDR now, and the brightest it shows, in nits (DXGI says it of every monitor, whatever draws).
bool gpu::DisplayHdr(HWND window, float * peak) {
	IDXGIFactory1 * factory = nullptr;
	if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void **)&factory))) return false;
	HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
	bool hdr = false;
	IDXGIAdapter1 * adapter = nullptr;
	for (UINT a = 0; !hdr && factory->EnumAdapters1(a, &adapter) != DXGI_ERROR_NOT_FOUND; a++) {
		IDXGIOutput * output = nullptr;
		for (UINT o = 0; !hdr && adapter->EnumOutputs(o, &output) != DXGI_ERROR_NOT_FOUND; o++) {
			IDXGIOutput6 * output6 = nullptr;
			DXGI_OUTPUT_DESC1 desc;
			if (SUCCEEDED(output->QueryInterface(__uuidof(IDXGIOutput6), (void **)&output6))) {
				if (SUCCEEDED(output6->GetDesc1(&desc)) && desc.Monitor == monitor &&
				    desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020) {
					hdr = true;
					if (peak) *peak = desc.MaxLuminance;
				}
				output6->Release();
			}
			output->Release();
		}
		adapter->Release();
	}
	factory->Release();
	return hdr;
}

// The largest picture a window on the monitor holds: its work area, less a window's frame.
static bool HostWindowRoom(int & width, int & height) {
	POINT point = { 0, 0 };
	HMONITOR monitor = g_window ? MonitorFromWindow(g_window, MONITOR_DEFAULTTONEAREST)
	                            : MonitorFromPoint(point, MONITOR_DEFAULTTOPRIMARY);
	MONITORINFO info = { sizeof info };
	if (!GetMonitorInfoA(monitor, &info)) return false;
	RECT work = info.rcWork;
	RECT frame = { 0, 0, 0, 0 };
	AdjustWindowRect(&frame, WS_OVERLAPPEDWINDOW, FALSE);
	width = work.right - work.left - (frame.right - frame.left);
	height = work.bottom - work.top - (frame.bottom - frame.top);
	return true;
}
#endif

static void FitWindowedResolution() {
	if (g_options.fullscreen) return;
	int maxWidth, maxHeight;
	if (!HostWindowRoom(maxWidth, maxHeight)) return;
	if (maxWidth < 640 || maxHeight < 480) return;
	float scale = 1.0f;
	if (g_options.width > maxWidth) scale = (float)maxWidth / g_options.width;
	if (g_options.height > maxHeight && (float)maxHeight / g_options.height < scale)
		scale = (float)maxHeight / g_options.height;
	if (scale < 1.0f) {
		g_options.width = std::max(640, (int)(g_options.width * scale));
		g_options.height = std::max(480, (int)(g_options.height * scale));
	}
}

extern "C" int HostNetKey(unsigned message, unsigned long long key);   // host/online.cpp: the chat's keys
extern "C" void HostNetCancel(void);   // host/online.cpp: leaves the online world

// Mouse look (Modern, with freelook): how far the mouse has moved since host/input.cpp last took it, in its counts
static volatile LONG s_mouseX, s_mouseY;
bool HostMouseLook() { return g_options.mouseLook && g_options.freeLook; }
void HostMouseTake(long * x, long * y) {
	*x = InterlockedExchange(&s_mouseX, 0);
	*y = InterlockedExchange(&s_mouseY, 0);
}
#ifndef _WIN32
// The mouse moved by so many counts (host/posix/window.cpp)
void HostMouseMoved(int x, int y) {
	InterlockedExchangeAdd(&s_mouseX, x);
	InterlockedExchangeAdd(&s_mouseY, y);
}
#endif

// The background mode, for tests (JSRF_BACKGROUND=1, set by tools/test.py and the other tools that run the game): the
// window opens behind the others and is never made the active one, not even by a click on it, so a test never takes
// the keyboard, the mouse or a pad from the person at the machine, and never hides or holds their pointer. The game
// plays only the test's own presses (JSRF_INPUT and the like).
bool HostBackground() {
	static const bool on = getenv("JSRF_BACKGROUND") && atoi(getenv("JSRF_BACKGROUND"));
	return on;
}
bool HostWindowFront() { return !HostBackground() && GetForegroundWindow() == g_window; }   // (host/posix/window.cpp's on the others)
#ifdef _WIN32

static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
	if ((message == WM_KEYDOWN || message == WM_CHAR) && HostNetKey(message, wparam)) return 0;
	switch (message) {
	case WM_CLOSE:
	case WM_DESTROY:
		HostNetCancel();   // the server is told this player has gone
		HostLogEnded("the window was closed");
		ExitProcess(0);
	case WM_INPUT: {
		// the mouse's own motion (not the pointer's, which stops at the screen's edge), for mouse look
		RAWINPUT raw;
		UINT size = sizeof raw;
		if (GetRawInputData((HRAWINPUT)lparam, RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
		    raw.header.dwType == RIM_TYPEMOUSE && !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
			InterlockedExchangeAdd(&s_mouseX, raw.data.mouse.lLastX);
			InterlockedExchangeAdd(&s_mouseY, raw.data.mouse.lLastY);
		}
		break;
	}
	case WM_MOUSEACTIVATE:
		if (HostBackground()) return MA_NOACTIVATE;
		break;
	case WM_SETCURSOR:
		if ((g_options.fullscreen || HostMouseLook()) && LOWORD(lparam) == HTCLIENT && !HostBackground()) {
			SetCursor(nullptr);
			return TRUE;
		}
		break;
	case WM_SYSKEYDOWN:
		if (wparam == VK_F4) { HostNetCancel(); HostLogEnded("Alt+F4"); ExitProcess(0); }
		// Alt+Enter and F11 switch between the window and fullscreen (Modern; not while the key repeats)
		if (wparam == VK_RETURN && !(lparam & 0x40000000)) HostToggleFullscreen();
		return 0;
	case WM_KEYDOWN:
		if (wparam == VK_F12) g_dumpRequested = true;
		if (wparam == VK_F10) g_burstRequested = true;
		if (wparam == VK_F11 && !(lparam & 0x40000000)) HostToggleFullscreen();
		break;
	}
	return DefWindowProcA(window, message, wparam, lparam);
}
#endif

// jsrf.ini beside the executable, or the file JSRF_INI names (a test's own settings, tools/test.py).
const char * HostIniPath();
static const char * IniPath() { return HostIniPath(); }
const char * HostIniPath() {
	static char path[MAX_PATH];
	if (!path[0]) {
		if (const char * own = getenv("JSRF_INI")) {
			snprintf(path, sizeof path, "%s", own);
		} else {
			GetModuleFileNameA(nullptr, path, MAX_PATH);
			strcpy(strrchr(path, '\\') + 1, "jsrf.ini");
#ifndef _WIN32
			// the path is for fopen, which takes the system's own
			for (char * p = path; *p; p++) if (*p == '\\') *p = '/';
#endif
		}
	}
	return path;
}

// The settings: width, height, fullscreen, logic, freelook, one "name=value" a line (IniPath). Read once, by
// whichever needs it first.
static void ReadOptions() {
	static bool read;
	if (read) return;
	read = true;
	{ void HostLogAddressSpace(const char *); if (getenv("JSRF_TARGETLOG")) HostLogAddressSpace("at start"); }
	FILE * file = fopen(IniPath(), "r");
	char line[512];
	int percent = -1;
	while (file && fgets(line, sizeof line, file)) {
		char * equals = strchr(line, '=');
		if (!equals) continue;
		*equals = 0;
		int value = atoi(equals + 1);
		if (!strcmp(line, "width")) g_options.width = value;
		else if (!strcmp(line, "height")) g_options.height = value;
		else if (!strcmp(line, "fullscreen")) g_options.fullscreen = value != 0;
		else if (!strcmp(line, "logic")) g_options.logic = value == 120 || value == 240 || value == 480 ? value : 60;
		else if (!strcmp(line, "freelook")) g_options.freeLook = value != 0;
		else if (!strcmp(line, "mouselook")) g_options.mouseLook = value != 0;   // (2 was Locked, which is gone)
		else if (!strcmp(line, "mousesens")) g_options.mouseSens = std::clamp(value, 1, 1000);
		else if (!strcmp(line, "camerarecenter")) g_options.cameraRecenter = value != 0;
		else if (!strcmp(line, "bars")) g_options.bars = value != 0;
		else if (!strcmp(line, "xboxdsp")) g_options.xboxDsp = value != 0;
		else if (!strcmp(line, "sticksens")) g_options.stickSens = std::clamp(value, 10, 400);
		else if (!strcmp(line, "stickdead")) g_options.stickDead = std::clamp(value, 0, 60);
		else if (!strcmp(line, "farplane")) g_options.drawDistance = value;
		else if (!strcmp(line, "objectdistance")) g_options.objectDistance = value;
		else if (!strcmp(line, "drawdistance")) percent = value;   // v0.3's: percent of the original, 0 unlimited
		else if (!strcmp(line, "msaa")) g_options.msaa = value;
		else if (!strcmp(line, "renderscale")) g_options.renderScale = value;
		else if (!strcmp(line, "vsync")) g_options.vsync = value != 0;
		else if (!strcmp(line, "speakers") || !strcmp(line, "speakerlist")) {
			char text[sizeof g_options.speakerList];
			snprintf(text, sizeof text, "%s", equals + 1);
			text[strcspn(text, "\r\n")] = 0;
			if (line[8]) memcpy(g_options.speakerList, text, sizeof text);
			else g_options.speakers = std::max(HostSoundOutputOf(text), 0);   // (a word that is none here: auto)
		}
		else if (!strcmp(line, "custommusic")) g_options.customMusic = std::clamp(value, 0, 2);
		else if (!strcmp(line, "musicvolume")) g_options.musicVolume = std::clamp(value, 0, 100);
		else if (!strcmp(line, "effectvolume")) g_options.effectVolume = std::clamp(value, 0, 100);
		else if (!strcmp(line, "musicshuffle")) g_options.musicShuffle = std::clamp(value, 0, 2);
		else if (!strcmp(line, "language")) g_options.language = value;
		else if (!strcmp(line, "nofog")) g_options.noFog = value != 0;
		else if (!strcmp(line, "anisotropy")) g_options.anisotropy = value;
		else if (!strcmp(line, "server") || !strcmp(line, "serverkey") || !strcmp(line, "name")) {
			char * to = line[0] == 'n' ? g_options.name : line[6] ? g_options.serverKey : g_options.server;
			size_t size = line[0] == 'n' ? sizeof g_options.name : line[6] ? sizeof g_options.serverKey : sizeof g_options.server;
			snprintf(to, size, "%s", equals + 1);
			to[strcspn(to, "\r\n")] = 0;
		}
		else if (!strcmp(line, "sync")) g_options.sync = value != 0;
		else if (!strcmp(line, "dlaa")) g_options.dlaa = value != 0;
		else if (!strcmp(line, "hdr")) g_options.hdr = value != 0;
		else if (!strcmp(line, "paperwhite")) g_options.paperWhite = value;
		else if (!strcmp(line, "hdrpeak")) g_options.hdrPeak = value;
		else if (!strcmp(line, "hdruiwhite")) g_options.hdrUiWhite = value;
	}
	if (file) fclose(file);
	net::Options();   // a network session's settings are the session's (host/net.cpp)
	if (percent >= 0 && !net::Session()) {   // v0.3's one distance: the objects' and the far plane's
		g_options.objectDistance = percent ? percent * 5 : 10000;
		g_options.drawDistance = percent ? percent * 50 : 10000;
	}
	if (g_options.width <= 0 || g_options.height <= 0) {   // no size given: the desktop's
#ifdef _WIN32
		g_options.width = GetSystemMetrics(SM_CXSCREEN);
		g_options.height = GetSystemMetrics(SM_CYSCREEN);
#else
		HostMonitorSize(g_options.width, g_options.height);
		if (g_options.width <= 0 || g_options.height <= 0) g_options.width = 640, g_options.height = 480;
#endif
	}
#ifdef __APPLE__
	// a fullscreen picture of the whole of a MacBook's screen, as the desktop's size once was here and one of its
	// modes is, is the size of what a window has of it: nothing is shown in the strip beside the notch
	{
		void HostMonitorPanel(int & width, int & height);
		int pw, ph;
		HostMonitorPanel(pw, ph);
		if (g_options.fullscreen && g_options.width == pw && g_options.height == ph) HostMonitorSize(g_options.width, g_options.height);
	}
#endif
	g_options.drawDistance = std::clamp(g_options.drawDistance, 5000, 10000);
	g_options.objectDistance = std::clamp(g_options.objectDistance, 500, 10000);
	g_options.anisotropy = std::clamp(g_options.anisotropy, 1, 16);
	g_options.msaa = g_options.msaa >= 8 ? 8 : g_options.msaa >= 4 ? 4 : g_options.msaa >= 2 ? 2 : 1;
	g_options.renderScale = std::clamp(g_options.renderScale, 50, 400);
	if (g_options.renderScale > 100) g_options.renderScale -= g_options.renderScale % 100;   // (150 of an older jsrf.ini is 100)
	if (g_options.language > 5) g_options.language = -1;
	g_options.paperWhite = std::clamp(g_options.paperWhite, 50, 500);
	if (g_options.hdrPeak != 0) g_options.hdrPeak = std::clamp(g_options.hdrPeak, 400, 10000);
	if (g_options.hdrUiWhite != 0) g_options.hdrUiWhite = std::clamp(g_options.hdrUiWhite, 80, 500);
	// custom music: its songs are looked for from the start, so they are ready for the first radio song (host/music.cpp)
	void HostCustomMusicStart();
	if (g_options.customMusic) HostCustomMusicStart();
}

// The custom music setting (host/music.cpp): 0 off, 1 mixed, 2 only
extern "C" int HostCustomMusicSetting(void) {
	ReadOptions();
	return g_options.customMusic;
}

#ifndef _WIN32
// For the window's own unit (host/posix/window.cpp)
void HostReadOptions() { ReadOptions(); }
void HostFitWindow() { FitWindowedResolution(); }
#endif

// The object draw distance, for the game's culling: the factor its distances are multiplied by, the units over the
// original's 500 (where the stage's objects are gone), 1 as on the Xbox, up to 20.
extern "C" float HostDrawDistance(void) {
	ReadOptions();
	static bool logged;
	if (!logged) {
		logged = true;
		HostLog("draw distance %d, objects %d, fog %d, anisotropy %d", g_options.drawDistance,
		        g_options.objectDistance, !g_options.noFog, g_options.anisotropy);
	}
	return g_options.objectDistance / 500.0f;
}

// The draw distance, the far plane's factor of the original's 5000: up to 10000, past the two
// drawn points farthest apart in every stage played (8667 units, Stg12) but the skyscraper district (11887, Stg34)
float HostFarScale() {
	ReadOptions();
	return g_options.drawDistance / 5000.0f;
}

// The language chosen in the launcher, else English, which the code Jet2 decompiled (the USA's) always takes:
// 0 Japanese, 1 English, 2 French, 3 German, 4 Spanish, 5 Italian. Italian is a European disc's: with another disc it
// is English.
extern "C" int HostDiscFileExists(const char * name);   // host/files.cpp
extern "C" int HostLanguageChosen(void) {
	ReadOptions();
	static int language = -1;
	if (language < 0) {
		language = g_options.language < 0 ? 1 : g_options.language;
		if (language == 5 && !HostDiscFileExists("D:\\Media\\Mark\\List_ita.bin")) language = 1;
	}
	return language;
}

// The game's language (JSRF/Files/Language.hpp, x64/edits.py). The game has five, Japanese to Spanish. Italian is
// played as its fifth: the game is told Spanish, and everything Spanish that it then reads is Italian's, the files
// (host/files.cpp, ItalianFile), the dialogue of the events and the talks (HostEventDialogue), the missions' texts
// (src/JSRF/Files/WideMission.cpp) and the menus' (src/JSRF/Files/Europe.cpp).
extern "C" int HostLanguage(void) {
	int language = HostLanguageChosen();
	return language > 4 ? 4 : language;
}

// The tick rate of the game's logic, for JSRF/Core/TickRate.cpp.
extern "C" int HostTickRate(void) {
	ReadOptions();
	return g_options.logic;
}

// Whether the right stick turns the camera in play, for JSRF/Event/PlayerCameraModes.cpp.
extern "C" int HostFreeLook(void) {
	ReadOptions();
	return g_options.freeLook;
}

// The camera's other settings for the same file: whether the view is given back, and the right stick's sensitivity and
// dead zone, in percent.
// Whether the scenes have their black bars (src/JSRF/Menu/ScreenBars.cpp's draw, x64/edits.py): the launcher's
// Cutscene Bars.
extern "C" int HostCutsceneBars(void) {
	ReadOptions();
	return g_options.bars;
}
extern "C" int HostCameraRecenter(void) {
	ReadOptions();
	return g_options.cameraRecenter;
}
extern "C" int HostStickSens(void) {
	ReadOptions();
	return g_options.stickSens;
}

#ifdef _WIN32
void HostCreateWindow() {
	SetProcessDPIAware();
	// Windows 11 puts a process whose window is behind others or minimised in its efficiency mode (slow cores, low
	// clocks, a coarse timer): the game's sound and frames fell behind after an Alt+Tab. It is told not to.
	{
		struct { ULONG version, controlMask, stateMask; } throttling = { 1, 5, 0 };   // execution speed and timer resolution: off
		typedef BOOL (WINAPI * SetInfo)(HANDLE, int, void *, DWORD);
		if (auto set = (SetInfo)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SetProcessInformation"))
			set(GetCurrentProcess(), 4 /* ProcessPowerThrottling */, &throttling, sizeof throttling);
	}
	ReadOptions();
	FitWindowedResolution();
	WNDCLASSA wc = {};
	wc.lpfnWndProc = WindowProc;
	wc.hInstance = GetModuleHandleA(nullptr);
	wc.lpszClassName = "jsrf";
	wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wc.hIcon = LoadIconA(wc.hInstance, MAKEINTRESOURCEA(1));   // jet2.rc's
	RegisterClassA(&wc);
	g_window = CreateWindowExA(HostBackground() ? WS_EX_NOACTIVATE | WS_EX_APPWINDOW : 0, "jsrf", "Jet2", WS_OVERLAPPEDWINDOW,
	                           CW_USEDEFAULT, CW_USEDEFAULT, 640, 480, nullptr, nullptr, wc.hInstance, nullptr);
	// the mouse's raw input, whether or not mouse look is on now: the pause screen's settings turn it on
	RAWINPUTDEVICE mouse = { 1, 2, 0, g_window };   // the generic desktop page's mouse
	RegisterRawInputDevices(&mouse, 1, sizeof mouse);
	HostResizeWindow();
	if (HostBackground()) {
		SetWindowPos(g_window, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		ShowWindow(g_window, SW_SHOWNOACTIVATE);
	} else {
		ShowWindow(g_window, SW_SHOW);
	}
}

// The window for the options: in fullscreen a borderless one over the whole monitor (host/device.cpp scales the picture
// into it), else one of the resolution chosen, in the middle of the monitor.
void HostResizeWindow() {
	FitWindowedResolution();
	DWORD style = g_options.fullscreen ? WS_POPUP : WS_OVERLAPPEDWINDOW;
	SetWindowLongPtrA(g_window, GWL_STYLE, style | (IsWindowVisible(g_window) ? WS_VISIBLE : 0));
	RECT monitor = MonitorRect();
	RECT rect = monitor;
	if (!g_options.fullscreen) {
		rect = { 0, 0, g_options.width, g_options.height };
		AdjustWindowRect(&rect, style, FALSE);
		int w = rect.right - rect.left, h = rect.bottom - rect.top;
		rect.left = monitor.left + (monitor.right - monitor.left - w) / 2;
		rect.top = std::max(monitor.top, monitor.top + (monitor.bottom - monitor.top - h) / 2);
		rect.right = rect.left + w;
		rect.bottom = rect.top + h;
	}
	bool top = g_options.fullscreen && !HostBackground();
	SetWindowPos(g_window, top ? HWND_TOP : nullptr, rect.left, rect.top, rect.right - rect.left,
	             rect.bottom - rect.top, SWP_FRAMECHANGED | SWP_NOACTIVATE | (top ? 0 : SWP_NOZORDER));
}
#endif

void HostSaveDisplayOptions() {
	const char * path = IniPath();
	FILE * input = fopen(path, "r");
	char lines[64][128];
	int count = 0;
	if (input) {
		while (count < 64 && fgets(lines[count], sizeof lines[count], input)) count++;
		fclose(input);
	}
	FILE * output = fopen(path, "w");
	if (!output) return;
	bool widthWritten = false, heightWritten = false, fullscreenWritten = false;
	for (int i = 0; i < count; i++) {
		if (!strncmp(lines[i], "width=", 6)) {
			fprintf(output, "width=%d\n", g_options.width);
			widthWritten = true;
		} else if (!strncmp(lines[i], "height=", 7)) {
			fprintf(output, "height=%d\n", g_options.height);
			heightWritten = true;
		} else if (!strncmp(lines[i], "fullscreen=", 11)) {
			fprintf(output, "fullscreen=%d\n", g_options.fullscreen ? 1 : 0);
			fullscreenWritten = true;
		} else {
			fputs(lines[i], output);
		}
	}
	if (!widthWritten) fprintf(output, "width=%d\n", g_options.width);
	if (!heightWritten) fprintf(output, "height=%d\n", g_options.height);
	if (!fullscreenWritten) fprintf(output, "fullscreen=%d\n", g_options.fullscreen ? 1 : 0);
	fclose(output);
}

extern "C" void HostCycleResolution(int direction) {
	// the common resolutions that fit the monitor, and its own (modes.h)
#ifdef _WIN32
	RECT monitor = MonitorRect();
	int desktopWidth = monitor.right - monitor.left, desktopHeight = monitor.bottom - monitor.top;
#else
	int desktopWidth, desktopHeight;
	HostMonitorSize(desktopWidth, desktopHeight);
#endif
	std::vector<std::pair<int, int>> list = modes::List(desktopWidth, desktopHeight);
	int current = 0;
	for (int i = 0; i < (int)list.size(); i++) {
		if (list[i].first == g_options.width && list[i].second == g_options.height) current = i;
	}
	current = (current + (direction < 0 ? (int)list.size() - 1 : 1)) % (int)list.size();
	HostApplyDisplaySettings(list[current].first, list[current].second, g_options.fullscreen);
}

extern "C" void HostToggleFullscreen() {
	HostApplyDisplaySettings(g_options.width, g_options.height, !g_options.fullscreen);
}

extern "C" int HostDisplayWidth() { return g_options.width; }
extern "C" int HostDisplayHeight() { return g_options.height; }
extern "C" int HostIsFullscreen() { return g_options.fullscreen ? 1 : 0; }

// One "key=value" of jsrf.ini set, the other lines kept as they are.
void HostSetIniText(const char * key, const char * value) {
	const char * path = IniPath();
	std::vector<std::string> lines;
	if (FILE * input = fopen(path, "r")) {
		char line[512];
		while (fgets(line, sizeof line, input)) lines.push_back(line);
		fclose(input);
	}
	char wanted[64], written[256];
	snprintf(wanted, sizeof wanted, "%s=", key);
	snprintf(written, sizeof written, "%s=%s\n", key, value);
	bool found = false;
	for (std::string & line : lines) {
		if (!line.compare(0, strlen(wanted), wanted)) line = written, found = true;
	}
	if (!found) {
		if (!lines.empty() && lines.back().back() != '\n') lines.back() += '\n';
		lines.push_back(written);
	}
	if (FILE * output = fopen(path, "w")) {
		for (const std::string & line : lines) fputs(line.c_str(), output);
		fclose(output);
	}
}

static void SetIniValue(const char * key, int value) {
	char text[16];
	snprintf(text, sizeof text, "%d", value);
	HostSetIniText(key, text);
}

// The game's sound settings (0 the music's volume and 1 the effects', percent; 2 the music shuffle), which jsrf.ini
// has beside the save so that the launcher sets them too: -1 where it has none yet, and the save's is the setting.
// The game's own menus set them through here (JSRF/Files/SaveData.cpp).
extern "C" int HostSoundSetting(int which) {
	return which == 0 ? g_options.musicVolume : which == 1 ? g_options.effectVolume : g_options.musicShuffle;
}
extern "C" void HostSoundSettingSet(int which, int value) {
	int & setting = which == 0 ? g_options.musicVolume : which == 1 ? g_options.effectVolume : g_options.musicShuffle;
	value = std::clamp(value, 0, which == 2 ? 2 : 100);
	if (setting == value) return;
	setting = value;
	SetIniValue(which == 0 ? "musicvolume" : which == 1 ? "effectvolume" : "musicshuffle", value);
}

// The graphics settings on the pause screen's settings (src/JSRF/Menu/PauseSettings.cpp), as the launcher offers them:
// 0 update rate, 1 draw distance, 2 object draw distance, 3 unused, 4 fog, 5 anisotropic filtering, 6 anti-aliasing,
// 7 render scale, 8 vsync, 9 HDR, 10 HDR's white; and the Game page's camera: 11 freelook (the right stick's and the
// mouse's), 12 the camera mode (what the mouse turns: Free the camera alone, Locked the skater with it), 13 the
// mouse's sensitivity; 14 the sound's output (what the 3D sounds are placed for: host/sound.cpp's Output); 15 the custom music (Off, Mixed, Only: host/music.cpp); and
// HDR's other settings: 16 the display's peak (0 is what the display says), 17 the HUD's white (0 is the game's),
// 18 the highlights' strength (0 off) and 19 the colours (0 original, 1 vivid); and the camera's 20 recentring (off, the
// view stays where the player left it), 21 the right stick's sensitivity and 22 its dead zone. Each takes effect at once and is written to jsrf.ini.
static const int s_anisotropies[] = { 1, 2, 4, 8, 16 };
static const int s_samples[] = { 1, 2, 4, 8 };
static const int s_scales[] = { 50, 75, 100, 200, 300, 400 };   // (over 100, whole scales alone: between them the picture comes down soft)
static const int s_whites[] = { 80, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300, 350, 400, 450, 500 };
// A step of a value in whole steps of size between low and high: from one off the steps, to the next step that way
static int StepBy(int value, int size, int direction, int low, int high) {
	int at = direction > 0 ? (value / size + 1) * size : ((value + size - 1) / size - 1) * size;
	return std::clamp(at, low, high);
}
float HostHdrPeak();   // host/device.cpp: what the peak is now (the display's when it is Auto), in nits
void HostHdrChanged();   // host/device.cpp: the peak, the white or the highlights changed
void HostHdrPeakChanged();   // the peak, from the settings: its pattern is shown a while
bool HostHdrShown();   // host/device.cpp
void HostRemakeTargets();   // host/device.cpp
void HostSetVSync(bool on);
int HostMaxSamples();
bool HostCanDlaa();
static const int s_draws[] = { 5000, 10000 };
static const int s_objects[] = { 500, 1000, 2500, 5000, 10000 };

template <size_t N> static int Step(const int (&list)[N], int value, int direction) {
	int at = 0;
	for (int i = 0; i < (int)N; i++) if (list[i] <= value) at = i;
	at = std::clamp(at + direction, 0, (int)N - 1);
	return list[at];
}

void HostSetTickRate(int rate);   // host/device.cpp
int HostPendingTickRate();

// The Freelook setting, the one row the settings show for two of jsrf.ini's values: 0 Off (freelook=0: the Xbox's
// camera), 1 On (the right stick and the mouse turn the camera, and the game takes it back when it is left alone), 2 On
// without recentering (it stays where it was put: camerarecenter=0)
static const char * const CAMERA_NAMES[3] = { "Off", "On", "On (No Recentering)" };
static int CameraChoice() {
	if (!g_options.freeLook) return 0;
	return g_options.cameraRecenter ? 1 : 2;
}

extern "C" void HostGraphicsChange(int item, int direction) {
	ReadOptions();
	if (net::Session()) return;
	switch (item) {
	case 0: {
		static const int rates[] = { 60, 120, 240, 480 };
		int rate = Step(rates, g_options.logic, direction);
		HostSetTickRate(rate);
		SetIniValue("logic", rate);
		break;
	}
	case 1:
		g_options.drawDistance = Step(s_draws, g_options.drawDistance, direction);
		SetIniValue("farplane", g_options.drawDistance);
		break;
	case 2:
		g_options.objectDistance = Step(s_objects, g_options.objectDistance, direction);
		SetIniValue("objectdistance", g_options.objectDistance);
		break;
	case 4:
		g_options.noFog = !g_options.noFog;
		SetIniValue("nofog", g_options.noFog);
		break;
	case 5:
		g_options.anisotropy = Step(s_anisotropies, g_options.anisotropy, direction);
		SetIniValue("anisotropy", g_options.anisotropy);
		break;
	case 6:
		// Off, the MSAA the card has, then DLAA where the card has it
		if (g_options.dlaa && HostCanDlaa()) {
			if (direction < 0) g_options.dlaa = false, g_options.msaa = HostMaxSamples();
		} else {
			int most = HostMaxSamples();
			g_options.dlaa = direction > 0 && g_options.msaa >= most && HostCanDlaa();
			if (!g_options.dlaa) g_options.msaa = std::min(Step(s_samples, g_options.msaa, direction), most);
		}
		SetIniValue("msaa", g_options.msaa);
		SetIniValue("dlaa", g_options.dlaa);
		HostRemakeTargets();
		break;
	case 7:
		g_options.renderScale = Step(s_scales, g_options.renderScale, direction);
		SetIniValue("renderscale", g_options.renderScale);
		HostRemakeTargets();
		break;
	case 8:
		g_options.vsync = !g_options.vsync;
		SetIniValue("vsync", g_options.vsync);
		HostSetVSync(g_options.vsync);
		break;
	case 9:
		g_options.hdr = !g_options.hdr;
		SetIniValue("hdr", g_options.hdr);
		HostRemakeTargets();
		break;
	case 10:
		g_options.paperWhite = StepBy(g_options.paperWhite, 10, direction, 50, 500);   // HDR Brightness, by 10 nits
		SetIniValue("paperwhite", g_options.paperWhite);
		HostHdrChanged();
		break;
	case 11: {   // freelook: jsrf.ini's freelook and camerarecenter together (CameraChoice)
		int camera = (CameraChoice() + direction + 3) % 3;
		g_options.freeLook = camera != 0;
		g_options.cameraRecenter = camera != 2;
		SetIniValue("freelook", g_options.freeLook);
		SetIniValue("camerarecenter", g_options.cameraRecenter);
		break;
	}
	case 13:
		if (!g_options.freeLook) break;
		g_options.mouseSens = std::clamp(g_options.mouseSens + direction, 1, 1000);   // any percent; held, it repeats
		SetIniValue("mousesens", g_options.mouseSens);
		break;
	case 21:
		if (!g_options.freeLook) break;
		g_options.stickSens = std::clamp(g_options.stickSens + direction * 5, 10, 400);
		SetIniValue("sticksens", g_options.stickSens);
		break;
	case 22:   // both sticks', so with free look off too
		g_options.stickDead = std::clamp(g_options.stickDead + direction, 0, 60);
		SetIniValue("stickdead", g_options.stickDead);
		break;
	case 14: {   // the sound's output: those there are here, then the player's own speakers where jsrf.ini lists them
		int count = HostSoundOutputs() + (g_options.speakerList[0] != 0);
		int at = std::min(g_options.speakers, HostSoundOutputs());
		at = (at + direction + count) % count;
		g_options.speakers = at < HostSoundOutputs() ? at : HostSoundOutputOwn();
		HostSetIniText("speakers", HostSoundOutputWord(g_options.speakers));
		HostSoundOutputChanged();
		break;
	}
	case 15:
		g_options.customMusic = (g_options.customMusic + direction + 3) % 3;
		SetIniValue("custommusic", g_options.customMusic);
		break;
	case 16:
		// HDR Peak: Auto (0), then 400 to 10000 nits by 100
		if (g_options.hdrPeak == 0) g_options.hdrPeak = direction > 0 ? 400 : 0;
		else if (g_options.hdrPeak <= 400 && direction < 0) g_options.hdrPeak = 0;
		else g_options.hdrPeak = StepBy(g_options.hdrPeak, 100, direction, 400, 10000);
		SetIniValue("hdrpeak", g_options.hdrPeak);
		HostHdrChanged();
		HostHdrPeakChanged();
		break;
	case 17: {   // the HUD's white: the game's, or the list's values
		int at = g_options.hdrUiWhite == 0 ? -1 : (int)(std::lower_bound(s_whites, s_whites + 16, g_options.hdrUiWhite) - s_whites);
		at = std::clamp(at + direction, -1, 15);
		g_options.hdrUiWhite = at < 0 ? 0 : s_whites[at];
		SetIniValue("hdruiwhite", g_options.hdrUiWhite);
		HostHdrChanged();
		break;
	}
	}
}

// Whether a setting is left out of the list now: HDR's settings with HDR off, and its peak while nothing is brighter
// than the game's white (hdrHighlights 0)
extern "C" int HostGraphicsHidden(int item) {
	ReadOptions();
	if (item == 16 && !g_options.hdrHighlights) return 1;
	return (item == 10 || item == 16 || item == 17) && !g_options.hdr;
}

// Whether a setting can't be changed now, and is drawn faint: the mouse's and the right stick's sensitivity with
// freelook off
extern "C" int HostGraphicsLocked(int item) {
	ReadOptions();
	return (item == 13 || item == 21) && !g_options.freeLook;
}

extern "C" void HostGraphicsText(int item, char * text, int size) {
	ReadOptions();
	switch (item) {
	case 0: snprintf(text, size, "%d Hz", HostPendingTickRate()); break;
	case 1: snprintf(text, size, g_options.drawDistance == 5000 ? "%d (original)" : "%d", g_options.drawDistance); break;
	case 2: snprintf(text, size, g_options.objectDistance == 500 ? "%d (original)" : "%d", g_options.objectDistance); break;
	case 4: snprintf(text, size, g_options.noFog ? "Off" : "On"); break;
	case 5: snprintf(text, size, g_options.anisotropy > 1 ? "%dx" : "Off", g_options.anisotropy); break;
	case 6:
#ifdef __APPLE__
		if (g_options.dlaa && HostCanDlaa()) snprintf(text, size, "MetalFX");   // its temporal anti-aliasing (gpu_metal.mm)
#else
		if (g_options.dlaa && HostCanDlaa()) snprintf(text, size, "DLAA");
#endif
		else snprintf(text, size, g_options.msaa > 1 ? "%dx MSAA" : "Off", g_options.msaa);
		break;
	case 7: snprintf(text, size, g_options.renderScale != 100 ? "%d%%" : "%d%% (native)", g_options.renderScale); break;
	case 8: snprintf(text, size, g_options.vsync ? "On" : "Off"); break;
	case 9: snprintf(text, size, !g_options.hdr ? "Off" : HostHdrShown() ? "On" : "On (the display's HDR is off)"); break;
	case 10: snprintf(text, size, "%d nits", g_options.paperWhite); break;
	case 11: {
		snprintf(text, size, "%s", CAMERA_NAMES[CameraChoice()]);
		break;
	}
	case 13: snprintf(text, size, "%d%%", g_options.mouseSens); break;
	case 21: snprintf(text, size, "%d%%", g_options.stickSens); break;
	case 22: snprintf(text, size, "%d%%", g_options.stickDead); break;
	case 14: HostSoundOutputText(text, size); break;
	case 15: snprintf(text, size, g_options.customMusic == 2 ? "Only" : g_options.customMusic == 1 ? "Mixed" : "Off"); break;
	case 16:
		if (g_options.hdrPeak) snprintf(text, size, "%d nits", g_options.hdrPeak);
		else snprintf(text, size, "Auto (%.0f nits)", HostHdrPeak());
		break;
	case 17:
		if (g_options.hdrUiWhite) snprintf(text, size, "%d nits", g_options.hdrUiWhite);
		else snprintf(text, size, "Same as white");
		break;
	default: text[0] = 0;
	}
}

#ifdef _WIN32
void HostPumpMessages() {
	MSG message;
	while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
		TranslateMessage(&message);
		DispatchMessageA(&message);
	}
}
#endif
