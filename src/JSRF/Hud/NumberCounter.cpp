/* JSRF Decompilation: JSRF/Hud/NumberCounter.cpp
Object 0x001047B0-0x00104DFD: the action CNumberCounter (vtable 0x001D1F18, 16 slots; the
exception handler 0x00189958 serves its constructor and its destructor).

Not the disc's: on a window wider than 4:3 this part is drawn from the window's edge on its side (HudEdge.hpp), where
the host looked for it among the draws and moved it.
*/

#include "NumberCounter.hpp"
#include "HudEdge.hpp"
#include "CSlotGlyphs_MAYBE.hpp"
#include "CSummaryGlyphs_MAYBE.hpp"
#include "CTickGauge.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"

// Address: 0x001047B0
// Status: matching
// Makes the counter of the number of the owner ownerId, shown in its row of the
// window. Without a quad object (g_drawFactory refuses) the action deletes itself.
CNumberCounter::CNumberCounter(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, int row, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	this->row = row;
	this->quad = NULL;
	this->state = 0;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(ownerId);
	this->shown = this->value = owner->GetPlayerWord(11) + 1;
	WriteDigits(this->value, 3, this->digits, 0);
	if (g_drawFactory->createChild(4, 0, &this->quad) < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		this->quad = NULL;
	} else {
		this->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));
		for (int i = 0; i < 4; i++) {
			this->vertices[i].colour = -1;
			this->vertices[i].specular_MAYBE = 0xFFFFFF;
			this->frame[i].colour = -1;
			this->frame[i].specular_MAYBE = 0xFFFFFF;
		}
		this->frame[0].u = g_numberFrameGlyph.u0;
		this->frame[0].v = g_numberFrameGlyph.v0;
		this->frame[1].u = g_numberFrameGlyph.u1;
		this->frame[1].v = g_numberFrameGlyph.v0;
		this->frame[2].u = g_numberFrameGlyph.u0;
		this->frame[2].v = g_numberFrameGlyph.v1;
		this->frame[3].u = g_numberFrameGlyph.u1;
		this->frame[3].v = g_numberFrameGlyph.v1;
	}
}

// Address: 0x00104930
// Status: matching
CNumberCounter::~CNumberCounter() {
	if (this->quad != NULL) {
		this->quad->Release();
		this->quad = NULL;
	}
}

// Address: 0x00104990
// Status: matching
// Follows the number of the owner: a new number starts again (state 0 plays the sound 0xF
// and falls into 1, which makes the digits). The states: 0 starts, 3 waits 0x78 frames, 5 fades out
// (10 of 255 per frame), 6 deletes.
void CNumberCounter::Exec0Default() {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	if (owner != NULL) {
		this->value = owner->GetPlayerWord(11) + 1;
		if (this->value != this->shown) {
			this->state = 0;
		}
		switch (this->state) {
		case 0:
			this->counter = 0;
			this->alpha = 0xFF;
			this->shown = this->value;
			this->state = 1;
			PlaySystemSound(0xF);
		case 1:
			WriteDigits(this->value, 3, this->digits, 0);
			this->state = 3;
			return;
		case 3:
			this->counter++;
			if (this->counter > 0x78) {
				this->state = 5;
				return;
			}
			break;
		case 5:
			this->alpha -= 10;
			if (this->alpha < 0) {
				this->alpha = 0;
				this->state = 6;
				return;
			}
			break;
		case 6:
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
			break;
		}
	}
}

