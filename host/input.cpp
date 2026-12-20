// The Xbox's gamepads: the PC's pads (host/pads.h), and the keyboard on the first port.
#include <math.h>
#include <windows.h>
#ifdef _WIN32
#include <xinput.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "video.h"
#include "host.h"
#include "inputlog.h"
#include "pads.h"
#include "net.h"

struct XDeviceType { int unused; };
extern "C" XDeviceType XDEVICE_TYPE_GAMEPAD_TABLE = {}, XDEVICE_TYPE_MEMORY_UNIT_TABLE = {};

#pragma pack(push, 1)
struct XPad {
	WORD buttons;
	BYTE analog[8];      // A, B, X, Y, black, white, left trigger, right trigger
	SHORT lx, ly, rx, ry;
};
#pragma pack(pop)
struct XPadState {
	DWORD packet;
	XPad pad;
};

// The pads are host/pads.h's: XInput's, and Sony's, Nintendo's and other HID pads (SDL's on the systems that are not
// Windows). XInput is loaded before main (see pads::Load).
static struct PadLoader {
	PadLoader() { pads::Load(); }
} s_padLoader;

const char * HostIniPath();   // host/window.cpp

// What the keyboard and the mouse ask the window where it is SDL's (host/posix/window.cpp)
#ifndef _WIN32
bool HostPointerInWindow();                          // the pointer is over the picture
void HostMouseHold(bool hold);                       // the pointer hidden and held in the window, or let go
bool HostKeyName(int key, char * name, int size);    // a key's name as the keyboard's layout has it
#endif

// The controls as the player set them in the launcher's Controls window (pads::DEFAULT_KEYS until the player sets
// others): which of the pad's buttons is each of the game's ("pad=" of jsrf.ini, sixteen
// numbers in the order of pads::Button), and the two keys of each control ("keys=", pairs "key:key" in the order of
// pads::CONTROL_NAMES).
static int s_padMap[pads::BUTTONS];
static int s_keys[pads::CONTROLS][2];

static void ReadControls() {
	static bool read;
	if (read) return;
	read = true;
	for (int i = 0; i < pads::BUTTONS; i++) s_padMap[i] = i;
	memcpy(s_keys, pads::DEFAULT_KEYS, sizeof s_keys);
	FILE * file = fopen(HostIniPath(), "r");
	char line[512];
	while (file && fgets(line, sizeof line, file)) {
		if (!strncmp(line, "pad=", 4)) {
			const char * p = line + 4;
			for (int i = 0; i < pads::BUTTONS && p && *p; i++) {
				int from = atoi(p);
				if (from >= 0 && from < pads::BUTTONS) s_padMap[i] = from;
				p = strchr(p, ',');
				if (p) p++;
			}
		} else if (!strncmp(line, "keys=", 5)) {
			const char * p = line + 5;
			for (int i = 0; i < pads::CONTROLS && p && *p; i++) {
				int first = 0, second = 0;
				sscanf(p, "%d:%d", &first, &second);
				s_keys[i][0] = first > 0 && first < 256 ? first : 0;
				s_keys[i][1] = second > 0 && second < 256 ? second : 0;
				p = strchr(p, ',');
				if (p) p++;
			}
		}
	}
	if (file) fclose(file);
}

static bool Connected(DWORD port) {
	pads::Start();
	return port == 0 || pads::Connected((int)port);
}

static DWORD Mask() {
	DWORD mask = 0;
	for (DWORD i = 0; i < 4; i++)
		if (Connected(i)) mask |= 1 << i;
	if (net::Session()) return (1u << net::Players()) - 1;   // a network session's players, each on their port
	return InputLogMask(mask);   // logged, or a replay's (host/inputlog.cpp)
}

// the devices the game has been told of: XGetDevices and XGetDeviceChanges both tell it
static DWORD s_known;

// A key, or one of the mouse's buttons (the virtual keys below 7), which counts while the pointer is in the picture: a
// click on the window's title or its edge is not the game's
static bool Key(int key) {
	if (!key || !(GetAsyncKeyState(key) & 0x8000)) return false;
	if (key >= 7 || key == VK_CANCEL) return true;
#ifdef _WIN32
	RECT client;
	POINT pointer;
	if (!GetClientRect(g_window, &client) || !GetCursorPos(&pointer) || !ScreenToClient(g_window, &pointer)) return true;
	return PtInRect(&client, pointer) != 0;
#else
	return HostPointerInWindow();
#endif
}

// One of the game's controls, held on the keyboard
static bool Held(int control) { return Key(s_keys[control][0]) || Key(s_keys[control][1]); }

// Whether the player's last press was the keyboard's or the mouse's, not a pad's: what the hints on the screen name
static bool s_keysLast = true;

