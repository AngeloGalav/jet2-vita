// Windows' numbers of the keys and SDL's, both ways: for the game's window (host/posix/window.cpp) and the launcher's
// (launch/launcher.cpp), which write and read the same numbers in jsrf.ini. A letter or a digit is the key that types
// it on the keyboard's layout, as on Windows (where the layout has no such key, the one in its place on an American
// keyboard); every other key is the one in its place.
#pragma once
#include <SDL3/SDL.h>
#include <windows.h>
#include <winuser.h>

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
	{ VK_OEM_102, SDL_SCANCODE_NONUSBACKSLASH },
	{ VK_ESCAPE, SDL_SCANCODE_AC_BACK } };   // (Android's Back)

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
