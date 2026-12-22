/* JSRF Decompilation: JSRF/Hud/FillBar.cpp
Object 0x0010CF70-0x0010D81D: the action CFillBar (vtable 0x001D2328, 16 slots; the exception
handler 0x00189C48 serves its constructor and its destructor).

Not the disc's: on a window wider than 4:3 this part is drawn from the window's edge on its side (HudEdge.hpp), where
the host looked for it among the draws and moved it.
*/

#include <stdio.h>
#include "FillBar.hpp"
#include "CTextRenderer.hpp"
#include "HudEdge.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"

// Address: 0x0010CF70
// Status: matching
// The frame's y copy is a float assignment and its other corners raw copies (each sum before the
// copy of its result); the outline comes before the fill, whose corners are float assignments
// (the y values stay on the x87 stack across the texture coordinates).
// Makes the two quad objects and the three quads of the bar (frame, fill, cap) and the four
// vertices of the outline at the gauge places 4 and 5. Without a quad
// object (g_drawFactory refuses) the action deletes itself. Owner selectors 2 and 3 return
// float bits through eax; reinterpret the local result before storing the float member.
// This also reproduces the stores to a reused argument slot in the original.
CFillBar::CFillBar(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	this->quad = NULL;
	this->outline = NULL;
	this->texIndex = -1;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(ownerId);
	int maximum = owner->GetPlayerWord(2);
	this->maximum = *(float *)&maximum;
	int value = owner->GetPlayerWord(3);
	this->value = *(float *)&value;
	if (g_drawFactory->createChild(10, 0, &this->quad) < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		this->quad = NULL;
	} else if (g_drawFactory->createChild(1, 0, &this->outline) < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		this->outline = NULL;
	} else {
		this->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));
		for (int i = 0; i < 4; i++) {
			this->vertices[0][i].colour = -1;
			this->vertices[0][i].specular_MAYBE = 0xFFFFFF;
			this->vertices[1][i].colour = 0xFF0064BE;
			this->vertices[1][i].specular_MAYBE = 0xFFFFFF;
			this->vertices[2][i].colour = -1;
			this->vertices[2][i].specular_MAYBE = 0xFFFFFF;
			this->lines[i].colour = -1;
			this->lines[i].specular_MAYBE = 0xFFFFFF;
		}
		this->vertices[0][0].x = g_gaugeOffsets[4][0];
		this->vertices[0][0].y = g_gaugeOffsets[4][1];
		this->vertices[0][1].x = g_gaugeSizes[4][0] + this->vertices[0][0].x;
		this->vertices[0][1].y = this->vertices[0][0].y;
		this->vertices[0][2].x = this->vertices[0][0].x;
		this->vertices[0][2].y = g_gaugeSizes[4][1] + this->vertices[0][0].y;
		this->vertices[0][3].x = this->vertices[0][1].x;
		this->vertices[0][3].y = this->vertices[0][2].y;
		this->vertices[0][0].u = g_hudGlyphs[4].u0;
		this->vertices[0][0].v = g_hudGlyphs[4].v0;
		this->vertices[0][1].u = g_hudGlyphs[4].u1;
		this->vertices[0][1].v = g_hudGlyphs[4].v0;
		this->vertices[0][2].u = g_hudGlyphs[4].u0;
		this->vertices[0][2].v = g_hudGlyphs[4].v1;
		this->vertices[0][3].u = g_hudGlyphs[4].u1;
		this->vertices[0][3].v = g_hudGlyphs[4].v1;
		this->lines[0].x = g_gaugeOffsets[5][0];
		this->lines[0].y = g_gaugeOffsets[5][1];
		this->lines[1].x = g_gaugeSizes[5][0] + this->lines[0].x;
		this->lines[1].y = this->lines[0].y;
		this->lines[2].x = this->lines[0].x;
		this->lines[2].y = g_gaugeSizes[5][1] + this->lines[0].y;
		this->lines[3].x = this->lines[1].x;
		this->lines[3].y = this->lines[2].y;
		this->lines[0].u = g_hudGlyphs[5].u0;
		this->lines[0].v = g_hudGlyphs[5].v0;
		this->lines[1].u = g_hudGlyphs[5].u1;
		this->lines[1].v = g_hudGlyphs[5].v0;
		this->lines[2].u = g_hudGlyphs[5].u0;
		this->lines[2].v = g_hudGlyphs[5].v1;
		this->lines[3].u = g_hudGlyphs[5].u1;
		this->lines[3].v = g_hudGlyphs[5].v1;
		this->vertices[1][0].x = this->vertices[0][0].x;
		this->vertices[1][0].y = this->vertices[0][0].y;
		this->vertices[1][2].x = this->vertices[0][0].x;
		this->vertices[1][2].y = this->vertices[0][2].y;
		this->vertices[1][0].u = g_hudGlyphs[3].u0;
		this->vertices[1][0].v = g_hudGlyphs[3].v0;
		this->vertices[1][1].u = g_hudGlyphs[3].u1;
		this->vertices[1][1].v = g_hudGlyphs[3].v0;
		this->vertices[1][2].u = g_hudGlyphs[3].u0;
		this->vertices[1][2].v = g_hudGlyphs[3].v1;
		this->vertices[1][3].u = g_hudGlyphs[3].u1;
		this->vertices[1][3].v = g_hudGlyphs[3].v1;
		this->vertices[1][1].x = this->vertices[1][0].x;
		this->vertices[1][1].y = this->vertices[1][0].y;
		this->vertices[1][3].x = this->vertices[1][1].x;
		this->vertices[1][3].y = this->vertices[1][2].y;
		this->vertices[1][1].colour = 0xFF1DD484;
		this->vertices[1][3].colour = 0xFF1DD484;
	}
}