double HostGameSeconds();               // host/device.cpp
// The menu where graffiti are picked (and with them a gang) reads the D-pad alone, which on the keyboard is 1 to 4: while
// it is open (CGraffitiEditor::Exec0Default says so each tick, x64/edits.py) the arrows and W, A, S and D are the D-pad too
static double s_crossMenu = -1.0;
extern "C" void HostCrossMenu(void) { s_crossMenu = HostGameSeconds(); }

extern "C" int HostNetTyping(void);   // host/net.cpp: a line of chat is being typed
static void Keyboard(XPad & pad) {
	// the key that ends a line of chat (Enter sends it, Esc leaves it) is not Start's press too
	static bool typed;
	if (HostNetTyping()) typed = true;
	if (!HostWindowFront() || HostNetTyping()) return;
	if (typed && (Key(VK_ESCAPE) || Key(VK_RETURN))) return;
	typed = false;
	ReadControls();
	using namespace pads;
	const XPad before = pad;
	if (Held(MOVE_LEFT)) pad.lx = -32767;
	if (Held(MOVE_RIGHT)) pad.lx = 32767;
	if (Held(MOVE_DOWN)) pad.ly = -32767;
	if (Held(MOVE_UP)) pad.ly = 32767;
	if (Held(LOOK_LEFT)) pad.rx = -32767;
	if (Held(LOOK_RIGHT)) pad.rx = 32767;
	if (Held(LOOK_DOWN)) pad.ry = -32767;
	if (Held(LOOK_UP)) pad.ry = 32767;
	if (Held(UP)) pad.buttons |= 1;
	if (Held(DOWN)) pad.buttons |= 2;
	if (Held(LEFT)) pad.buttons |= 4;
	if (Held(RIGHT)) pad.buttons |= 8;
	if (s_crossMenu >= 0 && HostGameSeconds() - s_crossMenu < 0.1) {
		if (Held(MOVE_UP) || Held(LOOK_UP)) pad.buttons |= 1;
		if (Held(MOVE_DOWN) || Held(LOOK_DOWN)) pad.buttons |= 2;
		if (Held(MOVE_LEFT) || Held(LOOK_LEFT)) pad.buttons |= 4;
		if (Held(MOVE_RIGHT) || Held(LOOK_RIGHT)) pad.buttons |= 8;
	}
	if (Held(START)) pad.buttons |= 0x10;
	if (Held(BACK)) pad.buttons |= 0x20;
	if (Held(L3)) pad.buttons |= 0x40;
	if (Held(R3)) pad.buttons |= 0x80;
	if (Held(A)) pad.analog[0] = 255;
	if (Held(B)) pad.analog[1] = 255;
	if (Held(X)) pad.analog[2] = 255;
	if (Held(Y)) pad.analog[3] = 255;
	if (Held(RB)) pad.analog[4] = 255;   // black
	if (Held(LB)) pad.analog[5] = 255;   // white
	if (Held(LT)) pad.analog[6] = 255;
	if (Held(RT)) pad.analog[7] = 255;
	if (memcmp(&before, &pad, sizeof pad)) s_keysLast = true;
}

// The key of one of the controls (pads::CONTROL_NAMES' order) for a hint on the screen, "E" or "Shift": the first of its
// two that is on the keyboard, else the mouse's button. Null while the player is on a pad (whichever was pressed
// last), or the control has no key.
extern "C" const char * HostKeyHint(int control) {
	ReadControls();
	if (!s_keysLast || control < 0 || control >= pads::CONTROLS) return nullptr;
	int key = s_keys[control][0] >= 7 || !s_keys[control][1] ? s_keys[control][0] : s_keys[control][1];
	if (!key) return nullptr;
	static char text[pads::CONTROLS][24];
	char * out = text[control];
	static const struct { int key; const char * name; } names[] = {
		{ VK_SPACE, "Space" }, { VK_RETURN, "Enter" }, { VK_BACK, "Backspace" }, { VK_SHIFT, "Shift" }, { VK_CONTROL, "Ctrl" },
		{ VK_MENU, "Alt" }, { VK_TAB, "Tab" }, { VK_ESCAPE, "Esc" }, { VK_UP, "Up" }, { VK_DOWN, "Down" }, { VK_LEFT, "Left" },
		{ VK_RIGHT, "Right" }, { VK_LBUTTON, "Mouse L" }, { VK_RBUTTON, "Mouse R" }, { VK_MBUTTON, "Mouse M" },
		{ VK_XBUTTON1, "Mouse 4" }, { VK_XBUTTON2, "Mouse 5" } };
	for (auto & n : names)
		if (n.key == key) return n.name;
	if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) {
		out[0] = (char)key, out[1] = 0;
		return out;
	}
