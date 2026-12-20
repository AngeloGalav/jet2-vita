// The PC's gamepads, for the game (host/input.cpp) and the launcher's Controls window. Every system's are SDL's
// (host/pads.cpp): the Xbox's, Sony's, Nintendo's and Valve's, and any other gamepad or joystick by the usual order of
// its buttons. Each is read into the same state, its buttons named by where they are on an Xbox pad (A the lower face
// button, B the right one, ...).
#pragma once
#include <windows.h>
#ifndef _WIN32
#include <winuser.h>   // the keys' numbers
#endif
#include <stdint.h>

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
// The keys of each control, two at most (virtual key codes, 0 none), until the player sets others: the left hand on the keyboard and the right on the mouse. Space jumps, Shift
// is B (the boost), the tricks are the mouse's two buttons or Q and E, F sprays, Ctrl is the left stick's click (the
// shuffle), Esc is Start, F9 the free camera (host/input.cpp); a mouse's buttons are
// keys like the others (VK_LBUTTON and the rest).
inline const int DEFAULT_KEYS[CONTROLS][2] = {
	{ VK_SPACE, 0 }, { VK_SHIFT, 0 }, { VK_LBUTTON, 'Q' }, { VK_RBUTTON, 'E' }, { VK_F9, 0 }, { 'X', 0 }, { VK_MBUTTON, 'C' },
	{ 'F', 0 }, { VK_BACK, VK_TAB }, { VK_ESCAPE, VK_RETURN }, { VK_CONTROL, 0 }, { 'V', 0 }, { '1', 0 }, { '2', 0 },
	{ '3', 0 }, { '4', 0 },
	{ 'W', 0 }, { 'S', 0 }, { 'A', 0 }, { 'D', 0 }, { VK_UP, 0 }, { VK_DOWN, 0 }, { VK_LEFT, 0 }, { VK_RIGHT, 0 } };

struct State {
	bool connected;
	uint16_t buttons;     // 1 << Button; the triggers are down past a third
	uint8_t lt, rt;       // the triggers, 0 to 255
	short lx, ly, rx, ry; // the sticks, up and right positive
};

void Load();    // before main: on Windows, XInput
void Start();   // looks for the pads, now and from then on as they are read
State Read(int port);                         // the pad of one of the four ports; not connected when there is none
bool Connected(int port);
#ifdef __ANDROID__
// How far down a finger that is on no button was moved since the last time asked, in the screen's height; only: it is no
// stick meanwhile
float Dragged(bool only);
#endif
bool Rumble(int port, WORD left, WORD right); // the two motors, 0 to 65535 each: the large left one and the small right one
void End();     // the program ends: the pads let go, as they were (a Steam Controller is the desktop's mouse again)

}  // namespace pads
