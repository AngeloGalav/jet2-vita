/* JSRF Decompilation: JSRF/Menu/OptionsPage.cpp
Object 0x0011CA00: the action COptionsPage (vtable 0x001D8898; the exception handler 0x0018A098
serves its constructor), constructor to DrawListDefault: destructor 0x0011CC70, Exec0Default
0x0011CC80, the tint helper 0x0011CDE0, the scalar deleting destructor 0x0011CEF0 and
DrawListDefault 0x0011CF10.

*/

#include <string.h>
#include <stdio.h>
#include "OptionsPage.hpp"
#include "RoboyMenuFull.hpp"
#include "../Files/Files.hpp"
#include "../Files/Language.hpp"
#include "../Effect/LightStack.hpp"
#include "../Sound/TrtSoundXbox.hpp"

extern char ** g_optionsPageNames[5];
extern "C" int HostDisplayWidth();
extern "C" int HostDisplayHeight();
extern "C" int HostIsFullscreen();

static char * g_musicShuffleModeNames[3] = { "Normal", "Shuffle Chapter Music", "Shuffle All Music" };

void DrawTitleSettingsOverlay() {
	CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	if (menu == NULL || menu->inGarage != 0) return;
	int selected = menu->PageSelection(13);
	char resolution[32], musicVolume[16], effectVolume[16];
	sprintf(resolution, "%d x %d", HostDisplayWidth(), HostDisplayHeight());
	float music = menu->items[13][1].fValue;
	float effects = menu->items[13][2].fValue;
	sprintf(musicVolume, "%d%%", (int)(music * 100.0f + 0.5f));
	sprintf(effectVolume, "%d%%", (int)(effects * 100.0f + 0.5f));
	int shuffle = menu->ItemValue(13, 3);
	if (shuffle < 0 || shuffle > 2) shuffle = 0;
	char * values[6] = {
		menu->ItemValue(13, 0) ? (char *)"On" : (char *)"Off", musicVolume, effectVolume,
		g_musicShuffleModeNames[shuffle], resolution, HostIsFullscreen() ? (char *)"On" : (char *)"Off"
	};
	drawText(244.0f, 72.0f, 1.1f, 0xFFFFFFFF, 0.8f, 0.8f, "Settings");
	for (int i = 0; i < 6; i++) {
		float y = 130.0f + i * 44.0f;
		DWORD colour = selected == i ? 0xFFFFA000 : 0xFFFFFFFF;
		if (selected == i) drawText(22.0f, y, 1.1f, colour, 0.55f, 0.55f, ">");
		drawText(42.0f, y, 1.1f, colour, 0.55f, 0.55f, g_optionsPageNames[g_Language.Get()][i]);
		drawText(300.0f, y, 1.1f, colour, 0.55f, 0.55f, values[i]);
	}
	drawText(42.0f, 412.0f, 1.1f, 0xFFFFFFFF, 0.42f, 0.42f,
	         "UP/DOWN Select    LEFT/RIGHT Change    A Save    B Back");
}

