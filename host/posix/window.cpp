// The game's window on the systems that are not Windows: SDL's. What the window is for every system, the settings and
// what the game asks of them, is host/window.cpp; this is what that file has Windows do itself: the window and its
// icon, its size in fullscreen and out of it, the events, and the keys, the mouse and the clipboard that the host's
// other units ask Windows for (winuser.h).
//
// SDL's video and events belong to one thread, the one that makes the window: the game's. Everything here is called
// on it. Sizes are in pixels to the host, as on Windows; SDL counts a window's in the desktop's own units, which on a
// scaled desktop are larger than a pixel (the window's pixel density is how many pixels each is).
#include <SDL3/SDL.h>
#include <windows.h>
#include <winuser.h>
#include <algorithm>
#include <string>
#include <vector>
#include "video.h"
#include "gpu.h"
#include "host.h"
#include "titleicon.h"
#ifdef __APPLE__
// (the Objective-C runtime's own two, declared here: its headers' BOOL is not windows.h's)
extern "C" void * sel_registerName(const char * name);
extern "C" void objc_msgSend(void);
#endif

std::wstring HostDataFolder();                                        // host/files.cpp
extern "C" int HostNetKey(unsigned message, unsigned long long key);  // host/net.cpp: the chat's keys
void HostReadOptions();                                               // host/window.cpp
void HostFitWindow();
void HostMouseMoved(int x, int y);
bool HostMouseLook();

static SDL_Window * Window() { return (SDL_Window *)g_window; }

// SDL's video, started by whichever asks for the monitor or the window first
static void Start() {
	static bool started;
	if (started) return;
	started = true;
	// characters typed are asked for all the time, for the chat: not with a keyboard drawn on the screen
	SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
	// the background mode (tests, HostBackground): on macOS an app of the background (no icon in the Dock, never made
	// the active one), whose window is not activated when shown
	if (HostBackground()) {
		SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
		SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");
	}
	if (!SDL_Init(SDL_INIT_VIDEO)) HostFatal("SDL has no display: %s", SDL_GetError());
}

// The monitor the game's window is on (the primary one before there is a window).
static SDL_DisplayID Display() {
	Start();
	SDL_DisplayID display = g_window ? SDL_GetDisplayForWindow(Window()) : 0;
	return display ? display : SDL_GetPrimaryDisplay();
}

// How many pixels one of the desktop's units is on a monitor
static float Density(SDL_DisplayID display) {
	const SDL_DisplayMode * mode = SDL_GetDesktopDisplayMode(display);
	return mode && mode->pixel_density > 0 ? mode->pixel_density : 1.0f;
}

void HostMonitorSize(int & width, int & height) {
	width = height = 0;
	const SDL_DisplayMode * mode = SDL_GetDesktopDisplayMode(Display());
	if (!mode) return;
	float density = mode->pixel_density > 0 ? mode->pixel_density : 1.0f;
	width = (int)(mode->w * density + 0.5f);
	height = (int)(mode->h * density + 0.5f);
}

// The largest picture a window on the monitor holds: the part of the desktop that is free, less the window's frame
// where the system tells its size (it does of a window that is shown, with a frame of the system's).
bool HostWindowRoom(int & width, int & height) {
	SDL_DisplayID display = Display();
	SDL_Rect usable;
	if (!SDL_GetDisplayUsableBounds(display, &usable)) return false;
	int top = 0, left = 0, bottom = 0, right = 0;
	if (g_window) SDL_GetWindowBordersSize(Window(), &top, &left, &bottom, &right);
	float density = Density(display);
	width = (int)((usable.w - left - right) * density);
	height = (int)((usable.h - top - bottom) * density);
	return true;
}

void HostDisplayModes(std::vector<std::pair<int, int>> & modes) {
	int count = 0;
	SDL_DisplayMode ** list = SDL_GetFullscreenDisplayModes(Display(), &count);
	for (int i = 0; list && i < count; i++) {
		float density = list[i]->pixel_density > 0 ? list[i]->pixel_density : 1.0f;
		int width = (int)(list[i]->w * density + 0.5f), height = (int)(list[i]->h * density + 0.5f);
		if (width >= 640 && height >= 480) modes.push_back({ width, height });
	}
	SDL_free(list);
}

// ---- the keys ------------------------------------------------------------------------------------------------------
// A key is Windows' number to the host. A letter or a digit is the key that types it on the keyboard's layout, as on
// Windows (where the layout has no such key, the one in its place on an American keyboard); every other key is the
// one in its place.

