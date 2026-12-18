/* JSRF Decompilation: JSRF/Effect/EffectModel.cpp
Object 0x000FBFD0-0x000FD86F: the action CEffectModel (vtable 0x001D1B68, 16
slots; the exception handler 0x001895C8 serves its constructor and its
destructor).

The kind (0-0x2C) picks the type (0, 1 or 2) and the files; the type picks the
state functions. The 0x000FC7B0, 0x000FCB40 and 0x000FCE20 state functions
are three versions of the same machine: 0 starts, 1 fades in (30 frames), 2
plays the first animation (45 frames), 3 the second (65 frames), 4 tells the
creator it is done, 5 waits for the delay, 6 fades out, 7 deletes the action.

Data: 0x0021FDA8-0x0021FDC7 (the tables of the states), 0x0021FDD0-0x0021FEBF
(the places that the draw adds when the camera mode 0xC is not 0; 20 vectors).

Not the disc's: on a window wider than 4:3 this part is drawn from the window's edge on its side (HudEdge.hpp), where
the host looked for it among the draws and moved it.
*/

#include "../Menu/CClearScreen.hpp" // CMissionWindow, and EffectModel.hpp
#include "../Menu/CMissionMenu.hpp"
#include "../Hud/HudEdge.hpp"
#include "../Files/Files.hpp"
#include "LightStack.hpp"
#include "../Core/TickRate.hpp"

// port: the name on the band of a door of the online world that the disc has none for (Mission/NetDoors.cpp)
static const UINT OWN_NAMES = 0x100;
void NetDoorsName(int kind, float alpha);

// The state functions of the three types: make the files, run, draw
// Address: 0x0021FDA8
static EffectModelState g_effectLoadFunctions[3] = {
	&CEffectModel::LoadType0Files,
	&CEffectModel::LoadType1Files,
	&CEffectModel::LoadType2Files,
};
// Address: 0x0021FDB4
static EffectModelState g_effectUpdateFunctions[3] = {
	&CEffectModel::UpdateType0,
	&CEffectModel::UpdateType1,
	&CEffectModel::UpdateType2,
};
// Address: 0x0021FDC0
static EffectModelState g_effectDrawFunctions[3] = {
	&CEffectModel::DrawType0Or1,
	&CEffectModel::DrawType0Or1,
	&CEffectModel::DrawType2,
};

