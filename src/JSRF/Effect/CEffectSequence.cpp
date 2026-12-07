/* JSRF Decompilation: JSRF/Effect/CEffectSequence.cpp
Object 0x000F2090-0x000F37AC: the state machine CEffectSequence (vtable
0x001CF040, 0xAC bytes) of the mission object, derived from CMissionMachine_MAYBE
(MissionMachine).
*/

#include "CEffectSequence.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// The states by number
// Address: 0x0021B0F0
static EffectSequenceState g_effectSequenceStates[32] = {
	&CEffectSequence::State0,
	&CEffectSequence::State1,
	&CEffectSequence::State2,
	&CEffectSequence::State3,
	&CEffectSequence::State4,
	&CEffectSequence::State5,
	&CEffectSequence::State6,
	&CEffectSequence::State7,
	&CEffectSequence::State8,
	&CEffectSequence::State9,
	&CEffectSequence::State10,
	&CEffectSequence::State11,
	&CEffectSequence::State12,
	&CEffectSequence::State13,
	&CEffectSequence::State14,
	&CEffectSequence::State15,
	&CEffectSequence::State16,
	&CEffectSequence::State17,
	&CEffectSequence::State18,
	&CEffectSequence::State19,
	&CEffectSequence::State20,
	&CEffectSequence::State21,
	&CEffectSequence::State22,
	&CEffectSequence::State23,
	&CEffectSequence::State24,
	&CEffectSequence::State25,
	&CEffectSequence::State26,
	&CEffectSequence::State27,
	&CEffectSequence::State28,
	&CEffectSequence::State29,
	&CEffectSequence::State30,
	&CEffectSequence::State31
};

// The places (on the bones of the model) of the effects, the bones, and the
// orders in which the effects run
// Address: 0x0021B170
static D3DVECTOR g_ribbonPlace = { 0.0f, 71.229f, 56.9943f };
// Address: 0x0021B17C
static int g_ribbonParts[4] = { 0x12, 0x14, 5, 7 };
// Address: 0x0021B18C
static D3DVECTOR g_shotEffectPlace = { 0.0f, 22.3439f, -82.3802f };
// Address: 0x0021B198
static D3DVECTOR g_shotOrigin = { -9.0f, 0.0f, -80.0f };
// Address: 0x0021B1A4
static int g_shotParts[2] = { 0x15, 8 };
// Address: 0x0021B1AC
static D3DVECTOR g_effectPlaceFirst = { 0.0f, 40.6981f, 70.4582f };
// Address: 0x0021B1B8
static D3DVECTOR g_effectPlaceSecond = { 0.0f, 48.7832f, 61.8721f };
// Address: 0x0021B1C4
static D3DVECTOR g_effectPlaceThird = { 0.0f, 71.229f, 56.9943f };
// Address: 0x0021B1D0
static int g_effectParts[4] = { 0x12, 0x14, 5, 7 };
// Address: 0x0021B1E0
static D3DVECTOR g_animationSoundPlace = { 0.0f, 0.0f, -80.0f };
// Address: 0x0021B1EC
static int g_animationParts[2] = { 0x15, 8 };
// Address: 0x0021B1F4
static int g_pairNextEffect[4] = { 1, 0, 3, 2 };
// Address: 0x0021B204
static int g_effectOrder[5] = { 2, 0, 3, 1, -1 };

// Address: 0x000F2090
// Status: matching
// State 0: pauses for 60 frames (state 1), then goes to the state 8 when the owner
// has the flag 0x4000000, else to the state 2; the owner loses its flag 0x80000000.
void CEffectSequence::State0() {
	CFlock * owner = this->owner;
	this->state = 1;
	this->next = (owner->flags & 0x4000000) ? 8 : 2;
	this->counter = 0x3C;
	owner->flags &= 0x7FFFFFFF;
}

// Address: 0x000F20D0
// Status: matching
// State 1: waits for the clock, then goes to the state chosen by the one before.
void CEffectSequence::State1() {
	this->counter--;
	if (this->counter <= 0) {
		this->state = this->next;
	}
}

