# Audit 7: Player (rest), camera, input, player sounds

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: player, camera, input, player sounds (read-only; nothing edited, built or run)
Paths are under C:\Users\daniel\Desktop\Jet2PC\ ; "src/" is the port's file, "Jet2Decomp/src/" the unmodified decompiled one.

=== 1. CENSUS ===

Player/PlayerHelpers.cpp (src)
- CPlayer::Exec0Default — A — 60 Hz block (boost timer, regions/portals over whole-frame move, stick-history shift, delays) correctly gated; per-tick part is only stickHistory[0], tickFrom, state func, QueueLockOn (gated)
- CPlayer::Exec1Default — A — per-tick state func2/TakeLockOn/UpdatePose/Blink; opacity scaled; rest gated by g_tick60/PlayerTickFrame
- CPlayer::Exec1Event — D — UpdatePose reads tickFrom, which is never set in event mode (entry D1)
- CPlayer::DrawPlayer / DrawListDefault/Event/FreezeCam/UncoveredPause — A — no state advance; CRibbonTrail::AddPoint per draw overwrites the same slot (idempotent)
- CPlayer has no Exec0/1 FreezeCam or Pause variants (only Exec0Default, Exec1Default, Exec1Event; Exec0Event = Exec0Default)
- getInputMask_MAYBE, SmoothStick, LeanToStick — A — scaled / compounded
- g_movementStateFuncs1/2, states 7..27 — B — 60 Hz player under a per-tick camera (entry B1)
- SprayTagTimer, CPlayerHolder — A — 60 Hz counters / cutscene holder

Player/PlayerPartPose.cpp (src)
- CPlayer::UpdatePose — D (low) — everything scaled or gated, except first-tick blend values and PlayerShare truncation (D4)
- cloth loop inside UpdatePose — B — stepped on 60 Hz frames only, nodes in world space (B2)
- CPlayer::Blink, sound keys, PlayAnimationVoice, move/tired loop restarts — A — frameCounter is 60 Hz; keys fire once on the integer-frame crossing; host `playing` flag is set synchronously

Event/PlayerCamera.cpp, PlayerCameraModes.cpp (src)
- PlayerCamera::Exec0Default, ExecMoving, ApproachVector, QueryStage, fades, height, mode blends — A — TickApproach compounded, linear steps scaled, queries re-added every tick
- ChaseCamera (mode 4), WallCamera (mode 5) — D — double scaling (D2)
- FreeLook and first-person stick turns — D — int truncation (D3)
- ExecMode0/1/2 — D (low) — animation sampled at floor(frame) (D5)
- ChaseCameraKeepDistance (3), LockOn (9), Graffiti (13), modes 6/7/10/11 — A — own yaw state or rigid to player->position
- PlayerCamera::Exec1Default, Enter* functions, SetFade — A
- PlayerCamera::DrawListDefault — D (low) — boost fade state (s_boostTime/s_boostAlpha) advances inside the draw (D6)

Input/CPlayerInput.cpp (src)
- CPlayerInput::Exec0Default — A — per-tick edges for the human player; AI/autoskate/record/replay, cutscene globals, keepYawFrames gated to 60 Hz
- replay (state 1) / record (state 2) — C — 60 Hz-indexed inputs driving a per-tick player (C3, inferred)
- FillComputerInput, path search, TurnTowards, setAutoskate — A — 60 Hz only, Random() only at 60 Hz

Jet2Decomp/src/JSRF/Input (rest)
- CRumble::Advance (Rumble.cpp) — C — runs every tick unscaled (C2)
- readInput / PadHost — A — per-tick edges, merged for 60 Hz actions by TickRateEnter
- CPauseScreen (+ src PauseSettings), CRoboyMenuFull, CClearScreen, CVersusModeSelect, CSaveMenu — A — 60 Hz menus with merged presses
- PlayerRumble.cpp (RumbleHit, StartTiredLoop, StartLoopSound, FollowLoopSound) — A — event-driven

Sound/PlayerSounds.cpp (src)
- voice/sfx one-shots — A — event-driven
- UpdateWallrideState (state 4) — A — pickups/spray/stamina/timer gated by g_playerFrame, ram speed scaled

Player contact code (src PlayerMethodsTwo.cpp, PlayerMovement.cpp, PlayerLandState.cpp; jet2 PlayerDamage.cpp)
- TakeStageContact, otherType 0 (player vs player) — C — hitSpeed is one tick's move (C1)
- TakeStageContact stagePush — C (low) — push-out applied every tick (C4)
- FindDeepestContactType1/4/5/6/7/8/9, SlowCopContact, damageCop_MAYBE — A — other side is 60 Hz, whole-frame offsets
- ContactAnimation, FlyingContactAnimation — A — sign of a dot product only
- QueueLockOn, TakeLockOn — A — query gated; press 0x400000 read per tick; no-camera branch gated
- dealDamage_MAYBE and hit handlers, UpdateDrop/SteerCrawl/UpdateRise — A as code (timers in frames, decremented at 60 Hz); see B1 for the states