// Address: 0x0010D300
// Status: matching
CFillBar::~CFillBar() {
	if (this->quad != NULL) {
		this->quad->Release();
		this->quad = NULL;
	}
	if (this->outline != NULL) {
		this->outline->Release();
		this->outline = NULL;
	}
}

// Address: 0x0010D380
// Status: matching
// The corners are set one vertex after the other, x before y: the sum for the right side first, then the three raw
// copies. The copies are of words (plain float copies make the copy of x an fst/fstp where the original reloads it
// as an integer). The value comes back from GetPlayerWord as the bits of a float; assigning the float local to the
// field gives the original's ecx copy stored after the compare.
// Follows the value of the owner: the right side of the fill moves with value / maximum of the full
// width (g_gaugeSizes[3]) and the colour of the right side goes from green to blue with the ratio.
void CFillBar::Exec0Default() {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	int raw = owner->GetPlayerWord(3);
	float current = *(float *)&raw;
	this->value = current;
	if (current > this->maximum) {
		this->value = this->maximum;
	}
	float ratio = this->value / this->maximum;
	float fill = g_gaugeSizes[3][0] * ratio;
	this->vertices[1][1].x = fill + this->vertices[1][0].x;
	this->vertices[1][1].y = this->vertices[1][0].y;
	this->vertices[1][3].x = this->vertices[1][1].x;
	this->vertices[1][3].y = this->vertices[1][2].y;
	UINT colour = (tint(ratio * -100.0f) + 100) * 0x100 | ((UINT)tint(ratio * 255.0f) | 0xFFFFFF00) << 16 | tint(ratio * -190.0f) + 0xBE;
	this->vertices[1][1].colour = colour;
	this->vertices[1][3].colour = colour;
}

// Address: 0x0010D480
// Status: matching
// Passes 0, 3, 5 and 8 draw while the owner shows its gauge (bit 25 of its word at 0x16AC): the
// outline from its four vertices, then the bar from two quads at the places of the table at
// g_fillBarCells (cells 0 and 6), the frame and the fill. Pass 2 and 7 sort the gauge in front.
// The state that ends the quads is read uninitialised when no quad object can draw (the original
// has the same defect: it keeps the value of its register).
static float s_speedShown;
static int   s_barsShown;
static CFillBar * s_lastBar;   // (a bar is drawn in more than one pass)

