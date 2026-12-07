# Audit 2: Actor, second half (path enemies, projectiles, cars, doors, walkers, portals)

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: Jet2Decomp/src/JSRF/Actor, CPaintWalker onward (read-only, nothing edited)

All paths below are under C:\Users\daniel\Desktop\Jet2PC\. None of these classes is converted, so every one runs on g_tick60 ticks only.

## 1. Census

Actions (CActBase):
- CPathEnemy (Jet2Decomp/src/JSRF/Actor/CPathEnemy.cpp, PathEnemyMotion.cpp) — B + C — small enemies that walk, hop and cling to the player; held position, bounce direction and freeze-cam animation are affected.
- CPathThrower_MAYBE (CPathThrower_MAYBE.cpp; its Exec1 is in Jet2Decomp/src/JSRF/Effect/ShadowVolumes.cpp) — B — turret turns, tilts and sweeps its beam in 60 Hz steps; logic is fine.
- CProjectile / CHomingProjectile / CFallingProjectile (CProjectile.cpp) — B — player-thrown items fly and spin in 60 Hz steps; hits are resolved in Exec1 of the same tick, fine.
- CMine (CProjectile.cpp) — A — static; blast is a 36-frame counter.
- CStageCarObject (CStageCarObject.cpp) — A, plus one draw-driven fade (low).
- CSwingDoors_MAYBE (CSwingDoors_MAYBE.cpp) — C + B — opening threshold reads the player's per-tick collider offset; door motion plays at 60 Hz.
- CTrackCar (CTrackCar.cpp, TrackCarGroup.cpp, TrackCarMethods.hpp) — B (+ mild C) — traffic moves in 60 Hz steps; a player standing on it is carried per tick against a surface that jumps per frame.
- CHoverMember_MAYBE (HoverMember_MAYBE.cpp, HoverAnimations_MAYBE.cpp) — B + draw-driven freeze-cam animation.
- CThrownObject / CThrownKind0..3 (ThrownObject.cpp) — B — enemy shots at 3.7–5.6 units/frame, visibly stepped; hit logic fine.
- CThrownPickup (ThrownPickup.cpp) — B — bouncing pickup steps at 60 Hz; logic fine.
- CThrownShot (ThrownShot.cpp) — B — homing shot and 95-point trail step at 60 Hz; logic fine.
- CMessageBox::Exec0Default (lives in CSysPortalManager.cpp) — A — timer and button sprite at 60 Hz, pad presses accumulated by TickRateEnter.

Mission components (run by CFlock::Exec0/Exec1/DrawList, so 60 Hz):
- CPointWalker (CPointWalker.cpp) — base class, B through its subclasses.
- CPaintWalker_MAYBE (CPaintWalker_MAYBE.cpp, TagWalkerSlots.cpp, PaintWalkerBlend.cpp) — B — walks toward the player in 60 Hz steps; registers an object collision the player can stand on.
- CRouteWalker / CRouteWalkerBase_MAYBE (CRouteWalker.cpp) — A — invisible group anchor; reads playerSpeed and moveVector, both per-frame units.
- CStopWalker_MAYBE (CStopWalker_MAYBE.cpp, StopWalkerAnimation.cpp) — B — logic fine.
- CTagWalker_MAYBE (CTagWalker_MAYBE.cpp, TagWalkerPose.cpp) — B — large walker with collision object and rail, stepped at 60 Hz.
- CThrowingWalker (CThrowingWalker.cpp, ThrowingWalkerSlots.cpp) — C (high) + B — never sees the player standing on it above 60 Hz.
- CTrailWalker (CTrailWalker.cpp, TrailWalkerStates.cpp) — B — walker and its extending trail/rail step at 60 Hz; logic fine.
- CFlockState_MAYBE / CFlockChain_MAYBE (FlockStates.cpp) — A — counters and flags only.
- CMissionComponent_MAYBE (MissionComponent.hpp) — A — abstract.

Managers:
- CSysPortalManager::calledDuringExec0Default (CSysPortalManager.cpp:212) — A — runs on g_tick60 against a whole-frame segment; the player's side (src/JSRF/Player/PlayerHelpers.cpp:420-467) is gated the same way and re-seeds tickFrom after the shift.
- CSysTeleporterManager::calledDuringExec0Default (CSysTeleporterManager.cpp:80) — A — same pattern; the consumer at src/JSRF/Input/CPlayerInput.cpp:460 is gated on g_tick60.
- PortalMember.hpp, TeleporterMember.hpp, fold_*.cpp — A — data and link stand-ins, no code.

