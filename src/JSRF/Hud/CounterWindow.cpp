/* JSRF Decompilation: JSRF/Hud/CounterWindow.cpp
Object 0x000FFB90-0x001005ED: the action CCounterWindow (vtable 0x001D1CB0, 16
slots; the exception handler 0x00189828 serves its constructor and destructor).

The window is the counter of a mission manager window: the owner (an
CMissionWindow found by id) answers GetPlayerWord(0xD, 0xE, 0xF) with three
numbers that WriteDigits turns into glyph indices (digits0 and digits1 have
four digits, digits2 eight). The glyphs are quads of
the texture FileGet(eFILETYPE_SPRNORM, 0, 0, 0), slid in from the left by
`slide` and faded by `alpha` (the first two numbers) and `alpha2` (the third).

Data: 0x0021FEF0-0x0021FF6F (the x of the glyphs: 4 + 4 + 8 positions); the six
floats at 0x0021FF70-0x0021FF87 are not read by this object's code.

Not the disc's: on a window wider than 4:3 this part is drawn from the window's edge on its side (HudEdge.hpp), where
the host looked for it among the draws and moved it.
*/

#include "CounterWindow.hpp"
#include "HudEdge.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"

// The x of the glyphs of the first number, of the second, and of the third
// Address: 0x0021FEF0
static GlyphPosition g_firstNumberGlyphs[4] = {
	{ 51.0f, 79.0f }, { 67.0f, 79.0f }, { 83.0f, 79.0f }, { 99.0f, 79.0f },
};
// Address: 0x0021FF10
static GlyphPosition g_secondNumberGlyphs[4] = {
	{ 131.0f, 79.0f }, { 147.0f, 79.0f }, { 163.0f, 79.0f }, { 179.0f, 79.0f },
};
// Address: 0x0021FF30
static GlyphPosition g_thirdNumberGlyphs[8] = {
	{ 91.0f, 79.0f }, { 107.0f, 79.0f }, { 123.0f, 79.0f }, { 139.0f, 79.0f },
	{ 155.0f, 79.0f }, { 171.0f, 79.0f }, { 187.0f, 79.0f }, { 203.0f, 79.0f },
};

// Address: 0x000FFB90
// Status: matching
// Makes the window for ownerId (the object that counts), of the row `row`.
CCounterWindow::CCounterWindow(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, int row, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	this->kind = row;
	this->quad = NULL;
	this->value0 = 0;
	this->value1 = 0;
	this->value2 = 0;
	this->slide = 0.0f;
	this->alpha2 = 0.0f;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(ownerId);
	this->shown0 = this->value0 = owner->GetPlayerWord(0xD);
	this->shown1 = this->value1 = owner->GetPlayerWord(0xE);
	this->shown2 = this->value2 = owner->GetPlayerWord(0xF);
	WriteDigits(this->value0, 4, this->digits0, -1);
	WriteDigits(this->value1, 4, this->digits1, -1);
	WriteDigits(this->value2, 8, this->digits2, -1);
	this->state = 0;
	this->counter = 0;
	this->alpha = 1.0f;
	if (g_drawFactory->createChild(0x10, 0, &this->quad) < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		this->quad = NULL;
	} else {
		this->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));
	}
}

// Address: 0x000FFD10
// Status: matching
CCounterWindow::~CCounterWindow() {
	if (this->quad != NULL) {
		this->quad->Release();
		this->quad = NULL;
	}
}

