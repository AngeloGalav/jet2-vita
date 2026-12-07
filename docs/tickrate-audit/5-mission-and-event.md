# Audit 5: Mission and Event (missions, cutscenes, fades, draw path)

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: JSRF/Mission + JSRF/Event (except PlayerCamera*). Read-only; nothing edited, built or run.
Paths: S = C:\Users\daniel\Desktop\Jet2PC\src\JSRF, J = C:\Users\daniel\Desktop\Jet2PC\Jet2Decomp\src\JSRF.

Headline: one real correctness bug (DrawSkip lasts one tick instead of one 60 Hz frame), one draw-driven state advance (CGizaProgress flicker), and the rest is visible 60 Hz stepping, worst in cutscenes. Mission logic, timers, race/lap, talk triggers and mode transitions are correct at every rate.

======== 1. CENSUS ========

Event/
- CActMan::IdleSub / ActionExec (S\Event\ActMan.cpp) — C — m_bSkipDraw is cleared every tick, so CMission's "hide this frame" only hides 1 tick in N (finding 1). Rest correct: m_dwAnimCount/m_dwAnimStep and mode flags on g_tick60 only.
- CActMan draw path: draw, drawSub, drawMany*, drawListSub, SortListSub, drawOne, coveredFor (S\Event\ActMan.cpp) — A — only rebuilds sort lists/m_bDrawChildren per draw (idempotent); the skip prompt runs on HostGameSeconds.
- CActBase recursiveExec* (S\Event\Action.cpp) — A — all gated by TickRateEnter/Leave.
- HostGlue (S\Event\HostGlue.cpp) — A — host helpers, no per-frame state.
- Event (J\Event\Event.cpp) — A — constructor only: setEventNextFrame(TRUE), spawns CEventCamera and CEventPlayer.
- CEventCamera (J\Event\CEventCamera.cpp) — B high — cutscene camera copied from CEventPlayer at 60 Hz (finding 3).
- CEventPlayer (J\Event\CEventPlayer.cpp) — B high — integer `frame++`; all actors, stand-in players, camera keys, subtitles and cues at 60 Hz (finding 3). No correctness coupling.
- CFadeManager / FadeManagerExec (J\Event\CFadeManager.cpp, FadeManagerExec.cpp) — B low — fade alpha `+= m_fSpeed` per 60 Hz frame (finding 6).
- CActSequence (J\Event\ActSequence.cpp) — A — top-level load/menu state machine; IncreasePlaytime once per 60 Hz frame (correct); all Exec0 variants alias Exec0Default as in the original.
- CSysCameraRegionManager::calledDuringExec (J\Event\CSysCameraRegionManager.cpp) — A — 60 Hz region test on the position the player hands over in its g_tick60 block; outputs are mode/position/duration, not deltas. How PlayerCamera consumes `duration` is the camera auditor's.
- SetActionDelete (J\Event\SetActionDelete.cpp) — A — delete flags only.

Mission/ (CMission.cpp classes)
- CMission (S\Mission\CMission.cpp:148; Exec0* 1425-1489) — A, apart from finding 1 — 60 Hz script state machine; every timer counts 60 Hz frames; touches players only through one-shot setters and reads of counts/states.
- CResourceManager (CMission.cpp) — A — not an action.
- CMissionManager (CMission.cpp:6020, Exec0Default 6073, DrawListDefault 6481) — A — step table for load/unload; draw is debug text. Step bodies skimmed, not read line by line.
- CCharacterSelect (CMission.cpp:6552) — A — load state machine.
- CharPreviewTexture / CharPreviewView (CMission.cpp:7032/7072, converted) — D check: OK — camera path advanced by g_tickStep (7121/7175), pose re-read each tick; no unscaled per-tick constant, counter or RNG found.
- CCharacterSelect_child (CMission.cpp:7317) — B low-med — full camera `AdvanceFrame(path,&cameraFrame,1.0f,1)` at 60 Hz (finding 5).
- CMissionChild1, Child1Child1, Child1Child2, CMissionChild2, Child2Child, CMissionChild3, Child3Child1, Child3Child2 (CMission.cpp:7403-7897) — B low-med — event-mode projectiles, spins and cameras at 60 Hz (finding 5). Child1Child2::DrawListEvent computes its camera in draw, idempotent.

