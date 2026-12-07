/* JSRF Decompilation: JSRF/Player/PlayerEffects.cpp
Actions of the player (made by CPlayer::CPlayer or by each other), 0x000947F0-0x000973AF:
CPlayerEffects (the effects that follow the player) and CWindEffect (the wind
effect), then the skate ribbons CSkateRibbon and CSkateRibbonAlt_MAYBE with the classes
that fade a copy of one side out, CFadingRibbon and CFadingRibbonAlt_MAYBE.
Object edge: 0x94780 is the last CPlayer method (PlayerLandState); this object
starts at a constructor that stores a new vtable and calls CActBase::CActBase,
and nothing between the two calls across the edge. The object goes on past
0x973AF: the scalar deleting destructors (0x97370-0x973B0 and on), the
Exec1Default of CSkateRibbon (0x973D0, which calls the constructor 0x967E0
below it) and CSkateRibbonAlt_MAYBE (0x97870) follow the other methods, up to at least
the scalar deleting destructor 0x97C90 of CPickupEffect, whose methods
0x97190-0x9736A are written here too (its class is declared in
PlayerEffects.hpp; PlayerMovement.hpp includes it). Its
float constants sit just before the vtable 0x1CD2E0 (0x1CD2D0-0x1CD2DC).
Folded bodies. The bodies shared by several vtables are written in each
class: Exec1Event (0x96F60, six classes), DrawListEvent (0x967B0, four
classes), and Exec1Default (0x96980) and DrawListDefault (0x96F80) of
CFadingRibbon and CFadingRibbonAlt_MAYBE. Each is given its address on one copy; the
other copies carry none, and the vtables that point at
the surviving body are identical-code folds.
*/

#include "PlayerEffects.hpp"
#include "PlayerHelpers.hpp"
#include "../Effect/CShards.hpp" // CollisionPlane, DistanceToPlane
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"

float __cdecl FAbs(float x);
float __cdecl FSqrt(float x);
extern int g_texIndexPerStage[4];

// The speeds at which the grinding effects of the player start and are at full
// strength come from the graphics settings (GST_GRIND_NS and GST_GRIND_XS,
// scaled by 10000 * 4.6296295e-06), the strengths there are GST_GRIND_NR and
// GST_GRIND_XR. The original multiplies by the two constants one after the
// other; the parentheses keep VC7 from folding them into one.
#define grindSetting(setting) ((g_graphicsSettings.getGraphicsSetting(setting) * 10000.0f) * 4.6296295e-06f)

// The strength of the speed effects for a speed: GST_GRIND_NR below
// GST_GRIND_NS, GST_GRIND_XR above GST_GRIND_XS, and between the two in
// proportion, then limited to 0..1. A macro, as the original reloads the
// speed for every FAbs call; the proportion is computed in two statements
// (written as one expression, VC7 gives its two temporaries each other's
// stack slots in the first of the two expansions).
#define speedEffectStrength(strength, player) { \
	if (FAbs((player)->speedForwards) < grindSetting(eGRAPHICSSETTINGTYPE_GRIND_NS)) { \
		strength = g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_GRIND_NR); \
	} else if (FAbs((player)->speedForwards) > grindSetting(eGRAPHICSSETTINGTYPE_GRIND_XS)) { \
		strength = g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_GRIND_XR); \
	} else { \
		strength = FAbs((player)->speedForwards) - grindSetting(eGRAPHICSSETTINGTYPE_GRIND_NS); \
		strength = strength / (grindSetting(eGRAPHICSSETTINGTYPE_GRIND_XS) - grindSetting(eGRAPHICSSETTINGTYPE_GRIND_NS)); \
		strength = g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_GRIND_NR) + (g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_GRIND_XR) - g_graphicsSettings.getGraphicsSetting(eGRAPHICSSETTINGTYPE_GRIND_NR)) * strength; \
	} \
	strength = fmin(strength, 1.0f); \
	strength = fmax(strength, 0.0f); \
}

// Keeps one effect of CEffectManager in step with whether it is wanted:
// starts it (CreateEffect) the first time, shows it again after it was hidden
// (RestartEffect), moves it (SetDirection), points it (SetNormal, when dir is
// given) and scales it (SetBlend, when useScale is set); an unwanted effect
// that is shown gets hidden. A macro: the original recomputes every argument
// address at each use, where an inline function's parameters are kept in
// registers (and spill the player pointer).
// Every tick: an effect is started, shown and hidden on the frames alone (g_frame), as often as at 60 Hz; one that is
// shown is moved, pointed and scaled every tick, so it stays on the player between them.
#define keepEffect(effects, handle, active, wanted, type, position, spawnDir, dir, useScale, scale) { \
	if (wanted) { \
		if (*(handle) < 0) { \
			if (g_frame) { \
				*(handle) = (effects)->CreateEffect((type), (position), (spawnDir)); \
				*(active) = 1; \
			} \
		} else { \
			if (*(active) == 0 && g_frame) { \
				(effects)->RestartEffect(*(handle), 0); \
				*(active) = 1; \
			} \
			if (*(active) != 0) { \
				(effects)->SetDirection(*(handle), (position)); \
				if ((dir) != NULL) { \
					(effects)->SetNormal(*(handle), (dir)); \
				} \
				if (useScale) { \
					(effects)->SetBlend(*(handle), (scale)); \
				} \
			} \
		} \
	} else if (*(active) != 0 && g_frame) { \
		(effects)->RestartEffect(*(handle), 1); \
		*(active) = 0; \
	} \
}

// Constructor: no effects yet (handles -1, nothing shown).
// Address: 0x000947F0
// Status: matching
CPlayerEffects::CPlayerEffects(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) : CActBase(lpParent, ActID, ActFlag) {
	this->handles[0] = -1;
	this->handles[1] = -1;
	this->handles[2] = -1;
	this->handles[3] = -1;
	this->handles[4] = -1;
	this->handles[5] = -1;
	this->handles[6] = -1;
	this->handles[7] = -1;
	this->handles[8] = -1;
	this->handles[9] = -1;
	this->handles[10] = -1;
	this->handles[11] = -1;
	this->handles[12] = -1;
	this->handles[13] = -1;
	this->handles[14] = -1;
	this->handles[15] = -1;
	this->handles[16] = -1;
	this->handles[17] = -1;
	this->handles[18] = -1;
	this->handles[19] = -1;
	this->handles[20] = -1;
	this->active[0] = 0;
	this->active[1] = 0;
	this->active[2] = 0;
	this->active[3] = 0;
	this->active[4] = 0;
	this->active[5] = 0;
	this->active[6] = 0;
	this->active[7] = 0;
	this->active[8] = 0;
	this->active[9] = 0;
	this->active[10] = 0;
	this->active[11] = 0;
	this->active[12] = 0;
	this->active[13] = 0;
	this->active[14] = 0;
	this->active[15] = 0;
	this->active[16] = 0;
	this->active[17] = 0;
	this->active[18] = 0;
	this->active[19] = 0;
	this->active[20] = 0;
}