Player (jet2, other files)
- PlayerPartSettings.cpp (victory/die/lose/useItem), PlayerStateTables.cpp, PlayerCombo.cpp (UpdateClearOverlay, ThrowBomb, combo counters, ProfK clips) — A — event-driven or lookups
- CPlayerSnapshot (PlayerSnapshot.cpp) — A — copies level values on request
- CCarriedBall (CarriedBall.cpp) — A — state holder, no per-frame routine
- CManikin (CManikin.cpp) — B (low) — 60 Hz NPC; its hit threshold uses g_missionPlayer->playerSpeed (a speed, not an offset), ReflectContact result is normalised, so no coupling
- CRailSlider (CRailSlider.cpp, RailModel.cpp) — B (low) — moves along rails at 60 Hz; DrawListFreezeCam advances its animation in the draw (B5)
- PickupList, CCollectible, CSpawnedGraffitiSoul, GraffitiSoulList (CPlayer.cpp) — B (low) — spin and scale-in step at 60 Hz; draw-set/exec-cleared flags are levels
- CMysteryTapeCollectView — B (low) — freeze-cam camera animation at 60 Hz
- CPlayerEffects, CWindEffect, CPickupEffect (PlayerEffects.cpp) — B — emitters placed at player attach points at 60 Hz (B3)
- CSkateRibbon, CSkateRibbonAlt_MAYBE — B — ribbon head sampled at 60 Hz (B3)
- CFadingRibbon, CFadingRibbonAlt_MAYBE — A — detached ribbons, fade at 60 Hz

=== 2. ENTRIES ===

C1. Player-vs-player ram strength — HIGH — verified by reading; sibling of the known barrel bug
src/JSRF/Player/PlayerMethodsTwo.cpp:3041 (TakeStageContact): `*speed = vNorm(&best->otherOffset)` for otherType 0. The other player sets up its sphere collider every tick, so this is one tick's move. It feeds `> 1.3888888f` (hard) and `> 0.6944444f` (mid) in DispatchDamage/DispatchContact/DispatchContactResult (src/JSRF/Player/PlayerLandState.cpp:1075-1160), which are per-60 Hz-frame speeds. At 240/480 Hz every ram in versus mode and against AI rivals is classed soft.
Fix: the player hands a whole-frame offset (divide its part offsets by g_playerStep after setup, or keep the offset relative to the position one 60 Hz frame ago). The same fix cures the known barrel bug.

C2. Rumble patterns run 4x fast — MED — verified end to end
Jet2Decomp/src/JSRF/Input/Rumble.cpp:59 `time += 1.0f` in CRumble::Advance, called from CRumble::Update, from CMusashi::ReadControllers (Jet2Decomp/src/JSRF/Musashi.cpp:148), from readInput(), which the idle loop calls every tick. Patterns play 4x fast and short at 240 Hz, 8x at 480.
Fix: advance by g_tickStep (time is a float and GetSpeeds interpolates), or gate Advance by g_tick60.

C3. Replay/record fidelity — severity undetermined — inferred
src/JSRF/Input/CPlayerInput.cpp:418-782: states 1 and 2 step once per 60 Hz frame, but the replayed CPlayer integrates per tick in states 0..6, so a trajectory can drift from the recording. Not measured.
Fix: PlayerTickBegin treats a player whose CPlayerInput state is 1 (and 2) as 60 Hz-only.

C4. Player-player push-out — LOW — verified by reading
TakeStageContact adds depth*scale to stagePush every tick; the Move steps consume it unscaled. Overlapping players separate 4x faster.
Fix: scale the push by g_playerStep.

D1. Exec1Event uses a stale tickFrom — MED — code path verified, animation data not
src/JSRF/Player/PlayerHelpers.cpp:2112 (Exec1Event) calls UpdatePose, which now takes moveVector/moveLength from PlayerTickOf(this)->tickFrom. tickFrom is written only in Exec0Default. In event mode, and for CPlayerHolder cutscene characters (where it stays 0), moveLength is the distance to a stale point. This drives the streak effect (trailKind 3/4, or 1/2 above the speed threshold), the shadow direction, and the moveLength copied to MissionPlayerState.
Fix: set tickFrom = lastPosition in Exec1Event before UpdatePose (Exec1Event still maintains lastPosition).

