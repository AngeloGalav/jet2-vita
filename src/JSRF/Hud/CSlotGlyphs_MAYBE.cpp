/* JSRF Decompilation: JSRF/Hud/CSlotGlyphs_MAYBE.cpp
Object 0x00102920-0x0010303D: the action CSlotGlyphs_MAYBE (vtable 0x001D1E18, 16
slots; the exception handler 0x001898D8 serves its constructor and its
destructor).


The two strips of four vertices are put at the place of the window of the
player's camera layout (tables at 0x00220260 and 0x00220960); the constructor and
Exec0Default compute the same corners.

Not the disc's: the slot is the player's place in a race, and the disc's tables are of the versus game's four (a digit
and its "st", "nd", "rd" or "th"). A race of the online world has up to 29 racers, whose places past the fourth read
past the tables and drew whatever was there, the whole sheet over the place. Any place is drawn here: its last digit,
the plate of its ending, and from the tenth its first digit in a third quad left of the other (the batch has room
for three).
*/

#include "CSlotGlyphs_MAYBE.hpp"
#include "HudEdge.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"

// The row of the digits' table for a place (the disc's own row for the versus game's places, the digit they are), of
// the plates' and their offsets' (1 "st", 2 "nd", 3 "rd", 4 "th"), and the digit in front from the tenth place.
static int Place(int slot) { return slot < 0 ? 0 : slot > 99 ? 99 : slot; }
static int Digit(int slot) { return Place(slot) % 10; }
static int Plate(int slot) {
	slot = Place(slot);
	if (slot <= 4) return slot;
	return slot % 10 >= 1 && slot % 10 <= 3 && slot / 10 != 1 ? slot % 10 : 4;
}
static const float TENS_LEFT = 20.0f;   // how far left of the last digit the first is

// Address: 0x00102920
// Status: matching
// Makes the strips for the owner ownerId (a player object). Without a quad
// object (g_drawFactory refuses) the action deletes itself.
CSlotGlyphs_MAYBE::CSlotGlyphs_MAYBE(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	this->quad = NULL;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(ownerId);
	this->slotMade = this->slot = owner->GetPlayerWord(8);
	this->player = owner->PlayerCursor();
	this->phase = 0;
	this->spare_MAYBE = 0;
	this->alpha = 0xFF;
	if (g_drawFactory->createChild(3, 0, &this->quad) < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		this->quad = NULL;
	} else {
		this->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));
		for (int i = 0; i < 4; i++) {
			this->vertices[0][i].colour = -1;
			this->vertices[0][i].specular_MAYBE = 0xFFFFFF;
			this->vertices[1][i].colour = -1;
			this->vertices[1][i].specular_MAYBE = 0xFFFFFF;
		}
		this->vertices[0][0].x = g_windowOriginX + g_cameraLayoutOffsets[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0];
		this->vertices[0][0].y = g_windowOriginY + g_cameraLayoutOffsets[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1];
		this->vertices[0][1].x = this->vertices[0][0].x + 25.0f;
		this->vertices[0][1].y = this->vertices[0][0].y;
		this->vertices[0][2].x = this->vertices[0][0].x;
		this->vertices[0][2].y = this->vertices[0][0].y + 27.0f;
		this->vertices[0][3].x = this->vertices[0][1].x;
		this->vertices[0][3].y = this->vertices[0][2].y;
		this->vertices[1][0].x = g_cameraLayoutOffsets[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_slotOffsets[Plate(this->slot)][0];
		this->vertices[1][0].y = g_cameraLayoutOffsets[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_slotOffsets[Plate(this->slot)][1];
		this->vertices[1][1].x = g_slotSizes[Plate(this->slot)][0] + this->vertices[1][0].x;
		this->vertices[1][1].y = this->vertices[1][0].y;
		this->vertices[1][2].x = this->vertices[1][0].x;
		this->vertices[1][2].y = g_slotSizes[Plate(this->slot)][1] + this->vertices[1][0].y;
		this->vertices[1][3].x = this->vertices[1][1].x;
		this->vertices[1][3].y = this->vertices[1][2].y;
	}
}

