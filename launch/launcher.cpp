// launcher.exe: the game's settings in a window that looks like the game's own Settings screen (pages of them), written to
// jsrf.ini, and Play, which starts Jet2.exe (the game) beside it, at the title or straight in
// a stage (JSRF_START, see host/start.cpp). The first time, it unpacks the player's disc image into the game folder
// beside it, which host/files.cpp reads as the disc. From its start it encodes, in the background, the songs of
// mods/music the cache does not have yet (host/musiccache.h), the Play button filling as it goes; Play pressed before
// they are done starts the game when they are. The game itself encodes nothing: it plays what is encoded.
// On macOS and Linux the same launcher is SDL's window (the part under !_WIN32 below) over host/posix's windows.h, as
// the game's host is: the disc, the settings, the pages and the drawing are the same code.
#define NOMINMAX
#include <winsock2.h>   // (before windows.h, which would bring the older one: host/vault.h's, for the Link page)
#include <ws2tcpip.h>
#include <windows.h>
#ifdef _WIN32
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "../host/pads.h"
#include "../host/modes.h"
#define MUSICCACHE_ENCODER
#include "../host/musiccache.h"
#include <thread>
#include <atomic>
#ifndef __ANDROID__
#include "apk.h"
#endif
#include <bcrypt.h>
#include "../host/vault.h"
namespace fs = std::filesystem;
// The world's server and the public half of its key, as the game has them (host/online.cpp): build.py's, from
// .local/online.txt. jsrf.ini's server= and serverkey= name another.
#ifndef MOTHER_SERVER
#define MOTHER_SERVER ""
#define MOTHER_KEY ""
#endif

#ifdef _WIN32
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' " \
                        "processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "ws2_32.lib")
#include <wininet.h>

#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")
#else
#include "../host/posix/sdlkeys.h"
#include "../host/icon.h"
#include <spawn.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifdef __APPLE__
#include <dlfcn.h>
#include <sys/xattr.h>
#include <CoreFoundation/CoreFoundation.h>
#endif
#ifdef __ANDROID__
#include <android/log.h>
#include <jni.h>
#endif
extern char ** environ;

// What the launcher asks of Windows' user interface, done by SDL. The window is s_sdl; HWND is only ever it.
static SDL_Window * s_sdl;
static bool s_closed;    // DestroyWindow: the loop ends
enum { WM_CLOSE = 0x0010, WM_APP = 0x8000, MB_ICONERROR = 0x10, MB_ICONWARNING = 0x30, MB_ICONINFORMATION = 0x40, SM_CXSCREEN = 0, SM_CYSCREEN = 1 };
static Uint32 s_posted;  // SDL's event type of a message posted to the window (PostMessageW)
static std::string Narrow(const std::wstring & text) { return HostNativePath(text.c_str()); }   // (UTF-8, whatever the path)
static std::string Utf8(const std::wstring & text) {
	std::string out;
	for (wchar_t c : text) {
		unsigned u = (unsigned)c;
		if (u < 0x80) out += (char)u;
		else if (u < 0x800) out += (char)(0xC0 | u >> 6), out += (char)(0x80 | (u & 63));
		else if (u < 0x10000) out += (char)(0xE0 | u >> 12), out += (char)(0x80 | (u >> 6 & 63)), out += (char)(0x80 | (u & 63));
		else out += (char)(0xF0 | u >> 18), out += (char)(0x80 | (u >> 12 & 63)), out += (char)(0x80 | (u >> 6 & 63)), out += (char)(0x80 | (u & 63));
	}
	return out;
}
static std::wstring Wide(const char * text) {
	std::wstring out;
	for (const unsigned char * s = (const unsigned char *)text; *s;) {
		unsigned c = *s++, more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
		c &= more == 3 ? 7 : more == 2 ? 15 : more == 1 ? 31 : 127;
		for (; more && (*s & 0xC0) == 0x80; more--) c = c << 6 | (*s++ & 63);
		out += (wchar_t)c;
	}
	return out;
}
static int MessageBoxW(HWND, const wchar_t * text, const wchar_t * title, unsigned flags) {
	SDL_ShowSimpleMessageBox((flags & 0xF0) == MB_ICONERROR ? SDL_MESSAGEBOX_ERROR : (flags & 0xF0) == MB_ICONWARNING ? SDL_MESSAGEBOX_WARNING
	                         : SDL_MESSAGEBOX_INFORMATION, Utf8(title).c_str(), Utf8(text).c_str(), s_sdl);
	return 1;
}
static void SetWindowTextW(HWND, const wchar_t * text) { if (s_sdl) SDL_SetWindowTitle(s_sdl, Utf8(text).c_str()); }
static void DestroyWindow(HWND) { s_closed = true; }
static bool IsWindow(HWND) { return !s_closed; }
static void PostMessageW(HWND, unsigned message, intptr_t wparam, intptr_t lparam) {
	SDL_Event event = {};
	event.type = s_posted;
	event.user.code = (Sint32)message;
	event.user.data1 = (void *)wparam;
	event.user.data2 = (void *)lparam;
	SDL_PushEvent(&event);
}
static void SetCapture(HWND) { SDL_CaptureMouse(true); }
static void ReleaseCapture() { SDL_CaptureMouse(false); }
HWND GetForegroundWindow(void) { return s_sdl && SDL_GetKeyboardFocus() == s_sdl ? (HWND)s_sdl : nullptr; }
SHORT GetKeyState(int key) {
	SDL_Keymod mod = SDL_GetModState();
	bool down = key == VK_SHIFT ? (mod & SDL_KMOD_SHIFT) : key == VK_CONTROL ? (mod & SDL_KMOD_CTRL) : key == VK_MENU ? (mod & SDL_KMOD_ALT) : false;
	return down ? (SHORT)0x8000 : 0;
}
#ifdef __APPLE__
// The strip at the top of a MacBook's screen, beside its notch, that a fullscreen window is not given, in the desktop's
// units: the menu bar's height on a screen with a notch (host/posix/window.cpp's, which the game goes by)
extern "C" void * sel_registerName(const char * name);
extern "C" void * objc_getClass(const char * name);
extern "C" void objc_msgSend(void);
static double NotchStrip(int w, int h) {
	struct Rect { double x, y, w, h; };
	struct Insets { double top, left, bottom, right; };
	void * screens = ((void * (*)(void *, void *))objc_msgSend)(objc_getClass("NSScreen"), sel_registerName("screens"));
	unsigned long count = screens ? ((unsigned long (*)(void *, void *))objc_msgSend)(screens, sel_registerName("count")) : 0;
	for (unsigned long i = 0; i < count; i++) {
		void * screen = ((void * (*)(void *, void *, unsigned long))objc_msgSend)(screens, sel_registerName("objectAtIndex:"), i);
		Rect frame = ((Rect (*)(void *, void *))objc_msgSend)(screen, sel_registerName("frame"));
		if ((int)(frame.w + 0.5) != w || (int)(frame.h + 0.5) != h) continue;
		Insets safe = ((Insets (*)(void *, void *))objc_msgSend)(screen, sel_registerName("safeAreaInsets"));
		if (safe.top <= 0) return 0;
		Rect visible = ((Rect (*)(void *, void *))objc_msgSend)(screen, sel_registerName("visibleFrame"));
		double bar = frame.y + frame.h - (visible.y + visible.h);
		return bar > safe.top ? bar : safe.top;
	}
	return 0;
}
#endif
// The desktop's size in pixels, as a fullscreen window has it
static int GetSystemMetrics(int which) {
	const SDL_DisplayMode * mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
	if (!mode) return which == SM_CXSCREEN ? 1280 : 720;
	float density = mode->pixel_density > 0 ? mode->pixel_density : 1.0f;
	double units = which == SM_CXSCREEN ? mode->w : mode->h;
#ifdef __APPLE__
	if (which == SM_CYSCREEN) units -= NotchStrip(mode->w, mode->h);
#endif
	return (int)(units * density + 0.5f);
}
static BOOL MoveFileW(const wchar_t * from, const wchar_t * to) {
	std::string a = Narrow(from), b = Narrow(to);
	while (!a.empty() && a.back() == '/') a.pop_back();
	while (!b.empty() && b.back() == '/') b.pop_back();
	return rename(a.c_str(), b.c_str()) == 0;
}
static BOOL GetDiskFreeSpaceExW(const wchar_t * folder, ULARGE_INTEGER * free, void *, void *) {
	struct statvfs s;
	if (statvfs(Narrow(folder).c_str(), &s)) return FALSE;
	free->QuadPart = (unsigned long long)s.f_bavail * s.f_frsize;
	return TRUE;
}
#define _wcsicmp wcscasecmp
#define _wcsnicmp wcsncasecmp

// What host/posix/kernel.cpp asks of the game's host, which the launcher has not: its memory is the C library's, its
// log the standard error
extern "C" void * HostLowAlloc(void *, SIZE_T bytes, DWORD, DWORD) { return calloc(1, bytes); }
BOOL KernelVirtualFree(void * address, SIZE_T, DWORD) { free(address); return TRUE; }
void * KernelHeapAlloc(HANDLE, DWORD, SIZE_T bytes) { return calloc(1, bytes ? bytes : 1); }
BOOL KernelHeapFree(HANDLE, DWORD, void * block) { free(block); return TRUE; }
void HostLog(const char * format, ...) {
	va_list args;
	va_start(args, format);
#ifdef __ANDROID__
	__android_log_vprint(ANDROID_LOG_INFO, "Jet2 launcher", format, args);
#else
	vfprintf(stderr, format, args);
#endif
	va_end(args);
	fputc('\n', stderr);
}
[[noreturn]] void HostFatal(const char * format, ...) {
	va_list args;
	va_start(args, format);
	vfprintf(stderr, format, args);
	va_end(args);
	fputc('\n', stderr);
	exit(1);
}

#ifdef __ANDROID__
// Calls of the launcher's activity (tools/android.py packs it: LauncherActivity.java), on any thread.
// The game, in a process of its own, with where it starts (JSRF_START) or none:
static void StartGame(const char * start) {
	JNIEnv * env = (JNIEnv *)SDL_GetAndroidJNIEnv();
	jobject activity = (jobject)SDL_GetAndroidActivity();
	jclass type = env->GetObjectClass(activity);
	jstring text = start ? env->NewStringUTF(start) : nullptr;
	env->CallVoidMethod(activity, env->GetMethodID(type, "startGame", "(Ljava/lang/String;)V"), text);
	if (text) env->DeleteLocalRef(text);
	env->DeleteLocalRef(type);
	env->DeleteLocalRef(activity);
}
// The file picked, which the system names by a content:// address and opens for the app:
extern "C" HANDLE HostHandleOfFd(int fd);   // host/posix/kernel.cpp
static HANDLE OpenPicked(const std::string & address) {
	JNIEnv * env = (JNIEnv *)SDL_GetAndroidJNIEnv();
	jobject activity = (jobject)SDL_GetAndroidActivity();
	jclass type = env->GetObjectClass(activity);
	jstring text = env->NewStringUTF(address.c_str());
	int fd = env->CallIntMethod(activity, env->GetMethodID(type, "openPicked", "(Ljava/lang/String;)I"), text);
	env->DeleteLocalRef(text);
	env->DeleteLocalRef(type);
	env->DeleteLocalRef(activity);
	return fd < 0 ? INVALID_HANDLE_VALUE : HostHandleOfFd(fd);
}
#endif
#endif

// from the unpacking thread: progress in tenths of a percent, then the end with an error message or none
enum { WM_UNPACK_PROGRESS = WM_APP, WM_UNPACK_DONE };
// from the custom music's encoding: progress in tenths of a percent, then the end
enum { WM_MUSIC_PROGRESS = WM_APP + 2, WM_MUSIC_DONE };

// Where to start: the intros (the whole boot, as the Xbox's), the title screen, or the first mission (chapter, mission)
// set in each stage, the stages in the order of the game's own table of their names; mission N of chapter C is
// Media\Mission\mssnCCNN.bin, whose first word is the stage.
struct Start { const wchar_t * name; int chapter, mission; };
enum { START_INTROS, START_TITLE, START_ONLINE, START_STAGES };   // (STARTLIST: jsrf.ini says which list its start is of)
static const int STARTLIST = 2;
static const Start s_starts[] = {
	{ L"Intros", 0, 0 },
	{ L"Title screen", 0, 0 },
	{ L"Online", 0, 0 },   // straight into the online world, as the player and the character last played there
	{ L"Garage", 1, 0 },
	{ L"Shibuya Terminal", 1, 20 },
	{ L"Chuo Street", 2, 30 },
	{ L"Dogenzaka Hill", 1, 10 },
	{ L"Hikage Street", 4, 50 },
	{ L"Rokkaku-dai Heights", 2, 40 },
	{ L"Tokyo Underground Sewage Facility", 3, 60 },
	{ L"Kibogaoka Hill", 4, 60 },
	{ L"The bottom point of Sewage Facility", 3, 70 },
	{ L"The fortified residential zone", 7, 50 },
	{ L"99th Street", 2, 50 },
	{ L"Sky Dinosaurian Square", 6, 60 },
	{ L"The future site of Rokkaku Expo Stadium", 5, 10 },
	{ L"Highway Zero", 4, 80 },
	{ L"The skyscraper district and Pharaoh Park", 4, 70 },
};
static const int STARTS = (int)(sizeof s_starts / sizeof *s_starts);
// The stages by the number a mission's file begins with, for the list of every mission
static const struct { unsigned id; const wchar_t * name; } s_stages[] = {
	{ 0x00000, L"Garage" }, { 0x10000, L"Shibuya Terminal" }, { 0x10001, L"Chuo Street" }, { 0x10002, L"Dogenzaka Hill" },
	{ 0x10003, L"Hikage Street" }, { 0x20000, L"Rokkaku-dai Heights" }, { 0x20001, L"Sewage Facility" },
	{ 0x20002, L"Kibogaoka Hill" }, { 0x20003, L"Bottom point of Sewage Facility" }, { 0x20004, L"Fortified residential zone" },
	{ 0x30000, L"99th Street" }, { 0x30001, L"Sky Dinosaurian Square" }, { 0x30002, L"Rokkaku Expo Stadium" },
	{ 0x30003, L"Highway Zero" }, { 0x30004, L"Skyscraper district" },
};
// Every mission of the unpacked disc (Media\Mission\mssnCCMM.bin of chapters 0 to 9, less 94 to 99, a chapter's
// screens between stages), with its stage and what the game asks for as it starts
struct Mission { int chapter, mission; std::wstring name; };
static std::vector<Mission> s_missions;
// The game's languages (jsrf.ini language=), and the file of each a disc has when it has that language
static const struct { const wchar_t * name; const wchar_t * file; } s_languages[] = {
	{ L"Japanese", L"List_jpn.bin" }, { L"English", L"List_eng.bin" }, { L"French", L"List_frn.bin" },
	{ L"German", L"List_ger.bin" }, { L"Spanish", L"List_spa.bin" }, { L"Italian", L"List_ita.bin" } };
static std::vector<int> s_languagesHere;   // those of the unpacked disc, as the list shows them
// A European disc has all six, whole. Another has no Italian, and of French, German and Spanish only some pictures:
// the menus are the USA code's placeholders and the missions' texts are empty, so the list says "(partial)".
static bool s_european;
static const wchar_t * s_characters[] = { L"Beat", L"Corn", L"Gum", L"Combo", L"Rhyth", L"Soda", L"Yoyo" };

// the game logic update rates offered, a second; the Xbox's is 60, and the game runs at the same speed at every one
static const int s_logics[] = { 60, 120, 240, 480 };

// the distances offered, in units, the original's first: the draw distance (the far plane, past which nothing is drawn) and
// the object draw distance
static const int s_draws[] = { 5000, 10000 };
static const int s_objects[] = { 500, 1000, 2500, 5000, 10000 };
static const int DRAWS = (int)(sizeof s_draws / sizeof *s_draws), OBJECTS = (int)(sizeof s_objects / sizeof *s_objects);
// the anisotropic filtering offered: off, the original's, to 16x
static const int s_anisotropies[] = { 1, 2, 4, 8, 16 };
// the anti-aliasing (MSAA samples; the game takes the most the card has, if fewer) and the render scale (percent of
// the resolution drawn, then scaled down: supersampling)
static const int s_samples[] = { 1, 2, 4, 8 };
static const int s_scales[] = { 50, 75, 100, 200, 300, 400 };   // (over 100, whole scales alone: between them the picture comes down soft)
static const int SENS_MOST = 1000;   // mouse look's sensitivity, percent: 1 to this, any of them
static const int ANISOTROPIES = (int)(sizeof s_anisotropies / sizeof *s_anisotropies);

struct Options {
	// as a new player has them (and host/video.h): the desktop's size in fullscreen, 240 Hz, drawn
	// as far as on the Xbox, 4x MSAA
	int width = 0, height = 0;
	bool fullscreen = true, freeLook = true, noFog = false;
	int mouseLook = 1;        // the mouse turns the camera with Freelook; 0 not
	bool dlaa = false;        // anti-aliasing by DLAA (NVIDIA's DLSS; Windows, an RTX card) in place of MSAA
	int logic = 240, start = START_INTROS, character = 0, draw = 5000, objects = 500, anisotropy = 16;
	int msaa = 4, scale = 100, language = 1, mouseSens = 100;
	bool vsync = false, hdr = false;
	int xboxDsp = 0;     // 3D sounds by the console's own path (host/sound.cpp's XboxDsp)
	bool bars = true;    // the black bars of the scenes (host/window.cpp's HostCutsceneBars)
	bool touch = true;   // Android: the touch controls come back at a touch while a gamepad is connected (TouchPad.java)
	bool cameraRecenter = true;   // freelook gives the camera back to the game once the view is left alone (PlayerCameraModes)
	int stickSens = 100, stickDead = 20;   // the right stick's turn rate and both sticks' dead zone, percent
	// what the sound is made for (host/sound.cpp's Output): jsrf.ini's speakers=, a word of s_outputs or "custom" (the
	// player's own speakers, which jsrf.ini's speakerlist= places)
	std::string speakers = "auto";
	int customMusic = 1;      // the songs in custom/music (host/music.cpp): 0 off, 1 mixed with the game's, 2 only them
	// the game's own sound settings, jsrf.ini's as well as the save's (host/window.cpp's HostSoundSetting): the volumes,
	// percent, and the music shuffle (0 normal, 1 the chapter's songs, 2 all of them); the game's own when new
	int musicVolume = 85, effectVolume = 100, musicShuffle = 0;
	int missionChapter = -1, missionNumber = 0;   // start: the mission chosen from the list of them all (start = STARTS)
	std::string pad, keys;    // the Controls window's (host/input.cpp), empty the usual ones
	std::vector<std::string> others;   // the lines of jsrf.ini the launcher does not set (freelook, ...), kept as they are
};

static std::wstring s_folder;
static std::vector<std::pair<int, int>> s_modes;

static std::wstring Folder() {
	wchar_t path[MAX_PATH];
	GetModuleFileNameW(nullptr, path, MAX_PATH);
	std::wstring s = path;
	s = s.substr(0, s.find_last_of(L"\\/") + 1);
#ifdef __APPLE__
	// (the launcher and the game are Jet2.app's programs: the disc and the settings are beside Jet2.app, which is where
	// GetModuleFileName says the program is, host/posix/kernel.cpp)
#endif
	return s;
}

