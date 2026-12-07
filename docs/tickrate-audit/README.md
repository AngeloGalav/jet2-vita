# Tick-rate audit, 2026-12-07

Why: barrels are not knocked properly above 60 Hz. The audit covers every action class in the game (Jet2Decomp/src/JSRF with
the port's files in src/JSRF laid over it) and the host's pacing, input and sound timing. Nine read-only passes; nothing
was built or run, so every finding is read from the code. The nine reports are kept word for word beside this file:

| File | Area |
|---|---|
| 1-actor-first-half.md | enemies, balls, bouncing and knockable objects, flock |
| 2-actor-second-half.md | path enemies, projectiles, traffic, doors, walkers, portals, teleporters |
| 3-stage.md | stage objects, the collision manager, regions, tags |
| 4-effect.md | particles, ribbons, sparks, shards, cloth, shadows, and the player's effects |
| 5-mission-and-event.md | missions, cutscenes, fades, the draw path of ActMan |
| 6-player-every-tick-states.md | the movement states 0..6 that already run every tick, function by function |
| 7-player-rest-camera-input.md | the player's other states, pose, camera, input, player sounds |
| 8-graffiti-and-hud.md | graffiti, spraying, HUD |
| 9-menu-sound-files-core-host-pacing.md | menus, sound, files, core helpers, host pacing and the live rate switch |

Each report has a census (one line per class: A fine, B visible 60 Hz stepping, C wrong behaviour across the two
cadences, D converted but incomplete) and then entries with file:line, severity, fix and confidence.

## How the game runs above 60 Hz today

- g_tickRate ticks a second (60, 120, 240, 480); g_tickStep = 60 / rate; g_tick60 on the first tick of each 60th.
- On a g_tick60 tick every action runs. On the others only CPlayer (movement states 0..6), PlayerCamera, CPlayerInput,
  CharPreviewTexture and CharPreviewView run. About 250 classes are on the 60 Hz frame.
- Every tick is drawn (DrawList of every action).
- Collision manager: full reset and re-registration on g_tick60 ticks; on the others only the queries are cleared, so
  the collider-pair lists hold the players alone, and RunQueries / QueryObjects / TestQueryPairs still run.

## Checked by hand after the reports

- Barrels: confirmed. setupSphereCollider (CSysColiManager.cpp:1560) makes a part's offset the move since the last
  setup; the player sets up every tick; StageHitFromContacts (StageObjectHelpers.cpp:55) wants |offset| > 0.5. The
  barrel's masks (mask1 0x800, mask2 3) against the player's (mask1 1, mask2 0x17F3) mean only the barrel gets a result.
- Stand-on wipe: confirmed. AddPoint under g_playerFrame (src/JSRF/Player/PlayerMovement.cpp:484), read in the next
  frame's Exec0 (CMotionStageObjects.cpp:517), zeroed by QueryObjects on every tick between (CSysColiManager.cpp:2870).
- Report 8's F8 ("pickups never register above 60 Hz") is WRONG: SetupSphereQuery runs in the state's Exec0 function
  (g_movementStateFuncs1) and TakePickups in its Exec1 function (g_movementStateFuncs2) of the same tick, with the pair
  test between them. Pickups are seen on every g_tick60 tick.

## Every finding, by kind

### 1. Wrong gameplay above 60 Hz (factor N = rate / 60: 4 at 240, 8 at 480)

1. Player's collider offset is one tick's move, read as a frame's (src PlayerMethodsTwo.cpp:1016, :1428). Readers:
   - CKnockableObject.cpp:284, :309 (barrels, threshold 0.5) and CMotionStageObject.cpp:334 (0.4): N times harder to
     knock, 1/N launch speed.
   - CBouncingStageObjects.cpp:333-349, :412-433: launch speed and height 1/N.
   - src FallingStageObjectsExec.cpp:342-358, :375-389: 1/N.
   - CStageHitObject.cpp:661-672: 1/N; :709-713: 1/N squared.
   - CStageParentObject.cpp:346-365: pieces thrown 1/N as fast.
   - SparksUpdate.cpp:349-391, :452-505 and ShardsUpdate.cpp:258-303 (shards need > 0.1): 1/N or never launched.
   - CSwingDoors_MAYBE.cpp:231 (> 0.1 opens), :252 (> 0.01).
   - CStageHitEffect.cpp:215, :248; CMotionStageObjects.cpp:708, :735, :926; CAnimatedStageObject.cpp:245;
     CStageParentObject.cpp:348 (thresholds 0.01, low).
   - ReflectContact (CMissionGeometry.cpp:94-107) with weights 0.1 / 1.0 mixes the enemy's frame move with the
     player's tick move: CFlockMember.cpp:326, CHiddenBird_MAYBE.cpp:~264, CHiddenHoverMember_MAYBE.cpp:202,
     CPathEnemy.cpp:929 (knock direction skewed; speed is right).
   - Player against player: src PlayerMethodsTwo.cpp:3041/3097 `*speed = vNorm(otherOffset)` against 1.3888888 and
     0.6944444 in src PlayerLandState.cpp:1075-1160: every ram is soft, no knockdowns or ball steals by ramming.
2. Stand-on points and rail hits zeroed every tick (CSysColiManager.cpp:2870-2880). Readers of pointCnt:
   CMotionStageObjects.cpp:517, :593, :656, :807; CThrowingWalker.cpp:351; CStageCarObject.cpp:170 (dead). Nothing
   reads hitCnt.
3. Rumble: CRumble::Advance `time += 1.0f` per pad read (jet2 Input/Rumble.cpp:59, via Musashi.cpp:148/156): N times
   fast and short.
4. m_bSkipDraw cleared every tick (src ActMan.cpp:1024): CMission's hidden frame (CMission.cpp:5172-5181) hides one
   tick; the cut flashes.
5. State advanced inside draw code (runs once per drawn tick):
   - Graffiti editor: GraffitiListModels.cpp:42, :65/:70, :374, :390; GraffitiMenu.cpp:411;
     GraffitiMenuTypes.cpp:1158-1170, :1517; GraffitiTagEdit.cpp:732/737; GraffitiMenuEditor.cpp:474-475;
     ColourPicker.cpp:267.
   - VersusModeSelect.cpp:325, :756/:762.
   - CParticleSystem.cpp:2377-2380 (startDelay).
   - CGizaProgress_MAYBE.cpp:91-97 (flicker; also takes N times as many numbers from g_fRng).
   - Freeze-cam animations: CRibbon.cpp:161, CPlacedEffect.cpp:91, CPlacedModel.cpp:122, CPathEnemy.cpp:284,
     HoverMember_MAYBE.cpp:304, RailModel.cpp:77.
   - CStageCarObject.cpp:233-244 (tag fade; hasTag never set here).
   - src PlayerCameraModes.cpp:163-176 (boost fade: right at one draw per tick, slow when draws are skipped).
6. Camera, converted but wrong: ChaseCamera (mode 4) and WallCamera (mode 5) scale a lead step and then compound an
   approach on top: about 3.7 times slower at 240, 7.3 at 480 (src PlayerCamera.cpp, the 0x111 / 0x555 / 0x222 and
   0.462962955 steps).
7. Jump: SetJumpCurve (src AirborneState.cpp:81) leaves someSpeed set; MoveAirborne (PlayerMovement.cpp:529) applies it
   on the ticks before the next g_tick60: 0 to (N-1)/N of 1.29 units extra, press to press.
8. Player push-out: stagePush set every tick unscaled (src PlayerMethodsTwo.cpp:3063-3065): overlapping players
   separate about N times harder.
9. Switches between every-tick states and 60 Hz states (src PlayerHelpers.cpp:394, :557, :609-616): into a state above
   6 the rest of that 60th does not move; out of one, up to (2N-1)/N frames of movement in one frame.
10. Integer steps truncated per tick: src PlayerSkate.cpp:74 (triangleTurn: under N units a frame is lost), :496 and
    PlayerHalfpipe.cpp:133, AirborneState.cpp:448/:466/:469 (air steering 3.3% slow), PlayerSkate.cpp:470/:550;
    free look `(int)(x*0x1C0*step)` and pitch (dead band, doubles at 480), first person `fpPitchInput != 0` used as
    "stick held"; fov / roll 0xB6 (1.1% and 3.3% slow); PlayerShare stalls below 18 (36) angle units.
11. Exec1Event (src PlayerHelpers.cpp:2112): UpdatePose reads tickFrom, which only Exec0Default writes: wrong streak,
    shadow direction and moveLength for cutscene characters.
12. Fall: the rise-to-fall switch costs a tick instead of a frame and gravity is integrated per tick
    (AirborneState.cpp:330-335, PlayerHalfpipe.cpp:351): 0.5 unit short on a 20 unit fall. Low.
13. UpdatePose: first tick of a blend takes a whole frame's step (src PlayerPartPose.cpp:739). Low.
14. Tag lookup position is up to (N-1)/N of a frame stale when spray_MAYBE reads it (src PlayerMethodsTwo.cpp:1110,
    :2730): at most one frame of a spray window at speed. Low.
15. Presses from ticks 2..N of the frame before a state change are delivered into the new state (TickRate.cpp:53-58,
    :88 against ActMan.cpp:1002-1010). Low; more presses, not fewer.
16. Intro camera samples floor(animationFrame) (src PlayerCameraModes.cpp:654-734): still 60 Hz steps.

### 2. Latent (not seen happening)

- Freed actions left on the collision lists walked every tick (CSysColiManager.cpp:252, :331, :2871, :2885; deletes at
  Action.cpp:105-121; paths CAnimatedStageObject.cpp:221-226, CMotionStageObjects.cpp:867-879, stage teardown).
- drawn / visible flags when every tick of a 60th is skipped (host/device.cpp:842 allows logic/30 - 1 skips in a row:
  15 at 480): CMotionStageObjects.cpp:502-526, FallingStageObjectsExec.cpp:227 and :330 (vanishes), CFlyingModel.cpp:272
  (ends), pickups (jet2 CPlayer.cpp:155-265), CKnockableObject, CBouncingStageObjects, CSwingDoors, CClothStageObject,
  CStageHitEffect, CFlagListAllocated, particles. Also at 60 Hz Modern below 60 fps.
- Descending platforms: the player gets 1/N of the drop on the tick the surface moves a frame's (src
  PlayerMethodsTwo.cpp:1977, :2020; PlayerMovement.cpp:379-402). The probe reach is character data, not determined.
