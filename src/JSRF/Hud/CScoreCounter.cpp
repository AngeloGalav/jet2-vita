/* JSRF Decompilation: JSRF/Hud/CScoreCounter.cpp
Object 0x0010A390-0x0010ABCF: the action CScoreCounter (vtable 0x001D20A0, 16 slots; the
exception handler 0x00189BC8 serves its constructor and its destructor).


The counter shows seven digits of a number of the owner (CMissionWindow::GetPlayerWord(6)). When the number
changes, the digits that differ roll up by 19 pixels in 20 steps: the old glyph leaves at the
top and the new one comes in from below.

Not the disc's: on a window wider than 4:3 this part is drawn from the window's edge on its side (HudEdge.hpp), where
the host looked for it among the draws and moved it.
*/

#include "CScoreCounter.hpp"
#include "HudEdge.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"

// Address: 0x0010A390
// Status: matching
// Makes the counter for the given owner. Without a quad object (g_drawFactory refuses) the
// action deletes itself. The label's corners are raw copies in the original's store order, each
// sum before the copy of its result.
CScoreCounter::CScoreCounter(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(ownerId);
	this->shown = this->value = owner->GetPlayerWord(6);
	WriteDigits(this->value, 7, this->digits, 0);
	for (int i = 0; i < 7; i++) {
		this->next[i] = -1;
	}
	this->quad = NULL;
	this->state = 0;
	if (g_drawFactory->createChild(0xF, 0, &this->quad) < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		this->quad = NULL;
	} else {
		this->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));
		for (int i = 0; i < 4; i++) {
			this->frame[i].colour = -1;
			this->frame[i].specular_MAYBE = 0xFFFFFF;
			this->vertices[i].colour = -1;
			this->vertices[i].specular_MAYBE = 0xFFFFFF;
		}
		this->frame[0].x = g_plateGlyphs_MAYBE[7].u0;
		this->frame[0].y = g_plateGlyphs_MAYBE[7].v0;
		this->frame[1].x = g_slotOffsets[7][0] + this->frame[0].x;
		this->frame[1].y = this->frame[0].y;
		this->frame[2].x = this->frame[0].x;
		this->frame[2].y = g_slotOffsets[7][1] + this->frame[0].y;
		this->frame[3].x = this->frame[1].x;
		this->frame[3].y = this->frame[2].y;
		this->frame[0].u = g_hudSlotGlyphs[10].u0;
		this->frame[0].v = g_hudSlotGlyphs[10].v0;
		this->frame[1].u = g_hudSlotGlyphs[10].u1;
		this->frame[1].v = g_hudSlotGlyphs[10].v0;
		this->frame[2].u = g_hudSlotGlyphs[10].u0;
		this->frame[2].v = g_hudSlotGlyphs[10].v1;
		this->frame[3].u = g_hudSlotGlyphs[10].u1;
		this->frame[3].v = g_hudSlotGlyphs[10].v1;
	}
}

// Address: 0x0010A580
// Status: matching
CScoreCounter::~CScoreCounter() {
	if (this->quad != NULL) {
		this->quad->Release();
		this->quad = NULL;
	}
}

// Address: 0x0010A5E0
// Status: matching
// Follows the number of the owner. State 0 makes the digits of it, 1 waits for a new number
// (the digits that differ are kept in next, the equal ones are cleared) and 3 rolls them up for
// 20 steps.
void CScoreCounter::Exec0Default() {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	switch (this->state) {
	case 0:
		this->shown = this->value = owner->GetPlayerWord(6);
		WriteDigits(this->value, 7, this->digits, 0);
		for (int i = 0; i < 7; i++) {
			this->next[i] = -1;
		}
		this->state = 1;
	case 1:
		this->value = owner->GetPlayerWord(6);
		if (this->value != this->shown) {
			WriteDigits(this->shown, 7, this->digits, 0);
			WriteDigits(this->value, 7, this->next, 0);
			for (int i = 0; i < 7; i++) {
				if (this->next[i] == this->digits[i]) {
					this->next[i] = -1;
				}
			}
			this->shown = this->value;
			this->state = 3;
			this->counter = 0;
			this->slide = 0.0f;
		}
		break;
	case 3:
		this->counter++;
		float step = (float)this->counter * 0.05f;
		this->slide = step * 19.0f;
		if (this->counter > 0x13) {
			this->state = 1;
			for (int i = 0; i < 7; i++) {
				this->next[i] = -1;
			}
			WriteDigits(this->shown, 7, this->digits, 0);
		}
		break;
	}
}

// 0x0010ABB0 is the scalar deleting destructor (slot 0), generated here.