// Address: 0x000FFD70
// Status: matching
// Follows the numbers of the owner: new digits slide the window in again. The
// states: 0 starts (falls into 2), 2 slides in (0.1 per frame), 1 fades in the
// third number, 3 waits 0x78 frames, 4 slides in again, 5 fades out, 6 deletes.
void CCounterWindow::Exec0Default() {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	if (owner != NULL) {
		this->value0 = owner->GetPlayerWord(0xD);
		this->value1 = owner->GetPlayerWord(0xE);
		this->value2 = owner->GetPlayerWord(0xF);
		if (this->value0 != this->shown0 || this->value1 != this->shown1 || this->value2 != this->shown2) {
			this->shown0 = this->value0;
			this->shown1 = this->value1;
			this->shown2 = this->value2;
			WriteDigits(this->value0, 4, this->digits0, -1);
			WriteDigits(this->value1, 4, this->digits1, -1);
			WriteDigits(this->value2, 8, this->digits2, -1);
			this->counter = 0;
			this->alpha = 1.0f;
			this->slide = 0.0f;
			if (this->state >= 3) {
				this->state = 4;
			}
		}
		switch (this->state) {
		case 0:
			this->counter = 0;
			this->alpha = 1.0f;
			this->slide = 0.0f;
			this->alpha2 = 0.0f;
			this->state = 2;
		case 2:
			this->slide += 0.1f;
			if (this->slide >= 1.0f) {
				this->slide = 1.0f;
				this->state = 1;
			}
			break;
		case 1:
			this->alpha2 += 0.1f;
			if (this->alpha2 >= 1.0f) {
				this->alpha2 = 1.0f;
				this->state = 3;
			}
			break;
		case 3:
			this->counter++;
			if (this->counter > 0x78) {
				this->state = 5;
			}
			break;
		case 4:
			this->slide += 0.1f;
			if (this->slide >= 1.0f) {
				this->slide = 1.0f;
				this->state = 3;
			}
			break;
		case 5:
			this->alpha -= (1.0f / 30.0f);
			if (this->alpha < 0.0f) {
				this->alpha = 0.0f;
				this->state = 6;
			}
			break;
		case 6:
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
			break;
		}
	}
}