// Address: 0x00104AB0
// Status: matching
// Passes 0, 3, 5 and 8 draw the three digits as glyph quads (the owner must show the
// counter: bit 0x100000 of its word at 0x16AC) and the label; passes 2 and 7 sort the
// action in front. As in CDigitCounter the original copies the y of the row and the x of
// the glyph as dwords.
void CNumberCounter::DrawListDefault(unsigned phase) {
	CActBase * owner = g_lpActMan->GetAction(this->ownerId);
	if (owner != NULL) {
		DWORD colour = this->alpha << 24 | 0xFFFFFF;
		switch (phase) {
		case 0:
		case 3:
		case 5:
		case 8:
			if (((CMissionWindow *)owner)->partFlags & 0x100000) {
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
					for (int i = 0; i < 3; i++) {
						this->vertices[0].colour = colour;
						this->vertices[1].colour = colour;
						this->vertices[2].colour = colour;
						this->vertices[3].colour = colour;
						this->vertices[0].x = g_textRowPositions_MAYBE[this->row][0] + g_counterDigitOffsets[i][0];
						this->vertices[0].y = g_textRowPositions_MAYBE[this->row][1];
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
					}
					this->frame[0].colour = colour;
					this->frame[1].colour = colour;
					this->frame[2].colour = colour;
					this->frame[3].colour = colour;
					this->frame[0].x = g_counterFrameX + g_textRowPositions_MAYBE[this->row][0];
					this->frame[0].y = g_textRowPositions_MAYBE[this->row][1];
					this->frame[1].x = g_counterFrameWidth + this->frame[0].x;
					this->frame[1].y = this->frame[0].y;
					this->frame[2].x = this->frame[0].x;
					this->frame[2].y = g_counterFrameHeight + this->frame[0].y;
					this->frame[3].x = this->frame[1].x;
					this->frame[3].y = this->frame[2].y;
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
			break;
		case 2:
		case 7:
			this->m_fZ = 0.9f;
			break;
		}
	}
}

// 0x00104DE0 is the scalar deleting destructor (slot 0), generated with the destructor.

// Address: 0x00104DE0
// Status: matching
// CNumberCounter::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00220808
HudGlyph g_numberFrameGlyph = { 0.5f, 0.1797f, 0.875f, 0.25f };

// Address: 0x00220818
float g_glyphUVs_MAYBE[4] = {
	0.0f, 0.25f, 0.207f, 0.457f
};

// Address: 0x00220828
HudGlyph g_hudGlyphs[6] = {
	{ 0.2349f, 0.3281f, 0.2768f, 0.3906f },
	{ 0.2148f, 0.2578f, 0.2969f, 0.3203f },
	{ 0.625f, 0.1055f, 0.6875f, 0.1797f },
	{ 0.2148f, 0.2578f, 0.2969f, 0.3203f },
	{ 0.2148f, 0.3281f, 0.2969f, 0.3906f },
	{ 0.0742f, 0.59f, 0.6602f, 0.655f }
};

// Address: 0x00220888
HudGlyph g_iconGlyph_MAYBE = { 0.9023f, 0.4023f, 0.9922f, 0.4922f };

// Address: 0x00220898
HudGlyph g_plateGlyphs_MAYBE[8] = {
	{ 0.8281f, 0.5f, 0.9961f, 0.5625f },
	{ 0.8789f, 0.1133f, 0.9922f, 0.1719f },
	{ 0.8789f, 0.1875f, 0.9922f, 0.2461f },
	{ 0.8789f, 0.2578f, 0.9922f, 0.3203f },
	{ 0.8789f, 0.332f, 0.9922f, 0.3945f },
	{ 0.2148f, 0.3281f, 0.2969f, 0.3906f },
	{ 0.2148f, 0.2578f, 0.2969f, 0.3203f },
	{ 163.0f, 40.0f, 113.0f, 76.0f }
};

// Address: 0x00220918
float g_counterFrameX = 45.0f;

// Address: 0x0022091C
float g_counterPlaces_MAYBE[3] = {
	135.0f, 11.0f, 351.0f
};

// Address: 0x00220928
float g_gaugeOffsets[6][2] = { { 395.0f, 42.0f }, { 395.0f, 42.0f }, { 329.0f, 29.0f }, { 436.0f, 422.0f }, { 436.0f, 422.0f }, { 436.0f, 422.0f } };

// Address: 0x00220958
float g_platePosX_MAYBE = 497.0f;

// Address: 0x0022095C
float g_platePosY_MAYBE = 118.0f;

// Address: 0x00220960
float g_slotOffsets[8][2] = { { 542.0f, 125.0f }, { 556.0f, 162.0f }, { 556.0f, 162.0f }, { 556.0f, 162.0f }, { 556.0f, 162.0f }, { 323.0f, 38.0f }, { 323.0f, 38.0f }, { 47.0f, 24.0f } };

// Address: 0x002209A0
float g_labelFrameWidth = 82.0f;

// Address: 0x002209A4
float g_labelFrameHeight = 18.0f;

// Address: 0x002209A8
float g_counterFrameWidth = 96.0f;

// Address: 0x002209AC
float g_counterFrameHeight = 18.0f;

// Address: 0x002209B0
float g_glyphSizes_MAYBE[2] = {
	53.0f, 53.0f
};

// Address: 0x002209B8
float g_gaugeSizes[6][2] = { { 190.5f, 16.0f }, { 190.5f, 16.0f }, { 16.0f, 19.0f }, { 150.0f, 16.0f }, { 150.0f, 16.0f }, { 150.0f, 16.0f } };

// Address: 0x002209E8
float g_plateWidth_MAYBE = 23.0f;

// Address: 0x002209EC
float g_plateHeight_MAYBE = 23.0f;

// Address: 0x002209F0
float g_slotSizes[13][2] = { { 43.0f, 16.0f }, { 29.0f, 15.0f }, { 29.0f, 15.0f }, { 29.0f, 15.0f }, { 29.0f, 15.0f }, { 127.0f, 9.6f }, { 127.0f, 9.6f }, { -32.0f, 24.0f }, { 1220.0f, 0.0f }, { 0.0f, 0.0f }, { 0.0f, 0.0f }, { 0.0f, 0.0f }, { 0.0f, 0.0f } };

// Address: 0x00220A58
D3DVECTOR g_defaultPosition_MAYBE = { -32.0f, 24.0f, 1220.0f };

// Address: 0x00220A68
float g_cameraPlaces_MAYBE[44] = {
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
	-32.0f, 24.0f, 1220.0f, -64.0f, 24.0f, 1220.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, -28.0f, 21.0f, 1300.0f, -36.0f,
	21.0f, 1300.0f, -32.0f, 26.0f, 1300.0f, 0.0f, 0.0f, 0.0f,
	-28.0f, 21.0f, 1300.0f, -36.0f, 21.0f, 1300.0f, -28.0f, 26.0f,
	1300.0f, -36.0f, 26.0f, 1300.0f
};
