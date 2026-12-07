# Audit 3: Stage (stage objects, collision manager, regions, tags)

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: Jet2Decomp/src/JSRF/Stage (+ src/JSRF/Stage/FallingStageObjectsExec.cpp). Read-only; nothing built or run. No class in this area is converted, so there are no D items.

## 1. Census

- CStage (CStage.cpp) — A — static; re-registers stage collisions/rails each 60 Hz frame. (AddTextureAnimations runs at 60 Hz: texture scroll steps, low; StageBin not read.)
- CSysColiManager (CSysColiManager.cpp) — C — QueryObjects wipes the player's stand-on points every tick (F1); persistent registration lists are walked every tick and can dangle (F3).
- CMotionStageObjects (CMotionStageObjects.cpp) — B+C — animated platforms/doors step at 60 Hz; stand-on trigger dead above 60 Hz (F1); contact threshold (F2); draw-gated collision (F4).
- CStageObjectSet (CStageObjectSet.cpp) — B — looping animated objects with moving collision and rails; the player's carry is correct (Q1), the picture judders.
- CMotionStageObject (CMotionStageObject.cpp) — C — the known StageHitFromContacts case; 60 Hz slide/fall; draw-gated.
- CStageHitObject (CStageHitObject.cpp) — C — knock velocity from the player's per-tick offset: 4x and 16x weaker (F2); draw-gated collider.
- CStageParentObject (CStageParentObject.cpp) — C — throws its pieces along the unnormalised player offset: 4x slower (F2); draw-gated.
- CFallingStageObjects (src/JSRF/Stage/FallingStageObjectsExec.cpp) — C — knock velocity from |otherOffset|: 4x weaker (F2); draw-gated collision; thrown pieces vanish on an undrawn frame (F4).
- CAnimatedStageObject (CAnimatedStageObject.cpp) — B (low) + C (low) — 60 Hz animation; `> 0.01` contact threshold; collision is registered unconditionally.
- CStageChildObject (CStageChildObject.cpp) — B (low) — debris falls at 60 Hz; only talks to its 60 Hz parent. DrawList sets state 7 when out of view (idempotent).
- CPlayerSlots (CFallingStageObjects.cpp) — A — logic only, makes CPlayerInput.
- CFadingModel, CBouncingParticle (CFadingModel.cpp) — B (low) — 60 Hz animation, fade and particle motion; no player coupling.
- CFlyingModel (CFlyingModel.cpp) — B (low) — type 0 moves along its curve at 1/60 per frame; type 1 dies if a frame has no draw (F4). The player's moveVector it reads is normalised, so fine.
- CGlowProp_MAYBE (CGlowProp_MAYBE.cpp) — B (low) — two loops at 0.5 frame per frame, world-static.
- CPlacedModel (CPlacedModel.cpp) — B (low) + draw-driven — DrawListFreezeCam advances the animation inside the draw (F5).
- CTouchTrigger and its four kinds (TouchTrigger.cpp) — A — static sphere, 60 Hz countdown; the player meets it on the 60 Hz tick as on Xbox.
- CStageObjectManager, CStageSpawnGroup (CStageObjectManager.cpp) — A — factories.
- StageObjectHelpers.cpp — StageHitFromContacts is the known case; the rest are pure helpers (A).
- CPointRegistry (CPointRegistry.cpp) — A — 60 Hz only; QueueLockOn is gated by g_playerFrame and the result is stable for the frame. Point positions update at 60 Hz, so a marker pinned to another player lags up to 3 ticks (low; PointDrawAction is not in my files).
- CSysBoxRegionManager — A — position-sampled at 60 Hz.
- CSysChallengeRegionManager — A — position and state sampled; `time += 1/60` once per 60 Hz frame; the grind and wall-ride amounts are set under g_playerFrame.
- CSysDeathWarpManager — A — segment-based over the whole frame.
- CSysRouteSectionManager — A — kind 0 segment, kinds 1 and 2 position.
- CSysExitNameRegionManager — A — position-sampled.
- CSysPlaneRegionManager — A — segment, front face only.
- CSysTagManager (CSysTagManager.cpp) — A — 60 Hz; QueueTagLookup and the back-tag refresh are gated by g_playerFrame.
- Tag (CSysTagManager.cpp) — B (low) — paintFade +0.05, view fades 1/30, marker animation 0.5 per frame; world-static. RegisterView in DrawList is idempotent.
- TagList — A.
- GraphSearch — A — pure utility, called from 60 Hz actions.

## 2. Findings