#define RELEASE(i) if (this->handles[i] >= 0) { effects->StopEmission(this->handles[i]); }

// Address: 0x00097370
// Status: matching
// CPlayerEffects::`scalar_deleting_destructor', generated with the vtable.

// Releases every effect that is still running, then ~CActBase.
// Address: 0x000948F0
// Status: matching
CPlayerEffects::~CPlayerEffects() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		RELEASE(0);
		RELEASE(1);
		RELEASE(2);
		RELEASE(3);
		RELEASE(4);
		RELEASE(5);
		RELEASE(6);
		RELEASE(7);
		RELEASE(8);
		RELEASE(9);
		RELEASE(10);
		RELEASE(11);
		RELEASE(12);
		RELEASE(13);
		RELEASE(14);
		RELEASE(15);
		RELEASE(16);
		RELEASE(17);
		RELEASE(18);
		RELEASE(19);
		RELEASE(20);
	}
}

#undef RELEASE

// Updates the effects that follow the player, from the state of its parent
// CPlayer: flags in getMissionFlags5Inverted() switch groups of them on, and
// CPlayer::+0xE54 says which of a group are wanted. The first groups scale
// with the speed (speedEffectStrength), the later ones with the velocity
// vector (+0xDE8, negated) and the distance between two bones.
// Each group copies the velocity into its own block-scope direction, and the
// 0x2000 group uses its own input vector: VC7 then shares their stack slots
// as the original does (strength 0x10, a temporary 0x14, velocity 0x18, the
// directions 0x24 and 0x3C, boneSpan 0x30, normal 0x48, offset 0x54) and
// schedules the copies as there. The groups whose condition is tested once
// for two effects are written as if/else with TRUE and FALSE. Normalizing the
// copy in the 0x800 and 4 groups is dead in the original too.
// Address: 0x00094AB0
// Status: matching
void CPlayerEffects::Exec1Default() {
	TICK_EVERY(this);
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player == NULL) {
		return;
	}
	if (effects == NULL) {
		return;
	}
	D3DVECTOR velocity;  // the player's velocity, negated
	D3DVECTOR boneSpan;  // from one bone position to the next
	D3DVECTOR normal;
	D3DVECTOR offset;
	float     strength;
	velocity.x = -player->moveVector.x;
	velocity.y = -player->moveVector.y;
	velocity.z = -player->moveVector.z;
	boneSpan.x = player->attachPointsWorld[4].x - player->attachPointsWorld[3].x;
	boneSpan.y = player->attachPointsWorld[4].y - player->attachPointsWorld[3].y;
	boneSpan.z = player->attachPointsWorld[4].z - player->attachPointsWorld[3].z;
	if (getMissionFlags5Inverted() & 1) {
		D3DVECTOR dir = velocity;
		if (FAbs(player->speedForwards) >= grindSetting(eGRAPHICSSETTINGTYPE_GRIND_NS)) {
			speedEffectStrength(strength, player);
			vNormalized(&dir, &dir);
			keepEffect(effects, &this->handles[0], &this->active[0], (player->animationFlags & 1) && player->grindBraking == 0, 0, &player->attachPointsWorld[0], NULL, &dir, TRUE, strength);
			keepEffect(effects, &this->handles[1], &this->active[1], (player->animationFlags & 2) && player->grindBraking == 0, 0, &player->attachPointsWorld[1], NULL, &dir, TRUE, strength);
			keepEffect(effects, &this->handles[2], &this->active[2], (player->animationFlags & 1) && player->grindBraking != 0, 3, &player->attachPointsWorld[0], NULL, &dir, TRUE, strength);
			keepEffect(effects, &this->handles[3], &this->active[3], (player->animationFlags & 2) && player->grindBraking != 0, 3, &player->attachPointsWorld[1], NULL, &dir, TRUE, strength);
		} else {
			keepEffect(effects, &this->handles[0], &this->active[0], FALSE, 0, &player->attachPointsWorld[0], NULL, &dir, TRUE, 0.0f);
			keepEffect(effects, &this->handles[1], &this->active[1], FALSE, 0, &player->attachPointsWorld[1], NULL, &dir, TRUE, 0.0f);
			keepEffect(effects, &this->handles[2], &this->active[2], FALSE, 3, &player->attachPointsWorld[0], NULL, &dir, TRUE, 0.0f);
			keepEffect(effects, &this->handles[3], &this->active[3], FALSE, 3, &player->attachPointsWorld[1], NULL, &dir, TRUE, 0.0f);
		}
	}
	if (getMissionFlags5Inverted() & 0x800) {
		D3DVECTOR dir = velocity;
		if (FAbs(player->speedForwards) >= grindSetting(eGRAPHICSSETTINGTYPE_GRIND_NS)) {
			speedEffectStrength(strength, player);
			vNormalized(&dir, &dir);
			keepEffect(effects, &this->handles[16], &this->active[16], (player->animationFlags & 0x800) != 0, 3, &player->attachPointsWorld[0], NULL, &dir, TRUE, strength);
			keepEffect(effects, &this->handles[17], &this->active[17], (player->animationFlags & 0x1000) != 0, 3, &player->attachPointsWorld[0], NULL, &dir, TRUE, strength);
		} else {
			keepEffect(effects, &this->handles[16], &this->active[16], FALSE, 3, &player->attachPointsWorld[0], NULL, &dir, TRUE, 0.0f);
			keepEffect(effects, &this->handles[17], &this->active[17], FALSE, 3, &player->attachPointsWorld[0], NULL, &dir, TRUE, 0.0f);
		}
		D3DVECTOR dir2 = velocity;
		if (FSqrt(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z) > 1.0f) {
			vNormalized(&dir2, &dir2);
			strength = player->speedForwards * 0.432f;
			strength = fmin(strength, 1.0f);
			strength = fmax(strength, 0.2f);
			keepEffect(effects, &this->handles[14], &this->active[14], (player->animationFlags & 0x200) != 0, 2, &player->attachPointsWorld[0], NULL, NULL, TRUE, strength);
			keepEffect(effects, &this->handles[15], &this->active[15], (player->animationFlags & 0x400) != 0, 2, &player->attachPointsWorld[1], NULL, NULL, TRUE, strength);
		}
	}
	if (getMissionFlags5Inverted() & 4) {
		D3DVECTOR dir2 = velocity;
		if (FSqrt(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z) > 1.0f) {
			strength = player->speedForwards * 0.432f;
			strength = fmin(strength, 1.0f);
			strength = fmax(strength, 0.2f);
			vNormalized(&dir2, &dir2);
			keepEffect(effects, &this->handles[4], &this->active[4], (player->animationFlags & 8) != 0, 2, &player->attachPointsWorld[0], NULL, NULL, TRUE, strength);
			keepEffect(effects, &this->handles[5], &this->active[5], (player->animationFlags & 0x10) != 0, 2, &player->attachPointsWorld[1], NULL, NULL, TRUE, strength);
		}
	}
	D3DVECTOR * bone = &player->attachPointsWorld[3];
	keepEffect(effects, &this->handles[6], &this->active[6], (player->animationFlags & 0x40) != 0, 10, bone, &boneSpan, &boneSpan, FALSE, 0.0f);
	keepEffect(effects, &this->handles[7], &this->active[7], (player->animationFlags & 0x20) != 0, 11, bone, &boneSpan, &boneSpan, FALSE, 0.0f);
	if (getMissionFlags5Inverted() & 0x40) {
		D3DVECTOR dir = velocity;
		vNormalized(&dir, &dir);
		keepEffect(effects, &this->handles[8], &this->active[8], player->boostTimer != 0, 6, &player->attachPointsWorld[5], NULL, &dir, TRUE, 1.0f);
		keepEffect(effects, &this->handles[9], &this->active[9], player->boostTimer != 0, 6, &player->attachPointsWorld[6], NULL, &dir, TRUE, 1.0f);
	}
	if (getMissionFlags5Inverted() & 0x10) {
		D3DVECTOR dir = velocity;
		vNormalized(&dir, &dir);
		if (player->boostTimer == 0 && (player->animationFlags & 4) && player->surfaceAttribute != 2) {
			keepEffect(effects, &this->handles[10], &this->active[10], TRUE, 8, &player->attachPointsWorld[0], NULL, &dir, TRUE, 1.0f);
			keepEffect(effects, &this->handles[11], &this->active[11], TRUE, 8, &player->attachPointsWorld[1], NULL, &dir, TRUE, 1.0f);
		} else {
			keepEffect(effects, &this->handles[10], &this->active[10], FALSE, 8, &player->attachPointsWorld[0], NULL, &dir, TRUE, 1.0f);
			keepEffect(effects, &this->handles[11], &this->active[11], FALSE, 8, &player->attachPointsWorld[1], NULL, &dir, TRUE, 1.0f);
		}
		if (player->boostTimer == 0 && (player->animationFlags & 4) && player->surfaceAttribute == 2) {
			keepEffect(effects, &this->handles[12], &this->active[12], TRUE, 0x1B, &player->attachPointsWorld[0], NULL, &dir, TRUE, 1.0f);
			keepEffect(effects, &this->handles[13], &this->active[13], TRUE, 0x1B, &player->attachPointsWorld[1], NULL, &dir, TRUE, 1.0f);
		} else {
			keepEffect(effects, &this->handles[12], &this->active[12], FALSE, 0x1B, &player->attachPointsWorld[0], NULL, &dir, TRUE, 1.0f);
			keepEffect(effects, &this->handles[13], &this->active[13], FALSE, 0x1B, &player->attachPointsWorld[1], NULL, &dir, TRUE, 1.0f);
		}
	}
	if (getMissionFlags5Inverted() & 0x1000) {
		if (FSqrt(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z) > 0.1f) {
			strength = player->speedForwards * 0.61714286f;
			strength = fmin(strength, 1.0f);
			strength = fmax(strength, 0.1f);
			keepEffect(effects, &this->handles[18], &this->active[18], player->onGround != 0 && player->groundAttribute == 1, 0x1A, &player->groundPoint, NULL, NULL, TRUE, strength);
			keepEffect(effects, &this->handles[19], &this->active[19], player->onGround != 0 && player->groundAttribute == 0, 0x19, &player->groundPoint, NULL, NULL, TRUE, strength);
		} else {
			keepEffect(effects, &this->handles[18], &this->active[18], FALSE, 0x1A, &player->groundPoint, NULL, NULL, TRUE, 0.0f);
			keepEffect(effects, &this->handles[19], &this->active[19], FALSE, 0x19, &player->groundPoint, NULL, NULL, TRUE, 0.0f);
		}
	}
	if (getMissionFlags5Inverted() & 0x2000) {
		PushIdentityMatrix();
		RotateX(player->angleX);
		RotateZ(player->angleZ);
		RotateY(player->angleY);
		D3DVECTOR forward;
		forward.x = 0.0f;
		forward.y = 0.0f;
		forward.z = 14.0f;
		TransformNormal(&offset.x, &forward.x);
		velocity.x = 0.0f;
		velocity.y = 0.0f;
		velocity.z = -1.0f;
		TransformNormal(&normal.x, &velocity.x);
		PopMatrix();
		D3DVECTOR dir;
		dir.x = player->attachPointsWorld[11].x;
		dir.y = player->attachPointsWorld[11].y;
		dir.z = player->attachPointsWorld[11].z;
		vAdd(&dir, &offset);
		keepEffect(effects, &this->handles[20], &this->active[20], (player->animationFlags & 0x4000) && player->boostTimer == 0, 0x17, &dir, &normal, &normal, FALSE, 0.0f);
	}
}