void CFillBar::DrawListDefault(unsigned phase) {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	UINT state;
	switch (phase) {
	case 0:
	case 3:
	case 5:
	case 8:
		if (owner->partFlags & 0x2000000) {
			int raw = owner->GetPlayerWord(3);
			s_speedShown = *(float *)&raw;
			if (s_lastBar != this) s_barsShown++;
			s_lastBar = this;
			g_pMGameGLInterface->SetAlphaTestEnable(FALSE);
			BOOL blend = g_alphaBlendEnabled;
			if (g_alphaBlendEnabled != TRUE) {
				g_alphaBlendEnabled = TRUE;
				g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
			}
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}
			if (g_texIndexPerStage[0] != this->texIndex) {
				g_texIndexPerStage[0] = this->texIndex;
				g_pMGameGLInterface->setTextureByIndex(0, this->texIndex);
			}
			if (this->outline != NULL) {
				if (this->outline->BeginBatch() >= 0) {
					HudWriteQuad(this->outline, this->lines, 2, HudDx(1));
					state = this->outline->EndBatch();
				}
				this->outline->SetScale(1.4f, 0.0f);
				this->outline->DrawQuads(state);
			}
			if (this->quad != NULL) {
				if (this->quad->BeginBatch() >= 0) {
					this->vertices[2][0].x = g_fillBarCells[0].x;
					this->vertices[2][0].y = g_fillBarCells[0].y;
					this->vertices[2][1].x = g_fillBarCells[0].width + this->vertices[2][0].x;
					this->vertices[2][1].y = this->vertices[2][0].y;
					this->vertices[2][2].x = this->vertices[2][0].x;
					this->vertices[2][2].y = g_fillBarCells[0].height + this->vertices[2][0].y;
					this->vertices[2][3].x = this->vertices[2][1].x;
					this->vertices[2][3].y = this->vertices[2][2].y;
					this->vertices[2][0].u = g_fillBarCells[0].glyph.u0;
					this->vertices[2][0].v = g_fillBarCells[0].glyph.v0;
					this->vertices[2][1].u = g_fillBarCells[0].glyph.u1;
					this->vertices[2][1].v = g_fillBarCells[0].glyph.v0;
					this->vertices[2][2].u = g_fillBarCells[0].glyph.u0;
					this->vertices[2][2].v = g_fillBarCells[0].glyph.v1;
					this->vertices[2][3].u = g_fillBarCells[0].glyph.u1;
					this->vertices[2][3].v = g_fillBarCells[0].glyph.v1;
					HudWriteQuad(this->quad, this->vertices[2], FALSE, HudDx(1));
					this->vertices[2][0].x = g_fillBarCells[6].x;
					this->vertices[2][0].y = g_fillBarCells[6].y;
					this->vertices[2][1].x = g_fillBarCells[6].width + this->vertices[2][0].x;
					this->vertices[2][1].y = this->vertices[2][0].y;
					this->vertices[2][2].x = this->vertices[2][0].x;
					this->vertices[2][2].y = g_fillBarCells[6].height + this->vertices[2][0].y;
					this->vertices[2][3].x = this->vertices[2][1].x;
					this->vertices[2][3].y = this->vertices[2][2].y;
					this->vertices[2][0].u = g_fillBarCells[6].glyph.u0;
					this->vertices[2][0].v = g_fillBarCells[6].glyph.v0;
					this->vertices[2][1].u = g_fillBarCells[6].glyph.u1;
					this->vertices[2][1].v = g_fillBarCells[6].glyph.v0;
					this->vertices[2][2].u = g_fillBarCells[6].glyph.u0;
					this->vertices[2][2].v = g_fillBarCells[6].glyph.v1;
					this->vertices[2][3].u = g_fillBarCells[6].glyph.u1;
					this->vertices[2][3].v = g_fillBarCells[6].glyph.v1;
					HudWriteQuad(this->quad, this->vertices[2], FALSE, HudDx(1));
					HudWriteQuad(this->quad, this->vertices[0], FALSE, HudDx(1));
					HudWriteQuad(this->quad, this->vertices[1], FALSE, HudDx(1));
					state = this->quad->EndBatch();
				}
				this->quad->SetScale(1.6f, -0.001f);
				this->quad->DrawQuads(state);
			}
			if (g_alphaBlendEnabled != blend) {
				g_alphaBlendEnabled = blend;
				g_pMGameGLInterface->setAlphaBlendEnabled(blend);
			}
			g_pMGameGLInterface->SetAlphaTestEnable(TRUE);
		}
		break;
	case 2:
	case 7:
		this->m_fZ = 0.9f;
		break;
	}
}

// Address: 0x0010D800
// Status: matching
// CFillBar::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00220D68
// The speed right of the bar, in units a second (the game's is of a 60th). One player's only.
void SpeedText() {
	int bars = s_barsShown;
	s_barsShown = 0;
	s_lastBar = NULL;
	if (bars != 1 || g_lpActMan->GetAction((eACTID)0x1167) != NULL) return;   // (0x1167: the pause screen)
	char text[16];
	float speed = s_speedShown < 0.0f ? -s_speedShown : s_speedShown;
	sprintf(text, "%d", (int)(speed * 60.0f + 0.5f));
	float x = 591.0f + HudDx(1), y = 423.0f;
	drawText(x + 1.0f, y + 1.0f, 1.1f, 0xC0000000, 0.5f, 0.5f, text);
	drawText(x, y, 1.1f, 0xFFFFFFFF, 0.5f, 0.5f, text);
}

HudCell g_fillBarCells[39] = {
	{ 501.0f, 401.0f, { 0.0f, 0.6719f, 0.3438f, 0.7266f }, 86.0f, 14.0f },
	{ 436.0f, 414.0f, { 0.0039f, 0.4609f, 0.1211f, 0.4844f }, 30.0f, 6.0f },
	{ 466.0f, 414.0f, { 0.0039f, 0.4609f, 0.1211f, 0.4844f }, 30.0f, 6.0f },
	{ 496.0f, 414.0f, { 0.0039f, 0.4609f, 0.1211f, 0.4844f }, 30.0f, 6.0f },
	{ 526.0f, 414.0f, { 0.0039f, 0.4609f, 0.1211f, 0.4844f }, 30.0f, 6.0f },
	{ 556.0f, 414.0f, { 0.0039f, 0.4609f, 0.1211f, 0.4844f }, 30.0f, 6.0f },
	{ 580.0f, 413.0f, { 0.3477f, 0.6875f, 0.375f, 0.7148f }, 7.0f, 7.0f },
	{ 436.0f, 422.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 441.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f },
	{ 580.0f, 413.0f, { 0.0078f, 0.75f, 0.0273f, 0.8164f }, 5.0f, 17.0f }
};