### F1. Stand-on points and rail hits are wiped before anyone reads them — HIGH
- `Jet2Decomp/src/JSRF/Stage/CSysColiManager.cpp:2870-2880`: QueryObjects zeroes `pointCnt` of every registered object and `hitCnt` of every active rail. It runs every tick (`src/JSRF/Event/ActMan.cpp:201`).
- The player adds its point only on the 60 Hz tick, in Exec1: `src/JSRF/Player/PlayerMovement.cpp:484-485` (AddPoint) and `:901-902` (AddHit), both under g_playerFrame.
- The readers run in Exec0 of the next 60 Hz tick. By then ticks T1..T3 have zeroed the count, because the object entry list persists between ticks. At 120/240/480 they always read 0.
- Readers of `pointCnt`:
  - `CMotionStageObjects.cpp:517`, `:593`, `:656` (flag 0x800000 stand-on platforms: start, hold, restart).
  - `CMotionStageObjects.cpp:807` (kind 1, the blended-motion model).
  - `Actor/CStageCarObject.cpp:170`.
  - `Actor/CThrowingWalker.cpp:351`.
- Effect: stand-triggered platforms never start, and state 5 drops straight to 8.
- Fix: clear `pointCnt`/`hitCnt` only when g_tick60 (a port copy of QueryObjects or an x64/edits.py patch).
- Confidence: verified end to end by reading.

### F2. Siblings of the known collider-offset bug — HIGH for the first three
All read the player's `otherOffset`, which is one tick's move.
- `src/JSRF/Stage/FallingStageObjectsExec.cpp:342-358` (state 1) and `:375-389` (state 3): velocity = |offset| × normal × 2.5, y = |offset|. 4x weaker at 240 Hz.
- `CStageHitObject.cpp:661-672` (ResolveContact): n = |offset| × 0.7 scales the launch. 4x weaker.
- `CStageHitObject.cpp:709-713` (ReboundFromContact): velocity = n × otherOffset, quadratic, so 16x weaker; the gate `n > 0.01` is 4x harder to pass.
- `CStageParentObject.cpp:346-365`: pieces are thrown along the unnormalised offset × rand × 2.5. 4x slower.
- Threshold only, low: `CMotionStageObjects.cpp:708`, `:735`, `:926` and `CAnimatedStageObject.cpp:245` (`vNorm(otherOffset) > 0.01`); `CStageParentObject.cpp:348`.
- Fix: one change at the source. On g_tick60 ticks the player hands its parts' offset as the whole-frame move (position at this 60 Hz setup minus the last).
- Confidence: verified.

### F3. Dangling registration entries on the non-60 ticks — MED (latent crash)
- The three registration lists (stage collisions, stage rails, object entries) are reset only at T0, but RunQueries (`CSysColiManager.cpp:252`, `:331`) and QueryObjects (`:2871`, `:2885`) walk them every tick.
- The entries are members of the actions. Actions flagged DELETE are freed in the Exec1 walk on any tick (`src/JSRF/Event/Action.cpp:105-121`, not gated).
- An action that registered at T0 and is freed at T0 or T1 leaves a freed entry on the list for the rest of the frame. QueryObjects then writes `entry->collision->pointCnt = 0` into freed memory, and CollectObjectTriangles reads a node that RemoveNode freed.
- Concrete paths: `CAnimatedStageObject.cpp:221-226` (state 10: SetDelete, then registers); `CMotionStageObjects.cpp:867-879`; any stage or mission teardown while a player still queries, including CStage's own entries.
- On Xbox nothing walks the lists between the delete and the next reset.
- Fix: free DELETE-flagged actions only on the last tick of a 60 Hz frame, or unlink entries on destruction.
- Confidence: inferred from the code; not observed.

### F4. State set in DrawList, cleared in Exec1, combined with skipped draws — MED
- `host/device.cpp:842` skips up to logic/30 − 1 consecutive draws: 7 ticks at 240 Hz, 1 at 60 Hz. Skipped ticks run no DrawList (`ActMan.cpp:980`), so a whole 60 Hz frame can go undrawn whenever fps < 60.
- Objects then see drawn/visible = 0 at the next Exec0 and drop out for a frame:
  - CMotionStageObjects state 1 does not register its collision or collider (`CMotionStageObjects.cpp:502-526`). A player standing on it loses the ground for a frame.
  - CFallingStageObjects state 1 (`FallingStageObjectsExec.cpp:227`).
  - Collider queries of CMotionStageObject, CStageHitObject and CStageParentObject (cannot be knocked that frame).
  - CAnimatedStageObject's animation pauses.
  - CFallingStageObjects with flag 0x8000000 goes to state 10 and vanishes (`FallingStageObjectsExec.cpp:330`).
  - CFlyingModel type 1 ends (`CFlyingModel.cpp:272`).
- This also happens at 60 Hz logic when fps < 60.
- Fix: latch these flags from the last frame that actually drew, or do not clear them on frames with no draw.
- Confidence: inferred from the code.

### F5. Animation advanced inside a draw — LOW
- `CPlacedModel.cpp:122`: DrawListFreezeCam calls addModOrClamp. It now runs N times per 60 Hz frame, so the animation is 4x fast at 240 Hz in freeze-cam.
- Fix: gate by g_tick60.
- Confidence: verified.

