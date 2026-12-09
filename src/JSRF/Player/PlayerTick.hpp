/* JSRF PC port: JSRF/Player/PlayerTick.hpp
The player at the tick rate (Core/TickRate.hpp). Every movement state and the cutscene's Exec run every tick. While
the player's code runs, g_playerStep is the share of a 60 Hz frame it moves by and g_playerFrame says whether its
counters and waits advance. The bookkeeping that counts in 60 Hz frames (the blocks of Exec0Default and Exec1Default,
PlayerTickFrame) runs with a step of 1; there g_playerEveryTick is FALSE and the presses seen are all of those since
the last 60 Hz frame, not this tick's alone.
*/
#pragma once

#include <math.h>
#include "../Core/TickRate.hpp"

struct CPlayer;

extern float g_playerStep;
extern BOOL  g_playerFrame;
extern BOOL  g_playerEveryTick;

void PlayerTickBegin();                     // sets the three for a tick of the player
void PlayerTickFrame();                     // the three for the bookkeeping of a 60 Hz frame
void FollowPlayerSounds(CPlayer * player);  // the player's sounds to where they are now (Sound/PlayerSounds.cpp)

// What the port keeps of a player beside CPlayer: where the tick started, the presses since the last 60 Hz frame
struct PlayerTickState {
	const CPlayer * player;
	D3DVECTOR tickFrom;
	UINT pending;
	BOOL pendingTaken;  // the 60 Hz frame that saw pending is over
	UINT skated;        // 2 after a tick that skated, 1 the tick after it: whether the skate goes on
	float skateSteps;   // of a 60 Hz frame, the steps skated since the skate began
	BOOL inputSkipped;  // the 60 Hz frame's input is skipped (CPlayerInput::Exec0Default)
	float yawRest, turnRest, leanRest;   // the parts of an angle unit PlayerWhole has yet to give
	BOOL riseWaits;     // a jump begun between 60 Hz frames: no rise before its first frame (UpdateAir, MoveAirborne)
	float shareRestX, shareRestZ;   // the parts of an angle unit PlayerShare has yet to give
	float fallAdd;      // added to the vertical speed of the next move in the air (PlayerFallAdd)
	UINT fallWaitFrame; // frameCounter of the 60 Hz frame whose rise step ends the rise: the fall begins with the next
	D3DVECTOR eventMove;   // in a cutscene, the move of the last 60 Hz frame (Exec1Event)
	int surfaceId;              // the object stood on and its triangle in its two poses as the last tick saw them,
	D3DVECTOR surfaceA[3], surfaceB[3];   // whether it was posed anew that tick, and whether the object is posed
	BOOL surfacePosed;          // every tick or on the 60 Hz frames alone (SurfaceMove, MoveStep)
	BOOL surfaceEveryTick;
	D3DVECTOR grindMove;        // the move of the grind's last tick along its rail and that tick's step (0: none), for
	float grindMoveStep;        // the rail's end (AdvanceGrind)
};
// Whether skating's rail search waits: at 60 Hz the first search after the skate begins (a landing off a rail, from the
// air) is a whole frame's step on, so a rail within that step is not met; the ticks before that step is made do not
// search either, or the end of the rail just left is taken again
BOOL PlayerTickRailWait(const CPlayer * player);
PlayerTickState * PlayerTickOf(const CPlayer * player);
UINT PlayerTickMask(const CPlayer * player, UINT mask);    // the input mask as the running code sees it
void PlayerTickPresses(const CPlayer * player, UINT mask); // the input mask of this tick, for pending

// The share of the way an approach by k a frame makes in a step of the player
inline float PlayerApproach(float k) {
	if (g_playerStep == 1.0f) return k;
	return 1.0f - (float)pow(1.0 - k, (double)g_playerStep);
}

// value / divisor a frame (a turn by a part of what is left), for a step of the player: the whole units of this
// tick's share, the rest carried in *rest. Truncated tick by tick the turn stopped 18 units short at 240 Hz and 36 at
// 480; it stops under divisor units, where value / divisor is 0 at 60 Hz.
inline int PlayerShare(float * rest, int value, int divisor) {
	if (g_playerStep == 1.0f) return value / divisor;
	if (value < divisor) {
		*rest = 0.0f;
		return 0;
	}
	float x = value * PlayerApproach(1.0f / divisor) + *rest;
	int whole = (int)x;
	*rest = x - (float)whole;
	return whole;
}

// A fall gains fallStep of speed a frame and moves by the speed it has: at 60 Hz the frames' moves are v, v - f,
// v - 2f. Gaining f times the step each tick and moving by the speed times the step, the ticks of a frame move
// f (1 - step) / 2 more or less than that frame did (more if the speed changes before the move, less if after).
// The correction, for the next move in the air: sign is -1 where the speed changes before the move (the jump, the
// halfpipe's air), +1 where it changes after it (the heavy hit). Zero at 60 Hz.
inline float PlayerFallAdd(float fallStep, float sign) {
	return sign * fallStep * (1.0f - g_playerStep) * 0.5f;
}

// An angle step of whole units a frame ((int)perFrame at 60 Hz), for a step of the player: the whole units of this
// tick's share, the rest carried in *rest to the next. Truncated tick by tick, a step under rate / 60 units a frame
// never turned at all, and every other one came short.
inline int PlayerWhole(float * rest, float perFrame) {
	if (g_playerStep == 1.0f) return (int)perFrame;
	float x = (float)(int)perFrame * g_playerStep + *rest;
	int whole = (int)x;
	*rest = x - (float)whole;
	return whole;
}

// The camera's rests (TickWhole) by viewport
extern float g_cameraRest[4][8];