// Address: 0x000F20F0
// Status: matching
void CEffectSequence::State3() {
	if (this->kinds[this->firstEffect] == 2) {
		this->state = 4;
		this->counter = 0x78;
		this->owner->flags |= 0x2000000;
	}
}

// Address: 0x000F2120
// Status: matching
void CEffectSequence::State4() {
	this->counter--;
	if (this->counter <= 0) {
		this->state = 5;
		this->owner->flags &= ~0x2000000;
	}
}

// Address: 0x000F2140
// Status: matching
// State 7: when no effect runs and the owner is not done, starts again with the
// sequence at the state 0x14, else goes back to the state 0.
void CEffectSequence::State7() {
	BOOL idle = TRUE;
	if (this->kinds[0] != 0) {
		idle = FALSE;
	}
	if (this->kinds[1] != 0) {
		idle = FALSE;
	}
	if (this->kinds[2] != 0) {
		idle = FALSE;
	}
	if (this->kinds[3] == 0 && idle) {
		if ((this->owner->flags & 0x80002000) == 0) {
			this->state = 1;
			this->next = 0x14;
			this->counter = 0x78;
		} else {
			this->state = 0;
		}
	}
}

// Address: 0x000F21A0
// Status: matching
void CEffectSequence::State9() {
	if (this->kinds[this->effectIndex] == 2) {
		this->state = 0xA;
		this->counter = 0x3C;
		this->owner->flags |= 0x2000000;
	}
}

// Address: 0x000F21D0
// Status: matching
void CEffectSequence::State10() {
	this->counter--;
	if (this->counter <= 0) {
		this->state = 0xB;
		this->owner->flags &= ~0x2000000;
	}
}

// Address: 0x000F21F0
// Status: matching
// State 13: as state 7, starting again at the state 0xE.
void CEffectSequence::State13() {
	BOOL idle = TRUE;
	if (this->kinds[0] != 0) {
		idle = FALSE;
	}
	if (this->kinds[1] != 0) {
		idle = FALSE;
	}
	if (this->kinds[2] != 0) {
		idle = FALSE;
	}
	if (this->kinds[3] == 0 && idle) {
		if ((this->owner->flags & 0x80002000) == 0) {
			this->state = 1;
			this->next = 0xE;
			this->counter = 0x78;
		} else {
			this->state = 0;
		}
	}
}

// Address: 0x000F2250
// Status: matching
void CEffectSequence::State15() {
	if (this->kinds[this->effectIndex] == 2) {
		this->state = 0x10;
		this->counter = 0x78;
		this->owner->flags |= 0x2000000;
	}
}

// Address: 0x000F2280
// Status: matching
void CEffectSequence::State16() {
	this->counter--;
	if (this->counter <= 0) {
		this->state = 0x11;
		this->owner->flags &= ~0x2000000;
	}
}

// Address: 0x000F22A0
// Status: matching
// State 19: as state 7, starting again at the state 0x1A.
void CEffectSequence::State19() {
	BOOL idle = TRUE;
	if (this->kinds[0] != 0) {
		idle = FALSE;
	}
	if (this->kinds[1] != 0) {
		idle = FALSE;
	}
	if (this->kinds[2] != 0) {
		idle = FALSE;
	}
	if (this->kinds[3] == 0 && idle) {
		if ((this->owner->flags & 0x80002000) == 0) {
			this->state = 1;
			this->next = 0x1A;
			this->counter = 0x78;
		} else {
			this->state = 0;
		}
	}
}

// Address: 0x000F2300
// Status: matching
void CEffectSequence::State21() {
	if (this->kinds2[this->step] == 2) {
		this->state = 0x16;
		this->counter = 0x3C;
		this->owner->flags |= 0x2000000;
	}
}

// Address: 0x000F2330
// Status: matching
void CEffectSequence::State22() {
	this->counter--;
	if (this->counter <= 0) {
		this->state = 0x17;
		this->owner->flags &= ~0x2000000;
	}
}