#ifdef _WIN32
	UINT scan = MapVirtualKeyA(key, MAPVK_VK_TO_VSC);
	bool extended = key == VK_INSERT || key == VK_DELETE || key == VK_HOME || key == VK_END || key == VK_PRIOR || key == VK_NEXT;
	if (!scan || !GetKeyNameTextA((LONG)(scan << 16 | (extended ? 1 << 24 : 0)), out, 24)) snprintf(out, 24, "Key %d", key);
#else
	if (!HostKeyName(key, out, 24)) snprintf(out, 24, "Key %d", key);
#endif
	return out;
}

// Mouse look (jsrf.ini "mouselook", "mousesens"): the mouse turns the camera by as much as it moves. Its turn
// of a tick goes in the pad the tick reads, so that an input log and a network session's players have it: the right
// stick's two numbers are the turn in the game's angles (65536 a circle; right and down positive) and the bit
// MOUSE_TURN of the buttons, which the Xbox's pad does not have, says so. PadState takes it out again before the game
// sees the pad, and the cameras ask for it (HostMouseTurn; src/JSRF/Event/PlayerCameraModes.cpp). A tick the mouse
// did not move in has the stick as it is. While the window is in front the pointer is hidden and held in it (Alt+Tab
// lets it go). JSRF_MOUSE="x,y" moves a mouse that many counts a second, for tests. The bit MOUSE_STEER said the turn
// was the skater's too (Locked, which is gone); the pad of an older game's log or player may still have it.
static const WORD MOUSE_TURN = 0x8000, MOUSE_STEER = 0x4000;
bool HostMouseLook();                        // host/window.cpp
void HostMouseTake(long * x, long * y);
static void Mouse(XPad & pad) {
	if (!HostMouseLook()) return;
	static const char * test = getenv("JSRF_MOUSE");
	static bool held;
	static int polls;
	static double restX, restY;   // the part of an angle not yet turned
	long dx, dy;
	HostMouseTake(&dx, &dy);
	bool active = HostWindowFront() && !HostNetTyping();
	if (test) {
		double x = 0, y = 0;
		static double partX, partY;
		sscanf(test, "%lf,%lf", &x, &y);
		partX += x / g_options.logic, partY += y / g_options.logic;
		dx = (long)partX, dy = (long)partY;
		partX -= dx, partY -= dy;
		active = true;
	} else if (active) {
		// held in the picture once the pointer is in it (the window's edge and title stay within reach until then)
#ifdef _WIN32
		RECT client;
		POINT corner = { 0, 0 }, pointer;
		GetClientRect(g_window, &client);
		ClientToScreen(g_window, &corner);
		OffsetRect(&client, corner.x, corner.y);
		if (!held && GetCursorPos(&pointer) && PtInRect(&client, pointer) && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) held = true;
		if (!held) active = false;
		else if (polls++ % 16 == 0) ClipCursor(&client);
#else
		if (!held && HostPointerInWindow() && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) held = true;
		if (!held) active = false;
		else HostMouseHold(true);
#endif
	} else if (held) {
		held = false;
		polls = 0;
#ifdef _WIN32
		ClipCursor(nullptr);
#else
		HostMouseHold(false);
#endif
	}
	if (!active) {
		restX = restY = 0;
		return;
	}
	const double perCount = 10.0 * g_options.mouseSens / 100;   // some 0.055 degrees a count
	restX += dx * perCount, restY += dy * perCount;
	int x = (int)restX, y = (int)restY;
	if (x > 32767) x = 32767;
	if (x < -32767) x = -32767;
	if (y > 32767) y = 32767;
	if (y < -32767) y = -32767;
	restX -= x, restY -= y;
	if (!x && !y) return;
	pad.rx = (SHORT)x;
	pad.ry = (SHORT)y;
	pad.buttons |= MOUSE_TURN;
}

// The mouse's turn in the pad each port's tick read, until a camera takes it
static int s_mouseTurn[4][2];

extern "C" int HostMouseTurn(int pad, int * yaw, int * pitch) {
	if (pad < 0 || pad > 3) return 0;
	*yaw = s_mouseTurn[pad][0];
	*pitch = s_mouseTurn[pad][1];
	s_mouseTurn[pad][0] = s_mouseTurn[pad][1] = 0;
	return *yaw || *pitch;
}