- Multiplayer: enemies reading last frame's contact lists in Exec0 (CPathEnemy.cpp:859, :923; PathEnemyMotion.cpp:339;
  CStopWalker_MAYBE.cpp:847; CTrailWalker.cpp:1349; HoverMember_MAYBE.cpp:646) while the result pool restarts every
  tick (CSysColiManager.cpp:2915).
- Replays and recorded demos (src CPlayerInput.cpp:418-782) indexed at 60 Hz, player integrated per tick.
- PlayerTickOf (src PlayerTick.cpp:38): 16 slots keyed by pointer, never freed.
- g_movementStateFuncs1 has 27 entries, state 27 reads past it (not a tick matter).
- Input log tick bases across a live rate change (host/inputlog.cpp against device.cpp:757). Dev tool.
- Frame pacing: tick 1 of each 60th runs every action and the full collision reset, the rest only the converted ones,
  so frame times have a 60 Hz beat when tick 1 overruns its period (host/device.cpp:831-882).

### 3. Visible 60 Hz stepping

- On the skater: cloth and hair (src PlayerPartPose.cpp:1274-1292, world-space nodes); CPlayerEffects, CWindEffect,
  CPickupEffect (jet2 PlayerEffects.cpp:191-320, :372-431, :1110-1124: grind sparks, dust, boost flames, dash, spray);
  CSkateRibbon / Alt (:485-562, :732-808); enemies held on the player (CPathEnemy.cpp:660-664); CChaseWalker trail end
  (CChaseWalker_MAYBE.cpp:985); CPlayerPoint (BounceAnimations.cpp:47-65); the mark under the player
  (CPlayerMarker.cpp:247-253, :392-397); back tag and its marker (src PlayerMethodsTwo.cpp:1145-1167, TargetSprite.cpp);
  CPopupSprite on moving targets; CFlagMarker arrow (CFlagMarker.cpp:202-223).