static Options Read() {
	Options o;
	FILE * file = _wfopen((s_folder + L"jsrf.ini").c_str(), L"r");
	if (!file) return o;
	char line[512];
	int percent = -1;
	int noIntro = -1;   // an older launcher's "Skip intro" (its start had the title first, and no intros entry)
	int startList = 1;  // and one before Online was in the list, third
	while (fgets(line, sizeof line, file)) {
		char * equals = strchr(line, '=');
		if (!equals) continue;
		std::string whole = line;
		*equals = 0;
		int value = atoi(equals + 1);
		if (!strcmp(line, "width")) o.width = value;
		else if (!strcmp(line, "height")) o.height = value;
		else if (!strcmp(line, "widescreen")) { /* old setting; the picture now follows the selected resolution */ }
		else if (!strcmp(line, "fullscreen")) o.fullscreen = value != 0;
		else if (!strcmp(line, "interpolate") || !strcmp(line, "fps")) { /* smooth motion, removed */ }
		else if (!strcmp(line, "logic")) o.logic = value;
		else if (!strcmp(line, "farplane")) o.draw = value;
		else if (!strcmp(line, "objectdistance")) o.objects = value;
		else if (!strcmp(line, "drawdistance")) percent = value;   // v0.3's: percent of the original, 0 unlimited
		else if (!strcmp(line, "start")) o.start = value;
		else if (!strcmp(line, "startlist")) startList = value;
		else if (!strcmp(line, "character")) o.character = value;
		else if (!strcmp(line, "nointro")) noIntro = value != 0;
		else if (!strcmp(line, "freelook")) o.freeLook = value != 0;
		else if (!strcmp(line, "mouselook")) o.mouseLook = value != 0;   // (2 was Locked, which is gone)
		else if (!strcmp(line, "mousesens")) o.mouseSens = value;
		else if (!strcmp(line, "camerarecenter")) o.cameraRecenter = value != 0;
		else if (!strcmp(line, "bars")) o.bars = value != 0;
		else if (!strcmp(line, "xboxdsp")) o.xboxDsp = value != 0;
		else if (!strcmp(line, "touch")) o.touch = value != 0;
		else if (!strcmp(line, "sticksens")) o.stickSens = value < 10 ? 10 : value > 400 ? 400 : value;
		else if (!strcmp(line, "stickdead")) o.stickDead = value < 0 ? 0 : value > 60 ? 60 : value;
		else if (!strcmp(line, "nofog")) o.noFog = value != 0;
		else if (!strcmp(line, "anisotropy")) o.anisotropy = value;
		else if (!strcmp(line, "msaa")) o.msaa = value;
		else if (!strcmp(line, "renderscale")) o.scale = value;
		else if (!strcmp(line, "vsync")) o.vsync = value != 0;
		else if (!strcmp(line, "speakers")) {
			o.speakers = equals + 1;
			while (!o.speakers.empty() && (o.speakers.back() == '\n' || o.speakers.back() == '\r')) o.speakers.pop_back();
		}
		else if (!strcmp(line, "custommusic")) o.customMusic = value < 0 ? 0 : value > 2 ? 2 : value;
		else if (!strcmp(line, "musicvolume")) o.musicVolume = value < 0 ? 0 : value > 100 ? 100 : value;
		else if (!strcmp(line, "effectvolume")) o.effectVolume = value < 0 ? 0 : value > 100 ? 100 : value;
		else if (!strcmp(line, "musicshuffle")) o.musicShuffle = value < 0 ? 0 : value > 2 ? 2 : value;
		else if (!strcmp(line, "hdr")) o.hdr = value != 0;
		else if (!strcmp(line, "language")) o.language = value;
		else if (!strcmp(line, "mission")) sscanf(equals + 1, "%d,%d", &o.missionChapter, &o.missionNumber);
		else if (!strcmp(line, "pad") || !strcmp(line, "keys")) {
			std::string text = equals + 1;
			while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
			(line[0] == 'p' ? o.pad : o.keys) = text;
		}
		else if (!strcmp(line, "dlaa")) o.dlaa = value != 0;
		else if (!strcmp(line, "renderer") || !strcmp(line, "visibilitylist") || !strcmp(line, "hrtf")) {}   // settings there are no more: not kept
		else {
			if (whole.empty() || whole.back() != '\n') whole += '\n';
			o.others.push_back(whole);
		}
	}
	fclose(file);
	if (percent >= 0) {   // v0.3's one distance: the objects' and the far plane's
		o.objects = percent ? percent * 5 : 10000;
		o.draw = percent ? percent * 50 : 10000;
	}
	// a distance between those offered takes the one below it
	int draw = o.draw, objects = o.objects == 2000 ? 2500 : o.objects;   // 2000 was offered before 2500
	o.draw = s_draws[0];
	for (int d : s_draws) if (d <= draw) o.draw = d;
	o.objects = s_objects[0];
	for (int d : s_objects) if (d <= objects) o.objects = d;
	if (noIntro >= 0) o.start = o.start > 0 ? o.start + 1 : noIntro ? START_TITLE : START_INTROS;
	if (startList < STARTLIST && o.start >= START_ONLINE) o.start++;
	return o;
}

static bool Write(const Options & o) {
	FILE * file = _wfopen((s_folder + L"jsrf.ini").c_str(), L"w");
	if (!file) return false;
	fprintf(file, "width=%d\nheight=%d\nfullscreen=%d\nlogic=%d\nfarplane=%d\nobjectdistance=%d\nstart=%d\nstartlist=%d\n"
	              "character=%d\nfreelook=%d\nnofog=%d\nanisotropy=%d\n"
	              "msaa=%d\ndlaa=%d\nrenderscale=%d\nvsync=%d\nhdr=%d\nlanguage=%d\nmouselook=%d\nmousesens=%d\nspeakers=%s\ncustommusic=%d\ncamerarecenter=%d\nsticksens=%d\nstickdead=%d\n"
	              "musicvolume=%d\neffectvolume=%d\nmusicshuffle=%d\nbars=%d\ntouch=%d\nxboxdsp=%d\n", o.width, o.height, o.fullscreen,
	        o.logic, o.draw, o.objects, o.start, STARTLIST, o.character, o.freeLook, o.noFog, o.anisotropy,
	        o.msaa, o.dlaa, o.scale, o.vsync, o.hdr, o.language, o.mouseLook, o.mouseSens, o.speakers.c_str(), o.customMusic, o.cameraRecenter, o.stickSens, o.stickDead,
	        o.musicVolume, o.effectVolume, o.musicShuffle, o.bars, o.touch, o.xboxDsp);
	if (o.missionChapter >= 0) fprintf(file, "mission=%d,%d\n", o.missionChapter, o.missionNumber);
	if (!o.pad.empty()) fprintf(file, "pad=%s\n", o.pad.c_str());
	if (!o.keys.empty()) fprintf(file, "keys=%s\n", o.keys.c_str());
	for (const std::string & line : o.others) fputs(line.c_str(), file);
	fclose(file);
	return true;
}

#ifdef _WIN32
// The resolutions offered, smallest first: the common ones that fit the desktop, and its own (host/modes.h)
static void FindModes() { s_modes = modes::List(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)); }
#endif

static bool IsFolder(const std::wstring & path) {
	DWORD attributes = GetFileAttributesW(path.c_str());
	return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

// The game's files are where host/files.cpp looks for them: JSRF_DATA or the game folder.
static bool HaveGame() {
	return GetEnvironmentVariableW(L"JSRF_DATA", nullptr, 0) || IsFolder(s_folder + L"game\\Media");
}

// A disc image left beside the launcher, else none.
static std::wstring FindDisc() {
	WIN32_FIND_DATAW found;
	HANDLE search = FindFirstFileW((s_folder + L"*.iso").c_str(), &found);
	if (search == INVALID_HANDLE_VALUE) return L"";
	FindClose(search);
	return s_folder + found.cFileName;
}

#ifdef _WIN32
static std::wstring ChooseDisc(HWND window, bool) {
	wchar_t path[MAX_PATH] = L"";
	OPENFILENAMEW dialog = { sizeof dialog };
	dialog.hwndOwner = window;
	dialog.lpstrFilter = L"Disc images (*.iso)\0*.iso\0All files\0*.*\0";
	dialog.lpstrFile = path;
	dialog.nMaxFile = MAX_PATH;
	dialog.lpstrTitle = L"Choose your Jet Set Radio Future disc image";
	dialog.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
	return GetOpenFileNameW(&dialog) ? path : L"";
}
#else
// SDL's dialog answers later, on the window's thread: the disc chosen comes as WM_DISC_CHOSEN, with play
enum { WM_DISC_CHOSEN = WM_APP + 4 };
static std::wstring ChooseDisc(HWND window, bool play) {
#ifdef __ANDROID__
	static const SDL_DialogFileFilter filters[] = { { "All files", "*" }, { "All files", "*" } };   // (it knows no .iso)
#else
	static const SDL_DialogFileFilter filters[] = { { "Disc images", "iso" }, { "All files", "*" } };
#endif
	SDL_ShowOpenFileDialog([](void * play, const char * const * files, int) {
		if (files && files[0]) PostMessageW(nullptr, WM_DISC_CHOSEN, (intptr_t)play, (intptr_t)new std::wstring(Wide(files[0])));
	}, (void *)(intptr_t)play, s_sdl, filters, 2, nullptr, false);
	return L"";
}
#endif

// An Xbox disc image (XDVDFS), read and never written. The file system starts at one of a few offsets: 0 in an image of
// the game partition alone, further in for an image of the whole disc.
struct DiscFile { std::wstring path; unsigned long long offset; DWORD size; };
static const unsigned SECTOR = 2048;

static bool ReadAt(HANDLE file, unsigned long long offset, void * buffer, DWORD size) {
	OVERLAPPED at = {};
	at.Offset = (DWORD)offset;
	at.OffsetHigh = (DWORD)(offset >> 32);
	DWORD read;
	return ReadFile(file, buffer, size, &read, &at) && read == size;
}

// A directory is a binary tree of entries: left and right child (in dwords), sector, size, attributes, name length, name.
static bool ReadDirectory(HANDLE file, unsigned long long base, DWORD sector, DWORD size, const std::wstring & prefix,
                          std::vector<DiscFile> & files, int depth) {
	if (!size) return true;
	if (depth > 32 || size > 16 << 20) return false;
	std::vector<unsigned char> table(size);
	if (!ReadAt(file, base + (unsigned long long)sector * SECTOR, table.data(), size)) return false;
	if (table[0] == 0xFF && table[1] == 0xFF) return true;  // an empty directory's sector of padding
	std::vector<size_t> pending = { 0 };
	std::vector<bool> seen(size / 4 + 1);
	while (!pending.empty()) {
		size_t at = pending.back();
		pending.pop_back();
		if (at + 14 > size || seen[at / 4]) return false;
		seen[at / 4] = true;
		unsigned short left, right;
		DWORD extent, length;
		memcpy(&left, &table[at], 2);
		memcpy(&right, &table[at + 2], 2);
		memcpy(&extent, &table[at + 4], 4);
		memcpy(&length, &table[at + 8], 4);
		unsigned char attributes = table[at + 12], nameLength = table[at + 13];
		if (!nameLength || at + 14 + nameLength > size) return false;
		std::wstring name;
		for (int i = 0; i < nameLength; i++) {
			char c = (char)table[at + 14 + i];
			if (c < 32 || c > 126 || strchr("\\/:*?\"<>|", c)) return false;
			name += (wchar_t)c;
		}
		if (name == L"." || name == L"..") return false;
		if (attributes & 0x10) {
			if (!ReadDirectory(file, base, extent, length, prefix + name + L"\\", files, depth + 1)) return false;
		} else {
			files.push_back({ prefix + name, base + (unsigned long long)extent * SECTOR, length });
		}
		if (right) pending.push_back(right * 4u);
		if (left) pending.push_back(left * 4u);
	}
	return true;
}

static bool ReadDisc(HANDLE file, std::vector<DiscFile> & files) {
	static const char magic[] = "MICROSOFT*XBOX*MEDIA";
	static const unsigned long long bases[] = { 0, 0x18300000, 0x0FD90000, 0x02080000 };
	for (unsigned long long base : bases) {
		unsigned char volume[SECTOR];
		if (!ReadAt(file, base + 32 * SECTOR, volume, SECTOR)) continue;
		if (memcmp(volume, magic, 20) || memcmp(volume + SECTOR - 20, magic, 20)) continue;
		DWORD sector, size;
		memcpy(&sector, volume + 20, 4);
		memcpy(&size, volume + 24, 4);
		return ReadDirectory(file, base, sector, size, L"", files, 0);
	}
	return false;
}

static bool MakeFolders(const std::wstring & path) {
	for (size_t slash = path.find(L'\\', 3); slash != std::wstring::npos; slash = path.find(L'\\', slash + 1)) {
		std::wstring folder = path.substr(0, slash);
		if (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
	}
	return true;
}

// Keeps the game's own files of the disc: its executable, as default.xbe, and Media. Every release has them: USA,
// Europe and Japan, and the Sega GT 2002 double packs, whose default.xbe is the menu that picks a game, the game's is
// SegaJSRF.xbe, and Sega GT's files are beside Media (the European one spells it media). Returns whether it is the game.
static bool KeepGame(std::vector<DiscFile> & files) {
	const wchar_t * xbe = L"default.xbe";
	for (const DiscFile & f : files)
		if (!_wcsicmp(f.path.c_str(), L"SegaJSRF.xbe")) xbe = L"SegaJSRF.xbe";
	std::vector<DiscFile> kept;
	bool executable = false;
	for (DiscFile & f : files) {
		if (!_wcsicmp(f.path.c_str(), xbe)) {
			f.path = L"default.xbe";
			executable = true;
		} else if (!_wcsnicmp(f.path.c_str(), L"Media\\", 6)) {
			f.path.replace(0, 6, L"Media\\");
		} else {
			continue;
		}
		kept.push_back(f);
	}
	files.swap(kept);
	return executable && files.size() > 1;
}

// Copies the game's files of the disc into game.partial, which becomes game only once all of them are out, so an
// unpack cut short starts again. Returns why it failed, or null.
static const wchar_t * Unpack(const std::wstring & disc, HWND window) {
#ifdef __ANDROID__
	HANDLE file = disc.compare(0, 10, L"content://") ? CreateFileW(disc.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr)
	                                                 : OpenPicked(Utf8(disc));
#else
	HANDLE file = CreateFileW(disc.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN,
	                          nullptr);
#endif
	if (file == INVALID_HANDLE_VALUE) return L"Could not open the disc image.";
	std::vector<DiscFile> files;
	bool read = ReadDisc(file, files) && KeepGame(files);
	unsigned long long total = 0, done = 0;
	for (const DiscFile & f : files) total += f.size;
	const wchar_t * error = nullptr;
	ULARGE_INTEGER space;
	std::wstring partial = s_folder + L"game.partial\\";
	if (!read)
		error = L"That file is not a disc image of Jet Set Radio Future. It needs to be an Xbox ISO of the game.";
	else if (GetDiskFreeSpaceExW(s_folder.c_str(), &space, nullptr, nullptr) && space.QuadPart < total)
		error = L"There is not enough free disk space here to unpack the game.";
	std::vector<char> buffer(1 << 20);
	int shown = -1;
	for (size_t i = 0; !error && i < files.size(); i++) {
		std::wstring to = partial + files[i].path;
		HANDLE out = MakeFolders(to) ? CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr)
		                             : INVALID_HANDLE_VALUE;
		if (out == INVALID_HANDLE_VALUE) {
			error = L"Could not write the game's files. Move this folder somewhere you can write to, such as Documents.";
			break;
		}
		unsigned long long offset = files[i].offset;
		for (DWORD left = files[i].size; left;) {
			DWORD chunk = std::min<DWORD>(left, (DWORD)buffer.size()), written;
			if (!ReadAt(file, offset, buffer.data(), chunk)) {
				error = L"The disc image ends early. It may be incomplete; try copying it again.";
				break;
			}
			if (!WriteFile(out, buffer.data(), chunk, &written, nullptr) || written != chunk) {
				error = L"Could not write the game's files. The disk may be full.";
				break;
			}
			offset += chunk;
			left -= chunk;
			done += chunk;
			int now = (int)(done * 1000 / total);
			if (now != shown) PostMessageW(window, WM_UNPACK_PROGRESS, shown = now, 0);
		}
		CloseHandle(out);
	}
	CloseHandle(file);
	if (!error && !MoveFileW(partial.c_str(), (s_folder + L"game").c_str()))
		error = L"Could not finish unpacking. Rename the folder game.partial to game, or delete it and try again.";
	return error;
}

struct UnpackJob { std::wstring disc; HWND window; };

static DWORD WINAPI UnpackThread(void * parameter) {
	UnpackJob * job = (UnpackJob *)parameter;
	PostMessageW(job->window, WM_UNPACK_DONE, 0, (LPARAM)Unpack(job->disc, job->window));
	delete job;
	return 0;
}

#ifndef __ANDROID__
// The player's Android app: android.apk, which is beside the launcher in a release, with the game folder in it (apk.h)
enum { WM_APP_PROGRESS = WM_APP + 6, WM_APP_DONE };
static const wchar_t * const APP_NAME = L"Jet2-android.apk";
static bool s_canPack;           // there is an app to put the game in
static std::atomic<bool> s_packing, s_stopPacking;
static int s_packProgress;       // in tenths of a percent

static fs::path PathOf(const std::wstring & path) {
#ifdef _WIN32
	return path;
#else
	return Narrow(path);
#endif
}

static const wchar_t * PackApp(const std::wstring & out, HWND window) {
	apk::Hash secret;
	apk::Bytes kept;
	fs::path keyFile = PathOf(s_folder + L"android.key");
	std::error_code error;
	if (fs::exists(keyFile, error)) {
		if (!apk::ReadAll(keyFile, kept) || kept.size() != secret.size()) return L"android.key, beside the launcher, is damaged. Delete it and try again. The app has to be uninstalled from your phone first.";
		std::copy(kept.begin(), kept.end(), secret.begin());
	} else {
		if (BCryptGenRandom(nullptr, secret.data(), (ULONG)secret.size(), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0) return L"Could not make a key to sign the Android app with.";
		FILE * f = apk::Open(keyFile, true);
		bool ok = f && fwrite(secret.data(), 1, secret.size(), f) == secret.size();
		if (f) ok = !fclose(f) && ok;
		if (!ok) {
			fs::remove(keyFile, error);
			return L"Could not write the Android app's key. Move this folder somewhere you can write to, such as Documents.";
		}
	}
	wchar_t data[MAX_PATH];
	int shown = -1;
	return apk::Make(PathOf(s_folder + L"android.apk"), PathOf(GetEnvironmentVariableW(L"JSRF_DATA", data, MAX_PATH) ? std::wstring(data) : s_folder + L"game"),
	                 PathOf(out), secret, s_stopPacking, [&](int now) {
		if (window && now != shown) PostMessageW(window, WM_APP_PROGRESS, shown = now, 0);
	});
}

static DWORD WINAPI PackThread(void * window) {
	const wchar_t * error = PackApp(s_folder + APP_NAME, (HWND)window);
	s_packing = false;
	PostMessageW((HWND)window, WM_APP_DONE, 0, (LPARAM)error);
	return 0;
}
#endif

// The disc's missions and languages, once it is unpacked
static void FindMissions() {
	s_missions.clear();
	s_languagesHere.clear();
	wchar_t data[MAX_PATH];
	std::wstring media = (GetEnvironmentVariableW(L"JSRF_DATA", data, MAX_PATH) ? std::wstring(data) + L"\\" : s_folder + L"game\\") + L"Media\\";
	for (int i = 0; i < (int)std::size(s_languages); i++)
		if (GetFileAttributesW((media + L"Mark\\" + s_languages[i].file).c_str()) != INVALID_FILE_ATTRIBUTES) s_languagesHere.push_back(i);
	s_european = std::find(s_languagesHere.begin(), s_languagesHere.end(), 5) != s_languagesHere.end();
	if (s_languagesHere.empty()) s_languagesHere.push_back(1);
	WIN32_FIND_DATAW found;
	HANDLE find = FindFirstFileW((media + L"Mission\\mssn????.bin").c_str(), &found);
	if (find == INVALID_HANDLE_VALUE) return;
	do {
		int number = _wtoi(found.cFileName + 4);
		if (wcslen(found.cFileName) != 12 || number >= 1000 || number % 100 >= 94) continue;
		Mission m = { number / 100, number % 100 };
		FILE * file = _wfopen((media + L"Mission\\" + found.cFileName).c_str(), L"rb");
		if (!file) continue;
		// the stage, and the English text of the first message among the mission's opening commands (the list at
		// 0x174: offset and count, 0x54 bytes each, 0xEF at 0x10 a message with its text's offsets after it)
		unsigned stage = 0, list[2] = {};
		fread(&stage, 4, 1, file);
		const wchar_t * name = number / 100 == 8 && stage >= 0x40000 ? L"Finale" : L"?";
		for (auto & known : s_stages) if (known.id == stage) name = known.name;
		std::wstring text;
		if (!fseek(file, 0x174, SEEK_SET) && fread(list, 4, 2, file) == 2 && list[1] <= 2048) {
			for (unsigned i = 0; i < list[1] && text.empty(); i++) {
				unsigned command[3];
				if (fseek(file, (long)(list[0] + 0x54 * i + 0x10), SEEK_SET) || fread(command, 4, 3, file) != 3) break;
				if (command[0] != 0xEF || !command[2] || fseek(file, (long)command[2], SEEK_SET)) continue;
				char raw[128] = {};
				fread(raw, 1, sizeof raw - 1, file);
				for (const char * c = raw; *c; c++) {
					if (*c == '$' && c[1]) { c += c[1] == 'c' && c[2] ? 2 : 1; continue; }   // markup: breaks, colours
					if (*c < 0x20 || *c > 0x7E) continue;
					if (*c == ' ' && (text.empty() || text.back() == L' ')) continue;
					text += (wchar_t)*c;
				}
				while (!text.empty() && text.back() == L' ') text.pop_back();
			}
		}
		fclose(file);
		wchar_t label[200];
		swprintf(label, 200, text.empty() ? L"%d-%02d  %ls" : L"%d-%02d  %ls: %ls", m.chapter, m.mission, name, text.c_str());
		m.name = label;
		s_missions.push_back(m);
	} while (FindNextFileW(find, &found));
	FindClose(find);
	std::sort(s_missions.begin(), s_missions.end(), [](const Mission & a, const Mission & b) {
		return a.chapter * 100 + a.mission < b.chapter * 100 + b.mission; });
}

static std::wstring KeyName(int key) {
	if (!key) return L"-";
	if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) return std::wstring(1, (wchar_t)key);
	static const struct { int key; const wchar_t * name; } names[] = {
		{ VK_SPACE, L"Space" }, { VK_RETURN, L"Enter" }, { VK_BACK, L"Backspace" }, { VK_SHIFT, L"Shift" },
		{ VK_CONTROL, L"Ctrl" }, { VK_MENU, L"Alt" }, { VK_TAB, L"Tab" }, { VK_UP, L"Up" }, { VK_DOWN, L"Down" },
		{ VK_LEFT, L"Left" }, { VK_RIGHT, L"Right" }, { VK_LBUTTON, L"Mouse left" }, { VK_RBUTTON, L"Mouse right" },
		{ VK_MBUTTON, L"Mouse middle" }, { VK_XBUTTON1, L"Mouse 4" }, { VK_XBUTTON2, L"Mouse 5" }, { VK_ESCAPE, L"Esc" } };
	for (auto & n : names) if (n.key == key) return n.name;
	wchar_t text[64] = {};
#ifndef _WIN32
	SDL_Scancode place = ScancodeOf(key);
	const char * name = place == SDL_SCANCODE_UNKNOWN ? nullptr : SDL_GetKeyName(SDL_GetKeyFromScancode(place, SDL_KMOD_NONE, false));
	if (name && name[0]) return Wide(name);
	swprintf(text, 64, L"Key %d", key);
	return text;
#else
	UINT scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC);
	bool extended = key == VK_INSERT || key == VK_DELETE || key == VK_HOME || key == VK_END || key == VK_PRIOR || key == VK_NEXT;
	if (scan && GetKeyNameTextW((LONG)(scan << 16 | (extended ? 1 << 24 : 0)), text, 64)) return text;
	swprintf(text, 64, L"Key %d", key);
	return text;
#endif
}