## 2. Findings

### C1 (HIGH) — "player is standing on me" is lost above 60 Hz
- **Mechanism:** the player's AddPoint is gated by g_playerFrame (src/JSRF/Player/PlayerMovement.cpp:484-486), so it runs in Exec1 of the tick60 only. `CSysColiManager::QueryObjects` (Jet2Decomp/src/JSRF/Stage/CSysColiManager.cpp:2871-2880) zeroes every registered object's `pointCnt` and every rail's `hitCnt` on every tick, including sub-ticks (src/JSRF/Event/ActMan.cpp:201), because the object list persists.
- **Result:** the count set on the tick60 is wiped on the next sub-tick; any reader in Exec0 of the following tick60 always sees 0. At 60 Hz it sees 1.
- **Reader in my files:** `CThrowingWalker::UpdateCollision` (CThrowingWalker.cpp:346-363, called from Update in Exec0). Flag 0x1000000 and the switch to state 4 / mode 3 never happen, so the walker keeps turning toward and firing at a player riding it.
- **Dead reader:** CStageCarObject.cpp:170 (no effect either way).
- **Siblings outside my files:** Jet2Decomp/src/JSRF/Stage/CMotionStageObjects.cpp:517, 593, 656, 807 read `pointCnt` the same way (objects that react to being stood on). AddHit (PlayerMovement.cpp:901-903) has the same wipe; I found no reader of `hitCnt` in the tree.
- **Minimal fix:** in QueryObjects, reset `pointCnt` and `hitCnt` only when g_tick60.
- **Confidence:** verified end to end by reading; not run.

### C2 (MED) — swing doors use the player's per-tick collider offset as a force
- CSwingDoors_MAYBE.cpp:231 opens on `vNorm(otherOffset) > 0.1f`; lines 252-253 re-trigger on `> 0.01f`.
- At 240 Hz the player's part offset on the tick60 is a quarter of the frame's move, so the player needs more than 0.4 units/frame (0.8 at 480 Hz) to open a door. Slow approaches no longer open it.
- This is the same root cause as the known barrel bug.
- **Fix:** the player hands a whole-frame offset to 60 Hz observers (or divide by g_tickStep on the tick60).
- **Confidence:** verified in the door code; that the player's part offset is per-tick is taken from the brief.

### C3 (LOW-MED) — CPathEnemy bounce direction mixes per-frame and per-tick offsets
- CPathEnemy.cpp:929 calls `ReflectContact(&direction, hit, 0.1f, 1.0f)` (Jet2Decomp/src/JSRF/Mission/CMissionGeometry.cpp:94-107), which blends the enemy's own offset (per frame) with the player's (per tick).
- The result is normalised, so only the knock-away direction shifts toward the enemy's own motion; speed comes from playerSpeed and is correct.
- The other ReflectContact callers use weights (0, 1) and only the sign or direction of the result: CStopWalker_MAYBE.cpp:859, CTrailWalker.cpp:1362, HoverMember_MAYBE.cpp:648. Those are unaffected.
- **Fix:** same as C2.
- **Confidence:** verified.

### B1 (HIGH visibility) — clinging CPathEnemy lags the player
- `CPathEnemy::Held_MAYBE` (CPathEnemy.cpp:661-664) copies `player->holdPositions[slot]`, which the player refreshes every tick (src/JSRF/Player/PlayerHelpers.cpp:626-637), but only on tick60.
- The enemy on the player's back or arm is drawn 1 to 4 ticks stale and saws against the body at 60 Hz. The Xbox had a constant one-frame lag.
- The shake-off logic is fine: moveLength is normalised (src/JSRF/Player/PlayerPartPose.cpp:1219), and prevMovement/playerMovement are sampled at 60 Hz.
- **Fix:** in state 0x17, take drawPosition and position from holdPositions at draw time (or every tick), keeping counters at 60 Hz.
- **Confidence:** verified.

### B2 (MED-HIGH) — CTrackCar
- **Visible:** position advances by spec.speed once per frame (CTrackCar.cpp:159, TrackCarGroup.cpp); large, fast, close to the camera.
- **Coupling:** the collision object is posed once per frame (CTrackCar.cpp:215-229). The player scales the ground's frame move by g_playerStep (src/JSRF/Player/PlayerMovement.cpp:379-382), so the total carry is right, but the surface jumps on the tick60 and the player catches up over the frame. The player trails by up to (N-1)/N of the car's frame move, which matters at roof edges.
- The collider `offset = velocity` (CTrackCar.cpp:213) is per frame and correct for the player's hit-strength reads.
- **Fix:** convert CTrackCar (scale distance, speed and blendStep by g_tickStep; gate parkedFrames, sounds and contact reactions by g_tick60; pose collision every tick), or interpolate the draw and accept the collision lag.
- **Confidence:** verified for the car; the player's share logic was read only at the lines cited.