D2. Wall-ride and wall cameras swing about 3.7x slower — MED — verified by reading; rate derived, not measured
src/JSRF/Event/PlayerCamera.cpp, ChaseCamera (mode 4) and WallCamera (mode 5): `TurnAngle(angle, to, (int)(0x111*g_tickStep))` (also 0x555 and 0x222 in the vertical-grind branch) and `Approach(eyeDistanceXZ, dist, 0.462962955f*g_tickStep)` compute a lead from the already-smoothed position, which then closes only TickApproach(0.2) of it. Effective rate per frame is 0.0543*step at 240 against 0.2*step at 60, and about 7.3x slower at 480.
Fix: scale those lead steps by (0.2*g_tickStep/TickApproach(0.2)) instead of g_tickStep.

D3. Free-look and first-person truncation — LOW-MED — verified by reading
src/JSRF/Event/PlayerCamera.cpp: yaw `(int)(x*0x1C0*g_tickStep)` is x*112 at 240 and x*56 at 480; pitch `(int)(y*0x120*g_tickStep)` is y*72 and y*36. Small tilts truncate to 0 (yaw dead band |x| < 0.009 at 240, 0.018 at 480; pitch 0.014 and 0.028) and slow turns are quantised. In first person `(int)(rightStick*318.57*step)` also doubles as "stick held" (`fpPitchInput != 0`), so a truncated 0 triggers the spring-back.
Fix: carry the fractional remainder; test the stick, not the truncated value.

Every `(int)(0x.. * g_tickStep)` in the camera, value at 240 / 480 (exact):
| Constant | 240 Hz | 480 Hz | Verdict |
| 0x222 | 136 (136.5) | 68 (68.25) | fine |
| 0x111 | 68 (68.25) | 34 (34.1) | fine |
| 0x555 | 341 (341.25) | 170 (170.6) | fine |
| 0x80 | 32 | 16 | exact |
| 0x13E | 79 (79.5) | 39 (39.75) | fine |
| 0xB6 (fov/roll) | 45 (45.5, -1.1%) | 22 (22.75, -3.3%) | low |
None truncates to zero. In UpdatePose `(int)(0x71C*step)` is 455 / 227, fine.

D4. UpdatePose leftovers — LOW — verified by reading
src/JSRF/Player/PlayerPartPose.cpp:739 `blendWeight = STATE_AT(requested)->blendStep`, and `blendProgress = followBlendStep` in AnimateMovement/Lean: the first tick of a blend shows a whole frame's step. PlayerShare(|diff|,5) stalls below about 18 angle units at 240 and 36 at 480 (0.1-0.2 degrees), against 5 at 60.
Fix: multiply the initial values by g_playerStep; a float remainder in PlayerShare.

D5. Intro camera animation — LOW — verified by reading
src/JSRF/Event/PlayerCameraModes.cpp:654-734: ExecMode0 samples at floor(animationFrame) although AdvanceFrame is scaled, so the intro camera still moves in 60 Hz steps.
Fix: drop the floor when g_tickStep < 1.

D6. Boost fade advanced in the draw — LOW — undetermined
src/JSRF/Event/PlayerCameraModes.cpp:163 (DrawListDefault, phases 0x13/0x14) advances s_boostTime/s_boostAlpha. Correct at one draw per tick; if the host skips draws the fade runs slow. I did not determine whether DrawList still runs when a draw is skipped.