- The skater in states above 6: 9 light hit, 10 heavy hit, 11/13/15 drown and pit, 17 drop, 18 crawl, 19 rise (motion);
  7, 12, 14, 16, 20-25 (animation only).
- Full-screen cameras: CEventPlayer and CEventCamera (every cutscene), CTalkEvent::PlaceCamera, CDemoCamera
  (DemoInitializer.cpp:238-409), CopSpawnView and the soul views folded with it, CMysteryTapeCollectView,
  CCharacterSelect_child (src CMission.cpp:7333), CMissionChild* (7403-7897), CFadeManager, CCountdown.
- Ridden or touched: CStageObjectSet, CMotionStageObjects, CTrackCar, CBouncingWalker, CTagWalker, CPaintWalker,
  CThrowingWalker, CTrailWalker, CSprayer, CSprayMember, object rails.
- The world: every CFlock component (CBounceMachine, CAimingWalker, CChaseWalker, CPathEnemy family, CHoverMember,
  CStopWalker, ...), CBall, projectiles (CProjectile, CThrownObject, CThrownShot, CThrownPickup), CSprayRing,
  CRailSlider, CManikin, particles and every Effect class, debris, pickups, tags, CObjectiveTarget, CTagTarget,
  CAnimationSet, glow props, stage texture scroll.
