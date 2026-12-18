/* JSRF Decompilation: JSRF/Menu/CEntryPictures.cpp
Object 0x00109900-0x0010A38F: the action CEntryPictures (vtable 0x001D2060, 16 slots; the
exception handler 0x00189BA8 serves its constructor). The constructor 0x00109900 is the first function of this object: the destructor 0x00109B60
follows it at once, and the handler 0x00189BA8 differs from the 0x00189B8B of the functions
before it.

The pictures are twelve models (type 10 of the game files) of which one is drawn for the
current entry of the window (CMissionWindow::GetPlayerWord(12)), at the screen offset of the window.

Not the disc's: on a window wider than 4:3 this part is drawn from the window's edge on its side (HudEdge.hpp), where
the host looked for it among the draws and moved it.
*/

#include <string.h>
#include "CEntryPictures.hpp"
#include "../Hud/HudEdge.hpp"
#include "../Files/Files.hpp"
#include "../Effect/LightStack.hpp"

extern BOOL g_alphaBlendEnabled;
int rint(float x);

// Address: 0x00109900
// Status: matching
// Loads the twelve entry models and clears flag 8. Every texture of every mesh
// gets colour 0xFFFFFF through the graphics interface. Selectors 12 and the player
// index come from the owning window.
CEntryPictures::CEntryPictures(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	memset(this->models, 0, sizeof(this->models));
	this->state = 0;
	this->current = 0;
	this->fading = -1;
	this->counter = 0;
	this->alpha2 = this->alpha = 255.0f;
	this->offset.x = -32.0f;
	this->offset.y = 24.0f;
	this->offset.z = 1220.0f;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	this->shown = this->previous = this->current = owner->GetPlayerWord(12);
	this->player = owner->PlayerCursor();
	this->scale = 1.0f;
	this->models[0] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x41);
	this->models[1] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x3E);
	this->models[2] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x3F);
	this->models[3] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x40);
	this->models[4] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x42);
	this->models[5] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x43);
	this->models[6] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x44);
	this->models[7] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x3D);
	this->models[10] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x3B);
	this->models[11] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x47);
	this->models[8] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x45);
	this->models[9] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x46);
	for (UINT n = 0; n < 12; n++) {
		if (this->models[n] != NULL) {
			this->models[n]->flags &= ~8;
			for (UINT i = 0; i < this->models[n]->matrixCount; i++) {
				for (UINT j = 0; j < this->models[n]->meshes[i].partCount; j++) {
					g_pMGameGLInterface->SetMaterialPart(this->models[n]->meshes[i].parts[j].texture, 4, 0xFFFFFF);
				}
			}
		}
	}
}

// Address: 0x0010A0C0
// Status: matching
// CEntryPictures::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x0010A0E0
// Status: matching
// The state machine of the pictures: 0 starts, 2 waits for the entry, 3 fades in, 4 and 5
// pulse (the second copy grows and fades, then ten steps of rest), 6 and 7 fade out and 8 plays
// the models in turn (0 to 8, for 180 steps).
void CEntryPictures::Exec0Default() {
	switch (this->state) {
	case 0:
		if (g_lpActMan->GetGlobal((eGLOBAL)12) > 1) {
			this->scale = 1.4f;
		}
		this->state = 2;
	case 2:
		this->FollowWindowEntry();
		return;
	default:
		return;
	case 3:
		this->alpha2 += 1.0f / 30.0f;
		if (this->alpha2 >= 1.0f) {
			this->alpha2 = 1.0f;
		}
		this->alpha += 1.0f / 30.0f;
		this->pulse = this->alpha;
		if (this->alpha >= 1.0f) {
			this->alpha = 1.0f;
			this->pulses = 0;
			this->state = 5;
		}
		this->FollowWindowEntry();
		return;
	case 4:
		this->pulse += 1.0f / 30.0f;
		if (this->pulse >= 1.0f) {
			this->pulse = 1.0f;
			this->pulses++;
			this->counter = 0;
			this->state = (this->pulses < 2) ? 5 : 2;
		}
		this->FollowWindowEntry();
		return;
	case 5:
		this->counter++;
		if (this->counter >= 10) {
			this->counter = 0;
			this->pulse = 0.0f;
			this->state = 4;
		}
		this->FollowWindowEntry();
		return;
	case 6:
		this->alpha -= 1.0f / 30.0f;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
			this->state = 3;
		}
		this->FollowWindowEntry();
		return;
	case 7:
		this->alpha -= 1.0f / 30.0f;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
			this->state = 2;
		}
		this->alpha2 = this->alpha;
		this->FollowWindowEntry();
		return;
	case 8:
		break;
	}
	this->alpha += 1.0f / 30.0f;
	this->alpha2 += 1.0f / 30.0f;
	if (this->alpha2 >= 1.0) {
		this->alpha2 = 1.0f;
	}
	if (this->alpha >= 1.0f) {
		this->alpha = 1.0f;
	}
	this->fading++;
	if (this->fading >= 9) {
		this->fading = 0;
	}
	this->counter++;
	if (this->counter >= 0xB4) {
		this->alpha = 0.0f;
		this->pulse = 0.0f;
		this->pulses = 0;
		this->alpha2 = 1.0f;
		this->state = 3;
		this->shown = this->current;
		this->fading = -1;
	}
}

// Address: 0x00109B60
// Status: matching
// Not declared in the original: the implicit destructor (the vtable store and the base destructor).
CEntryPictures::~CEntryPictures() {
}