#undef keepEffect
#undef speedEffectStrength
#undef grindSetting

// Constructor: nothing playing yet.
// Address: 0x00095FC0
// Status: matching
CWindEffect::CWindEffect(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) : CActBase(lpParent, ActID, ActFlag) {
	this->playing = 0;
	this->kind = 0;
	this->variant = 0;
}

// Address: 0x00097390
// Status: matching
// CWindEffect::`scalar_deleting_destructor', generated with the vtable.

// Stops its effect, then ~CActBase.
// Address: 0x00095FF0
// Status: matching
CWindEffect::~CWindEffect() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL && this->playing != 0) {
		effects->StopEmission(this->handle);
		this->playing = 0;
	}
}

#define WIND_STATE(state, whenSet, whenClear) \
	case state: \
		if (player->mirrored != 0) { \
			id = whenSet; \
			this->variant = 1; \
		} else { \
			id = whenClear; \
			this->variant = 0; \
		} \
		break;

// Chooses the wind effect from the player's state (the parent CPlayer:
// +0xE6C selects among 12 states, each with one effect while +0xE70 is set
// and another when not) and keeps it in step with the player: started, moved
// and aimed along the player's up vector (turned by the angles at 0xCC8, 0xCCC
// and 0xCD0), stopped when the state has none; it also stops whenever the
// player's movementState is not 3.
// The original's three "kind = id" stores, one ending each branch of the
// update, are VC7's tail duplication of the one store written after the
// if/else; written in each branch, two of them merge.
// Address: 0x00096070
// Status: matching
void CWindEffect::Exec1Default() {
	TICK_EVERY(this);
	CPlayer * player = (CPlayer *)this->getParentAction();
	int id = 0;
	switch (player->currentAnimation) {
	WIND_STATE(0x1B, 1, 2)
	WIND_STATE(0x23, 3, 4)
	WIND_STATE(0x2B, 5, 6)
	WIND_STATE(0x33, 7, 8)
	WIND_STATE(0x3B, 9, 10)
	WIND_STATE(0x43, 11, 12)
	WIND_STATE(0x1C, 13, 14)
	WIND_STATE(0x24, 15, 16)
	WIND_STATE(0x2C, 17, 18)
	WIND_STATE(0x34, 19, 20)
	WIND_STATE(0x3C, 21, 22)
	WIND_STATE(0x44, 23, 24)
	}
	D3DVECTOR up;
	D3DVECTOR direction;
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;
	PushIdentityMatrix();
	RotateX(player->someAngleYZ);
	RotateZ(player->someAngleXY);
	RotateY(player->someAngleXZ + 0x8000);
	TransformNormal(&direction.x, &up.x);
	PopMatrix();
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		if (!g_frame) {
			// Between frames the effect only follows the player: it starts, changes and stops on the frames
			if (id != 0 && this->kind == id && this->playing != 0) {
				effects->SetDirection(this->handle, &player->attachPointsWorld[11]);
				effects->SetNormal(this->handle, &direction);
			}
			return;
		}
		if (id != 0) {
			if (this->kind == id) {
				if (effects->IsOver(this->handle) == 1) {
					this->playing = 0;
				} else {
					effects->SetDirection(this->handle, &player->attachPointsWorld[11]);
					effects->SetNormal(this->handle, &direction);
				}
			} else {
				if (this->playing != 0) {
					effects->StopEmission(this->handle);
				}
				if (this->variant != 0) {
					this->handle = effects->CreateEffect(4, &player->attachPointsWorld[11], &direction);
				} else {
					this->handle = effects->CreateEffect(5, &player->attachPointsWorld[11], &direction);
				}
				this->playing = 1;
			}
			this->kind = id;
		} else if (this->playing != 0) {
			effects->StopEmission(this->handle);
			this->playing = 0;
		}
		if (player->movementState != 3 && this->playing != 0) {
			effects->StopEmission(this->handle);
			this->playing = 0;
		}
	}
}