- 2D (acceptable at 60): HUD counters and gauges, message windows, every menu.

### 4. Checked and right

Mission script and timers, the mission clock, countdown timing, races, laps and ranking, region / portal / teleporter /
death warp crossings (whole-frame segments), talk triggers, spraying and can counts, pickups, the stick history, sound
(listener, fades, ADX on real-time threads), host tick timing and the live rate switch's phase, the HUD's edge detection.

### 5. Not found

Why scripted presses at the title do not land at 240 Hz: the input path reads as sound. Next step is one recorded
240 Hz title run (JSRF_RECORD).

## Plan

Direction (user, 2026-12-07): take everything off the 60 Hz frame. The gate has to stay while classes are moved over
one family at a time, so the first step is to make the boundary between the two cadences exact, then move families
across in order of what is seen most, then delete the gate.

### Step 1: make the boundary right (small, needed whatever comes after; this alone fixes the gameplay at 480)

1. Collider offset in frame units: after setupSphereCollider / setupCylinderCollider in CPlayer::SetupSphereQuery and
   QueueCylinder, divide each part's offset by g_playerStep. Fixes all of finding 1.
2. QueryObjects: zero pointCnt / hitCnt on g_tick60 only (port copy of CSysColiManager.cpp or a hook).
3. Rumble: `time += g_tickStep`.
4. m_bSkipDraw: latch DrawSkip for the whole 60th.
5. Draw-side advances: gate each by g_tick60 (list in finding 5).
6. Deleted actions: free them only on the last tick of a 60th (or unlink entries on destruction).
7. Skipped draws: never skip the draw traversal of a whole 60th (run it once without submitting).
8. Camera modes 4 and 5: scale the lead by 0.2 * step / TickApproach(0.2).
9. Push-out with PlayerApproach(scale); jump: no vertical move while airPhase 0 and phaseFrame 0; tickFrom in
   Exec1Event; float remainders for the truncated angle steps (matters most at 480).

Test: the same scripted run at 60, 240 and 480 with JSRF_TRACE and tools/tracecmp.py, plus a barrel hit and a
stand-on platform. Needs an F12 report standing next to barrels and next to such a platform for --at.

### Step 2: helpers every conversion uses (Core/TickRate.hpp)

A frame-crossing accumulator (how many whole 60ths passed, for timers, cues, random draws, sounds), an integer turn with
a remainder, the compounded approach (exists), and a rule for collision events between a converted class and one that
is not: they stay events of the 60th.

### Step 3: move families across, most visible first

1. Glued to the skater: CPlayerEffects, CWindEffect, CPickupEffect (no counters: can run every tick as they are),
   CSkateRibbon head, cloth, held enemies, back tag, the mark, the flag arrow, popup sprites.
2. The player's states 9, 10, 17, 11/13/15, 18, 19 and the animation-only ones; the transitions of finding 9 go away.
3. Full-screen cameras: CEventPlayer / CEventCamera with a fractional frame, talk camera, demo camera, the spawn and
   collect views, CMissionChild*, fades, countdown.
4. What is ridden: CStageObjectSet, CMotionStageObjects, CTrackCar and the walkers with collision, posed every tick;
   the player's `triangleMove * g_playerStep` goes for those.
5. CFlock and all its components together (one action drives them), balls, projectiles, the spray ring.
6. Effects, debris, pickups, tags, stage texture scroll.
7. HUD and menus last or never; then remove g_tick60's gate, TickRateResetQueries and the converted list.