extern "C" {

void __stdcall XInitDevices(DWORD, void *) { s_known = Mask(); }

DWORD __stdcall XGetDevices(const XDeviceType * type) {
	if (type != &XDEVICE_TYPE_GAMEPAD_TABLE) return 0;
	return s_known = Mask();
}

BOOL __stdcall XGetDeviceChanges(const XDeviceType * type, DWORD * inserted, DWORD * removed) {
	*inserted = *removed = 0;
	if (type != &XDEVICE_TYPE_GAMEPAD_TABLE) return FALSE;
	DWORD mask = Mask();
	if (mask == s_known) return FALSE;
	*inserted = mask & ~s_known;
	*removed = s_known & ~mask;
	s_known = mask;
	return TRUE;
}

HANDLE __stdcall XInputOpen(const XDeviceType *, DWORD port, DWORD, const void *) { return (HANDLE)(DWORD_PTR)(port + 1); }
void __stdcall XInputClose(HANDLE) {}
DWORD __stdcall XInputPoll(HANDLE) { return ERROR_SUCCESS; }

}

static DWORD PadState(HANDLE device, XPadState * out);

double HostGameSeconds();               // host/device.cpp
double HostTestTime(const char * text);

// JSRF_INPUT="start@20,a@24,up@30+5,a@p2,a@m1": presses for testing, at a time in seconds of the game's clock ("p2":
// two seconds after play begins, "m1": one after the title's Load Game menu came up), held 0.1 s or the time after '+'.
// A button by its name in a test's script, down on the pad
static void Down(XPad & pad, const char * name) {
	static const char * analog[8] = { "a", "b", "x", "y", "black", "white", "lt", "rt" };
	for (int i = 0; i < 8; i++)
		if (!strcmp(name, analog[i])) pad.analog[i] = 255;
	if (!strcmp(name, "start")) pad.buttons |= 0x10;
	if (!strcmp(name, "back")) pad.buttons |= 0x20;
	if (!strcmp(name, "up")) pad.ly = 32767;
	if (!strcmp(name, "down")) pad.ly = -32767;
	if (!strcmp(name, "left")) pad.lx = -32767;
	if (!strcmp(name, "right")) pad.lx = 32767;
	if (!strcmp(name, "dup")) pad.buttons |= 1;
	if (!strcmp(name, "ddown")) pad.buttons |= 2;
	if (!strcmp(name, "dleft")) pad.buttons |= 4;
	if (!strcmp(name, "dright")) pad.buttons |= 8;
	if (!strcmp(name, "look") || !strcmp(name, "lookright")) pad.rx = 32767;
	if (!strcmp(name, "lookleft")) pad.rx = -32767;
	if (!strcmp(name, "lookup")) pad.ry = 32767;
	if (!strcmp(name, "lookdown")) pad.ry = -32767;
}

const char * HostScriptButton();   // host/script.cpp: the button a script (JSRF_SCRIPT) holds now
static void Scripted(XPad & pad) {
	if (const char * held = HostScriptButton()) Down(pad, held);
	static const char * script = getenv("JSRF_INPUT");
	if (!script) return;
	double now = HostGameSeconds();
	for (const char * p = script; p && *p; p = strchr(p, ','), p = p ? p + 1 : p) {
		char name[16], time[16];
		double held = 0.1;
		if (sscanf(p, "%15[a-z]@%15[pm0-9.]+%lf", name, time, &held) < 2) continue;
		double at = HostTestTime(time);
		// down from at until at + held, not at it, so that a press is as long at every update rate (the clock's steps are
		// sums of 1/60 or 1/240: within a millionth)
		if (now + 1e-6 < at || now + 1e-6 >= at + held) continue;
		Down(pad, name);
	}
}

