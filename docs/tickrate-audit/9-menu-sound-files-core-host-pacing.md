# Audit 9: Menu, Sound, Files, Core, host pacing

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: Menu, Sound, Files, Core, Jet2.cpp/Musashi.cpp, host pacing/input/sound (read-only, nothing run)

Headline: 3 real defects (rumble 4x short; `drawn` flags break when draws are skipped; CVersusModeSelect animates in DrawList), 1 visible lag (CDemoCamera), the rest is 60 Hz stepping in menus. The title "presses don't land at 240" cause was NOT found by reading.

## 1. Census

Top level / Core
- main (Jet2Decomp/src/JSRF/Jet2.cpp) — A — only creates CActMan.
- CMusashi::ReadControllers (Jet2Decomp/src/JSRF/Musashi.cpp) — C — runs every tick and steps the rumble each call (item C1).
- TickRate.cpp/.hpp (src/JSRF/Core) — A, two low notes (D1, D2).
- CAnimationSet (Core/CAnimationSet.cpp) — B low — four world models at a fixed point animate +0.5 frame per 60 Hz frame.
- CChaseWalker_MAYBE animation states (Core/AnimationMachine.cpp; class is in Actor/) — B — a follower's animation and blend from distance to its owner step at 60 Hz (item B3).
- KeyframeAnimation.cpp (addModOrClamp, AdvanceFrame, Sample*/Pose*) — A — no baked step, the caller passes it.
- GameHelpers.cpp (TurnAngle, Approach, AngleDiff, xyToAngle) — A — same, caller passes the step.
- FRNG / g_fRng / SeedRandom (Core/FRNG.cpp) — A — see answer 5.
- CTextureSlots, CBatchBuffer — A — resources only.
- DrawDistance.hpp — A — constants.

Sound
- CTrtSoundXbox (TrtSoundXbox.cpp, SoundBankPlay.cpp, SoundPosition3D.cpp) — A — listener, reverb, fades once per 60 Hz frame; no velocity is ever set.
- CTrtADXStreamManagerXbox (src/JSRF/Sound) — A — fades and stream states per 60 Hz frame; decoding is on real-time threads.
- CSoundSources — A — nearest-source volume from camera distance at 60 Hz, inaudible.
- CVoiceQueue — A — one-shot.
- CSoundTrail (CSoundTrail.cpp, SoundTrailExec.cpp) — C low, inferred (item C4).

Files
- FileManager::Exec0Default, CFileLoader, CCacheBuilder, CResourceManager, CXboxSaveManager, SaveData, all loaders/readers — A — one step per 60 Hz frame as on Xbox; timeouts use QueryPerformanceCounter.
- CMessageBox (Files/MotionFile.cpp) — A — input read in Exec.
- DemoInitializer — A — frame counters at 60 Hz.
- CDemoCamera (Files/DemoInitializer.cpp) — B — item B1.
- CUncoveredPauseMenu::Exec0UncoveredPause (same file) — B low — menu fade at 60 Hz.
- CFlagListAllocated — B low and C low (item C4).

Menu (all not converted; logic and input in Exec on 60 Hz frames; every DrawList in these directories checked for state changes, none advance anything except CVersusModeSelect)
- CTitleScreen — B low — logo animation +1 frame and "press start" pulse ±1/60 step at 60 Hz.
- CTitleScreenHost, CFullScreenView, CVersusCamera, CVersusTagCamera — A — fixed cameras that draw children.
- Opening (logos), CEndingPictures, CEndingPicturesParent, CEntryPictures, CClearScreen, CClearSprites, CBestScoreRow, CCharacterIcon, CPinPanel, CMissionMenu, MissionMenuLabel, CScreenBars, CMarquee — B low — 2D overlays that fade, slide or scroll at 60 Hz; none is pinned to the world or the player.
- CPauseScreen, CPausePage, CPauseMap (PauseMap.cpp, src PauseMapItems.cpp), CCharacterPortraits, CPauseWindow, CUncoveredPauseMenu, CRoboyMenuFull (+Pause), CMainPage, COptionsPage, CStageListPage, CTutorialPage, CGarageMusicPage, CSaveSettingsPage_MAYBE, CSaveMenu, CSaveFileMenu, CSaveSlots, CSaveConfirmMenu, CChoiceBox, CVersusMenu, CVersusTagSelect, CCharacterGrid, CSprite, CGridCursor, CGridLabel, CCharacterSelectOverlay — B low — cursor flash and pulses at 60 Hz; nothing else moves at the tick rate beside them except the converted character preview.
- PauseSettings.cpp (src) — A — see answer 6.
- CVersusModeSelect — C — item C3.
- CopSpawnView — B low/med — item B2.
- CPlaceList / CPlace — A — proximity triggers and 60-frame counters from player position, logic only.