## Progress

### 2026-12-07, step 1 begun (not committed)

Done and built (Modern only; Classic takes none of these files):

- Collider offset in frame units: CPlayer::SetupSphereQuery and QueueCylinder divide each part's offset by
  g_playerStep (src/JSRF/Player/PlayerMethodsTwo.cpp). Measured in the sewers (3,60,2 from 225.8,0,451,52440, up held):
  the strength the first three barrels read is 0.59 / 1.36 / 1.44 at 60 Hz and 0.65 / 1.38 / 1.46 at 480 Hz, where 480
  read an eighth before and never passed the barrel's 0.5.
- Stand-on points: TickRateQueryObjects (src/JSRF/Core/TickRate.cpp) keeps pointCnt and hitCnt over the ticks between
  60 Hz frames. NOT tested in game: no stand-on platform site yet (the stairs report is plain stage geometry).
- Rumble: src/JSRF/Input/Rumble.cpp (port copy), `time += g_tickStep`. Not tested (no pad in tests).
- Hidden frame: DrawSkip latched for the 60th (src/JSRF/Event/ActMan.cpp IdleSub). Not tested.
- Player push-out compounded (PlayerApproach), tickFrom set in Exec1Event. Not tested.
- Jump: no rise before the rise's first frame (PlayerTickState::riseWaits, UpdateAir, MoveAirborne). Measured on the
  garage stairs (1,0,2 from -125.59,-27.77,77.22,15284): two jumps peak at y 33.9542 at 60, 240 and 480 Hz.
- NEW, not in the nine reports: a skipped input frame (CPlayerInput::inputSkipped_MAYBE, set around the start of play)
  was obeyed on the 60 Hz tick alone; the ticks between read the stick, so the player saw the stick come, go and come:
  a flick nobody made, whose dash was cancelled on the tick it began (dashTimer 0, dashCooldown 119), and the skater
  accelerated at half the dash's rate at 480 Hz. PlayerTickState::inputSkipped now skips the whole 60th
  (src/JSRF/Input/CPlayerInput.cpp). Measured: same run, speed at frame 70 is 1.363 at 60 Hz and 1.404 at 480 (was
  1.042), positions within 1.7 units.

Test tool: with JSRF_TRACE=1 jsrf.log has a "hit:" line for each thing a player touched in a 60 Hz frame with the
strength it read (TickRateTraceHits).

Seen and left: at 240 / 480 Hz a press is acted on up to a frame sooner than at 60 (the player moves on the tick of the
press), so the same script runs up to about 2 units ahead and a jump starts a frame earlier.

### 2026-12-07, step 1 finished (not committed)

- Draw-side advances (finding 5): g_draw60 (the first drawn tick of a 60th) and g_drawStep (60ths since the last drawn
  tick), set by TickRateDraw from CActMan::IdleSub. The sites are text edits in x64/edits.py (Modern only, no file
  copies): animation frames step by g_drawStep, pulses / blinks / counts move on g_draw60. Graffiti editor (6 files),
  VersusModeSelect, CParticleSystem's draw-side startDelay, CGizaProgress, the freeze-cam animations (CRibbon,
  CPlacedEffect, CPlacedModel, CPathEnemy, HoverMember, RailModel). CStageCarObject's fade is dead code, left. Built;
  not looked at in game (graffiti editor, VS select and freeze-cam need menu presses).
- Deleted actions: freed on g_tick60 ticks alone (src/JSRF/Event/Action.cpp, all five recursiveExec1s), right after
  the collision manager's reset, as at 60 Hz; flagged ones are skipped with their children until then.
- Skipped draws: above 60 Hz one tick of every 60th is drawn whatever the delay (host/device.cpp HostSkipDraw). At 60 Hz
  Modern a skipped draw still leaves the drawn flags unset (as before; the plan's "traverse without submitting" is not
  done).
- Camera modes 4 and 5 (finding 6): CameraLead() = 0.2 * step / TickApproach(0.2) on the 0x111 / 0x222 / 0x555 and
  0.463 leads (src/JSRF/Event/PlayerCameraModes.cpp). Not looked at in game (needs a wall ride).