// Offsets of the draw by player cursor (four per camera mode)
// Address: 0x0021FDD0
static D3DVECTOR g_effectDrawOffsets[20] = {
	{ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f },
	{ 0.0f, 0.0f, 0.0f }, { -5.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f },
	{ 0.0f, -3.0f, 0.0f }, { -5.0f, -3.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f },
	{ 0.0f, -3.0f, 0.0f }, { -5.0f, -3.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { -5.0f, 0.0f, 0.0f },
};

// Address: 0x000FBFD0
// Status: matching
// Makes the action of the kind `kind`. `done` is an integer of the creator that
// the action sets to 1 when it is done.
CEffectModel::CEffectModel(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, UINT kind, void * done, UINT flags, UINT delay) :
	CActBase(lpParent, ActID, ActFlag) {
	this->kind = kind;
	this->flags = flags;
	this->delay = delay;
	this->models[0] = NULL;
	this->models[1] = NULL;
	this->models[2] = NULL;
	this->animation3 = NULL;
	this->model7C = NULL;
	this->animations[0] = NULL;
	this->animations[1] = NULL;
	this->type = 0;
	this->drawFlags_MAYBE = 0;
	this->done = (int *)done;
	if (done != NULL) {
		*this->done = 0;
	}
	this->position.x = g_defaultPosition_MAYBE.x;
	this->position.y = g_defaultPosition_MAYBE.y;
	this->position.z = g_defaultPosition_MAYBE.z;
	this->state = 0;
	this->counter = 0;
	this->alpha = 0.0f;
	this->alpha2 = 0.0f;
	this->frame = 0.0f;
	switch (this->kind) {
	case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7:
	case 10: case 11: case 12: case 13: case 14: case 44:
		this->type = 2;
		break;
	case 8: case 9:
	case 39: case 40: case 41: case 42: case 43:
		this->type = 0;
		break;
	case 15: case 16: case 17: case 18: case 19: case 20: case 21: case 22:
	case 23: case 24: case 25: case 26: case 27: case 28: case 29: case 30:
	case 31: case 32: case 33: case 34: case 35: case 36: case 37:
		this->type = 1;
		break;
	}
	if (kind >= OWN_NAMES) this->type = 1;
	(this->*g_effectLoadFunctions[this->type])();
	this->animation = this->animations[0];
	this->playerCursor = 0;
	if (this->flags & 0x10000000) {
		CActBase * owner;
		if (this->flags & 0x08000000) {
			owner = this->getParentAction();
		} else if (this->flags & 0x04000000) {
			owner = g_lpActMan->GetAction(((CClearScreen *)this->getParentAction())->ownerId);
		} else if (this->flags & 0x02000000) {
			owner = g_lpActMan->GetAction(((CMissionMenu *)this->getParentAction())->creatorId);
		} else {
			owner = NULL;
		}
		if (owner != NULL) {
			this->playerCursor = ((CMissionWindow *)owner)->PlayerCursor();
		}
	}
	this->scale = 1.0f;
}

// Address: 0x000FC1A0
// Status: matching
// Lets go of the owner that the flags name (the one that the constructor asked for the place).
// The release is written in each branch; VC7 merges the three copies into one tail that
// sets ecx before the push. One call after the chain pushes first.
CEffectModel::~CEffectModel() {
	if (this->flags & 0x01000000) {
		CMissionWindow * owner;
		if (this->flags & 0x08000000) {
			owner = (CMissionWindow *)this->getParentAction();
			if (owner != NULL) {
				owner->ForgetPart(0x10);
			}
		} else if (this->flags & 0x04000000) {
			owner = (CMissionWindow *)g_lpActMan->GetAction(((CClearScreen *)this->getParentAction())->ownerId);
			if (owner != NULL) {
				owner->ForgetPart(0x10);
			}
		} else if (this->flags & 0x02000000) {
			owner = (CMissionWindow *)g_lpActMan->GetAction(((CMissionMenu *)this->getParentAction())->creatorId);
			if (owner != NULL) {
				owner->ForgetPart(0x10);
			}
		}
	}
}

// Address: 0x000FC250
// Status: matching
// Starts the fade in when the camera mode allows it, runs the state of the type,
// then fades in or out by 0.05 per frame.
void CEffectModel::Exec0Default() {
	// The model's animation and fades go on every tick; its states change by counts of frames, on a frame's first tick.
	TICK_EVERY(this);
	if (this->state == 0 && (this->flags & 0x10000000) && g_lpActMan->GetGlobal((eGLOBAL)12) > 1) {
		switch (this->kind) {
		case 0x2C:
			this->scale = 1.6f;
			break;
		case 9:
			this->scale = 1.4f;
			break;
		}
		this->drawFlags_MAYBE |= 0x40000000;
	}
	(this->*g_effectUpdateFunctions[this->type])();
	if (this->drawFlags_MAYBE & 0x20000000) {
		this->alpha2 -= 0.05f * g_step;
		if (this->alpha2 < 0.0f) {
			this->alpha2 = 0.0f;
		}
		this->alpha -= 0.05f * g_step;
		if (this->alpha < 0.0f) {
			this->alpha = 0.0f;
		}
	} else if ((this->drawFlags_MAYBE & 0x10000000) && this->state != 6) {
		this->alpha2 += 0.05f * g_step;
		if (this->alpha2 > 1.0f) {
			this->alpha2 = 1.0f;
		}
		this->alpha += 0.05f * g_step;
		if (this->alpha > 1.0f) {
			this->alpha = 1.0f;
			this->drawFlags_MAYBE &= ~0x10000000;
		}
	}
}

// Address: 0x000FC370
// Status: matching
// Draws in the passes 0, 3, 5 and 8 (the first one lit from the front for kind 0x2C);
// pass 7 only moves the sort depth.
void CEffectModel::DrawListDefault(unsigned phase) {
	if (this->flags & 0x20000000) {
		return;
	}
	switch (phase) {
	case 0: case 3: case 5: case 8:
		g_pMGameGLInterface->SetDepthBias(-25.0f);
		PushIdentityMatrix();
		if (this->kind == 0x2C) {
			LightSettings light = *g_lightStack.ptrIntoArray1;
			light.lightDirection1.x = 0.0f;
			light.lightDirection1.y = 0.0f;
			light.lightDirection1.z = 1.0f;
			light.fogEnable = FALSE;
			light.lightColour = 0xFFFFFF;
			light.ambient = 0;
			g_lightStack.PushPart();
			g_lightStack.SetPart(&light);
			g_lightStack.ApplyPartLights(FALSE);
		}
		SetTranslateTransformedCoord(&this->position.x);
		// port: the two beside the cans, of the mission's window (its parts 7 and 8), are the right side's of the HUD
		if (this->kind == 8 || this->kind == 9) HudTranslate(HudDx(1), this->position.z);
		if (this->flags & 0x80000000) {
			TranslateY(8.0f);
		}
		(this->*g_effectDrawFunctions[this->type])();
		if (this->kind == 0x2C) {
			g_lightStack.PopPart();
		}
		PopMatrix();
		g_pMGameGLInterface->SetDepthBias(0.0f);
		break;
	case 7:
		this->m_fZ = 0.9f;
		break;
	}
}

// Address: 0x000FC4A0
// Status: matching
// Sets the state; state 4 also puts the alpha at 1 and the second animation in place.
int CEffectModel::SetState(int state) {
	this->state = state;
	if (state == 4) {
		this->alpha = 1.0f;
		this->frame3 = 255.0f;
		this->animation = this->animations[1];
	}
	return state;
}

// Address: 0x000FC4D0
// Status: matching
// Sets or clears bits of drawFlags_MAYBE.
void CEffectModel::SetFlagBits(UINT mask, BOOL on) {
	if (on) {
		this->drawFlags_MAYBE |= mask;
	} else {
		this->drawFlags_MAYBE &= ~mask;
	}
}

// Address: 0x000FC500
// Status: matching
// Type 0: the models by kind (8, 9 and 39 have their own, 40-43 and the rest follow the kind)
// and the two animations 7 and 8.
void CEffectModel::LoadType0Files() {
	switch (this->kind) {
	case 8:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x24);
		break;
	case 9:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x25);
		break;
	case 39:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x7A);
		break;
	case 40: case 41: case 42: case 43:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, this->kind + 0x54);
		if (this->models[0] != NULL) {
			this->models[0]->flags &= ~1;
			this->models[0]->flags |= 1;
		}
		break;
	default:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, this->kind + 0x1C);
		this->model7C = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x36);
		break;
	}
	this->animations[0] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 7);
	this->animations[1] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 8);
}

