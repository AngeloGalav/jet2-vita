/* JSRF Decompilation: JSRF/Menu/GarageMusicPage.cpp
Object 0x0011F3C0-0x0011FA47: the music page CGarageMusicPage (vtable 0x001D8F88) of the full garage
menu in original address order: the constructor (it stores the vtable at 0x0011F3F4; the exception
handler 0x0018A158 serves it), the destructor (a store of the vtable and a jump to the base
destructor), Exec0Default (slot 1; a four-way jump table at 0x0011F6D8 follows it), the copy of a
title StripLineBreaks, the song change StartSongChange, the getter IsMovable, the scalar deleting
destructor (slot 0) and DrawListDefault (slot 3).
*/

#include "GarageMusicPage.hpp"
#include "../Sound/CTrtADXStreamManagerXbox.hpp"
#include "../Files/Files.hpp"
#include "../Effect/LightStack.hpp"
#include "../Sound/TrtSoundXbox.hpp"

// The graphics interface's vtable is read again at every call.

// port: the custom music's titles (host/music.cpp), a song's file name. The list's items hold the music number of
// their song (0x1E on the game's, 0x100 on the custom); a custom song's credit reads CUSTOM MUSIC, and its title is cut at 24
// characters, as long as the page's box is wide.
extern "C" int HostCustomMusicTitle(int n, char * title, int size);
void setMusicPicked(int id);   // Sound/CTrtADXStreamManagerXbox.cpp

// the title of the song of an item, in the buffer of the slot (the song under the cursor, the song that plays)
static char * SongTitle(CRoboyMenuFull * menu, int item, int slot) {
	static char titles[2][48];
	int value = menu->ItemValue(5, item);
	if (value >= 0x100) {
		if (!HostCustomMusicTitle(value - 0x100, titles[slot], sizeof titles[0])) titles[slot][0] = 0;
		titles[slot][24] = 0;
		return titles[slot];
	}
	return g_songTitles[value - 0x1E];
}

static char * SongCredit(CRoboyMenuFull * menu, int item) {
	int value = menu->ItemValue(5, item);
	return value >= 0x100 ? (char *)"CUSTOM MUSIC" : g_songCredits[value - 0x1E];
}

// Address: 0x0011F3C0
// Status: matching
CGarageMusicPage::CGarageMusicPage(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	this->count = menu->count;
	this->position.x = -32.0f;
	this->position.y = 24.0f;
	this->position.z = 1220.0f;
	this->state = 0;
	this->timer_MAYBE = 0;
	this->movable = TRUE;
	this->selected = menu->PageSelection(5);
	this->previous = this->selected;
	this->playing = this->selected;
	this->songSprite = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x40);
	if (this->songSprite != NULL) {
		this->songSprite->flags &= ~1;
	}
	this->closing = (Motion *)FileGet(eFILETYPE_GARAGE, 0, 3, 2);
	this->opening = (Motion *)FileGet(eFILETYPE_GARAGE, 0, 3, 3);
	this->anim = this->opening;
	this->frame = 0.0f;
	this->animSprite_MAYBE = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x3F);
	if (this->animSprite_MAYBE != NULL) {
		this->animSprite_MAYBE->flags &= ~1;
		this->animSprite_MAYBE->flags |= 1;
	}
	this->animSpriteAnim_MAYBE = (Motion *)FileGet(eFILETYPE_GARAGE, 0, 3, 0);
	this->animSpriteFrame_MAYBE = 0.0f;
	this->staticSprite_MAYBE = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x41);
	if (this->staticSprite_MAYBE != NULL) {
		this->staticSprite_MAYBE->flags &= ~1;
		this->staticSprite_MAYBE->flags |= 1;
		this->staticSprite_MAYBE->flags &= ~8;
	}
	this->amount_MAYBE = 0;
	this->step_MAYBE = 1.0f;
	this->flash_MAYBE = 0.5f;
}