// Updates: at start the launcher asks GitHub for the latest release; if its tag is newer than JET2_VERSION (the VERSION
// file, passed by build.py) it downloads the release zip and unpacks it over this folder with Windows' tar, then starts
// the new launcher. A running exe can't be overwritten but can be renamed, so launcher.exe goes to launcher.exe.old first
// (deleted at the next start). Skipped quietly when offline, when the game is running, or for a dev build (no version).
// The other systems do the same, each with its own release's file (below, after Windows').
#ifndef JET2_VERSION
#define JET2_VERSION ""
#endif
#define JET2_W2(x) L##x
#define JET2_W(x) JET2_W2(x)
#define JET2_WVERSION JET2_W(JET2_VERSION)

static bool ParseVersion(const std::string & s, int v[3]) {
	size_t i = s.find_first_of("0123456789");
	return i != std::string::npos && sscanf(s.c_str() + i, "%d.%d.%d", &v[0], &v[1], &v[2]) == 3;
}

static std::string JsonString(const std::string & json, const char * key, size_t from = 0) {
	size_t i = json.find(std::string("\"") + key + "\"", from);
	if (i == std::string::npos) return {};
	i = json.find('"', json.find(':', i) + 1);
	size_t j = json.find('"', i + 1);
	return i == std::string::npos || j == std::string::npos ? std::string() : json.substr(i + 1, j - i - 1);
}

#ifndef _WIN32
// The file of GitHub's answer whose name ends so (-macos.tar.gz): where it is, and its size and SHA-256 as GitHub says
// them, in the lines of the same file before its address
struct Asset { std::string url, digest; long long size = 0; };
static Asset FindAsset(const std::string & text, const char * ending) {
	Asset found;
	const char * const key = "\"browser_download_url\"";
	size_t length = strlen(ending), before = 0;
	for (size_t i = 0; (i = text.find(key, i)) != std::string::npos; before = i, i++) {
		std::string url = JsonString(text, "browser_download_url", i);
		if (url.size() < length || url.compare(url.size() - length, length, ending)) continue;
		found.url = url;
		size_t size = text.rfind("\"size\"", i), digest = text.rfind("\"digest\"", i);
		if (size != std::string::npos && size > before) found.size = atoll(text.c_str() + text.find(':', size) + 1);
		if (digest != std::string::npos && digest > before) found.digest = JsonString(text, "digest", digest);
		if (found.digest.compare(0, 7, "sha256:") || found.digest.size() != 71) found.digest.clear();
		break;
	}
	return found;
}

// The latest release's tag where it is newer than this launcher, else nothing. text: GitHub's answer
static std::string NewerTag(const std::string & text) {
	int have[3], latest[3];
	std::string tag = JsonString(text, "tag_name");
	if (!ParseVersion(JET2_VERSION, have) || !ParseVersion(tag, latest)) return {};
	return std::lexicographical_compare(have, have + 3, latest, latest + 3) ? tag : std::string();
}
static const char * const LATEST = "https://api.github.com/repos/2Jet2Set/Jet2/releases/latest";

static bool AskUpdate(const std::string & tag) {
	if (getenv("JSRF_LAUNCHER_UPDATE")) return true;   // (a test: installed without asking)
	std::string text = "Jet2 " + tag + " is out (you have v" JET2_VERSION ").\n\nInstall it now? Your saves and settings are kept.";
	const SDL_MessageBoxButtonData buttons[] = { { SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "No" }, { SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Yes" } };
	const SDL_MessageBoxData box = { SDL_MESSAGEBOX_INFORMATION, nullptr, "New update!", text.c_str(), 2, buttons, nullptr };
	int pressed = 0;
	return SDL_ShowMessageBox(&box, &pressed) && pressed == 1;
}
#endif

#ifdef _WIN32
static bool Writable(const std::wstring & path) {
	HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
	CloseHandle(h);
	return true;
}

static int RunAndWait(std::wstring command) {
	STARTUPINFOW si = { sizeof si };
	PROCESS_INFORMATION pi;
	if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, s_folder.c_str(), &si, &pi))
		return -1;
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 1;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	return (int)code;
}

// url's body to path through WinINet, never from the cache. Not urlmon's URLDownloadToFile, the call antivirus models
// take for a downloader trojan's (Windows Defender quarantined launcher.exe as Trojan:Win32/Bearfoos.A!ml with it)
static bool Download(const wchar_t * url, const std::wstring & path) {
	HINTERNET net = InternetOpenW(L"Jet2 launcher/" JET2_WVERSION, INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
	if (!net) return false;
	bool ok = false;
	if (HINTERNET request = InternetOpenUrlW(net, url, L"Accept: */*\r\n", (DWORD)-1,
	                                         INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE, 0)) {
		DWORD status = 0, size = sizeof status;
		if (HttpQueryInfoW(request, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &size, nullptr) && status == 200)
			if (FILE * f = _wfopen(path.c_str(), L"wb")) {
				char buffer[65536];
				DWORD n = 0;
				ok = true;
				while ((ok = InternetReadFile(request, buffer, sizeof buffer, &n) != FALSE) && n)
					if (fwrite(buffer, 1, n, f) != n) { ok = false; break; }
				fclose(f);
				if (!ok) DeleteFileW(path.c_str());
			}
		InternetCloseHandle(request);
	}
	InternetCloseHandle(net);
	return ok;
}

// true when an update was installed and the new launcher started (this one should exit)
static bool Update() {
	std::wstring self = s_folder + L"launcher.exe";
	DeleteFileW((self + L".old").c_str());
	// the game was jsrf.exe before 0.9.0: an update over such a folder leaves the old one, which nothing starts
	if (GetFileAttributesW((s_folder + L"Jet2.exe").c_str()) != INVALID_FILE_ATTRIBUTES) DeleteFileW((s_folder + L"jsrf.exe").c_str());
	int have[3];
	if (!ParseVersion(JET2_VERSION, have)) return false;
	// a pre-release (a VERSION with a suffix, as 0.9.0-native.1) never updates itself: it is not the line the latest
	// release is of (and GitHub's latest is never a pre-release, so no release updates itself to one)
	if (strchr(JET2_VERSION, '-')) return false;
	wchar_t temp[MAX_PATH];
	GetTempPathW(MAX_PATH, temp);
	std::wstring json = std::wstring(temp) + L"jet2_latest.json", zip = std::wstring(temp) + L"jet2_update.zip";
	if (!Download(L"https://api.github.com/repos/2Jet2Set/Jet2/releases/latest", json)) return false;
	std::string text;
	if (FILE * f = _wfopen(json.c_str(), L"rb")) {
		char buffer[4096];
		size_t n;
		while ((n = fread(buffer, 1, sizeof buffer, f))) text.append(buffer, n);
		fclose(f);
	}
	DeleteFileW(json.c_str());
	std::string tag = JsonString(text, "tag_name");
	int latest[3];
	if (!ParseVersion(tag, latest) || !std::lexicographical_compare(have, have + 3, latest, latest + 3)) return false;
	std::string url;
	for (size_t i = 0; (i = text.find("\"browser_download_url\"", i)) != std::string::npos; i++) {
		std::string u = JsonString(text, "browser_download_url", i);
		if (u.size() > 4 && u.substr(u.size() - 4) == ".zip") { url = u; break; }
	}
	if (url.empty()) return false;
	// the game holds its exes open while it runs
	if (!Writable(s_folder + L"Jet2.exe")) return false;

	std::wstring wtag(tag.begin(), tag.end());
	if (MessageBoxW(nullptr, (L"Jet2 " + wtag + L" is out (you have v" JET2_WVERSION L").\n\nInstall it now? Your saves and settings are kept.").c_str(),
	                L"New update!", MB_YESNO | MB_ICONINFORMATION) != IDYES)
		return false;
	HWND note = CreateWindowExW(WS_EX_TOPMOST, L"STATIC", (L"Updating Jet2 to " + std::wstring(tag.begin(), tag.end()) + L"...").c_str(),
	                            WS_POPUP | WS_BORDER | WS_VISIBLE | SS_CENTER | SS_CENTERIMAGE, GetSystemMetrics(SM_CXSCREEN) / 2 - 160,
	                            GetSystemMetrics(SM_CYSCREEN) / 2 - 30, 320, 60, nullptr, nullptr, nullptr, nullptr);
	UpdateWindow(note);
	bool ok = Download(std::wstring(url.begin(), url.end()).c_str(), zip);
	if (ok) {
		ok = MoveFileExW(self.c_str(), (self + L".old").c_str(), MOVEFILE_REPLACE_EXISTING);
		if (ok && RunAndWait(L"tar.exe -xf \"" + zip + L"\" -C \"" + s_folder.substr(0, s_folder.size() - 1) + L"\"") != 0) {
			ok = false;
		}
		if (!ok && GetFileAttributesW(self.c_str()) == INVALID_FILE_ATTRIBUTES)
			MoveFileExW((self + L".old").c_str(), self.c_str(), 0);
	}
	DeleteFileW(zip.c_str());
	DestroyWindow(note);
	if (!ok) {
		MessageBoxW(nullptr, L"The update could not be installed; starting this version.", L"Jet2", MB_ICONWARNING);
		return false;
	}
	STARTUPINFOW si = { sizeof si };
	PROCESS_INFORMATION pi;
	std::wstring command = L"\"" + self + L"\"";
	if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, s_folder.c_str(), &si, &pi)) return false;
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	return true;
}
#elif !defined(__ANDROID__)
// macOS and Linux: the release is a .tar.gz of a Jet2 folder (tools/package.py), fetched by the system's curl (wget
// where there is none) and unpacked by its tar into .update, beside the launcher; what is in it then takes the place
// of what is here, file by file, Jet2.app whole. A program that runs can be replaced: it keeps the file it was started
// from. Nothing here is touched before the whole release is unpacked, and it is the one GitHub says (its SHA-256).

// A program of the system's, by its words; waiting is called as it runs. What it ended with: 127 where there is none
static int RunTool(std::vector<std::string> words, const std::function<void()> & waiting = nullptr) {
	std::vector<char *> argv;
	for (std::string & word : words) argv.push_back(word.data());
	argv.push_back(nullptr);
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_addopen(&actions, 1, "/dev/null", O_WRONLY, 0);
	posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0);
	pid_t pid;
	int error = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ);
	posix_spawn_file_actions_destroy(&actions);
	if (error) return 127;
	for (int status = 0;;) {
		pid_t ended = waitpid(pid, &status, waiting ? WNOHANG : 0);
		if (ended == pid) return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
		if (ended < 0 && errno != EINTR) return -1;
		if (waiting) waiting(), SDL_Delay(30);
	}
}

// url's body as the file path, in no more than the seconds given
static bool Download(const std::string & url, const std::string & path, int seconds, const std::function<void()> & waiting = nullptr) {
	const char * const agent = "Jet2 launcher/" JET2_VERSION;
	int code = RunTool({ "curl", "-fsSL", "--connect-timeout", "8", "--max-time", std::to_string(seconds), "-A", agent, "-o", path, url }, waiting);
	if (code == 127) code = RunTool({ "wget", "-q", "-T", "8", "-t", "1", "-U", agent, "-O", path, url }, waiting);
	if (code) unlink(path.c_str());
	return code == 0;
}

static std::string Sha256Of(const std::string & path) {
	FILE * f = fopen(path.c_str(), "rb");
	if (!f) return {};
	apk::Sha256 sum;
	std::vector<char> buffer(1 << 16);
	for (size_t n; (n = fread(buffer.data(), 1, buffer.size(), f)); ) sum.Add(buffer.data(), n);
	fclose(f);
	std::string text;
	char two[3];
	for (uint8_t byte : sum.End()) snprintf(two, sizeof two, "%02x", byte), text += two;
	return text;
}

// A small window that says an update is on its way, with how much of it is here
struct UpdateNote {
	SDL_Window * window;
	SDL_Renderer * renderer = nullptr;
	explicit UpdateNote(const std::string & title) {
		window = SDL_CreateWindow(title.c_str(), 420, 76, 0);
		if (window) renderer = SDL_CreateRenderer(window, nullptr);
		if (window) SetWindowIcon(window);
		Show(0);
	}
	void Show(float part) {
		SDL_PumpEvents();
		if (!renderer) return;
		SDL_SetRenderDrawColor(renderer, 0x1B, 0x10, 0x30, 255);
		SDL_RenderClear(renderer);
		SDL_FRect whole = { 24, 30, 372, 16 }, done = { 24, 30, 372 * (std::min)((std::max)(part, 0.0f), 1.0f), 16 };
		SDL_SetRenderDrawColor(renderer, 0x2A, 0x17, 0x46, 255);
		SDL_RenderFillRect(renderer, &whole);
		SDL_SetRenderDrawColor(renderer, 0xFF, 0x4F, 0xC3, 255);
		SDL_RenderFillRect(renderer, &done);
		SDL_RenderPresent(renderer);
	}
	~UpdateNote() {
		if (renderer) SDL_DestroyRenderer(renderer);
		if (window) SDL_DestroyWindow(window);
		SDL_PumpEvents();
		SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);   // (a click on its close box is not the launcher's)
	}
};

// from in the place of to: a folder's files one by one, into the folder that is there (hd, mods, whatever the player
// added to them kept); a file, or Jet2.app, whole, what was there put in old
static bool PutInPlace(const fs::path & from, const fs::path & to, const fs::path & old) {
	std::error_code error;
	if (fs::is_directory(from, error) && from.extension() != ".app") {
		fs::create_directories(to, error);
		if (error) return false;
		std::vector<fs::path> inside;
		for (auto & entry : fs::directory_iterator(from, error)) inside.push_back(entry.path());
		for (const fs::path & each : inside)
			if (!PutInPlace(each, to / each.filename(), old / each.filename())) return false;
		return !error;
	}
	bool had = fs::exists(fs::symlink_status(to, error));
	if (had) {
		fs::create_directories(old.parent_path(), error);
		fs::rename(to, old, error);
		if (error) return false;
	}
	fs::rename(from, to, error);
	if (!error) return true;
	if (had) fs::rename(old, to, error);
	return false;
}

// true when an update was installed and the new launcher started (this one should exit)
static bool Update() {
	// (a pre-release never updates itself, as on Windows)
	if (strchr(JET2_VERSION, '-')) return false;
	std::string root = Narrow(s_folder), exe = HostRealExecutable();
#ifdef __APPLE__
	// only as Jet2.app's launcher, where a release has it: the build's own, in the repository, is not a release
	const char * const ending = "-macos.tar.gz", * const program = "Jet2.app/Contents/MacOS/launcher";
#else
	const char * const ending = "-linux.tar.gz", * const program = "launcher";
#endif
	std::error_code error;
	if (!fs::equivalent(exe, root + program, error) || access(root.c_str(), W_OK)) return false;
	fs::path work = fs::path(root) / ".update";
	fs::remove_all(work, error);   // (what an update cut short left)
	fs::create_directories(work, error);
	if (error) return false;
	struct Tidy { fs::path work; ~Tidy() { std::error_code e; fs::remove_all(work, e); } } tidy{ work };

	std::string json = (work / "latest.json").string(), text;
	if (!Download(LATEST, json, 12)) return false;
	if (FILE * f = fopen(json.c_str(), "rb")) {
		char buffer[4096];
		for (size_t n; (n = fread(buffer, 1, sizeof buffer, f)); ) text.append(buffer, n);
		fclose(f);
	}
	std::string tag = NewerTag(text);
	Asset asset = FindAsset(text, ending);
	if (tag.empty() || asset.url.empty() || !AskUpdate(tag)) return false;

	bool ok;
	{
		UpdateNote note("Updating Jet2 to " + tag + "...");
		std::string archive = (work / "release.tar.gz").string();
		ok = Download(asset.url, archive, 1800, [&] {
			std::error_code e;
			auto here = fs::file_size(archive, e);
			note.Show(e || asset.size <= 0 ? 0 : (float)here / asset.size);
		});
		note.Show(1);
		ok = ok && (asset.digest.empty() || Sha256Of(archive) == asset.digest.substr(7));
		ok = ok && RunTool({ "tar", "-xzf", archive, "-C", work.string() }, [&] { note.Show(1); }) == 0;
		fs::path from = work / "Jet2";
		ok = ok && fs::exists(from / program, error);
		if (ok) {
			// the folders first, the programs last: one that cannot be put leaves this version to start
			std::vector<fs::path> folders, files;
			for (auto & entry : fs::directory_iterator(from, error))
				(entry.is_directory(error) && entry.path().extension() != ".app" ? folders : files).push_back(entry.path());
			folders.insert(folders.end(), files.begin(), files.end());
			for (const fs::path & each : folders)
				ok = ok && PutInPlace(each, fs::path(root) / each.filename(), work / "old" / each.filename());
		}
	}
	if (!ok) {
		MessageBoxW(nullptr, L"The update could not be installed; starting this version.", L"Jet2", MB_ICONWARNING);
		return false;
	}
#ifdef __APPLE__
	return RunTool({ "/usr/bin/open", "-n", root + "Jet2.app" }) == 0;
#else
	std::string launcher = root + program;
	if (chdir(root.c_str())) {}
	char * argv[] = { launcher.data(), nullptr };
	pid_t pid;
	return posix_spawn(&pid, launcher.c_str(), nullptr, nullptr, argv, environ) == 0;
#endif
}
#else
// Android: the release is the app itself (Jet2-vV-android.apk), which the launcher's activity fetches and hands to the
// system to install over this one (LauncherActivity.java's update); the system asks the player, and the app ends as it
// is replaced. An app the desktop launcher made, with the player's game in it, is signed with the player's own key
// (launch/apk.h), which no release is: it is made again there, and here the player is only told.
static jvalue CallActivity(const char * method, const char * signature, const std::string * word = nullptr, const std::string * second = nullptr, jlong number = 0) {
	JNIEnv * env = (JNIEnv *)SDL_GetAndroidJNIEnv();
	jobject activity = (jobject)SDL_GetAndroidActivity();
	jclass type = env->GetObjectClass(activity);
	jmethodID id = env->GetMethodID(type, method, signature);
	jstring a = word ? env->NewStringUTF(word->c_str()) : nullptr, b = second ? env->NewStringUTF(second->c_str()) : nullptr;
	jvalue result = {};
	char returns = strrchr(signature, ')')[1];
	if (returns == 'Z') result.z = second ? env->CallBooleanMethod(activity, id, a, b, number) : env->CallBooleanMethod(activity, id);
	else result.l = env->CallObjectMethod(activity, id, a);
	if (env->ExceptionCheck()) env->ExceptionClear(), result = {};
	if (a) env->DeleteLocalRef(a);
	if (b) env->DeleteLocalRef(b);
	env->DeleteLocalRef(type);
	env->DeleteLocalRef(activity);
	return result;
}

