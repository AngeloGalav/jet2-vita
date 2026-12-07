# Audit 4: Effect (particles, ribbons, sparks, shards, cloth, shadows) and player effects

Verbatim report of the read-only audit of 2026-12-07 (nothing was built or run).

TICK-RATE AUDIT: Jet2Decomp/src/JSRF/Effect (no port overrides; nothing here is TickRateConvert'ed, so every class runs Exec on g_tick60 only and DrawList every tick). Paths below are under C:\Users\daniel\Desktop\Jet2PC\Jet2Decomp\src\JSRF\Effect\ unless given in full. Player-side effect classes (Jet2Decomp/src/JSRF/Player/PlayerEffects.cpp) are included because question 1 needs them.

## 1. Census

- CParticleSystem (CParticleSystem.cpp) — B + C — 60 Hz simulation; emitter position is set by 60 Hz owners; `startDelay--` lives in DrawListDefault, so delays run 4x fast at 240 Hz.
- CEffectManager (CParticleSystem.cpp, CEffectManager.hpp) — A — waits for the file, plain setters (SetDirection/SetNormal/SetBlend/RestartEffect), no time state.
- CRibbonTrail (RibbonTrail.cpp; the player's ribbonA/ribbonB/ballRibbon and the ball's) — A, B low — head point is rewritten from the player's draw every drawn tick; the ring advances at 60 Hz as on the Xbox.
- CRibbon (CRibbon.cpp; boss ribbon fed by CEffectSequence) — B low + C low — 60 Hz fade and animation; DrawListFreezeCam advances `frame` per draw.
- CMotionTrail / CMotionTrailStrip (CMotionTrail.cpp; enemy beam towards the player) — B low — grows one 1.62-unit point per 60 Hz frame; hazard colliders registered on 60 Hz ticks only.
- CTrailEffect (CTrailEffect.cpp, TrailEffectExec.cpp; CStopWalker's shot) — B low — 60 Hz emit toggle, counter and motion; draw has no state.
- CFlickerEffect (CFlickerEffect.cpp) — B low — 60 Hz animation, flicker and spin; hazard collider on 60 Hz ticks only.
- CPlacedEffect (CPlacedEffect.cpp) — B low + C low — 60 Hz animation; DrawListFreezeCam advances `frame` per draw.
- CFlyingPiece (FlyingPiece.cpp) — B low — debris moves and spins in 60 Hz steps; stage queries only, no player coupling.
- CSparks (SparksUpdate.cpp; knockable stage objects) — C high + B low — launch velocity comes from the player's collider `otherOffset` (sibling of the known bug).
- CShards (ShardsUpdate.cpp) — C high + B low — same, with a `n > 0.1f` threshold on the player's per-tick offset.
- CStageHitEffect (CStageHitEffect.cpp) — C low — `vNorm(otherOffset) > 0.01f` against the player's per-tick offset.
- CClothStageObject + CClothGrid_MAYBE (CClothStageObject.cpp, ClothGrid_MAYBE.cpp) — B low — cloth steps at 60 Hz; uses the contact normal and depth, not the offset.
- CEffectList + CScatterEffect_MAYBE / Fx / Plain (CEffectList.cpp, ScatterEffect.cpp, CScatterEffect_MAYBE.cpp; scattering crowd/birds) — B low — 60 Hz motion; reads g_playerSnapshot speeds (= player->speedForwards, per-frame units), positions and directions, so no unit mismatch.
- CEffectBody (CEffectBody.cpp; CFlock boss body, a mission component run by its owner) — B low — 60 Hz pose, probes and attached effects; Draw has only an idempotent one-shot (`releasePoint`).
- CEffectSequence (CEffectSequence.cpp; its state machine) — A/B low — 60 Hz counters and animation, nothing in draw.
- CLensFlare (CLensFlare.cpp) — A — fade and occlusion at 60 Hz; view matrix and projection are rebuilt per draw; the sun sits 1000 units away, so 60 Hz camera sampling is invisible (drawStyle is always 0).
- CSunFlareSpawner (CLensFlare.cpp) — A — constructor only.
- CLightingAction (CLightingAction.cpp) — A — light direction transformed per draw from a constant.
- LightStack / g_lightStack (LightStack.cpp, FixedLightDirections.cpp) — A — per-draw stack, no time state.
- CShadowVolumes + CPathThrower_MAYBE::Exec1Default (ShadowVolumes.cpp) — A/B low — draw hook that re-draws the player (phases 0xF/0x10) at its current pose; the volume matrix and length come from the 60 Hz enemy.
- CEffectModel (EffectModel.cpp; menu/clear-screen models drawn in an identity matrix) — B low — fades and frames at 60 Hz, draw is pure.
- EffectModels.cpp, EffectTables.cpp, EffectView.cpp (FileManager effect/stageobj loading) — A — loading only.
- SkinShaders.cpp (CSaveMenu::InputMenu, GraphicsSettings, CMusashi::CreateShaders, CSkinProgress draws) — A — no time state.
- Player-side, PlayerEffects.cpp:
  - CPlayerEffects — B high — emitters follow the player at 60 Hz only.
  - CWindEffect — B med — same, at attach point 11.
  - CPickupEffect — B med — same, at an attach point.
  - CSkateRibbon / CSkateRibbonAlt_MAYBE — B med — ground strip head sampled at 60 Hz.
  - CFadingRibbon / CFadingRibbonAlt_MAYBE — A — static copy, 60 Hz fade.

## 2. B/C findings

**F1. CSparks and CShards are knocked 4x weaker at 240 Hz (8x at 480) — C, high, verified.**
- SparksUpdate.cpp:349-391 (states 3/8) and 452-505 (state 1); ShardsUpdate.cpp:258-303.
- `n = vNorm(&hit->otherOffset)` is the player's collider-part offset, filled at Jet2Decomp/src/JSRF/Stage/CSysColiManager.cpp:1794/1815 and following from `parts[].offset`. On the 60 Hz tick that is one tick's move.
- Everything is derived from n: `velocity.x/z = n * normal * -2`, `velocity.y = n*0.5 / n*0.7 / n`, `hitSpeed_MAYBE = n*0.7`, and `tiltsLeft_MAYBE = rint(vy/gravity*0.25)`.
- Gates: sparks need `n > 0.01f`. Shards need `n > 0.1f` (ShardsUpdate.cpp:262), so at 240 Hz the player must move more than 0.4 units/frame, at 480 Hz more than 0.8, or the shard is not launched at all.
- Fix: the player hands a whole-frame offset on the g_tick60 tick (the same fix as the known CKnockableObject bug); nothing to change in these files.

**F2. CStageHitEffect triggers later and stops earlier — C, low, verified.**
- CStageHitEffect.cpp:215 and 248: `vNorm(&hit->otherOffset) > 0.01f` starts the effect and keeps it running.
- At 240 Hz a player moving under 0.04 units/frame (0.08 at 480) no longer triggers it. The same player fix covers it.

**F3. Player-attached particle emitters lag the skater — B, high, verified end to end.**
- CPlayerEffects::Exec1Default (Jet2Decomp/src/JSRF/Player/PlayerEffects.cpp:191-320) is the only place the emitters are moved, via `keepEffect` → CEffectManager::SetDirection/SetNormal/SetBlend (CParticleSystem.cpp:956-1105). It runs on g_tick60 only.
- `player->attachPointsWorld[]` is recomputed every tick in CPlayer::UpdatePose (src/JSRF/Player/PlayerPartPose.cpp:1196-1211).
- Result: the emitter is on the skate on the 60 Hz tick and 1, 2, 3 ticks behind on the next three draws — a sawtooth of up to 3/4 of a frame's move.
- For systems with `params.localSpace == 1` the whole effect is drawn relative to `params.position` (CParticleSystem.cpp:2423), so it visibly shakes against the player. For world-space systems only the spawn point lags.
- Not determined: which player effect kinds are local-space; that is in the effect data files.
- Same pattern: CWindEffect::Exec1Default (PlayerEffects.cpp:372-431) and CPickupEffect::Exec0Default (1110-1124).
- Fix: TickRateConvert CPlayerEffects, CWindEffect and CPickupEffect. Their Exec bodies hold no counters, timers or RNG — only level tests and idempotent setters/transitions — so they can run every tick unchanged. Particle simulation stays at 60 Hz.

**F4. CSkateRibbon / CSkateRibbonAlt ground strips lag the skates — B, med, verified.**
- PlayerEffects.cpp:485-562 and 732-808: the strip head `segments[i][0]` is sampled from attachPointsWorld in Exec1Default at 60 Hz, so it trails the skates by 0-3 ticks during boost-skate and in movement state 4.
- Fix: convert the classes; on non-60 ticks only rewrite `segments[i][0].a/.b` (and the two SetDirection/SetNormal calls). Keep the shift, `counts[i]++`, the alpha set and the CFadingRibbon spawn under g_tick60.

**F5. CParticleSystem `startDelay` is counted in draw calls — C, med/low.**
- CParticleSystem.cpp:2377-2380 decrements `startDelay` on every DrawListDefault call (verified).
- The Exec-side decrement at 1646-1649 is unreachable while delayed: `drawnSinceUpdate` stays -1 (set at 108, tested at 1643) because the draw returns before line 2401 (verified).
- So the delay is purely draw-driven: about 2 calls per 60 Hz frame on the Xbox (sort pre-pass plus draw — inferred from the phase 2/7/0xC test), 4x that at 240 Hz and 8x at 480. Staged or linked effects with a start delay fire early.
- Fix: gate the draw-side decrement with g_tick60.

**F6. Animation advanced inside DrawListFreezeCam — C, low, verified.**
- CRibbon.cpp:161 and CPlacedEffect.cpp:91: `addModOrClamp(..., 0.5f, ...)` runs in the draw (phase 0xD), so in FreezeCam mode these animate 4x fast at 240 Hz.
- Fix: gate with g_tick60 or scale by g_tickStep.

**F7. Hazard collider queries exist only on the 60 Hz tick — C, inferred.**
- Sources: CRibbon.cpp:80, CMotionTrail.cpp:156, CTrailEffect.cpp:137, CFlickerEffect.cpp:76, CEffectBody.cpp:468-472.
- The player therefore sees these contacts on 1 tick in N. That is harmless only if the player's contact handling does not treat "no contact this tick" as an event. I did not audit the player's side.

**F8. Everything else marked B low** (CMotionTrail, CTrailEffect, CFlickerEffect, CFlyingPiece, moving CSparks/CShards, cloth, scatter crowd, CEffectBody, CEffectModel, CRibbon): world objects moving or animating in 60 Hz steps under a per-tick camera. No player attachment and no unit coupling. Fix only by converting each, which is not worth it except as polish.

## 3. Extra questions

**Q1. Effects attached to or sampled from the player**

| Effect | Where it reads the player | Cadence now | At 240 Hz |
|---|---|---|---|
| Ribbons ribbonA/ribbonB (attach 15-18) and ballRibbon (attach 19); created at src/JSRF/Player/PlayerHelpers.cpp:266-311 | CRibbonTrail::AddPoint from CPlayer::DrawPlayer phase 13 (PlayerHelpers.cpp:1249-1276), using the model matrix of that draw | Head every drawn tick; ring nodes on CRibbonTrail::Exec0Default (RibbonTrail.cpp:147) at 60 Hz | Head stays on the bone, no lag, no new kinks. Points are stored in view space, as in the original. |
| Grind sparks (handles 0-3, kinds 0/3, attach 0/1, flags 1/2; 16/17) | CPlayerEffects (F3) | 60 Hz | 0-3 tick sawtooth lag |
| Slide/skate dust (10-13, kinds 8/0x1B, attach 0/1, flag 4) | CPlayerEffects | 60 Hz | same |
| Ground dust (18/19, kinds 0x19/0x1A, `player->groundPoint`) | CPlayerEffects | 60 Hz | same |
| Landing/trick puffs (4/5, 14/15, kind 2) | CPlayerEffects | 60 Hz | same |
| Boost flames (8/9, kind 6, attach 5/6, `boostTimer != 0`) | CPlayerEffects | 60 Hz | same; worst if local-space |
| Dash effect (20, kind 0x17, attach 11 + 14 forward) | CPlayerEffects | 60 Hz | same |
| Spray (6/7, kinds 10/11, attach 3 aimed along 3→4, flags 0x40/0x20) | CPlayerEffects | 60 Hz | same |
| Air-trick wind (CWindEffect, attach 11) | CWindEffect::Exec1Default | 60 Hz | same |
| Pickup/trick burst (CPickupEffect) | CPickupEffect::Exec0Default | 60 Hz | same |
| Boost ground strips (CSkateRibbon / Alt, attach 7-10 projected on groundPlane / surfacePlane) | Exec1Default | 60 Hz | head lags 0-3 ticks (F4) |
| Speed streak model (`shadowModel`, "giza") | CPlayer::DrawPlayer from `moveVector` / `streakIntensity_MAYBE`, set in UpdatePose (PlayerPartPose.cpp:1218) | per tick | fine |
| Player shadow | see Q4 | per tick | fine |

- Strengths and thresholds in CPlayerEffects use `speedForwards` (per-frame units) and the normalised `moveVector`, so there is no unit mismatch.
- `animationFlags` are level flags per animation frame, not one-tick pulses, so 60 Hz sampling does not miss them (PlayerPartPose.cpp:705, 927, 942, 1016, 1141).
- Motion trails/afterimages: none on the player. CMotionTrail is an enemy beam.

**Q2. State advanced in DrawList* (runs every tick)**
- Too fast: CParticleSystem `startDelay--` (F5); CRibbon::DrawListFreezeCam and CPlacedEffect::DrawListFreezeCam frame advance (F6).
- Benign (idempotent or set-in-draw / cleared-in-Exec at 60 Hz):
  - CParticleSystem `drawnSinceUpdate++` and the camera matrices.
  - CRibbonTrail::AddPoint.
  - Draw-set flags: CSparks/CShards `regionVisible`/`inView`/`drawn`, CStageHitEffect and CClothStageObject `drawn`/`visible`, CScatterEffect `flags`/`cameraDistance`.
  - CLensFlare::DrawListFreezeCam/UncoveredPause calling Exec0Default (sun position and queries, no counters).
  - CEffectBody::Draw `releasePoint`.
- One caveat for those flags: if HostSkipDraw skips every tick of a 60 Hz frame (GPU under 60 fps), they are not set for that frame — colliders are not registered and particles only age. This already happens at 60 Hz, so it is not tick-rate specific.
- Everything else advances in Exec (60 Hz): particles, CMotionTrail, CTrailEffect, CFlickerEffect, CFlyingPiece, CSparks, CShards, cloth, scatter, CEffectBody/Sequence, CEffectModel, CLensFlare fade.

**Q3. Colliders and queries**
- Read the player's collider offset (`otherOffset`): CSparks, CShards, CStageHitEffect (F1, F2). Nothing else in this directory does.
- Read player contacts without the offset: CClothStageObject (`otherType == 0`, normal and depth only).
- Register hazard collider queries the player meets: CRibbon, CMotionTrailStrip, CTrailEffect, CFlickerEffect, CEffectBody probes (F7). The proximity tests use `g_missionPlayer->playerPosition`.
- Stage/object box queries only, no player coupling: CFlyingPiece, CTrailEffect (segment), CScatterEffect, CLensFlare, CSparks/CShards (bounce).
- CSparks/CShards publish their own `offset = velocity` in whole-frame units (SparksUpdate.cpp:288/313, ShardsUpdate.cpp:193/208); the player reads that on the 60 Hz tick.

**Q4. Shadows and lights**
- The player's shadow is drawn by the player itself: CPlayer::DrawPlayer re-animates `model(modelIndex)` from `position`/`pose` on every draw (PlayerHelpers.cpp:1046-1052) and draws `overlayModel_MAYBE->DrawAt(model(0))` in phases 15/16 (1299-1303). It follows the per-tick pose, so there is no stepping in converted states. In movement states above 6 the player itself is 60 Hz.
- That phases 15/16 are the stencil shadow passes is inferred from ActMan's comment on the 0xC000 passes.
- CShadowVolumes::Draw (ShadowVolumes.cpp:55-120) re-draws the player in phases 0xF/0x10 inside an enemy's volume: player per tick, volume at 60 Hz.
- Lights: CLightingAction::DrawListDefault and LightStack are evaluated per draw against the current camera, with no 60 Hz data.

## Confidence
- Verified by reading the full path: F1, F2, F3, F4, F6, and the draw-only decrement in F5.
- Inferred: the "2 draw calls per frame" baseline in F5; F7's harmlessness (player side not audited); phases 15/16 being the shadow passes.
- Not determined: which player effect kinds are local-space; what `g_missionGeometry->UpdatePointSprite` (called from CEffectBody::Draw) does.