// Address: 0x0011CA00
// Status: matching
// The memset of the icons is given the size of one pointer, so the second icon is left as it was. A memset keeps its
// store before the push of the page argument, where a plain assignment is scheduled after it (docs/compiler.md).
COptionsPage::COptionsPage(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	memset(this->sprites, 0, sizeof(this->sprites));
	memset(this->icons, 0, sizeof(Progress *));
	this->sliders[0] = NULL;
	this->sliders[1] = NULL;
	this->position.x = -32.0f;
	this->position.y = 24.0f;
	this->position.z = 1220.0f;
	this->state = 0;
	this->musicShuffleShown = menu->ItemValue(13, 3);
	int page = menu->PageSelection(13);
	this->selected = page;
	this->previous = page;
	for (int i = 0; i < 3; i++) {
		this->shown[i] = this->values[i].value = menu->ItemValue(13, i);
	}
	this->sprites[0] = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x3A);
	if (this->sprites[0] != NULL) {
		this->sprites[0]->flags &= ~1;
	}
	this->sprites[1] = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x39);
	if (this->sprites[1] != NULL) {
		this->sprites[1]->flags &= ~1;
	}
	this->sprites[2] = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x38);
	if (this->sprites[2] != NULL) {
		this->sprites[2]->flags &= ~1;
	}
	this->background = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x37);
	if (this->background != NULL) {
		this->background->flags &= ~1;
		this->background->flags |= 1;
		this->background->flags &= ~8;
	}
	this->frame = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x36);
	if (this->frame != NULL) {
		this->frame->flags &= ~1;
		this->frame->flags |= 1;
	}
	this->anim = (Motion *)FileGet(eFILETYPE_GARAGE, 0, 3, 0);
	this->animFrame = 0.0f;
	this->icons[0] = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x3B);
	if (this->icons[0] != NULL) {
		this->icons[0]->flags &= ~1;
		this->icons[0]->flags |= 1;
	}
	this->icons[1] = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x3C);
	if (this->icons[1] != NULL) {
		this->icons[1]->flags &= ~1;
		this->icons[1]->flags |= 1;
	}
	this->sliders[0] = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x3D);
	if (this->sliders[0] != NULL) {
		this->sliders[0]->flags &= ~1;
		this->sliders[0]->flags |= 1;
	}
	this->sliders[1] = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, 0x3E);
	if (this->sliders[1] != NULL) {
		this->sliders[1]->flags &= ~1;
		this->sliders[1]->flags |= 1;
	}
	this->sliderAnim = (Motion *)FileGet(eFILETYPE_GARAGE, 0, 3, 1);
	this->timer_MAYBE = 0;
	this->counter_MAYBE = 0;
	this->delay_MAYBE = 0;
	this->step = 1.0f;
	this->flash = 0.5f;
}