// Address: 0x000FC5F0
// Status: matching
// Type 1.
void CEffectModel::LoadType1Files() {
	if ((UINT)this->kind < OWN_NAMES) this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, this->kind + 0x3C);
	this->model7C = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x62);
	this->animations[0] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 9);
}

// Address: 0x000FC630
// Status: matching
// Type 2: up to three models (13, 14 and 44 have their own) and the animations 0x10, 7 and 8.
void CEffectModel::LoadType2Files() {
	switch (this->kind) {
	case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8:
	case 10: case 11: case 12:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, this->kind + 0x1C);
		this->models[1] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, this->kind + 0x29);
		this->model7C = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x36);
		break;
	case 13:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x20);
		this->models[1] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x2D);
		this->models[2] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x37);
		this->model7C = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x36);
		break;
	case 14:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x28);
		this->models[1] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x35);
		this->models[2] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x37);
		this->model7C = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x36);
		break;
	case 44:
		this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x38);
		if (this->models[0] != NULL) {
			this->models[0]->flags &= ~1;
		}
		break;
	}
	this->animation3 = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x10);
	this->animations[0] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 7);
	this->animations[1] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 8);
}

// Address: 0x000FC7B0
// Status: matching
// The machine of the type 0 (see the header of this file).
void CEffectModel::UpdateType0() {
	switch ((UINT)this->state) {
	case 0:
		this->counter = 0;
		this->alpha = 0.0f;
		this->alpha2 = 0.0f;
		this->pulseStep_MAYBE = -1.0f;
		this->frame = 0.0f;
		if (this->model7C != NULL) {
			this->state = 1;
		} else {
			this->counter = 0x2D;
			this->state = 3;
		}
	case 1:
		this->alpha2 += (1.0f / 30.0f) * g_step;
		if (this->alpha2 >= 1.0f) {
			this->alpha2 = 1.0f;
		}
		this->frame += g_step;
		if (g_frame && ++this->counter >= 30) {
			this->alpha2 = 1.0f;
			this->state = 2;
		}
		break;
	case 2:
		this->frame += g_step;
		if (this->frame > (float)this->animation->frames - 1.0f) {
			this->frame = 0.0f;
		}
		if (g_frame && ++this->counter >= 45) {
			this->state = 3;
			this->animation = this->animations[1];
			this->frame = 0.0f;
		}
		break;
	case 3:
		this->alpha += 0.05f * g_step;
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (g_frame && ++this->counter >= 65) {
			this->alpha = 1.0f;
			this->state = 4;
		}
		break;
	case 4:
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (!g_frame) {
			break;
		}
		if (this->done != NULL) {
			*this->done = 1;
		}
		this->state = 5;
		break;
	case 5:
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (this->flags & 0x40000000) {
			this->alpha += this->pulseStep_MAYBE * (1.0f / 30.0f) * g_step;
			this->alpha2 += this->pulseStep_MAYBE * (1.0f / 30.0f) * g_step;
			if (this->pulseStep_MAYBE < 0.0f) {
				if (this->alpha <= 0.0f) {
					this->pulseStep_MAYBE = this->pulseStep_MAYBE * -1.0f;
				}
			} else if (this->alpha >= 1.0f) {
				this->pulseStep_MAYBE = this->pulseStep_MAYBE * -1.0f;
			}
		}
		if (this->delay > 0 && g_frame) {
			this->delay--;
			if (this->delay >= 0) {
				this->state = 6;
			}
		}
		break;
	case 6:
		this->alpha -= 0.05f * g_step;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
		}
		this->alpha2 -= 0.05f * g_step;
		if (this->alpha2 <= 0.0f) {
			this->alpha2 = 0.0f;
		}
		if (this->alpha == 0.0f && this->alpha2 == 0.0f) {
			this->state = 7;
		}
		break;
	case 7:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x000FCB40
// Status: matching
// The machine of the type 1: no fade in of the second alpha, no bounce.
void CEffectModel::UpdateType1() {
	switch ((UINT)this->state) {
	case 0:
		this->counter = 0;
		this->alpha = 0.0f;
		this->alpha2 = 1.0f;
		this->pulseStep_MAYBE = -1.0f;
		this->frame = 0.0f;
		this->state = 1;
	case 1:
		this->frame += g_step;
		if (g_frame && ++this->counter >= 30) {
			this->state = 2;
		}
		break;
	case 2:
		this->frame += g_step;
		if (this->frame > (float)this->animation->frames - 1.0f) {
			this->frame = 0.0f;
		}
		if (g_frame && ++this->counter >= 45) {
			this->state = 3;
			this->animation = this->animations[1];
			this->frame = 0.0f;
		}
		break;
	case 3:
		this->alpha += 0.05f * g_step;
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (g_frame && ++this->counter >= 65) {
			this->alpha = 1.0f;
			this->state = 4;
		}
		break;
	case 4:
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (!g_frame) {
			break;
		}
		if (this->done != NULL) {
			*this->done = 1;
		}
		this->state = 5;
		break;
	case 5:
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (this->delay > 0 && g_frame) {
			this->delay--;
			if (this->delay >= 0) {
				this->state = 6;
			}
		}
		break;
	case 6:
		this->alpha -= 0.05f * g_step;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
		}
		this->alpha2 -= 0.05f * g_step;
		if (this->alpha2 <= 0.0f) {
			this->alpha2 = 0.0f;
		}
		if (this->alpha == 0.0f && this->alpha2 == 0.0f) {
			this->state = 7;
		}
		break;
	case 7:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x000FCE20
// Status: matching
// The machine of the type 2: also runs the third animation, once.
void CEffectModel::UpdateType2() {
	switch ((UINT)this->state) {
	case 0:
		this->counter = 0;
		this->alpha = 0.0f;
		this->frame3 = 0.0f;
		this->alpha2 = 0.0f;
		this->pulseStep_MAYBE = -1.0f;
		this->frame = 0.0f;
		if (this->kind == 9 || this->kind == 0x2C) {
			this->counter = 0x2D;
			this->state = 3;
		} else {
			this->state = 1;
		}
	case 1:
		this->alpha2 += (1.0f / 30.0f) * g_step;
		if (this->alpha2 >= 1.0f) {
			this->alpha2 = 1.0f;
		}
		this->frame += g_step;
		if (g_frame && ++this->counter >= 30) {
			this->alpha2 = 1.0f;
			this->state = 2;
		}
		break;
	case 2:
		this->frame += g_step;
		if (this->frame > (float)this->animation->frames - 1.0f) {
			this->frame = 0.0f;
		}
		if (g_frame && ++this->counter >= 45) {
			this->state = 3;
			this->animation = this->animations[1];
			this->frame = 0.0f;
		}
		break;
	case 3:
		this->alpha += 0.05f * g_step;
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (this->animation3 != NULL) {
			this->frame3 += g_step;
			float last = (float)this->animation3->frames - 1.0f;
			if (this->frame3 > last) {
				this->frame3 = last;
			}
		}
		if (g_frame && ++this->counter >= 65) {
			this->alpha = 1.0f;
			this->state = 4;
		}
		break;
	case 4:
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (!g_frame) {
			break;
		}
		if (this->done != NULL) {
			*this->done = 1;
		}
		this->state = 5;
		break;
	case 5:
		if (this->animation != NULL) {
			this->frame += g_step;
			if (this->frame > (float)this->animation->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		if (this->delay > 0 && g_frame) {
			this->delay--;
			if (this->delay <= 0) {
				this->state = 6;
			}
		}
		break;
	case 6:
		this->alpha -= 0.05f * g_step;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
		}
		this->alpha2 -= 0.05f * g_step;
		if (this->alpha2 <= 0.0f) {
			this->alpha2 = 0.0f;
		}
		if (this->alpha == 0.0f && this->alpha2 == 0.0f) {
			this->state = 7;
		}
		break;
	case 7:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x000FD190
// Status: matching
// The draw of the types 0 and 1: the model 0x7C fading with the second alpha and the
// model 0x60 with the first, both lit from the front.
void CEffectModel::DrawType0Or1() {
	LightSettings light = *g_lightStack.ptrIntoArray1;
	light.lightDirection1.x = 0.0f;
	light.lightDirection1.y = 0.0f;
	light.lightDirection1.z = 1.0f;
	light.fogEnable = FALSE;
	light.lightColour = 0xFFFFFF;
	light.ambient = 0xFFFFFF;
	g_lightStack.PushPart();
	g_lightStack.SetPart(&light);
	g_lightStack.ApplyPartLights(FALSE);
	if (this->model7C != NULL) {
		if (this->alpha2 < 1.0f) {
			this->model7C->SetPartColour((rint(this->alpha2 * 255.0f) << 24) | 0xFFFFFF);
		}
		if (this->drawFlags_MAYBE & 0x40000000) {
			SetTranslateTransformedCoord(&g_effectDrawOffsets[this->playerCursor + g_lpActMan->GetGlobal((eGLOBAL)12) * 4].x);
			SetTranslateTransformedCoord(this->model7C->meshes->nodeMatrix.m);
			SetTranslateTransformedCoord(&this->model7C->meshes->sphere.x);
			Scale(this->scale, this->scale, this->scale);
			TranslateTransformed(&this->model7C->meshes->sphere.x);
			TranslateTransformed(this->model7C->meshes->nodeMatrix.m);
		}
		this->model7C->Draw(this->animation, this->frame);
		if (this->alpha2 < 1.0f) {
			this->model7C->SetPartColour(-1);
		}
		if ((UINT)this->kind >= OWN_NAMES) NetDoorsName(this->kind, this->alpha < this->alpha2 ? this->alpha : this->alpha2);
	}
	if (this->models[0] != NULL && this->alpha > 0.0f) {
		if (this->alpha < 1.0f) {
			this->models[0]->alphaOverride = this->alpha;
		}
		if (this->drawFlags_MAYBE & 0x40000000) {
			SetTranslateTransformedCoord(&g_effectDrawOffsets[this->playerCursor + g_lpActMan->GetGlobal((eGLOBAL)12) * 4].x);
			SetTranslateTransformedCoord(this->models[0]->meshes->nodeMatrix.m);
			SetTranslateTransformedCoord(&this->models[0]->meshes->sphere.x);
			Scale(this->scale, this->scale, this->scale);
			TranslateTransformed(&this->models[0]->meshes->sphere.x);
			TranslateTransformed(this->models[0]->meshes->nodeMatrix.m);
		}
		this->models[0]->Draw(0, 0);
		if (this->alpha < 1.0f) {
			this->models[0]->alphaOverride = 1.0f;
		}
	}
	g_lightStack.PopPart();
}

// Address: 0x000FD3E0
// Status: matching
// The draw of the type 2: the models 0x7C, 0x68, 0x60 and 0x64 in this order, each in its
// own matrix; the model 0x60 is also drawn with a push towards the camera (the glow).
void CEffectModel::DrawType2() {
	PushMatrix();
	if (this->kind != 8) {
		TranslateY(5.0f);
	}
	if (this->model7C != NULL) {
		if (this->alpha2 < 1.0f) {
			this->model7C->SetPartColour((rint(this->alpha2 * 255.0f) << 24) | 0xFFFFFF);
		}
		PushMatrix();
		if (this->drawFlags_MAYBE & 0x40000000) {
			SetTranslateTransformedCoord(&g_effectDrawOffsets[this->playerCursor + g_lpActMan->GetGlobal((eGLOBAL)12) * 4].x);
		}
		this->model7C->Draw(this->animation, this->frame);
		PopMatrix();
		if (this->alpha2 < 1.0f) {
			this->model7C->SetPartColour(-1);
		}
	}
	if (this->models[2] != NULL && this->alpha > 0.0f) {
		if (this->state == 6 && this->alpha < 1.0f) {
			this->models[2]->alphaOverride = this->alpha;
		}
		PushMatrix();
		if (this->drawFlags_MAYBE & 0x40000000) {
			SetTranslateTransformedCoord(&g_effectDrawOffsets[this->playerCursor + g_lpActMan->GetGlobal((eGLOBAL)12) * 4].x);
		}
		this->models[2]->Draw(0, 0);
		PopMatrix();
		if (this->state == 6) {
			this->models[2]->alphaOverride = 1.0f;
		}
	}
	if (this->models[0] != NULL) {
		if (0.0f < this->alpha && this->alpha < 1.0f) {
			if (this->alpha < 1.0f) {
				this->models[0]->alphaOverride = this->alpha;
			}
			PushMatrix();
			TranslateZ(0.1f);
			if (this->drawFlags_MAYBE & 0x40000000) {
				SetTranslateTransformedCoord(&g_effectDrawOffsets[this->playerCursor + g_lpActMan->GetGlobal((eGLOBAL)12) * 4].x);
			}
			if (this->kind != 0x2C) {
				this->models[0]->Draw(this->animation3, this->frame3);
			} else if (this->state == 3) {
				float s = (3.0f - (this->alpha + this->alpha)) * this->scale;
				SetTranslateTransformedCoord(this->models[0]->meshes->nodeMatrix.m);
				SetTranslateTransformedCoord(&this->models[0]->meshes->sphere.x);
				Scale(s, s, s);
				TranslateTransformed(&this->models[0]->meshes->sphere.x);
				TranslateTransformed(this->models[0]->meshes->nodeMatrix.m);
				this->models[0]->Draw(0, 0);
			}
			PopMatrix();
			this->models[0]->alphaOverride = 1.0f;
		}
		if (this->alpha > 0.0f) {
			if (this->kind != 0x2C) {
				if (this->state == 6 && this->alpha < 1.0f) {
					this->models[0]->alphaOverride = this->alpha;
				}
			} else if (this->alpha < 1.0f) {
				this->models[0]->alphaOverride = this->alpha;
			}
			PushMatrix();
			if (this->drawFlags_MAYBE & 0x40000000) {
				SetTranslateTransformedCoord(&g_effectDrawOffsets[this->playerCursor + g_lpActMan->GetGlobal((eGLOBAL)12) * 4].x);
				SetTranslateTransformedCoord(this->models[0]->meshes->nodeMatrix.m);
				SetTranslateTransformedCoord(&this->models[0]->meshes->sphere.x);
				Scale(this->scale, this->scale, this->scale);
				TranslateTransformed(&this->models[0]->meshes->sphere.x);
				TranslateTransformed(this->models[0]->meshes->nodeMatrix.m);
			}
			g_pMGameGLInterface->SetDepthBias(-26.0f);
			this->models[0]->Draw(0, 0);
			g_pMGameGLInterface->SetDepthBias(-25.0f);
			PopMatrix();
			if (this->state == 6) {
				this->models[0]->alphaOverride = 1.0f;
			}
		}
	}
	g_pMGameGLInterface->SetDepthBias(-25.5f);
	if (this->models[1] != NULL && this->alpha > 0.0f) {
		if (this->alpha < 1.0f) {
			this->models[1]->SetPartColour((rint(this->alpha * 255.0f) << 24) | 0xFFFFFF);
		} else {
			this->models[1]->SetPartColour(-1);
		}
		PushMatrix();
		if (this->drawFlags_MAYBE & 0x40000000) {
			SetTranslateTransformedCoord(&g_effectDrawOffsets[this->playerCursor + g_lpActMan->GetGlobal((eGLOBAL)12) * 4].x);
		}
		this->models[1]->Draw(0, 0);
		PopMatrix();
		if (this->alpha < 1.0f) {
			this->models[1]->SetPartColour(-1);
		}
	}
	PopMatrix();
}

// 0x000FD850 is the scalar deleting destructor (slot 0), generated here.

// Address: 0x000FD850
// Status: matching
// CEffectModel::`scalar_deleting_destructor', generated with the vtable.