// (never true: the launcher goes on as the system asks the player, and ends when the app is replaced)
static bool Update() {
	if (strchr(JET2_VERSION, '-')) return false;
	std::string address = LATEST, text;
	if (jstring answer = (jstring)CallActivity("fetch", "(Ljava/lang/String;)Ljava/lang/String;", &address).l) {
		JNIEnv * env = (JNIEnv *)SDL_GetAndroidJNIEnv();
		const char * chars = env->GetStringUTFChars(answer, nullptr);
		if (chars) text = chars, env->ReleaseStringUTFChars(answer, chars);
		env->DeleteLocalRef(answer);
	}
	std::string tag = NewerTag(text);
	Asset asset = FindAsset(text, "-android.apk");
	if (tag.empty() || asset.url.empty()) return false;
	if (CallActivity("packedGame", "()Z").z) {
		MessageBoxW(nullptr, Wide(("Jet2 " + tag + " is out (you have v" JET2_VERSION ").\n\nThis app was made with your game in it: update Jet2 on your "
		            "computer, press Make Android App there and install the app it makes.").c_str()).c_str(), L"New update!", MB_ICONINFORMATION);
		return false;
	}
	if (!AskUpdate(tag)) return false;
	if (!CallActivity("update", "(Ljava/lang/String;Ljava/lang/String;J)Z", &asset.url, &tag, (jlong)asset.size).z)
		MessageBoxW(nullptr, L"The update could not be installed; starting this version.", L"Jet2", MB_ICONWARNING);
	return false;
}
#endif

// The window. It looks like the game's load and save screen: a yellow and orange ground, black bars with white text,
// and a teal box with a black edge that holds the settings, in the game's text font (its two pages in hd/, laid out
// as JSRF/Hud/CTextRenderer.cpp lays text out). Everything is drawn by hand into one bitmap, in units of 1/96 inch
// scaled to the display. The settings are in pages (Game, Display, Graphics, Controls), a row each. The mouse, the
// keyboard (arrows, Space, Enter plays) and a pad (D-pad, A, LB and RB the pages, Start plays) all work it. The
// settings are written to jsrf.ini by Play and as the window closes.
#ifdef _WIN32
using namespace Gdiplus;
#endif

// The window is one size, 1280 x 800 at the display's scale (W x H of the units drawn in, a unit 4/3 of a pixel), whatever
// page it shows: the box is as tall as the tallest page (Controls) needs, with MARGIN of the ground around what it holds
static const float W = 960, H = 600, MARGIN = 12;
static const int WINDOW_W = 1280, WINDOW_H = 800;
// the load screen's colours: its ground, its bars and text, its message box, a slot not chosen
static const uint32_t YELLOW = 0xFFBE00, ORANGE = 0xEE9D00, BAND = 0xF8AE00, BLACK = 0x000000, WHITE = 0xFFFFFF, GREY = 0x8C8C8C,
                      TEAL = 0x009B9E, DEEP = 0x004E3E;
static const float BOX_X = MARGIN, BOX_Y = 44, BOX_W = W - 2 * MARGIN, EDGE = 7;   // the box of the settings, and its black edge
static const float ROW_Y = BOX_Y + 16, ROW_PITCH = 31;   // a page's rows
// the Controls page: its list's rows, and the row under them (Reset Controls)
static const int CONTROL_ROWS = 23;
static const float CONTROL_TOP = BOX_Y + 29, CONTROL_PITCH = 18, CONTROL_RESET = CONTROL_TOP + CONTROL_ROWS * CONTROL_PITCH + 6, CONTROL_RESET_PITCH = 22;
static const float PLAY_GAP = 10, PLAY_H = 44;   // the Play bar under the box
static const float BOX_H = H - BOX_Y - PLAY_GAP - PLAY_H - MARGIN;

// What the window shows, each an index into its list (s_modes, s_logics, ...) or 0 and 1
static struct Settings {
	int resolution, fullscreen, logic, vsync, hdr, msaa, scale, anisotropy, draw, objects, fog,
	    camera, mouseSens, stickSens, stickDead, start, character, language, output, customMusic,
	    musicVolume, effectVolume, musicShuffle,   // the volumes in steps of 5%
	    bars, touch, xboxDsp;
} s_set;
// The anti-aliasing list's last entry, after the MSAA ones: the temporal anti-aliasing, DLAA on Windows (an RTX card)
// and MetalFX on a Mac, whose GPUs have 4x MSAA at the most, so it stands where 8x is elsewhere, as in the game's
// own settings
#ifdef __APPLE__
static const int DLAA = (int)std::size(s_samples) - 1;
#else
static const int DLAA = (int)std::size(s_samples);
#endif

enum { PAGE_GAME, PAGE_GRAPHICS, PAGE_CONTROLS, PAGE_LINK, PAGES };
static const wchar_t * s_pageNames[PAGES] = { L"Game", L"Display", L"Controls", L"Link" };
enum { IT_START = 1, IT_CHARACTER, IT_MSAA, IT_RESET, IT_LOOK, IT_SENS };
// A row: a value of a list of them, or (no value) something to press. gap: space above it, between groups.
struct Item {
	const wchar_t * name; int * value; int count; std::wstring (*text)(int); int id; float gap;
};
static std::vector<Item> s_pages[PAGES];

// The Controls page: the keys of each of the game's controls, two at most, and which of the pad's buttons is
// each of the game's (host/input.cpp). A box is clicked, then the key, the mouse's button or the pad's button pressed.
static int s_controlKeys[pads::CONTROLS][2], s_controlPad[pads::BUTTONS];
static int s_waitRow = -1, s_waitColumn;   // the box waiting: columns 0 and 1 a key, 2 a button of the pad
static uint16_t s_padBefore = 0xFFFF;

static HWND s_window;
static float s_scale = 1;
#ifdef _WIN32
static HDC s_memory;           // the window's picture
#else
static bool s_dirty = true;    // drawn again before the next frame is shown
static float s_density = 1;    // pixels of the window to SDL's unit
#endif
static uint32_t * s_pixels;
static int s_width, s_height;
static int s_page, s_focus = -1;
static int s_drop = -1, s_dropPick, s_dropScroll, s_dropRows;   // the open list: its row, the entry lit, the first shown
static float s_dropWidth, s_trackY, s_trackH;
static bool s_dragging;
static float s_rowY[16];       // where each row was last drawn: where its list opens
static bool s_haveGame, s_forceSetup, s_unpacking, s_playWhenUnpacked;
static int s_progress;         // of the unpacking, in tenths of a percent
static bool s_encoding, s_playWhenEncoded;   // the custom music is being encoded; Play was pressed meanwhile
static int s_musicProgress;                  // its progress, in tenths of a percent
static std::vector<std::wstring> s_musicFailed;   // songs that could not be encoded, not tried again
static std::wstring s_disc;    // the disc image found beside the launcher
// What the mouse can press, as last drawn, the later over the earlier; from s_modal on while a list is open
enum { A_NONE, A_TAB, A_PLAY, A_ROW, A_PREV, A_NEXT, A_ROW_END, A_PICK, A_CLOSE, A_SCROLL, A_CELL, A_SETUP, A_APP, A_LINK };
struct Hot { float x, y, w, h; int action, a, b; };
static std::vector<Hot> s_hots;
static size_t s_modal;
static Hot s_hover;
static float s_mouseX = -1, s_mouseY = -1;

static std::wstring Number(const wchar_t * format, int a, int b = 0) {
	wchar_t text[64];
	swprintf(text, 64, format, a, b);
	return text;
}
static std::wstring OnOff(int i) { return i ? L"On" : L"Off"; }
// The touch controls while a gamepad is connected: back at a touch of the screen, or not at all
[[maybe_unused]] static std::wstring TouchText(int i) { return i ? L"On" : L"Off With A Gamepad"; }
static std::wstring CustomMusicText(int i) { return i == 2 ? L"Only" : i == 1 ? L"Mixed" : L"Off"; }
// What the sound is made for, as host/sound.cpp's Output has them: whatever the system's device is, headphones,
// two speakers, or speakers about the listener. After them, where jsrf.ini has it, the player's own speakers
// (speakers=custom).
static const struct { const char * word; const wchar_t * name; } s_outputs[] = {
	{ "auto", L"Auto" }, { "headphones", L"Headphones" }, { "stereo", L"Stereo Speakers" }, { "5.1", L"5.1" }, { "7.1", L"7.1" },
};
static const int OUTPUTS = (int)std::size(s_outputs);
static bool s_ownSpeakers;   // jsrf.ini came with speakers=custom: the list has it too
static std::wstring OutputText(int i) { return i >= 0 && i < OUTPUTS ? s_outputs[i].name : L"Custom"; }
static std::wstring VolumeText(int i) { return Number(L"%d%%", i * 5); }
static std::wstring ShuffleText(int i) { return i == 2 ? L"Shuffle All Music" : i == 1 ? L"Shuffle Chapter Music" : L"Normal"; }
static std::wstring ResolutionText(int i) {
	bool desktop = s_modes[i].first == GetSystemMetrics(SM_CXSCREEN) && s_modes[i].second == GetSystemMetrics(SM_CYSCREEN);
	std::wstring text = Number(L"%d x %d", s_modes[i].first, s_modes[i].second);
	if (const char * shape = modes::ShapeOf(s_modes[i].first, s_modes[i].second)) text += L"  " + std::wstring(shape, shape + strlen(shape));
	return desktop ? text + L"  (desktop)" : text;
}
static std::wstring LogicText(int i) { return Number(s_logics[i] == 60 ? L"%d Hz  (original)" : L"%d Hz", s_logics[i]); }
static std::wstring MsaaText(int i) {
#ifdef __APPLE__
	if (i == DLAA) return L"MetalFX";
#endif
	return i == DLAA ? L"DLAA" : i == 0 ? L"Off" : Number(L"%dx MSAA", s_samples[i]); }
// Freelook, jsrf.ini's freelook and camerarecenter in one: Off (the Xbox's camera, freelook=0), On (the right stick
// and the mouse turn it, and the game takes it back when it is left alone), or On (No Recentering), where it stays
// where it was put (camerarecenter=0)
static std::wstring CameraText(int i) {
	static const wchar_t * const names[3] = { L"Off", L"On", L"On (No Recentering)" };
	return names[i < 0 ? 0 : i > 2 ? 2 : i];
}
static std::wstring MouseSensText(int i) { return Number(L"%d%%", i + 1); }
static std::wstring StickSensText(int i) { return Number(L"%d%%", 10 + i * 5); }   // 10 to 400 in fives
static std::wstring StickDeadText(int i) { return Number(L"%d%%", i); }
static std::wstring ScaleText(int i) { return Number(s_scales[i] == 100 ? L"%d%%  (native)" : L"%d%%", s_scales[i]); }
static std::wstring AnisotropyText(int i) { return i == 0 ? L"Off" : Number(L"%dx", s_anisotropies[i]); }
// A distance in the game's units, the first of the list the original's: 5000  (original), 10000, ...
static std::wstring Times(const int * table, int i) {
	return Number(i == 0 ? L"%d  (original)" : L"%d", table[i]);
}
static std::wstring DrawTimes(int i) { return Times(s_draws, i); }
static std::wstring ObjectTimes(int i) { return Times(s_objects, i); }
static std::wstring StartText(int i) { return i < STARTS ? s_starts[i].name : s_missions[i - STARTS].name; }
static std::wstring CharacterText(int i) { return s_characters[i]; }
static std::wstring LanguageText(int i) {
	int language = s_languagesHere[i];
	return std::wstring(s_languages[language].name) + (language >= 2 && !s_european ? L" (partial)" : L"");
}

// The pages' rows, as the disc has them
static void BuildPages() {
	s_pages[PAGE_GAME] = {
		{ L"Start In", &s_set.start, STARTS + (int)s_missions.size(), StartText, IT_START, 12 },
		{ L"Character", &s_set.character, (int)std::size(s_characters), CharacterText, IT_CHARACTER },
		{ L"Language", &s_set.language, (int)s_languagesHere.size(), LanguageText },
		{ L"Stick Dead Zone", &s_set.stickDead, 61, StickDeadText },   // both sticks'
		{ L"Freelook", &s_set.camera, 3, CameraText, 0, 12 },
		{ L"Mouse Sensitivity", &s_set.mouseSens, SENS_MOST, MouseSensText, IT_SENS },
		{ L"Stick Sensitivity", &s_set.stickSens, 79, StickSensText, IT_LOOK },
#ifdef __ANDROID__
		{ L"Touch Controls", &s_set.touch, 2, TouchText },   // with a gamepad connected
#endif
		{ L"Sound Output", &s_set.output, OUTPUTS + s_ownSpeakers, OutputText, 0, 12 },
		{ L"Xbox DSP", &s_set.xboxDsp, 2, OnOff },
		{ L"Music Volume", &s_set.musicVolume, 21, VolumeText },   // the game's own sound settings
		{ L"Effect Volume", &s_set.effectVolume, 21, VolumeText },
		{ L"Music Shuffle", &s_set.musicShuffle, 3, ShuffleText },
		{ L"Custom Music", &s_set.customMusic, 3, CustomMusicText },   // the songs in custom/music, beside the game
	};
	s_pages[PAGE_GRAPHICS] = {
		{ L"Fullscreen", &s_set.fullscreen, 2, OnOff },
		{ L"Screen Resolution", &s_set.resolution, (int)s_modes.size(), ResolutionText },
		{ L"Render Scale", &s_set.scale, (int)std::size(s_scales), ScaleText },
		{ L"Update Rate", &s_set.logic, (int)std::size(s_logics), LogicText },
		{ L"VSync", &s_set.vsync, 2, OnOff },
		{ L"HDR", &s_set.hdr, 2, OnOff },
		{ L"Anti-aliasing", &s_set.msaa, DLAA, MsaaText, IT_MSAA, 12 },   // (the list ends before DLAA: not offered for now)
		{ L"Anisotropic Filtering", &s_set.anisotropy, ANISOTROPIES, AnisotropyText },
		{ L"Draw Distance", &s_set.draw, DRAWS, DrawTimes },
		{ L"Object Draw Distance", &s_set.objects, OBJECTS, ObjectTimes },
		{ L"Fog", &s_set.fog, 2, OnOff },
		{ L"Cutscene Bars", &s_set.bars, 2, OnOff },
	};
	s_pages[PAGE_CONTROLS] = {
		{ L"Reset Controls", nullptr, 0, nullptr, IT_RESET },
	};
}

static std::vector<Item> & Items() { return s_pages[s_page]; }

// Whether a row can't be changed now: the mouse's and the stick's settings with freelook off, or the character with no
// stage to start in
static bool Locked(const Item & item) {
	if ((item.id == IT_LOOK || item.id == IT_SENS) && s_set.camera == 0) return true;   // the mouse's and the stick's settings are freelook's
	return item.id == IT_CHARACTER && s_set.start < START_STAGES;
}

// What a row shows: its value
static int Shown(const Item & item) {
	if (!item.value) return 0;
	int value = *item.value;
	return value >= 0 && value < item.count ? value : 0;
}

static void Redraw() {
#ifdef _WIN32
	InvalidateRect(s_window, nullptr, FALSE);
#else
	s_dirty = true;
#endif
}

// The mouse's sensitivity is typed: a click on its row (or Space) begins a number, the digits are its percent, Enter or
// a click elsewhere takes it and Esc leaves the old one. The arrows still step it by one.
static int s_typeRow = -1;
static std::wstring s_typed;
static void Set(struct Item & item, int value);
static void CommitTyped();

static void DefaultControls() {
	memcpy(s_controlKeys, pads::DEFAULT_KEYS, sizeof s_controlKeys);
	for (int i = 0; i < pads::BUTTONS; i++) s_controlPad[i] = i;
}

static void CloseDrop() {
	s_drop = -1;
	s_dragging = false;
}

// A row's new value.
static void Set(Item & item, int value) {
	if (Locked(item) || !item.value || value < 0 || value >= item.count) return;
	*item.value = value;
}

static void CommitTyped() {
	if (s_typeRow < 0) return;
	int row = s_typeRow;
	s_typeRow = -1;
	std::vector<Item> & items = s_pages[PAGE_GAME];
	if (s_typed.empty() || row >= (int)items.size()) return;
	int percent = _wtoi(s_typed.c_str());
	Set(items[row], (percent < 1 ? 1 : percent > SENS_MOST ? SENS_MOST : percent) - 1);
}

// ---- the game's text font
// Its two pages (12 by 7 cells of 21 by 34 texels on a 256 texel page, white with the letter in the alpha), from hd/,
// where the release has them redrawn large. A character's cell is its place in ASCII from '!', which has no backslash
// and ends at 'z'. Most characters are their whole cell wide; the narrow ones below start at a texel of the page and
// have a width (g_latinWidths). Text is drawn at 0.76 of the cell, each character 4 units closer than its width, and a
// space is 0.532 of a cell (CTextRenderer::LayOut). Without hd/, the text is Windows' own.
static std::vector<BYTE> s_sheet[2];
static int s_sheetSide;
struct Face { int cell, side; std::vector<BYTE> alpha[2]; };   // the pages at one size: cell pixels a cell's height
static std::vector<Face> s_faces;
static const struct { wchar_t code; short start, width; } s_narrow[] = {
	{ 33, 4, 13 }, { 39, 129, 11 }, { 49, 89, 14 }, { 58, 25, 13 }, { 59, 46, 13 }, { 73, 88, 13 }, { 102, 170, 19 },
	{ 105, 235, 13 }, { 106, 1, 17 }, { 108, 46, 13 },
	{ 44, 232, 12 }, { 46, 22, 12 } };   // and here the comma and the full stop, a whole cell wide in the game: 4. 4x

static bool LoadFont() {
	static const wchar_t * names[2] = { L"6fd1bba934f5c9ee", L"ba8795473a6be39d" };
	for (int page = 0; page < 2; page++) {
		WIN32_FIND_DATAW found;
		HANDLE search = FindFirstFileW((s_folder + L"hd\\" + names[page] + L"*.png").c_str(), &found);
		if (search == INVALID_HANDLE_VALUE) return false;
		FindClose(search);
#ifdef _WIN32
		Bitmap image((s_folder + L"hd\\" + found.cFileName).c_str());
		int side = (int)image.GetWidth();
		if (image.GetLastStatus() != Ok || side < 256 || side != (int)image.GetHeight() || (page && side != s_sheetSide)) return false;
		BitmapData data;
		Rect all(0, 0, side, side);
		if (image.LockBits(&all, ImageLockModeRead, PixelFormat32bppARGB, &data) != Ok) return false;
		s_sheet[page].resize((size_t)side * side);
		for (int y = 0; y < side; y++) {
			const BYTE * row = (const BYTE *)data.Scan0 + y * data.Stride;
			for (int x = 0; x < side; x++) s_sheet[page][(size_t)y * side + x] = row[x * 4 + 3];
		}
		image.UnlockBits(&data);
#else
		uint32_t * bgra = nullptr;
		UINT width = 0, height = 0;
		if (!HostPngLoad((s_folder + L"hd\\" + found.cFileName).c_str(), &bgra, &width, &height)) return false;
		int side = (int)width;
		bool fits = side >= 256 && side == (int)height && !(page && side != s_sheetSide);
		if (fits) {
			s_sheet[page].resize((size_t)side * side);
			for (size_t i = 0; i < (size_t)side * side; i++) s_sheet[page][i] = (BYTE)(bgra[i] >> 24);
		}
		free(bgra);
		if (!fits) return false;
#endif
		s_sheetSide = side;
	}
	return true;
}

// The pages shrunk to a size, each pixel the mean of the page under it
static Face & FaceOf(int cell) {
	for (Face & face : s_faces) if (face.cell == cell) return face;
	Face face;
	face.cell = cell;
	double k = cell * 256.0 / (34.0 * s_sheetSide);   // pixels of the face a pixel of the page
	face.side = (int)ceil(s_sheetSide * k);
	std::vector<int> from(face.side + 1);
	for (int i = 0; i <= face.side; i++) from[i] = (std::min)(s_sheetSide, (int)(i / k + 0.5));
	for (int page = 0; page < 2; page++) {
		face.alpha[page].resize((size_t)face.side * face.side);
		for (int y = 0; y < face.side; y++) {
			int y0 = from[y], y1 = (std::max)(y0 + 1, from[y + 1]);
			for (int x = 0; x < face.side; x++) {
				int x0 = from[x], x1 = (std::max)(x0 + 1, from[x + 1]), sum = 0, count = 0;
				for (int sy = y0; sy < y1 && sy < s_sheetSide; sy++)
					for (int sx = x0; sx < x1 && sx < s_sheetSide; sx++) sum += s_sheet[page][(size_t)sy * s_sheetSide + sx], count++;
				face.alpha[page][(size_t)y * face.side + x] = count ? (BYTE)(sum / count) : 0;
			}
		}
	}
	s_faces.push_back(std::move(face));
	return s_faces.back();
}