#undef WIND_STATE

// Address: 0x000963E0
// Status: matching
CSkateRibbon::CSkateRibbon(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) : CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x20);
	this->counts[0] = 0;
	this->counts[1] = 0;
	g_pMGameGLInterface->CreateBuffers(0x142, 0xF0, 0, 0, (CVertexBuffer **)&this->buffers[0]);
	g_pMGameGLInterface->CreateBuffers(0x142, 0xF0, 0, 0, (CVertexBuffer **)&this->buffers[1]);
	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 2; j++) {
			this->handles[i][j] = -1;
		}
	}
	this->sideFlags_MAYBE[0] = 0;
	this->sideFlags_MAYBE[1] = 0;
}

// CSkateRibbon::`scalar_deleting_destructor', generated with the vtable.
// Address: 0x000973B0
// Status: matching

// A copy of CFadingRibbon::Exec1Default (0x00096980) that the linker folded
// away (it has no address of its own): the vtable points at the surviving body.
void CFadingRibbonAlt_MAYBE::Exec1Default() {
	int age = this->age;
	if (age < 0x3C) {
		this->fade = age * 256 / 0x3C;
	} else {
		this->fade = 0x100;
	}
	this->age = age - 1;
	if (this->age < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
}

// The two points of the player that each side of the ribbon follows (indices of
// the player's +0xCE0 for point a and point b), and whether a side leaves a
// ribbon for each of the 0x1C values of the player's +0xE80
extern int  g_ribbonAttachIndices[2][2];
extern BYTE g_ribbonFrameFlags[2][0x1C];

// Between the frames a side that leaves a ribbon keeps its first sample on the skate, and its two effects with it:
// the head follows the player every tick. The samples behind it move up, are counted, and the effects start and
// stop, on the frames alone (one sample a 60th at any rate).
static void MoveRibbonHead(RibbonSegment * segments, D3DVECTOR * current, CollisionPlane * plane, CEffectManager * effects, int * handles) {
	D3DVECTOR projected;
	DistanceToPlane((float *)&projected, (float *)&current[0], (float *)plane);
	segments[0].a.x = plane->normal.x * 0.5f + projected.x;
	segments[0].a.y = plane->normal.y * 0.5f + projected.y;
	segments[0].a.z = plane->normal.z * 0.5f + projected.z;
	DistanceToPlane((float *)&projected, (float *)&current[1], (float *)plane);
	segments[0].b.x = plane->normal.x * 0.5f + projected.x;
	segments[0].b.y = plane->normal.y * 0.5f + projected.y;
	segments[0].b.z = plane->normal.z * 0.5f + projected.z;
	if (effects != NULL) {
		if (handles[0] >= 0) {
			D3DVECTOR dirA;
			dirA.x = segments[1].a.x - segments[0].a.x;
			dirA.y = segments[1].a.y - segments[0].a.y;
			dirA.z = segments[1].a.z - segments[0].a.z;
			effects->SetDirection(handles[0], &segments[0].a);
			effects->SetNormal(handles[0], &dirA);
		}
		if (handles[1] >= 0) {
			D3DVECTOR dirB;
			dirB.x = segments[1].b.x - segments[0].b.x;
			dirB.y = segments[1].b.y - segments[0].b.y;
			dirB.z = segments[1].b.z - segments[0].b.z;
			effects->SetDirection(handles[1], &segments[0].b);
			effects->SetNormal(handles[1], &dirB);
		}
	}
}

// Per side: while the player skates in the state that leaves a ribbon, puts the
// two points of the player (projected onto the plane at +0xE84 and lifted by
// half its normal) in front of the samples, which move up by one, and keeps the
// two effects at the head of the ribbon in step with it; a side that stops
// leaves its samples to a new CFadingRibbon, which fades them out.
// Address: 0x000973D0
// Status: matching
void CSkateRibbon::Exec1Default() {
	TICK_EVERY(this);
	CPlayer * player = (CPlayer *)this->getParentAction();
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	for (UINT i = 0; i < 2; i++) {
		for (UINT j = 0; j < 2; j++) {
			this->current[i][j].x = player->attachPointsWorld[g_ribbonAttachIndices[i][j]].x;
			this->current[i][j].y = player->attachPointsWorld[g_ribbonAttachIndices[i][j]].y;
			this->current[i][j].z = player->attachPointsWorld[g_ribbonAttachIndices[i][j]].z;
		}
	}
	for (UINT i = 0; i < 2; i++) {
		UINT kind = (UINT)player->animationFrame;
		BOOL leaves = player->movementState == 1 && player->currentAnimation == 7 && player->boostTimer > 0 && kind < 0x1C && g_ribbonFrameFlags[i][kind] != 0 && this->counts[i] < 0x78;
		if (!g_frame) {
			if (leaves && this->counts[i] > 0) {
				MoveRibbonHead(this->segments[i], this->current[i], &player->groundPlane, effects, this->handles[i]);
			}
			continue;
		}
		if (leaves) {
			CollisionPlane * plane = &player->groundPlane;
			for (UINT k = this->counts[i]; k > 0; k--) {
				this->segments[i][k].a = this->segments[i][k - 1].a;
				this->segments[i][k].b = this->segments[i][k - 1].b;
				this->alphas[i][k][0] = this->alphas[i][k - 1][0];
				this->alphas[i][k][1] = this->alphas[i][k - 1][1];
			}
			D3DVECTOR projected;
			DistanceToPlane((float *)&projected, (float *)&this->current[i][0], (float *)plane);
			this->segments[i][0].a.x = plane->normal.x * 0.5f + projected.x;
			this->segments[i][0].a.y = plane->normal.y * 0.5f + projected.y;
			this->segments[i][0].a.z = plane->normal.z * 0.5f + projected.z;
			DistanceToPlane((float *)&projected, (float *)&this->current[i][1], (float *)plane);
			this->segments[i][0].b.x = plane->normal.x * 0.5f + projected.x;
			this->segments[i][0].b.y = plane->normal.y * 0.5f + projected.y;
			this->segments[i][0].b.z = plane->normal.z * 0.5f + projected.z;
			if (effects != NULL && this->counts[i] > 1) {
				if (this->handles[i][0] < 0) {
					this->handles[i][0] = effects->CreateEffect(7, &this->segments[i][0].a, NULL);
				} else {
					D3DVECTOR dirA;
					dirA.x = this->segments[i][1].a.x - this->segments[i][0].a.x;
					dirA.y = this->segments[i][1].a.y - this->segments[i][0].a.y;
					dirA.z = this->segments[i][1].a.z - this->segments[i][0].a.z;
					effects->SetDirection(this->handles[i][0], &this->segments[i][0].a);
					effects->SetNormal(this->handles[i][0], &dirA);
				}
				if (this->handles[i][1] < 0) {
					this->handles[i][1] = effects->CreateEffect(7, &this->segments[i][0].b, NULL);
				} else {
					D3DVECTOR dirB;
					dirB.x = this->segments[i][1].b.x - this->segments[i][0].b.x;
					dirB.y = this->segments[i][1].b.y - this->segments[i][0].b.y;
					dirB.z = this->segments[i][1].b.z - this->segments[i][0].b.z;
					effects->SetDirection(this->handles[i][1], &this->segments[i][0].b);
					effects->SetNormal(this->handles[i][1], &dirB);
				}
			}
			UINT n = this->counts[i];
			if (n > 0) {
				this->alphas[i][0][1] = 0x80;
				this->alphas[i][0][0] = 0x80;
			} else {
				this->alphas[i][0][1] = 0;
				this->alphas[i][0][0] = 0;
			}
			this->counts[i] = n + 1;
		} else {
			if (effects != NULL) {
				if (this->handles[i][0] >= 0) {
					effects->StopEmission(this->handles[i][0]);
				}
				if (this->handles[i][1] >= 0) {
					effects->StopEmission(this->handles[i][1]);
				}
				this->handles[i][0] = -1;
				this->handles[i][1] = -1;
			}
			if (this->counts[i] > 1) {
				new CFadingRibbon(this, (eACTID)-1, (eACTFLAG)0, this, i);
			}
			this->counts[i] = 0;
		}
	}
}

// Releases both vertex buffers (until nothing holds them), then the effects
// that are still running, then ~CActBase.
// Address: 0x000964B0
// Status: matching
CSkateRibbon::~CSkateRibbon() {
	for (UINT i = 0; i < 2; i++) {
		while (this->buffers[i]->Release() != 0) {
		}
	}
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		for (int i = 0; i < 2; i++) {
			for (int j = 0; j < 2; j++) {
				if (this->handles[i][j] >= 0) {
					effects->StopEmission(this->handles[i][j]);
				}
			}
		}
	}
}