- Truncated angle steps (finding 10): PlayerWhole / TickWhole carry the fraction (PlayerTickState yawRest, turnRest,
  leanRest; g_cameraRest by viewport); 37 sites in the player's and the camera's files. First person's "stick held"
  reads the frame's value. Measured (1,0,2, up then left held 0.8 s): heading mid-turn 9012 at 60 Hz, 8977 at 240,
  8971 at 480; after the turn 12747 / 12747 / 12746.
- Runs: sewers barrels, stairs with a turn and two jumps at 60 / 240 / 480, Dogenzaka at 480 with its talk: no crash.
  The 60 Hz trace is the same as before these changes but for the test's own one-frame jitter in when play begins.

Left from step 1's list: PlayerShare's stall below 18 units (finding 10's last part).
Seen in the traces, for step 3 (finding 12): the speed after a jump's landing differs by about 4% between 60 and 480
(1.160 against 1.111 at frame 220 of the turn run).

### 2026-12-07, step 2 done; step 3 under way (not committed)

Step 2 (src/JSRF/Core/TickRate.hpp, whose header comment is now the rule book):

- g_step / g_frame: while an action's Exec runs, the part of a 60 Hz frame it does and whether it does once-a-frame
  things (g_tickStep / g_tick60 for a class that runs every tick, 1 / TRUE for one that does not), so converted code
  is right for both and can be shared. TICK_EVERY(this) at the top of an Exec0 registers the class.
- TickApproach, TickWhole, TickRest (a float kept by object and slot, for classes whose layout cannot change).
- Collision manager (text patches in x64/edits.py): the three register calls do nothing between 60 Hz frames;
  setupSphereCollider / setupCylinderCollider put the offset in frame units (g_colliderStep) for converted classes.
- The converted-class table is a hash of 1024 (was a list of 64).
- tools/tickcopy.py makes a port copy of a Jet2 file with x64/edits.py's patches for it already applied (build.py does
  not patch files of src/). After step 3: take the copied files' entries out of x64/edits.py.
- tools/tickbuild.py: build.py --no-x86 one caller at a time.
- CONVERTING.md: the brief the family passes work from.

Step 3: eight passes, one per family (skater-attached, player states, cutscenes and cameras, stage objects and
vehicles, flock and path enemies, walkers / balls / projectiles, effects, tags / pickups / mission objects). HUD and
menus (plan item 7) are not in this round. Tests come after all eight are in.

### 2026-12-07, step 3 converted (not committed)