#ifdef _WIN32
static HFONT WindowsFont(int cell) {
	static std::vector<std::pair<int, HFONT>> fonts;
	for (auto & f : fonts) if (f.first == cell) return f.second;
	HFONT font = CreateFontW(-cell * 7 / 10, 0, 0, 0, FW_SEMIBOLD, TRUE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
	fonts.push_back({ cell, font });
	return font;
}
#endif

static uint32_t Mix(uint32_t under, uint32_t over, int alpha) {   // alpha of 256
	uint32_t rb = ((under & 0xFF00FF) * (256 - alpha) + (over & 0xFF00FF) * alpha) >> 8 & 0xFF00FF;
	uint32_t g = ((under & 0x00FF00) * (256 - alpha) + (over & 0x00FF00) * alpha) >> 8 & 0x00FF00;
	return rb | g;
}

// A line of text in the window's pixels from (x, y), cell pixels a cell's height; returns its width. Not drawn if
// alpha is 0 (its width alone).
static float Line(const std::wstring & text, float x, int y, int cell, uint32_t colour, int alpha) {
	if (s_sheet[0].empty()) {
#ifndef _WIN32
		return 0;   // (never: the other systems' launcher does not start without hd's font)
#else
		HGDIOBJ before = SelectObject(s_memory, WindowsFont(cell));
		SIZE size = {};
		GetTextExtentPoint32W(s_memory, text.c_str(), (int)text.size(), &size);
		if (alpha) {
			uint32_t c = Mix(s_pixels[(size_t)(std::min)(s_height - 1, (std::max)(0, y)) * s_width + (std::min)(s_width - 1, (std::max)(0, (int)x))], colour, alpha);
			SetBkMode(s_memory, TRANSPARENT);
			SetTextColor(s_memory, RGB(c >> 16 & 255, c >> 8 & 255, c & 255));
			TextOutW(s_memory, (int)x, y + cell / 8, text.c_str(), (int)text.size());
		}
		SelectObject(s_memory, before);
		return (float)size.cx;
#endif
	}
	const Face & face = FaceOf(cell);
	float texel = cell / 34.0f, unit = cell / (34 * 0.76f), pen = x;
	for (wchar_t c : text) {
		if (c == L' ') { pen += 21 * 0.532f * unit; continue; }
		if (c < 0x21 || c > 0x7A || c == L'\\') c = L'?';
		int glyph = c - 0x21 - (c > L'\\'), page = glyph / 84, row = glyph % 84 / 12, column = glyph % 12;
		float start = column * 21.f, width = 21;
		for (auto & n : s_narrow) if (n.code == c) start = n.start, width = n.width;
		if (alpha) {
			int sx = (int)(start * texel + 0.5f), sy = row * cell, dx = (int)(pen + 0.5f), wide = (int)ceilf(width * texel);
			for (int j = 0; j < cell; j++) {
				int py = y + j;
				if (py < 0 || py >= s_height) continue;
				const BYTE * from = &face.alpha[page][(size_t)(sy + j) * face.side];
				uint32_t * to = s_pixels + (size_t)py * s_width;
				for (int i = 0; i < wide; i++) {
					int px = dx + i, a = sx + i < face.side ? from[sx + i] : 0;
					if (a && px >= 0 && px < s_width) to[px] = Mix(to[px], colour, (a * alpha + 128) >> 8);
				}
			}
		}
		pen += width * texel - 4 * unit;
	}
	return pen - x + (text.empty() ? 0 : 4 * unit - 3 * texel);   // the last character's own width, less its cell's empty edge
}

// ---- drawing, in the window's units

static int Cell(float size) { return (int)(size * s_scale + 0.5f); }

static float Width(const std::wstring & text, float size) { return Line(text, 0, 0, Cell(size), 0, 0) / s_scale; }

// Text from (x, y), its cell's height size: align 0 from x, 1 centred on it, 2 ending at it. Cut to limit wide, if
// one is given, with dots. Returns its width.
static float Text(std::wstring text, float x, float y, float size, uint32_t colour = BLACK, float alpha = 1, int align = 0, float limit = 0) {
	float width = Width(text, size);
	if (limit > 0 && width > limit) {
		while (!text.empty() && Width(text + L"...", size) > limit) text.pop_back();
		text += L"...";
		width = Width(text, size);
	}
	if (align) x -= align == 1 ? width / 2 : width;
	Line(text, x * s_scale, (int)(y * s_scale + 0.5f), Cell(size), colour, (int)(alpha * 256));
	return width;
}

static void Fill(float x, float y, float w, float h, uint32_t colour, float alpha = 1) {
	int x0 = (std::max)(0, (int)(x * s_scale + 0.5f)), x1 = (std::min)(s_width, (int)((x + w) * s_scale + 0.5f));
	int y0 = (std::max)(0, (int)(y * s_scale + 0.5f)), y1 = (std::min)(s_height, (int)((y + h) * s_scale + 0.5f));
	if (x1 <= x0 && w > 0) x1 = (std::min)(s_width, x0 + 1);   // a hairline is a pixel at least
	if (y1 <= y0 && h > 0) y1 = (std::min)(s_height, y0 + 1);
	for (int py = y0; py < y1; py++)
		for (int px = x0; px < x1; px++) s_pixels[(size_t)py * s_width + px] = Mix(s_pixels[(size_t)py * s_width + px], colour, (int)(alpha * 256));
}

// Something the mouse can press; true while the mouse is on it
static bool Hit(float x, float y, float w, float h, int action, int a = 0, int b = 0) {
	s_hots.push_back({ x, y, w, h, action, a, b });
	return s_hover.action == action && s_hover.a == a && s_hover.b == b;
}

static int HoverRow() { return s_drop < 0 && s_hover.action >= A_ROW && s_hover.action < A_ROW_END ? s_hover.a : -1; }

// The row that is lit: the one under the mouse, else the one chosen with the keys
// (not on the Controls page while the mouse is among the keys' boxes: its one row, Reset Controls, is below them)
static int Chosen() { return s_drop >= 0 ? s_drop : s_page == PAGE_CONTROLS && s_mouseY > BOX_Y && s_mouseY < CONTROL_RESET ? (HoverRow() >= 0 ? HoverRow() : -1) : HoverRow() >= 0 ? HoverRow() : s_hover.action == A_NONE || s_hover.action == A_PLAY ? s_focus : -1; }

// The ground: the load screen's yellow over orange, the orange bars along its top
static void DrawGround() {
	float low = BOX_Y + BOX_H + PLAY_GAP / 2, turn = (std::min)(250.f, low * 0.45f);
	Fill(0, 0, W, H, ORANGE);
	Fill(0, 0, W - 52, turn, YELLOW);
	Fill(172, turn, W - 224, low - turn, YELLOW);
	static const float bars[][2] = { { 96, 30 }, { 236, 5 }, { 451, 55 }, { 520, 25 } };
	for (auto & bar : bars) Fill(bar[0], 0, bar[1], 8, ORANGE);
}

// The black bar across the top, a block and two slivers before it as on the load screen, with what it says in white
static const float BAR_Y = MARGIN;
static float DrawBar() {
	Fill(12, BAR_Y, 42, 24, BLACK);
	Fill(62, BAR_Y, 4, 24, BLACK);
	Fill(70, BAR_Y, 10, 24, BLACK);
	Fill(88, BAR_Y, W - 250, 24, BLACK);
	return 96;
}

// The pages' names in the bar, the one shown white
static void DrawTabs() {
	float x = DrawBar();
	for (int i = 0; i < PAGES; i++) {
		float width = Width(s_pageNames[i], 22);
		bool hot = Hit(x - 10, BAR_Y - 4, width + 20, 32, A_TAB, i);
		Text(s_pageNames[i], x, BAR_Y + 1, 22, hot ? YELLOW : i == s_page ? WHITE : GREY);
		x += width + 24;
	}
}

// A box as the load screen's message box: teal, with a black edge
static void Box(float x, float y, float w, float h) {
	Fill(x, y, w, h, BLACK);
	Fill(x + EDGE, y + EDGE, w - 2 * EDGE, h - 2 * EDGE, TEAL);
}

// A page's rows: the name, the value after it; the chosen one white on a black band, with arrows either side of
// its value
struct Column { float x, value, y, pitch, size, right, band, bandWidth; };
static const Column s_column = { 38, 470, ROW_Y, ROW_PITCH, 27, W - 28, BOX_X + EDGE, BOX_W - 2 * EDGE },
                    s_controlColumn = { 30, 272, CONTROL_RESET, CONTROL_RESET_PITCH, 18, W - 28, BOX_X + EDGE, BOX_W - 2 * EDGE };

static void DrawRows(const Column & c) {
	std::vector<Item> & items = Items();
	float y = c.y;
	int chosen = Chosen();
	for (int i = 0; i < (int)items.size(); i++) {
		Item & item = items[i];
		y += item.gap;
		if (i < (int)std::size(s_rowY)) s_rowY[i] = y;
		bool locked = Locked(item), on = chosen == i;
		uint32_t colour = on ? WHITE : BLACK;
		float alpha = locked ? 0.4f : 1, top = y + (c.pitch - c.size) / 2;
		Hit(c.band, y, c.bandWidth, c.pitch, A_ROW, i);
		if (on) Fill(c.band, y, c.bandWidth, c.pitch, BLACK);
		Text(item.name, c.x, top, c.size, colour, alpha);
		if (item.value) {
			int value = Shown(item);
			bool typing = s_typeRow == i && s_page == PAGE_GAME;
			float width = Text(typing ? s_typed + L"_" : item.text(value), c.value, top, c.size, typing ? YELLOW : colour, alpha, 0, c.right - c.value - c.size);
			if (on && !locked && s_drop < 0 && !typing) {
				float left = c.value - c.size * 0.9f, right = c.value + width + c.size * 0.3f;
				bool down = Hit(left - 4, y, c.size * 0.9f, c.pitch, A_PREV, i), up = Hit(right - 4, y, c.size * 0.9f, c.pitch, A_NEXT, i);
				Text(L"<", left, top, c.size, down ? YELLOW : WHITE, value > 0 ? 1 : 0.35f);
				Text(L">", right, top, c.size, up ? YELLOW : WHITE, value < item.count - 1 ? 1 : 0.35f);
			}
		}
		y += c.pitch;
	}
}

static void DrawCell(float x, float y, float width, int row, int column, const std::wstring & text, bool locked) {
	bool waiting = s_waitRow == row && s_waitColumn == column, hot = !locked && Hit(x - 4, y, width, 17.5f, A_CELL, row, column);
	if (waiting || hot) Fill(x - 4, y, width, 17.5f, BLACK);
	Text(waiting ? L"Press..." : text, x, y, 18, waiting ? YELLOW : hot ? WHITE : BLACK, locked || (text == L"-" && !waiting && !hot) ? 0.4f : 1, 0, width - 6);
}

// The Controls page: one list, a row an action: what it does, the controller's button that does it (set by
// pressing one; the sticks are the sticks), and its two keys (a key, or a button of the mouse).
static const wchar_t * const s_actions[pads::CONTROLS] = {
	L"Jump", L"Boost", L"Trick 1", L"Trick 2", L"Free Camera", L"Hide HUD", L"Center Camera", L"Spray", L"Back", L"Pause",
	L"Shuffle", L"Right Stick Click", L"D-Pad Up", L"D-Pad Down", L"D-Pad Left", L"D-Pad Right",
	L"Move Forward", L"Move Back", L"Move Left", L"Move Right", L"Camera Up", L"Camera Down", L"Camera Left", L"Camera Right" };
static const wchar_t * const s_stickNames[pads::CONTROLS - pads::BUTTONS] = {
	L"Left stick up", L"Left stick down", L"Left stick left", L"Left stick right",
	L"Right stick up", L"Right stick down", L"Right stick left", L"Right stick right" };
// The rows, in the list's order, what matters most first: moving, the moves, the camera, then the menus' buttons and
// at the bottom those the game does little or nothing with in play
static const int s_controlRows[] = {
	pads::MOVE_UP, pads::MOVE_DOWN, pads::MOVE_LEFT, pads::MOVE_RIGHT,
	pads::A, pads::B, pads::X, pads::Y, pads::RT, pads::L3, pads::LT,
	pads::LOOK_UP, pads::LOOK_DOWN, pads::LOOK_LEFT, pads::LOOK_RIGHT, pads::LB, pads::START,
	pads::UP, pads::DOWN, pads::LEFT, pads::RIGHT, pads::BACK, pads::RB };   // not the right stick's click: the game has nothing on it (a pad's can still be given an action)

static_assert(std::size(s_controlRows) == CONTROL_ROWS, "the Controls page's height is CONTROL_ROWS rows");

static void DrawControls() {
	static const struct { const wchar_t * text; float x; } heads[] = {
		{ L"Action", 30 }, { L"Controller", 290 }, { L"Key", 520 }, { L"2nd Key", 730 } };
	for (auto & h : heads) Text(h.text, h.x, BOX_Y + 10, 15, BLACK, 0.55f);
	for (int n = 0; n < (int)std::size(s_controlRows); n++) {
		int i = s_controlRows[n];
		float y = CONTROL_TOP + n * CONTROL_PITCH;
		Text(s_actions[i], 30, y, 18, BLACK, 1, 0, 250);
		if (i < pads::BUTTONS) DrawCell(290, y, 220, i, 2, pads::BUTTON_NAMES[s_controlPad[i]], false);
		else Text(s_stickNames[i - pads::BUTTONS], 290, y, 18, BLACK, 0.4f, 0, 214);
		for (int column = 0; column < 2; column++)
			DrawCell(520.f + column * 210, y, 200, i, column, KeyName(s_controlKeys[i][column]), false);
	}
	DrawRows(s_controlColumn);
}

// ---- the Link page: the player's other devices
//
// A player is the key their game keeps (save/online.key), and a device that has another's key is that player: the
// story's saves and the player of the online world are then the same on both, and the game sees to it by itself
// (host/sync.cpp, host/online.cpp). The page is where the key goes from one device to another, once: Get a Code on the
// device played on shows eight digits the world's server gives for its key, good for ten minutes, and the digits
// typed here on the other device bring that key to it (host/vault.h; the key this device had is kept beside it,
// online.key.old). Nothing else is asked, and nobody has to play online.
enum { WM_LINK_DONE = WM_APP + 8 };
enum { LINK_KEYS = 11, LINK_DELETE = 10 };   // the digits' buttons, 1 to 9 and 0, and the one that takes the last back
static std::wstring s_linkCode;      // this device's code, as the server gave it,
static double s_linkUntil;           // and when it is good no more (vault::Clock)
static std::wstring s_linkTyped;     // the digits of another device's
static int s_linkBusy;               // LINK_MAKE or LINK_TAKE while the server is asked
static std::wstring s_linkSaid;      // how the last of either went
static bool s_linkGood;
static int s_linkFocus = -1;         // what the keys and the pad chose: 0 Get a Code, 1 and up the digits' buttons
struct LinkJob { HWND window; int op; std::string server, key, code; std::wstring path; };
struct LinkDone { int op, result, seconds; std::string code; };

static LinkDone * LinkRun(LinkJob * job) {
	auto * done = new LinkDone{ job->op, 0, 0, "" };
	uint8_t secret[32], mine[32];
	vault::Session session;
	if (job->op == wire::LINK_MAKE) {
		if (!vault::ReadSecret(job->path, secret, true)) done->result = -2;
		else if (session.Open(job->server, job->key)) done->result = vault::LinkMake(session, secret, done->code, done->seconds);
	} else {
		bool had = vault::ReadSecret(job->path, mine, false);
		if (session.Open(job->server, job->key)) done->result = vault::LinkTake(session, job->code, secret);
		if (done->result == 1) {
			if (had && !crypto_verify32(mine, secret)) done->result = 2;   // (this device is that player already)
			else if (!vault::KeepSecret(job->path, secret)) done->result = -2;
		}
	}
	crypto_wipe(secret, 32);
	crypto_wipe(mine, 32);
	return done;
}

static void LinkThread(LinkJob * job) {
	PostMessageW(job->window, WM_LINK_DONE, 0, (LPARAM)LinkRun(job));
	delete job;
}

static void LinkDoneNow(LinkDone * done);
// (now: a test's, JSRF_LAUNCHER_LINK, which waits for the answer where it is)
static void StartLink(HWND window, int op, bool now = false) {
	if (s_linkBusy) return;
	auto * job = new LinkJob{ window, op, MOTHER_SERVER, MOTHER_KEY };
	// (jsrf.ini's server, where it names one: the lines the launcher keeps as they are. A test's settings and save
	// folder are its own, as the game's are: JSRF_INI, JSRF_SAVE)
	std::string server, key;
	wchar_t own[MAX_PATH];
	std::wstring ini = s_folder + L"jsrf.ini", save = s_folder + L"save";
	if (GetEnvironmentVariableW(L"JSRF_INI", own, MAX_PATH)) ini = own;
	if (GetEnvironmentVariableW(L"JSRF_SAVE", own, MAX_PATH)) save = own;
	if (FILE * file = _wfopen(ini.c_str(), L"r")) {
		char line[512];
		while (fgets(line, sizeof line, file)) {
			line[strcspn(line, "\r\n")] = 0;
			if (!strncmp(line, "server=", 7)) server = line + 7;
			if (!strncmp(line, "serverkey=", 10)) key = line + 10;
		}
		fclose(file);
	}
	if (!server.empty()) job->server = server, job->key = key;
	for (wchar_t c : s_linkTyped) job->code += (char)c;
	CreateDirectoryW(save.c_str(), nullptr);
	job->path = save + L"\\online.key";
	s_linkSaid.clear();
	if (job->server.empty()) {
		s_linkSaid = L"This build of the game has no server to link by.", s_linkGood = false;
		delete job;
		return;
	}
	s_linkBusy = op;
	if (now) {
		LinkDoneNow(LinkRun(job));
		delete job;
	} else std::thread(LinkThread, job).detach();
}

static void LinkDoneNow(LinkDone * done) {
	const wchar_t * silent = L"No answer from the server. Check your connection and try again.";
	s_linkBusy = 0;
	s_linkGood = done->result > 0;
	if (done->op == wire::LINK_MAKE) {
		if (done->result == 1) {
			s_linkCode = std::wstring(done->code.begin(), done->code.end());
			s_linkUntil = vault::Clock() + done->seconds;
			s_linkSaid.clear();
		} else s_linkSaid = done->result == -2 ? L"The save folder could not be written to." : silent;
	} else {
		s_linkSaid = done->result == 1 ? L"Linked. This device is the same player as the other now: press Play." :
		             done->result == 2 ? L"This device is that player already." :
		             done->result == -1 ? L"The server has no such code. A code lasts ten minutes and links one device: get a new one." :
		             done->result == -2 ? L"The save folder could not be written to." : silent;
		if (done->result != 0) s_linkTyped.clear();   // (no answer: the same digits can be sent again)
	}
	delete done;
}

// A digit's button, or the one that takes the last digit back: the eighth digit sends the code
static void LinkKey(HWND window, int key) {
	if (s_linkBusy) return;
	if (key == LINK_DELETE) {
		if (!s_linkTyped.empty()) s_linkTyped.pop_back();
		return;
	}
	if (s_linkTyped.size() >= wire::LINK_CODE) s_linkTyped.clear();   // (one that got no answer: begun again)
	s_linkTyped += (wchar_t)(L'0' + key);
	if (s_linkTyped.size() == wire::LINK_CODE) StartLink(window, wire::LINK_TAKE);
}

static void LinkPress(HWND window, int which) {
	if (which == 0) StartLink(window, wire::LINK_MAKE);
	else if (which >= 1 && which <= LINK_KEYS) LinkKey(window, which == LINK_KEYS ? LINK_DELETE : which % 10);
}

// The keys' and the pad's way about the page: up to Get a Code, down to the digits, along them
static void LinkMove(int dx, int dy) {
	if (s_linkFocus < 0) s_linkFocus = dy > 0 || dx ? 1 : 0;
	else if (dy < 0) s_linkFocus = 0;
	else if (dy > 0 && s_linkFocus == 0) s_linkFocus = 1;
	else if (dx && s_linkFocus >= 1) s_linkFocus = 1 + (s_linkFocus - 1 + dx + LINK_KEYS) % LINK_KEYS;
}

// The code's minutes go by while the page is up
static int LinkMinutes() { return s_linkCode.empty() ? 0 : (int)ceil((s_linkUntil - vault::Clock()) / 60); }

static void DrawLink() {
	const float x = 38, wide = W - 2 * x;
	float y = BOX_Y + 18;
	Text(L"Play on more than one device? Link them, once.", x, y, 26);
	Text(L"Your story's saves and your online player are then the same on all of them, by themselves.", x, y + 34, 17, BLACK, 0.7f, 0, wide);

	y += 82;
	Text(L"1.  On a device you play on", x, y, 21);
	bool make = Hit(x, y + 32, 210, 40, A_LINK, 0) || s_linkFocus == 0;
	Fill(x, y + 32, 210, 40, BLACK);
	Text(s_linkBusy == wire::LINK_MAKE ? L"Asking..." : L"Get a Code", x + 105, y + 38, 26, s_linkBusy ? GREY : make ? YELLOW : WHITE, 1, 1);
	int minutes = LinkMinutes();
	if (minutes > 0) {
		std::wstring code = s_linkCode;
		code.insert(code.size() / 2, L" ");
		Text(code, x + 240, y + 28, 44);
		Text((minutes == 1 ? std::wstring(L"Good for a minute more.") : Number(L"Good for %d more minutes.", minutes)) + L" Type it into this page on your other device.",
		     x, y + 82, 16, BLACK, 0.7f, 0, wide);
	} else if (!s_linkCode.empty()) Text(L"That code has run out. Get another.", x + 240, y + 40, 20, BLACK, 0.7f);

	y += 126;
	Text(L"2.  On the other device, its code here", x, y, 21);
	const float cell = 46, cellH = 54;
	for (int i = 0; i < (int)wire::LINK_CODE; i++) {
		float cx = x + i * (cell + 6) + (i >= (int)wire::LINK_CODE / 2 ? 16 : 0);
		Fill(cx, y + 32, cell, cellH, i < (int)s_linkTyped.size() ? BLACK : DEEP, i < (int)s_linkTyped.size() ? 1 : i == (int)s_linkTyped.size() && !s_linkBusy ? 0.55f : 0.3f);
		if (i < (int)s_linkTyped.size()) Text(std::wstring(1, s_linkTyped[i]), cx + cell / 2, y + 37, 42, WHITE, 1, 1);
	}
	if (s_linkBusy == wire::LINK_TAKE) Text(L"Linking...", x + 8 * (cell + 6) + 34, y + 46, 22, BLACK, 0.7f);
	for (int k = 0; k < LINK_KEYS; k++) {
		float kx = x + k * 58, ky = y + 100;
		bool hot = (Hit(kx, ky, 52, 44, A_LINK, k + 1) || s_linkFocus == k + 1) && !s_linkBusy;
		Fill(kx, ky, 52, 44, BLACK);
		Text(k == LINK_DELETE ? L"<" : std::wstring(1, (wchar_t)(L'0' + (k + 1) % 10)), kx + 26, ky + 5, 32, s_linkBusy ? GREY : hot ? YELLOW : WHITE, 1, 1);
	}
	Text(L"This device becomes the same player as the other. Of the two story saves, the one played the longest is kept.", x, y + 156, 16, BLACK, 0.7f, 0, wide);
	if (!s_linkSaid.empty()) Text(s_linkSaid, x, y + 188, 20, s_linkGood ? BLACK : WHITE, 1, 0, wide);
}

// No disc yet: where it goes, in place of the pages
static void DrawSetup() {
	Text(s_unpacking ? L"Unpacking, hold on" : s_disc.empty() ? L"Pick a disc image, already" : L"Disc image found", DrawBar(), BAR_Y + 1, 22, WHITE);
	if (!s_unpacking) Hit(BOX_X, BOX_Y, BOX_W, BOX_H, A_SETUP);
	const float x = 38, y = BOX_Y + 20;
	if (s_unpacking) {
		Text(Number(L"Unpacking  %d%%", s_progress / 10), x, y, 24);
		Fill(x, y + 40, W - 76, 14, DEEP);
		Fill(x, y + 40, (W - 76) * s_progress / 1000.f, 14, BLACK);
	} else if (!s_disc.empty()) {
		Text(s_disc.substr(s_disc.find_last_of(L'\\') + 1), x, y, 24, BLACK, 1, 0, W - 84);
		Text(L"Press Unpack.", x, y + 30, 24);
	} else {
#ifdef __ANDROID__
		Text(L"Copy your Jet Set Radio Future disc image", x, y, 24);
		Text(L"onto this device, then tap to pick it.", x, y + 30, 24);
#else
		Text(L"Drop your Jet Set Radio Future disc image here,", x, y, 24);
		Text(L"or click to pick it.", x, y + 30, 24);
#endif
		Text(L"An Xbox ISO, any release.", x, y + 68, 18, BLACK, 0.55f);
	}
}

// What the lit row's setting does, in a line at the bottom, left of the buttons
static const struct { const wchar_t * name, * help; } s_helps[] = {
	{ L"Start In", L"Where the game begins." },
	{ L"Character", L"Who you play when starting in a stage." },
	{ L"Language", L"The language of the game's text." },
	{ L"Stick Dead Zone", L"How far a stick moves before it counts." },
	{ L"Freelook", L"The right stick or mouse turns the camera." },
	{ L"Mouse Sensitivity", L"Camera speed with the mouse." },
	{ L"Stick Sensitivity", L"Camera speed with the right stick." },
	{ L"Touch Controls", L"Off: with a gamepad connected, a touch does not bring them back." },
	{ L"Sound Output", L"What you listen on. Auto asks the system." },
	{ L"Xbox DSP", L"3D sound the way the Xbox did it." },
	{ L"Music Volume", L"How loud the music is." },
	{ L"Effect Volume", L"How loud everything but the music is." },
	{ L"Music Shuffle", L"The order the soundtrack plays in." },
	{ L"Custom Music", L"Your songs in mods/music: with the game's, or alone." },
	{ L"Fullscreen", L"The whole screen, or a window." },
	{ L"Screen Resolution", L"The size of the picture." },
	{ L"Render Scale", L"Over 100% is sharper and slower. Under is faster." },
	{ L"Update Rate", L"Ticks a second. Higher is smoother and needs more CPU." },
	{ L"VSync", L"No tearing. Frame rate stops at the screen's." },
	{ L"HDR", L"For an HDR screen." },
	{ L"Anti-aliasing", L"Smooths edges. More costs more." },
	{ L"Anisotropic Filtering", L"Sharper ground and walls at a slant." },
	{ L"Draw Distance", L"How far the stage is drawn." },
	{ L"Object Draw Distance", L"How far people, cars and objects are drawn." },
	{ L"Fog", L"The stages' distance fog." },
	{ L"Cutscene Bars", L"The black bars over and under cutscenes." },
	{ L"Reset Controls", L"Every key and button back to the default." },
};
static const wchar_t * Help() {
	int row = Chosen();
	if (row < 0 || row >= (int)Items().size()) return nullptr;
	for (const auto & h : s_helps)
		if (!wcscmp(h.name, Items()[row].name)) return h.help;
	return nullptr;
}

// The black bar at the bottom: Play
static void DrawPlay() {
	bool busy = s_unpacking || s_playWhenEncoded;
#ifndef __ANDROID__
	busy = busy || s_packing;
#endif
	const wchar_t * play = busy ? L"Wait" : s_haveGame ? L"Play" : s_disc.empty() ? L"Add Disc" : L"Unpack";
	const float x = W - MARGIN - 240, y = BOX_Y + BOX_H + PLAY_GAP;
	bool hot = Hit(x, y, 240, PLAY_H, A_PLAY) && !busy;
	Fill(x, y, 240, PLAY_H, BLACK);
	if (s_encoding) Fill(x, y, 240 * s_musicProgress / 1000.f, PLAY_H, TEAL);   // the custom music's encoding fills the button
	Text(play, x + 120, y + 2, 40, busy ? GREY : hot ? YELLOW : WHITE, 1, 1);
#ifndef __ANDROID__
	if (s_haveGame && s_canPack) {
		const float ax = x - 10 - 240;
		bool over = Hit(ax, y, 240, PLAY_H, A_APP) && !busy;
		Fill(ax, y, 240, PLAY_H, BLACK);
		if (s_packing) Fill(ax, y, 240 * s_packProgress / 1000.f, PLAY_H, TEAL);
		Text(s_packing ? L"Making the app" : L"Make Android App", ax + 120, y + 11, 22, s_packing ? WHITE : busy ? GREY : over ? YELLOW : WHITE, 1, 1);
	}
#endif
	float room = x - 2 * MARGIN;   // left of the buttons
#ifndef __ANDROID__
	if (s_haveGame && s_canPack) room -= 250;
#endif
	if (const wchar_t * help = Help()) Text(help, MARGIN, y + 3, 17, BLACK, 1, 0, room);
	if (s_encoding) Text(Number(L"Getting your music ready  %d%%", s_musicProgress / 10), MARGIN, y + PLAY_H - 17, 15, BLACK, 0.55f);
	else if (*JET2_VERSION) Text(L"Jet2  v" JET2_WVERSION, MARGIN, y + PLAY_H - 17, 15, BLACK, 0.55f);
}

// The open list of a row's values, in a box of its own over the other; a click outside closes it
static void DrawDrop() {
	Item & item = Items()[s_drop];
	const Column & c = s_page == PAGE_CONTROLS ? s_controlColumn : s_column;
	const float pitch = 29, size = 26;
	s_dropRows = (std::min)(item.count, (std::min)(14, (int)((BOX_H - 2 * EDGE - 8) / pitch)));   // no taller than the box under it
	s_dropScroll = (std::max)(0, (std::min)(s_dropScroll, item.count - s_dropRows));
	bool bar = item.count > s_dropRows;
	float w = (std::min)(W - 48, (std::max)(c.right - c.value + 40, s_dropWidth + 56)), h = s_dropRows * pitch + 2 * EDGE + 8;
	float x = (std::max)(24.f, (std::min)(c.value - 24, W - 24 - w)), y = s_rowY[s_drop] + c.pitch / 2 - h / 2;
	y = (std::max)(BOX_Y, (std::min)(y, BOX_Y + BOX_H - h));
	s_modal = s_hots.size();
	Hit(0, 0, W, H, A_CLOSE);
	Box(x, y, w, h);
	for (int n = 0; n < s_dropRows; n++) {
		int i = s_dropScroll + n;
		float top = y + EDGE + 4 + n * pitch, wide = w - 2 * EDGE - (bar ? 14 : 0);
		Hit(x + EDGE, top, wide, pitch, A_PICK, i);
		if (i == s_dropPick) Fill(x + EDGE, top, wide, pitch, BLACK);
		Text(item.text(i), x + EDGE + 14, top + 1, size, i == s_dropPick ? WHITE : BLACK, 1, 0, wide - 22);
	}
	if (bar) {
		s_trackY = y + EDGE + 4, s_trackH = h - 2 * EDGE - 8;
		Hit(x + w - EDGE - 14, y, 14 + EDGE, h, A_SCROLL);
		Fill(x + w - EDGE - 9, s_trackY, 4, s_trackH, DEEP);
		Fill(x + w - EDGE - 9, s_trackY + s_trackH * s_dropScroll / item.count, 4, s_trackH * s_dropRows / item.count, BLACK);
	}
}

static void Render() {
	s_hots.clear();
	s_modal = 0;
	DrawGround();
	Box(BOX_X, BOX_Y, BOX_W, BOX_H);
	if (!s_haveGame || s_forceSetup) DrawSetup();
	else {
		DrawTabs();
		if (s_page == PAGE_CONTROLS) DrawControls();
		else if (s_page == PAGE_LINK) DrawLink();
		else DrawRows(s_column);
	}
	DrawPlay();
	if (s_drop >= 0) DrawDrop();
}

// ---- what the mouse, the keys and the pad do

// What the mouse is on now; a change is drawn
static void FindHover() {
	Hot now = {};
	for (size_t i = s_hots.size(); i-- > s_modal;) {
		const Hot & h = s_hots[i];
		if (s_mouseX >= h.x && s_mouseX < h.x + h.w && s_mouseY >= h.y && s_mouseY < h.y + h.h) { now = h; break; }
	}
	if (now.action == s_hover.action && now.a == s_hover.a && now.b == s_hover.b) return;
	s_hover = now;
	if (now.action == A_PICK) s_dropPick = now.a;
	// the row the mouse was last on stays lit when it is between rows or off them, not the one the keys chose before
	if (s_drop < 0 && now.action >= A_ROW && now.action < A_ROW_END) s_focus = now.a;
	Redraw();
}

static void OpenDrop(int index) {
	Item & item = Items()[index];
	if (!item.value || Locked(item) || index >= (int)std::size(s_rowY)) return;
	s_focus = s_drop = index;
	s_dropPick = Shown(item);
	s_dropScroll = s_dropPick - 6;
	s_dropWidth = 0;   // as wide as its longest entry
	for (int i = 0; i < item.count; i++) s_dropWidth = (std::max)(s_dropWidth, Width(item.text(i), 26));
}

// The list's entry lit, kept in sight
static void DropPick(int pick) {
	Item & item = Items()[s_drop];
	s_dropPick = (std::max)(0, (std::min)(pick, item.count - 1));
	if (s_dropPick < s_dropScroll) s_dropScroll = s_dropPick;
	if (s_dropPick >= s_dropScroll + s_dropRows) s_dropScroll = s_dropPick - s_dropRows + 1;
}

static void DragScroll() {
	if (s_drop < 0 || s_trackH <= 0) return;
	Item & item = Items()[s_drop];
	s_dropScroll = (int)((s_mouseY - s_trackY) / s_trackH * item.count - s_dropRows / 2.f + 0.5f);
	s_dropScroll = (std::max)(0, (std::min)(s_dropScroll, item.count - s_dropRows));
}

static void ShowPage(int page) {
	CommitTyped();
	s_page = (page + PAGES) % PAGES;
	s_focus = s_linkFocus = -1;
	CloseDrop();
	s_waitRow = -1;
}

// A row's value a step down or up (the arrows, the D-pad)
static void Step(int index, int by) {
	std::vector<Item> & items = Items();
	if (index < 0 || index >= (int)items.size()) return;
	Set(items[index], Shown(items[index]) + by);
}

static void Play(HWND window);
#ifndef __ANDROID__
static void StartPacking(HWND window);
#endif
static void StartUnpack(HWND window, const std::wstring & disc, bool play);

// A click, Space or the pad's A on a row: its list, or for one of two values the other
static void Activate(int index) {
	std::vector<Item> & items = Items();
	if (index < 0 || index >= (int)items.size()) return;
	Item & item = items[index];
	s_focus = index;
	if (item.id == IT_RESET && !Locked(item)) DefaultControls();
	else if (item.id == IT_SENS) {
		if (!Locked(item)) s_typeRow = index, s_typed.clear();
	} else if (item.count == 2) Set(item, !Shown(item));
	else OpenDrop(index);
}

static void MoveFocus(int by) {
	int count = (int)Items().size();
	if (!count || !s_haveGame) return;
	s_focus = s_focus < 0 ? (by > 0 ? 0 : count - 1) : (s_focus + by + count) % count;
}

static void Click(HWND window, const Hot & hot) {
	if (hot.action != A_CELL) s_waitRow = -1;
	CommitTyped();
	switch (hot.action) {
	case A_TAB: ShowPage(hot.a); break;
	case A_PLAY: Play(window); break;
#ifndef __ANDROID__
	case A_APP: StartPacking(window); break;
#endif
	case A_ROW: Activate(hot.a); break;
	case A_PREV: s_focus = hot.a; Step(hot.a, -1); break;
	case A_NEXT: s_focus = hot.a; Step(hot.a, 1); break;
	case A_PICK: Set(Items()[s_drop], hot.a); CloseDrop(); break;
	case A_CLOSE: CloseDrop(); break;
	case A_SCROLL: s_dragging = true; SetCapture(window); DragScroll(); break;
	case A_CELL:
		s_waitRow = hot.a, s_waitColumn = hot.b;
		s_padBefore = 0xFFFF;
		break;
	case A_LINK: s_linkFocus = -1; LinkPress(window, hot.a); break;
	case A_SETUP: {
		std::wstring disc = s_disc.empty() ? ChooseDisc(window, false) : s_disc;
		if (!disc.empty()) StartUnpack(window, disc, false);
		break;
	}
	}
}

// A button of the mouse pressed while a key's box waits is its key
static bool WaitMouse(int key) {
	if (s_waitRow < 0 || s_waitColumn >= 2) return false;
	s_controlKeys[s_waitRow][s_waitColumn] = key;
	s_waitRow = -1;
	return true;
}
#ifdef _WIN32
static int MouseKey(UINT message, WPARAM wparam) {
	return message == WM_MBUTTONDOWN ? VK_MBUTTON : message == WM_RBUTTONDOWN ? VK_RBUTTON :
		message == WM_XBUTTONDOWN ? (GET_XBUTTON_WPARAM(wparam) == XBUTTON2 ? VK_XBUTTON2 : VK_XBUTTON1) : VK_LBUTTON;
}
#endif

static void Key(HWND window, int key) {
	if (s_waitRow >= 0) {   // the key for the box that waits; Esc leaves it
		if (s_waitColumn < 2 && key != VK_ESCAPE && key > 0 && key < 256) s_controlKeys[s_waitRow][s_waitColumn] = key;
		else if (key != VK_ESCAPE) return;
		s_waitRow = -1;
		return;
	}
	if (s_typeRow >= 0) {   // the digits of the mouse's sensitivity
		if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) key = '0' + key - VK_NUMPAD0;
		if (key >= '0' && key <= '9' && s_typed.size() < 4) s_typed += (wchar_t)key;
		else if (key == VK_BACK && !s_typed.empty()) s_typed.pop_back();
		else if (key == VK_RETURN) CommitTyped();
		else if (key == VK_ESCAPE) s_typeRow = -1;
		return;
	}
	if (s_drop >= 0) {
		switch (key) {
		case VK_UP: DropPick(s_dropPick - 1); break;
		case VK_DOWN: DropPick(s_dropPick + 1); break;
		case VK_PRIOR: DropPick(s_dropPick - s_dropRows); break;
		case VK_NEXT: DropPick(s_dropPick + s_dropRows); break;
		case VK_HOME: DropPick(0); break;
		case VK_END: DropPick(1 << 20); break;
		case VK_RETURN: case VK_SPACE: Set(Items()[s_drop], s_dropPick); CloseDrop(); break;
		case VK_ESCAPE: CloseDrop(); break;
		}
		return;
	}
	bool shift = GetKeyState(VK_SHIFT) < 0, control = GetKeyState(VK_CONTROL) < 0;
	if (s_page == PAGE_LINK && s_haveGame && !s_forceSetup) {   // the Link page: the digits are typed, or chosen with the arrows
		int digit = key >= VK_NUMPAD0 && key <= VK_NUMPAD9 ? key - VK_NUMPAD0 : key >= '0' && key <= '9' ? key - '0' : -1;
		switch (key) {
		case VK_UP: LinkMove(0, -1); return;
		case VK_DOWN: LinkMove(0, 1); return;
		case VK_LEFT: LinkMove(-1, 0); return;
		case VK_RIGHT: LinkMove(1, 0); return;
		case VK_BACK: LinkKey(window, LINK_DELETE); return;
		case VK_SPACE: if (s_linkFocus >= 0) LinkPress(window, s_linkFocus); return;
		}
		if (digit >= 0) { LinkKey(window, digit); return; }
	}
	switch (key) {
	case VK_UP: MoveFocus(-1); break;
	case VK_DOWN: MoveFocus(1); break;
	case VK_TAB:
		if (control) ShowPage(s_page + (shift ? -1 : 1));
		else MoveFocus(shift ? -1 : 1);
		break;
	case VK_LEFT: Step(s_focus, -1); break;
	case VK_RIGHT: Step(s_focus, 1); break;
	case VK_PRIOR: ShowPage(s_page - 1); break;
	case VK_NEXT: ShowPage(s_page + 1); break;
	case VK_SPACE: if (s_focus >= 0) Activate(s_focus); break;
	case VK_RETURN: Play(window); break;
	case VK_ESCAPE: PostMessageW(window, WM_CLOSE, 0, 0); break;
	}
}