### F6. Visible 60 Hz stepping
- CStageObjectSet and CMotionStageObjects moving platforms and rails: MED-HIGH while riding or grinding. The player is carried smoothly sideways but snapped to the 60 Hz pose vertically, and a rider on an object rail jumps with the rail once per frame, camera included.
- Fix: hand the player triangles and rail nodes interpolated between the two poses by tick fraction, drop the `* g_playerStep` on the carry, and draw the object at the interpolated frame.
- Everything else (debris, particles, tag markers, glow props) is low.

## 3. The three questions

### Q1. Moving object collision and rails
- Who poses per frame, all in Exec0 at 60 Hz:
  - CStageObjectSet kind 0: MoveObjectCollision at frame + speed (`:594`), TransformRail (`:679`).
  - CStageObjectSet kind 1: MoveObjectCollision (`:724`).
  - CMotionStageObjects: states 1, 3, 5, 6, 7, 8 (`:515-654`); kind 1 (`:877`) plus TransformRail for model 0xC45 (`:889`).
  - CFallingStageObjects state 3: PoseObject (`FallingStageObjectsExec.cpp:305`).
  - Outside my files: CPathThrower, CTagWalker, CEffectBody, CSprayMember, CSprayer, CTrackCar, CBouncingWalker, CPaintWalker, CThrowingWalker, CSpray, CTrailWalker.
- The pair is stable for all ticks of a frame. The list index flips only in TransformModel/TransformRail, and CollectObjectTriangles re-copies the same pair each tick.
- The delta is applied once in total, in N shares. triangleMove is recomputed each tick from the same pair and consumed as `carried * g_playerStep`:
  - `PlayerMovement.cpp:379-382` and `:519-522`.
  - `PlayerLandState.cpp:34-37` and `:196-199`.
- `PlayerSkate.cpp:74` does `(int)(triangleTurn * g_playerStep)`. A platform turn under 4 angle units per frame truncates to 0 at 240 Hz (low; not my file).
- Vertical carry: the hit plane is built from the older list (`CSysColiManager.cpp:1154`), and the player is re-snapped to it every tick. So T1..T3 vertical shares are discarded, and at T0 the plane jumps a full frame while the player has only a 1/N share.
- Pop risk, inferred: the ground probe must reach 0.75 × |dy per frame| at 240 Hz. A fast-descending platform could drop the player for a few ticks at each T0. The probe offsets are player-file data (somePlayerFile1[1], [2]) that I could not determine.
- Tunnelling: no new exposure. The plane teleports once per 60 Hz frame exactly as on Xbox, and the band a player can be caught in is the same.
- Object rails: AdvanceGrind (`PlayerMovement.cpp:779-781`) and MoveAlongWall (`PlayerMethodsTwo.cpp:2470-2471`) read `nodes[nodeSet]` each tick and place the player from railT, so there is no double application. TakeObjectRailSide reads `nodes[0]` whatever the set (original quirk, tick-independent).
- Not resolved: the first probe of FindRailOrWallAhead passes the two triangles to MapBetweenTriangles in the opposite order from the second probe (`PlayerMethodsTwo.cpp:1965-1966` against `:1988-1989`). I did not settle which sign is physically right. It is tick-independent either way.

### Q2. Result buffers
- The stage, object, collider and trace buffers are rewritten from index 0 every tick. On non-60 ticks only the player's queries exist, so every 60 Hz action's `query.results` pointers and `sphereQuery`/`boxQuery.results` lists go stale after T0.
- In my files every reader is in Exec1 of the same 60 Hz tick: CMotionStageObject, CFallingStageObjects, CStageHitObject, CStageChildObject, CBouncingParticle, CMotionStageObjects, CAnimatedStageObject, CStageParentObject, CPlacedModel. No DrawList and no next-frame Exec0 reads them. Safe.
- Trace hits are consumed immediately. Tag, lock-on and talk queries are 60 Hz only and their results persist.
- The unsafe parts are F1 (points and hits) and F3 (dangling entries).
- Who reads points: the list under F1, all Exec0 at 60 Hz (CThrowingWalker's phase not checked).
- Rail hits: the only references to `hitCnt` in the sources are the manager's own writes; nothing reads the list.

### Q3. Region managers
The player sets every member at T0 with lastPosition → position, then `lastPosition = position` (`src/JSRF/Player/PlayerHelpers.cpp:467-509`). Segments span the whole frame and are contiguous.
- Death warp: segment-based; `crossed` is consumed by the player before the line is set again at T0. No miss, no double fire.
- Plane region: segment, front face only; hits rebuilt each 60 Hz frame. No miss, no double fire.
- Route section: kind 0 segment, kinds 1 and 2 position-sampled; `hit[]` is a latch.
- Box, exit name, challenge: position-sampled at the 60 Hz position, identical to Xbox sampling.
- Challenge one-shot states (`AirborneState.cpp:142`, `:514`, `:531`; `PlayerMethodsTwo.cpp:2960`) set on any tick survive to the manager at the next T0, because the reset to 0 is T0-only. Last writer wins, as on Xbox.
- Point registry and tag manager: position-sampled at T0.
- The only difference from Xbox is that the frame's segment is the chord of an N-piece path. Negligible.
- Detection latency in 60 Hz frames is unchanged.
