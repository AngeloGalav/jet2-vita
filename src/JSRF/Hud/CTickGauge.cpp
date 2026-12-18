/* JSRF Decompilation: JSRF/Hud/CTickGauge.cpp
Object 0x001052D0-0x00106389: the action CTickGauge (vtable 0x001D1F98, 16 slots; the
exception handler 0x00189998 serves its constructor and its destructor).

The gauge is drawn from six quads of glyphs (frame, fill, fill end, one tick, two caps) at
the place of the window of the player's camera layout; the fill follows value / maximum of the
owner and the ticks are drawn one by one, four units apart.

Not the disc's: on a window wider than 4:3 this part is drawn from the window's edge on its side (HudEdge.hpp), where
the host looked for it among the draws and moved it.
*/

#include "CTickGauge.hpp"
#include "HudEdge.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"

// Address: 0x001052D0
// Status: matching
// The full width of the bar (vertices[1][1].x) multiplies the width of the slot by the scale of
// the variant, and the width is a float local: written in the expression, the slot is already in
// a register and VC7 loads the scale first (`fld g_variantWidthScales_MAYBE[..]; fmul g_gaugeSizes[..]`), which
// also moves the store of vertices[1][2].x and of vertices[1][3].y and the push for the next
// GetGlobal of the end caps.
// Makes the six quads at the place of the window of the player's camera layout. Without a quad
// object (g_drawFactory refuses) the action deletes itself.
CTickGauge::CTickGauge(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	this->quad = NULL;
	this->texIndex = -1;
	this->phase = 0;
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(ownerId);
	this->maximum = (float)(UINT)owner->GetPlayerWord(0);
	this->value = this->valueAtStart_MAYBE = (float)(UINT)owner->GetPlayerWord(1);
	this->player = owner->PlayerCursor();
	this->variant = owner->GetPlayerWord(0x10);
	this->slot = 0;
	this->cell = 0;
	this->ticks = 46;
	if (g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) > 1) {
		this->slot = 12;
		this->cell = 3;
		this->ticks = 30;
	}
	if (g_drawFactory->createChild(0x33, 0, &this->quad) < 0) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		this->quad = NULL;
	} else {
		this->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));
		for (int i = 0; i < 4; i++) {
			this->vertices[0][i].colour = -1;
			this->vertices[0][i].specular_MAYBE = 0xFFFFFF;
			this->vertices[1][i].colour = 0xFF000000;
			this->vertices[1][i].specular_MAYBE = 0;
			this->vertices[2][i].colour = 0xFFFFC800;
			this->vertices[2][i].specular_MAYBE = 0xFFFFC800;
			this->vertices[3][i].colour = -1;
			this->vertices[3][i].specular_MAYBE = 0xFFFFFF;
			this->vertices[4][i].colour = -1;
			this->vertices[4][i].specular_MAYBE = 0xFFFFFF;
			this->vertices[5][i].colour = -1;
			this->vertices[5][i].specular_MAYBE = 0xFFFFFF;
		}
		this->vertices[0][0].x = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_gaugeOffsets[this->slot][0];
		this->vertices[0][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_gaugeOffsets[this->slot][1];
		this->vertices[0][1].x = g_gaugeSizes[this->slot][0] + this->vertices[0][0].x;
		this->vertices[0][1].y = this->vertices[0][0].y;
		this->vertices[0][2].x = this->vertices[0][0].x;
		this->vertices[0][2].y = g_gaugeSizes[this->slot][1] + this->vertices[0][0].y;
		this->vertices[0][3].x = this->vertices[0][1].x;
		this->vertices[0][3].y = this->vertices[0][2].y;
		this->vertices[0][0].u = g_hudGlyphs[this->slot].u0;
		this->vertices[0][0].v = g_hudGlyphs[this->slot].v0;
		this->vertices[0][1].u = g_hudGlyphs[this->slot].u1;
		this->vertices[0][1].v = g_hudGlyphs[this->slot].v0;
		this->vertices[0][2].u = g_hudGlyphs[this->slot].u0;
		this->vertices[0][2].v = g_hudGlyphs[this->slot].v1;
		this->vertices[0][3].u = g_hudGlyphs[this->slot].u1;
		this->vertices[0][3].v = g_hudGlyphs[this->slot].v1;
		this->vertices[1][0].x = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_gaugeOffsets[this->slot][0];
		this->vertices[1][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_gaugeOffsets[this->slot][1];
		float width = g_gaugeSizes[this->slot][0];
		this->vertices[1][1].x = width * g_variantWidthScales_MAYBE[this->variant] + this->vertices[1][0].x;
		this->vertices[1][1].y = this->vertices[1][0].y;
		this->vertices[1][2].x = this->vertices[1][0].x;
		this->vertices[1][2].y = g_gaugeSizes[this->slot][1] + this->vertices[1][0].y;
		this->vertices[1][3].x = this->vertices[1][1].x;
		this->vertices[1][3].y = this->vertices[1][2].y;
		this->vertices[1][0].u = g_hudGlyphs[this->slot].u0;
		this->vertices[1][0].v = g_hudGlyphs[this->slot].v0;
		this->vertices[1][1].u = g_hudGlyphs[this->slot].u1;
		this->vertices[1][1].v = g_hudGlyphs[this->slot].v0;
		this->vertices[1][2].u = g_hudGlyphs[this->slot].u0;
		this->vertices[1][2].v = g_hudGlyphs[this->slot].v1;
		this->vertices[1][3].u = g_hudGlyphs[this->slot].u1;
		this->vertices[1][3].v = g_hudGlyphs[this->slot].v1;
		this->vertices[2][0].x = this->vertices[0][0].x;
		this->vertices[2][0].y = this->vertices[0][0].y;
		this->vertices[2][2].x = this->vertices[0][2].x;
		this->vertices[2][2].y = this->vertices[0][2].y;
		this->vertices[2][0].u = g_hudGlyphs[this->slot + 1].u0;
		this->vertices[2][0].v = g_hudGlyphs[this->slot + 1].v0;
		this->vertices[2][1].u = g_hudGlyphs[this->slot + 1].u1;
		this->vertices[2][1].v = g_hudGlyphs[this->slot + 1].v0;
		this->vertices[2][2].u = g_hudGlyphs[this->slot + 1].u0;
		this->vertices[2][2].v = g_hudGlyphs[this->slot + 1].v1;
		this->vertices[2][3].u = g_hudGlyphs[this->slot + 1].u1;
		this->vertices[2][3].v = g_hudGlyphs[this->slot + 1].v1;
		this->vertices[3][0].u = g_hudCells[this->cell + 1].glyph.u0;
		this->vertices[3][0].v = g_hudCells[this->cell + 1].glyph.v0;
		this->vertices[3][1].u = g_hudCells[this->cell + 1].glyph.u1;
		this->vertices[3][1].v = g_hudCells[this->cell + 1].glyph.v0;
		this->vertices[3][2].u = g_hudCells[this->cell + 1].glyph.u0;
		this->vertices[3][2].v = g_hudCells[this->cell + 1].glyph.v1;
		this->vertices[3][3].u = g_hudCells[this->cell + 1].glyph.u1;
		this->vertices[3][3].v = g_hudCells[this->cell + 1].glyph.v1;
		this->vertices[4][0].x = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_hudCells[this->cell].x;
		this->vertices[4][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_hudCells[this->cell].y;
		this->vertices[4][1].x = g_hudCells[this->cell].width + this->vertices[4][0].x;
		this->vertices[4][1].y = this->vertices[4][0].y;
		this->vertices[4][2].x = this->vertices[4][0].x;
		this->vertices[4][2].y = g_hudCells[this->cell].height + this->vertices[4][0].y;
		this->vertices[4][3].x = this->vertices[4][1].x;
		this->vertices[4][3].y = this->vertices[4][2].y;
		this->vertices[4][0].u = g_hudCells[this->cell].glyph.u0;
		this->vertices[4][0].v = g_hudCells[this->cell].glyph.v0;
		this->vertices[4][1].u = g_hudCells[this->cell].glyph.u1;
		this->vertices[4][1].v = g_hudCells[this->cell].glyph.v0;
		this->vertices[4][2].u = g_hudCells[this->cell].glyph.u0;
		this->vertices[4][2].v = g_hudCells[this->cell].glyph.v1;
		this->vertices[4][3].u = g_hudCells[this->cell].glyph.u1;
		this->vertices[4][3].v = g_hudCells[this->cell].glyph.v1;
		this->vertices[5][0].x = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_hudCells[this->cell + 2].x;
		this->vertices[5][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_hudCells[this->cell + 2].y;
		this->vertices[5][1].x = g_hudCells[this->cell + 2].width + this->vertices[5][0].x;
		this->vertices[5][1].y = this->vertices[5][0].y;
		this->vertices[5][2].x = this->vertices[5][0].x;
		this->vertices[5][2].y = g_hudCells[this->cell + 2].height + this->vertices[5][0].y;
		this->vertices[5][3].x = this->vertices[5][1].x;
		this->vertices[5][3].y = this->vertices[5][2].y;
		this->vertices[5][0].u = g_hudCells[this->cell + 2].glyph.u0;
		this->vertices[5][0].v = g_hudCells[this->cell + 2].glyph.v0;
		this->vertices[5][1].u = g_hudCells[this->cell + 2].glyph.u1;
		this->vertices[5][1].v = g_hudCells[this->cell + 2].glyph.v0;
		this->vertices[5][2].u = g_hudCells[this->cell + 2].glyph.u0;
		this->vertices[5][2].v = g_hudCells[this->cell + 2].glyph.v1;
		this->vertices[5][3].u = g_hudCells[this->cell + 2].glyph.u1;
		this->vertices[5][3].v = g_hudCells[this->cell + 2].glyph.v1;
	}
}

// Address: 0x00105A00
// Status: matching
CTickGauge::~CTickGauge() {
	if (this->quad != NULL) {
		this->quad->Release();
		this->quad = NULL;
	}
}

// Address: 0x00105A60
// Status: matching
// Quality: stand-in (one corner stored through a float reference to hold the store back)
// Phase 0 starts, 1 puts the quads at the place of the window (as the constructor does), 2 follows
// the value of the owner: the fill is value / maximum of the full width of the scale.
// Phase 2 stores vertices[2][3].y last, after the copy of the x: that store goes through a
// reference. Written directly, VC7 moves it up between the fadd and the fstp of
// vertices[2][1].x (the scheduler fills the latency); a store through a reference stays after
// the earlier stores while its load is still hoisted. Making the x copy indirect too moves the
// load of vertices[2][2].y down; the order of the four statements and the copy types do not
// matter. Phase 1 differs from the constructor in two spellings the original has: the fill quad
// takes the x of its lower left corner from vertices[0][0] (the constructor from vertices[0][2]),
// and those four corner copies are float copies (with both x copies as dword casts VC7 assigns
// other registers to the loads). The width of the bar is a float local, as in the constructor.
void CTickGauge::Exec0Default() {
	CMissionWindow * owner = (CMissionWindow *)g_lpActMan->GetAction(this->ownerId);
	switch (this->phase) {
	case 2: {
		this->value = (float)(UINT)owner->GetPlayerWord(1);
		if (this->value > this->maximum) {
			this->value = this->maximum;
		}
		float ratio = this->value / this->maximum;
		float fill = ratio * g_variantWidthScales_MAYBE[this->variant];
		this->vertices[2][1].x = fill * g_gaugeSizes[this->slot][0] + this->vertices[2][0].x;
		this->vertices[2][1].y = this->vertices[2][0].y;
		this->vertices[2][3].x = this->vertices[2][1].x;
		float & bottom = this->vertices[2][3].y;
		bottom = this->vertices[2][2].y;
		break;
	}
	case 0:
		this->phase = 1;
	case 1:
		if (g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) > 1) {
			this->slot = 12;
			this->cell = 3;
			this->ticks = 30;
		}
		this->vertices[0][0].x = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_gaugeOffsets[this->slot][0];
		this->vertices[0][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_gaugeOffsets[this->slot][1];
		this->vertices[0][1].x = g_gaugeSizes[this->slot][0] + this->vertices[0][0].x;
		this->vertices[0][1].y = this->vertices[0][0].y;
		this->vertices[0][2].x = this->vertices[0][0].x;
		this->vertices[0][2].y = g_gaugeSizes[this->slot][1] + this->vertices[0][0].y;
		this->vertices[0][3].x = this->vertices[0][1].x;
		this->vertices[0][3].y = this->vertices[0][2].y;
		this->vertices[0][0].u = g_hudGlyphs[this->slot].u0;
		this->vertices[0][0].v = g_hudGlyphs[this->slot].v0;
		this->vertices[0][1].u = g_hudGlyphs[this->slot].u1;
		this->vertices[0][1].v = g_hudGlyphs[this->slot].v0;
		this->vertices[0][2].u = g_hudGlyphs[this->slot].u0;
		this->vertices[0][2].v = g_hudGlyphs[this->slot].v1;
		this->vertices[0][3].u = g_hudGlyphs[this->slot].u1;
		this->vertices[0][3].v = g_hudGlyphs[this->slot].v1;
		this->vertices[1][0].x = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_gaugeOffsets[this->slot][0];
		this->vertices[1][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_gaugeOffsets[this->slot][1];
		float width = g_gaugeSizes[this->slot][0];
		this->vertices[1][1].x = width * g_variantWidthScales_MAYBE[this->variant] + this->vertices[1][0].x;
		this->vertices[1][1].y = this->vertices[1][0].y;
		this->vertices[1][2].x = this->vertices[1][0].x;
		this->vertices[1][2].y = g_gaugeSizes[this->slot][1] + this->vertices[1][0].y;
		this->vertices[1][3].x = this->vertices[1][1].x;
		this->vertices[1][3].y = this->vertices[1][2].y;
		this->vertices[1][0].u = g_hudGlyphs[this->slot].u0;
		this->vertices[1][0].v = g_hudGlyphs[this->slot].v0;
		this->vertices[1][1].u = g_hudGlyphs[this->slot].u1;
		this->vertices[1][1].v = g_hudGlyphs[this->slot].v0;
		this->vertices[1][2].u = g_hudGlyphs[this->slot].u0;
		this->vertices[1][2].v = g_hudGlyphs[this->slot].v1;
		this->vertices[1][3].u = g_hudGlyphs[this->slot].u1;
		this->vertices[1][3].v = g_hudGlyphs[this->slot].v1;
		this->vertices[2][0].x = this->vertices[0][0].x;
		this->vertices[2][0].y = this->vertices[0][0].y;
		this->vertices[2][2].x = this->vertices[0][0].x;
		this->vertices[2][2].y = this->vertices[0][2].y;
		this->vertices[2][0].u = g_hudGlyphs[this->slot + 1].u0;
		this->vertices[2][0].v = g_hudGlyphs[this->slot + 1].v0;
		this->vertices[2][1].u = g_hudGlyphs[this->slot + 1].u1;
		this->vertices[2][1].v = g_hudGlyphs[this->slot + 1].v0;
		this->vertices[2][2].u = g_hudGlyphs[this->slot + 1].u0;
		this->vertices[2][2].v = g_hudGlyphs[this->slot + 1].v1;
		this->vertices[2][3].u = g_hudGlyphs[this->slot + 1].u1;
		this->vertices[2][3].v = g_hudGlyphs[this->slot + 1].v1;
		this->vertices[3][0].u = g_hudCells[this->cell + 1].glyph.u0;
		this->vertices[3][0].v = g_hudCells[this->cell + 1].glyph.v0;
		this->vertices[3][1].u = g_hudCells[this->cell + 1].glyph.u1;
		this->vertices[3][1].v = g_hudCells[this->cell + 1].glyph.v0;
		this->vertices[3][2].u = g_hudCells[this->cell + 1].glyph.u0;
		this->vertices[3][2].v = g_hudCells[this->cell + 1].glyph.v1;
		this->vertices[3][3].u = g_hudCells[this->cell + 1].glyph.u1;
		this->vertices[3][3].v = g_hudCells[this->cell + 1].glyph.v1;
		this->vertices[4][0].x = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_hudCells[this->cell].x;
		this->vertices[4][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_hudCells[this->cell].y;
		this->vertices[4][1].x = g_hudCells[this->cell].width + this->vertices[4][0].x;
		this->vertices[4][1].y = this->vertices[4][0].y;
		this->vertices[4][2].x = this->vertices[4][0].x;
		this->vertices[4][2].y = g_hudCells[this->cell].height + this->vertices[4][0].y;
		this->vertices[4][3].x = this->vertices[4][1].x;
		this->vertices[4][3].y = this->vertices[4][2].y;
		this->vertices[4][0].u = g_hudCells[this->cell].glyph.u0;
		this->vertices[4][0].v = g_hudCells[this->cell].glyph.v0;
		this->vertices[4][1].u = g_hudCells[this->cell].glyph.u1;
		this->vertices[4][1].v = g_hudCells[this->cell].glyph.v0;
		this->vertices[4][2].u = g_hudCells[this->cell].glyph.u0;
		this->vertices[4][2].v = g_hudCells[this->cell].glyph.v1;
		this->vertices[4][3].u = g_hudCells[this->cell].glyph.u1;
		this->vertices[4][3].v = g_hudCells[this->cell].glyph.v1;
		this->vertices[5][0].x = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_hudCells[this->cell + 2].x;
		this->vertices[5][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_hudCells[this->cell + 2].y;
		this->vertices[5][1].x = g_hudCells[this->cell + 2].width + this->vertices[5][0].x;
		this->vertices[5][1].y = this->vertices[5][0].y;
		this->vertices[5][2].x = this->vertices[5][0].x;
		this->vertices[5][2].y = g_hudCells[this->cell + 2].height + this->vertices[5][0].y;
		this->vertices[5][3].x = this->vertices[5][1].x;
		this->vertices[5][3].y = this->vertices[5][2].y;
		this->vertices[5][0].u = g_hudCells[this->cell + 2].glyph.u0;
		this->vertices[5][0].v = g_hudCells[this->cell + 2].glyph.v0;
		this->vertices[5][1].u = g_hudCells[this->cell + 2].glyph.u1;
		this->vertices[5][1].v = g_hudCells[this->cell + 2].glyph.v0;
		this->vertices[5][2].u = g_hudCells[this->cell + 2].glyph.u0;
		this->vertices[5][2].v = g_hudCells[this->cell + 2].glyph.v1;
		this->vertices[5][3].u = g_hudCells[this->cell + 2].glyph.u1;
		this->vertices[5][3].v = g_hudCells[this->cell + 2].glyph.v1;
		this->phase = 2;
		break;
	}
}

// Address: 0x001060B0
// Status: matching
// Passes 0, 3, 5 and 8 draw the gauge (the owner must show it: bit 31 of its word at 0x16AC):
// the frame, the fill, its end and the caps once, then a tick for each of the ticks, each four
// units to the right of the one before. Passes 2 and 7 sort the action in front.
// The state that quad slot 0x28 puts back is a local here, and it is uninitialized when the quad
// object is not drawable (the original reads it as it is).
void CTickGauge::DrawListDefault(unsigned phase) {
	UINT saved;
	CActBase * owner = g_lpActMan->GetAction(this->ownerId);
	switch (phase) {
	case 0:
	case 3:
	case 5:
	case 8:
		if (((CMissionWindow *)owner)->partFlags & 0x80000000) {
			BOOL blend = g_alphaBlendEnabled;
			if (g_alphaBlendEnabled != TRUE) {
				g_alphaBlendEnabled = TRUE;
				g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
			}
			if (this->quad != NULL) {
				if (g_texIndexPerStage[1] != -1) {
					g_texIndexPerStage[1] = -1;
					g_pMGameGLInterface->setTextureByIndex(1, -1);
				}
				if (g_texIndexPerStage[0] != this->texIndex) {
					g_texIndexPerStage[0] = this->texIndex;
					g_pMGameGLInterface->setTextureByIndex(0, this->texIndex);
				}
				if (this->quad->BeginBatch() >= 0) {
					HudWriteQuad(this->quad, this->vertices[0], FALSE, HudDx(1));
					HudWriteQuad(this->quad, this->vertices[1], FALSE, HudDx(1));
					HudWriteQuad(this->quad, this->vertices[2], FALSE, HudDx(1));
					HudWriteQuad(this->quad, this->vertices[4], FALSE, HudDx(1));
					HudWriteQuad(this->quad, this->vertices[5], FALSE, HudDx(1));
					this->vertices[3][1].y = this->vertices[3][0].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_hudCells[this->cell + 1].y;
					this->vertices[3][3].y = this->vertices[3][2].y = g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][1] + g_hudCells[this->cell + 1].height + g_hudCells[this->cell + 1].y;
					for (UINT i = 0; i < this->ticks; i++) {
						float step = (float)i * 4.0f;
						this->vertices[3][0].x = step + g_playerHudOffsets_MAYBE[this->player + g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED) * 4][0] + g_hudCells[this->cell + 1].x;
						this->vertices[3][1].x = this->vertices[3][0].x + 4.0f;
						this->vertices[3][2].x = this->vertices[3][0].x;
						this->vertices[3][3].x = this->vertices[3][1].x;
						HudWriteQuad(this->quad, this->vertices[3], FALSE, HudDx(1));
					}
					saved = this->quad->EndBatch();
				}
				this->quad->SetScale(1.4f, -0.001f);
				this->quad->DrawQuads(saved);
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

// 0x00106370 is the scalar deleting destructor (slot 0), generated with the destructor.

// Address: 0x00106370
// Status: matching
// CTickGauge::`scalar_deleting_destructor', generated with the vtable.
