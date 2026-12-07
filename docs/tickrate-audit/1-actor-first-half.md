# Audit 1: Actor, first half (enemies, balls, bouncing and knockable objects, flock)

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: Jet2Decomp/src/JSRF/Actor, files sorting before "CPaintWalker" (none has a src/JSRF override; none is converted, so everything here runs on g_tick60 ticks only). The fold_*.cpp files are linker-layout stand-ins with no logic.

## 1. Census

- CBall (Ball.cpp, CBall.hpp) — B — thrown/bouncing ball moves, spins and homes on the player in 60 Hz steps; no correctness coupling found.
- CKnockableObject (CKnockableObject.cpp) — B + C (known bug, not re-reported) — slides/falls/animates at 60 Hz; reads the player's per-tick offset via StageHitFromContacts.
- CBouncingStageObjects (CBouncingStageObjects.cpp) — C + B — SIBLING of the known bug: launch speed taken from the player's collider offset.
- CCarGroup (CCarGroup.cpp) — A — no Exec/Draw of its own; a track container whose MoveAlongTrack/PointOnTrack helpers are called by CTrackCar (not my file).
- CFlock (CFlock.cpp) — B — the action that owns every walker below; logic only, but it drives and draws them, so they all step at 60 Hz. Region tests use g_missionPlayer 60 Hz samples (consistent).
- CPathNode (CFlock.cpp) — A — list bookkeeping.
- CBounceMachine (CBounceMachine.cpp, BounceAnimations.cpp) — B — walking/chasing/throwing enemy at 60 Hz; contact code is scale-invariant (see notes).
- CPlayerPoint_MAYBE (BounceAnimations.cpp:35-77, four state functions only) — B — point pinned to the player's position from a 60 Hz sample.
- CAimingWalker (CAimingWalker.cpp, AimingWalkerStates.cpp, AimingWalkerAnimation.cpp) — B — turret-like enemy turning/aiming at the player at 60 Hz; logic consistent.
- CBouncingWalker (CBouncingWalker.cpp, BouncingWalkerSlots.cpp, BouncingWalkerAnimation.cpp) — B (+ C-adjacent) — walking object with an object collision the player can stand on; posed at 60 Hz.
- CChaseWalker_MAYBE (CChaseWalker_MAYBE.cpp) — B — chasing enemy, its cloth, hand effects and a trail whose end is the player's 60 Hz position.
- CFlockMember (CFlockMember.cpp) — B + C — CPathEnemy-derived; HandleContacts mixes own (whole-frame) and player (per-tick) offsets; can be held on the player.
- CHiddenBird_MAYBE (CHiddenBird_MAYBE.cpp) — B + C — same HandleContacts pattern as CFlockMember.
- CHiddenHoverMember_MAYBE (CHiddenHoverMember_MAYBE.cpp) — B + C — same ReflectContact pattern in BounceOffStage.
- CBird, CFlockBird_MAYBE, CFlockWalker_MAYBE (CBird.cpp, CFlockBird_MAYBE.cpp, CFlockWalker_MAYBE.cpp) — B — only constructors, sound callbacks, factories and state tables here; behaviour is CPathEnemy's (not my file), including the Held_MAYBE state.
- Sound callbacks (RequestBounceSound, PlayFlockSound, PlayObjectsSound and the like) and factories (MakeBounceMachine, MakeFlock, MakeWalker, MakeAimingWalker, MakeObjectChain, MakeBirdRoute, CreateBall) — A — run from 60 Hz code; RNG draws are per 60 Hz frame.

D: none (no converted code in these files).

## 2. Findings

### C1. CBouncingStageObjects launch speed from the player's offset — HIGH — verified end to end
- CBouncingStageObjects.cpp:412-433 (state 1, at rest): `n = vNorm(&hit->otherOffset)`; if `n > 0.01f`, velocity = `-n * normal` (y = `|n * normal.y|`), capped at 2.
- CBouncingStageObjects.cpp:333-349 (state 3, moving): adds `-n * normal` to x/z and sets y from it.
- `otherOffset` is the player's collider part offset, which setupSphereCollider/setupCylinderCollider (CSysColiManager.cpp:1560-1585) set to the move since the last setup. The player sets up every tick, so at 240 Hz it is a quarter of a frame's move.
- Effect: objects the player skates through are launched about 4x slower and lower at 240 Hz (8x at 480). The 0.01 threshold is also met later, at 4x the player speed.
- Fix: on g_tick60 ticks the player hands a whole-frame offset (position now minus position at the last 60 Hz setup). That one change also fixes the known CKnockableObject/CMotionStageObject case and C2.

### C2. ReflectContact mixes whole-frame and per-tick offsets — LOW/MED — verified
- CFlockMember.cpp:326, CHiddenBird_MAYBE.cpp:~264 (HandleContacts), CHiddenHoverMember_MAYBE.cpp:202 (BounceOffStage): `ReflectContact(&direction, hit, 0.1f, 1.0f)`.
- CMissionGeometry.cpp:94-107 combines `selfOffset * 0.1` (the enemy's whole-frame move) with `otherOffset * 1.0` (the player's per-tick move), then the result is normalized.
- Effect: at 240 Hz the enemy's own motion weighs 4x more, so the direction a boosted-into enemy flies (and the forward/back/left/right bounce chosen by the 0.7 dot tests) is skewed. Launch speed is unaffected (it comes from g_missionPlayer->playerSpeed).
- Not affected: CBounceMachine::ResolveGroundContact (CBounceMachine.cpp:1203) passes a = 0, so only the direction of the player's offset is used.
- Fix: same as C1.