// Address: 0x0011F7B0
// Status: matching
// CGarageMusicPage::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x0011F7D0
// Status: matching
// Draws the three sprites (the one with the animation animSpriteAnim_MAYBE first, then the one of the current
// animation), the number of the song under the cursor (right aligned at 200), its title and its
// credit, and the title and credit of the song that plays, without their line breaks.
void CGarageMusicPage::DrawListDefault(unsigned phase) {
	CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	switch (phase) {
	case 0:
	case 8: {
		LightSettings light = *g_lightStack.ptrIntoArray1;
		char credit[64];
		char title[64];
		char number[128];   // sized to the original frame: a smaller buffer is laid out below the light, the original has it above
		light.fogEnable = FALSE;
		light.lightColour = 0xFFFFFF;
		light.ambient = 0x644600;
		light.lightDirection1.x = 0.0f;
		light.lightDirection1.y = 0.0f;
		light.lightDirection1.z = 1.0f;
		g_lightStack.PushPart();
		g_lightStack.SetPart(&light);
		g_lightStack.ApplyPartLights(FALSE);
		g_pMGameGLInterface->SetDepthBias(-25.0f);
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		if (this->animSprite_MAYBE) {
			this->animSprite_MAYBE->Draw(this->animSpriteAnim_MAYBE, this->animSpriteFrame_MAYBE);
		}
		if (this->staticSprite_MAYBE) {
			this->staticSprite_MAYBE->Draw(NULL, 0.0f);
		}
		if (this->songSprite) {
			this->songSprite->Draw(this->anim, this->frame);
		}
		PopMatrix();
		g_pMGameGLInterface->SetDepthBias(0.0f);
		g_lightStack.PopPart();
		wsprintf(number, "%d", menu->ItemId(5, this->selected) + 1);
		float numberWidth = TextStringWidth(1.0f, number);
		drawText(200.0f - numberWidth, 138.0f, 1.1f, 0xFFFFFFFF, 1.0f, 1.0f, number);
		drawText(58.0f, 178.0f, 1.1f, 0xFFFFFFFF, 0.6f, 0.6f, SongTitle(menu, this->selected, 0));
		drawText(58.0f, 264.0f, 1.1f, 0xFFFFFFFF, 0.6f, 0.6f, SongCredit(menu, this->selected));
		this->StripLineBreaks(SongTitle(menu, this->playing, 1), title);
		drawText(64.0f, 64.0f, 1.1f, 0xFFFFFFFF, 0.9f, 0.9f, title);
		this->StripLineBreaks(SongCredit(menu, this->playing), credit);
		drawText(90.0f, 93.0f, 1.1f, 0xFFFFFFFF, 0.9f, 0.9f, credit);
	}
	case 7:
		this->m_fZ = 1.0f;
		break;
	}
}

// Address: 0x0011F530
// Status: matching
// Not declared in the original: the implicit destructor (the vtable store and the base destructor).
CGarageMusicPage::~CGarageMusicPage() {
}

// Address: 0x0011F540
// Status: matching
// State 0 starts (the song under the cursor is read), state 1 follows the cursor (a sound when it
// moves) and loops the opening animation; a change of song (StartSongChange) sets state 2, which runs
// the opening animation of the old song to its end and starts the closing one (state 3); that runs
// to its end, makes the song under the cursor the one that plays (setMusic) and returns to state 1.
// The animation of animSpriteAnim_MAYBE runs in every state.
void CGarageMusicPage::Exec0Default() {
	CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	switch (this->state) {
	case 0:
		this->state = 1;
		this->selected = menu->PageSelection(5);
		this->previous = this->selected;
		this->frame = 0.0f;
		this->animSpriteFrame_MAYBE = 0.0f;
	case 1:
		this->selected = menu->PageSelection(5);
		if (this->selected != this->previous) {
			playSound(eSFXFILE_SYS, 3, NULL);
			this->previous = this->selected;
		}
		this->frame = this->frame + 1.0f;
		if (this->frame >= (float)this->opening->frames - 1.0f) {
			this->frame = 0.0f;
		}
		break;
	case 2:
		this->frame = this->frame + 1.0f;
		if (this->frame >= (float)this->opening->frames - 1.0f) {
			this->frame = 0.0f;
			this->anim = this->closing;
			FadeOutMusic(0x1E);
			this->state = 3;
		}
		break;
	case 3:
		this->frame = this->frame + 1.0f;
		if (this->frame >= (float)this->closing->frames - 1.0f) {
			this->frame = 0.0f;
			this->anim = this->opening;
			this->playing = this->selected;
			this->movable = TRUE;
			setMusicPicked(menu->ItemValue(5, this->selected));   // port: (the online world's radio goes on after it)
			this->state = 1;
		}
		break;
	}
	if (this->animSpriteAnim_MAYBE != NULL) {
		this->animSpriteFrame_MAYBE = this->animSpriteFrame_MAYBE + 1.0f;
		if (this->animSpriteFrame_MAYBE >= (float)this->animSpriteAnim_MAYBE->frames) {
			this->animSpriteFrame_MAYBE = 0.0f;
		}
	}
}

// Address: 0x0011F6F0
// Status: matching
// Copies the title without its "$n" line breaks (this is not used). The source pointer advances
// only on a copied character, so after a "$n" the loop reads the same character again at the next
// index: a defect of the original, kept.
void CGarageMusicPage::StripLineBreaks(char * source, char * dest) {
	int out = 0;
	int in = 0;
	if (*source != '\0') {
		do {
			if (source[in] == '$' && source[in + 1] == 'n') {
				in += 2;
			} else {
				dest[out] = source[in];
				out++;
				source++;
			}
		} while (*source != '\0');
	}
	dest[out] = '\0';
}

// Address: 0x0011F740
// Status: matching
// Called by the menu after it chose a song: when the cursor is free to move and the song under it is
// not the one that plays, plays a sound, locks the cursor and starts the change (state 2).
void CGarageMusicPage::StartSongChange() {
	CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	if (this->movable != 0) {
		this->selected = menu->PageSelection(5);
		if (this->playing != this->selected) {
			playSound(eSFXFILE_SYS, 0, NULL);
			this->previous = this->selected;
			this->state = 2;
			this->movable = FALSE;
		}
	}
}

// Address: 0x0011F7A0
// Status: matching
// Whether the cursor may move to another song.
BOOL CGarageMusicPage::IsMovable() {
	return this->movable;
}

extern char * g_songTitles[30];

extern char * g_songCredits[30];