// Address: 0x000F2350
// Status: matching
// State 25: when both animations are off and the owner is not done, starts again
// at the state 2, else goes back to the state 0.
void CEffectSequence::State25() {
	if (this->kinds2[0] == 0 && this->kinds2[1] == 0) {
		if ((this->owner->flags & 0x80002000) == 0) {
			this->state = 1;
			this->next = 2;
			this->counter = 0xF0;
		} else {
			this->state = 0;
		}
	}
}

// Address: 0x000F2390
// Status: matching
void CEffectSequence::State27() {
	if (this->kinds2[0] == 2) {
		this->state = 0x1C;
		this->counter = 0x3C;
		this->owner->flags |= 0x2000000;
	}
}

// Address: 0x000F23C0
// Status: matching
void CEffectSequence::State28() {
	this->counter--;
	if (this->counter <= 0) {
		this->state = 0x1D;
		this->owner->flags &= ~0x2000000;
	}
}

// Address: 0x000F23E0
// Status: matching
// State 31: as state 25, starting again at the state 8.
void CEffectSequence::State31() {
	if (this->kinds2[0] == 0 && this->kinds2[1] == 0) {
		if ((this->owner->flags & 0x80002000) == 0) {
			this->state = 1;
			this->next = 8;
			this->counter = 0xF0;
		} else {
			this->state = 0;
		}
	}
}

// Address: 0x000F2420
// Status: matching
// Puts the effect of the kind at its place on the model: a new ribbon (create)
// or a point on the one it made, and the sound that follows it.
void CEffectSequence::PlaceEffect(int index, BOOL create) {
	D3DVECTOR position;
	PushIdentityMatrix();
	this->body->model->Animate(this->body->pose, 0.0f);
	this->body->model->LoadMeshMatrix(g_ribbonParts[index]);
	TransformVertex(&position.x, &g_ribbonPlace.x);
	PopMatrix();
	if (create == 0) {
		CRibbon * ribbon = (CRibbon *)g_lpActMan->GetAction((eACTID)this->ribbons[index]);
		if (ribbon != NULL) {
			ribbon->AddPoint(&position);
		}
	} else {
		this->ribbons[index] = CreateRibbon(&position);
	}
	if (this->owner->IsSoundHandlePlaying(this->sounds2[index])) {
		this->owner->PlaySoundAt(this->sounds2[index], &position);
	} else {
		this->sounds2[index] = this->owner->RunCallback(0x3B, &position);
	}
}

// Address: 0x000F2500
// Status: matching
// The shot of the state 23: the place of the effect on the bones, the direction
// it flies in, and the sound.
void CEffectSequence::Shoot(int index) {
	D3DVECTOR direction;
	D3DVECTOR position;
	direction.x = 0.0f;
	direction.y = 0.0f;
	direction.z = -1.0f;
	PushIdentityMatrix();
	this->body->model->Animate(this->body->pose, 0.0f);
	this->body->model->LoadMeshMatrix(g_shotParts[index]);
	TransformVertex(&position.x, &g_shotOrigin.x);
	TransformNormal(&direction.x, &direction.x);
	MakeRailSlider(&position, &direction);
	TransformVertex(&position.x, &g_shotEffectPlace.x);
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->CreateEffect(0x53, &position, &direction);
	}
	PopMatrix();
	this->owner->RunCallback(0x3E, &position);
}