static const struct { int key; SDL_Scancode scan; } s_keys[] = {
	{ VK_BACK, SDL_SCANCODE_BACKSPACE }, { VK_TAB, SDL_SCANCODE_TAB }, { VK_RETURN, SDL_SCANCODE_RETURN },
	{ VK_RETURN, SDL_SCANCODE_KP_ENTER }, { VK_SHIFT, SDL_SCANCODE_LSHIFT }, { VK_SHIFT, SDL_SCANCODE_RSHIFT },
	{ VK_CONTROL, SDL_SCANCODE_LCTRL }, { VK_CONTROL, SDL_SCANCODE_RCTRL }, { VK_MENU, SDL_SCANCODE_LALT },
	{ VK_MENU, SDL_SCANCODE_RALT }, { VK_PAUSE, SDL_SCANCODE_PAUSE }, { VK_CAPITAL, SDL_SCANCODE_CAPSLOCK },
	{ VK_ESCAPE, SDL_SCANCODE_ESCAPE }, { VK_SPACE, SDL_SCANCODE_SPACE }, { VK_PRIOR, SDL_SCANCODE_PAGEUP },
	{ VK_NEXT, SDL_SCANCODE_PAGEDOWN }, { VK_END, SDL_SCANCODE_END }, { VK_HOME, SDL_SCANCODE_HOME },
	{ VK_LEFT, SDL_SCANCODE_LEFT }, { VK_UP, SDL_SCANCODE_UP }, { VK_RIGHT, SDL_SCANCODE_RIGHT },
	{ VK_DOWN, SDL_SCANCODE_DOWN }, { VK_SNAPSHOT, SDL_SCANCODE_PRINTSCREEN }, { VK_INSERT, SDL_SCANCODE_INSERT },
	{ VK_DELETE, SDL_SCANCODE_DELETE }, { VK_LWIN, SDL_SCANCODE_LGUI }, { VK_RWIN, SDL_SCANCODE_RGUI },
	{ VK_APPS, SDL_SCANCODE_APPLICATION }, { VK_NUMPAD0, SDL_SCANCODE_KP_0 }, { VK_NUMPAD1, SDL_SCANCODE_KP_1 },
	{ VK_NUMPAD2, SDL_SCANCODE_KP_2 }, { VK_NUMPAD3, SDL_SCANCODE_KP_3 }, { VK_NUMPAD4, SDL_SCANCODE_KP_4 },
	{ VK_NUMPAD5, SDL_SCANCODE_KP_5 }, { VK_NUMPAD6, SDL_SCANCODE_KP_6 }, { VK_NUMPAD7, SDL_SCANCODE_KP_7 },
	{ VK_NUMPAD8, SDL_SCANCODE_KP_8 }, { VK_NUMPAD9, SDL_SCANCODE_KP_9 }, { VK_MULTIPLY, SDL_SCANCODE_KP_MULTIPLY },
	{ VK_ADD, SDL_SCANCODE_KP_PLUS }, { VK_SUBTRACT, SDL_SCANCODE_KP_MINUS }, { VK_DECIMAL, SDL_SCANCODE_KP_PERIOD },
	{ VK_DIVIDE, SDL_SCANCODE_KP_DIVIDE }, { VK_F1, SDL_SCANCODE_F1 }, { VK_F2, SDL_SCANCODE_F2 },
	{ VK_F3, SDL_SCANCODE_F3 }, { VK_F4, SDL_SCANCODE_F4 }, { VK_F5, SDL_SCANCODE_F5 }, { VK_F6, SDL_SCANCODE_F6 },
	{ VK_F7, SDL_SCANCODE_F7 }, { VK_F8, SDL_SCANCODE_F8 }, { VK_F9, SDL_SCANCODE_F9 }, { VK_F10, SDL_SCANCODE_F10 },
	{ VK_F11, SDL_SCANCODE_F11 }, { VK_F12, SDL_SCANCODE_F12 }, { VK_NUMLOCK, SDL_SCANCODE_NUMLOCKCLEAR },
	{ VK_SCROLL, SDL_SCANCODE_SCROLLLOCK }, { VK_LSHIFT, SDL_SCANCODE_LSHIFT }, { VK_RSHIFT, SDL_SCANCODE_RSHIFT },
	{ VK_LCONTROL, SDL_SCANCODE_LCTRL }, { VK_RCONTROL, SDL_SCANCODE_RCTRL }, { VK_LMENU, SDL_SCANCODE_LALT },
	{ VK_RMENU, SDL_SCANCODE_RALT }, { VK_OEM_1, SDL_SCANCODE_SEMICOLON }, { VK_OEM_PLUS, SDL_SCANCODE_EQUALS },
	{ VK_OEM_COMMA, SDL_SCANCODE_COMMA }, { VK_OEM_MINUS, SDL_SCANCODE_MINUS }, { VK_OEM_PERIOD, SDL_SCANCODE_PERIOD },
	{ VK_OEM_2, SDL_SCANCODE_SLASH }, { VK_OEM_3, SDL_SCANCODE_GRAVE }, { VK_OEM_4, SDL_SCANCODE_LEFTBRACKET },
	{ VK_OEM_5, SDL_SCANCODE_BACKSLASH }, { VK_OEM_6, SDL_SCANCODE_RIGHTBRACKET }, { VK_OEM_7, SDL_SCANCODE_APOSTROPHE },
	{ VK_OEM_102, SDL_SCANCODE_NONUSBACKSLASH } };