// Address: 0x0011CEF0
// Status: matching
// COptionsPage::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x0011CF10
// Status: matching
void COptionsPage::DrawListDefault(unsigned pass) {
	switch (pass) {
	case 0:
	case 8: {
		CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
		g_pMGameGLInterface->SetDepthBias(-25.0f);
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		LightSettings light = *g_lightStack.ptrIntoArray1;
		light.lightDirection1.x = 0.0f;
		light.lightDirection1.y = 0.0f;
		light.lightDirection1.z = 1.0f;
		light.fogEnable = FALSE;
		light.lightColour = 0xFFFFFF;
		light.ambient = 0x644600;
		g_lightStack.PushPart();
		g_lightStack.SetPart(&light);
		g_lightStack.ApplyPartLights(FALSE);
		if (this->frame != NULL) {
			this->frame->Draw(this->anim, this->animFrame);
		}
		if (this->background != NULL) {
			PushMatrix();
			this->background->Draw(NULL, 0.0f);
			PopMatrix();
		}
		for (int i = 0; i < 3; i++) {
			if (i != this->selected && this->sprites[i] != NULL) {
				this->sprites[i]->Draw(NULL, 0.0f);
			}
		}
		PushMatrix();
		TranslateZ(-1.0f);
		if (this->selected < 3 && this->flash > 0.0f && this->sprites[this->selected] != NULL) {
			float scale = (0.5f - this->flash) + 1.0f;
			PushMatrix();
			TranslateZ(0.5f);
			if (scale > 1.0f) {
				SetTranslateTransformedCoord(&(this->sprites[this->selected])->meshes->sphere.x);
				SetTranslateTransformedCoord(&(this->sprites[this->selected])->meshes->nodeMatrix.m[0]);
				Scale(scale, scale, 0.0f);
				TranslateTransformed(&(this->sprites[this->selected])->meshes->nodeMatrix.m[0]);
				TranslateTransformed(&(this->sprites[this->selected])->meshes->sphere.x);
			}
			if (this->flash < 1.0f) {
				this->sprites[this->selected]->alphaOverride = this->flash;
			}
			this->sprites[this->selected]->Draw(NULL, 0.0f);
			if (this->flash < 1.0f) {
				this->sprites[this->selected]->alphaOverride = -1.0f;
			}
			PopMatrix();
		}
		if (this->selected < 3 && this->sprites[this->selected] != NULL) this->sprites[this->selected]->Draw(NULL, 0.0f);
		for (int i = 0; i < 2; i++) {
			if (this->icons[i] != NULL) {
				if (i != this->values[0].value) {
					this->DrawSpriteTinted(this->icons[i], 1.0f);
				} else {
					this->icons[i]->Draw(NULL, 0.0f);
				}
			}
		}
		if (this->sliders[0] != NULL) {
			this->sliders[0]->Draw(this->sliderAnim, this->values[1].fValue + this->values[1].fValue);
		}
		if (this->sliders[1] != NULL) {
			this->sliders[1]->Draw(this->sliderAnim, this->values[2].fValue + this->values[2].fValue);
		}
		PopMatrix();
		g_lightStack.PopPart();
		PopMatrix();
		g_pMGameGLInterface->SetDepthBias(0.0f);
		if (menu->inGarage != 0) {
			drawText(90.0f, 88.0f, 1.1f, 0xFFFFFFFF, 0.8f, 0.8f, g_optionsPageNames[g_Language.Get()][this->selected]);
		}
		char resolution[32];
		sprintf(resolution, "%d x %d", HostDisplayWidth(), HostDisplayHeight());
		int shuffle = menu->ItemValue(13, 3);
		if (shuffle < 0 || shuffle > 2) shuffle = 0;
		if (menu->inGarage != 0) {
			DWORD resolutionColour = this->selected == 4 ? 0xFFFFFFFF : 0xA0FFFFFF;
			DWORD fullscreenColour = this->selected == 5 ? 0xFFFFFFFF : 0xA0FFFFFF;
			DWORD shuffleColour = this->selected == 3 ? 0xFFFFFFFF : 0xA0FFFFFF;
			drawText(42.0f, 155.0f, 1.1f, resolutionColour, 0.65f, 0.65f, "Resolution");
			drawText(42.0f, 174.0f, 1.1f, resolutionColour, 0.65f, 0.65f, resolution);
			drawText(42.0f, 205.0f, 1.1f, fullscreenColour, 0.65f, 0.65f, "Fullscreen");
			drawText(42.0f, 224.0f, 1.1f, fullscreenColour, 0.65f, 0.65f, HostIsFullscreen() ? (char *)"On" : (char *)"Off");
			drawText(42.0f, 255.0f, 1.1f, shuffleColour, 0.65f, 0.65f, "Music Shuffle");
			drawText(42.0f, 274.0f, 1.1f, shuffleColour, 0.65f, 0.65f, g_musicShuffleModeNames[shuffle]);
		}
	}
	case 7:
		this->m_fZ = 1.0f;
		break;
	}
}

// Address: 0x0011CC70
// Status: matching
COptionsPage::~COptionsPage() {
}

// Address: 0x0011CC80
// Status: matching
// Plays a sound when the page selection or one of the three values changes; steps the animation of the
// frame and the flash of the highlighted sprite.
void COptionsPage::Exec0Default() {
	CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	switch (this->state) {
	case 0:
	case 1:
		this->state = 3;
		this->previous = this->selected = menu->PageSelection(13);
		for (int i = 0; i < 3; i++) {
			this->shown[i] = this->values[i].value = menu->ItemValue(13, i);
		}
		this->musicShuffleShown = menu->ItemValue(13, 3);
		this->animFrame = 0.0f;
		this->flash = 0.5f;
	case 3:
	this->selected = menu->PageSelection(13);
	if (this->selected != this->previous) {
		playSound(eSFXFILE_SYS, 3, NULL);
		this->previous = this->selected;
		this->flash = 0.5f;
		this->step = 1.0f;
	}
	for (int i = 0; i < 3; i++) {
		this->values[i].value = menu->ItemValue(13, i);
		if (this->values[i].value != this->shown[i]) {
			playSound(eSFXFILE_SYS, 8, NULL);
			this->shown[i] = this->values[i].value;
		}
	}
	int musicShuffle = menu->ItemValue(13, 3);
	if (musicShuffle != this->musicShuffleShown) {
		playSound(eSFXFILE_SYS, 8, NULL);
		this->musicShuffleShown = musicShuffle;
	}
	if (this->anim != NULL) {
		this->animFrame += 1.0f;
		if (this->animFrame >= (float)this->anim->frames) {
			this->animFrame = 0.0f;
		}
	}
	this->flash -= (1.0f / 60.0f);
	if (this->flash < 0.0f) {
		this->flash = 0.5f;
	}
	}
}