### B3 (MED) — everything else that moves
All step at 60 Hz against a 240 Hz player and camera:
- CHoverMember, CStopWalker, CTrailWalker (including trail growth at CTrailWalker.cpp:908), CTagWalker, CPaintWalker, CThrowingWalker, CPathEnemy, CPathThrower.
- Projectiles: CThrownObject (ThrownObject.cpp:257, 295), CThrownShot (ThrownShot.cpp:193-207, 376-403), CProjectile (CProjectile.cpp:228-236, 296-319), CThrownPickup.
- The extra billboard models drawn with `RotateY(g_missionPlayer->angle)` use a 60 Hz snapshot.
- Hits, throws, counters, RNG and sounds stay per frame and are correct. All stage traces in these files run in Exec1 of the same tick.
- **Fix:** a generic draw-side interpolation of position and angles between the last two 60 Hz states would cover the whole family more cheaply than converting each.
- **Confidence:** verified for Exec/Draw structure; the animation helper files were only scanned (see section 3).

### Draw-driven state (runs N times faster, since DrawList runs every tick)
- **CPathEnemy::DrawListFreezeCam** (CPathEnemy.cpp:284) and **CHoverMember_MAYBE::DrawListFreezeCam** (HoverMember_MAYBE.cpp:304) call `addModOrClamp(entries[15], &frame, 0.5f)` inside the draw. The freeze-cam idle plays 4x fast at 240 Hz. Severity low-med. Fix: step by 0.5f * g_tickStep or only when g_tick60. Verified.
- **CStageCarObject::DrawListDefault** (CStageCarObject.cpp:233-244) moves `fade` by 1/30 per draw, so tag marks fade 4x fast. Low; only when hasTag is set, which this file never does. Same fix. Verified.
- **`drawn` flag in CSwingDoors** (set in DrawList at CSwingDoors_MAYBE.cpp:289, cleared in Exec1 at 268) is safe while at least one tick per frame is drawn. If HostSkipDraw skips all N ticks of a frame, the door drops its collider for that frame. Low; inferred.
- pointHeld / ReleasePoint in the Draw functions is idempotent and fine.

### Latent, multiplayer only (LOW)
- These read collider results in Exec0 of the next frame: CPathEnemy.cpp:859 and 923, PathEnemyMotion.cpp:339, CStopWalker_MAYBE.cpp:847, CTrailWalker.cpp:1349, HoverMember_MAYBE.cpp:646.
- The result pool is restarted on every sub-tick (Jet2Decomp/src/JSRF/Stage/CSysColiManager.cpp:2915). With one player no pair is written on sub-ticks, so the stale lists survive. With two or more players touching, their contacts overwrite the pool entries these lists point at.
- The stage and object query pools (CSysColiManager.cpp:249, 2882) are overwritten on every sub-tick by the player's queries. No class in my files traces in Exec0, but any 60 Hz action elsewhere that traces last frame's `query.results` in Exec0 would read the player's triangles. Worth checking in the other audits.
- **Confidence:** verified mechanism; multiplayer impact inferred.

## 3. Not determined / coverage limits
- **Not read line by line**, only scanned for player, camera, collision, RNG and time couplings (none found):
  - StopWalkerAnimation.cpp, HoverAnimations_MAYBE.cpp, TrailWalkerStates.cpp, TagWalkerPose.cpp
  - PathEnemyMotion.cpp 654-1206
  - CTagWalker_MAYBE.cpp 1-356 and 940-1150
  - CTrailWalker.cpp 520-1100 (partly)
  - CStopWalker_MAYBE.cpp 256-360
  - CPaintWalker_MAYBE.cpp 500-640
- **Portal and camera:** I did not check whether the converted PlayerCamera has port-added world-space state that the portal shift (src/JSRF/Player/PlayerHelpers.cpp:443-456) does not move.
- **Player collider part types:** I did not confirm the player's sphere parts are type 0/1 as CSwingDoors expects; C2 assumes it, consistent with the known barrel bug.
- **triangleTurn:** not checked whether the rotation carried from a moving object is scaled per tick like triangleMove is.