// Address: 0x000FFFD0
// Status: matching
// Passes 0, 3, 5 and 8 draw the numbers as glyph quads (the owner must show the
// window: bit 0x100 of its word at 0x16AC) and the label; passes 2 and 7 sort
// the action in front.
void CCounterWindow::DrawListDefault(unsigned phase) {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	if (owner != NULL) {
		switch (phase) {
		case 0:
		case 3:
		case 5:
		case 8:
			if (this->alpha > 0.0f) {
				DWORD colour = rint(this->alpha * 255.0f) << 24 | 0xE6C800;
				DWORD colour2;
				if (this->alpha2 < 1.0f) {
					colour2 = rint(this->alpha2 * 255.0f) << 24 | 0xE6C800;
				} else {
					colour2 = colour;
				}
				if (owner->partFlags & 0x100) {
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
						for (int i = 0; i < 4; i++) {
							if (this->digits0[i] != -1) {
								this->vertices[0].colour = colour;
								this->vertices[1].colour = colour;
								this->vertices[2].colour = colour;
								this->vertices[3].colour = colour;
								this->vertices[0].x = g_firstNumberGlyphs[i].x - (g_firstNumberGlyphs[0].x + g_thirdNumberGlyphs[5].x + 16.0f) * (1.0f - this->slide);
								this->vertices[0].y = g_textRowPositions_MAYBE[this->kind][1];
								this->vertices[1].x = this->vertices[0].x + 16.0f;
								this->vertices[1].y = this->vertices[0].y;
								this->vertices[2].x = this->vertices[0].x;
								this->vertices[2].y = this->vertices[0].y + 19.0f;
								this->vertices[3].x = this->vertices[0].x + 16.0f;
								this->vertices[3].y = this->vertices[0].y + 19.0f;
								this->vertices[0].u = g_hudDigitGlyphs[this->digits0[i]].u0;
								this->vertices[0].v = g_hudDigitGlyphs[this->digits0[i]].v0;
								this->vertices[1].u = g_hudDigitGlyphs[this->digits0[i]].u1;
								this->vertices[1].v = g_hudDigitGlyphs[this->digits0[i]].v0;
								this->vertices[2].u = g_hudDigitGlyphs[this->digits0[i]].u0;
								this->vertices[2].v = g_hudDigitGlyphs[this->digits0[i]].v1;
								this->vertices[3].u = g_hudDigitGlyphs[this->digits0[i]].u1;
								this->vertices[3].v = g_hudDigitGlyphs[this->digits0[i]].v1;
								HudWriteQuad(this->quad, this->vertices, FALSE, HudDx(-1));
							}
							if (this->digits1[i] != -1) {
								this->vertices[0].colour = colour;
								this->vertices[1].colour = colour;
								this->vertices[2].colour = colour;
								this->vertices[3].colour = colour;
								this->vertices[0].x = g_secondNumberGlyphs[i].x - (g_firstNumberGlyphs[0].x + g_thirdNumberGlyphs[5].x + 16.0f) * (1.0f - this->slide);
								this->vertices[0].y = g_textRowPositions_MAYBE[this->kind][1];
								this->vertices[1].x = this->vertices[0].x + 16.0f;
								this->vertices[1].y = this->vertices[0].y;
								this->vertices[2].x = this->vertices[0].x;
								this->vertices[2].y = this->vertices[0].y + 19.0f;
								this->vertices[3].x = this->vertices[0].x + 16.0f;
								this->vertices[3].y = this->vertices[0].y + 19.0f;
								this->vertices[0].u = g_hudDigitGlyphs[this->digits1[i]].u0;
								this->vertices[0].v = g_hudDigitGlyphs[this->digits1[i]].v0;
								this->vertices[1].u = g_hudDigitGlyphs[this->digits1[i]].u1;
								this->vertices[1].v = g_hudDigitGlyphs[this->digits1[i]].v0;
								this->vertices[2].u = g_hudDigitGlyphs[this->digits1[i]].u0;
								this->vertices[2].v = g_hudDigitGlyphs[this->digits1[i]].v1;
								this->vertices[3].u = g_hudDigitGlyphs[this->digits1[i]].u1;
								this->vertices[3].v = g_hudDigitGlyphs[this->digits1[i]].v1;
								HudWriteQuad(this->quad, this->vertices, FALSE, HudDx(-1));
							}
						}
						if (this->alpha2 > 0.0f) {
							for (int i = 0; i < 8; i++) {
								if (this->digits2[i] != -1) {
									this->vertices[0].colour = colour2;
									this->vertices[1].colour = colour2;
									this->vertices[2].colour = colour2;
									this->vertices[3].colour = colour2;
									this->vertices[0].x = g_thirdNumberGlyphs[i].x;
									this->vertices[0].y = g_textRowPositions_MAYBE[this->kind][1] + 28.0f;
									this->vertices[1].x = this->vertices[0].x + 16.0f;
									this->vertices[1].y = this->vertices[0].y;
									this->vertices[2].x = this->vertices[0].x;
									this->vertices[2].y = this->vertices[0].y + 19.0f;
									this->vertices[3].x = this->vertices[0].x + 16.0f;
									this->vertices[3].y = this->vertices[0].y + 19.0f;
									this->vertices[0].u = g_hudDigitGlyphs[this->digits2[i]].u0;
									this->vertices[0].v = g_hudDigitGlyphs[this->digits2[i]].v0;
									this->vertices[1].u = g_hudDigitGlyphs[this->digits2[i]].u1;
									this->vertices[1].v = g_hudDigitGlyphs[this->digits2[i]].v0;
									this->vertices[2].u = g_hudDigitGlyphs[this->digits2[i]].u0;
									this->vertices[2].v = g_hudDigitGlyphs[this->digits2[i]].v1;
									this->vertices[3].u = g_hudDigitGlyphs[this->digits2[i]].u1;
									this->vertices[3].v = g_hudDigitGlyphs[this->digits2[i]].v1;
									HudWriteQuad(this->quad, this->vertices, FALSE, HudDx(-1));
								}
							}
						}
						this->saved = this->quad->EndBatch();
						this->quad->SetScale(1.4f, 0.0f);
						this->quad->DrawQuads(this->saved);
					}
					// port: the disc's sign is the wide X of the Japanese sheet (0x8277, at 0.7), which is drawn as small as it is on
					// the disc and was soft beside the digits; the Latin sheet's X, which is drawn large (hd), over the same place
					// at the same size (measured: the wide one's ink is 11.7 by 12.9 from 2.5, 3.3)
					drawText(HudDx(-1) + 115.0f - 0.2f - (g_firstNumberGlyphs[0].x + g_thirdNumberGlyphs[5].x + 16.0f) * (1.0f - this->slide),
					         g_textRowPositions_MAYBE[this->kind][1] + 0.65f, 1.1f, colour, 1.05f, 0.63f, "X");
					if (g_alphaBlendEnabled != blend) {
						g_alphaBlendEnabled = blend;
						g_pMGameGLInterface->setAlphaBlendEnabled(blend);
					}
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

// 0x001005D0 is the scalar deleting destructor (slot 0), generated here.

// Address: 0x001005D0
// Status: matching
// CCounterWindow::`scalar_deleting_destructor', generated with the vtable.


// Address: 0x0021FF70
float g_unusedCounterPairs[6] = {
	50.0f, 25.0f, 100.0f, 50.0f, 150.0f, 75.0f
};