Host
- device.cpp pacing — see answer 1; one C item (C2).
- input.cpp, pads.h — A — stateless.
- inputlog.cpp — C low (item C5).
- sound.cpp — A — real-time mixer thread, nothing per call.
- threads.cpp, video.h — A.

## 2. B/C/D items

C1. Rumble runs 4x fast at 240 Hz (8x at 480). Severity med-high. Verified end to end.
- Path: IdleSub -> readInput (Jet2Decomp/src/JSRF/Input/PadHost.cpp:43) -> CMusashi::ReadControllers (Jet2Decomp/src/JSRF/Musashi.cpp:156) -> g_rumble.Update -> CRumble::Advance (Jet2Decomp/src/JSRF/Input/Rumble.cpp:60) does `time += 1.0f` per call.
- readInput is called every tick, so the 0x3C and 0x1E frame patterns last 0.25 s and 0.125 s instead of 1 s and 0.5 s.
- Fix: `time += g_tickStep` in Advance (GetSpeeds already interpolates on a float), or call g_rumble.Update only when g_tick60.

C2. Flags set in DrawList and cleared in Exec fail when HostSkipDraw drops every tick of a 60 Hz frame. Severity med, only below 60 drawn fps, and it affects 60 Hz Modern too. Verified for pickups and CKnockableObject; the others share the pattern.
- src/JSRF/Event/ActMan.cpp:980 skips drawSub when m_bSkipDraw is set. host/device.cpp:842 allows `logic/30 - 1` skips in a row: 1 at 60, 3 at 120, 7 at 240, 15 at 480. That can cover a whole 60 Hz frame.
- Readers: Jet2Decomp/src/JSRF/Player/CPlayer.cpp:155-265 ("registers the collider of every visible pickup that was drawn last frame"), Actor/CKnockableObject.cpp:144/308, Actor/CBouncingStageObjects.cpp:165/411, Actor/CSwingDoors_MAYBE.cpp:151/227, Effect/CClothStageObject.cpp:154/175, Effect/CStageHitEffect.cpp:176/211, CFlagListAllocated `drawn`.
- Effect: on such frames these objects believe they are off screen and register no collider (pickup not collectable, barrel not knockable). The Xbox draws every frame.
- Fix: when no tick of a 60 Hz frame was drawn, run the draw traversal once with GPU submission off; or never skip the g_tick60 tick's draw.
- Same root, low: PlayerCamera::DrawListDefault (src/JSRF/Event/PlayerCameraModes.cpp:~176) advances boostFrame and s_boostTime in DrawList, so the boost fade runs slow in game time when ticks are undrawn.

C3. CVersusModeSelect advances state in DrawList, so it runs N times fast. Severity low-med (VS menu only). Verified.
- Jet2Decomp/src/JSRF/Menu/VersusModeSelect.cpp:325 `frame += 0.5f` (DrawMotionSprite) and :756/:762 `fadeAlpha -/+= 8` (DrawStagePicture).
- Both are called from CVersusModeSelect::DrawListDefault (Jet2Decomp/src/JSRF/Input/VersusModeSelectInput.cpp:321, :325).
- At 240 Hz the corner animation and the stage-picture cross-fade run 4x fast, and depend on frame rate when draws are skipped.
- Fix: move both steps to Exec0Default, or gate them with g_tick60 in the draw.

C4. 60 Hz colliders against the per-tick player (siblings of the general rule in the brief). Severity low. Inferred; I did not read the player's consumer.
- CFlagListAllocated (Jet2Decomp/src/JSRF/Files/CFlagListAllocated.cpp:89) and CSoundTrail (Sound/SoundTrailExec.cpp, 16 sphere queries, mask2 0x400) add collider queries on g_tick60 only.
- The player's query pairs with them on 1 tick in N. Pair tests are static overlap (SpheresTouch), not swept, so the pickup radius is as on Xbox.
- TakeFlag is idempotent (`nextFlag == flagIndex`). The risk is player code that treats "no contact this tick" as leaving, or results that stay stale over ticks 2..N.

C5. Input log across a live rate change. Severity low (dev tool). Inferred.
- ApplyTickRate rescales s_ticks (host/device.cpp:757), but inputlog.cpp keeps s_segmentStart and lastWhere in old tick units, so `tick - s_segmentStart` jumps or underflows until the next flow change.
- A replay hits the same arithmetic at the same tick, so it probably stays self-consistent, but the logged rel values are garbage in that segment.

B1. CDemoCamera (Jet2Decomp/src/JSRF/Files/DemoInitializer.cpp:238-409). Severity med (attract demo behind the title, and the ending). Verified.
- It places the eye and target from player position and angleY (flags 1, 4, 0xF0) once per 60 Hz frame, with `keyTime += 0.5f` and `entryFrame++`; the players move every tick.
- At 240 Hz the followed player judders against the camera with a 60 Hz beat.
- Fix: register with TickRateConvert; `keyTime += 0.5f * g_tickStep`; gate `entryFrame++` and the entry switch by g_tick60.