// The pads, thirty times a second: the button for the box that waits, else the window's own controls while it is
// the one in front
static void Pad(HWND window) {
	static int minutes;   // (the Link page's code, a minute less each minute)
	if (s_page == PAGE_LINK && LinkMinutes() != minutes) minutes = LinkMinutes(), Redraw();
	uint16_t now = 0, buttons = 0;
	for (int port = 0; port < 4; port++) {
		pads::State state = pads::Read(port);
		buttons |= state.buttons;
		if (state.ly > 20000) now |= 1 << pads::UP;
		if (state.ly < -20000) now |= 1 << pads::DOWN;
		if (state.lx < -20000) now |= 1 << pads::LEFT;
		if (state.lx > 20000) now |= 1 << pads::RIGHT;
	}
	now |= buttons;
	uint16_t pressed = now & ~s_padBefore;
	s_padBefore = now;
	if (!pressed || GetForegroundWindow() != window) return;
	auto down = [pressed](int button) { return (pressed & 1 << button) != 0; };
	if (s_waitRow >= 0) {
		if (s_waitColumn != 2) return;
		for (int b = 0; b < pads::BUTTONS; b++) {   // the buttons alone, not the stick read as the D-pad above
			if (!(pressed & buttons & 1 << b)) continue;
			if (s_waitRow < pads::BUTTONS) s_controlPad[s_waitRow] = b;
			s_waitRow = -1;
			break;
		}
	} else if (s_drop >= 0) {
		if (down(pads::UP)) DropPick(s_dropPick - 1);
		if (down(pads::DOWN)) DropPick(s_dropPick + 1);
		if (down(pads::A)) Set(Items()[s_drop], s_dropPick), CloseDrop();
		else if (down(pads::B)) CloseDrop();
	} else {
		bool link = s_page == PAGE_LINK && s_haveGame && !s_forceSetup;
		if (link) {
			if (down(pads::UP) || down(pads::DOWN) || down(pads::LEFT) || down(pads::RIGHT)) LinkMove(down(pads::RIGHT) - down(pads::LEFT), down(pads::DOWN) - down(pads::UP));
			if (down(pads::A) && s_linkFocus >= 0) LinkPress(window, s_linkFocus);
			if (down(pads::B) || down(pads::X)) LinkKey(window, LINK_DELETE);
		} else {
			if (down(pads::UP)) MoveFocus(-1);
			if (down(pads::DOWN)) MoveFocus(1);
			if (down(pads::LEFT)) Step(s_focus, -1);
			if (down(pads::RIGHT)) Step(s_focus, 1);
			if (down(pads::A)) Activate(s_focus < 0 ? 0 : s_focus);
		}
		if (down(pads::LB) || down(pads::LT)) ShowPage(s_page - 1);
		if (down(pads::RB) || down(pads::RT)) ShowPage(s_page + 1);
		if (down(pads::START)) { Play(window); return; }
	}
	Redraw();
}

