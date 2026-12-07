# Converting a family of classes to run every tick

The brief each conversion pass works from (step 3 of README.md's plan). Read first, in this order:

1. `src/JSRF/Core/TickRate.hpp`: the header comment is the rule book (g_step, g_frame, TICK_EVERY, TickApproach,
   TickWhole, TickRest, the collision rules). `src/JSRF/Core/TickRate.cpp` is short; read it too.
2. The audit report(s) named in your task, in this directory: they list, per class and line, what in your family is
   tied to the 60 Hz frame. Line numbers are those of `Jet2Decomp/src/JSRF/...` unless they say `src`.
3. An example of converted code: `src/JSRF/Event/PlayerCamera.cpp` (a small class that runs every tick) and
   `src/JSRF/Player/PlayerSkate.cpp` (the player uses its own g_playerStep / g_playerFrame, which mean the same as
   g_step / g_frame).

## The project in two paragraphs

Jet2 is a PC port of an Xbox game from a decompilation. `Jet2Decomp/src/` is the decompiled source (a git submodule: never
edit it). `src/` holds the port's files at the same relative paths; a file there replaces the decompilation's file of the same path
in the build (`build/src/` is the merged, machine-rewritten tree the compiler sees: read it only to place a compiler
error, never edit it). The game ran at 60 Hz with everything counted in frames. The port runs the logic at 60, 120,
240 or 480 ticks a second. Today only a few classes run every tick; the rest run on the first tick of each 60th
(`g_tick60`) and are drawn N times in the same pose, which is what this work removes.

The goal: every class of your family runs every tick and moves smoothly at any rate, and at 60 Hz (g_step == 1,
g_frame always TRUE) the game is exactly as it was: same arithmetic, same order of random numbers, same counts.
The game must also play the same at every rate: same speeds, same durations, same distances, same damage, same
number of things spawned, same sounds played once.

## How to convert a class

- Make the port's copy of each Jet2 file you change: `python tools/tickcopy.py JSRF/Dir/File.cpp` (it applies the
  build's existing text patches for that file into the copy). Then edit `src/JSRF/Dir/File.cpp`. Files that are in
  `src/` already are edited where they are. Change `.cpp` files only: no class layout changes, no header copies. If
  you need a value kept between ticks, use `TickRest(this, n)` or a file-static keyed the same way.
- Put `TICK_EVERY(this);` as the first statement of the class's Exec0Default (or its first Exec if it has no
  Exec0Default), and include `"../Core/TickRate.hpp"`.
- From then on EVERY Exec the class overrides (Default, Event, FreezeCam, CoveredPause, UncoveredPause; 0 and 1) runs
  every tick. Convert each, or start it with `if (!g_frame) return;` when it has nothing that moves.
- Use `g_step` and `g_frame`, not g_tickStep and g_tick60: code written with them is right whether or not the class
  running it is converted, so a base class or a helper shared with classes outside your family stays right.
- Objects that are not actions (members of a flock, parts, helper structs with an Update) run with the step of the
  action that drives them. Convert the driver and everything it drives together.
- Inside draw code (DrawList*, anything reached from it) never use g_step: use g_drawStep (60ths since the last drawn
  tick) and g_draw60 (first drawn tick of a 60th). Better: move the advance into an Exec.
- Do not sprinkle `if (!g_frame) return;` over a whole Exec of a class that moves: that leaves it at 60 Hz. The point
  is that motion, animation and fades advance every tick. Gate only what counts or decides.

What to look for in every Exec and everything it calls:

| The 60 Hz code | Every tick |
|---|---|
| `pos += vel;` `angle += rate;` `frame += 1.0f;` `fade -= 0.05f;` | times `g_step` |
| `vel += accel; pos += vel;` | `vel += accel * g_step; pos += vel * g_step;` |
| `vel *= 0.9f;` (damping a frame) | `vel *= (float)pow(0.9, g_step)` (or 1 - TickApproach(0.1)) |
| `x += (target - x) * k;` `x = x * (1 - k) + target * k` | `TickApproach(k)` for k |
| `addModOrClamp(anim, &frame, rate, ...)`, `AdvanceFrame(..., rate, ...)` | `rate * g_step` |
| `angle = TurnAngle(angle, to, 0x111)` and other integer steps | `TickWhole(TickRest(this, n), 0x111)` |
| `if (++counter > 30)`, `timer--`, `frames++` (integers) | under `if (g_frame)` |
| a float timer `t += 1.0f; if (t >= 30.0f)` | `t += g_step` (if nothing tests it for equality) |
| `g_fRng.get()`, `rand()` | under g_frame only: the same number of draws a frame as at 60 |
| sounds, spawning actions, SetDelete on a count, score, damage dealt | under g_frame, or on the event itself |
| registering with tags / talk / points / regions; reading their results | under g_frame |
| `g_collisionManager.registerObjectCollisions(...)` and the other two register calls | may stay as they are |
| `setupSphereCollider` + `addColliderSphereQuery` and reading the results | every tick, as they are |
| a position difference used as a velocity (`pos - lastPos`) | divide by g_step |
| `if (frame == 12.0f)` / `(int)frame == 12` cue tests on a frame that now moves in fractions | "crossed 12 this tick": `before < 12.0f && frame >= 12.0f` |
| a history ring pushed once a frame (trails, ribbons) | push under g_frame; move the head every tick |

Samples of an animation at a fractional frame are fine: the model code interpolates (the player does this already).

## Limits

- Edit only the files listed for your family (plus port copies of them). If something outside your list must change
  for your conversion to be right, do not change it: say so in your report with file, line and what is needed.
- Never edit: `Jet2Decomp/`, `x64/edits.py`, `build.py`, `src/JSRF/Core/TickRate.*`, any `.hpp`, anything under `host/`
  (another session is working there), `docs/`.
- No git commands that change anything (no commit, stash, checkout, reset, add). Do not run the game or
  `tools/test.py`. Do not delete files.
- Other passes are converting other families at the same time in the same tree. Their files may fail to compile while
  they work; that is not yours to fix.
- Classic mode is another build (`jsrf_x86.exe`) that takes Jet2's files, not `src/` copies, so it is untouched by
  what you do. Exception: `src/JSRF/Stage/FallingStageObjectsExec.cpp` and `src/JSRF/Event/HostGlue.cpp` are built for
  Classic too: leave those two alone.
- Comments: plain sentences like the code around them, saying what the line is for at the tick rate. No banners, no
  "TICK:" tags, no change logs.

## Checking your work

`python tools/tickbuild.py` builds the Modern game one caller at a time (it waits for other passes' builds) and
prints the failing units with their errors. Your files must compile. Errors in files that are not yours, a link error
because `jsrf.exe` is in use, and anything in `host/` are not yours: ignore them. Build after each few files rather
than once at the end. A build takes from 20 seconds to a few minutes.

Before you finish, re-read each converted Exec once asking: at g_step == 1 and g_frame TRUE, is this the same
arithmetic as Jet2's file? And: does anything in it still happen N times a frame that should happen once, or once a
frame that should be spread over the ticks?

## Your report

Your final message is read by the session that integrates all families and then tests them in the game. Give:

1. Per class: converted (which Execs), or left at 60 Hz and why.
2. Anything you were unsure of, with file and line: places where the right behaviour was a judgement call.
3. Anything outside your files that needs to change.
4. What to test in the game for your family: which mission / stage / situation shows each converted class, as
   precisely as the source lets you tell (stage or mission numbers, object names, how to trigger it).