// Address: 0x0011CDE0
// Status: matching
// Draws the sprite with its tint moved toward 130 by amount in every channel, then restores the tint
// (this is not used; the colour channels are a four-int array as in CMainPage::DrawSpriteLit).
void COptionsPage::DrawSpriteTinted(Progress * sprite, float amount) {
	if (sprite != NULL) {
		DWORD material;
		g_pMGameGLInterface->GetMaterialPart(sprite->meshes->parts[1].texture, 1, &material);
		int c[4];
		c[0] = material >> 24;
		c[1] = (material >> 16) & 0xFF;
		c[2] = (material >> 8) & 0xFF;
		c[3] = material & 0xFF;
		UINT tint = ((rint((float)(130 - c[2]) * amount) + c[2]) << 8) | ((rint((float)(130 - c[1]) * amount) + c[1]) << 16) | (rint((float)(130 - c[3]) * amount) + c[3]) | (c[0] << 24);
		g_pMGameGLInterface->SetMaterialPart(sprite->meshes->parts[1].texture, 1, tint);
		sprite->Draw(NULL, 0.0f);
		g_pMGameGLInterface->SetMaterialPart(sprite->meshes->parts[1].texture, 1, material);
	}
}

// Address: 0x00225690
char * g_optionsPageNamesJapanese[6] = {
	"\203o\203C\203u\203\214\201[\203V\203\207\203\223",
	"\202a\202f\202l\203I\203\223\203\212\203\207\203E",
	"\202r\202d\203I\203\223\203\212\203\207\203E",
	"Music Shuffle",
	"Screen Resolution",
	"Fullscreen"
};

// Address: 0x0022569C
char * g_optionsPageNamesEnglish[6] = {
	"Vibration",
	"BGM Volume",
	"SE Volume",
	"Music Shuffle",
	"Screen Resolution",
	"Fullscreen"
};

// Address: 0x002256A8
char * g_optionsPageNamesFrench[6] = {
	"Vibration(Fr)",
	"BGM Volume(Fr)",
	"SE Volume(Fr)",
	"Musique aleatoire",
	"Resolution ecran",
	"Plein ecran"
};

// Address: 0x002256B4
char * g_optionsPageNamesGerman[6] = {
	"Vibration(Ger)",
	"BGM Volume(Ger)",
	"SE Volume(Ger)",
	"Musik Shuffle",
	"Bildschirmauflosung",
	"Vollbild"
};

// Address: 0x002256C0
char * g_optionsPageNamesSpanish[6] = {
	"Vibration(Ger)",
	"BGM Volume(Ger)",
	"SE Volume(Ger)",
	"Musica aleatoria",
	"Resolucion pantalla",
	"Pantalla completa"
};

extern char * g_optionsPageNamesJapanese[6];
extern char * g_optionsPageNamesEnglish[6];
extern char * g_optionsPageNamesFrench[6];
extern char * g_optionsPageNamesGerman[6];
extern char * g_optionsPageNamesSpanish[6];
// Address: 0x002256CC
char ** g_optionsPageNames[5] = {
	(char * *)g_optionsPageNamesJapanese,
	(char * *)g_optionsPageNamesEnglish,
	(char * *)g_optionsPageNamesFrench,
	(char * *)g_optionsPageNamesGerman,
	(char * *)g_optionsPageNamesSpanish
};
