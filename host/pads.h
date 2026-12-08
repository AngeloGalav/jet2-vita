// The PC's gamepads, for the game (host/input.cpp) and the launcher's Controls window: XInput pads, and through
// Windows' HID interface the pads XInput does not know: Sony's DualShock 4 and DualSense, Nintendo's Switch Pro
// Controller, and any other HID gamepad or joystick by the usual order of its buttons. Each is read into the same
// state, its buttons named by where they are on an Xbox pad (A the lower face button, B the right one, ...).
// A header with everything in it: each of the two programs has it in one unit. XInput, hid.dll and setupapi.dll are
// loaded by hand (XInput's names are the Xbox's own functions, which the host defines).
// On the other systems the pads are SDL's, which knows the same ones: the names, the keys and the state here are
// every system's, and the five functions at the end are defined in host/posix/pads.cpp.
#pragma once
#include <windows.h>
#ifdef _WIN32
#include <xinput.h>
#include <setupapi.h>
#else
#include <winuser.h>   // the keys' numbers
#endif
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#ifdef _WIN32
extern "C" {
#include <hidsdi.h>
}
#endif

namespace pads {

enum Button { A, B, X, Y, LB, RB, LT, RT, BACK, START, L3, R3, UP, DOWN, LEFT, RIGHT, BUTTONS };
// What the game is given, for the settings: the buttons above, then the two sticks' directions (the keyboard's)
enum { MOVE_UP = BUTTONS, MOVE_DOWN, MOVE_LEFT, MOVE_RIGHT, LOOK_UP, LOOK_DOWN, LOOK_LEFT, LOOK_RIGHT, CONTROLS };
inline const wchar_t * const CONTROL_NAMES[CONTROLS] = {
	L"A", L"B", L"X", L"Y", L"White", L"Black", L"Left trigger", L"Right trigger", L"Back", L"Start",
	L"Left stick click", L"Right stick click", L"D-pad up", L"D-pad down", L"D-pad left", L"D-pad right",
	L"Move up", L"Move down", L"Move left", L"Move right", L"Camera up", L"Camera down", L"Camera left", L"Camera right" };
inline const wchar_t * const BUTTON_NAMES[BUTTONS] = {
	L"A / Cross", L"B / Circle", L"X / Square", L"Y / Triangle", L"Left bumper", L"Right bumper", L"Left trigger",
	L"Right trigger", L"Back / Share", L"Start / Options", L"Left stick click", L"Right stick click", L"D-pad up",
	L"D-pad down", L"D-pad left", L"D-pad right" };
// The keys of each control, two at most (virtual key codes, 0 none): the keyboard as it always was
inline const int DEFAULT_KEYS[CONTROLS][2] = {
	{ VK_SPACE, 0 }, { 'K', 0 }, { 'J', 0 }, { 'I', 0 }, { '2', 0 }, { '1', 0 }, { 'Q', 0 }, { 'E', VK_SHIFT },
	{ VK_BACK, 0 }, { VK_RETURN, 0 }, { 0, 0 }, { 0, 0 }, { 'T', 0 }, { 'G', 0 }, { 'F', 0 }, { 'H', 0 },
	{ 'W', 0 }, { 'S', 0 }, { 'A', 0 }, { 'D', 0 }, { VK_UP, 0 }, { VK_DOWN, 0 }, { VK_LEFT, 0 }, { VK_RIGHT, 0 } };
// Modern's, until the player sets others: the left hand on the keyboard and the right on the mouse. Space jumps, Shift
// is B (the boost), the tricks are the mouse's two buttons or Q and E, F sprays, Ctrl is the left stick's click (the
// slide), Esc is Start; a mouse's buttons are
// keys like the others (VK_LBUTTON and the rest).
inline const int MODERN_KEYS[CONTROLS][2] = {
	{ VK_SPACE, 0 }, { VK_SHIFT, 0 }, { VK_LBUTTON, 'Q' }, { VK_RBUTTON, 'E' }, { 'Z', 0 }, { 'X', 0 }, { VK_MBUTTON, 'C' },
	{ 'F', 0 }, { VK_BACK, VK_TAB }, { VK_ESCAPE, VK_RETURN }, { VK_CONTROL, 0 }, { 'V', 0 }, { '1', 0 }, { '2', 0 },
	{ '3', 0 }, { '4', 0 },
	{ 'W', 0 }, { 'S', 0 }, { 'A', 0 }, { 'D', 0 }, { VK_UP, 0 }, { VK_DOWN, 0 }, { VK_LEFT, 0 }, { VK_RIGHT, 0 } };

struct State {
	bool connected;
	uint16_t buttons;     // 1 << Button; the triggers are down past a third
	uint8_t lt, rt;       // the triggers, 0 to 255
	short lx, ly, rx, ry; // the sticks, up and right positive
};

#ifdef _WIN32

namespace detail {

enum Kind { GENERIC, DUALSHOCK4, DUALSENSE, SWITCH_PRO };

struct Device {
	HANDLE file = INVALID_HANDLE_VALUE;
	wchar_t path[260] = {};
	Kind kind = GENERIC;
	bool bluetooth = false;
	volatile bool alive = false;
	USHORT inputBytes = 0, outputBytes = 0;
	PHIDP_PREPARSED_DATA parsed = nullptr;
	HIDP_VALUE_CAPS values[16] = {};
	USHORT valueCount = 0;
	bool hasRx = false, hasRy = false, hasZ = false, hasRz = false;
	SRWLOCK lock = SRWLOCK_INIT;
	State state = {};
	WORD rumbleLeft = 0, rumbleRight = 0;
	unsigned order = 0;   // of arrival
};

struct Api {
	DWORD(WINAPI * xinputGet)(DWORD, XINPUT_STATE *) = nullptr;
	DWORD(WINAPI * xinputSet)(DWORD, XINPUT_VIBRATION *) = nullptr;
	void(__stdcall * getHidGuid)(LPGUID) = nullptr;
	BOOLEAN(__stdcall * getAttributes)(HANDLE, PHIDD_ATTRIBUTES) = nullptr;
	BOOLEAN(__stdcall * getPreparsed)(HANDLE, PHIDP_PREPARSED_DATA *) = nullptr;
	NTSTATUS(__stdcall * getCaps)(PHIDP_PREPARSED_DATA, PHIDP_CAPS) = nullptr;
	NTSTATUS(__stdcall * getValueCaps)(HIDP_REPORT_TYPE, PHIDP_VALUE_CAPS, PUSHORT, PHIDP_PREPARSED_DATA) = nullptr;
	NTSTATUS(__stdcall * getUsages)(HIDP_REPORT_TYPE, USAGE, USHORT, PUSAGE, PULONG, PHIDP_PREPARSED_DATA, PCHAR, ULONG) = nullptr;
	NTSTATUS(__stdcall * getUsageValue)(HIDP_REPORT_TYPE, USAGE, USHORT, USAGE, PULONG, PHIDP_PREPARSED_DATA, PCHAR, ULONG) = nullptr;
	HDEVINFO(WINAPI * getClassDevs)(const GUID *, PCWSTR, HWND, DWORD) = nullptr;
	BOOL(WINAPI * enumInterfaces)(HDEVINFO, PSP_DEVINFO_DATA, const GUID *, DWORD, PSP_DEVICE_INTERFACE_DATA) = nullptr;
	BOOL(WINAPI * interfaceDetail)(HDEVINFO, PSP_DEVICE_INTERFACE_DATA, PSP_DEVICE_INTERFACE_DETAIL_DATA_W, DWORD, PDWORD, PSP_DEVINFO_DATA) = nullptr;
	BOOL(WINAPI * destroyList)(HDEVINFO) = nullptr;
	bool hid = false;
};
inline Api api;

const int MAX_DEVICES = 8;
inline Device * devices[MAX_DEVICES];   // slots are filled once and kept: a pad that left is not alive
inline SRWLOCK listLock = SRWLOCK_INIT;
inline unsigned arrivals;
// what each of the game's four ports is: an XInput pad (0 to 3), a HID pad (4 + its slot), or nothing (-1)
inline volatile LONG portOf[4] = { -1, -1, -1, -1 };
inline volatile LONG started;

inline short Axis8(BYTE v, bool flip) {
	int n = ((int)v - 128) * 258;
	if (n > 32767) n = 32767;
	if (n < -32767) n = -32767;
	return (short)(flip ? -n : n);
}

inline void Hat(unsigned hat, uint16_t & buttons) {   // 0 up, clockwise to 7; 8 and more: none
	static const uint16_t bits[8] = { 1 << UP, 1 << UP | 1 << RIGHT, 1 << RIGHT, 1 << DOWN | 1 << RIGHT, 1 << DOWN,
	                                  1 << DOWN | 1 << LEFT, 1 << LEFT, 1 << UP | 1 << LEFT };
	if (hat < 8) buttons |= bits[hat];
}

// Sony's pads: the sticks, then a byte of hat and face buttons, one of shoulders and the rest, the triggers
inline void Sony(State & s, const BYTE * sticks, const BYTE * buttons, BYTE l2, BYTE r2) {
	s.lx = Axis8(sticks[0], false);
	s.ly = Axis8(sticks[1], true);
	s.rx = Axis8(sticks[2], false);
	s.ry = Axis8(sticks[3], true);
	Hat(buttons[0] & 15, s.buttons);
	if (buttons[0] & 0x10) s.buttons |= 1 << X;      // square
	if (buttons[0] & 0x20) s.buttons |= 1 << A;      // cross
	if (buttons[0] & 0x40) s.buttons |= 1 << B;      // circle
	if (buttons[0] & 0x80) s.buttons |= 1 << Y;      // triangle
	if (buttons[1] & 0x01) s.buttons |= 1 << LB;
	if (buttons[1] & 0x02) s.buttons |= 1 << RB;
	if (buttons[1] & 0x10) s.buttons |= 1 << BACK;   // share, create
	if (buttons[1] & 0x20) s.buttons |= 1 << START;  // options
	if (buttons[1] & 0x40) s.buttons |= 1 << L3;
	if (buttons[1] & 0x80) s.buttons |= 1 << R3;
	s.lt = l2;
	s.rt = r2;
}

inline short Scaled(long v, long centre, long reach) {
	long n = (v - centre) * 32767 / reach;
	return (short)(n > 32767 ? 32767 : n < -32767 ? -32767 : n);
}

inline bool Parse(Device & d, const BYTE * r, DWORD bytes, State & s) {
	s = {};
	s.connected = true;
	switch (d.kind) {
	case DUALSHOCK4:
		if (r[0] == 0x01 && bytes >= 10) Sony(s, r + 1, r + 5, r[8], r[9]);
		else if (r[0] == 0x11 && bytes >= 12) Sony(s, r + 3, r + 7, r[10], r[11]);   // Bluetooth's full report
		else return false;
		break;
	case DUALSENSE:
		if (r[0] == 0x01 && !d.bluetooth && bytes >= 11) Sony(s, r + 1, r + 8, r[5], r[6]);
		else if (r[0] == 0x01 && bytes >= 10) Sony(s, r + 1, r + 5, r[8], r[9]);     // Bluetooth's short report
		else if (r[0] == 0x31 && bytes >= 12) Sony(s, r + 2, r + 9, r[6], r[7]);     // and its full one
		else return false;
		break;
	case SWITCH_PRO:
		if (r[0] == 0x30 && bytes >= 12) {   // the full report: Y X B A . . R ZR, - + RS LS home capture, down up right left . . L ZL
			if (r[3] & 0x01) s.buttons |= 1 << X;
			if (r[3] & 0x02) s.buttons |= 1 << Y;
			if (r[3] & 0x04) s.buttons |= 1 << A;
			if (r[3] & 0x08) s.buttons |= 1 << B;
			if (r[3] & 0x40) s.buttons |= 1 << RB;
			if (r[3] & 0x80) s.rt = 255;
			if (r[4] & 0x01) s.buttons |= 1 << BACK;
			if (r[4] & 0x02) s.buttons |= 1 << START;
			if (r[4] & 0x04) s.buttons |= 1 << R3;
			if (r[4] & 0x08) s.buttons |= 1 << L3;
			if (r[5] & 0x01) s.buttons |= 1 << DOWN;
			if (r[5] & 0x02) s.buttons |= 1 << UP;
			if (r[5] & 0x04) s.buttons |= 1 << RIGHT;
			if (r[5] & 0x08) s.buttons |= 1 << LEFT;
			if (r[5] & 0x40) s.buttons |= 1 << LB;
			if (r[5] & 0x80) s.lt = 255;
			s.lx = Scaled(r[6] | (r[7] & 15) << 8, 2048, 1400);
			s.ly = Scaled(r[7] >> 4 | r[8] << 4, 2048, 1400);
			s.rx = Scaled(r[9] | (r[10] & 15) << 8, 2048, 1400);
			s.ry = Scaled(r[10] >> 4 | r[11] << 4, 2048, 1400);
		} else if (r[0] == 0x3F && bytes >= 12) {   // Bluetooth's short report: B A Y X L R ZL ZR, - + LS RS, the hat, the sticks
			if (r[1] & 0x01) s.buttons |= 1 << A;
			if (r[1] & 0x02) s.buttons |= 1 << B;
			if (r[1] & 0x04) s.buttons |= 1 << X;
			if (r[1] & 0x08) s.buttons |= 1 << Y;
			if (r[1] & 0x10) s.buttons |= 1 << LB;
			if (r[1] & 0x20) s.buttons |= 1 << RB;
			if (r[1] & 0x40) s.lt = 255;
			if (r[1] & 0x80) s.rt = 255;
			if (r[2] & 0x01) s.buttons |= 1 << BACK;
			if (r[2] & 0x02) s.buttons |= 1 << START;
			if (r[2] & 0x04) s.buttons |= 1 << L3;
			if (r[2] & 0x08) s.buttons |= 1 << R3;
			Hat(r[3], s.buttons);
			s.lx = Scaled(r[4] | r[5] << 8, 0x8000, 0x7000);
			s.ly = (short)-Scaled(r[6] | r[7] << 8, 0x8000, 0x7000);
			s.rx = Scaled(r[8] | r[9] << 8, 0x8000, 0x7000);
			s.ry = (short)-Scaled(r[10] | r[11] << 8, 0x8000, 0x7000);
		} else {
			return false;
		}
		break;
	case GENERIC: {
		// buttons in the order most pads have them: 1 to 4 the face (A B X Y), the bumpers, the triggers, back, start,
		// the stick clicks; X and Y the left stick; the right one Rx and Ry where there are both, else Z and Rz
		USAGE pressed[32];
		ULONG count = 32;
		if (api.getUsages(HidP_Input, 9, 0, pressed, &count, d.parsed, (PCHAR)r, bytes) != HIDP_STATUS_SUCCESS) count = 0;
		static const int order[12] = { A, B, X, Y, LB, RB, LT, RT, BACK, START, L3, R3 };
		for (ULONG i = 0; i < count; i++)
			if (pressed[i] >= 1 && pressed[i] <= 12) s.buttons |= 1 << order[pressed[i] - 1];
		bool rightIsR = d.hasRx && d.hasRy;
		for (USHORT i = 0; i < d.valueCount; i++) {
			const HIDP_VALUE_CAPS & c = d.values[i];
			USAGE usage = c.IsRange ? c.Range.UsageMin : c.NotRange.Usage;
			ULONG value = 0;
			if (c.UsagePage != 1 || api.getUsageValue(HidP_Input, 1, 0, usage, &value, d.parsed, (PCHAR)r, bytes) != HIDP_STATUS_SUCCESS)
				continue;
			long low = c.LogicalMin, high = c.LogicalMax;
			if (high <= low) low = 0, high = c.BitSize >= 32 ? 0x7FFFFFFF : (1L << c.BitSize) - 1;
			if (usage == 0x39) {
				Hat(value >= (ULONG)low && value <= (ULONG)high ? (unsigned)((value - low) * 8 / (high - low + 1)) : 8, s.buttons);
				continue;
			}
			long centre = (low + high + 1) / 2, reach = (high - low) / 2;
			if (reach <= 0) continue;
			short axis = Scaled((long)value, centre, reach);
			BYTE pull = (BYTE)(((long)value - low) * 255 / (high - low));
			switch (usage) {
			case 0x30: s.lx = axis; break;
			case 0x31: s.ly = (short)-axis; break;
			case 0x32: if (rightIsR) s.lt = pull; else s.rx = axis; break;
			case 0x35: if (rightIsR) s.rt = pull; else s.ry = (short)-axis; break;
			case 0x33: if (rightIsR) s.rx = axis; break;
			case 0x34: if (rightIsR) s.ry = (short)-axis; break;
			}
		}
		if (s.buttons & 1 << LT) s.lt = 255;
		if (s.buttons & 1 << RT) s.rt = 255;
		break;
	}
	}
	s.buttons &= ~(1 << LT | 1 << RT);
	if (s.lt > 85) s.buttons |= 1 << LT;
	if (s.rt > 85) s.buttons |= 1 << RT;
	return true;
}

inline bool Write(Device & d, const BYTE * report, DWORD bytes) {
	OVERLAPPED o = {};
	o.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	DWORD written = 0;
	bool ok = WriteFile(d.file, report, bytes, &written, &o) != 0;
	if (!ok && GetLastError() == ERROR_IO_PENDING) {
		if (WaitForSingleObject(o.hEvent, 100) == WAIT_OBJECT_0) ok = GetOverlappedResult(d.file, &o, &written, FALSE) != 0;
		else CancelIoEx(d.file, &o), GetOverlappedResult(d.file, &o, &written, TRUE);
	}
	CloseHandle(o.hEvent);
	return ok;
}

inline DWORD WINAPI Reader(void * parameter) {
	Device & d = *(Device *)parameter;
	BYTE report[1024];
	if (d.kind == SWITCH_PRO && !d.bluetooth) {
		// over USB it says nothing until told to: a handshake, then HID reports only
		BYTE out[64] = { 0x80, 0x02 };
		Write(d, out, d.outputBytes ? d.outputBytes : 64);
		out[1] = 0x04;
		Write(d, out, d.outputBytes ? d.outputBytes : 64);
	}
	OVERLAPPED o = {};
	o.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	for (;;) {
		DWORD read = 0;
		ResetEvent(o.hEvent);
		BOOL ok = ReadFile(d.file, report, d.inputBytes < sizeof report ? d.inputBytes : sizeof report, &read, &o);
		if (!ok && GetLastError() == ERROR_IO_PENDING) ok = GetOverlappedResult(d.file, &o, &read, TRUE);
		if (!ok) break;   // unplugged
		State s;
		if (read && Parse(d, report, read, s)) {
			AcquireSRWLockExclusive(&d.lock);
			d.state = s;
			ReleaseSRWLockExclusive(&d.lock);
		}
	}
	CloseHandle(o.hEvent);
	AcquireSRWLockExclusive(&d.lock);
	d.state = {};
	ReleaseSRWLockExclusive(&d.lock);
	d.alive = false;
	return 0;
}

inline void Open(const wchar_t * path) {
	for (wchar_t * p = (wchar_t *)path; (p = wcschr(p, L'&')) != nullptr; p++)
		if (!_wcsnicmp(p, L"&IG_", 4)) return;   // XInput's own pads
	int slot = -1;
	for (int i = 0; i < MAX_DEVICES; i++) {
		if (devices[i] && devices[i]->alive && !_wcsicmp(devices[i]->path, path)) return;
		if (slot < 0 && (!devices[i] || !devices[i]->alive)) slot = i;
	}
	if (slot < 0) return;
	HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
	                          FILE_FLAG_OVERLAPPED, nullptr);
	if (file == INVALID_HANDLE_VALUE) return;
	HIDD_ATTRIBUTES attributes = { sizeof attributes };
	PHIDP_PREPARSED_DATA parsed = nullptr;
	HIDP_CAPS caps = {};
	if (!api.getAttributes(file, &attributes) || !api.getPreparsed(file, &parsed) ||
	    api.getCaps(parsed, &caps) != HIDP_STATUS_SUCCESS || caps.UsagePage != 1 || (caps.Usage != 4 && caps.Usage != 5) ||
	    !caps.InputReportByteLength) {
		CloseHandle(file);
		return;
	}
	Device * d = devices[slot];
	if (d) {
		if (d->file != INVALID_HANDLE_VALUE) CloseHandle(d->file);
		*d = Device();
	} else {
		d = new Device;
	}
	d->file = file;
	wcsncpy(d->path, path, 259);
	d->parsed = parsed;
	d->inputBytes = caps.InputReportByteLength;
	d->outputBytes = caps.OutputReportByteLength;
	d->order = ++arrivals;
	if (attributes.VendorID == 0x054C) {
		switch (attributes.ProductID) {
		case 0x05C4: case 0x09CC: case 0x0BA0: d->kind = DUALSHOCK4; break;
		case 0x0CE6: case 0x0DF2: d->kind = DUALSENSE; break;
		}
		d->bluetooth = caps.InputReportByteLength > 64;
	} else if (attributes.VendorID == 0x057E && attributes.ProductID == 0x2009) {
		d->kind = SWITCH_PRO;
		d->bluetooth = wcsstr(path, L"00001124") != nullptr || wcsstr(path, L"BTHENUM") != nullptr || caps.InputReportByteLength < 64;
	}
	if (d->kind == GENERIC) {
		d->valueCount = 16;
		if (api.getValueCaps(HidP_Input, d->values, &d->valueCount, parsed) != HIDP_STATUS_SUCCESS) d->valueCount = 0;
		for (USHORT i = 0; i < d->valueCount; i++) {
			USAGE usage = d->values[i].IsRange ? d->values[i].Range.UsageMin : d->values[i].NotRange.Usage;
			if (d->values[i].UsagePage != 1) continue;
			d->hasZ |= usage == 0x32;
			d->hasRx |= usage == 0x33;
			d->hasRy |= usage == 0x34;
			d->hasRz |= usage == 0x35;
		}
	}
	d->alive = true;
	devices[slot] = d;
	HANDLE thread = CreateThread(nullptr, 0, Reader, d, 0, nullptr);
	if (thread) CloseHandle(thread);
	else d->alive = false;
}

inline void Scan() {
	if (api.hid) {
		GUID guid;
		api.getHidGuid(&guid);
		HDEVINFO list = api.getClassDevs(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
		if (list != INVALID_HANDLE_VALUE) {
			SP_DEVICE_INTERFACE_DATA item = { sizeof item };
			for (DWORD i = 0; api.enumInterfaces(list, nullptr, &guid, i, &item); i++) {
				union { SP_DEVICE_INTERFACE_DETAIL_DATA_W detail; BYTE room[sizeof(DWORD) + 520 * sizeof(wchar_t)]; } u;
				u.detail.cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
				if (api.interfaceDetail(list, &item, &u.detail, sizeof u, nullptr, nullptr)) Open(u.detail.DevicePath);
			}
			api.destroyList(list);
		}
	}
	// the ports: XInput's pads where XInput has them, the others in the gaps, the first to arrive first
	LONG ports[4] = { -1, -1, -1, -1 };
	for (DWORD i = 0; i < 4; i++) {
		XINPUT_STATE state;
		if (api.xinputGet && api.xinputGet(i, &state) == ERROR_SUCCESS) ports[i] = (LONG)i;
	}
	bool placed[MAX_DEVICES] = {};
	for (int port = 0; port < 4; port++) {
		if (ports[port] >= 0) continue;
		int next = -1;
		for (int i = 0; i < MAX_DEVICES; i++)
			if (devices[i] && devices[i]->alive && !placed[i] && (next < 0 || devices[i]->order < devices[next]->order)) next = i;
		if (next < 0) break;
		placed[next] = true;
		ports[port] = 4 + next;
	}
	for (int i = 0; i < 4; i++) portOf[i] = ports[i];
}

inline DWORD WINAPI Scanner(void *) {
	for (;;) {
		Scan();
		Sleep(1500);
	}
}

}  // namespace detail

// Loads XInput: before main, while the process has one thread (xinput1_4's DllMain waits on a thread of its own, and
// loaded later from a game thread it can deadlock on the loader lock with the others).
inline void Load() {
	using namespace detail;
	if (HMODULE library = LoadLibraryA("xinput1_4.dll")) {
		api.xinputGet = (decltype(api.xinputGet))GetProcAddress(library, "XInputGetState");
		api.xinputSet = (decltype(api.xinputSet))GetProcAddress(library, "XInputSetState");
	}
	HMODULE hid = LoadLibraryA("hid.dll"), setup = LoadLibraryA("setupapi.dll");
	if (!hid || !setup) return;
#define PADS_LOAD(library, member, name) api.member = (decltype(api.member))GetProcAddress(library, name)
	PADS_LOAD(hid, getHidGuid, "HidD_GetHidGuid");
	PADS_LOAD(hid, getAttributes, "HidD_GetAttributes");
	PADS_LOAD(hid, getPreparsed, "HidD_GetPreparsedData");
	PADS_LOAD(hid, getCaps, "HidP_GetCaps");
	PADS_LOAD(hid, getValueCaps, "HidP_GetValueCaps");
	PADS_LOAD(hid, getUsages, "HidP_GetUsages");
	PADS_LOAD(hid, getUsageValue, "HidP_GetUsageValue");
	PADS_LOAD(setup, getClassDevs, "SetupDiGetClassDevsW");
	PADS_LOAD(setup, enumInterfaces, "SetupDiEnumDeviceInterfaces");
	PADS_LOAD(setup, interfaceDetail, "SetupDiGetDeviceInterfaceDetailW");
	PADS_LOAD(setup, destroyList, "SetupDiDestroyDeviceInfoList");
#undef PADS_LOAD
	api.hid = api.getHidGuid && api.getAttributes && api.getPreparsed && api.getCaps && api.getValueCaps && api.getUsages &&
	          api.getUsageValue && api.getClassDevs && api.enumInterfaces && api.interfaceDetail && api.destroyList;
}

// Looks for the pads, now and from then on every second and a half (plugging one in, taking one out).
inline void Start() {
	if (InterlockedExchange(&detail::started, 1)) return;
	detail::Scan();
	HANDLE thread = CreateThread(nullptr, 0, detail::Scanner, nullptr, 0, nullptr);
	if (thread) CloseHandle(thread);
}

// The pad of one of the four ports; not connected when there is none.
inline State Read(int port) {
	using namespace detail;
	State s = {};
	if (port < 0 || port > 3) return s;
	LONG what = portOf[port];
	if (what < 0) return s;
	if (what < 4) {
		XINPUT_STATE state;
		if (!api.xinputGet || api.xinputGet((DWORD)what, &state) != ERROR_SUCCESS) return s;
		const XINPUT_GAMEPAD & g = state.Gamepad;
		static const struct { WORD bit; int button; } map[] = {
			{ XINPUT_GAMEPAD_A, A }, { XINPUT_GAMEPAD_B, B }, { XINPUT_GAMEPAD_X, X }, { XINPUT_GAMEPAD_Y, Y },
			{ XINPUT_GAMEPAD_LEFT_SHOULDER, LB }, { XINPUT_GAMEPAD_RIGHT_SHOULDER, RB }, { XINPUT_GAMEPAD_BACK, BACK },
			{ XINPUT_GAMEPAD_START, START }, { XINPUT_GAMEPAD_LEFT_THUMB, L3 }, { XINPUT_GAMEPAD_RIGHT_THUMB, R3 },
			{ XINPUT_GAMEPAD_DPAD_UP, UP }, { XINPUT_GAMEPAD_DPAD_DOWN, DOWN }, { XINPUT_GAMEPAD_DPAD_LEFT, LEFT },
			{ XINPUT_GAMEPAD_DPAD_RIGHT, RIGHT } };
		s.connected = true;
		for (auto & m : map)
			if (g.wButtons & m.bit) s.buttons |= 1 << m.button;
		s.lt = g.bLeftTrigger;
		s.rt = g.bRightTrigger;
		if (s.lt > 85) s.buttons |= 1 << LT;
		if (s.rt > 85) s.buttons |= 1 << RT;
		s.lx = g.sThumbLX, s.ly = g.sThumbLY, s.rx = g.sThumbRX, s.ry = g.sThumbRY;
		return s;
	}
	Device * d = devices[what - 4];
	if (!d || !d->alive) return s;
	AcquireSRWLockShared(&d->lock);
	s = d->state;
	ReleaseSRWLockShared(&d->lock);
	s.connected = true;
	return s;
}

inline bool Connected(int port) { return port >= 0 && port < 4 && detail::portOf[port] >= 0; }

// The two motors, 0 to 65535 each: the large left one and the small right one. Sony's pads rumble over USB only.
inline bool Rumble(int port, WORD left, WORD right) {
	using namespace detail;
	if (port < 0 || port > 3) return false;
	LONG what = portOf[port];
	if (what < 0) return false;
	if (what < 4) {
		XINPUT_VIBRATION v = { left, right };
		return api.xinputSet && api.xinputSet((DWORD)what, &v) == ERROR_SUCCESS;
	}
	Device * d = devices[what - 4];
	if (!d || !d->alive) return false;
	if (d->rumbleLeft == left && d->rumbleRight == right) return true;
	d->rumbleLeft = left;
	d->rumbleRight = right;
	if (d->bluetooth) return true;
	BYTE out[64] = {};
	if (d->kind == DUALSHOCK4) {
		out[0] = 0x05, out[1] = 0x01, out[4] = (BYTE)(right >> 8), out[5] = (BYTE)(left >> 8);
		Write(*d, out, d->outputBytes ? d->outputBytes : 32);
	} else if (d->kind == DUALSENSE) {
		out[0] = 0x02, out[1] = 0x03, out[3] = (BYTE)(right >> 8), out[4] = (BYTE)(left >> 8);
		Write(*d, out, d->outputBytes ? d->outputBytes : 48);
	}
	return true;
}

#else

void Load();                                  // nothing: SDL is started by Start, on the game's thread
void Start();                                 // looks for the pads, now and from then on as they are read
State Read(int port);                         // the pad of one of the four ports; not connected when there is none
bool Connected(int port);
bool Rumble(int port, WORD left, WORD right); // the two motors, 0 to 65535 each: the large left one and the small right one

#endif

}  // namespace pads