// ---- the settings, to and from jsrf.ini

static void LoadSettings(const Options & o) {
	Settings & s = s_set;
	s = {};
	// the saved size, else the largest that fits in it
	for (size_t i = 0; i < s_modes.size(); i++)
		if (s_modes[i].first <= o.width && s_modes[i].second <= o.height) s.resolution = (int)i;
	s.fullscreen = o.fullscreen;
	for (int i = 0; i < (int)std::size(s_logics); i++) if (s_logics[i] == o.logic) s.logic = i;
	s.vsync = o.vsync;
	for (int i = 0; i < OUTPUTS; i++) if (o.speakers == s_outputs[i].word) s.output = i;
	s_ownSpeakers = o.speakers == "custom";
	if (s_ownSpeakers) s.output = OUTPUTS;
	s.customMusic = o.customMusic;
	s.musicVolume = (o.musicVolume + 2) / 5;
	s.effectVolume = (o.effectVolume + 2) / 5;
	s.musicShuffle = o.musicShuffle;
	s.hdr = o.hdr;
	for (int i = 0; i < (int)std::size(s_samples) && i < DLAA; i++) if (s_samples[i] <= o.msaa) s.msaa = i;
	if (o.dlaa) s.msaa = DLAA - 1;   // (DLAA is not offered for now: the most MSAA, which the game draws with too)
	for (int i = 0; i < (int)std::size(s_scales); i++) if (s_scales[i] <= o.scale) s.scale = i;
	for (int i = 0; i < ANISOTROPIES; i++) if (s_anisotropies[i] <= o.anisotropy) s.anisotropy = i;
	for (int i = 0; i < DRAWS; i++) if (s_draws[i] == o.draw) s.draw = i;
	for (int i = 0; i < OBJECTS; i++) if (s_objects[i] == o.objects) s.objects = i;
	s.fog = !o.noFog;
	s.camera = !o.freeLook ? 0 : o.cameraRecenter ? 1 : 2;
	s.bars = o.bars;
	s.xboxDsp = o.xboxDsp;
	s.touch = o.touch;
	s.mouseSens = (o.mouseSens < 1 ? 1 : o.mouseSens > SENS_MOST ? SENS_MOST : o.mouseSens) - 1;
	s.stickSens = (o.stickSens < 10 ? 10 : o.stickSens > 400 ? 400 : o.stickSens) / 5 - 2;
	s.stickDead = o.stickDead < 0 ? 0 : o.stickDead > 60 ? 60 : o.stickDead;
	s.start = o.start >= 0 && o.start < STARTS ? o.start : 0;
	for (size_t i = 0; i < s_missions.size(); i++)
		if (o.start >= STARTS && s_missions[i].chapter == o.missionChapter && s_missions[i].mission == o.missionNumber) s.start = STARTS + (int)i;
	s.character = o.character >= 0 && o.character < (int)std::size(s_characters) ? o.character : 0;
	// the saved language if the disc has it, else English, else the disc's first
	for (size_t i = 0; i < s_languagesHere.size(); i++) if (s_languagesHere[i] == 1) s.language = (int)i;
	for (size_t i = 0; i < s_languagesHere.size(); i++) if (s_languagesHere[i] == o.language) s.language = (int)i;
	// the controls, as host/input.cpp reads them
	DefaultControls();
	const char * p = o.keys.c_str();
	for (int i = 0; i < pads::CONTROLS && p && *p; i++) {
		int first = 0, second = 0;
		sscanf(p, "%d:%d", &first, &second);
		s_controlKeys[i][0] = first > 0 && first < 256 ? first : 0;
		s_controlKeys[i][1] = second > 0 && second < 256 ? second : 0;
		p = strchr(p, ',');
		if (p) p++;
	}
	p = o.pad.c_str();
	for (int i = 0; i < pads::BUTTONS && p && *p; i++) {
		int from = atoi(p);
		if (from >= 0 && from < pads::BUTTONS) s_controlPad[i] = from;
		p = strchr(p, ',');
		if (p) p++;
	}
}

// Writes jsrf.ini as the window has it. start is where this run
// starts (an entry of the Start In list).
static bool Save(Options & o, int & start) {
	const Settings & s = s_set;
	o = Read();
	o.width = s_modes[s.resolution].first;
	o.height = s_modes[s.resolution].second;
	o.logic = s_logics[s.logic];
	o.draw = s_draws[s.draw];
	o.objects = s_objects[s.objects];
	o.freeLook = s.camera != 0;
	o.cameraRecenter = s.camera != 2;
	o.bars = s.bars != 0;
	o.xboxDsp = s.xboxDsp;
	o.touch = s.touch != 0;
	o.mouseSens = s.mouseSens + 1;
	o.stickSens = 10 + s.stickSens * 5;
	o.stickDead = s.stickDead;
	o.noFog = !s.fog;
	o.anisotropy = s_anisotropies[s.anisotropy];
	o.dlaa = s.msaa == DLAA;
	o.msaa = s_samples[o.dlaa ? DLAA - 1 : s.msaa];   // (under DLAA, the most MSAA: what a card without it draws with)
	o.scale = s_scales[s.scale];
	o.vsync = s.vsync != 0;
	o.speakers = s.output < OUTPUTS ? s_outputs[s.output].word : "custom";
	o.customMusic = s.customMusic;
	o.musicVolume = s.musicVolume * 5;
	o.effectVolume = s.effectVolume * 5;
	o.musicShuffle = s.musicShuffle;
	o.hdr = s.hdr != 0;
	if (s.language >= 0 && s.language < (int)s_languagesHere.size()) o.language = s_languagesHere[s.language];
	o.fullscreen = s.fullscreen != 0;
	o.character = s.character;
	start = s.start;
	if (start < 0 || start >= STARTS + (int)s_missions.size()) start = 0;
	if (start >= STARTS) {   // one of the list of every mission
		o.start = STARTS;
		o.missionChapter = s_missions[start - STARTS].chapter;
		o.missionNumber = s_missions[start - STARTS].mission;
	} else {
		o.start = start;
		o.missionChapter = -1;
	}
	bool usualKeys = !memcmp(s_controlKeys, pads::DEFAULT_KEYS, sizeof s_controlKeys), usualPad = true;
	o.keys.clear();
	o.pad.clear();
	for (int i = 0; i < pads::CONTROLS && !usualKeys; i++)
		o.keys += std::to_string(s_controlKeys[i][0]) + ":" + std::to_string(s_controlKeys[i][1]) + (i + 1 < pads::CONTROLS ? "," : "");
	for (int i = 0; i < pads::BUTTONS; i++) usualPad = usualPad && s_controlPad[i] == i;
	for (int i = 0; i < pads::BUTTONS && !usualPad; i++) o.pad += std::to_string(s_controlPad[i]) + (i + 1 < pads::BUTTONS ? "," : "");
	return Write(o);
}

static void StartUnpack(HWND window, const std::wstring & disc, bool play) {
	if (s_unpacking) return;
	s_unpacking = true;
	s_playWhenUnpacked = play;
	s_progress = 0;
	s_disc = disc;
	CloseDrop();
	SetWindowTextW(window, L"Unpacking your disc image...");
	HANDLE thread = CreateThread(nullptr, 0, UnpackThread, new UnpackJob{ disc, window }, 0, nullptr);
	if (thread) CloseHandle(thread);
	Redraw();
}

// The custom music's encoding: every song the cache lacks, as many at once as the processor has threads (the game is
// not running yet), the progress posted ten times a second.
struct MusicJob { std::vector<musiccache::SongFile> songs; HWND window; };

static DWORD WINAPI MusicThread(void * parameter) {
	MusicJob * job = (MusicJob *)parameter;
	unsigned long long total = 0;
	for (auto & song : job->songs) total += musiccache::Length(song);
	std::atomic<long long> done = 0;
	std::atomic<size_t> next = 0;
	std::vector<std::thread> workers;
	size_t count = (std::min)(job->songs.size(), (size_t)(std::max)(1u, std::thread::hardware_concurrency()));
	std::atomic<size_t> running = count;
	std::vector<char> failed(job->songs.size());
	for (size_t i = 0; i < count; i++)
		workers.emplace_back([&] {
			for (size_t n; (n = next++) < job->songs.size();) failed[n] = !musiccache::Prepare(job->songs[n], &done);
			running--;
		});
	while (running > 0) {
		Sleep(100);
		if (total) PostMessageW(job->window, WM_MUSIC_PROGRESS, (WPARAM)(std::min)(999ull, done * 1000ull / total), 0);
	}
	for (auto & worker : workers) worker.join();
	auto * gone = new std::vector<std::wstring>;
	for (size_t n = 0; n < job->songs.size(); n++)
		if (failed[n]) gone->push_back(job->songs[n].source.wstring());
	PostMessageW(job->window, WM_MUSIC_DONE, 0, (LPARAM)gone);
	delete job;
	return 0;
}

// Starts the encoding of the songs the cache lacks; false when it has them all (and is tidied), or it is already going
static bool StartMusic(HWND window) {
	if (s_encoding) return true;
	fs::path folder = musiccache::Folder(fs::path(s_folder));
	bool listed;
	std::vector<musiccache::SongFile> songs = musiccache::List(folder, &listed), missing;
	for (auto & song : songs)
		if (!musiccache::Ready(song) && std::find(s_musicFailed.begin(), s_musicFailed.end(), song.source.wstring()) == s_musicFailed.end())
			missing.push_back(song);
	if (missing.empty()) {
		musiccache::Clean(folder, songs, listed);
		return false;
	}
	s_encoding = true;
	s_musicProgress = 0;
	HANDLE thread = CreateThread(nullptr, 0, MusicThread, new MusicJob{ missing, window }, 0, nullptr);
	if (!thread) {
		s_encoding = false;
		return false;
	}
	CloseHandle(thread);
	Redraw();
	return true;
}

#ifndef __ANDROID__
static void StartPacking(HWND window) {
	if (s_unpacking || s_playWhenEncoded || s_packing) return;
	CloseDrop();
	s_packing = true;
	s_packProgress = 0;
	HANDLE thread = CreateThread(nullptr, 0, PackThread, window, 0, nullptr);
	if (thread) CloseHandle(thread);
	else s_packing = false;
	Redraw();
}

// The folder the app is in, in the system's files
static void ShowFolder() {
#ifdef _WIN32
	ShellExecuteW(nullptr, L"open", s_folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
	std::string url = "file://";
	for (unsigned char c : Narrow(s_folder)) {
		char hex[4];
		snprintf(hex, sizeof hex, "%%%02X", c);
		url += isalnum(c) || strchr("/-_.~", c) ? std::string(1, (char)c) : hex;
	}
	SDL_OpenURL(url.c_str());
#endif
}
#endif

static void Play(HWND window) {
	if (s_unpacking || s_playWhenEncoded) return;
#ifndef __ANDROID__
	if (s_packing) return;
#endif
	if (!HaveGame()) {
		std::wstring disc = FindDisc();
		if (disc.empty()) disc = ChooseDisc(window, true);
		if (!disc.empty()) StartUnpack(window, disc, true);
		return;
	}
	Options o;
	int start;
	if (!Save(o, start)) {
		MessageBoxW(window, L"Could not write jsrf.ini.", L"Jet Set Radio Future", MB_ICONERROR);
		return;
	}
	if (start >= START_STAGES) {
		wchar_t value[32];
		if (start >= STARTS) swprintf(value, 32, L"%d,%d,%d", o.missionChapter, o.missionNumber, o.character);
		else swprintf(value, 32, L"%d,%d,%d", s_starts[start].chapter, s_starts[start].mission, o.character);
		SetEnvironmentVariableW(L"JSRF_START", value);
	} else {
		SetEnvironmentVariableW(L"JSRF_START", start == START_ONLINE ? L"online" : start == START_TITLE ? L"title" : nullptr);
	}
	// the custom music first: what is left to encode, or a song added since the launcher started
	if (o.customMusic && StartMusic(window)) {
		s_playWhenEncoded = true;
		Redraw();
		return;
	}
#ifdef __ANDROID__
	wchar_t where[64];
	StartGame(GetEnvironmentVariableW(L"JSRF_START", where, 64) ? Narrow(where).c_str() : nullptr);
	DestroyWindow(window);
#elif !defined(_WIN32)
	// the game is beside the launcher itself (in Jet2.app, of a Mac's release)
	std::string exe = HostRealExecutable(), folder = Narrow(s_folder.c_str());
	exe = exe.substr(0, exe.find_last_of('/') + 1) + "Jet2";
	if (chdir(folder.c_str())) {}
	char * argv[] = { (char *)exe.c_str(), nullptr };
	pid_t pid;
	int error = posix_spawn(&pid, exe.c_str(), nullptr, nullptr, argv, environ);
	if (error) {
		std::wstring text = L"Could not start Jet2.\n\n" + Wide(strerror(error));
		if (error == ENOENT) text += L"\n\nJet2 is not beside the launcher.";
		MessageBoxW(window, text.c_str(), L"Jet Set Radio Future", MB_ICONERROR);
		return;
	}
	DestroyWindow(window);
#else
	std::wstring name = L"Jet2.exe";
	std::wstring exe = s_folder + name;
	STARTUPINFOW si = { sizeof si };
	PROCESS_INFORMATION pi;
	if (!CreateProcessW(exe.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, s_folder.c_str(), &si, &pi)) {
		// with Windows' reason: an antivirus that took the file, a blocked download, a bad copy all look alike without it
		DWORD error = GetLastError();
		wchar_t reason[300] = L"";
		FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error, 0, reason, 300, nullptr);
		std::wstring text = L"Could not start " + name + L".\n\n" + reason + L"(error " + std::to_wstring(error) + L")";
		if (error == ERROR_FILE_NOT_FOUND)
			text += L"\n\n" + name + L" is not beside the launcher. If it was there, your antivirus may have removed it.";
		MessageBoxW(window, text.c_str(), L"Jet Set Radio Future", MB_ICONERROR);
		return;
	}
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	DestroyWindow(window);
#endif
}

// Whether the disc is unpacked, else the disc image beside the launcher
static void LookForGame() {
	s_haveGame = HaveGame();
#ifndef __ANDROID__
	s_canPack = GetFileAttributesW((s_folder + L"android.apk").c_str()) != INVALID_FILE_ATTRIBUTES;
#endif
	s_disc = s_haveGame ? L"" : FindDisc();
}

// What the threads post to the window: the custom music's and the unpacking's progress and ends
static void Posted(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
	switch (message) {
	case WM_LINK_DONE:
		LinkDoneNow((LinkDone *)lparam);
		Redraw();
		break;
	case WM_MUSIC_PROGRESS:
		s_musicProgress = (int)wparam;
		Redraw();
		break;
	case WM_MUSIC_DONE: {
		auto * failed = (std::vector<std::wstring> *)lparam;
		s_musicFailed.insert(s_musicFailed.end(), failed->begin(), failed->end());
		delete failed;
		s_encoding = false;
		Redraw();
		if (s_playWhenEncoded) {
			s_playWhenEncoded = false;
			Play(window);
		}
		break;
	}
#ifndef __ANDROID__
	case WM_APP_PROGRESS:
		s_packProgress = (int)wparam;
		Redraw();
		break;
	case WM_APP_DONE:
		Redraw();
		if (lparam) {
			if (*(const wchar_t *)lparam) MessageBoxW(window, (const wchar_t *)lparam, L"Jet Set Radio Future", MB_ICONERROR);
			break;
		}
		MessageBoxW(window, L"Your Android app is ready: Jet2-android.apk, in this folder.\n\nCopy it to your phone and open it there to install it. "
		            L"The game is inside, so your phone needs nothing else.\n\nIt holds your own copy of the game. Keep it to yourself.",
		            L"Jet Set Radio Future", MB_ICONINFORMATION);
		ShowFolder();
		break;
#endif
	case WM_UNPACK_PROGRESS:
		s_progress = (int)wparam;
		Redraw();
		break;
	case WM_UNPACK_DONE:
		s_unpacking = false;
		SetWindowTextW(window, L"Jet Set Radio Future");
		LookForGame();
		if (!lparam) {
			FindMissions();
			s_set.language = 0;
			for (size_t i = 0; i < s_languagesHere.size(); i++) if (s_languagesHere[i] == 1) s_set.language = (int)i;
			BuildPages();
		}
		Redraw();
		if (lparam) MessageBoxW(window, (const wchar_t *)lparam, L"Jet Set Radio Future", MB_ICONERROR);
		else if (s_playWhenUnpacked) Play(window);
		break;
	}
}

// The window is closing: the settings are written. False while the disc is unpacked, which finishes first, or
// game.partial is left half written.
static bool Closing() {
	if (s_unpacking) return false;
#ifndef __ANDROID__
	s_stopPacking = true;   // (it removes what it has written)
	for (int i = 0; s_packing && i < 500; i++) Sleep(10);
#endif
	Options o;
	int start;
	Save(o, start);
	return true;
}

#ifdef _WIN32
static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
	switch (message) {
	case WM_PAINT: {
		PAINTSTRUCT paint;
		HDC dc = BeginPaint(window, &paint);
		Render();
		BitBlt(dc, 0, 0, s_width, s_height, s_memory, 0, 0, SRCCOPY);
		EndPaint(window, &paint);
		FindHover();   // what was drawn may have moved under the mouse
		return 0;
	}
	case WM_ERASEBKGND:
		return 1;
	case WM_TIMER:
		Pad(window);
		return 0;
	case WM_MOUSEMOVE: {
		s_mouseX = (short)LOWORD(lparam) / s_scale, s_mouseY = (short)HIWORD(lparam) / s_scale;
		TRACKMOUSEEVENT track = { sizeof track, TME_LEAVE, window };
		TrackMouseEvent(&track);
		if (s_dragging) DragScroll(), Redraw();
		FindHover();
		return 0;
	}
	case WM_MOUSELEAVE:
		s_mouseX = s_mouseY = -1;
		FindHover();
		return 0;
	case WM_MBUTTONDOWN:
	case WM_XBUTTONDOWN:
		if (!WaitMouse(MouseKey(message, wparam))) break;
		Redraw();
		return message == WM_XBUTTONDOWN ? TRUE : 0;
	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
		if (WaitMouse(MouseKey(message, wparam))) { Redraw(); return 0; }
		s_mouseX = (short)LOWORD(lparam) / s_scale, s_mouseY = (short)HIWORD(lparam) / s_scale;
		FindHover();
		Click(window, s_hover);
		if (IsWindow(window)) Redraw();
		return 0;
	case WM_LBUTTONUP:
		if (s_dragging) ReleaseCapture();
		s_dragging = false;
		return 0;
	case WM_RBUTTONDOWN:   // a key's box: no key
		if (WaitMouse(MouseKey(message, wparam))) { Redraw(); return 0; }
		if (s_hover.action == A_CELL && s_hover.b < 2) s_controlKeys[s_hover.a][s_hover.b] = 0;
		s_waitRow = -1;
		Redraw();
		return 0;
	case WM_MOUSEWHEEL:
		if (s_drop >= 0) {
			s_dropScroll -= GET_WHEEL_DELTA_WPARAM(wparam) / WHEEL_DELTA * 3;
			Redraw();
		}
		return 0;
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
		if (message == WM_SYSKEYDOWN && s_waitRow < 0) break;   // Alt+F4 and the like, unless a box waits for a key
		Key(window, (int)wparam);
		if (IsWindow(window)) Redraw();
		return 0;
	case WM_DROPFILES: {
		wchar_t path[MAX_PATH];
		if (DragQueryFileW((HDROP)wparam, 0, path, MAX_PATH)) {
			if (HaveGame()) MessageBoxW(window, L"The game is already unpacked. Press Play.", L"Jet Set Radio Future", MB_OK);
			else StartUnpack(window, path, false);
		}
		DragFinish((HDROP)wparam);
		return 0;
	}
	case WM_MUSIC_PROGRESS:
	case WM_MUSIC_DONE:
	case WM_UNPACK_PROGRESS:
	case WM_UNPACK_DONE:
	case WM_LINK_DONE:
		Posted(window, message, wparam, lparam);
		return 0;
	case WM_CLOSE:
		if (!Closing()) return 0;
		break;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(window, message, wparam, lparam);
}
#endif

