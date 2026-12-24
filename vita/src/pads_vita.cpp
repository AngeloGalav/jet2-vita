// The Vita's pad, read into the same state the other systems' SDL pads give (host/pads.h): the face buttons by
// their shapes — Cross is A, Circle is B — the shoulders and triggers as the Xbox's bumpers and triggers, and the
// one pad the Vita has on port 0. The Vita's triggers are digital, and its sticks arrive as bytes, centred at 128.
#include "pads.h"

#include <psp2/ctrl.h>

#include <math.h>
#include <stdlib.h>
#include <algorithm>

#ifndef SCE_CTRL_L   // (the shoulders: this SDK's ctrl.h names the triggers but not these)
#define SCE_CTRL_L 0x00020000
#define SCE_CTRL_R 0x00040000
#endif

double HostSeconds();

namespace pads {

void Load() {}

void Start() {
	sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
}

State Read(int port) {
	State s = {};
	if (port) return s;
	SceCtrlData d;
	if (sceCtrlPeekBufferPositive(0, &d, 1) < 1) return s;
	s.connected = true;
	struct { unsigned vita; Button button; } buttons[] = {
		{ SCE_CTRL_CROSS, A }, { SCE_CTRL_CIRCLE, B }, { SCE_CTRL_SQUARE, X }, { SCE_CTRL_TRIANGLE, Y },
		{ SCE_CTRL_L, LB }, { SCE_CTRL_R, RB }, { SCE_CTRL_LTRIGGER, LT }, { SCE_CTRL_RTRIGGER, RT },
		{ SCE_CTRL_SELECT, BACK }, { SCE_CTRL_START, START }, { SCE_CTRL_L3, L3 }, { SCE_CTRL_R3, R3 },
		{ SCE_CTRL_UP, UP }, { SCE_CTRL_DOWN, DOWN }, { SCE_CTRL_LEFT, LEFT }, { SCE_CTRL_RIGHT, RIGHT },
	};
	for (auto & b : buttons)
		if (d.buttons & b.vita) s.buttons |= 1u << b.button;
	s.lt = d.buttons & SCE_CTRL_LTRIGGER ? 255 : 0;
	s.rt = d.buttons & SCE_CTRL_RTRIGGER ? 255 : 0;
	// Up and right positive, the whole short's range like SDL's. (The left and the top end are 128 from the middle, one
	// more than the others, and past a short: they came round as all the way to the right, and down.)
	auto axis = [](int from) { return (short)std::clamp(from * 257, -32767, 32767); };
	s.lx = axis(d.lx - 128);
	s.ly = axis(128 - d.ly);
	s.rx = axis(d.rx - 128);
	s.ry = axis(128 - d.ry);
	// JSRF_PAUSEAT=seconds (a test): START is pressed then, for a look at the pause screen
	static const double pauseAt = getenv("JSRF_PAUSEAT") ? atof(getenv("JSRF_PAUSEAT")) : 0;
	if (pauseAt > 0 && HostSeconds() > pauseAt && HostSeconds() < pauseAt + 0.2) s.buttons |= 1u << START;
	// JSRF_AUTOPLAY=seconds (a test): A is tapped through whatever is being said until then, and after that the player
	// skates about: the same play each time, for its speed to be measured
	static const double talk = getenv("JSRF_AUTOPLAY") ? atof(getenv("JSRF_AUTOPLAY")) : 0;
	if (talk > 0) {
		double now = HostSeconds();
		if (now > 10 && now < talk && fmod(now, 0.5) < 0.12) s.buttons |= 1u << A;
		if (now >= talk) {
			s.lx = (short)(20000 * sin(now * 0.7)), s.ly = 28000;
			if (fmod(now, 4) < 0.3) s.buttons |= 1u << A;   // (a jump)
		}
	}
	return s;
}

bool Connected(int port) { return port == 0; }

bool Rumble(int, WORD, WORD) { return false; }   // (the Vita does not rumble)

void End() {}

}  // namespace pads