// Address: 0x000F25E0
// Status: matching
// Moves the three effects of every kind that runs to their places and the sound
// of the kind with them.
void CEffectSequence::MoveEffects() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects == NULL) {
		return;
	}
	PushIdentityMatrix();
	for (UINT i = 0; i < 4; i++) {
		if (this->body->clips[i] != NULL) {
			D3DVECTOR position;
			this->body->model->LoadMeshMatrix(g_effectParts[i]);
			TransformVertex(&position.x, &g_effectPlaceFirst.x);
			effects->SetDirection(this->effects[i * 3], &position);
			TransformVertex(&position.x, &g_effectPlaceSecond.x);
			effects->SetDirection(this->effects[i * 3 + 1], &position);
			TransformVertex(&position.x, &g_effectPlaceThird.x);
			effects->SetDirection(this->effects[i * 3 + 2], &position);
			if (!g_frame) {
				continue;   // the sound follows once a frame
			}
			if (this->owner->IsSoundHandlePlaying(this->sounds[i])) {
				this->owner->PlaySoundAt(this->sounds[i], &position);
			} else {
				this->sounds[i] = this->owner->RunCallback(0x3A, &position);
			}
		}
	}
	PopMatrix();
}

// Address: 0x000F2710
// Status: matching
// The factory 0x000F1FC0 passes the owner and stores it (and the other half of
// the pair) itself.
CEffectSequence::CEffectSequence(CFlock * owner) {
	this->state = 0;
	memset(this->kinds, 0, sizeof(this->kinds));
	for (int i = 0; i < 4; i++) {
		this->ribbons[i] = -1;
		this->sounds[i] = -1;
		this->sounds2[i] = -1;
	}
	this->sounds3[0] = -1;
	this->sounds3[1] = -1;
	this->firstEffect = 0;
	this->secondEffect = 2;
}