// JSRF_MONKEY="seed,kind": random presses for a test that tries what a player might (tools/tour.py), the same for the
// same seed at the same tick rate. Every so often (a tenth of a second to a second and a half of the game's clock) the
// pad takes a new state, drawn by kind: "play" (the default) skates, with the stick mostly held and the buttons and
// triggers of play, never start or back; "menu" moves through menus, the pad's cross with A, B, X and Y, now and then
// start; "all" is anything, start and back included.
static void Monkey(XPad & pad) {
	static const char * value = getenv("JSRF_MONKEY");
	if (!value) return;
	static unsigned seed = (unsigned)atoi(value) * 2654435761u + 1;
	static const char * kind = strchr(value, ',') ? strchr(value, ',') + 1 : "play";
	static XPad state;
	static double until = -1;
	auto next = [] { seed = seed * 1103515245u + 12345u; return (seed >> 8) & 0xFFFF; };
	auto chance = [&](int percent) { return (int)(next() % 100) < percent; };
	double now = HostGameSeconds();
	if (now >= until) {
		state = XPad();
		bool menu = !strcmp(kind, "menu"), all = !strcmp(kind, "all");
		until = now + (menu ? 0.1 + (next() % 30) / 100.0 : 0.1 + (next() % 140) / 100.0);
		if (menu) {
			static const WORD cross[] = { 1, 2, 4, 8 };
			if (chance(70)) state.buttons |= cross[next() % 4];
			if (chance(25)) state.analog[0] = 255;
			if (chance(12)) state.analog[1] = 255;
			if (chance(6)) state.analog[2 + next() % 2] = 255;
			if (chance(3)) state.buttons |= 0x10;
		} else {
			if (chance(85)) {   // the left stick: a direction, mostly ahead, at a random tilt
				double angle = chance(60) ? (next() % 90 - 45) * 3.14159265 / 180 : next() % 360 * 3.14159265 / 180;
				double tilt = chance(70) ? 1.0 : (next() % 100) / 100.0;
				state.lx = (SHORT)(sin(angle) * tilt * 32767);
				state.ly = (SHORT)(cos(angle) * tilt * 32767);
			}
			if (chance(25)) state.rx = (SHORT)((int)(next() % 65535) - 32767);
			if (chance(10)) state.ry = (SHORT)((int)(next() % 65535) - 32767);
			for (int i = 0; i < 8; i++)
				if (chance(i == 0 ? 30 : i >= 6 ? 20 : 12)) state.analog[i] = i >= 6 && chance(50) ? (BYTE)(next() % 256) : 255;
			if (chance(4)) state.buttons |= (WORD)(1 << (next() % 4));
			if (chance(3)) state.buttons |= 0x40 << (next() % 2);
			if (all && chance(4)) state.buttons |= 0x10;
			if (all && chance(2)) state.buttons |= 0x20;
		}
	}
	pad.buttons |= state.buttons;
	for (int i = 0; i < 8; i++) pad.analog[i] |= state.analog[i];
	if (state.lx || state.ly) pad.lx = state.lx, pad.ly = state.ly;
	if (state.rx || state.ry) pad.rx = state.rx, pad.ry = state.ry;
}

extern "C" {

DWORD __stdcall HostInputGetState(HANDLE device, XPadState * out) { return PadState(device, out); }

DWORD __stdcall HostInputGetCapabilities(HANDLE, void * out) {
	// XINPUT_CAPABILITIES: the subtype, a reserved word, the gamepad with everything set, the rumble motors
	memset(out, 0, 25);
	*(BYTE *)out = 1;
	memset((BYTE *)out + 3, 0xFF, 18 + 4);
	return ERROR_SUCCESS;
}

DWORD __stdcall HostInputSetState(HANDLE device, BYTE * feedback) {
	// XINPUT_FEEDBACK's header occupies 68 bytes on the Xbox build; the two motor words follow it.
	DWORD port = (DWORD)(DWORD_PTR)device - 1;
	DWORD result = ERROR_DEVICE_NOT_CONNECTED;
	// in a network session this machine's player is on the session's port, and holds the first pad
	if (net::Session()) {
		if ((int)port == net::Slot()) pads::Rumble(0, *(WORD *)(feedback + 68), *(WORD *)(feedback + 70));
		*(DWORD *)feedback = ERROR_SUCCESS;
		return ERROR_SUCCESS;
	}
	if (port < 4 && pads::Rumble((int)port, *(WORD *)(feedback + 68), *(WORD *)(feedback + 70))) result = ERROR_SUCCESS;
	*(DWORD *)feedback = result;
	return result;
}

}

// JSRF_RECORD=file: the first pad's presses, written as JSRF_INPUT replays them ("a@12.35+0.20,"), one a line, each
// when it is let go; a stick counts as a press past half way.
static void Record(const XPad & pad) {
	static const char * path = getenv("JSRF_RECORD");
	if (!path) return;
	static FILE * file = fopen(path, "w");
	if (!file) return;
	static const char * names[] = { "a", "b", "x", "y", "black", "white", "lt", "rt", "start", "back", "dup", "ddown",
		"dleft", "dright", "up", "down", "left", "right", "lookleft", "lookright", "lookup", "lookdown" };
	const int count = sizeof names / sizeof *names;
	bool down[count];
	for (int i = 0; i < 8; i++) down[i] = pad.analog[i] > 128;
	down[8] = pad.buttons & 0x10, down[9] = pad.buttons & 0x20;
	down[10] = pad.buttons & 1, down[11] = pad.buttons & 2, down[12] = pad.buttons & 4, down[13] = pad.buttons & 8;
	down[14] = pad.ly > 16000, down[15] = pad.ly < -16000, down[16] = pad.lx < -16000, down[17] = pad.lx > 16000;
	down[18] = pad.rx < -16000, down[19] = pad.rx > 16000, down[20] = pad.ry > 16000, down[21] = pad.ry < -16000;
	if (pad.buttons & MOUSE_TURN) down[18] = down[19] = down[20] = down[21] = false;   // a mouse's turn, not the stick
	static double since[count];
	static bool was[count];
	double now = HostGameSeconds();
	for (int i = 0; i < count; i++) {
		if (down[i] && !was[i]) since[i] = now;
		if (!down[i] && was[i]) {
			fprintf(file, "%s@%.2f+%.2f,\n", names[i], since[i], now - since[i]);
			fflush(file);
		}
		was[i] = down[i];
	}
}