// Address: 0x0010A750
// Status: matching
// Passes 0, 3, 5 and 8 draw the seven digits as glyph quads (the owner must show the counter:
// bit 0x40000000 of its word at 0x16AC) and the label, in the viewport of the owner's player; a
// digit that rolls is drawn twice, the old glyph leaving at the top and the new one coming in
// from below. Passes 2 and 7 sort the action in front.
// Each quad is written out whole in vertex order, as in the other counters, the first x copy
// included in both arms: the compiler hoists that copy between the compare and the jump after
// registers are given, so the else arm reloads x where the first arm still holds it.
void CScoreCounter::DrawListDefault(unsigned phase) {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	switch (phase) {
	case 0:
	case 3:
	case 5:
	case 8:
		owner->SetCameraViewport(&g_playerViewports[owner->PlayerCursor()]);
		if (owner->partFlags & 0x40000000) {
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
				for (int i = 0; i < 7; i++) {
					if (this->next[i] == -1) {
						this->vertices[0].x = g_digitPositions[i][0];
						this->vertices[0].y = g_digitPositions[i][1];
						this->vertices[1].x = this->vertices[0].x + 16.0f;
						this->vertices[1].y = this->vertices[0].y;
						this->vertices[2].x = this->vertices[0].x;
						this->vertices[2].y = this->vertices[0].y + 19.0f;
						this->vertices[3].x = this->vertices[0].x + 16.0f;
						this->vertices[3].y = this->vertices[0].y + 19.0f;
						this->vertices[0].u = g_hudDigitGlyphs[this->digits[i]].u0;
						this->vertices[0].v = g_hudDigitGlyphs[this->digits[i]].v0;
						this->vertices[1].u = g_hudDigitGlyphs[this->digits[i]].u1;
						this->vertices[1].v = g_hudDigitGlyphs[this->digits[i]].v0;
						this->vertices[2].u = g_hudDigitGlyphs[this->digits[i]].u0;
						this->vertices[2].v = g_hudDigitGlyphs[this->digits[i]].v1;
						this->vertices[3].u = g_hudDigitGlyphs[this->digits[i]].u1;
						this->vertices[3].v = g_hudDigitGlyphs[this->digits[i]].v1;
						HudWriteQuad(this->quad, this->vertices, FALSE, HudDx(-1));
					} else {
						this->vertices[0].x = g_digitPositions[i][0];
						this->vertices[0].y = g_digitPositions[i][1] - this->slide;
						this->vertices[1].x = this->vertices[0].x + 16.0f;
						this->vertices[1].y = this->vertices[0].y;
						this->vertices[2].x = this->vertices[0].x;
						this->vertices[2].y = this->vertices[0].y + 19.0f;
						this->vertices[3].x = this->vertices[0].x + 16.0f;
						this->vertices[3].y = this->vertices[0].y + 19.0f;
						this->vertices[0].u = g_hudDigitGlyphs[this->digits[i]].u0;
						this->vertices[0].v = g_hudDigitGlyphs[this->digits[i]].v0;
						this->vertices[1].u = g_hudDigitGlyphs[this->digits[i]].u1;
						this->vertices[1].v = g_hudDigitGlyphs[this->digits[i]].v0;
						this->vertices[2].u = g_hudDigitGlyphs[this->digits[i]].u0;
						this->vertices[2].v = g_hudDigitGlyphs[this->digits[i]].v1;
						this->vertices[3].u = g_hudDigitGlyphs[this->digits[i]].u1;
						this->vertices[3].v = g_hudDigitGlyphs[this->digits[i]].v1;
						HudWriteQuad(this->quad, this->vertices, FALSE, HudDx(-1));
						this->vertices[0].x = g_digitPositions[i][0];
						this->vertices[0].y = (g_digitPositions[i][1] + 19.0f) - this->slide;
						this->vertices[1].x = this->vertices[0].x + 16.0f;
						this->vertices[1].y = this->vertices[0].y;
						this->vertices[2].x = this->vertices[0].x;
						this->vertices[2].y = this->vertices[0].y + 19.0f;
						this->vertices[3].x = this->vertices[0].x + 16.0f;
						this->vertices[3].y = this->vertices[0].y + 19.0f;
						this->vertices[0].u = g_hudDigitGlyphs[this->next[i]].u0;
						this->vertices[0].v = g_hudDigitGlyphs[this->next[i]].v0;
						this->vertices[1].u = g_hudDigitGlyphs[this->next[i]].u1;
						this->vertices[1].v = g_hudDigitGlyphs[this->next[i]].v0;
						this->vertices[2].u = g_hudDigitGlyphs[this->next[i]].u0;
						this->vertices[2].v = g_hudDigitGlyphs[this->next[i]].v1;
						this->vertices[3].u = g_hudDigitGlyphs[this->next[i]].u1;
						this->vertices[3].v = g_hudDigitGlyphs[this->next[i]].v1;
						HudWriteQuad(this->quad, this->vertices, FALSE, HudDx(-1));
					}
				}
				HudWriteQuad(this->quad, this->frame, FALSE, HudDx(-1));
				this->saved = this->quad->EndBatch();
				this->quad->SetScale(1.4f, 0.0f);
				this->quad->DrawQuads(this->saved);
			}
			if (g_alphaBlendEnabled != blend) {
				g_alphaBlendEnabled = blend;
				g_pMGameGLInterface->setAlphaBlendEnabled(blend);
			}
		}
		owner->SetCameraScreenViewport();
		return;
	case 2:
	case 7:
		this->m_fZ = 0.9f;
		break;
	}
}

// Address: 0x0010ABB0
// Status: matching
// CScoreCounter::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00220C80
float g_digitPositions[7][2] = { { 51.0f, 42.0f }, { 67.0f, 42.0f }, { 83.0f, 42.0f }, { 99.0f, 42.0f }, { 115.0f, 42.0f }, { 131.0f, 42.0f }, { 147.0f, 42.0f } };

// Address: 0x00220CB8
D3DRECT g_playerViewports[11] = {
	{ 0x33, 0x2a, 0xd2, 0x3d },
	{ 0x33, 0x2a, 0xd2, 0x3d },
	{ 0x13, 0x20, 0xb2, 0x33 },
	{ 0x13, 0x20, 0xb2, 0x33 },
	{ 0x13, 0x20, 0xb2, 0x33 },
	{ 0x13, 0x20, 0xb2, 0x33 },
	{ 0x13, 0x20, 0xb2, 0x33 },
	{ 0x13, 0x20, 0xb2, 0x33 },
	{ 0x13, 0x20, 0xb2, 0x33 },
	{ 0x13, 0x20, 0xb2, 0x33 },
	{ 0x13, 0x20, 0xb2, 0x33 }
};