// Address: 0x000F2BF0
// Status: matching
// CEffectSequence::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000F2C10
// Status: matching
// Runs the state. When the owner is done (flag 0x2000) it drops its effects and
// sounds instead; else it advances the animations of the four kinds and of the
// two others, follows them with the sounds and, after the state, brings the
// state to a resting one when the owner is far away (more than 300) and not done.
void CEffectSequence::Exec0() {
	if (this->owner->flags & 0x2000) {
		CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			for (int i = 0; i < 4; i++) {
				for (int j = 0; j < 3; j++) {
					effects->DeleteEffect(this->effects[i * 3 + j]);
				}
				this->owner->StopSoundHandle(&this->sounds[i]);
				this->owner->StopSoundHandle(&this->sounds2[i]);
			}
		}
		this->owner->StopSoundHandle(&this->sounds3[0]);
		this->owner->StopSoundHandle(&this->sounds3[1]);
		return;
	}
	for (UINT i = 0; i < 4; i++) {
		if (this->body->clips[i] != NULL) {
			if (this->kinds[i] == 1) {
				if (addModOrClamp(this->body->clips[i], &this->body->frames[i], 0.5f * g_step, TRUE)) {
					this->body->clips[i] = this->body->animations->entries[i + 6];
					this->body->frames[i] = 0.0f;
					this->kinds[i] = 2;
				}
			} else if (this->kinds[i] == 3) {
				if (addModOrClamp(this->body->clips[i], &this->body->frames[i], -0.5f * g_step, TRUE)) {
					this->body->clips[i] = NULL;
					this->body->frames[i] = 0.0f;
					this->kinds[i] = 0;
					CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (effects != NULL) {
						effects->DeleteEffect(this->effects[i * 3]);
						effects->DeleteEffect(this->effects[i * 3 + 1]);
						effects->DeleteEffect(this->effects[i * 3 + 2]);
					}
				}
				this->owner->StopSoundHandle(&this->sounds2[i]);
			}
		}
	}
	this->body->model->Animate(this->body->pose, 0.0f);
	this->MoveEffects();
	for (UINT i = 0; i < 2; i++) {
		if (this->body->clips2[i] != NULL) {
			D3DVECTOR position;
			PushIdentityMatrix();
			this->body->model->LoadMeshMatrix(g_animationParts[i]);
			TransformVertex(&position.x, &g_animationSoundPlace.x);
			PopMatrix();
			if (!g_frame) {
			} else if (this->owner->IsSoundHandlePlaying(this->sounds3[i])) {
				this->owner->PlaySoundAt(this->sounds3[i], &position);
			} else {
				this->sounds3[i] = this->owner->RunCallback(0x3C, &position);
			}
			if (this->kinds2[i] == 1) {
				if (addModOrClamp(this->body->clips2[i], &this->body->frames2[i], 0.5f * g_step, TRUE)) {
					this->body->clips2[i] = this->body->animations->entries[i + 12];
					this->body->clips3[i] = this->body->animations->entries[i + 16];
					this->body->frames2[i] = 0.0f;
					this->kinds2[i] = 2;
					this->owner->StopSoundHandle(&this->sounds3[i]);
				}
			} else if (this->kinds2[i] == 3) {
				if (addModOrClamp(this->body->clips2[i], &this->body->frames2[i], -0.5f * g_step, TRUE)) {
					this->body->clips2[i] = NULL;
					this->body->clips3[i] = NULL;
					this->body->frames2[i] = 0.0f;
					this->kinds2[i] = 0;
					this->owner->StopSoundHandle(&this->sounds3[i]);
				}
			}
		}
	}
	// The animations above and the effects on them move every tick. The states count frames and fire their steps
	// (effects, ribbons' points, shots, sounds): one state a frame, as at 60 Hz.
	if (!g_frame) {
		return;
	}
	(this->*g_effectSequenceStates[this->state])();
	UINT flags = this->owner->flags;
	if ((flags & 0x80002000) == 0 && this->owner->playerDistance > 300.0f) {
		this->owner->flags = flags | 0x80000000;
		switch (this->state) {
		case 0:
		case 1:
			this->state = 0;
			return;
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
			this->SetEffectKind(0, 1);
			this->SetEffectKind(1, 1);
			this->SetEffectKind(2, 1);
			this->SetEffectKind(3, 1);
			this->owner->flags &= ~0x2000000;
		case 7:
			this->state = 7;
			return;
		case 8:
		case 9:
		case 10:
		case 11:
		case 12:
			this->SetEffectKind(0, 1);
			this->SetEffectKind(1, 1);
			this->SetEffectKind(2, 1);
			this->SetEffectKind(3, 1);
			this->owner->flags &= ~0x2000000;
		case 13:
			this->state = 0xD;
			return;
		case 14:
		case 15:
		case 16:
		case 17:
		case 18:
			this->SetEffectKind(0, 1);
			this->SetEffectKind(1, 1);
			this->SetEffectKind(2, 1);
			this->SetEffectKind(3, 1);
			this->owner->flags &= ~0x2000000;
		case 19:
			this->state = 0x13;
			return;
		case 20:
		case 21:
		case 22:
		case 23:
		case 24:
			this->SetAnimationKind(0, 1);
			this->SetAnimationKind(1, 1);
			this->owner->flags &= ~0x2000000;
		case 25:
			this->state = 0x19;
			return;
		case 26:
		case 27:
		case 28:
		case 29:
		case 30:
			this->SetAnimationKind(0, 1);
			this->SetAnimationKind(1, 1);
			this->owner->flags &= ~0x2000000;
		case 31:
			this->state = 0x1F;
		}
	}
}

// Address: 0x000F3180
// Status: matching
void CEffectSequence::State2() {
	this->state = 3;
	this->step = 0;
	this->effectIndex = 0;
	this->SetEffectKind(this->firstEffect, 0);
	this->SetEffectKind(this->secondEffect, 0);
}

// Address: 0x000F31C0
// Status: matching
void CEffectSequence::State6() {
	this->counter--;
	if (this->counter <= 0) {
		this->SetEffectKind(this->firstEffect, TRUE);
		this->SetEffectKind(this->secondEffect, TRUE);
		this->firstEffect = g_pairNextEffect[this->firstEffect];
		this->secondEffect = g_pairNextEffect[this->secondEffect];
		this->step++;
		if (this->step < 3) {
			this->state = 3;
			this->SetEffectKind(this->firstEffect, 0);
			this->SetEffectKind(this->secondEffect, 0);
		} else {
			this->state = 7;
		}
	} else if (this->counter >= 0x5A) {
		this->PlaceEffect(this->firstEffect, 0);
		this->PlaceEffect(this->secondEffect, 0);
	}
}