// JSRF_PADREC=file: the first pad's whole state (buttons, the analog buttons and triggers, the sticks' exact values)
// each time it changes after play begins, a line "seconds-since-play buttons a0..a7 lx ly rx ry". JSRF_PADPLAY=file
// replays one: at each read the pad is the last state recorded at or before that time of play, so a run at any update
// rate gets the same input as the one recorded (tools/capture.py).
static double PlaySeconds() {
	double start = HostTestTime("p0");
	return start > 1e29 ? -1 : HostGameSeconds() - start;
}

static void PadRecord(const XPad & pad) {
	static const char * path = getenv("JSRF_PADREC");
	static FILE * file = path ? fopen(path, "w") : nullptr;
	static XPad last;
	static bool any;
	double t = PlaySeconds();
	if (!file || t < 0 || (any && !memcmp(&pad, &last, sizeof pad))) return;
	any = true;
	last = pad;
	fprintf(file, "%.6f %u", t, pad.buttons);
	for (int i = 0; i < 8; i++) fprintf(file, " %u", pad.analog[i]);
	fprintf(file, " %d %d %d %d\n", pad.lx, pad.ly, pad.rx, pad.ry);
	fflush(file);
}

static void PadPlay(XPad & pad) {
	struct Entry { double t; XPad pad; };
	static const char * path = getenv("JSRF_PADPLAY");
	static Entry * entries;
	static size_t count, at;
	static bool loaded;
	if (!path) return;
	if (!loaded) {
		loaded = true;
		if (FILE * file = fopen(path, "r")) {
			size_t room = 0;
			Entry e = {};
			unsigned b, a[8];
			int lx, ly, rx, ry;
			while (fscanf(file, "%lf %u %u %u %u %u %u %u %u %u %d %d %d %d", &e.t, &b, &a[0], &a[1], &a[2], &a[3], &a[4],
			              &a[5], &a[6], &a[7], &lx, &ly, &rx, &ry) == 14) {
				e.pad.buttons = (WORD)b;
				for (int i = 0; i < 8; i++) e.pad.analog[i] = (BYTE)a[i];
				e.pad.lx = (SHORT)lx, e.pad.ly = (SHORT)ly, e.pad.rx = (SHORT)rx, e.pad.ry = (SHORT)ry;
				if (count == room) entries = (Entry *)realloc(entries, (room = room ? room * 2 : 1024) * sizeof *entries);
				entries[count++] = e;
			}
			fclose(file);
			HostLog("padplay: %u states from %s", (unsigned)count, path);
		}
	}
	double t = PlaySeconds();
	if (t < 0 || !count || t + 1e-6 < entries[0].t) return;
	while (at + 1 < count && entries[at + 1].t <= t + 1e-6) at++;
	pad = entries[at].pad;
}

// Next song: N on the keyboard or the first pad's right stick click (whatever the controls also give that button). A
// press counts once, and the stream manager takes it at its next update (HostMusicSkip,
// src/JSRF/Sound/CTrtADXStreamManagerXbox.cpp). Not while a line of chat is typed.
static bool s_musicSkip;
static void MusicSkipInput(const pads::State & p) {
	static bool held;
	bool front = HostWindowFront() && !HostNetTyping();
	bool down = front && ((p.connected && (p.buttons & 1 << pads::R3)) || Key('N'));
	if (down && !held) s_musicSkip = true;
	held = down;
}

// The HUD: each press of H on the keyboard, or of the Xbox pad's black button (X, or the first pad's right bumper, unless
// the launcher's Controls page gives it others), which like the white the game asks for nowhere but where any button
// will do, hides more, and the fourth shows it all again: the names over the online world's players
// (NetGhostNameplate, src/JSRF/Player/NetGhost.cpp), the HUD but not the names (HostHudAway, host/device.cpp), both.
// Not while a line of chat is typed.
static int s_hudMode = -1;
static void HudInput(const XPad & pad) {
	static bool held;
	if (s_hudMode < 0) s_hudMode = getenv("JSRF_HUD") ? atoi(getenv("JSRF_HUD")) & 3 : 0;   // (a test: as after that many presses)
	bool down = pad.analog[4] > 30 || (HostWindowFront() && !HostNetTyping() && Key('H'));   // black
	if (down && !held) s_hudMode = (s_hudMode + 1) % 4;
	held = down;
}
extern "C" int HostHudHidden(void) { return s_hudMode >= 2; }
extern "C" int HostNamesHidden(void) { return s_hudMode == 1 || s_hudMode == 3; }