// Fills the vertex buffer of each side that has two samples or more with a
// strip (the two points of a sample, alpha from the table and the sample's
// index as texture coordinate), then draws the strips without texture and
// lighting.
// Address: 0x00096560
// Status: matching
void CSkateRibbon::DrawListDefault(unsigned phase) {
	if (phase == 4) {
		void * data;
		for (UINT i = 0; i < 2; i++) {
			if (this->counts[i] > 1) {
				this->buffers[i]->LockVertices((BYTE * *)&data, 0);
				for (UINT k = 0; k < this->counts[i]; k++) {
					((RibbonVertex *)data)[k * 2].position.x = this->segments[i][k].a.x;
					((RibbonVertex *)data)[k * 2].position.y = this->segments[i][k].a.y;
					((RibbonVertex *)data)[k * 2].position.z = this->segments[i][k].a.z;
					((RibbonVertex *)data)[k * 2].colour = this->alphas[i][k][0] << 24;
					((RibbonVertex *)data)[k * 2].u = (float)k;
					((RibbonVertex *)data)[k * 2].v = 0.0f;
					((RibbonVertex *)data)[k * 2 + 1].position.x = this->segments[i][k].b.x;
					((RibbonVertex *)data)[k * 2 + 1].position.y = this->segments[i][k].b.y;
					((RibbonVertex *)data)[k * 2 + 1].position.z = this->segments[i][k].b.z;
					((RibbonVertex *)data)[k * 2 + 1].colour = this->alphas[i][k][1] << 24;
					((RibbonVertex *)data)[k * 2 + 1].u = (float)k;
					((RibbonVertex *)data)[k * 2 + 1].v = 1.0f;
				}
				this->buffers[i]->UnlockVertices();
			}
		}
		if (g_texIndexPerStage[0] != -1) {
			g_texIndexPerStage[0] = -1;
			g_pMGameGLInterface->setTextureByIndex(0, -1);
		}
		if (g_texIndexPerStage[1] != -1) {
			g_texIndexPerStage[1] = -1;
			g_pMGameGLInterface->setTextureByIndex(1, -1);
		}
		if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
		g_pMGameGLInterface->SetVertexShader(0x142, 0x18);
		for (UINT i = 0; i < 2; i++) {
			if (this->counts[i] > 1) {
				this->buffers[i]->SelectVertexShader();
				this->buffers[i]->SetStreamSource(0);
				this->buffers[i]->DrawTriangleStrip(this->counts[i] * 2 - 2);
			}
		}
		if (g_lighting != 1) {
			g_lighting = 1;
			g_pMGameGLInterface->setLighting(TRUE);
		}
	}
}