B2. CopSpawnView (Jet2Decomp/src/JSRF/Menu/CopSpawnView.cpp, Exec1FreezeCam). Severity low/med. Verified.
- Full-screen camera ease (progress += 1/90, PlaceCamera) at 60 Hz. The scene is frozen, so it is a 60 fps pan, not relative judder. CGraffitiSoulSpawnView and the other folded camera views share this code.
- Fix: convert; scale progressStep by g_tickStep; gate framesLeft by g_tick60.

B3. CChaseWalker_MAYBE animation (Jet2Decomp/src/JSRF/Core/AnimationMachine.cpp:41-130). Severity low/med, inferred (class lives in Actor/).
- Frames advance 0.5 per 60 Hz frame; AnimationState1 blends by DistanceXZ to its owner; PoseModel smooths by 0.25 per frame. If the class is converted later, that 0.25 needs TickApproach.

B low, no fix needed unless menus go to the tick rate: CAnimationSet, CFlagListAllocated flag animation, CMarquee scroll, CScreenBars, title logo/pulse, all menu flashes.

D1. Presses leak across a state change (src/JSRF/Core/TickRate.cpp:53-58, :88; src/JSRF/Event/ActMan.cpp:1002-1010). Severity low. Verified by reading.
- setStartButtonStatesToZero clears the armed flags on the g_tick60 tick, but s_pressed/s_released still hold edges from ticks 2..N of the previous frame, so they are delivered into the new state. The Xbox swallows a press landing between the request and the next frame.
- This gives more presses, not fewer. Fix: clear s_pressed/s_released wherever IdleSub zeroes the start states.

D2. TickRateLeave restores g_activeControllerInput_MAYBE with the current g_activeController_MAYBE (TickRate.cpp:84), which the action may have changed inside Exec (CTitleScreen::RunTitleMenu does). Severity negligible; multi-pad only.

## 3. Extra questions

1. Host pacing (host/device.cpp)
- Timing: Present (line 878) waits until `s_next` with a high-resolution waitable timer to within 1 ms, then spins (WaitUntil, line 501), presents, and adds `1/(59.94*rate/60)`. One present per tick, evenly spaced when the machine keeps up. Display vsync is a separate option.
- Falling behind: HostSkipDraw (line 831) runs a tick without drawing when `now > s_next + period`, up to `logic/30 - 1` in a row, so at least 30 fps are drawn. Skipped ticks do not wait, so catch-up is a burst of back-to-back logic ticks. More than 0.1 s behind resets `next = now` (line 882) and the game clock slips.
- Evenness: tick 1 of each 60 Hz frame runs every action plus the full collision reset; ticks 2..N run only converted ones. If tick 1 overruns its period, its present is late and the next is early or skipped: a 60 Hz beat in frame pacing, or a 1-3-4 pattern of shown ticks. Vsync on a display slower than the tick rate gives the same irregular skip pattern. There is no interpolation.
- Loading: CProgress sets eDRAWMODE_NO (value 2) for 4 of 5 frames (Jet2Decomp/src/JSRF/Mission/CProgressObject.cpp:68). Those ticks do not present, so they are unpaced, as on Xbox, and HostGameSeconds runs about 5x real time while the loading mark shows. This is the same at every rate, but absolute JSRF_INPUT times after a load depend on disk time; "pN" times do not.
- Live rate change and phase: aligned. Verified.
  - The host counts s_ticks only in HostSkipDraw, once per IdleSub; the only Present caller is swapDefault in IdleSub, so the `if (!s_ticked)` path never fires in the port. The game counts s_tick once per TickRateBegin.
  - ApplyTickRate fires when `s_ticks % per == 0` after the increment, i.e. inside the last tick of a 60 Hz frame, after TickRateBegin and before ActionExec. That tick still runs at the old g_tickStep.
  - The next TickRateBegin sees the new rate, resets s_tick and gives g_tick60. s_ticks is rescaled to a multiple of the new per, so both phases match and HostGameSeconds is continuous.
- Things that assume 60 a second:
  - VBlankThread and D3DDevice_BlockUntilVerticalBlank are real-time 59.94 Hz, independent of ticks. The only game user of getVblankCount is the WAITVBLANK branch of IdleSub, which nothing sets (CProgress sets NO).
  - Under JSRF_FAST the vblank count goes up once per Present, i.e. per tick: Nx. Tests only.
  - HostGameSeconds, JSRF_INPUT, JSRF_RECORD, JSRF_PADREC/PADPLAY, JSRF_EXIT, JSRF_SHOT, HostSkipEvent's 1 s hold and Trace all use `s_ticks/logic` or `per` and are rate-correct.
  - s_swapCount (JSRF_DUMP, HostFrameNumber) counts drawn ticks, so it is rate- and skip-dependent.
  - Rumble: wrong, C1. Input log: C5. No movie playback in the host.