static bool LetterOrDigit(int key) { return (key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'); }

// Where a letter's or a digit's key is on an American keyboard
static SDL_Scancode PlaceOf(int key) {
	if (key >= 'A') return (SDL_Scancode)(SDL_SCANCODE_A + (key - 'A'));
	return key == '0' ? SDL_SCANCODE_0 : (SDL_Scancode)(SDL_SCANCODE_1 + (key - '1'));
}

// SDL's key of one of Windows', or none
static SDL_Scancode ScancodeOf(int key) {
	if (LetterOrDigit(key)) {
		SDL_Scancode scan = SDL_GetScancodeFromKey((SDL_Keycode)(key >= 'A' ? key + 32 : key), nullptr);
		return scan != SDL_SCANCODE_UNKNOWN ? scan : PlaceOf(key);
	}
	for (auto & k : s_keys)
		if (k.key == key) return k.scan;
	return SDL_SCANCODE_UNKNOWN;
}

// Windows' key of a key pressed, or 0: Shift, Ctrl and Alt are one key each whichever side's it is, as a window on
// Windows is told
static int KeyOf(const SDL_KeyboardEvent & event) {
	if (event.key >= 'a' && event.key <= 'z') return (int)event.key - 32;
	if (event.key >= '0' && event.key <= '9') return (int)event.key;
	for (auto & k : s_keys)
		if (k.scan == event.scancode) return k.key;
	for (int key = '0'; key <= 'Z'; key++)
		if (LetterOrDigit(key) && PlaceOf(key) == event.scancode) return key;
	return 0;
}

// The keyboard and the mouse as they are now, read from the system once a millisecond at most: SDL has them as of its
// events, which HostPumpMessages takes once a frame, and the game reads its keys every tick.
static void Refresh() {
	static Uint64 refreshed;
	Uint64 now = SDL_GetTicks();
	if (now == refreshed) return;
	refreshed = now;
	SDL_PumpEvents();
}

static bool Down(int key) {
	if (!g_window) return false;
	Refresh();
	if (key >= VK_LBUTTON && key <= VK_XBUTTON2) {
		static const SDL_MouseButtonFlags buttons[] = { 0, SDL_BUTTON_LMASK, SDL_BUTTON_RMASK, 0, SDL_BUTTON_MMASK,
		                                                SDL_BUTTON_X1MASK, SDL_BUTTON_X2MASK };
		return (SDL_GetMouseState(nullptr, nullptr) & buttons[key]) != 0;
	}
	int count = 0;
	const bool * keys = SDL_GetKeyboardState(&count);
	if (LetterOrDigit(key)) {
		SDL_Scancode scan = ScancodeOf(key);
		return scan < count && keys[scan];
	}
	for (auto & k : s_keys)
		if (k.key == key && k.scan < count && keys[k.scan]) return true;
	return false;
}

SHORT GetAsyncKeyState(int key) { return Down(key) ? (SHORT)0x8000 : 0; }
SHORT GetKeyState(int key) { return Down(key) ? (SHORT)0x8000 : 0; }

HWND GetForegroundWindow(void) { return g_window && SDL_GetKeyboardFocus() == Window() ? g_window : nullptr; }

BOOL SetWindowTextA(HWND window, const char * text) { return window && SDL_SetWindowTitle((SDL_Window *)window, text); }

// A key's name for a hint on the screen (host/input.cpp), as the keyboard's layout has it; false when it has none
bool HostKeyName(int key, char * name, int size) {
	SDL_Scancode scan = ScancodeOf(key);
	if (scan == SDL_SCANCODE_UNKNOWN) return false;
	const char * text = SDL_GetKeyName(SDL_GetKeyFromScancode(scan, SDL_KMOD_NONE, false));
	if (!text || !text[0]) return false;
	snprintf(name, size, "%s", text);
	return true;
}

// ---- the mouse and the clipboard -----------------------------------------------------------------------------------

// Whether the pointer is over the picture: not the window's title or its edge, nor another window
bool HostPointerInWindow() { return g_window && SDL_GetMouseFocus() == Window(); }

// Mouse look's hold of the pointer (host/input.cpp): hidden and kept in the window, where the mouse's own motion
// comes (not the pointer's, which stops at the screen's edge), or let go
void HostMouseHold(bool hold) {
	if (HostBackground()) return;   // (a test never holds the pointer)
	if (g_window && SDL_GetWindowRelativeMouseMode(Window()) != hold) SDL_SetWindowRelativeMouseMode(Window(), hold);
}

std::string HostClipboardGet() {
	std::string text;
	if (char * held = SDL_GetClipboardText()) {
		text = held;
		SDL_free(held);
	}
	return text;
}

void HostClipboardSet(const char * text) { SDL_SetClipboardText(text); }

// Whether the display the window is on shows HDR now, and the brightest it shows, in nits: SDL has it as a factor of
// the white of the desktop, and that white as a factor of 80 nits.
bool gpu::DisplayHdr(HWND window, float * peak) {
	SDL_Window * w = (SDL_Window *)window;
	if (!w || !SDL_GetBooleanProperty(SDL_GetDisplayProperties(SDL_GetDisplayForWindow(w)), SDL_PROP_DISPLAY_HDR_ENABLED_BOOLEAN, false))
		return false;
	SDL_PropertiesID properties = SDL_GetWindowProperties(w);
	float white = SDL_GetFloatProperty(properties, SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT, 1.0f);
	float headroom = SDL_GetFloatProperty(properties, SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT, 1.0f);
	if (peak && headroom > 1.0f) *peak = 80.0f * white * headroom;
	return true;
}

// ---- the window ----------------------------------------------------------------------------------------------------

// The game's title image as an icon of one size (titleicon.h makes it as Windows' icons are: rows of blue, green, red
// and alpha from the bottom up, after a header of 40 bytes)
static SDL_Surface * IconSurface(int size) {
	std::vector<BYTE> image = IconImage(size);
	SDL_Surface * surface = SDL_CreateSurface(size, size, SDL_PIXELFORMAT_BGRA32);
	if (!surface) return nullptr;
	for (int y = 0; y < size; y++)
		memcpy((BYTE *)surface->pixels + (size_t)y * surface->pitch, &image[40 + (size_t)(size - 1 - y) * size * 4], (size_t)size * 4);
	return surface;
}

void HostResizeWindow();

void HostCreateWindow() {
	Start();
	HostReadOptions();
	HostFitWindow();
	// Vulkan draws to it (host/gpu_vulkan.cpp), on macOS Metal (host/gpu_metal.mm), in pixels whatever the desktop's scale
#ifdef __APPLE__
	const SDL_WindowFlags api = getenv("JSRF_RENDERER") && !strcmp(getenv("JSRF_RENDERER"), "vulkan") ? SDL_WINDOW_VULKAN : SDL_WINDOW_METAL;
#else
	const SDL_WindowFlags api = SDL_WINDOW_VULKAN;
#endif
	// (in the background mode the window takes no focus: a test leaves the keyboard and the pointer where they were)
	const SDL_WindowFlags background = HostBackground() ? SDL_WINDOW_NOT_FOCUSABLE : 0;
	g_window = SDL_CreateWindow("Jet2", 640, 480, api | background | SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
	if (!g_window) HostFatal("SDL made no window: %s", SDL_GetError());
	// the icon is the game's title image, made from the disc here: at each size a desktop may show it at
	if (ReadTitleImage(HostDataFolder() + L"default.xbe")) {
		if (SDL_Surface * icon = IconSurface(64)) {
			for (int size : { 16, 32, 48, 128 }) {
				if (SDL_Surface * other = IconSurface(size)) {
					SDL_AddSurfaceAlternateImage(icon, other);
					SDL_DestroySurface(other);
				}
			}
			SDL_SetWindowIcon(Window(), icon);
			SDL_DestroySurface(icon);
		}
	}
	if (!HostBackground()) SDL_StartTextInput(Window());
	HostResizeWindow();
	SDL_ShowWindow(Window());
	SDL_SyncWindow(Window());
#ifdef __APPLE__
	// and it goes behind every other window, as the Windows host's does (orderBack:)
	if (HostBackground())
		if (void * window = SDL_GetPointerProperty(SDL_GetWindowProperties(Window()), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr))
			((void (*)(void *, void *, void *))objc_msgSend)(window, sel_registerName("orderBack:"), nullptr);
#endif
}

// The window for the options: in fullscreen a borderless one over the whole monitor (host/device.cpp scales the picture
// into it), else one of the resolution chosen, in the middle of the monitor. The system does as it is asked in its own
// time; this waits until it has, so that the window's buffers are made at the size it is left at.
void HostResizeWindow() {
	HostFitWindow();
	SDL_Window * window = Window();
	if (g_options.fullscreen) {
		SDL_SetWindowFullscreen(window, true);
	} else {
		SDL_DisplayID display = Display();
		SDL_SetWindowFullscreen(window, false);
		if (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) SDL_RestoreWindow(window);
		float density = SDL_GetWindowPixelDensity(window);
		if (density <= 0) density = 1.0f;
		SDL_SetWindowSize(window, (int)(g_options.width / density + 0.5f), (int)(g_options.height / density + 0.5f));
		SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(display), SDL_WINDOWPOS_CENTERED_DISPLAY(display));
	}
	if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN)) SDL_SyncWindow(window);
}