// Draws like DrawListDefault while the player is in movement state 0x1B. One
// body for CSkateRibbon, CFadingRibbon, CSkateRibbonAlt_MAYBE and CFadingRibbonAlt_MAYBE (the
// linker folded the copies); only the first has an address.
// Address: 0x000967B0
// Status: matching
// Symbol: ?DrawListEvent@CSkateRibbon@@UAEXI@Z
inline void CSkateRibbon::DrawListEvent(unsigned phase) {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->DrawListDefault(phase);
	}
}

// Copies the samples of one side of the ribbon and starts to fade them out
// over 0x168 frames.
// Address: 0x000967E0
// Status: matching
CFadingRibbon::CFadingRibbon(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, CSkateRibbon * source, int side) : CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x20);
	this->count = source->counts[side];
	for (UINT i = 0; i < this->count; i++) {
		this->segments[i].a = source->segments[side][i].a;
		this->segments[i].b = source->segments[side][i].b;
		this->alphas[i][0] = source->alphas[side][i][0];
		this->alphas[i][1] = source->alphas[side][i][1];
	}
	this->age = 0x168;
	g_pMGameGLInterface->CreateBuffers(0x142, 0xF0, 0, 0, (CVertexBuffer **)&this->buffer);
}

// CFadingRibbon::`scalar_deleting_destructor', generated with the vtable.
// Address: 0x00097830
// Status: matching

// Releases the vertex buffer (until nothing holds it), then ~CActBase.
// Address: 0x00096920
// Status: matching
CFadingRibbon::~CFadingRibbon() {
	while (this->buffer->Release() != 0) {
	}
}

// Fades with the frames left: full strength (0x100) until 60 are left, then
// down to 0; deletes the action when they have run out.
// Address: 0x00096980
// Status: matching
// Symbol: ?Exec1Default@CFadingRibbon@@UAEXXZ
inline void CFadingRibbon::Exec1Default() {
	int age = this->age;
	if (age < 0x3C) {
		this->fade = age * 256 / 0x3C;
	} else {
		this->fade = 0x100;
	}
	this->age = age - 1;
	if (this->age < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
}

// Address: 0x000969E0
// Status: matching
CSkateRibbonAlt_MAYBE::CSkateRibbonAlt_MAYBE(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) : CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x20);
	this->counts[0] = 0;
	this->counts[1] = 0;
	g_pMGameGLInterface->CreateBuffers(0x142, 0xF0, 0, 0, (CVertexBuffer **)&this->buffers[0]);
	g_pMGameGLInterface->CreateBuffers(0x142, 0xF0, 0, 0, (CVertexBuffer **)&this->buffers[1]);
	for (int i = 0; i < 2; i++) {
		for (int j = 0; j < 2; j++) {
			this->handles[i][j] = -1;
		}
	}
	this->sideFlags_MAYBE[0] = 0;
	this->sideFlags_MAYBE[1] = 0;
}

// CSkateRibbonAlt_MAYBE::`scalar_deleting_destructor', generated with the vtable.
// Address: 0x00097850
// Status: matching

// Like the one of CSkateRibbon, but for movement state 4 alone, with the plane
// at +0xEA4 and effect type 9: per side, while the player is in that state,
// puts the two points of the player (projected onto the plane and lifted by
// half its normal) in front of the samples, which move up by one, and keeps
// the two effects at the head of the ribbon in step with it; a side that stops
// leaves its samples to a new CFadingRibbonAlt_MAYBE, which fades them out.
// Address: 0x00097870
// Status: matching
void CSkateRibbonAlt_MAYBE::Exec1Default() {
	TICK_EVERY(this);
	CPlayer * player = (CPlayer *)this->getParentAction();
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	for (UINT i = 0; i < 2; i++) {
		for (UINT j = 0; j < 2; j++) {
			this->current[i][j].x = player->attachPointsWorld[g_ribbonAttachIndices[i][j]].x;
			this->current[i][j].y = player->attachPointsWorld[g_ribbonAttachIndices[i][j]].y;
			this->current[i][j].z = player->attachPointsWorld[g_ribbonAttachIndices[i][j]].z;
		}
	}
	for (UINT i = 0; i < 2; i++) {
		BOOL leaves = player->movementState == 4 && this->counts[i] < 0x78;
		if (!g_frame) {
			if (leaves && this->counts[i] > 0) {
				MoveRibbonHead(this->segments[i], this->current[i], &player->surfacePlane, effects, this->handles[i]);
			}
			continue;
		}
		if (leaves) {
			CollisionPlane * plane = &player->surfacePlane;
			for (UINT k = this->counts[i]; k > 0; k--) {
				this->segments[i][k].a = this->segments[i][k - 1].a;
				this->segments[i][k].b = this->segments[i][k - 1].b;
				this->alphas[i][k][0] = this->alphas[i][k - 1][0];
				this->alphas[i][k][1] = this->alphas[i][k - 1][1];
			}
			D3DVECTOR projected;
			DistanceToPlane((float *)&projected, (float *)&this->current[i][0], (float *)plane);
			this->segments[i][0].a.x = plane->normal.x * 0.5f + projected.x;
			this->segments[i][0].a.y = plane->normal.y * 0.5f + projected.y;
			this->segments[i][0].a.z = plane->normal.z * 0.5f + projected.z;
			DistanceToPlane((float *)&projected, (float *)&this->current[i][1], (float *)plane);
			this->segments[i][0].b.x = plane->normal.x * 0.5f + projected.x;
			this->segments[i][0].b.y = plane->normal.y * 0.5f + projected.y;
			this->segments[i][0].b.z = plane->normal.z * 0.5f + projected.z;
			if (effects != NULL && this->counts[i] > 1) {
				if (this->handles[i][0] < 0) {
					this->handles[i][0] = effects->CreateEffect(9, &this->segments[i][0].a, NULL);
				} else {
					D3DVECTOR dirA;
					dirA.x = this->segments[i][1].a.x - this->segments[i][0].a.x;
					dirA.y = this->segments[i][1].a.y - this->segments[i][0].a.y;
					dirA.z = this->segments[i][1].a.z - this->segments[i][0].a.z;
					effects->SetDirection(this->handles[i][0], &this->segments[i][0].a);
					effects->SetNormal(this->handles[i][0], &dirA);
				}
				if (this->handles[i][1] < 0) {
					this->handles[i][1] = effects->CreateEffect(9, &this->segments[i][0].b, NULL);
				} else {
					D3DVECTOR dirB;
					dirB.x = this->segments[i][1].b.x - this->segments[i][0].b.x;
					dirB.y = this->segments[i][1].b.y - this->segments[i][0].b.y;
					dirB.z = this->segments[i][1].b.z - this->segments[i][0].b.z;
					effects->SetDirection(this->handles[i][1], &this->segments[i][0].b);
					effects->SetNormal(this->handles[i][1], &dirB);
				}
			}
			UINT n = this->counts[i];
			if (n > 0) {
				this->alphas[i][0][1] = 0x80;
				this->alphas[i][0][0] = 0x80;
			} else {
				this->alphas[i][0][1] = 0;
				this->alphas[i][0][0] = 0;
			}
			this->counts[i] = n + 1;
		} else {
			if (effects != NULL) {
				if (this->handles[i][0] >= 0) {
					effects->StopEmission(this->handles[i][0]);
				}
				if (this->handles[i][1] >= 0) {
					effects->StopEmission(this->handles[i][1]);
				}
				this->handles[i][0] = -1;
				this->handles[i][1] = -1;
			}
			if (this->counts[i] > 1) {
				new CFadingRibbonAlt_MAYBE(this, (eACTID)-1, (eACTFLAG)0, this, i);
			}
			this->counts[i] = 0;
		}
	}
}