// Address: 0x000F3300
// Status: matching
void CEffectSequence::State8() {
	this->state = 9;
	this->step = 0;
	this->effectIndex = 2;
	this->SetEffectKind(2, 0);
}

// Address: 0x000F3320
// Status: matching
void CEffectSequence::State12() {
	this->counter--;
	if (this->counter <= 0) {
		this->SetEffectKind(this->effectIndex, TRUE);
		this->step++;
		this->effectIndex = g_effectOrder[this->step];
		if (this->effectIndex != -1) {
			this->state = 9;
			this->SetEffectKind(this->effectIndex, 0);
		} else {
			this->state = 0xD;
		}
	} else if (this->counter >= 0x1E) {
		this->PlaceEffect(this->effectIndex, 0);
	}
}

// Address: 0x000F33E0
// Status: matching
void CEffectSequence::State14() {
	this->state = 0xF;
	this->step = 0;
	this->effectIndex = 0;
	this->SetEffectKind(0, 0);
	this->SetEffectKind(1, 0);
	this->SetEffectKind(2, 0);
}

// Address: 0x000F3420
// Status: matching
void CEffectSequence::State18() {
	this->counter--;
	if (this->counter <= 0) {
		if (this->step == 0) {
			this->step = 1;
			this->state = 0xF;
			this->effectIndex = 3;
			this->SetEffectKind(0, TRUE);
			this->SetEffectKind(1, TRUE);
			this->SetEffectKind(2, TRUE);
			this->SetEffectKind(1, 0);
			this->SetEffectKind(2, 0);
			this->SetEffectKind(3, 0);
		} else {
			this->state = 0x13;
			this->SetEffectKind(0, TRUE);
			this->SetEffectKind(1, TRUE);
			this->SetEffectKind(2, TRUE);
			this->SetEffectKind(3, TRUE);
		}
	} else if (this->step == 0) {
		this->PlaceEffect(0, 0);
		this->PlaceEffect(1, 0);
		this->PlaceEffect(2, 0);
	} else {
		this->PlaceEffect(1, 0);
		this->PlaceEffect(2, 0);
		this->PlaceEffect(3, 0);
	}
}

// Address: 0x000F36E0
// Status: matching
void CEffectSequence::State20() {
	this->state = 0x15;
	this->step = 0;
	this->SetAnimationKind(0, 0);
}

// Address: 0x000F3700
// Status: matching
void CEffectSequence::State24() {
	this->counter--;
	if (this->counter <= 0) {
		this->SetAnimationKind(this->step, 1);
		this->step++;
		if (this->step < 2) {
			this->state = 0x15;
			this->SetAnimationKind(1, 0);
		} else {
			this->state = 0x19;
		}
	}
}

// Address: 0x000F3750
// Status: matching
void CEffectSequence::State26() {
	this->state = 0x1B;
	this->step = 0;
	this->SetAnimationKind(0, 0);
	this->SetAnimationKind(1, 0);
}

// Address: 0x000F3780
// Status: matching
void CEffectSequence::State30() {
	this->counter--;
	if (this->counter <= 0) {
		this->SetAnimationKind(0, 1);
		this->SetAnimationKind(1, 1);
		this->state = 0x1F;
	}
}

// Address: 0x000F2770
// Status: matching
CEffectSequence::~CEffectSequence() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 3; j++) {
				effects->DeleteEffect(this->effects[i * 3 + j]);
			}
			this->owner->StopSoundHandle(&this->sounds[i]);
			this->owner->StopSoundHandle(&this->sounds2[i]);
		}
	}
	this->owner->StopSoundHandle(&this->sounds3[0]);
	this->owner->StopSoundHandle(&this->sounds3[1]);
}

// 0x000F2BF0 is the scalar deleting destructor (slot 4 of the vtable): VC7 emits
// it for the virtual destructor above.

