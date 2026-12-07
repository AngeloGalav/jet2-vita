# Audit 8: Graffiti and Hud

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: JSRF/Graffiti + JSRF/Hud (read-only; nothing edited, built or run)
Roots: G = C:\Users\daniel\Desktop\Jet2PC\Jet2Decomp\src\JSRF\Graffiti\ , H = C:\Users\daniel\Desktop\Jet2PC\Jet2Decomp\src\JSRF\Hud\ , P = C:\Users\daniel\Desktop\Jet2PC\src\JSRF\Player\
None of the classes in these two directories is registered with TickRateConvert; all run on g_tick60 ticks only, and their DrawList* runs every drawn tick.

## 1. Census

Graffiti
- CSpray (G\CSpray.cpp; helper base of CSprayer/CSprayMember, not an action) — A — rails/tags placed by its owners at 60 Hz; PlaceRails writes previous = current, so there is no per-frame delta for the player to consume N times.
- CSprayMember (G\CSprayMember.cpp) — B (+C low) — animated enemy, effects, 4 body colliders, tags and object rails all stepped at 60 Hz.
- CSprayer (G\CSprayer.cpp, G\SprayerPhases.cpp; walker component of CFlock, run from the flock's Exec) — B (+C low) — walks 0.926 u/frame, turns, blends and animates at 60 Hz; carries tags, rails and colliders.
- CSprayRing (G\SprayRing.cpp) — B (+C low) — ring radius +1.157/frame and fade stepped at 60 Hz; collider aimed at the player's 60 Hz position.
- CTagTarget (G\CTagTarget.cpp) — B low — static object; only its 0.5 frame/frame animation steps at 60 Hz. Tag/collision registration by distance at 60 Hz is fine.
- CGraffitiCamera (G\GraffitiCamera.cpp) — A — static menu camera, DrawList only sets projection.
- CGraffitiMenu (G\GraffitiMenu.cpp, GraffitiMenuEditor/Pages/Pictures.cpp, GraffitiTagEdit.cpp, GraffitiTagSave.cpp, ColourPicker.cpp, GraffitiListModels.cpp::DrawPointer) — C — several animations advance inside draw functions (see F1).
- CGraffitiEditor (G\CGraffitiEditor.cpp, GraffitiEditor.cpp, GraffitiListModels.cpp) — C — DrawListModels advances state in draw (F1).
- CGraffitiTagSelect (G\GraffitiMenuTypes.cpp, GraffitiTagSave.cpp) — C — DrawScene and DrawScrollingText advance in draw (F1).
- CGraffitiTagBoard (G\CGraffitiTagBoard.cpp, GraffitiMenuPictures.cpp) — A itself (fades and cameraFrame step in Exec) — but its DrawList calls editor->DrawListModels (F1).
- CGraffitiSoulSpawnView / CGraffitiSoulCollectView (G\GraffitiSoulViews.cpp) — B low — freeze-cam cutscene cameras placed in Exec at 60 Hz; nothing else moves faster during them.
- GraffitiTagSave / CompressPicture / save IO — A — file and menu logic.

Hud
- CPlayerMarker + CMarkCamera (H\CPlayerMarker.cpp; really a stage object with a "mark" quad under the player) — B med — see F3.
- CPlayerSprite (H\CPlayerSprite.cpp) — A — projects in DrawList with the current camera; frames step in Exec.
- CPopupSprite (H\PopupSprite.cpp, PopupSpriteDraw.cpp) — A (B low for moving targets) — projects in DrawList; world point copied from the target pointer in Exec.
- CTargetSprite (H\TargetSprite.cpp) — A projection / B med for back tags — see F4.
- CFlagMarker (H\CFlagMarker.cpp) — B low-med — angles cached in Exec (F5).
- CAnimatedSprite (H\AnimatedSprite.cpp) — A — reads g_CarriedBall position in DrawList; frame steps in Exec.
- CMissionMap (H\SoulCounters.cpp; markers in Mission\MissionMap) — A in this file — own fixed camera, items projected in DrawList, StepPath in Exec.
- CSoulCounters, CStageCounters, CScrollingText (pause screen, Exec0CoveredPause) — A — 2D, step in Exec.
- CCanCounter, CTickGauge, CFillBar, CCounterWindow, CDigitCounter, CNumberCounter, CNumberPair, CScoreCounter, CTrickName, CSpriteChild, CPlayerBadges — A — read owner->GetPlayerWord in Exec at 60 Hz, step in Exec, DrawList pure.
- CSlotGlyphs_MAYBE, CSummaryGlyphs_MAYBE, CStageScores, CResultCounters (+ResultGlyph.cpp), CTotalCounter (+TotalGlyph.cpp) — A — DrawLists confirmed free of state advance by scan; Exec bodies only skimmed.
- CTextBox, CMessageWindow, CMessageWindowManager, CFramedTransmission, CUnframedTransmission, MessageWindowCalls — A — typing counters in Exec; skip press read from g_inputs[].pressedButtonMask, which TickRateEnter fills with all presses since the last 60 Hz frame.
- CTextRenderer (C:\Users\daniel\Desktop\Jet2PC\src\JSRF\Hud\CTextRenderer.cpp, TextGlyphs.cpp) — A — flushes and clears its queue per draw; every drawText call in both directories is on a draw path, so no 1-tick-in-N text.
- Timer (H\Timer.cpp) — A — QueryPerformanceCounter delta for the profiler readout only.

## 2. Findings

F1. Graffiti editor menu animations advance in DrawList — C, severity med (menu only), verified.
Each runs once per drawn tick, so 4x fast at 240 Hz, and the rate also varies with HostSkipDraw.
- G\GraffitiListModels.cpp:42 g_listMotion2Frame += 1; :65/:70 g_cursorPulseLevel ±8 (CGraffitiEditor::DrawListModels, called from CGraffitiEditor::DrawListDefault :120/:122, CGraffitiTagBoard::DrawListDefault :241/:243, CGraffitiTagSelect::DrawListDefault :1050).
- G\GraffitiListModels.cpp:374, :390 g_firstPointerFrame / g_secondPointerFrame += 1 (CGraffitiMenu::DrawPointer).
- G\GraffitiMenu.cpp:411 g_wallMotionFrame += 1 (CGraffitiMenu::DrawListDefault).
- G\GraffitiMenuTypes.cpp:1158-1170 g_pulseAlpha ±8, g_cursorMotionFrame_MAYBE += 1 (DrawScene); :1517 menu->scroll += 1 (DrawScrollingText).
- G\GraffitiTagEdit.cpp:732/737 g_cursorBlinkLevel ±8 (DrawLayer).
- G\GraffitiMenuEditor.cpp:474-475 blink = (blink+1)&0x1F (DrawBrushCursor).
- G\ColourPicker.cpp:267 ++pickerBlink (DrawColourPickerCursor).
Fix: gate each advance by g_tick60, or move them into the owning Exec0Default. Check the draw-pass count while there: an advance outside the `phase == 9` guard would also run once per pass.

F2. Tag lookup position is 3/4 frame stale when spray_MAYBE consumes it — C, severity low, verified.
- P\PlayerMethodsTwo.cpp:1110-1120 QueueTagLookup queues at the end of the g_tick60 tick's move (1/4 frame at 240 Hz); CSysTagManager::calledDuringExec resolves it that tick.
- spray_MAYBE (:2730 FindTag(tagQuery.tagID)) reads it at the start of the next g_tick60 tick, after 3 more ticks of movement, while TagUnderPlayer and the mark tests (:2735, :2759, :2886) use the current position. On the Xbox both positions are the same.
- Effect: passing a tag at grind/boost speed, the tag id trails by 0.75 frame of travel, so the first sprayable frame can be lost when the tag volume has less margin than that around its marks. The exit is unaffected. At most one frame of the window.
- Fix: at the top of spray_MAYBE re-resolve tagQuery against the current position (factor the per-query loop out of CSysTagManager::calledDuringExec).

F3. CPlayerMarker mark and bob — B med, verified.
- H\CPlayerMarker.cpp:247-253 markPosition = player XZ, cached in Exec0Default; :392-397 CMarkCamera copies it in Exec1; :364 the quad is drawn there and :415 the top-down render uses it.
- The 50x50 additive quad under the player and its render camera step at 60 Hz while the player moves every tick; the texture content stays world-consistent, the quad edges trail the player by up to 3/4 frame.
- :225-227 g_bobAngle += 0xB6 per Exec (visual bob at 60 Hz; the collision is posed once in the constructor).
- Fix: read the player position for markPosition (and CMarkCamera::cameraPosition) in DrawList phase 7 / 0x13.

F4. Back-tag marker lags its carrier — B med in tag-battle modes, verified in my files; carrier side inferred.
- H\TargetSprite.cpp:69-75 projects parent->excludedTagPoint in DrawList with the current camera (good).
- The point is tag->position, copied in spray_MAYBE (P\PlayerMethodsTwo.cpp:2749, :2804) at 60 Hz, and the tag itself is moved by PlaceBackTag (:1145-1167), gated by g_playerFrame. A rival CPlayer is drawn every tick, so the stamina marker and the tag volume sit up to 3/4 frame behind his back.
- Same for a CPopupSprite whose target moves (H\PopupSprite.cpp:68-72 copies the target in Exec).
- Fix: let PlaceBackTag's SetTagPosition run every tick (keep the RefreshTag volume transform on g_playerFrame), and have CPopupSprite read *target in DrawList.

F5. CFlagMarker direction arrow — B low-med, verified.
- H\CFlagMarker.cpp:202-223 FaceCamera computes angleY/angleX from the player position and camera heading; called only from Exec0Default (:80-148); DrawListDefault :174-176 uses the cached angles.
- The arrow sits at a fixed HUD spot, so it does not swim, but it turns in 60 Hz steps while the camera turns every tick.
- Fix: call FaceCamera() at the top of the drawing passes; it has no side effects.

F6. CSprayer / CSprayMember / CSprayRing / CTagTarget world motion — B low-med, verified.
- CSprayer::WalkToNextPoint (G\CSprayer.cpp:694-713) speed += 0.0139, position += speed; TurnToNextPoint; SprayerPhases.cpp addModOrClamp 0.5 and blendWeight += 1/60.
- CSprayMember states (G\CSprayMember.cpp:329-446) addModOrClamp 0.5.
- CSprayRing::Exec0Default (G\SprayRing.cpp:55-67) radius += 1.1574.
- CTagTarget (G\CTagTarget.cpp:142) addModOrClamp 0.5.
- All are drawn from the Exec-posed state, so they judder like any unconverted NPC. The ring is the most visible because the player has to time a jump over it.
- Fix if wanted: convert CSprayRing (radius step × g_tickStep, collider and delete on g_tick60). The others belong with a general NPC conversion.

F7. Colliders of these classes reach the player on 1 tick in N — C low here, verified for the mechanism.
- CSprayer and CSprayMember bodies (type 4, mask1 0x10 / mask2 1), CSprayRing (type 6, mask1 0x40 / mask2 0x400) and CPlayerMarker boxes (mask1 8 / mask2 1) are queued on g_tick60 ticks only, so the player's sphereQuery holds their contacts only on the tick after.
- Types 4 and 6 are consumed by FindPriorityContact, which runs every tick, so the hit still registers once per 60 Hz frame as on the Xbox.
- Not a sibling of the offset bug: the bodies call setupSphereCollider once per 60 Hz frame, so their offset is a whole frame's move, and the ring writes a unit direction into offset (G\SprayRing.cpp:155-165).

F8. Sibling outside my files, next to spray_MAYBE — inferred from reading, potentially high, please verify in game.
- TakePickups() and Bump() are gated by g_playerFrame at the top of the state update (P\PlayerSkate.cpp:16-21, PlayerGrindView.cpp:31-35, PlayerAirState.cpp:47, AirborneState.cpp:16, PlayerHalfpipe.cpp:196, src\JSRF\Sound\PlayerSounds.cpp:379).
- They read sphereQuery.results, which addColliderSphereQuery (Jet2Decomp\src\JSRF\Stage\CSysColiManager.cpp:174-183) clears every tick the player sets up.
- On the g_tick60 tick those results come from the previous tick's pair test, which above 60 Hz held only converted actions' colliders. So the block that takes cans, souls, tapes and the ball appears never to see a pickup collider at 120/240/480 Hz; the contacts exist only on the tick after g_tick60, when g_playerFrame is FALSE.
- I found nothing in src\ or x64\edits.py that compensates. If pickups do work at 240 Hz, something I did not read covers it.
- Fix if confirmed: run TakePickups/Bump on the tick after g_tick60, or keep the g_tick60 pair results for the player until the next g_tick60 Exec0.

## 3. Answers to the extra questions

Q1. Spray flow.
- Once per 60 Hz frame: spray_MAYBE, FollowTagStamina, QueueTagLookup, PlaceBackTag are all under g_playerFrame in every converted state. sprayDelay, sprayCanFrames (:2708, :3006-3028), sprayHoldFrames/sprayHeldLong (P\PlayerHelpers.cpp:538-547, inside the g_tick60 block) and SprayTagTimer (60 frames) count 60 Hz frames.
- Per press / held: spray tests the held bit (`getInputMask_MAYBE() & 4`), not a press edge, and is rate-limited by sprayDelay. Nothing sprays more often and nothing is counted twice. Can counts change only in that 60 Hz block.
- Short taps: with g_playerEveryTick TRUE the mask is that tick's held state, so a tap that starts and ends between two g_tick60 ticks (under 16.7 ms) is not seen. That is the same sampling as the Xbox.
- Spray animation: sprayFrame advances 0.5 × g_playerStep (P\PlayerPartPose.cpp:1024), correct.
- Spraying while grinding past tags: the only rate effect is F2 (at most one frame of the window lost, low). ReportPaint and SprayAnimation run only inside the 60 Hz block.
- Big-tag input: there is no stick-gesture QTE in this code. Big tags are multi-mark tags sprayed mark by mark, with FollowTagOutline steering the heading along the tag. It is stateless geometry on the current position and tagOutline, called from the per-tick movement code (P\PlayerSkate.cpp:437-523, AirborneState.cpp:193/451, PlayerHalfpipe.cpp:117), so it is rate-safe. Whether the turn toward the returned yaw is scaled is in the skate code, not audited here. The stick history and stickFlicked are sampled at 60 Hz.
- CSprayer / CSprayMember tags: RefreshTags at 60 Hz, UpdateTag/CountPaintedTags at 60 Hz, consistent with the player's 60 Hz spray block.

Q2. World- or player-pinned HUD elements in these directories.
- CPlayerSprite (tag/talk prompts at the player): projects player->attachPointsWorld[2] in DrawList with the current camera — fine. I did not trace whether CPlayer refreshes attachPointsWorld every tick.
- CPopupSprite (mark overlay at a tag mark): projects in DrawList; world point copied in Exec — fine for stage tags, lags for moving targets (F4).
- CTargetSprite (stamina/back-tag marker): projects in DrawList; the source point is updated at 60 Hz (F4).
- CFlagMarker (arrow to the flag): angles cached in Exec — lags (F5).
- CAnimatedSprite (ball sprite): position read in DrawList — fine.
- CPlayerMarker mark quad under the player: cached in Exec — lags (F3).
- Lock-on point sprite of CSprayMember/CSprayer: drawn in their DrawList through g_missionGeometry->UpdatePointSprite with the current matrix; the registry position is set at 60 Hz, which matches the 60 Hz object.
- CMissionMap: own fixed camera, items projected in DrawList; no coupling to the player camera in this file. Its tag/talk/ball/target markers and path are in Mission\, not audited.
- Lock-on reticle, rival markers and CMissionWindow itself are not in these directories.

Q3. HUD animations.
- No HUD class advances state in DrawList. The only DrawList writes are scratch vertices, `saved`, CPopupSprite state = 6 (idempotent) and CTargetSprite::player.
- All counters, slides, fades and rolls step in Exec at 60 Hz, acceptable for 2D.
- The draw-advancing offenders are all in the Graffiti editor menu (F1).
- Edge detections are safe: CCanCounter (shown != cans, H\CCanCounter.cpp:74-92), CNumberCounter (restart + sound), CDigitCounter, CCounterWindow and CScoreCounter compare 60 Hz snapshots of GetPlayerWord, so per-tick changes coalesce into one event per frame as on the Xbox. CTickGauge and CFillBar are plain value-to-width.
- Not determined: whether the converted PlayerCamera pushes pulse-style window calls (StartWindowCanAnimation, SetWindowParts) every tick; that is in Event\ and Mission\.

Q4. Collider / stage queries registered here, and what they read from the player.
- CSprayMember (G\CSprayMember.cpp:452-469): registerObjectCollisions, rails via PlaceRails, 4 stage box queries (addQuery, mask 0x11F, read in UpdateKinds with TraceSphere against stage/objects only), 4 sphere colliders. bodies[i].results is never read, so nothing comes from the player's collider.
- CSprayer (G\CSprayer.cpp:323-333): registerObjectCollisions, rails, 4 sphere colliders; results never read.
- CSprayRing (G\SprayRing.cpp:137-168): one 3-sphere collider; reads only g_missionPlayer->playerPosition to aim it; results never read.
- CTagTarget: registerObjectCollisions and SetTagActive by distance to g_missionPlayer->playerPosition; no collider query.
- CPlayerMarker (H\CPlayerMarker.cpp:254-257, :264-272): up to 6 box colliders; Exec1 reads only `results->otherType == 0` of the first result (the player's parts are type 0). It does not read offset, depth or normal, so the per-tick offset bug cannot affect it. Both sides are present on the g_tick60 tick, so boxTouched updates correctly.
- None of the five reads selfOffset/otherOffset or a strength, so there is no sibling of the barrel bug in these directories.

Confidence: F1-F7 verified by reading the paths end to end, except the carrier side of F4 and the unread Exec bodies noted in the census. F8 is inferred and out of my scope. Nothing 480 Hz-specific and no category D items found; nothing in these directories is converted.
