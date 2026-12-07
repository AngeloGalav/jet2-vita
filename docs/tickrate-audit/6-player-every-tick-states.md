# Audit 6: Player: the every-tick movement states 0..6

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: every-tick movement states (0..6). Read-only; nothing edited, built or run.
All paths under C:\Users\daniel\Desktop\Jet2PC\. "PMT" = src/JSRF/Player/PlayerMethodsTwo.cpp, "PM" = PlayerMovement.cpp, "PLS" = PlayerLandState.cpp, "AS" = AirborneState.cpp, "PS" = PlayerSkate.cpp, "PGV" = PlayerGrindView.cpp, "PH" = PlayerHalfpipe.cpp, "HS" = HalfpipeSkate.cpp (all port versions in src/JSRF/Player).

## 1. Function census

PlayerSkate.cpp
- UpdateSkateMove: D (calls FindPriorityContact/MoveStep, see F1, F2, F6; pickups/spray/Bump correctly gated)
- PreSkate, SkateMoveResult1/2/3, SkateStep, SkateStepAfterContact_MAYBE, Accelerate: A (dispatch only)
- UpdateSkateState: D-low (triangleTurn truncation, F5); dash timers gated correctly
- ApproachTargetSpeed: A (compounded with PlayerApproach; snap threshold is on speed, not per-tick)
- ApplyDeceleration: A (linear, scaled); called once unscaled-in-effect at 0..6 to 9 transitions (F6)
- StartBraking: A (one-shot)
- UpdateSkate: D-low (int angle truncations, F5); ram/lean/idle all scaled or gated

PlayerMovement.cpp
- FindDeepestContactType1/4/5/6/7/8/9: A (other side is a 60 Hz object: whole-frame offset, seen on the g_tick60 tick only, one-shot handlers)
- TakePickups: A (gated by callers)
- MoveStep: D (stagePush unscaled F2; platform carry F7); AddPoint gated
- MoveAirborne: D (stagePush F2; applies the pre-set someSpeed before the first rise frame, F3)
- AdvanceGrind: D-low (stagePush F2); AddHit gated; object rail follows current nodes (60 Hz steps with the object, consistent)