// Releases both vertex buffers (until nothing holds them), then the effects
// that are still running, then ~CActBase.
// Address: 0x00096AB0
// Status: matching
CSkateRibbonAlt_MAYBE::~CSkateRibbonAlt_MAYBE() {
	for (UINT i = 0; i < 2; i++) {
		while (this->buffers[i]->Release() != 0) {
		}
	}
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		for (int i = 0; i < 2; i++) {
			for (int j = 0; j < 2; j++) {
				if (this->handles[i][j] >= 0) {
					effects->StopEmission(this->handles[i][j]);
				}
			}
		}
	}
}

// Fills the vertex buffer of each side that has two samples or more with a
// strip (the two points of a sample, alpha from the table and the sample's
// index as texture coordinate), then draws the strips without texture and
// lighting.
// Address: 0x00096B60
// Status: matching
void CSkateRibbonAlt_MAYBE::DrawListDefault(unsigned phase) {
	if (phase == 4) {
		void * data;
		for (UINT i = 0; i < 2; i++) {
			if (this->counts[i] > 1) {
				this->buffers[i]->LockVertices((BYTE * *)&data, 0);
				for (UINT k = 0; k < this->counts[i]; k++) {
					((RibbonVertex *)data)[k * 2].position.x = this->segments[i][k].a.x;
					((RibbonVertex *)data)[k * 2].position.y = this->segments[i][k].a.y;
					((RibbonVertex *)data)[k * 2].position.z = this->segments[i][k].a.z;
					((RibbonVertex *)data)[k * 2].colour = this->alphas[i][k][0] << 24;
					((RibbonVertex *)data)[k * 2].u = (float)k;
					((RibbonVertex *)data)[k * 2].v = 0.0f;
					((RibbonVertex *)data)[k * 2 + 1].position.x = this->segments[i][k].b.x;
					((RibbonVertex *)data)[k * 2 + 1].position.y = this->segments[i][k].b.y;
					((RibbonVertex *)data)[k * 2 + 1].position.z = this->segments[i][k].b.z;
					((RibbonVertex *)data)[k * 2 + 1].colour = this->alphas[i][k][1] << 24;
					((RibbonVertex *)data)[k * 2 + 1].u = (float)k;
					((RibbonVertex *)data)[k * 2 + 1].v = 1.0f;
				}
				this->buffers[i]->UnlockVertices();
			}
		}
		if (g_texIndexPerStage[0] != -1) {
			g_texIndexPerStage[0] = -1;
			g_pMGameGLInterface->setTextureByIndex(0, -1);
		}
		if (g_texIndexPerStage[1] != -1) {
			g_texIndexPerStage[1] = -1;
			g_pMGameGLInterface->setTextureByIndex(1, -1);
		}
		if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
		g_pMGameGLInterface->SetVertexShader(0x142, 0x18);
		g_pMGameGLInterface->setMaterial(7);
		for (UINT i = 0; i < 2; i++) {
			if (this->counts[i] > 1) {
				this->buffers[i]->SelectVertexShader();
				this->buffers[i]->SetStreamSource(0);
				this->buffers[i]->DrawTriangleStrip(this->counts[i] * 2 - 2);
			}
		}
		if (g_lighting != 1) {
			g_lighting = 1;
			g_pMGameGLInterface->setLighting(TRUE);
		}
	}
}

// Copies the samples of one side of the ribbon and starts to fade them out
// over 0x168 frames.
// Address: 0x00096DC0
// Status: matching
CFadingRibbonAlt_MAYBE::CFadingRibbonAlt_MAYBE(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, CSkateRibbonAlt_MAYBE * source, int side) : CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x20);
	this->count = source->counts[side];
	for (UINT i = 0; i < this->count; i++) {
		this->segments[i].a = source->segments[side][i].a;
		this->segments[i].b = source->segments[side][i].b;
		this->alphas[i][0] = source->alphas[side][i][0];
		this->alphas[i][1] = source->alphas[side][i][1];
	}
	this->age = 0x168;
	g_pMGameGLInterface->CreateBuffers(0x142, 0xF0, 0, 0, (CVertexBuffer **)&this->buffer);
}

// CFadingRibbonAlt_MAYBE::`scalar_deleting_destructor', generated with the vtable.
// Address: 0x00097C70
// Status: matching

// Releases the vertex buffer (until nothing holds it), then ~CActBase.
// Address: 0x00096F00
// Status: matching
CFadingRibbonAlt_MAYBE::~CFadingRibbonAlt_MAYBE() {
	while (this->buffer->Release() != 0) {
	}
}

// Address: 0x00096F60
// Status: matching
// Symbol: ?Exec1Event@CPlayerEffects@@UAEXXZ
// Slot 5, one body for CPlayerEffects, CWindEffect, CSkateRibbon, CFadingRibbon,
// CSkateRibbonAlt_MAYBE and CFadingRibbonAlt_MAYBE (the linker folded the copies, so this is the
// only one): runs Exec1Default while the player is in movement state 0x1B.
inline void CPlayerEffects::Exec1Event() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->Exec1Default();
	}
}

// Copies of CPlayerEffects::Exec1Event (0x00096F60), CSkateRibbon::DrawListEvent
// (0x000967B0) and CFadingRibbon::DrawListDefault (0x00096F80) that the linker
// folded away (they have no address of their own): the vtables point at the
// surviving bodies.
void CFadingRibbon::Exec1Event() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->Exec1Default();
	}
}

inline void CFadingRibbon::DrawListEvent(unsigned phase) {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->DrawListDefault(phase);
	}
}