// Address: 0x000F2850
// Status: matching
void CEffectSequence::State5() {
	this->PlaceEffect(this->firstEffect, 1);
	this->PlaceEffect(this->secondEffect, 1);
	this->state = 6;
	this->counter = 0x10E;
}

// Address: 0x000F2880
// Status: matching
void CEffectSequence::State11() {
	this->PlaceEffect(this->effectIndex, 1);
	this->state = 0xC;
	this->counter = 0x96;
}

// Address: 0x000F28A0
// Status: matching
void CEffectSequence::State17() {
	if (this->step == 0) {
		this->PlaceEffect(0, 1);
		this->PlaceEffect(1, 1);
		this->PlaceEffect(2, 1);
	} else {
		this->PlaceEffect(1, 1);
		this->PlaceEffect(2, 1);
		this->PlaceEffect(3, 1);
	}
	this->state = 0x12;
	this->counter = 0x78;
}

// Address: 0x000F2900
// Status: matching
void CEffectSequence::State23() {
	this->Shoot(this->step);
	this->state = 0x18;
	this->counter = 0x78;
}

// Address: 0x000F2920
// Status: matching
void CEffectSequence::State29() {
	this->Shoot(0);
	this->Shoot(1);
	this->step++;
	if (this->step < 3) {
		this->state = 0x1C;
		this->owner->flags |= 0x2000000;
		this->counter = 0x78;
	} else {
		this->state = 0x1E;
		this->counter = 0x78;
	}
}

// Address: 0x000F2970
// Status: matching
// Starts (finish 0) or finishes the effect of the kind: the animation of the
// model that plays while it starts or ends, three effects (the first start) and
// the sound.
inline void CEffectSequence::SetEffectKind(int index, BOOL finish) {
	if (finish == 0) {
		if (this->kinds[index] != 2) {
			this->body->clips[index] = this->body->animations->entries[index + 2];
			if (this->kinds[index] == 0) {
				this->body->frames[index] = 0.0f;
			}
			this->kinds[index] = 1;
			CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (effects != NULL) {
				this->effects[index * 3] = effects->CreateEffect(0x4F, NULL, NULL);
				this->effects[index * 3 + 1] = effects->CreateEffect(0x50, NULL, NULL);
				this->effects[index * 3 + 2] = effects->CreateEffect(0x51, NULL, NULL);
			}
			this->body->model->Animate(this->body->pose, 0.0f);
			this->MoveEffects();
		}
	} else {
		if (this->kinds[index] != 0) {
			this->body->clips[index] = this->body->animations->entries[index + 2];
			if (this->kinds[index] == 2) {
				this->body->frames[index] = (float)this->body->clips[index]->frames - 1.0f;
			}
			this->kinds[index] = 3;
		}
	}
}

// Address: 0x000F2AA0
// Status: matching
void CEffectSequence::SetAnimationKind(int index, BOOL finish) {
	D3DVECTOR position;
	if (finish == 0) {
		if (this->kinds2[index] != 2) {
			this->body->clips2[index] = this->body->animations->entries[index + 10];
			this->body->clips3[index] = this->body->animations->entries[index + 14];
			if (this->kinds2[index] == 0) {
				this->body->frames2[index] = 0.0f;
			}
			this->kinds2[index] = 1;
			this->body->model->Animate(this->body->pose, 0.0f);
			PushIdentityMatrix();
			this->body->model->LoadMeshMatrix(g_animationParts[index]);
			TransformVertex(&position.x, &g_animationSoundPlace.x);
			PopMatrix();
			this->owner->RunCallback(0x3D, &position);
		}
	} else if (this->kinds2[index] != 0) {
		this->body->clips2[index] = this->body->animations->entries[index + 10];
		this->body->clips3[index] = this->body->animations->entries[index + 14];
		if (this->kinds2[index] == 2) {
			this->body->frames2[index] = (float)this->body->clips2[index]->frames - 1.0f;
		}
		this->kinds2[index] = 3;
	}
}