PlayerMethodsTwo.cpp
- FindGround, AddStageQuery, AddGroundStageQuery_MAYBE, AddStageQueries, HitStage, HitStageDefault, TakeRailSide, TakeObjectRailSide, FindRail, FindWall, FindSideWall, FindRailAhead, FindSideRail, MapBetweenTriangles, TriangleTurn, DropSteepContacts, PushOut, FindFreePlace, MoveAlongWall (speed scaled): A (geometry; query box is position +/- stageQueryRadius 20, far more than a frame's move; results always read the same tick they are registered)
- SweepSphere, SweepBody: D-low (`vNorm(to-from) < 0.005f` at PMT:746 and :939 is a per-tick sweep length; only matters below 0.02 units/frame at 240 Hz)
- FindRailOrWallAhead: C/D (sets triangleMove/triangleTurn every tick from the object's persisted prev/current vertices, F7; rail lookahead is stepDistance + speed*step, so a rail is taken up to 3/4 frame later than on Xbox, harmless)
- LandOnGrindSurface: A (same triangleMove mechanism, one-shot on button)
- QueueCylinder, SetupSphereQuery: known offset bug (not re-reported); sibling F1
- SphereContactKind, CylinderHitsStage, SphereContactKind0, Bump, BumpType0: A (Bump is gated to g_playerFrame, so `bumped` does not flicker)
- QueueTagLookup, PlaceBackTag, UpdateTalkTrigger, QueueLockOn: A (gated); PlaceBackTag makes the back tag's position step at 60 Hz (B-low)
- TakeLockOn: A (camera branch per tick uses press edge; no-camera counter gated)
- TagUnderPlayer, FollowTagStamina, SprayAnimation, ReportPaint, FollowTagOutline, spray_MAYBE, rollVsItem: A (60 Hz only via callers)
- ContactAnimation, FlyingContactAnimation: A (use only the sign of offset dot products)
- TakeStageContact: D-HIGH (F1, F2). Despite the name it handles otherType 0 = other players.

AirborneState.cpp
- UpdateAirborneState, DispatchAir0..3, UseItemWithoutButton, StartWallride, ResolveJumpLanding, StartLanding, SetAirTurn, SetJumpCurve, SetFallCurve, SetCurveSpeed, AccelerateWhileHeld, TurnToStick (one-shot at jump), jump_MAYBE, UpdateAirFrame: A
- UpdateAir: D (F3 rise start, F4 fall start/integration, F5 cornering truncation); trick timers and AI combo gated correctly
- jumpSub_MAYBE: D (sets someSpeed that 60 Hz never applies, F3); triangleOffset = triangleMove is in per-frame units, correct
- ResetParentState_MAYBE, NextStateIfVictoryDance, talk, SetStateAnimation, EnterTalkWait_MAYBE, UpdateTalkWaitFrame/State_MAYBE, EnterTalkTurn_MAYBE, UpdateTalkTurnFrame/State_MAYBE, ResetMovementState: A (states > 6)

PlayerAirState.cpp
- ResolveLanding, UpdateHalfpipeSkateFrame, UpdateHalfpipeSkateState: A (presses per tick, pickups gated)

PlayerGrindView.cpp
- UpdateGrindState, DispatchGrind0..3, FallOffRail, BumpOffRail, SteerFactor, grind, UpdateGrindFrame: A
- ChangeSpeed: A (linear, scaled)
- UpdateGrind: A (counters, AI RNG, challenge region gated; boost/brake scaled)

PlayerHalfpipe.cpp
- SteerTowardsPipe: D-low (F5; 0x8000/60=546 so safe with default stats)
- ApproachContactRatio, UpdateRailSpeed (compounded), SaveHandplantAngles, SetPipeTurnLimit, handplant, UpdateHandplantFrame, UpdateHalfpipeAirState, DispatchHalfpipeAir0..3, StartGrindAtVerticalSpeed: A
- HalfpipeAirTricks: D-low (F5 turn truncation); frame counter gated
- UpdateAirTricks: D-low (gravity integration F4); rest gated/scaled

HalfpipeSkate.cpp
- StartHalfpipeSkate, ContinueHalfpipeSkate, halfpipeAir, UpdateHalfpipeAirFrame: A
- ChooseHalfpipeAction: D-low (F5 at HS:67; and `halfpipeFrame_MAYBE == 0` at HS:81 now holds for all ticks of that frame, so requestedAnimation=10/animationLocked=1 is set N times instead of once; harmless as far as I can see)
- UpdateHandplant: A (state 7, 60 Hz); F6 on its exit

PlayerLandState.cpp
- MoveWallRide, MovePipeAir: D-low (stagePush F2); speeds and carry scaled
- FindPriorityContact: D (runs ungated every tick; PvP path F1/F2; object contacts appear on the g_tick60 tick only, all their handlers are one-shot so that is fine)
- DispatchDamage, DispatchContact, DispatchContactResult: D-HIGH for PvP (F1)
- UpdateLightHit, GroundTurn0..3, GroundCoast, GroundStop, UpdateQueryFrame, UpdateAirborne, AirTurn0..3, ApplyFallStep, EnterLightHit, SetJumpSteps, SetFallStep, SetPitchFromSlope, UpdateTagFrame, UpdateDrown, WaitForNextState, UpdatePitRespawn, UpdatePit, EnterHeavyHit, EnterDrop: A (states > 6, whole-frame regime) but see F6 for entry/exit
- ReverseLightHit, ReverseHitDamaged, DamageThrowsBall: D-low (call ApplyDeceleration once at the switch with g_playerStep = 1/N; Xbox applied a whole frame's; trivial)
- ReverseHeavyHit, ReverseHalfHeavyHit, StartBackwardJump, ReverseLightHitAnim95/91, StartForwardJump, LightHitBrakeAnim94/92, StartBackwardJumpPlain_MAYBE, FallSlowedAnim95/99, StartForwardJumpPlain_MAYBE, ResetBoost, ResetBoostToFlatSkate, GrindTimedContact_MAYBE, GunContact, AirGunContact, GroundTimedContact_MAYBE, AirTimedContact_MAYBE, dropBall, ThrowHeldBall, PassBall: A (one-shot)
- Drown, EnterPitRespawn, PitFall: A (called from the g_tick60 block of Exec0Default; position - lastPosition is a whole frame there)

jet2 originals without port override
- CPlayer::UpdateSkateFrame (Jet2Decomp/src/JSRF/Player/PlayerSkateFrame.cpp): A (all callees converted or gated)
- CRailSlider (Jet2Decomp/src/JSRF/Player/CRailSlider.cpp, RailModel.cpp; an enemy projectile, not called by the player states): B-low (moves/animates at 60 Hz) and draw-driven: DrawListFreezeCam advances `frame` (RailModel.cpp:77), N times faster during freeze-cam. Reads g_missionPlayer->playerSpeed = speedForwards (per-frame units), fine.
- Wallride (src/JSRF/Sound/PlayerSounds.cpp:356-515: wallride, UpdateWallrideState, UpdateWallride, TickWallride, ClampSpeed, UpdateWallrideFrame): A (scaled/gated), shares F1/F2 through FindPriorityContact.
- CPlayer::useItem (Jet2Decomp/.../PlayerPartSettings.cpp:150), NextState (Jet2Decomp/.../PlayerStateTables.cpp:248): A (press/one-shot).

## 2. Findings

F1. Player-vs-player hit strength is 1/N. HIGH (VS modes and any AI CPlayer rival). Verified end to end.
- PMT:3097 `*speed = vNorm(&best->otherOffset)`; the other player's collider offset is its move since its last setupSphereCollider (Jet2Decomp/src/JSRF/Stage/CSysColiManager.cpp:1567), which is now one tick's.
- That speed goes to DispatchDamage/DispatchContact/DispatchContactResult (PLS:1075-1158), compared with 1.3888888 and 0.6944444 (per-frame speeds). At 240 Hz a rammer would need 2.78+ units/frame to count as "mid", so every PvP hit lands in the *Soft tables (e.g. ShoutBump instead of ReverseRamHit91 / PassBallBackJump). Knockdowns and ball steals by ramming effectively stop happening.
- Same root cause as the known barrel bug. Other consumers of the player's offset I saw (not audited): CSwingDoors_MAYBE.cpp:231/252, CStageHitObject.cpp:661/709, CMotionStageObjects.cpp:734/926, CAnimatedStageObject.cpp:245, CBouncingStageObjects.cpp:340/415, SparksUpdate.cpp:352/455, ShardsUpdate.cpp:261, CStageHitEffect.cpp:215/248, src/JSRF/Stage/FallingStageObjectsExec.cpp:342/375.
- Fix: in SetupSphereQuery (PMT:1428) and QueueCylinder (PMT:1016), after the setup call divide each part's offset by g_playerStep (offset becomes a per-frame velocity on every tick). That fixes PvP and all the object-side readers at once.

F2. Player-vs-player push-out not scaled. MED. Verified.
- PMT:3063-3065 sets stagePush = -normal*depth*scale every tick (scale 0.5 from PLS:329); it is consumed whole and zeroed each tick at PM:392/403, PM:526, PM:760, PLS:41, PLS:203.
- At 60 Hz half the overlap is removed per frame; at 240 Hz 94% per frame (99.6% at 480). Players shove apart about 4x harder.
- Fix: use `PlayerApproach(scale)` in place of `scale` in TakeStageContact.

F3. Jump height depends on which tick the button was pressed. MED-LOW. Verified by reading; magnitude from default stats.
- jump_MAYBE runs in Exec1 of any tick. SetJumpCurve (AS:81) leaves someSpeed = riseFrames*riseStep (1.29 units/frame with default stats: distance 20, 30 rise frames). On Xbox this value is never used: next frame's UpdateAir overwrites it via SetCurveSpeed before the first move.
- In the port UpdateAir's rise is frame-gated (AS:303-307), so on the ticks between the press and the next g_tick60 MoveAirborne (PM:529) moves by that stale speed. Extra rise 0 to 0.75*S0 (about +1 unit, up to +5% of a 20-unit jump) at 240 Hz, 0 to 0.875*S0 at 480, varying press to press.
- Fix: zero the vertical move while airPhase == 0 && phaseFrame == 0 (or give the rise its own frame phase starting at the press tick).

F4. Fall timing differs slightly. LOW. Verified by arithmetic.
- airPhase 1 to 2 (AS:330-333) costs one tick instead of one gravity-free frame; and when the rise ends on a frame tick the remaining ticks of that frame already apply gravity (AS:335). Fall starts up to 3/4 frame early.
- Gravity is semi-implicit Euler per tick (AS:335, PH:351): drop after n frames is f(n²/2 + n/8) instead of f(n²/2 + n/2), i.e. the designers' "1+2+...+n" distances are no longer met (0.5 units short on the 20-unit fall, about 3/8 frame). Halfpipe air apex is 3*v0/8 higher (about 1 unit of about 170).
- Fix if exactness is wanted: add f*(1-step)/2 * step to each fall tick's vertical move.

F5. Integer angle steps truncated per tick. LOW each, systematic; worse at 480. Verified (values from defaultStats_MAYBE, Jet2Decomp/src/JSRF/data_00215790.cpp; per-character stat files not checked).
- AS:448, :466, :469 air cornering 91: (int)(22.75)=22, 88/frame, 3.3% slower air steering at 240 and 480.
- PS:496 and PH:133 `(int)(turn*1820*step)`: at top speed turnBase 0.1 gives 45.5 to 45 (-1.1%) at 240, 22.75 to 22 (-3.3%) at 480; boost base 0.06 gives 13.65 to 13 (-4.8%) at 480.
- PS:74 `(int)(triangleTurn*step)`: turns under 4 units/frame (8 at 480) on rotating ground vanish; up to 3 (7) units/frame lost otherwise, so the heading drifts against a rotating platform.
- PS:470, :550 skateLean*-182: up to 1 unit lost per tick. PS:451, :536 (0x111 to 68), PH:14 and HS:67 (546 to 136, 728 to 182): under 0.5%.
- Nothing truncates to zero with default stats except small triangleTurn.
- Fix: round instead of truncate, or keep a per-player float remainder for angleY.

F6. Switches between every-tick states and 60 Hz states lose or gain up to (N-1)/N of a frame. LOW-MED. Verified from Exec0Default/Exec1Default flow (src/JSRF/Player/PlayerHelpers.cpp:394, :557, :609-616).
- 0..6 to >6 (hits from DispatchDamage and the other contact handlers, EnterDrop, handplant, die): the switching tick moved 1/N, the remaining ticks of that 60 Hz frame run nothing, the new state moves a whole frame on the next g_tick60. Since object contacts only exist on g_tick60 ticks, the usual case is a frame with 1/4 of its movement (12.5 ms freeze at the moment of a hit).
- >6 to 0..6 (GroundCoast/GroundStop/WaitForNextState to NextState(1), UpdateHandplant to StartHalfpipeSkate): always on the g_tick60 tick, after the old state has moved a whole frame; the remaining N-1 ticks then each move 1/N: 1.75 frames of movement in one frame (1.875 at 480). Speeds are usually low there.
- No timer is set in one regime and counted in the other: invulnerableTimer, ramTimer, hitRecoverFrames, jumpCountDelay, boostTimer, itemDelay are all counted in the g_tick60 parts of Exec0/Exec1Default; state-local counters are g_playerFrame-gated.
- Fix: after a >6 state hands over on a g_tick60 tick, skip the new state until the next g_tick60; or convert states 9/10 to step by g_tickStep.

F7. Moving platforms: carry is spread over the ticks but the platform jumps a whole frame on g_tick60. C. Sum verified; detachment risk inferred.
- FindRailOrWallAhead (PMT:2020-2022) recomputes triangleMove each tick from the object's persisted prev/current vertices; MoveStep applies triangleMove*step next tick and zeroes it (PM:379-402). Over a 60 Hz frame the player gets exactly one frame's carry (not N times), so this is correctly converted. No g_playerFrame gate is needed.
- But on the g_tick60 tick the platform has moved d and the player only d/N, so the player is (N-1)/N*d off the surface, closing over the following ticks (visible sawtooth relative to the platform horizontally; vertically the player is snapped each tick).
- The ground is then found only if the fixed probe points[1] to points[2] (PMT:1977, from the player file at stats+0x1E0) reaches 3d/4 (7d/8 at 480) above/below the feet. If not, MoveStep returns 0 and PreSkate/Accelerate calls jump_MAYBE(5): the player goes airborne off a fast descending platform and falls behind it. On Xbox the whole d is applied first, so this cannot happen.
- I could not determine the probe reach (data is in the character files), so whether any platform in the game is fast enough is open.
- Fix: on the g_tick60 tick apply the remaining (1-step) share for a vertical snap, or lengthen the ground probe by |triangleMove|*(1-step) when groundObjectId != -1.

## 3. Checked and found fine (no finding)
- Queries: registered in Exec0 and read in Exec1 of the same tick in every state 0..6; no read of an earlier tick's results in these files. Not determined: whether any 60 Hz action traces its own query results inside a DrawList after TickRateResetQueries has reset the trace pools.
- Random draws, sound starts and effect spawns in these files are all one-shot or g_playerFrame-gated; none runs per tick.
- lastPosition is used only in the g_tick60 block; landing detection uses per-tick segments (bodyPoint5 to pos), not lastPosition.
- 480 Hz: PlayerTickRailWait accumulates 8 x 0.125 = 1.0 exactly; g_tick60 phase is correct; the only 480-specific degradations are the larger versions of F1-F7 noted above.