// Fills the vertex buffer with a strip like CSkateRibbon::DrawListDefault,
// but the alpha of each point is scaled by the fade, and draws it.
// Address: 0x00096F80
// Status: matching
// Symbol: ?DrawListDefault@CFadingRibbon@@UAEXI@Z
inline void CFadingRibbon::DrawListDefault(unsigned phase) {
	if (phase == 4) {
		void * data;
		if (this->count > 1) {
			this->buffer->LockVertices((BYTE * *)&data, 0);
			for (UINT k = 0; k < this->count; k++) {
				((RibbonVertex *)data)[k * 2].position.x = this->segments[k].a.x;
				((RibbonVertex *)data)[k * 2].position.y = this->segments[k].a.y;
				((RibbonVertex *)data)[k * 2].position.z = this->segments[k].a.z;
				((RibbonVertex *)data)[k * 2].colour = ((this->alphas[k][0] * this->fade) >> 8) << 24;
				((RibbonVertex *)data)[k * 2].u = (float)k;
				((RibbonVertex *)data)[k * 2].v = 0.0f;
				((RibbonVertex *)data)[k * 2 + 1].position.x = this->segments[k].b.x;
				((RibbonVertex *)data)[k * 2 + 1].position.y = this->segments[k].b.y;
				((RibbonVertex *)data)[k * 2 + 1].position.z = this->segments[k].b.z;
				((RibbonVertex *)data)[k * 2 + 1].colour = ((this->alphas[k][1] * this->fade) >> 8) << 24;
				((RibbonVertex *)data)[k * 2 + 1].u = (float)k;
				((RibbonVertex *)data)[k * 2 + 1].v = 1.0f;
			}
			this->buffer->UnlockVertices();
		}
		if (g_texIndexPerStage[0] != -1) {
			g_texIndexPerStage[0] = -1;
			g_pMGameGLInterface->setTextureByIndex(0, -1);
		}
		if (g_texIndexPerStage[1] != -1) {
			g_texIndexPerStage[1] = -1;
			g_pMGameGLInterface->setTextureByIndex(1, -1);
		}
		if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
		g_pMGameGLInterface->SetVertexShader(0x142, 0x18);
		this->buffer->SelectVertexShader();
		this->buffer->SetStreamSource(0);
		this->buffer->DrawTriangleStrip(this->count * 2 - 2);
		if (g_lighting != 1) {
			g_lighting = 1;
			g_pMGameGLInterface->setLighting(TRUE);
		}
	}
}

void CSkateRibbonAlt_MAYBE::Exec1Event() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->Exec1Default();
	}
}

void CSkateRibbon::Exec1Event() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->Exec1Default();
	}
}

void CFadingRibbonAlt_MAYBE::Exec1Event() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->Exec1Default();
	}
}

inline void CSkateRibbonAlt_MAYBE::DrawListEvent(unsigned phase) {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->DrawListDefault(phase);
	}
}

inline void CFadingRibbonAlt_MAYBE::DrawListDefault(unsigned phase) {
	if (phase == 4) {
		void * data;
		if (this->count > 1) {
			this->buffer->LockVertices((BYTE * *)&data, 0);
			for (UINT k = 0; k < this->count; k++) {
				((RibbonVertex *)data)[k * 2].position.x = this->segments[k].a.x;
				((RibbonVertex *)data)[k * 2].position.y = this->segments[k].a.y;
				((RibbonVertex *)data)[k * 2].position.z = this->segments[k].a.z;
				((RibbonVertex *)data)[k * 2].colour = ((this->alphas[k][0] * this->fade) >> 8) << 24;
				((RibbonVertex *)data)[k * 2].u = (float)k;
				((RibbonVertex *)data)[k * 2].v = 0.0f;
				((RibbonVertex *)data)[k * 2 + 1].position.x = this->segments[k].b.x;
				((RibbonVertex *)data)[k * 2 + 1].position.y = this->segments[k].b.y;
				((RibbonVertex *)data)[k * 2 + 1].position.z = this->segments[k].b.z;
				((RibbonVertex *)data)[k * 2 + 1].colour = ((this->alphas[k][1] * this->fade) >> 8) << 24;
				((RibbonVertex *)data)[k * 2 + 1].u = (float)k;
				((RibbonVertex *)data)[k * 2 + 1].v = 1.0f;
			}
			this->buffer->UnlockVertices();
		}
		if (g_texIndexPerStage[0] != -1) {
			g_texIndexPerStage[0] = -1;
			g_pMGameGLInterface->setTextureByIndex(0, -1);
		}
		if (g_texIndexPerStage[1] != -1) {
			g_texIndexPerStage[1] = -1;
			g_pMGameGLInterface->setTextureByIndex(1, -1);
		}
		if (g_lighting != 0) {
			g_lighting = 0;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
		g_pMGameGLInterface->SetVertexShader(0x142, 0x18);
		this->buffer->SelectVertexShader();
		this->buffer->SetStreamSource(0);
		this->buffer->DrawTriangleStrip(this->count * 2 - 2);
		if (g_lighting != 1) {
			g_lighting = 1;
			g_pMGameGLInterface->setLighting(TRUE);
		}
	}
}

inline void CFadingRibbonAlt_MAYBE::DrawListEvent(unsigned phase) {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->DrawListDefault(phase);
	}
}

// Address: 0x00097190
// Status: matching
CPickupEffect::CPickupEffect(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, int type, int point) : CActBase(lpParent, ActID, Flags) {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	CPlayer * player = (CPlayer *)this->getParentAction();
	this->type = type;
	if (player != NULL && effects != NULL) {
		this->point = point;
		if (type == 0x12) {
			this->handle = effects->CreateEffect(0x12, &player->attachPointsWorld[point], &player->upDirection);
		} else {
			this->handle = effects->CreateEffect(type, &player->attachPointsWorld[point], NULL);
		}
	}
}

// CPickupEffect::`scalar_deleting_destructor', generated with the vtable.
// Address: 0x00097C90
// Status: matching

// Address: 0x00097250
// Status: matching
CPickupEffect::~CPickupEffect() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL && this->handle >= 0) {
		effects->StopEmission(this->handle);
	}
}

// Address: 0x000972C0
// Status: matching
void CPickupEffect::Exec0Default() {
	TICK_EVERY(this);
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player != NULL && effects != NULL) {
		if (effects->IsOver(this->handle) == 1) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		} else {
			effects->SetDirection(this->handle, &player->attachPointsWorld[this->point]);
			if (this->type == 0x12) {
				effects->SetNormal(this->handle, &player->upDirection);
			}
		}
	}
}

// CWindEffect's copy of CPlayerEffects::Exec1Event (0x00096F60), folded away as
// the others are.
void CWindEffect::Exec1Event() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->Exec1Default();
	}
}

// Address: 0x00097350
// Status: matching
// Symbol: ?Exec0Event@CPickupEffect@@UAEXXZ
inline void CPickupEffect::Exec0Event() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	if (player->movementState == 0x1B) {
		this->Exec0Default();
	}
}

// Address: 0x0020E41C
int g_ribbonAttachIndices[2][2] = { { 8, 7 }, { 9, 0xa } };

// Address: 0x0020E42C
BYTE g_ribbonFrameFlags[2][0x1C] = { { 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, { 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } };
