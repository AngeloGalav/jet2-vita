/* JSRF PC port: JSRF/Core/TickRate.hpp
The rate the game's logic runs at. The Xbox game steps once a frame at 60 Hz and counts everything in those frames; the
port steps g_tickRate times a second (60, 120, 240 or 480; the game runs at the same speed), each tick g_tickStep of
such a frame. At 60 every tick is a frame, g_tickStep is 1, and the game is as it was.

A class made to run at the tick rate says so with TICK_EVERY(this) at the top of its Exec0 (every action runs on the
60 Hz frames, so the first of them registers its vtable, and from then on its Execs run every tick); every other action
runs on the 60 Hz frames alone (g_tick60), as on the Xbox.

While an action's Exec runs, g_step is the part of a 60 Hz frame it is to do and g_frame whether to do what is done
once a frame: g_tickStep and g_tick60 for a class that runs every tick, 1 and TRUE for one that does not. Code written
with g_step and g_frame is therefore right for both, and may be shared by classes that are converted and classes that
are not (a base class's Exec, a helper). The rules for such code:

- Every Exec the class overrides runs every tick once it is registered: Default, Event, FreezeCam, CoveredPause and
  UncoveredPause, 0 and 1. Each is made for it, or begins with `if (!g_frame) return;`.
- What moves continuously is scaled by g_step: positions, angles, animation frames, float timers, fades. A speed
  changed by an acceleration takes the acceleration times g_step, and moves by speed times g_step.
- An approach by a share of what is left (x += (target - x) * k) takes TickApproach(k): the share that compounds to k
  over a frame.
- An integer step (an angle of whole units) takes TickWhole with a rest, so the parts of a unit are not lost; the rest
  is one of TickRest's (a class's layout is not changed).
- What counts or decides is done once a frame, under `if (g_frame)`: integer counters and waits, cues, sounds, random
  numbers, spawning and deleting, a state's change by a count. A change of state by a position reached or a contact
  may come on any tick. A float timer may instead take g_step if nothing tests it for an exact value.
- An object that is not an action (a flock's member, a part) runs when the action that drives it does, with that
  action's g_step: the driver and what it drives are converted together.
- Collisions. The stage, the objects and their rails are registered on the 60 Hz frames and stay for the ticks
  between: registerStageCollisions, registerStageGrindPath and registerObjectCollisions do nothing between frames, so
  they may be called every tick. An object's registered collision is posed where the object is whenever it calls
  MoveObjectCollision / PoseObject / TransformRail, on any tick. Queries and colliders (addQuery,
  addColliderSphereQuery, ...) last one tick: they are added every tick and their results read the same tick. A
  collider's offset (its move since it was last set up, which others read as how hard they are hit) is in 60 Hz frame
  units whatever the rate: setupSphereCollider and setupCylinderCollider divide it by g_colliderStep; code that
  computes such a move itself (a position's difference from the last tick's) divides by g_step.
  Between frames a class that runs every tick meets only the others that do; it meets the rest on the 60 Hz frames.
- The other registries (tags, talk, points, regions) are cleared and run on the 60 Hz frames: register with them, and
  read them, under g_frame.
- Draws run every tick whatever the class: what a draw advances takes g_drawStep / g_draw60, never g_step.
*/
#pragma once

#include <xtl.h>

struct CActBase;

extern int g_tickRate;      // ticks a second
extern float g_tickStep;    // of a 60 Hz frame, a tick
extern BOOL g_tick60;       // this tick starts a 60 Hz frame (and runs every action)

extern BOOL g_draw60;       // this tick's draw is the first of its 60 Hz frame: what a draw counts, it counts now
extern float g_drawStep;    // of a 60 Hz frame, the time since the last tick drawn
// Whether a draw follows the actions of this 60 Hz frame. What a draw says of an object (that it was drawn, that it is
// in sight) is cleared for the next one to say anew only then: at thirty frames a second every other tick is not
// drawn, and an object that takes "not drawn since the last tick" for "out of sight" was gone as soon as it was hit.
extern BOOL g_drawFollows;

void TickRateDraw(BOOL drawn);                  // each tick, after its actions: whether it is drawn
extern float g_step;        // while an action's Exec runs: the part of a 60 Hz frame it does (g_tickStep, or 1 if its class is not converted)
extern BOOL g_frame;        // while an action's Exec runs: whether it does what is done once a frame (g_tick60, or TRUE)
#define TICK_EVERY(action) TickRateEvery(action)
void TickRateEvery(const CActBase * action);    // registers the action's class to run every tick; g_step and g_frame from now

extern float g_colliderStep; // g_tickStep while an action that runs every tick runs, else 1 (the player sets its own)

// The share of the way an approach by k a frame makes in g_step of a frame
float TickApproach(float k);

// An angle step of whole units a frame ((int)perFrame at 60 Hz): the whole units of g_step's share, the rest
// carried in *rest to the next tick. Truncated tick by tick, a step under rate / 60 units a frame never moved.
int TickWhole(float * rest, float perFrame);

// A float kept for owner (an object's address) under a number of its choice, zero at first: the rest of a TickWhole,
// or what else a class that cannot take a new member has to keep between ticks
float * TickRest(const void * owner, int slot);

void TickRateBegin();                           // at the start of each tick
void TickRateConvert(const void * vtable);      // a class whose objects run every tick
BOOL TickRateRuns(const CActBase * lpAct);      // whether an action runs this tick
void TickRateQueryObjects();                    // the collision manager's work on a tick between 60 Hz frames
void TickRateTraceHits();                       // after the collision manager's work on a 60 Hz frame (JSRF_TRACE)
void TickRateResetQueries();                    // between 60 Hz frames: the collision queries go, what was registered stays

// The pad is read every tick. An action that runs every tick sees the presses and releases of that tick; one that runs
// on the 60 Hz frames sees all of them since the last such frame, as if the pad had been read then alone.
void TickRateInputRead();                       // after readInput
BOOL TickRateEnter(const CActBase * lpAct);     // whether lpAct runs this tick; if so, the pad it sees, until
void TickRateLeave();                           // after its Exec
void TickRateInputFrameEnd();                   // after the actions of a 60 Hz frame
