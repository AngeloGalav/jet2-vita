/* JSRF Decompilation: JSRF/Hud/CFlagMarker.cpp
Object 0x001022C0-0x001028F5: the action CFlagMarker (vtable 0x001D1DD0, 16
slots; the exception handler 0x001898BE serves its constructor).

The state of the effect: a model that faces the camera, drawn beside the owner's
player (mode 1 also turns it up), fading in (states 0, 1, 6), waiting for the
owner's flag bit 0x20000000 (2), fading out (3, 4), and ending (5, 7).
*/

#include "CFlagMarker.hpp"
#include "../Files/Files.hpp"
#include "../Event/PlayerCamera.hpp"
#include "../Player/CPlayer.hpp"
#include "../Core/TickRate.hpp"
// Address: 0x001022C0
// Status: matching
// Makes the model (mode 0: the effect 0x78 of the kind effectKind; mode 1: 0x79 with the
// kind 0x27) and the effect object CEffectModel that tells the end in effectDone.
CFlagMarker::CFlagMarker(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId, int mode, UINT effectKind, D3DVECTOR * target) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	this->mode = mode;
	this->effectKind = effectKind;
	if (mode == 0) {
		if (target != NULL) {
			this->target.x = target->x;
			this->target.y = target->y;
			this->target.z = target->z;
		} else {
			this->target.x = 0.0f;
			this->target.y = 0.0f;
			this->target.z = 0.0f;
		}
	} else if (!CurrentFlagPosition(&this->target)) {
		this->target.x = 0.0f;
		this->target.y = 0.0f;
		this->target.z = 0.0f;
	}
	this->targetCopy.x = this->target.x;
	this->targetCopy.y = this->target.y;
	this->targetCopy.z = this->target.z;
	this->angleX = 0;
	this->angleY = 0;
	this->spares_MAYBE[0] = 0;
	this->spares_MAYBE[1] = 0;
	this->spares_MAYBE[2] = 0;
	this->spares_MAYBE[3] = 0;
	this->spares_MAYBE[4] = 0;
	this->spares_MAYBE[5] = 0;
	this->spares_MAYBE[6] = 0;
	this->spare_MAYBE = 0;
	this->origin.x = g_defaultPosition_MAYBE.x;
	this->origin.y = g_defaultPosition_MAYBE.y;
	this->origin.z = g_defaultPosition_MAYBE.z;
	this->state = 0;
	this->spare2_MAYBE = 0;
	this->effectDone = 0;
	this->effectId = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOVERLAYCHILD_MIN, eACTID_MISSIONOVERLAYCHILD_MAX);
	switch (this->mode) {
	case 0:
		this->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x78);
		new CEffectModel(this, this->effectId, (eACTFLAG)0x100, this->effectKind, &this->effectDone, 0, -1);
		break;
	case 1:
		this->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x79);
		new CEffectModel(this, this->effectId, (eACTFLAG)0x100, 0x27, &this->effectDone, 0, -1);
		break;
	}
}

