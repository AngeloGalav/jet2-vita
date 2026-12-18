/* JSRF Decompilation: JSRF/Hud/TrickName.cpp
Object 0x00104490-0x001047AD: the action CTrickName (vtable 0x001D1ED8, 16 slots; no
exception handler).

Not the disc's: on a window wider than 4:3 this part is drawn from the window's edge on its side (HudEdge.hpp), where
the host looked for it among the draws and moved it.
*/

#include "TrickName.hpp"
#include "HudEdge.hpp"
#include "../Files/Language.hpp"
#include "../Mission/CMissionWindow.hpp"

// Address: 0x00104490
// Status: matching
// Takes the trick (and its kind) that the parent window has scored.
CTrickName::CTrickName(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, int row) :
	CActBase(lpParent, ActID, ActFlag) {
	this->row = row;
	this->trick = 0;
	this->state = 0;
	this->counter = 0;
	this->slide = 0.0f;
	this->spare1_MAYBE = 0;
	this->alpha = 1.0f;
	this->trick = ((CMissionWindow *)this->m_lpParent)->counterValue3_MAYBE;
	this->kind = ((CMissionWindow *)this->m_lpParent)->counterValue4_MAYBE;
}

// Address: 0x001044F0
// Status: matching
// Not declared in the original: the implicit destructor (the vtable store and the base destructor).
CTrickName::~CTrickName() {
}

// Address: 0x00104500
// Status: matching
// The states: 0 starts (falls into 2), 2 slides in (0.1 per frame), 3 waits 0x78 frames,
// 5 fades out (1/30 per frame), 6 deletes.
void CTrickName::Exec0Default() {
	if (this->m_lpParent != NULL) {
		switch (this->state) {
		case 0:
			this->counter = 0;
			this->alpha = 1.0f;
			this->slide = 0.0f;
			this->state = 2;
		case 2:
			this->slide += 0.1f;
			if (this->slide >= 1.0f) {
				this->slide = 1.0f;
				this->state = 3;
				return;
			}
			break;
		case 3:
			this->counter++;
			if (this->counter > 0x78) {
				this->state = 5;
				return;
			}
			break;
		case 5:
			this->alpha -= (1.0f / 30.0f);
			if (this->alpha < 0.0f) {
				this->alpha = 0.0f;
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

// Address: 0x001045D0
// Status: matching
// Draws the name of the trick (the parent must show it: bit 0x10000000 of its word at
// 0x16AC) in every pass, sliding in by the width of the text. The Japanese font is smaller.
void CTrickName::DrawListDefault(unsigned phase) {
	if (this->m_lpParent != NULL && (((CMissionWindow *)this->m_lpParent)->partFlags & 0x10000000) && this->alpha != 0.0f) {
		float scale = 1.0f;
		if (g_Language.Get() == eLANGUAGE_JA) {
			scale = 0.8f;
		}
		if (this->kind == 3) {
			float width = TextStringWidth(scale, invertTrickNames[g_Language.Get()][this->trick]);
			drawText(HudDx(-1) + g_textRowPositions_MAYBE[this->row][0] - (1.0f - this->slide) * width, g_textRowPositions_MAYBE[this->row][1], 1.1f,
			         rint(this->alpha * 255.0f) << 24 | 0xFFFFFF, scale, scale, invertTrickNames[g_Language.Get()][this->trick]);
		} else if (this->kind < 0) {
			float width = TextStringWidth(scale, airTrickNames[g_Language.Get()][this->trick]);
			drawText(HudDx(-1) + g_textRowPositions_MAYBE[this->row][0] - (1.0f - this->slide) * width, g_textRowPositions_MAYBE[this->row][1], 1.1f,
			         rint(this->alpha * 255.0f) << 24 | 0xFFFFFF, scale, scale, airTrickNames[g_Language.Get()][this->trick]);
		} else {
			float width = TextStringWidth(scale, grindTrickNames[g_Language.Get()][this->kind * 23 + this->trick]);
			drawText(HudDx(-1) + g_textRowPositions_MAYBE[this->row][0] - (1.0f - this->slide) * width, g_textRowPositions_MAYBE[this->row][1], 1.1f,
			         rint(this->alpha * 255.0f) << 24 | 0xFFFFFF, scale, scale, grindTrickNames[g_Language.Get()][this->kind * 23 + this->trick]);
		}
	}
}

// 0x00104790 is the scalar deleting destructor (slot 0), generated with the destructor.

// Address: 0x00104790
// Status: matching
// CTrickName::`scalar_deleting_destructor', generated with the vtable.

extern char * g_airTrickNamesJapanese[76];

extern char * g_airTrickNamesEnglish[76];

extern char * g_airTrickNamesFrench[76];

extern char * g_airTrickNamesGerman[76];

extern char * g_airTrickNamesSpanish[75];

extern char * g_grindTrickNamesJapanese[70];

extern char * g_grindTrickNamesEnglish[70];

extern char * g_grindTrickNamesFrench[70];

extern char * g_grindTrickNamesGerman[70];

extern char * g_grindTrickNamesSpanish[69];

extern char ** grindTrickNames[5];

extern char * g_invertTrickNamesJapanese[3];

extern char * g_invertTrickNamesEnglish[3];

extern char * g_invertTrickNamesFrench[3];

extern char * g_invertTrickNamesGerman[3];

extern char * g_invertTrickNamesSpanish[3];

extern char ** invertTrickNames[5];


extern float g_textRowPositions_MAYBE[15][2];