// For looking at the window without opening it (as tools/test.py does the game): with JSRF_LAUNCHER_SHOT=file.png the
// launcher draws itself into that file and ends. JSRF_LAUNCHER_VIEW="page list setup x y" picks what is drawn:
// the page, the row whose list is open (-1 none), the no-disc screen (2: unpacking, 3: no disc image found;
// 4: the pages, with the custom music being encoded),
// and where the mouse is. JSRF_LAUNCHER_SCALE is the display's scale to draw at, in percent.
static bool ShotDraw() {
	wchar_t view[64];
	if (!GetEnvironmentVariableW(L"JSRF_LAUNCHER_SHOT", nullptr, 0)) return false;
	int page = 0, list = -1, setup = 0, x = -1, y = -1;
	if (GetEnvironmentVariableW(L"JSRF_LAUNCHER_VIEW", view, 64)) swscanf(view, L"%d %d %d %d %d", &page, &list, &setup, &x, &y);
	BuildPages();
	ShowPage(page);
	s_forceSetup = setup != 0 && setup != 4;
	if (setup == 2) s_unpacking = true, s_progress = 420;
	if (setup == 4) s_encoding = true, s_musicProgress = 420;
	if (setup == 3) s_disc.clear(), s_haveGame = false;
	s_mouseX = (float)x, s_mouseY = (float)y;
	// JSRF_LAUNCHER_LINK=make, or a code (a test): the Link page's Get a Code, or the code typed, and how it went
	wchar_t link[32];
	if (GetEnvironmentVariableW(L"JSRF_LAUNCHER_LINK", link, 32)) {
		s_folder = Folder();
		if (wcscmp(link, L"make")) s_linkTyped = link;
		StartLink(nullptr, s_linkTyped.empty() ? wire::LINK_MAKE : wire::LINK_TAKE, true);
		fprintf(stderr, "link: %ls%ls\n", s_linkCode.empty() ? L"" : (L"code " + s_linkCode + L" ").c_str(), s_linkSaid.c_str());
	}
	for (int pass = 0; pass < 3; pass++) {   // the first finds what is under the mouse, the second opens the list
		Render();
		FindHover();
		if (pass == 0 && list >= 0 && list < (int)Items().size()) OpenDrop(list);
	}
	return true;
}

#ifdef _WIN32
static bool Shoot(HBITMAP bitmap) {
	wchar_t path[MAX_PATH];
	if (!GetEnvironmentVariableW(L"JSRF_LAUNCHER_SHOT", path, MAX_PATH) || !ShotDraw()) return false;
	Bitmap whole(bitmap, nullptr);
	Bitmap & image = *whole.Clone(0, 0, s_width, s_height, PixelFormat32bppRGB);   // (the launcher ends here)
	UINT count = 0, size = 0;
	GetImageEncodersSize(&count, &size);
	std::vector<BYTE> buffer(size);
	ImageCodecInfo * codecs = (ImageCodecInfo *)buffer.data();
	GetImageEncoders(count, size, codecs);
	for (UINT i = 0; i < count; i++)
		if (!wcscmp(codecs[i].MimeType, L"image/png")) image.Save(path, &codecs[i].Clsid, nullptr);
	return true;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, wchar_t *, int show) {
	SetProcessDPIAware();
	pads::Load();
	s_folder = Folder();
	bool shooting = GetEnvironmentVariableW(L"JSRF_LAUNCHER_SHOT", nullptr, 0) != 0;
	if (!shooting && Update()) return 0;
	GdiplusStartupInput startup;
	ULONG_PTR token;
	GdiplusStartup(&token, &startup, nullptr);   // for the font's pages, which are PNGs
	if (!LoadFont()) s_sheet[0].clear();

	FindModes();
	FindMissions();
	Options o = Read();
	if (!o.width) {
		o.width = GetSystemMetrics(SM_CXSCREEN);
		o.height = GetSystemMetrics(SM_CYSCREEN);
	}
	LoadSettings(o);
	BuildPages();
	LookForGame();

	HDC screen = GetDC(nullptr);
	// 1280 x 800 at the display's own scale, smaller only on a desktop without the room for it
	s_scale = GetDeviceCaps(screen, LOGPIXELSY) / 96.0f * WINDOW_W / W;
	ReleaseDC(nullptr, screen);
	RECT desk;
	if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &desk, 0))
		s_scale = (std::min)(s_scale, (std::min)((desk.right - desk.left) * 0.95f / W, (desk.bottom - desk.top) * 0.9f / H));
	wchar_t percent[16];
	if (shooting && GetEnvironmentVariableW(L"JSRF_LAUNCHER_SCALE", percent, 16)) s_scale = _wtoi(percent) / 100.0f;
	WNDCLASSW wc = {};
	wc.style = CS_DBLCLKS;
	wc.lpfnWndProc = WindowProc;
	wc.hInstance = instance;
	wc.lpszClassName = L"jsrf launcher";
	wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wc.hIcon = LoadIcon(wc.hInstance, MAKEINTRESOURCE(1));   // launcher.rc's
	RegisterClassW(&wc);
	DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	s_width = (int)(W * s_scale + 0.5f);
	s_height = (int)(H * s_scale + 0.5f);
	RECT rect = { 0, 0, s_width, s_height };
	AdjustWindowRect(&rect, style, FALSE);
	int w = rect.right - rect.left, h = rect.bottom - rect.top;
	HWND window = s_window = CreateWindowW(wc.lpszClassName, L"Jet Set Radio Future", style, (GetSystemMetrics(SM_CXSCREEN) - w) / 2,
	                                       (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr, instance, nullptr);
	// the window's picture: a bitmap of its own pixels
	BITMAPINFO info = { { sizeof(BITMAPINFOHEADER), s_width, -s_height, 1, 32, BI_RGB } };
	s_memory = CreateCompatibleDC(nullptr);
	HBITMAP bitmap = CreateDIBSection(s_memory, &info, DIB_RGB_COLORS, (void **)&s_pixels, nullptr, 0);
	SelectObject(s_memory, bitmap);
	if (Shoot(bitmap)) return 0;
	DragAcceptFiles(window, TRUE);
	pads::Start();
	SetTimer(window, 1, 33, nullptr);
	StartMusic(window);   // the custom music's songs the cache lacks, from now, whatever the setting (one turned on later finds them done)

	ShowWindow(window, show);
	MSG message;
	while (GetMessageW(&message, nullptr, 0, 0)) {
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}
	return 0;
}

#else  // !_WIN32: SDL's window

static bool Shoot() {
	wchar_t path[MAX_PATH];
	if (!GetEnvironmentVariableW(L"JSRF_LAUNCHER_SHOT", path, MAX_PATH) || !ShotDraw()) return true;
	std::vector<uint32_t> opaque(s_pixels, s_pixels + (size_t)s_width * s_height);
	for (uint32_t & pixel : opaque) pixel |= 0xFF000000;
	HostPngSave(path, opaque.data(), (UINT)s_width, (UINT)s_height, true);
	return true;
}

#ifdef __APPLE__
// A Jet2 downloaded and unpacked is in quarantine: macOS asks once whether Jet2.app may open (Open Anyway, in Privacy &
// Security), and until then it runs it from a copy of its own in a random folder (App Translocation), where nothing
// is beside it. Once it runs, the launcher takes the quarantine off its own folder: off the game, which it starts and
// which macOS would refuse, and off its libraries. A launcher run as a translocated copy does so to the folder it was
// copied from, opens that one and ends.
static void Unquarantine(const fs::path & folder) {
	std::error_code error;
	for (auto & entry : fs::directory_iterator(folder, error)) {
		std::string name = entry.path().filename().string();
		if (name == "game" || name == "game.partial" || name == "save" || name == "cache" || name == "mods" || name == "custom") continue;   // (none of them is run)
		removexattr(entry.path().c_str(), "com.apple.quarantine", XATTR_NOFOLLOW);
		if (entry.is_directory(error))
			for (auto & inner : fs::recursive_directory_iterator(entry.path(), error))
				removexattr(inner.path().c_str(), "com.apple.quarantine", XATTR_NOFOLLOW);
	}
}

// true when the original was opened and this copy is to end
static bool LeaveTranslocation() {
	CFURLRef bundle = CFBundleCopyBundleURL(CFBundleGetMainBundle());
	if (!bundle) return false;
	char path[4096] = "";
	CFURLGetFileSystemRepresentation(bundle, true, (UInt8 *)path, sizeof path);
	bool moved = false;
	if (strstr(path, "/AppTranslocation/")) {
		void * security = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY);
		auto original = security ? (CFURLRef (*)(CFURLRef, CFErrorRef *))dlsym(security, "SecTranslocateCreateOriginalPathForURL") : nullptr;
		if (CFURLRef from = original ? original(bundle, nullptr) : nullptr) {
			char app[4096] = "";
			CFURLGetFileSystemRepresentation(from, true, (UInt8 *)app, sizeof app);
			CFRelease(from);
			Unquarantine(fs::path(app).parent_path());
			char open[] = "/usr/bin/open", n[] = "-n";
			char * argv[] = { open, n, app, nullptr };
			pid_t pid;
			moved = !posix_spawn(&pid, open, nullptr, nullptr, argv, environ);
		}
	}
	CFRelease(bundle);
	return moved;
}
#endif

static float MouseUnit(float x) { return x * s_density / s_scale; }

static void Frame(SDL_Renderer * renderer, SDL_Texture *& texture) {
	if (!s_dirty) return;
	s_dirty = false;
	Render();
	if (!texture || texture->w != s_width || texture->h < s_height) {
		if (texture) SDL_DestroyTexture(texture);
		texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, s_width, s_height);
	}
	SDL_Rect part = { 0, 0, s_width, s_height };
	SDL_UpdateTexture(texture, &part, s_pixels, s_width * 4);
	SDL_FRect from = { 0, 0, (float)s_width, (float)s_height };
	SDL_RenderClear(renderer);
	SDL_RenderTexture(renderer, texture, &from, nullptr);
	SDL_RenderPresent(renderer);
	FindHover();   // what was drawn may have moved under the mouse
}

#ifdef __ANDROID__
extern "C" int SDL_main(int, char **) {
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#else
int main(int, char **) {
#endif
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS)) {
		fprintf(stderr, "launcher: SDL could not start: %s\n", SDL_GetError());
		return 1;
	}
	s_folder = Folder();
#ifdef __APPLE__
	if (LeaveTranslocation()) return 0;
	Unquarantine(fs::path(Narrow(s_folder.c_str())));
#endif
	s_posted = SDL_RegisterEvents(1);
	// for tests (tools/test.py's way): JSRF_LAUNCHER_UNPACK=image unpacks it beside the launcher, says why it failed if
	// it did, and ends
	wchar_t image[MAX_PATH];
	if (GetEnvironmentVariableW(L"JSRF_LAUNCHER_UNPACK", image, MAX_PATH)) {
		const wchar_t * error = Unpack(image, nullptr);
		if (error) fprintf(stderr, "launcher: %s\n", Utf8(error).c_str());
		return error ? 1 : 0;
	}
#ifndef __ANDROID__
	if (GetEnvironmentVariableW(L"JSRF_LAUNCHER_APK", image, MAX_PATH)) {   // and this makes the Android app, as the file named
		const wchar_t * error = PackApp(image, nullptr);
		if (error) fprintf(stderr, "launcher: %s\n", Utf8(error).c_str());
		return error ? 1 : 0;
	}
#endif
	bool shooting = GetEnvironmentVariableW(L"JSRF_LAUNCHER_SHOT", nullptr, 0) != 0;
	if (!shooting && Update()) return 0;
	if (!LoadFont()) {
		MessageBoxW(nullptr, L"The hd folder is not beside the launcher. Unpack the whole release again.", L"Jet Set Radio Future", MB_ICONERROR);
		return 1;
	}

#ifdef __ANDROID__
	// the screen's own size is the one it has, and more than its GPU may draw: sizes of its proportions below it
	s_modes.push_back({ GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) });
	for (int height : { 480, 600, 720, 900, 1080, 1440 })
		if (height < s_modes[0].second) s_modes.push_back({ (int)((long long)height * s_modes[0].first / s_modes[0].second + 1) & ~1, height });
	s_modes.push_back({ 640, 480 });
	std::sort(s_modes.begin(), s_modes.end());
	s_modes.erase(std::unique(s_modes.begin(), s_modes.end()), s_modes.end());
#else
	// the common resolutions that fit the desktop, and its own (host/modes.h)
	s_modes = modes::List(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
#endif
	FindMissions();
	Options o = Read();
	if (!o.width) {
		o.width = GetSystemMetrics(SM_CXSCREEN);
		o.height = GetSystemMetrics(SM_CYSCREEN);
#ifdef __ANDROID__
		// as a new player has them on a phone: no more than 1080 rows, 2x MSAA, shown at the screen's refresh
		for (auto & mode : s_modes)
			if (mode.second <= 1080 && mode.first > mode.second * 4 / 3) o.width = mode.first, o.height = mode.second;
		o.msaa = 2;
		o.vsync = true;
#endif
	}
	LoadSettings(o);
	BuildPages();
	LookForGame();

	// the window: 1280 x 800 of the desktop's units, drawn at its pixels' density; smaller only on a desktop without
	// the room for it. Never resized after.
	int windowW = WINDOW_W, windowH = WINDOW_H;
	SDL_Rect usable;
	if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable) && (usable.w < windowW || usable.h * 0.92f < windowH)) {
		float fit = (std::min)((float)usable.w / windowW, usable.h * 0.92f / windowH);
		windowW = (int)(windowW * fit), windowH = (int)(windowH * fit);
	}
#ifdef __ANDROID__
	s_sdl = SDL_CreateWindow("Jet Set Radio Future", windowW, windowH, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
#else
	s_sdl = SDL_CreateWindow("Jet Set Radio Future", windowW, windowH, SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
#endif
	if (!s_sdl) {
		fprintf(stderr, "launcher: no window: %s\n", SDL_GetError());
		return 1;
	}
	s_window = (HWND)s_sdl;
	s_density = SDL_GetWindowPixelDensity(s_sdl);
	if (s_density <= 0) s_density = 1;
	s_scale = windowW * s_density / W;
#ifdef __ANDROID__
	// the whole screen is the window: the launcher is in the middle of it, as large as it goes (SDL's letterbox, below)
	s_density = 1;
	s_scale = (std::min)(GetSystemMetrics(SM_CXSCREEN) / W, GetSystemMetrics(SM_CYSCREEN) / H);
#endif
	wchar_t percent[16];
	if (shooting && GetEnvironmentVariableW(L"JSRF_LAUNCHER_SCALE", percent, 16)) s_scale = _wtoi(percent) / 100.0f;
	s_width = (int)(W * s_scale + 0.5f);
	s_height = (int)(H * s_scale + 0.5f);
	s_pixels = (uint32_t *)calloc((size_t)s_width * s_height, 4);
	if (shooting) return Shoot() ? 0 : 1;
	SDL_SetWindowPosition(s_sdl, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
	SDL_Renderer * renderer = SDL_CreateRenderer(s_sdl, nullptr);
	if (!renderer) {
		fprintf(stderr, "launcher: no renderer: %s\n", SDL_GetError());
		return 1;
	}
#ifdef __ANDROID__
	SDL_SetRenderLogicalPresentation(renderer, s_width, s_height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
#endif
	SDL_Texture * texture = nullptr;
	SetWindowIcon(s_sdl);
	pads::Start();
	StartMusic(s_window);   // the custom music's songs the cache lacks, from now, whatever the setting (one turned on later finds them done)
	SDL_ShowWindow(s_sdl);
	SDL_RaiseWindow(s_sdl);

	Uint64 padNext = 0;
	while (!s_closed) {
		SDL_Event event;
		Uint64 now = SDL_GetTicks();
		if (now >= padNext) {
			Pad(s_window);
			padNext = now + 33;
		}
		Frame(renderer, texture);
		if (!SDL_WaitEventTimeout(&event, (Sint32)(padNext > now ? padNext - now : 1))) continue;
		do {
#ifdef __ANDROID__
			SDL_ConvertEventToRenderCoordinates(renderer, &event);
#endif
			switch (event.type) {
			case SDL_EVENT_RENDER_DEVICE_RESET:
			case SDL_EVENT_RENDER_TARGETS_RESET:   // (the app was in the background: what was drawn is gone)
				if (texture) SDL_DestroyTexture(texture);
				texture = nullptr;
				s_dirty = true;
				break;
			case SDL_EVENT_QUIT:
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				if (Closing()) s_closed = true;
				break;
			case SDL_EVENT_WINDOW_EXPOSED:
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
				s_dirty = true;
				break;
			case SDL_EVENT_MOUSE_MOTION:
				s_mouseX = MouseUnit(event.motion.x), s_mouseY = MouseUnit(event.motion.y);
				if (s_dragging) DragScroll(), Redraw();
				FindHover();
				break;
			case SDL_EVENT_WINDOW_MOUSE_LEAVE:
				s_mouseX = s_mouseY = -1;
				FindHover();
				break;
			case SDL_EVENT_MOUSE_BUTTON_DOWN: {
				s_mouseX = MouseUnit(event.button.x), s_mouseY = MouseUnit(event.button.y);
				int button = event.button.button;
				int key = button == SDL_BUTTON_LEFT ? VK_LBUTTON : button == SDL_BUTTON_RIGHT ? VK_RBUTTON : button == SDL_BUTTON_MIDDLE ? VK_MBUTTON
				          : button == SDL_BUTTON_X1 ? VK_XBUTTON1 : VK_XBUTTON2;
				if (WaitMouse(key)) { Redraw(); break; }
				if (button == SDL_BUTTON_LEFT) {
					FindHover();
					Click(s_window, s_hover);
				} else if (button == SDL_BUTTON_RIGHT) {   // a key's box: no key
					if (s_hover.action == A_CELL && s_hover.b < 2) s_controlKeys[s_hover.a][s_hover.b] = 0;
					s_waitRow = -1;
				}
				Redraw();
				break;
			}
			case SDL_EVENT_MOUSE_BUTTON_UP:
				if (event.button.button == SDL_BUTTON_LEFT) {
					if (s_dragging) ReleaseCapture();
					s_dragging = false;
				}
				break;
			case SDL_EVENT_MOUSE_WHEEL:
				if (s_drop >= 0) {
					s_dropScroll -= (int)(event.wheel.y * 3);
					Redraw();
				}
				break;
			case SDL_EVENT_KEY_DOWN: {
				int key = KeyOf(event.key);
				if (key) Key(s_window, key);
				Redraw();
				break;
			}
			case SDL_EVENT_DROP_FILE:
				if (event.drop.data) {
					if (HaveGame()) MessageBoxW(s_window, L"The game is already unpacked. Press Play.", L"Jet Set Radio Future", MB_OK);
					else StartUnpack(s_window, Wide(event.drop.data), false);
				}
				break;
			default:
				if (event.type == s_posted) {
					UINT message = (UINT)event.user.code;
					if (message == WM_CLOSE) {
						if (Closing()) s_closed = true;
					} else if (message == WM_DISC_CHOSEN) {
						std::wstring * disc = (std::wstring *)event.user.data2;
						if (!HaveGame()) StartUnpack(s_window, *disc, event.user.data1 != nullptr);
						delete disc;
					} else {
						Posted(s_window, message, (WPARAM)(intptr_t)event.user.data1, (LPARAM)(intptr_t)event.user.data2);
					}
				}
				break;
			}
		} while (!s_closed && SDL_PollEvent(&event));
	}
	if (texture) SDL_DestroyTexture(texture);
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(s_sdl);
	SDL_Quit();
	return 0;
}
#endif