// Address: 0x00102B90
// Status: matching
CSlotGlyphs_MAYBE::~CSlotGlyphs_MAYBE() {
	if (this->quad != NULL) {
		this->quad->Release();
		this->quad = NULL;
	}
}

// Address: 0x00102BF0
// Status: matching
// Follows the slot of the owner. Phase 0 and 1 put the strips at the place of the
// window (as the constructor does), phase 3 deletes the action.
void CSlotGlyphs_MAYBE::Exec0Default() {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	this->slot = owner->GetPlayerWord(8);
	switch (this->phase) {
	case 0:
		this->spare_MAYBE = 0;
		this->alpha = 0xFF;
		this->slotMade = this->slot;
		this->phase = 1;
	case 1:
		this->vertices[0][0].x = g_windowOriginX + g_cameraLayoutOffsets[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0];
		this->vertices[0][0].y = g_windowOriginY + g_cameraLayoutOffsets[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1];
		this->vertices[0][1].x = this->vertices[0][0].x + 25.0f;
		this->vertices[0][1].y = this->vertices[0][0].y;
		this->vertices[0][2].x = this->vertices[0][0].x;
		this->vertices[0][2].y = this->vertices[0][0].y + 27.0f;
		this->vertices[0][3].x = this->vertices[0][1].x;
		this->vertices[0][3].y = this->vertices[0][2].y;
		this->vertices[1][0].x = g_cameraLayoutOffsets[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_slotOffsets[Plate(this->slot)][0];
		this->vertices[1][0].y = g_cameraLayoutOffsets[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_slotOffsets[Plate(this->slot)][1];
		this->vertices[1][1].x = g_slotSizes[Plate(this->slot)][0] + this->vertices[1][0].x;
		this->vertices[1][1].y = this->vertices[1][0].y;
		this->vertices[1][2].x = this->vertices[1][0].x;
		this->vertices[1][2].y = g_slotSizes[Plate(this->slot)][1] + this->vertices[1][0].y;
		this->vertices[1][3].x = this->vertices[1][1].x;
		this->phase = 2;
		this->vertices[1][3].y = this->vertices[1][2].y;
		break;
	case 3:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x00102DB0
// Status: matching
// Passes 0, 3, 5 and 8 draw the two strips as glyph quads (the owner must show the
// window: bit 0x800000 of its word at 0x16AC) with the alpha as the top byte of
// the colour; passes 2 and 7 sort the action in front. The coordinates of the second strip
// come from the glyph table by the slot, as raw dword copies.
void CSlotGlyphs_MAYBE::DrawListDefault(unsigned phase) {
	if (this->phase == 2) {
		DWORD colour = this->alpha << 24 | 0xFFFFFF;
		CActBase * owner = g_lpActMan->GetAction(this->ownerId);
		switch (phase) {
		case 0:
		case 3:
		case 5:
		case 8:
			if (((CMissionWindow *)owner)->partFlags & 0x800000) {
				BOOL blend = g_alphaBlendEnabled;
				if (g_alphaBlendEnabled != TRUE) {
					g_alphaBlendEnabled = TRUE;
					g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
				}
				if (g_texIndexPerStage[0] != this->texIndex) {
					g_texIndexPerStage[0] = this->texIndex;
					g_pMGameGLInterface->setTextureByIndex(0, this->texIndex);
				}
				if (g_texIndexPerStage[1] != -1) {
					g_texIndexPerStage[1] = -1;
					g_pMGameGLInterface->setTextureByIndex(1, -1);
				}
				if (this->quad->BeginBatch() >= 0) {
					this->vertices[0][0].colour = colour;
					this->vertices[0][1].colour = colour;
					this->vertices[0][2].colour = colour;
					this->vertices[0][3].colour = colour;
					this->vertices[0][0].u = g_hudSlotGlyphs[Digit(this->slot)].u0;
					this->vertices[0][0].v = g_hudSlotGlyphs[Digit(this->slot)].v0;
					this->vertices[0][1].u = g_hudSlotGlyphs[Digit(this->slot)].u1;
					this->vertices[0][1].v = g_hudSlotGlyphs[Digit(this->slot)].v0;
					this->vertices[0][2].u = g_hudSlotGlyphs[Digit(this->slot)].u0;
					this->vertices[0][2].v = g_hudSlotGlyphs[Digit(this->slot)].v1;
					this->vertices[0][3].u = g_hudSlotGlyphs[Digit(this->slot)].u1;
					this->vertices[0][3].v = g_hudSlotGlyphs[Digit(this->slot)].v1;
					HudWriteQuad(this->quad, this->vertices[0], FALSE, HudDx(1));
					this->vertices[1][0].colour = colour;
					this->vertices[1][1].colour = colour;
					this->vertices[1][2].colour = colour;
					this->vertices[1][3].colour = colour;
					this->vertices[1][0].u = g_plateGlyphs_MAYBE[Plate(this->slot)].u0;
					this->vertices[1][0].v = g_plateGlyphs_MAYBE[Plate(this->slot)].v0;
					this->vertices[1][1].u = g_plateGlyphs_MAYBE[Plate(this->slot)].u1;
					this->vertices[1][1].v = g_plateGlyphs_MAYBE[Plate(this->slot)].v0;
					this->vertices[1][2].u = g_plateGlyphs_MAYBE[Plate(this->slot)].u0;
					this->vertices[1][2].v = g_plateGlyphs_MAYBE[Plate(this->slot)].v1;
					this->vertices[1][3].u = g_plateGlyphs_MAYBE[Plate(this->slot)].u1;
					this->vertices[1][3].v = g_plateGlyphs_MAYBE[Plate(this->slot)].v1;
					HudWriteQuad(this->quad, this->vertices[1], FALSE, HudDx(1));
					if (Place(this->slot) >= 10) {
						MenuVertex tens[4];
						const HudGlyph & glyph = g_hudSlotGlyphs[Place(this->slot) / 10];
						for (int i = 0; i < 4; i++) {
							tens[i] = this->vertices[0][i];
							tens[i].x -= TENS_LEFT;
							tens[i].u = i & 1 ? glyph.u1 : glyph.u0;
							tens[i].v = i & 2 ? glyph.v1 : glyph.v0;
						}
						HudWriteQuad(this->quad, tens, FALSE, HudDx(1));
					}
					this->saved = this->quad->EndBatch();
					this->quad->SetScale(1.4f, 0.0f);
					this->quad->DrawQuads(this->saved);
				}
				if (g_alphaBlendEnabled != blend) {
					g_alphaBlendEnabled = blend;
					g_pMGameGLInterface->setAlphaBlendEnabled(blend);
				}
			}
			break;
		case 2:
		case 7:
			this->m_fZ = 0.9f;
			break;
		}
	}
}

// 0x00103020 is the scalar deleting destructor (slot 0), generated here.

// Address: 0x00103020
// Status: matching
// CSlotGlyphs_MAYBE::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00220258
float g_windowOriginX = 530.0f;

// Address: 0x0022025C
float g_windowOriginY = 152.0f;

// Address: 0x00220260
float g_cameraLayoutOffsets[20][3] = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { -280.0f, 221.0f, 0.0f }, { 0.0f, 221.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { -280.0f, 46.0f, 0.0f }, { 0.0f, 46.0f, 0.0f }, { -120.0f, 254.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { -280.0f, 46.0f, 0.0f }, { 0.0f, 46.0f, 0.0f }, { -280.0f, 254.0f, 0.0f }, { 0.0f, 254.0f, 0.0f } };


extern HudGlyph g_hudSlotGlyphs[11];