2. Host input
- The pad is polled once per tick: readInput -> PollDevices -> CGamepad::PollState -> HostInputGetState. XInputSetState is sent on change at that poll.
- No ramps or time filters: keyboard gives full deflection (host/input.cpp:95), pads.h has none, and the dead zones in CGamepad and readInput are stateless.
- CInputManager's framesSinceEnum counts polls (harmless).
- Rumble pattern time is per poll: C1.

3. Sound
- The listener is set from the camera once per 60 Hz frame (TrtSoundXbox.cpp:195, :403). No velocity is set anywhere, so listener velocity stays zero and there is no doppler from position deltas. The lag of up to N-1 ticks is inaudible.
- Bank fades (FadeVolumes) and music fades (StepMusicFades, 1/60 or 1/frames) step in Exec0Default on 60 Hz frames: correct.
- ADX is serviced by CRI's own threads on D3DDevice_BlockUntilVerticalBlank (Jet2Decomp/src/CRI/adx_mwin.c:114), real time. The host mixer is its own thread.
- Music and voice against cutscenes behave as on Xbox, because the 60 Hz frames keep real time unless the clock slips.
- menuOpen is set by menus and cleared by the sound manager, both at 60 Hz: consistent.
- Sounds started per tick are in PlayerSounds.cpp, not audited here.

4. Menus
- Visible stepping: every item marked B low above. Nothing but CVersusModeSelect (C3) advances in DrawList.
- Hold/repeat timers all run in 60 Hz Exec: title directionFrames, PauseSettings s_heldFor (its comment says "ticks" but every caller is a 60 Hz action), CGridCursor, CChoiceBox, CSaveMenu, CUncoveredPauseMenu and the rest.
- Every pressedButtonMask reader in Menu/Files is reached from an Exec. I checked the callers of every helper.
- Title presses at 240 Hz: cause not determined.
  - By reading, the path is sound: readInput per tick -> TickRateInputRead ORs the edges -> TickRateEnter swaps the accumulated masks in for each 60 Hz action in all ten recursiveExec variants -> TickRateInputFrameEnd clears. An edge on any tick is delivered exactly once.
  - Scripted() holds by game-clock time; the title also reads heldButtonMask and stick levels, and a 0.1 s hold covers 6 frames.
  - Ruled out: per-poll filtering in MUSASHI, an extra readInput, input read in DrawList, host/game phase drift.
  - The only rate-dependent thing I found near the title is the note in host/device.cpp:833: HostSkipToMission used to miss the logos tick at 240 Hz and the test went into the intros. If that was the symptom, it is already fixed.
  - Next step: one `--logic 240` title run with JSRF_RECORD to see which state the presses arrive in.

5. Core helpers and RNG
- addModOrClamp, AdvanceFrame, TurnAngle and Approach have no baked steps; scaling is the caller's job. The only baked constants in my files are in 60 Hz-only callers: CAnimationSet 0.5, CChaseWalker 0.5 and 0.25, CFlagListAllocated 0.5, CDemoCamera 0.5.
- g_fRng and SeedRandom are seeded once in the CActMan constructor. No 60 Hz class in my files draws per tick. CSoundTrail draws from g_missionPlayer->random and setMusic's random pool draws from g_fRng, both at 60 Hz. The music shuffle has its own generator. SaveData's Random() is used at save time only.
- Any per-tick draw by the player shifts the sequence against a 60 Hz run. That matters only for determinism: replays, and trace comparison between rates.

6. Live rate switch (src/JSRF/Menu/PauseSettings.cpp, host/window.cpp:368)
- The change is only requested from a 60 Hz Exec (pause screen, title, garage) and applied at a 60 Hz frame boundary, with the player not running (covered pause or title).
- PlayerTickState: `pending` is consumed at boundaries, `skated` is a per-tick countdown, `skateSteps` is in 60 Hz frames. Nothing needs rescaling.
- s_boostTime and FreeLook.idle are in 60 Hz frames. g_tickStep is refreshed in TickRateBegin.
- Step() in HostGraphicsChange uses the current rate, not the pending one. Two changes inside one 60 Hz frame cannot happen, since the input is read at 60 Hz.
- Not consistent: the input-log tick bases (C5).
- Unrelated low risk: PlayerTickOf (src/JSRF/Player/PlayerTick.cpp:38) keys its 16 slots by CPlayer pointer and never frees them, so a new player allocated at an old address inherits stale pending/skated/tickFrom. Inferred.