[[noreturn]] static void Close() {
	ExitProcess(0);
}

// A character typed, for the chat
static void Typed(unsigned character) { HostNetKey(WM_CHAR, character); }

static void KeyDown(const SDL_KeyboardEvent & event) {
	int key = KeyOf(event);
	// with Alt a key is the system's, not the chat's: Alt+F4 closes the window where the desktop does not itself, and
	// Alt+Enter and F11 switch between the window and fullscreen (Modern; not while the key repeats)
	if (event.mod & SDL_KMOD_ALT) {
		if (key == VK_F4) Close();
		if (key == VK_RETURN && !event.repeat) HostToggleFullscreen();
		return;
	}
	if (key && !HostNetKey(WM_KEYDOWN, key)) {
		if (key == VK_F12) g_dumpRequested = true;
		if (key == VK_F11 && !event.repeat) HostToggleFullscreen();
	}
	// the keys that are characters to a window on Windows and none to SDL: the chat ends and corrects a line by them
	if (event.mod & SDL_KMOD_CTRL) return;
	if (key == VK_BACK) Typed('\b');
	if (key == VK_TAB) Typed('\t');
	if (key == VK_RETURN) Typed('\r');
	if (key == VK_ESCAPE) Typed(27);
}

// The characters of what was typed, which SDL gives as UTF-8
static void Text(const char * text) {
	const unsigned char * s = (const unsigned char *)text;
	while (*s) {
		unsigned c = *s++;
		int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
		if (more) c &= 0x3F >> more;
		for (; more && (*s & 0xC0) == 0x80; more--) c = c << 6 | (*s++ & 0x3F);
		Typed(c);
	}
}