// Free camera: the Xbox pad's white button (F9, or the first pad's left bumper, unless the launcher's Controls page gives
// it others), which the game asks for nowhere but where any button will do, turns it on and off. While on, the sticks and
// triggers fly the view (src/JSRF/Event/PlayerCameraModes.cpp) and the player gets no input. A press is taken by the
// camera, which runs only in play: one made in a menu or a scene is let go.
static bool s_freeCam;
static ULONGLONG s_freeCamAsked, s_freeCamChanged;
static void FreeCamInput(const XPad & pad) {
	static bool held;
	bool down = pad.analog[5] > 30;   // white
	if (down && !held) s_freeCamAsked = GetTickCount64();
	held = down;
}

extern "C" int HostFreeCam(void) { return s_freeCam; }

// A click of the mouse's left button, once for each: a spectator's next player (src/JSRF/Mission/NetRace.cpp)
extern "C" int HostMouseClicked(void) {
	static bool was;
	bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0, click = down && !was;
	was = down;
	return click;
}

// The camera's tick: a press just made is taken
extern "C" void HostFreeCamTake(void) {
	if (s_freeCamAsked && GetTickCount64() - s_freeCamAsked < 150) {
		s_freeCam = !s_freeCam;
		s_freeCamChanged = GetTickCount64();
	}
	s_freeCamAsked = 0;
}

// The camera is gone (the stage is left): the next begins behind its player
extern "C" void HostFreeCamEnd(void) {
	s_freeCam = false;
	s_freeCamAsked = s_freeCamChanged = 0;
}

// How much of the words that say it was turned on or off is seen: a second and a half, then faded
extern "C" float HostFreeCamNotice(void) {
	if (!s_freeCamChanged) return 0;
	float t = (GetTickCount64() - s_freeCamChanged) / 1000.0f;
	return t < 1.5f ? 1.0f : t < 2.0f ? (2.0f - t) * 2 : 0;
}

extern "C" int HostMusicSkip(void) {
	bool skip = s_musicSkip;
	s_musicSkip = false;
	return skip;
}

// Stick Dead Zone (jsrf.ini's stickdead, percent of the stick's travel), the same for both sticks and round: a stick
// nearer the middle than that is at rest, and from there to the edge it runs from where the game first reads it
// (from, a share of the travel) to the edge, its direction kept. The game reads the left stick from 0.354 (readInput,
// src/JSRF/Input/PadHost.cpp: its magnitude is the length over the square root of 2, none below 0.25); the right
// stick from nothing. MUSASHI's own dead zone of a quarter on each axis, which made a small tilt point straight along
// one and was under whatever was chosen here, is none (src/MUSASHI/CInputDevice.cpp). A stick at its edge or past it
// (the keyboard's, a pad's corners) is as it is.
static void StickDeadZone(SHORT & x, SHORT & y, float from) {
	float fx = x / 32767.0f, fy = y / 32767.0f;
	float length = sqrtf(fx * fx + fy * fy);
	if (length >= 1.0f) return;
	float dead = g_options.stickDead / 100.0f;
	if (length <= dead || length <= 0.0f) {
		x = y = 0;
		return;
	}
	float to = from + (length - dead) / (1.0f - dead) * (1.0f - from);
	x = (SHORT)lroundf(fx / length * to * 32767.0f);
	y = (SHORT)lroundf(fy / length * to * 32767.0f);
}


// The pad of a port as this machine has it: its pad, with the settings' buttons, and on the first the keyboard and a
// test's presses
// A port's pad coming or going, in the log: what it is (the game reads the four ports every tick)
static void LogPadChange(DWORD port) {
#ifndef _WIN32
	(void)port;   // host/posix/pads.cpp logs its pads as SDL finds them
#else
	static LONG seen[4] = { -2, -2, -2, -2 };
	LONG what = pads::detail::portOf[port];
	if (what == seen[port]) return;
	seen[port] = what;
	if (what < 0) {
		HostLog("pad %lu: none", port + 1);
		return;
	}
	if (what < 4) {
		HostLog("pad %lu: an XInput pad (an Xbox pad or one that acts as one), XInput slot %ld", port + 1, what);
		return;
	}
	static const char * const kinds[] = { "a HID gamepad", "a DualShock 4", "a DualSense", "a Switch Pro Controller" };
	const pads::detail::Device * d = pads::detail::devices[what - 4];
	HostLog("pad %lu: %s%s", port + 1, d ? kinds[d->kind] : "a HID gamepad", d && d->bluetooth ? " over Bluetooth" : "");
#endif
}