### B1. Enemies held on the player — HIGH visibility — verified
- CPathEnemy::Held_MAYBE (CPathEnemy.cpp:660-664, not my file) is in the state tables of CBird, CFlockBird_MAYBE, CFlockWalker_MAYBE, CHiddenBird_MAYBE and CFlockMember.
- It copies `player->holdPositions[slot]` into drawPosition on 60 Hz frames only, so grabbing enemies trail and judder against the player by up to one frame of player movement.
- Fix: convert the held state, or in DrawList position a held enemy straight from `player->holdPositions[slot]`.

### B2. Things pinned to g_missionPlayer->playerPosition — MED/HIGH — verified
- CChaseWalker_MAYBE::State9 (CChaseWalker_MAYBE.cpp:985): `trail->SetEndpoints(&place, &g_missionPlayer->playerPosition)`. The trail's player end steps at 60 Hz and is up to a frame stale. State8 (line 946) uses olderPositionCopy, a one-shot.
- CPlayerPoint_MAYBE::StayAtPlayer/MoveToPlayer (BounceAnimations.cpp:47-65): the point sits at the 60 Hz sampled player position (+13 y). Its class, draw and Exec are not in my files, so how it is shown is inferred.
- Fix: read the live `player->position` at draw time or every tick for these endpoints.

### B3. CBouncingWalker carrying the player — MED — verified
- CBouncingWalker.cpp:354-358 poses its collision (`PoseObject`) and registers it once per 60 Hz frame.
- The player's carry is already scaled: `triangleMove * g_playerStep` (src/JSRF/Player/PlayerMovement.cpp:379, PlayerLandState.cpp:34). So the distance carried is right, but the player moves smoothly while the object and its collision step, giving a sawtooth of up to 3/4 of a frame's object motion between player and platform.
- Related, in the player (not my file): `angleY += (int)(triangleTurn * g_playerStep)` at src/JSRF/Player/PlayerSkate.cpp:74 truncates to 0 at 240/480 Hz for small turns (|triangleTurn| < 4 at 240, < 8 at 480), so the player would not turn with a slowly turning platform.
- Fix: convert the walker's pose/draw (interpolate), and accumulate the turn remainder in the player.

### B4. Generic 60 Hz stepping of enemies and objects — MED — verified
- All CFlock walkers (CBounceMachine, CAimingWalker, CBouncingWalker, CChaseWalker_MAYBE, and CPathEnemy/CHoverMember members): position, heading, pose blends (`addModOrClamp ... 0.5f`), fades and blink (CBounceMachine::State33), cloth (`StepNodes`, CChaseWalker_MAYBE.cpp:748/759), attached effects, tag positions and point-registry positions all advance once per 60 Hz frame. Most visible while they chase near the player.
- CBall (Ball.cpp:482-531): flight, spin and homing step at 60 Hz. The ribbon point is written in DrawListDefault (Ball.cpp:215, `AddRibbonPoint`), but it only overwrites the current last point, so the extra draws do not advance it.
- CKnockableObject states 3/4 and CBouncingStageObjects state 3: sliding, falling and spinning at 60 Hz.
- Fix: convert per class (scale speeds, turn steps and animation steps by g_tickStep; gate counters, RNG, sounds and collider registration by g_tick60), or interpolate the drawn transform between 60 Hz states.

## 3. Checked and found consistent (no finding)

- **Draw-driven state:** none advances per draw. Draw functions only set idempotent flags (`drawn`/`visible`/`inView`, 0x40000/0x400000, `fade`) or do a guarded one-shot `ReleasePoint`. UpdatePointSprite and DrawTagProgress are stateless.
- **drawn/visible flags** (CKnockableObject, CBouncingStageObjects): set in DrawList every tick, cleared in Exec1 on 60 Hz frames; behaviour unchanged.
- **g_missionPlayer:** MissionPlayerState::UpdateFromPlayer samples once per 60 Hz frame, so prevPosition→playerPosition spans a whole frame and HasCrossedRegion/OneWay are right. moveVector is normalized and moveLength is already divided by g_playerStep (src/JSRF/Player/PlayerPartPose.cpp:1218-1219). playerSpeed is speedForwards (per-frame units).
- **Timers and RNG:** every counter and random draw in these files runs in 60 Hz code. Nothing uses m_dwAnimCount or real time.
- **boostTimer:** only tested `> 0`.

## 4. Not determined

- Whether the player sets up its collider every tick in movement states above 6. If it does so only on 60 Hz frames there, C1/C2 do not apply in those states.
- How the player's own response to these colliders behaves when contacts exist on only 1 tick in N (player-side code, not my files). The offsets it reads from these enemies are whole-frame.