Eight family passes, each from CONVERTING.md; 85 new port copies in src/ (132 .cpp files there now). What runs every
tick now, by family (the passes' full reports are in the session; the points that matter later are here):

- Skater-attached: CPlayerEffects, CWindEffect, CPickupEffect, CSkateRibbon (+Alt: head moved every tick, a sample a
  frame), CRailSlider, CPlayerMarker, CMarkCamera, CPopupSprite, CFlagMarker; CManikin and CBounceMachine's
  animations (driven by CFlock). Left: CFadingRibbon. CPlayerPoint_MAYBE's states are converted but its owner's Exec
  was not found, so it still runs at 60.
- Player: every movement state and Exec1Event run every tick; PlayerTickBegin() has no state split. Fall: the
  rise-to-fall switch waits for the frame, PlayerFallAdd makes a frame's fall equal the 60 Hz one. Cloth and hair
  step every tick (StepClothTick). PlayerShare carries a rest. Back tag placed every tick. SurfaceMove (top of
  src PlayerMethodsTwo.cpp) tells from an object's poses whether it is posed every tick or once a 60th.
- Cutscenes and cameras: CEventPlayer (integer frame on g_frame, actors and camera blended between frames, cuts
  detected by CameraJumps and not blended), CEventCamera, CFadeManager, CCountdown, CTalkEvent's camera, CDemoCamera,
  CopSpawnView, the graffiti soul views, CMission.cpp's camera and spawn-effect children, camera mode 0.
- Stage: CStageObjectSet, CMotionStageObjects, CMotionStageObject, CAnimatedStageObject, CStageChildObject,
  CStageHitObject, CFadingModel, CFlyingModel, CGlowProp, CPlacedModel, CKnockableObject, CBouncingStageObjects,
  CSwingDoors, CTrackCar / CCarGroup. Drawn flags are two bits (Seen / SeenFrameEnd). Ridden surfaces pose their
  collision every tick. Left: CClothStageObject (random draws per step), FallingStageObjectsExec.cpp (Classic's too).
- Flock: CFlock drives its walker and state machine every tick; CRouteWalker, CPointWalker, CPathEnemy and
  subclasses, CHoverMember, CStopWalker, CPathThrower.
- Walkers and projectiles: CAimingWalker, CBounceMachine, CBouncingWalker, CChaseWalker (its PoseModel and cloth still
  60: Core/AnimationMachine.cpp is not converted), CPaintWalker, CTagWalker, CThrowingWalker, CTrailWalker, CBall,
  CProjectile family, CThrownObject, CThrownPickup, CThrownShot. KeepContacts (CBounceMachine.cpp) copies a contact
  list for the next tick's Exec0.
- Effects: CParticleSystem (tick state in pad_0x1534; emission spread over the ticks), CFlickerEffect, CPlacedEffect,
  CRibbon, CTrailEffect, CMotionTrail, CFlyingPiece, CEffectList / scatter, CShards, CSparks, CEffectModel,
  CLensFlare, CEffectBody, CEffectSequence. Left: CStageHitEffect, CLightingAction.
- Tags, pickups, mission objects: CSprayRing, CSprayMember, CSprayer, CTagTarget, Tag (CSysTagManager.cpp),
  PickupList, CSpawnedGraffitiSoul, CCollectible, CMysteryTapeCollectView, CObjectiveTarget, CAnimationSet, CStage
  (texture scroll), CMissionObjectManager's tagFrame.

Not converted: HUD, menus, the graffiti editor (2D; plan item 7), MissionPlayerState::UpdateFromPlayer (the 60 Hz
snapshot of the player's position that CPlayerPoint and CRailSlider read), Core/AnimationMachine.cpp, cloth grids
other than the player's. The g_tick60 gate therefore stays.

x64/edits.py still has entries for files that are now port copies (the copies carry the changes; build.py does not
patch src/ files, so the entries are dead): RailModel, CSprayer, CSprayMember, CSysTagManager, Player/CPlayer,
CObjectiveTarget, CPathEnemy, HoverMember, CPlacedModel, CLensFlare, ShadowVolumes, ScatterEffect, CEffectList,
CParticleSystem, CRibbon, CPlacedEffect, CEventPlayer.

Found in test: a bus on its side driving through the ground in Shibuya (user, at more than 60 Hz). CCarGroup keeps
each car's heading of the frame before in TickRest, and TickRest gave a slot to whichever owner hashed to it last: the
car read a heading of 0 and rolled a degree a frame. TickRest now never hands over a live value (65536 slots, probed;
a slot is free once unused for four seconds). Measured after: max roll 409 units at 60 and at 480, same distance
along the track after 25 s.

Tests after step 3 (2026-12-07):

- Garage run (1,0,2 from -125.59,-27.77,77.22,15284): 60 Hz equals the trace from before step 3. A held jump
  (a@p2.6+0.6): apex 11.0046 / 11.0045 / 11.0045 at 60 / 240 / 480, landed on the same frame, same speed after. A
  tapped jump is a rise frame longer at 480 when the script's tap starts on a frame boundary (the press is taken a
  frame sooner); the earlier "jumps peak the same" and "lands 4% slower" notes above were both this, mismeasured.
- Sewer barrels: strengths 0.59 / 1.36 / 1.44 / 1.48 at 60, 0.69 / 1.38 / 1.46 / 1.51 at 480; same final picture.
- Sweep of all 174 story missions, 5 s each, no input, JSRF_TRACE, 60 against 480: 149 of 170 traces equal in random
  state, player position and player state on every frame; 21 differ. Two 60 Hz sweeps differ in 21 as well (loading
  time changes the first frames), so nothing separates 480 from 60 here. The missions where a recorded or computer
  player skates (7,1; 8,17; 8,76) drift 1 to 3 units from the 60 Hz path in 5 s at 480 and keep the route.
- tools/test.py sweep's own input taps jump, so its 60 and 480 runs take different paths: compare with held presses
  or none. Above 60 Hz the sweep runs 2 at a time by default; --jobs 16 is fine on this machine, 50 is not.
- Not checked by behaviour yet: enemies and walkers, cutscene smoothness and cuts, platforms and riding traffic, hit /
  drown / pit states, particles, pickups and tags in motion.