Mission/ (other files)
- CMissionClock (J\Mission\MissionClock.cpp) — A — shows CMission::m_dwOnscreenTimerFrames/60.
- CCountdown (J\Mission\Countdown.cpp) — B low — timing right; sprite scale/alpha step at 60 Hz (finding 7).
- CLapMarkers, CRaceMarkers (J\Mission\CLapMarkers.cpp, CRaceMarkers.cpp) — A — HUD from racePathMember lap/section; draws pure.
- CSysRacePathManager (J\Mission\RacePathManager.cpp) — A — player hands a whole-frame segment (lastPosition to position) in its g_tick60 block (S\Player\PlayerHelpers.cpp:496-509).
- CTalkRegistry (J\Mission\TalkTriggers.cpp) — A — player registers only on g_playerFrame with pending presses (S\Player\PlayerMethodsTwo.cpp ~1361-1378); consumers are 60 Hz.
- TalkCharLive (J\Mission\TalkCharLive.cpp) — A — toggles marker point; one-shot CPlayerInput setters.
- CTalkEvent (J\Mission\CTalkEvent.cpp) — B med — PlaceCamera writes PlayerCamera fields from 60 Hz code (finding 4).
- MissionPlayerState / g_missionPlayer (J\Mission\MissionPlayerState.cpp) — A — 60 Hz snapshot; moveLength already converted to per-frame units (S\Player\PlayerPartPose.cpp:1218-1219); tagFrame += 0.5 per 60 Hz frame.
- CMissionObjectManager (J\Mission\MissionObjectManager.cpp) — A — snapshot and requests at 60 Hz; draw idempotent.
- CMissionWindow + MissionWindowParts + MissionWindowInterface (J\Mission\) — A — HUD container; the model queue is filled and drained inside the same draw.
- CMissionOverlay + MissionOverlayObjects (J\Mission\MissionOverlay.cpp) — A — pointCount cleared in 60 Hz Exec1; no AddPoint caller found in a draw (grep only).
- CProgress, loading screen (J\Mission\CProgressObject.cpp) — A — frame += 0.2 at 60 Hz, 15 s disc check on QueryPerformanceCounter as in the original.
- Progress, CWeightedProgress_MAYBE, CLayeredProgress_MAYBE, ProgressMeshDraw (J\Mission\) — A — model drawing; flipbook index from m_dwAnimStep_MAYBE (60 Hz counter, right speed). g_objectCount++ is a per-draw statistic.
- CGizaProgress_MAYBE (J\Mission\CGizaProgress_MAYBE.cpp) — C low (draw-driven) — DrawAt counts draws and re-rolls g_fRng every third draw (finding 2).
- CObjectiveTarget + CMemberDrawer + MakeObjectiveGroup (J\Mission\CObjectiveTarget.cpp, ObjectiveGroup.cpp) — B low — idle animation +0.5/frame at 60 Hz (finding 8). Pickup collision is correct: static sphere against the player's collider on the g_tick60 tick, same sampling as the original; only `results != NULL` is read, not offsets.
- CFlockState_MAYBE / CFlockChain_MAYBE (J\Mission\MissionMachine.cpp) — A — 60 Hz counters; PointOnCurve extrapolates from g_missionPlayer's 60 Hz position samples, so units are consistent.
- CMissionMap (J\Mission\MissionMap.cpp, Exec in J\Hud\SoulCounters.cpp) — A — route dot advances every 6 frames in Exec0Default; draws pure.
- CMissionGeometry (J\Mission\CMissionGeometry.cpp) — A — helpers. IsPlayerReachable reads boostTimer and prevMovement; UpdateTag reads tag stamina; the UpdatePointSprite/ReleasePoint calls made from draws are idempotent.

======== 2. B/C/D ENTRIES ========

1. DrawSkip lasts one tick, not one 60 Hz frame — C, med — verified end to end
 S\Event\ActMan.cpp:1024 runs `this->m_bSkipDraw = HostSkipDraw() ? TRUE : FALSE;` every tick before ActionExec (the original, J\Event\ActMan.cpp:913, reset once per frame). CActMan::DrawSkip() (ActMan.cpp:548) is called only from CMission::setManyPlayerStateFieldsToOne (S\Mission\CMission.cpp:5172-5181), on 60 Hz ticks while playerFieldsFrames > 0 (talk start/end, WaitForAction, setPauseOpts_1).
 At 240 Hz only the g_tick60 tick is hidden; the next 3 ticks draw the frame the game meant to hide, so the reposition or camera cut at talk/event boundaries flashes for about 12 ms.
 Fix: latch it. Clear the latch only when g_tick60, before ActionExec, and set `m_bSkipDraw = latch || HostSkipDraw()` every tick.

2. CGizaProgress_MAYBE::DrawAt advances state per draw — C (draw-driven), low — mechanism verified, where it shows is inferred
 J\Mission\CGizaProgress_MAYBE.cpp:91-97: `frame++` and, every third draw, `flicker = g_fRng.get()`. Draws now run every tick, so at 240 Hz the flicker changes 4x as often (80/s instead of 20/s) and takes 4x as many values from the shared g_fRng, which shifts the random sequence gameplay code sees compared with 60 Hz. It also keeps flickering while paused or behind the see-through settings menu (true in the original pause as well).
 Callers are outside my files (J\Actor\Ball.cpp:223, CAimingWalker.cpp, CBounceMachine.cpp; models created in FileManager, FileManagerEnemies, PlayerFileLoaders).
 Fix: step the counter only when the 60 Hz frame number has changed (compare m_dwAnimCount_MAYBE with a stored value).