// Address: 0x001026E0
// Status: matching
// CFlagMarker::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00102700
// Status: matching
// States: 0 starts (falls into 1), 1 and 6 fade in (+1/30 per frame), 2 waits for
// bit 0x20000000 of the owner's flags (mode 1) and starts the effect fading in,
// 3 and 4 fade out, 5 waits for the bit to be cleared, 7 deletes when the effect
// is done. Every path ends by turning the model (FaceCamera).
void CFlagMarker::Exec0Default() {
	TICK_EVERY(this);
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	if (this->mode == 1) {
		CurrentFlagPosition(&this->target);
	}
	switch (this->state) {
	case 0:
		this->alpha = 0.0f;
		this->state = 1;
	case 1:
	case 6:
		this->alpha += (1.0f / 30.0f) * g_step;
		if (this->alpha >= 1.0f) {
			this->alpha = 1.0f;
			this->state = 2;
			FaceCamera();
			return;
		}
		break;
	case 2:
		if (this->mode == 1 && owner != NULL && (owner->windowFlags & 0x20000000)) {
			this->state = 4;
			CEffectModel * effect = (CEffectModel *)g_lpActMan->GetAction(this->effectId);
			if (effect != NULL) {
				effect->SetFlagBits(0x20000000, TRUE);
				FaceCamera();
				return;
			}
		}
		break;
	case 3:
		this->alpha -= (1.0f / 30.0f) * g_step;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
			this->state = 7;
			FaceCamera();
			return;
		}
		break;
	case 4:
		this->alpha -= (1.0f / 30.0f) * g_step;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
			this->state = 5;
			FaceCamera();
			return;
		}
		break;
	case 5:
		if (this->mode == 1 && owner != NULL && !(owner->windowFlags & 0x20000000)) {
			this->state = 6;
			CEffectModel * effect = (CEffectModel *)g_lpActMan->GetAction(this->effectId);
			if (effect != NULL) {
				effect->SetFlagBits(0x20000000, FALSE);
				effect->SetFlagBits(0x10000000, TRUE);
				FaceCamera();
				return;
			}
		}
		break;
	case 7:
		if (this->effectDone != 0) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
		break;
	}
	FaceCamera();
}

// 0x001026E0 is the scalar deleting destructor (slot 0), generated here.

// Address: 0x00102480
// Status: matching
CFlagMarker::~CFlagMarker() {
}

// Address: 0x00102490
// Status: matching
// Passes 0, 3, 5 and 8 draw the model, at 32 right and 12 above the origin, turned
// by the two angles (the second only in mode 1), with the alpha as its own alpha
// while it is below 1; pass 7 sorts the action in front.
void CFlagMarker::DrawListDefault(unsigned phase) {
	switch (phase) {
	case 0:
	case 3:
	case 5:
	case 8:
		if (this->alpha > 0.0f) {
			g_pMGameGLInterface->SetDepthBias(-24.9f);
			PushIdentityMatrix();
			SetTranslateTransformedCoord((float *)&this->origin);
			TranslateX(32.0f);
			TranslateY(-12.0f);
			RotateY(this->angleY);
			if (this->mode == 1) {
				RotateX(this->angleX);
			}
			if (this->sprite != NULL) {
				if (this->alpha < 1.0f) {
					this->sprite->alphaOverride = this->alpha;
				}
				this->sprite->Draw(NULL, 0.0f);
				if (this->alpha < 1.0f) {
					this->sprite->alphaOverride = 1.0f;
				}
			}
			PopMatrix();
			g_pMGameGLInterface->SetDepthBias(0.0f);
		}
		break;
	case 7:
		this->m_fZ = 0.9f;
		break;
	}
}

// Address: 0x001025B0
// Status: matching
// Turns the model to face the camera of the owner's player: angleY from the
// direction from the player to the target minus the heading of the camera, and
// in mode 1 angleX from the height.
void CFlagMarker::FaceCamera() {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	if (owner != NULL) {
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(owner->cameraId);
		if (camera != NULL && camera->m_lpParent != NULL) {
			CPlayer * parent = (CPlayer *)camera->m_lpParent;
			D3DVECTOR delta;
			delta.x = this->target.x - parent->position.x;
			delta.y = this->target.y - parent->position.y;
			delta.z = this->target.z - parent->position.z;
			this->angleY = ATan(delta.x, delta.z);
			this->angleY -= ATan(camera->target.x - camera->pos.x, camera->target.z - camera->pos.z);
			if (this->mode == 1) {
				D3DVECTOR flat;
				flat.x = delta.x;
				flat.y = 0.0f;
				flat.z = delta.z;
				float length = vNorm(&flat);
				this->angleX = ATan(-delta.y, length);
			}
		}
	}
}

// Address: 0x001026B0
// Status: matching
// Starts the fade out and tells the effect to end (kind 6).
void CFlagMarker::StartFadeOut() {
	this->state = 3;
	CEffectModel * effect = (CEffectModel *)g_lpActMan->GetAction(this->effectId);
	if (effect != NULL) {
		effect->SetState(6);
	}
}