static XPad LocalPad(DWORD port) {
	XPad pad = {};
	if (port < 4) LogPadChange(port);
	pads::State p = InputReplaying() ? pads::State() : pads::Read((int)port);
	// (a pad is this window's while the window is the one in front, as the keyboard is: two copies of the game on one
	// machine are then played one at a time, and a pad does nothing to a game behind another program)
	if (p.connected && HostWindowFront()) {
		// each of the game's buttons from the pad's button the player gave it (its own, unless set otherwise); a
		// trigger is as far down as it is pulled, wherever it is put
		ReadControls();
		using namespace pads;
		auto down = [&](int control) -> BYTE {
			int from = s_padMap[control];
			if (from == LT) return p.lt;
			if (from == RT) return p.rt;
			return p.buttons & 1 << from ? 255 : 0;
		};
		if (down(UP)) pad.buttons |= 1;
		if (down(DOWN)) pad.buttons |= 2;
		if (down(LEFT)) pad.buttons |= 4;
		if (down(RIGHT)) pad.buttons |= 8;
		if (down(START)) pad.buttons |= 0x10;
		if (down(BACK)) pad.buttons |= 0x20;
		if (down(L3)) pad.buttons |= 0x40;
		if (down(R3)) pad.buttons |= 0x80;
		pad.analog[0] = down(A);
		pad.analog[1] = down(B);
		pad.analog[2] = down(X);
		pad.analog[3] = down(Y);
		pad.analog[4] = down(RB);   // black
		pad.analog[5] = down(LB);   // white
		pad.analog[6] = down(LT);
		pad.analog[7] = down(RT);
		pad.lx = p.lx;
		pad.ly = p.ly;
		pad.rx = p.rx;
		pad.ry = p.ry;
		if (port == 0 && (pad.buttons || memcmp(pad.analog, XPad().analog, sizeof pad.analog) || abs(pad.lx) > 16000 || abs(pad.ly) > 16000))
			s_keysLast = false;
	}
	if (port == 0 && !InputReplaying()) {
		MusicSkipInput(p);
		Keyboard(pad);
		Mouse(pad);
		Scripted(pad);
		FreeCamInput(pad);
		HudInput(pad);
		Monkey(pad);
		PadPlay(pad);
		Record(pad);
		PadRecord(pad);
	}
	// the sticks as the pad has them are what is recorded and played (JSRF_PADREC, JSRF_PADPLAY); the game's have the
	// dead zone (an input log's too, which is the game's pad), and the mouse's turn is not a stick's
	StickDeadZone(pad.lx, pad.ly, 0.36f);
	if (!(pad.buttons & MOUSE_TURN)) StickDeadZone(pad.rx, pad.ry, 0.0f);
	return pad;
}

static_assert(sizeof(XPad) == sizeof(LogPad), "the logged pad is XPad");

// Before a tick reads its pads (src/JSRF/Event/ActMan.cpp): a network session takes this machine's pad and waits for
// every player's of the tick (host/net.cpp)
extern "C" void HostNetTick(void) {
	if (!net::Session()) return;
	pads::Start();
	XPad pad = LocalPad(0);
	net::Tick(*(LogPad *)&pad);
}

static DWORD PadState(HANDLE device, XPadState * out) {
	DWORD port = (DWORD)(DWORD_PTR)device - 1;
	if (port > 3) return ERROR_DEVICE_NOT_CONNECTED;
	XPad pad;
	if (net::Session()) {
		if ((int)port >= net::Players()) return ERROR_DEVICE_NOT_CONNECTED;
		net::Pad((int)port, *(LogPad *)&pad);   // the session's pad of that player this tick
	} else {
		pad = LocalPad(port);
		InputLogPad((int)port, *(LogPad *)&pad);   // input logging, or the replay's pad (host/inputlog.cpp)
#ifdef JET2_STATE
		void HostRollbackPad(int port, LogPad & pad);   // host/rollback.cpp: JSRF_TEST_ROLLBACK
		HostRollbackPad((int)port, *(LogPad *)&pad);
#endif
	}
	// a mouse's turn is not the stick's: the cameras take it (Mouse)
	s_mouseTurn[port][0] = s_mouseTurn[port][1] = 0;
	if (pad.buttons & MOUSE_TURN) {
		s_mouseTurn[port][0] = pad.rx;
		s_mouseTurn[port][1] = pad.ry;
		pad.rx = pad.ry = 0;
	}
	pad.buttons &= ~(MOUSE_TURN | MOUSE_STEER);
	static XPad last[4];
	static DWORD packet[4];
	if (memcmp(&pad, &last[port], sizeof pad)) {
		last[port] = pad;
		packet[port]++;
	}
	out->packet = packet[port];
	out->pad = pad;
	return ERROR_SUCCESS;
}