3. Cutscenes run entirely at 60 Hz — B, high (visible only) — verified
 J\Event\CEventPlayer.cpp:131-190 Exec0Event does `frame++`; StepActors (2529), PlaceEventCamera (1718), StepPlayerActor (2325: PlacePlayerAt/SetPose on stand-in CPlayers in MOVESTATE_EVENT, a 60 Hz state, so consistent), subtitles, sound/effect cues and the 0.5/frame animation advances all sample the integer frame. CEventCamera::Exec0Event copies from/to/fov/angle, and DrawListEvent does LookAt.
 At 240 Hz the same image is shown 4 times: camera pans and every actor judder at 60 Hz in every cutscene. Timing, cues and skip are correct.
 Fix: convert CEventPlayer and CEventCamera. Keep a fractional frame (+= g_tickStep) for SampleActor and the camera key curves; keep cues, subtitles, RandomCountdown (CEventPlayer.cpp:892), the skip check and endEvent on g_tick60 with the integer frame. Note CEventCamera::Exec1Event calls Exec0Event, so the fade is stepped twice per frame (original); keep that on g_tick60.

4. Talk camera — B, med — writes verified, the Nop camera mode is inferred
 J\Mission\CTalkEvent.cpp: Exec1Default calls PlaceCamera (twice in state 4, frame += 1 each), which writes PlayerCamera's trackingCameraPos, pos, cameraPosition, saved*, fpCameraPos, target, cameraTarget, roll and fov from 60 Hz code. Only for scripted talks with mode >= 0 (S\Mission\CMission.cpp:1703-1736); player-initiated talk uses mode -1 and has no camera.
 The talk camera animation steps at 60 Hz. No fight with PlayerCamera, on the reading that the CAMMODE_TALK entries in S\Event\PlayerCameraModes.cpp ~1241-1295 are Nop; the camera auditor should confirm.
 Fix: convert CTalkEvent's camera part (frame += g_tickStep in PlaceCamera; keep the waits and the g_fRng roll at CTalkEvent.cpp:407 on g_tick60), or have PlayerCamera interpolate between two 60 Hz talk poses.

5. Character select and mission-child cameras/effects — B, low-med — verified
 S\Mission\CMission.cpp:7333 (CCharacterSelect_child, AdvanceFrame 1.0 per frame) and 7403-7897 (CMissionChild*: position += direction, spin += 0xE38, height += speed, t += 1, camera AdvanceFrame 1.0), all at 60 Hz. Short sequences, but they are full-screen cameras.
 Fix: convert the classes and scale these increments by g_tickStep; keep their end and transition tests on g_tick60.

6. CFadeManager — B, low — verified
 J\Event\CFadeManager.cpp / FadeManagerExec.cpp: only Exec0Default, `*start += m_fSpeed` per 60 Hz frame. A full-screen fade in 60 steps/s is barely visible.
 Fix (optional): convert and scale m_fSpeed by g_tickStep.

7. CCountdown — B, low — verified
 J\Mission\Countdown.cpp: counter++ with alpha/size per 60 Hz frame; the global 0x1B4 pause block clears at counter == 240. Timing correct at every rate.
 Fix (optional): interpolate scale/alpha with a fractional counter, keeping the integer counter for logic.

8. CObjectiveTarget idle animation — B, low — verified
 J\Mission\ObjectiveGroup.cpp:25 `addModOrClamp(animation,&frame,0.5f,0)` at 60 Hz. A world object animating at 60 Hz next to a 240 Hz player.
 Fix (optional): convert and use 0.5*g_tickStep, with the collider query and state changes kept on g_tick60.

======== 3. EXTRA QUESTIONS ========

