/* JSRF Decompilation: JSRF/Effect/CScatterEffect_MAYBE.cpp
Object 0x000C2010-0x000C23CF: the effect class CScatterEffectFx_MAYBE (vtable 0x001CDC60), which derives from CScatterEffect_MAYBE
(ScatterEffect).
*/

#include "CScatterEffect_MAYBE.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Core/TickRate.hpp"

float __cdecl fmin(float x, float y);
float __cdecl fmax(float x, float y);

// Address: 0x000C2010
// Status: matching
CScatterEffectFx_MAYBE::CScatterEffectFx_MAYBE(BYTE * record)
	: CScatterEffect_MAYBE(record) {
}

// Address: 0x000C2030
// Status: matching
CScatterEffectFx_MAYBE::~CScatterEffectFx_MAYBE() {
	CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (manager != NULL) {
		manager->DeleteEffect(this->handle);
	}
}

// Address: 0x000C20A0
// Status: matching
void CScatterEffectFx_MAYBE::TryStart() {
	// once a frame: the test takes a random number
	if (!g_frame) {
		return;
	}
	if (this->state > 1 && this->state != 6) {
		if (this->IsTriggered()) {
			this->state = 5;
		}
	}
}

// Address: 0x000C20D0
// Status: matching
// State 5: starts the animation, turns the direction by the angles and makes the effect.
void CScatterEffectFx_MAYBE::State5() {
	this->frame = 0.0f;
	this->state = 6;
	this->animation = g_playerSnapshot->sharedAnimations[3];
	this->speed = 0.6944444f;
	g_missionGeometry->DirectionFromAngles(&this->angles.x, &this->direction.x);
	CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (manager != NULL) {
		int effect = (this->kind == 0x21) + 0x5C;
		PaddedVector inverse;
		vInverse(&inverse, &this->direction);
		this->handle = manager->CreateEffect(effect, &this->position, &inverse);
		if (!IsSoundOfBankPlaying(0x34, g_effectSounds[this->kind].soundID)) {
			playSound(eSFXFILE_SE_STG01_2, g_effectSounds[this->kind].soundID, &this->position);
		}
	} else {
		this->handle = -1;
	}
}

// Address: 0x000C21B0
// Status: matching
// State 6: moves the object and keeps its effect with it.
void CScatterEffectFx_MAYBE::State6() {
	if (!(this->flags & 1)) {
		this->state = 0;
		if (this->handle != -1) {
			CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (manager != NULL) {
				manager->DeleteEffect(this->handle);
				this->handle = -1;
			}
		}
		return;
	}
	this->vy += 0.1388889f * g_step;
	if (this->vy >= 0.9259259f) {
		this->vy = 0.9259259f;
	}
	this->position.x = this->speed * this->direction.x * g_step + this->position.x;
	this->position.y = this->vy * g_step + this->position.y;
	this->position.z = this->direction.z * this->speed * g_step + this->position.z;
	this->StepFrame(this->animation, &this->frame);
	if (this->handle != -1) {
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager != NULL) {
			manager->SetDirection(this->handle, &this->position);
			PaddedVector inverse;
			vInverse(&inverse, &this->direction);
			manager->SetNormal(this->handle, &inverse);
		}
	}
}

// Address: 0x000C22C0
// Status: matching
// Whether the nearest player is close enough, in front of the object and
// quick enough (a player standing within 12 always counts).
BOOL CScatterEffectFx_MAYBE::IsTriggered() {
	float strength = g_playerSnapshot->speeds[this->nearest];
	if (strength == 0.0f) {
		return FALSE;
	}
	if (!(this->distance > 12.0f)) {
		return TRUE;
	}
	PaddedVector toObject;
	vDiff(&toObject, &this->position, &g_playerSnapshot->positions[this->nearest]);
	vNormalized(&toObject, &toObject);
	double distance = this->distance;
	if (distance > (g_playerSnapshot->random.get() + 0.3f) * strength * 30.0) {
		return FALSE;
	}
	if (vDot(&toObject, (D3DVECTOR *)g_playerSnapshot->directions[this->nearest]) < 0.866f) {
		return FALSE;
	}
	vVecProd(&toObject, &toObject, (D3DVECTOR *)g_playerSnapshot->directions[this->nearest]);
	this->nearestSide = toObject.y;
	return TRUE;
}

// Address: 0x000C23B0
// Status: matching
// CScatterEffectFx_MAYBE::`scalar_deleting_destructor', generated with the vtable.