void HostPumpMessages() {
	SDL_Event event;
	while (SDL_PollEvent(&event)) {
		switch (event.type) {
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			// (a test's window is to take none: said, so a test can tell)
			if (HostBackground()) HostLog("background: the window took the focus");
			break;
		case SDL_EVENT_QUIT:
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			Close();
		case SDL_EVENT_MOUSE_MOTION: {
			// the mouse's motion, for mouse look: whole counts, the rest of one kept for the next
			static float restX, restY;
			if (event.motion.which == SDL_TOUCH_MOUSEID) break;
			restX += event.motion.xrel, restY += event.motion.yrel;
			int x = (int)restX, y = (int)restY;
			restX -= x, restY -= y;
			if (x || y) HostMouseMoved(x, y);
			break;
		}
		case SDL_EVENT_KEY_DOWN:
			KeyDown(event.key);
			break;
		case SDL_EVENT_TEXT_INPUT:
			Text(event.text.text);
			break;
		}
	}
	// no pointer over the picture in fullscreen, nor with mouse look
	static int hidden = -1;
	int hide = (g_options.fullscreen || HostMouseLook()) && !HostBackground();
	if (hide != hidden) {
		hidden = hide;
		if (hide) SDL_HideCursor();
		else SDL_ShowCursor();
	}
}