Q1. Mission logic sampling the player
- Objectives (CMission.cpp:3007-3110): compare player counters (jumpCount, cans, framesGrinded, wallrideCount, trick counts, maxAirSpeed and so on) at 60 Hz. The comparisons are right if the player increments them once per 60 Hz frame. framesGrinded is set from grindLongest (S\Player\PlayerGrindView.cpp:290); I did not confirm that the grind counter feeding it is g_playerFrame-gated, nor that distanceTravelledWhileLockedOn accumulates per-tick moves correctly. The player auditor should confirm both. maxAirSpeed is a max of speedForwards, a per-frame unit, so it is fine.
- Race/lap markers and checkpoints: correct. The segment handed to RacePathManager spans the whole 60 Hz frame; CheckLapsComplete and ranking (CMission.cpp ~3655-3790) sample lap/section/distance for the player and the rivals on the same 60 Hz tick. Verified.
- Rival fairness: rivals are CPlayers too (converted, same integration), and ranking is sampled on the same tick for all, so no ordering bias from the mission side. Whether AI-driven CPlayers produce the same speeds at 240 Hz as at 60 is the player auditor's.
- Countdown and mission clock: count 60 Hz frames only (CMD_SET/DECREASE/INCREASEONSCREENTIMER at CMission.cpp:8833-8850; CMD_WAIT pendingWaitFrames = sec*60 at 8855, decremented at 9724; CCountdown counter). Correct at every rate. On a mid-play rate change s_tick resets, so the next tick starts a 60 Hz frame: one frame is cut short once (under 1/60 s), with no drift.
- Talk triggers/events: correct (flags registered on g_playerFrame, consumed at 60 Hz, presses accumulated). Verified.
- Tag/graffiti completion: UpdateTag and DrawTagProgress only read tag stamina/frontTagState; spraying itself is in the player and tag manager (not mine). Fine on the mission side.
- Death/respawn/game over: gameOverIfDeadOrLost reads movementState 0x15/0x16 at 60 Hz; respawn and victory dance go through spawn records and one-shot CPlayerInput setters (setAutoskate, setWillPlayVictoryDance, TurnTowards, ResetState). No per-frame deltas. Fine.
- MissionPlayerState: correct, see census.

Q2. Cutscenes and mode transitions
- Visibly stepped: every event actor, the stand-in players, the event camera, fades, subtitles, the CMissionChild* effects/cameras, the talk camera, the countdown (findings 3-7).
- Transitions: the Event/CoveredPause/FreezeCam/UncoveredPause flags are applied from the *NextFrame requests on g_tick60 only, and every caller I saw is 60 Hz code (CMission, CProgress, CEventPlayer, Event ctor), so all ticks of a 60 Hz frame share one mode. No converted class runs unscaled in another mode: CPlayer::Exec0Event is Exec0Default and Exec1Event is gated by PlayerTickBegin (S\Player\PlayerHelpers.cpp:2112); CPlayer has no FreezeCam/Pause exec variants; CPlayerInput::Exec0Event is Exec0Default; PlayerCamera has only Default execs. The only transition bug is DrawSkip (finding 1).

Q3. Writes to player/camera from 60 Hz code; frame-counter users
- Camera: CTalkEvent::PlaceCamera (finding 4); CEventCamera owns its own camera, not PlayerCamera.
- Player: CEventPlayer::StepPlayerActor (PlacePlayerAt/SetPose on MOVESTATE_EVENT stand-ins, consistent); CMission through CPlayerInput setters and `player->m_dwSomeOnscreenTimerTimestamp_MAYBE = m_dwOnscreenTimerFrames`; TalkCharLive TurnTowards. All happen on the g_tick60 tick, before or after the player's own exec in the usual action order, and none are deltas, so nothing is applied N times.
- m_dwAnimStep_MAYBE: only the texture flipbook index in Progress*/CGizaProgress/CWeightedProgress/ProgressMeshDraw (60 Hz counter, correct). m_dwAnimCount_MAYBE, m_dwFrameCount_MAYBE and frameCounter are not used in Mission/Event, other than ActMan's own increment on g_tick60 and the WAITVBLANK busy-wait.

Q4. ActMan draw path and the settings freeze
- Nothing in draw/drawSub/drawMany/drawListSub/SortListSub/drawOne advances state per draw beyond the per-draw sort lists. m_bRunSomeExtraDrawListCode is reset on g_tick60 only (fine).
- Per-draw state in my files: CGizaProgress_MAYBE::DrawAt (finding 2). Everything else I checked draws pure or idempotent.
- Settings freeze: coveredFor() (ActMan.cpp:268-272) with PauseSettingsSeeThrough draws the non-pause actions with DrawListDefault while exec runs the CoveredPause variants. Nothing in Mission/Event animates through this path except the CGizaProgress flicker. Side note, not tick related: drawManyEvent/CoveredPause and the other non-Default variants lack the HostDrawScope that Default has (widescreen HUD only).
- The one tick-related bug in this file is m_bSkipDraw (finding 1).

======== NOT DETERMINED ========
- That the CAMMODE_TALK camera functions are Nop (finding 4 assumes it).
- Whether the player-side grind counter and distanceTravelledWhileLockedOn are per-60-Hz-frame / correctly scaled (Q1 objectives).
- Whether CharPreview* shows 60 Hz stepping when the previewed character is in a 60 Hz-only state.
- CMissionManager's step bodies (CMission.cpp:6100-6470) and CMission's ranking/UpdateProfKCommentary bodies were skimmed, not read line by line; nothing visible or player-coupled was seen.
- CMissionOverlay::AddPoint callers were checked by grep only.