// Address: 0x00109B70
// Status: matching
// Passes 0, 3, 5 and 8 draw the models of the entry, while the owner shows its window (bit
// 0x8000000 of its word at 0x16AC): the last one (0x70) and the one in turn, each tinted by its
// alpha and scaled around its own origin, and in states 3 and 4 a second, bigger and fainter
// copy of the current one (the pulse). Passes 2 and 7 sort the action in front.
void CEntryPictures::DrawListDefault(unsigned phase) {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	switch (phase) {
	case 0:
	case 3:
	case 5:
	case 8:
		if (owner->partFlags & 0x8000000) {
			BOOL blend = g_alphaBlendEnabled;
			if (g_alphaBlendEnabled != TRUE) {
				g_alphaBlendEnabled = TRUE;
				g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
			}
			g_pMGameGLInterface->SetDepthBias(-24.0f);
			PushIdentityMatrix();
			SetTranslateTransformedCoord(&this->offset.x);
			HudTranslate(HudDx(1), this->offset.z);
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
			if (this->scale > 1.0f) {
				SetTranslateTransformedCoord(&g_textRowPositions_MAYBE[15][0] + (this->player + g_lpActMan->GetGlobal((eGLOBAL)12) * 4) * 3);
			}
			if (this->current >= 0 || this->state == 8) {
				if (this->models[11] != NULL) {
					PushMatrix();
					if (this->alpha2 < 1.0f) {
						this->models[11]->SetPartColour((rint(this->alpha2 * 255.0f) << 24) | 0xFFFFFF);
					}
					if (this->scale > 1.0f) {
						SetTranslateTransformedCoord(this->models[11]->meshes->nodeMatrix.m);
						Scale(this->scale, this->scale, this->scale);
						TranslateTransformed(this->models[11]->meshes->nodeMatrix.m);
					}
					this->models[11]->Draw(0, 0);
					if (this->alpha2 < 1.0f) {
						this->models[11]->SetPartColour(0xFFFFFFFF);
					}
					PopMatrix();
				}
				int index;
				if (this->state != 8) {
					index = this->shown;
				} else {
					index = this->fading;
				}
				if (this->models[index] != NULL) {
					PushMatrix();
					if (this->alpha < 1.0f) {
						this->models[index]->SetPartColour((rint(this->alpha * 255.0f) << 24) | 0xFFFFFF);
					}
					if (this->scale > 1.0f) {
						SetTranslateTransformedCoord(this->models[index]->meshes->nodeMatrix.m);
						Scale(this->scale, this->scale, this->scale);
						TranslateTransformed(this->models[index]->meshes->nodeMatrix.m);
					}
					this->models[index]->Draw(0, 0);
					if (this->alpha < 1.0f) {
						this->models[index]->SetPartColour(0xFFFFFFFF);
					}
					PopMatrix();
					if (this->state >= 3 && this->state <= 4) {
						g_pMGameGLInterface->SetDepthBias(-24.1f);
						PushMatrix();
						SetTranslateTransformedCoord(this->models[index]->meshes->nodeMatrix.m);
						float grow = this->pulse * 5.0f;
						float s = grow * this->scale + 1.0f;
						Scale(s, s, this->scale);
						TranslateTransformed(this->models[index]->meshes->nodeMatrix.m);
						if (this->pulse < 1.0f) {
							this->models[index]->SetPartColour((rint((1.0f - this->pulse) * 255.0f) << 24) | 0xFFFFFF);
						}
						this->models[index]->Draw(0, 0);
						if (this->pulse < 1.0f) {
							this->models[index]->SetPartColour(0xFFFFFFFF);
						}
						PopMatrix();
					}
				}
			}
			g_lightStack.PopPart();
			PopMatrix();
			g_pMGameGLInterface->SetDepthBias(0.0f);
			if (g_alphaBlendEnabled != blend) {
				g_alphaBlendEnabled = blend;
				g_pMGameGLInterface->setAlphaBlendEnabled(blend);
			}
		}
		break;
	case 2:
	case 7:
		this->m_fZ = 0.8f;
		break;
	}
}

// Address: 0x00109FA0
// Status: matching
// Starts the fade in (direction 0, from the entry 0x74) or the fade out (1) of the pictures.
// The stores shared by both branches of case 0 are written once after the if/else: VC7 copies
// them into each branch, where written in both branches it hoists them above the test.
void CEntryPictures::StartPictureFade(int direction) {
	switch (direction) {
	case 1:
		if (this->fading != -1) {
			this->alpha = 0.0f;
			this->pulses = 0;
			this->alpha2 = 255.0f;
			this->state = 3;
			this->shown = this->current;
			this->fading = -1;
			return;
		}
		break;
	case 0:
		if (this->current != -1) {
			this->fading = this->current;
		} else {
			this->fading = 0;
			this->alpha = 0.0f;
			this->alpha2 = 0.0f;
		}
		this->counter = 0;
		this->state = 8;
		break;
	}
}

// Address: 0x0010A040
// Status: matching
BOOL CEntryPictures::IsFadeIdle() {
	return this->fading == -1;
}

// Address: 0x0010A050
// Status: matching
// Follows the entry of the window (CMissionWindow::GetPlayerWord(12)): a new entry fades in (state 3), none
// fades out (state 7). previous is stored once after the if/else (see StartPictureFade).
void CEntryPictures::FollowWindowEntry() {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	int entry = owner->GetPlayerWord(12);
	this->current = entry;
	if (this->previous != entry) {
		if (entry >= 0) {
			this->alpha = 0.0f;
			this->alpha2 = 0.0f;
			this->pulse = 0.0f;
			this->pulses = 0;
			this->state = 3;
			this->shown = entry;
		} else {
			this->state = 7;
		}
		this->previous = entry;
	}
}

// 0x0010A0C0 is the scalar deleting destructor (slot 0), generated here.