B1. Player states above 6 run at 60 Hz under a per-tick camera — MED-HIGH visibility — verified by reading
Tables at src/JSRF/Player/PlayerHelpers.cpp:3077. In all of these UpdatePose and movement run on tick60 only, while camera modes 3/4/5/9/13 approach every tick, so the player judders like a 60 Hz object.
| State | Name | Motion | Convert? |
| 7 | HANDPLANT | static pose, 60 Hz frame counter | animation only |
| 8 | (reset parent state) | one-shot | no |
| 9 | DMGLIGHT | MoveStep slide + deceleration | yes |
| 10 | DMGHEAVY | MoveAirborne, knocked through the air | yes |
| 11, 13, 15 | DROWN, pit respawn, PIT | position += respawnStep each frame | yes |
| 12, 14, 16 | CLIMB, wait, RESPAWN | animation only | animation only |
| 17 | DROP | MoveStep + deceleration, dropFade | yes |
| 18 | CRAWL | slow (0.2315/frame) | low priority |
| 19 | RISE | MoveStep at speed 0 | animation only |
| 20-22 | VICTORY, DEAD, LOSE | animation only | animation only |
| 23-25 | TALK, talk wait, talk turn | animation only | animation only |
| 26, 27 | UNKNOWN, EVENT | none / event mode | no |
Fix: MoveStep, MoveAirborne and ApplyDeceleration already use g_playerStep, so add 9, 10, 17 (then 11/13/15, 18, 19) to the converted set and gate their counters by g_playerFrame: dropFade (-0.0111), dropFrames, respawnTimer, and TurnAngle 0x38E in GroundCoast/GroundStop. Cheaper alternative for the static states: run UpdatePose per tick only.
Not a tick issue: g_movementStateFuncs1 has 27 entries, so state 27 indexes one past the end (zero padding in the original binary; the port's layout is unknown).

B2. Cloth and hair lag the body — HIGH visibility — verified by reading
src/JSRF/Player/PlayerPartPose.cpp:1274-1292: the loop `part < 10 && g_playerFrame` runs AddVector/StepNodes on 60 Hz frames only, and the nodes are world-space (Jet2Decomp/src/JSRF/Effect/ClothGrid_MAYBE.cpp:89 DrawModel, :154 StepNodes). Hair and cloth trail the body by up to three ticks of movement (about 0.9 unit at top skate speed, more when boosting) in a 60 Hz sawtooth.
Fix: on the other ticks translate node position/previous/anchor by (position - tickFrom); or step the cloth per tick with scaled gravity, velocityScale and anchorPull.

B3. Player effects and ribbons lag the player — MED-HIGH visibility — verified by reading
Jet2Decomp/src/JSRF/Player/PlayerEffects.cpp: CPlayerEffects::Exec1Default (grind sparks, boost flames, spray, dust), CWindEffect::Exec1Default and CPickupEffect::Exec0Default place emitters at attachPointsWorld at 60 Hz. CSkateRibbon::Exec1Default and CSkateRibbonAlt_MAYBE::Exec1Default (lines 725-800) push one head sample per 60 Hz frame, so the ribbon head trails the feet by up to three ticks.
Fix: convert the classes, moving emitters and rewriting sample 0 every tick, and shift/age samples and create/stop effects only on g_tick60. A smaller fix is to rewrite the head in DrawList from the current attach points.

B4. Pickups, manikin, tape-collect camera — LOW — verified by reading
Jet2Decomp/src/JSRF/Player/CPlayer.cpp (pickup spin 0.5 frame per frame, scale-in; CMysteryTapeCollectView::Exec0FreezeCam) and Jet2Decomp/src/JSRF/Player/CManikin.cpp (knock motion). World objects stepping at 60 Hz, nothing attached to the player.

B5. CRailSlider — LOW — verified by reading
Jet2Decomp/src/JSRF/Player/RailModel.cpp: DrawListFreezeCam calls `addModOrClamp(animation, &frame, 0.5f)` in the draw, so its animation runs 4x fast in freeze-cam at 240 Hz. Fix: gate by g_tick60. Otherwise a 60 Hz mover; its use of g_missionPlayer->playerSpeed is a per-frame speed and correct.

=== 3. THE EIGHT CHECKS ===
1. States above 6: table in B1.
2. Animation: all advances, blends, lean and weights scaled; counters gated; events fire once. Exceptions: D4 and cloth (B2). Blink is on the 60 Hz frame counter.
3. Camera: smoothing compounded; D2, D3, D5, D6 are the defects. Collision queries are re-added every tick. Player fields the camera reads at 60 Hz (lockonCamPos, graffitiCamPos, cameraRegionActive) are smoothed or levels. Split-screen statics are indexed by viewportIndex&3.
4. Input: edges per tick for converted code, merged for 60 Hz code. The 18-entry stick history shifts at 60 Hz with entry 0 refreshed per tick. Autoskate, cutscene, AI and replay step at 60 Hz (C3). previousStickAngle is one tick old rather than one frame old; harmless.
5. Exec0/1Default: no ungated per-tick counter found. The lock-on point and 3D loop-sound positions stay at 60 Hz (fine). g_playerStep stays at g_tickStep after Exec0Default returns; I found no harmful reader, not exhaustively checked.
6. Player-player offsets: C1 is the only magnitude read; the rest are sign-only or come from 60 Hz objects.
7. Sounds: no per-tick restarts found.
8. 480 Hz: nothing truncates to zero in the fixed constants; D2 (7.3x) and D3 dead bands double; rumble 8x.

Pattern to watch: a press bit (0xFF0000) read under `if (g_playerFrame)` inside a converted state sees only the tick60 tick's presses. The cases I checked are safe (UpdateTalkTrigger is handled explicitly, spray_MAYBE uses the held bit, useItem runs every tick); I did not sweep every converted state file.

Not read: TakePickups (PlayerMovement.cpp:203), FollowTagStamina, PlayerSkateFrame.cpp, the pit/drown state bodies in detail, and the Exec1Event variants in PlayerEffects.cpp beyond CWindEffect/CPickupEffect.
