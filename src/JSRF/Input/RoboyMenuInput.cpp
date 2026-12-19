/* JSRF Decompilation: JSRF/Input/RoboyMenuInput.cpp
Object 0x00074D60-0x000776EF: CRoboyMenuFull, the full
garage menu, and the global resetHighScores.

The code at
0x000776F0-0x0007820D belongs to CPauseScreen (0x000776F0 is slot 1 of
its vtable 0x001CCD18, the helpers after it work on its fields and are called
by its constructor), so it is in PauseScreen.cpp. See that file.
*/

#include <string.h>
#include "../Menu/RoboyMenuFull.hpp"
#include "../Event/CFadeManager.hpp"
#include "PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"
extern "C" int HostNetState(void);   // host/online.cpp

extern "C" void HostCycleResolution(int direction);
extern "C" void HostToggleFullscreen();

// Address: 0x00075DE0
// Status: matching
// port: the settings menu of the pause screen, the title and the garage (Menu/PauseSettings.cpp)
void PauseSettingsShow();
BOOL PauseSettingsInput();
BOOL PauseSettingsOpen();
static BOOL s_saveSettings;   // the settings opened from Save, Settings: over page 1, which is hidden meanwhile

void CreateFullRoboyMenu(void * unused, DWORD inGarage) {
	if (inGarage == 0) {
		SetFadeEndColour(0xFF000000, 1/12.f);
	}
	if (g_lpActMan->GetAction(eACTID_ROBOYMENUFULL) == NULL) {
		g_lpActMan->SetGlobal((eGLOBAL)0x1A9, inGarage);
		new CRoboyMenuFull(g_lpActMan->GetAction(eACTID_ACTSEQUENCE), eACTID_ROBOYMENUFULL, (eACTFLAG)0x10003);
	}
}

static BOOL s_titleSettingsShortcut;
static BOOL s_titleSettingsSkipInput;

void OpenTitleSettingsShortcut() {
	if (g_lpActMan->GetAction(eACTID_ROBOYMENUFULL) != NULL) return;
	g_lpActMan->SetGlobal((eGLOBAL)0x1A9, 0);
	g_lpActMan->SetGlobal((eGLOBAL)0x1A3, 13);
	g_lpActMan->SetGlobal((eGLOBAL)0x1A4, 3);
	new CRoboyMenuFull(g_lpActMan->GetAction(eACTID_ACTSEQUENCE), eACTID_ROBOYMENUFULL, (eACTFLAG)0x10003);
	CRoboyMenuFull * menu = (CRoboyMenuFull *)g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	if (menu == NULL) return;
	menu->SetState(3);
	setStartButtonStatesToZero();
	s_titleSettingsSkipInput = TRUE;
	// The title screen and this action can both run in the frame that opens
	// Settings. Consume the confirm edge so it cannot immediately save and
	// close the new page before it is drawn.
	for (UINT i = 0; i < 4; i++) {
		g_inputs[i].pressedButtonMask = 0;
	}
	g_activeControllerInput_MAYBE.pressedButtonMask = 0;
	s_titleSettingsShortcut = TRUE;
}

BOOL IsTitleSettingsShortcutActive() {
	return s_titleSettingsShortcut;
}

BOOL ConsumeTitleSettingsOpenInput() {
	if (!s_titleSettingsSkipInput) return FALSE;
	s_titleSettingsSkipInput = FALSE;
	return TRUE;
}

// Address: 0x00075E90
// Status: matching
// Select (A or start): acts on the selected item of the current page and
// plays the select sound.
void CRoboyMenuFull::SelectItem() {
	SXboxSaveInfoHeader headers[9];
	switch (this->page) {
	case 0:
		switch (this->pages[0].selection) {
		case 3:
			g_lpActMan->SetGlobal((eGLOBAL)0x1A3, 0);
			g_lpActMan->SetGlobal((eGLOBAL)0x1A4, this->pages[this->page].selection);
			g_lpActMan->SetGlobal(eGLOBAL_ROBOYEXITTYPE, 1);
			g_lpActMan->SetGlobal((eGLOBAL)0x1A7, 1);
			this->state = 7;
			SetFadeEndColour(0xFF000000, 1/12.f);
			break;
		case 4: {
			UINT i;
			DWORD music;
			this->SetPageChild(0, FALSE);
			this->page = this->items[0][this->pages[0].selection].page;
			music = g_SaveData.GetGarageMusic();
			for (i = 0; i < this->count; i++) {
				if (music == (DWORD)this->items[this->page][i].value) {
					this->pages[this->page].selection = i;
					break;
				}
			}
			if (this->inGarage == 0) {
				g_lpActMan->SetGlobal((eGLOBAL)0x1A3, this->page);
				g_lpActMan->SetGlobal((eGLOBAL)0x1A4, this->pages[this->page].selection);
				g_lpActMan->SetGlobal(eGLOBAL_ROBOYEXITTYPE, 1);
				this->state = 7;
			} else {
				this->SetPageChild(this->page, TRUE);
			}
			break;
		}
		case 1:
			this->SetPageChild(0, FALSE);
			g_lpActMan->SetGlobal((eGLOBAL)0x1A3, 0);
			if (this->inGarage != 0) {
				g_lpActMan->SetGlobal((eGLOBAL)0x1A4, 1);
			} else {
				g_lpActMan->SetGlobal((eGLOBAL)0x1A4, 0);
			}
			g_lpActMan->SetGlobal(eGLOBAL_ROBOYEXITTYPE, 2);
			this->state = 7;
			break;
		case 5:
			this->SetPageChild(0, FALSE);
			this->page = this->items[0][this->pages[0].selection].page;
			this->pages[this->page].selection = 0;
			while (!this->items[this->page][this->pages[this->page].selection].enabled) {
				this->pages[this->page].selection++;
				if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
					this->pages[this->page].selection = 0;
				}
			}
			if (this->inGarage == 0) {
				g_lpActMan->SetGlobal((eGLOBAL)0x1A3, this->page);
				g_lpActMan->SetGlobal((eGLOBAL)0x1A4, this->pages[this->page].selection);
				g_lpActMan->SetGlobal(eGLOBAL_ROBOYEXITTYPE, 1);
				this->state = 7;
			} else {
				this->SetPageChild(this->page, TRUE);
			}
			break;
		case 2:
			this->SetPageChild(0, FALSE);
			this->page = this->items[0][this->pages[0].selection].page;
			this->pages[this->page].selection = 0;
			while (!this->items[this->page][this->pages[this->page].selection].enabled) {
				this->pages[this->page].selection++;
				if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
					this->pages[this->page].selection = 0;
				}
			}
			this->SetPageChild(this->page, TRUE);
			break;
		default:
			this->SetPageChild(0, FALSE);
			this->page = this->items[0][this->pages[0].selection].page;
			this->pages[this->page].selection = 0;
			this->SetPageChild(this->page, TRUE);
			break;
		}
		break;
	case 6:
		this->SetPageChild(6, FALSE);
		this->page = this->items[6][this->pages[6].selection].page;
		this->pages[this->page].selection = 0;
		while (!this->items[this->page][this->pages[this->page].selection].enabled) {
			this->pages[this->page].selection++;
			if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
				this->pages[this->page].selection = 0;
			}
		}
		this->SetPageChild(this->page, TRUE);
		break;
	case 1:
		switch (this->pages[1].selection) {
		case 0:
			// port: nothing is saved in the online world (Input/PauseScreenInput.cpp)
			if (HostNetState() == 3) {
				playSound(eSFXFILE_SYS, 2, NULL);
				break;
			}
			if (g_XboxSaveManager.CheckHeadersSigned(headers)) {
				this->SetPageChild(this->page, FALSE);
				this->page = 12;
				CreateSaveMenu(0, headers);
			} else {
				this->state = 5;
				showInsufficientMemory(g_activeController_MAYBE);
			}
			this->pages[this->page].selection = 0;
			break;
		case 1:
			// port: Settings opens the settings menu of the pause screen and the title (Menu/PauseSettings.cpp)
			// here, over the Save page, where the original left the garage for a menu of its own (a load, then
			// its Options page)
			this->SetPageChild(1, FALSE);
			PauseSettingsShow();
			s_saveSettings = TRUE;
			break;
			this->FillOptionItems();
			this->SetPageChild(this->page, FALSE);
			this->page = 13;
			this->pages[13].selection = 0;
			if (this->inGarage == 0) {
				g_lpActMan->SetGlobal((eGLOBAL)0x1A3, this->page);
				g_lpActMan->SetGlobal((eGLOBAL)0x1A4, this->pages[this->page].selection);
				g_lpActMan->SetGlobal(eGLOBAL_ROBOYEXITTYPE, 1);
				this->state = 7;
			} else {
				this->SetPageChild(this->page, TRUE);
			}
			break;
		}
		break;
	case 13:
		g_SaveData.SetRumbleEnabled(this->items[13][0].value);
		g_SaveData.SetVolumeSettings(this->items[13][1].fValue, this->items[13][2].fValue);
		g_SaveData.SetMusicShuffle(this->items[13][3].value);
		if (s_titleSettingsShortcut) {
			this->SetPageChild(this->page, FALSE);
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
			s_titleSettingsShortcut = FALSE;
			break;
		}
		this->SetPageChild(this->page, FALSE);
		this->page = this->pages[this->page].parent;
		this->SetPageChild(this->page, TRUE);
		break;
	case 5: {
		CGarageMusicPage * music = (CGarageMusicPage *)g_lpActMan->GetAction(this->children[9]);
		if (music != NULL) {
			g_SaveData.SetGarageMusic(this->items[5][this->pages[this->page].selection].value);
			music->StartSongChange();
		}
		break;
	}
	case 7:
		this->SetPageChild(7, FALSE);
		this->page = this->pages[this->page].parent;
		break;
	case 8:
	case 9:
	case 10:
	case 11:
		g_lpActMan->SetGlobal((eGLOBAL)0x1A3, this->page);
		g_lpActMan->SetGlobal((eGLOBAL)0x1A4, this->pages[this->page].selection);
		g_lpActMan->SetGlobal(eGLOBAL_MENUSELECTEDCHAPTER, this->items[this->page][this->pages[this->page].selection].value);
		g_lpActMan->SetGlobal(eGLOBAL_MENUSELECTEDMISSIONDIGITS34, this->items[this->page][this->pages[this->page].selection].page);
		g_lpActMan->SetGlobal(eGLOBAL_ROBOYEXITTYPE, 1);
		this->state = 7;
		break;
	case 3:
		g_lpActMan->SetGlobal((eGLOBAL)0x1A3, 3);
		g_lpActMan->SetGlobal((eGLOBAL)0x1A4, this->pages[this->page].selection);
		g_lpActMan->SetGlobal(eGLOBAL_MENUSELECTEDCHAPTER, 0x22);
		g_lpActMan->SetGlobal(eGLOBAL_MENUSELECTEDMISSIONDIGITS34, this->pages[this->page].selection);
		g_lpActMan->SetGlobal(eGLOBAL_ROBOYEXITTYPE, 3);
		this->state = 7;
		break;
	case 2:
	case 4:
	case 12:
		break;
	}
	playSound(eSFXFILE_SYS, 0, NULL);
}

// Address: 0x00076660
// Status: matching
// Back (B or back): returns to the parent page, or leaves the menu from page
// 0; plays the back sound.
void CRoboyMenuFull::GoBack() {
	int parent;
	switch (this->page) {
	case 0:
		g_lpActMan->SetGlobal((eGLOBAL)0x1A3, 0);
		g_lpActMan->SetGlobal((eGLOBAL)0x1A4, 0);
		g_lpActMan->SetGlobal(eGLOBAL_ROBOYEXITTYPE, 0);
		this->state = 7;
		SetFadeEndColour(0xFF000000, 1/12.f);
		break;
	case 16:
		this->SetPageChild(16, FALSE);
		this->page = this->pages[this->page].parent;
		playSound(eSFXFILE_SYS, 2, NULL);
		return;
	case 5: {
		CGarageMusicPage * music = (CGarageMusicPage *)g_lpActMan->GetAction(this->children[9]);
		if (music == NULL || !music->IsMovable()) {
			break;
		}
		this->SetPageChild(this->page, FALSE);
		parent = this->pages[this->page].parent;
		this->page = parent;
		this->SetPageChild(parent, TRUE);
		break;
	}
	case 7:
		this->SetPageChild(7, FALSE);
		this->page = this->pages[this->page].parent;
		playSound(eSFXFILE_SYS, 2, NULL);
		return;
	case 13:
		g_SaveData.SetVolumeSettings(this->musicVolume, this->effectVolume);
		// port: backing out leaves the shuffle as it was saved, as it does the volumes
		this->items[13][3].value = g_SaveData.GetMusicShuffle();
		if (s_titleSettingsShortcut) {
			this->SetPageChild(this->page, FALSE);
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
			s_titleSettingsShortcut = FALSE;
			playSound(eSFXFILE_SYS, 2, NULL);
			return;
		}
		this->SetPageChild(this->page, FALSE);
		parent = this->pages[this->page].parent;
		this->page = parent;
		this->SetPageChild(parent, TRUE);
		break;
	default:
		this->SetPageChild(this->page, FALSE);
		parent = this->pages[this->page].parent;
		this->page = parent;
		this->SetPageChild(parent, TRUE);
		break;
	}
	playSound(eSFXFILE_SYS, 2, NULL);
}

// Address: 0x00076850
// Status: matching
// Cursor up: previous item (wrapping), skipping disabled items on pages 8-11.
void CRoboyMenuFull::CursorUp() {
	switch (this->page) {
	case 13:
		this->pages[this->page].selection--;
		if (this->pages[this->page].selection < 0) {
			this->pages[this->page].selection = this->pages[this->page].count - 1;
		}
		break;
	case 5: {
		CGarageMusicPage * music = (CGarageMusicPage *)g_lpActMan->GetAction(this->children[9]);
		if (music != NULL && music->IsMovable()) {
			this->pages[this->page].selection--;
			if (this->pages[this->page].selection < 0) {
				this->pages[this->page].selection = this->pages[this->page].count - 1;
			}
		}
		break;
	}
	case 8:
	case 9:
	case 10:
	case 11:
		this->pages[this->page].selection--;
		if (this->pages[this->page].selection < 0) {
			this->pages[this->page].selection = this->pages[this->page].count - 1;
		}
		while (!this->items[this->page][this->pages[this->page].selection].enabled) {
			this->pages[this->page].selection--;
			if (this->pages[this->page].selection < 0) {
				this->pages[this->page].selection = this->pages[this->page].count - 1;
			}
		}
		break;
	case 6:
	case 7:
	case 12:
		break;
	}
}

// Address: 0x000769F0
// Status: matching
// Cursor down: next item (wrapping), skipping disabled items on pages 8-11.
void CRoboyMenuFull::CursorDown() {
	switch (this->page) {
	case 13:
		this->pages[this->page].selection++;
		if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
			this->pages[this->page].selection = 0;
		}
		break;
	case 5: {
		CGarageMusicPage * music = (CGarageMusicPage *)g_lpActMan->GetAction(this->children[9]);
		if (music != NULL && music->IsMovable()) {
			this->pages[this->page].selection++;
			if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
				this->pages[this->page].selection = 0;
			}
		}
		break;
	}
	case 8:
	case 9:
	case 10:
	case 11:
		this->pages[this->page].selection++;
		if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
			this->pages[this->page].selection = 0;
		}
		while (!this->items[this->page][this->pages[this->page].selection].enabled) {
			this->pages[this->page].selection++;
			if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
				this->pages[this->page].selection = 0;
			}
		}
		break;
	case 6:
	case 7:
	case 12:
		break;
	}
}

// Address: 0x00076BA0
// Status: matching
// Cursor left: previous item on pages 0, 1, 3 and 6; on page 13 turns the
// selected setting down (rumble wraps and rumbles once when switched on,
// the volumes step by 0.05 down to 0).
void CRoboyMenuFull::CursorLeft() {
	float volume;
	switch (this->page) {
	case 1:
		this->pages[1].selection--;
		if (this->pages[this->page].selection < 0) {
			this->pages[this->page].selection = this->pages[this->page].count - 1;
		}
		break;
	case 0:
	case 3:
	case 6:
		this->pages[this->page].selection--;
		if (this->pages[this->page].selection < 0) {
			this->pages[this->page].selection = this->pages[this->page].count - 1;
		}
		while (!this->items[this->page][this->pages[this->page].selection].enabled) {
			this->pages[this->page].selection--;
			if (this->pages[this->page].selection < 0) {
				this->pages[this->page].selection = this->pages[this->page].count - 1;
			}
		}
		break;
	case 13:
		switch (this->pages[13].selection) {
		case 0:
			this->items[13][0].value--;
			if (this->items[this->page][this->pages[this->page].selection].value < 0) {
				this->items[this->page][this->pages[this->page].selection].value = 1;
			}
			if (this->items[this->page][this->pages[this->page].selection].value == 1) {
				g_rumble.Start(g_activeController_MAYBE, 1, NULL);
			}
			break;
		case 1:
			volume = this->items[13][1].fValue - 0.05f;
			if (volume < 0.0f) {
				volume = 0.0f;
			}
			this->items[13][1].fValue = volume;
			g_SaveData.SetVolumeSettings(this->items[13][1].fValue, this->items[13][2].fValue);
			break;
		case 2:
			volume = this->items[13][2].fValue - 0.05f;
			if (volume < 0.0f) {
				volume = 0.0f;
			}
			this->items[13][2].fValue = volume;
			g_SaveData.SetVolumeSettings(this->items[13][1].fValue, this->items[13][2].fValue);
			break;
		case 3:
			this->items[13][3].value--;
			if (this->items[13][3].value < 0) this->items[13][3].value = 2;
			break;
		case 4:
			HostCycleResolution(-1);
			break;
		case 5:
			HostToggleFullscreen();
			break;
		}
		break;
	case 2:
	case 4:
	case 5:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
		break;
	}
}

// Address: 0x00076DC0
// Status: matching
// Cursor right: next item on pages 0, 1, 3 and 6; on page 13 turns the
// selected setting up (volumes up to 1).
void CRoboyMenuFull::CursorRight() {
	float volume;
	switch (this->page) {
	case 1:
		this->pages[1].selection++;
		if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
			this->pages[this->page].selection = 0;
		}
		break;
	case 0:
	case 3:
	case 6:
		this->pages[this->page].selection++;
		if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
			this->pages[this->page].selection = 0;
		}
		while (!this->items[this->page][this->pages[this->page].selection].enabled) {
			this->pages[this->page].selection++;
			if (this->pages[this->page].selection > this->pages[this->page].count - 1) {
				this->pages[this->page].selection = 0;
			}
		}
		break;
	case 13:
		switch (this->pages[13].selection) {
		case 0:
			this->items[13][0].value++;
			if (this->items[this->page][this->pages[this->page].selection].value > 1) {
				this->items[this->page][this->pages[this->page].selection].value = 0;
			}
			if (this->items[this->page][this->pages[this->page].selection].value == 1) {
				g_rumble.Start(g_activeController_MAYBE, 1, NULL);
			}
			break;
		case 1:
			volume = this->items[13][1].fValue + 0.05f;
			if (volume > 1.0f) {
				volume = 1.0f;
			}
			this->items[13][1].fValue = volume;
			g_SaveData.SetVolumeSettings(this->items[13][1].fValue, this->items[13][2].fValue);
			break;
		case 2:
			volume = this->items[13][2].fValue + 0.05f;
			if (volume > 1.0f) {
				volume = 1.0f;
			}
			this->items[13][2].fValue = volume;
			g_SaveData.SetVolumeSettings(this->items[13][1].fValue, this->items[13][2].fValue);
			break;
		case 3:
			this->items[13][3].value++;
			if (this->items[13][3].value > 2) this->items[13][3].value = 0;
			break;
		case 4:
			HostCycleResolution(1);
			break;
		case 5:
			HostToggleFullscreen();
			break;
		}
		break;
	case 2:
	case 4:
	case 5:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
		break;
	}
}

// Address: 0x00077000
// Status: matching
// Reads the active controller: A/start select, B/back go back, the d-pad and
// the left stick move the cursor. A held direction repeats after a delay that
// shortens from 15 frames down to 10; a stick direction moves once at once.
void CRoboyMenuFull::PollController() {
	if (!this->inputEnabled) {
		return;
	}
	// port: the Options page (13), however it is reached, is the settings menu of the pause screen and the title
	// (Menu/PauseSettings.cpp), drawn in its place (RoboyMenuFull.cpp); closed, the page is left as its confirm leaves
	// it, with what the settings hold (backing out would put the volumes back as they were)
	if (s_saveSettings) {
		PauseSettingsInput();
		if (!PauseSettingsOpen()) {
			s_saveSettings = FALSE;
			this->SetPageChild(1, TRUE);
		}
		return;
	}
	static BOOL s_pageSettings;
	if (this->page == 13) {
		if (!s_pageSettings) {
			s_pageSettings = TRUE;
			this->SetPageChild(13, FALSE);
			PauseSettingsShow();
			return;
		}
		PauseSettingsInput();
		if (!PauseSettingsOpen()) {
			s_pageSettings = FALSE;
			float music, effects;
			g_SaveData.GetVolumeSettings(&music, &effects);
			this->items[13][0].value = g_SaveData.GetRumbleEnabled();
			this->items[13][1].fValue = music;
			this->items[13][2].fValue = effects;
			this->items[13][3].value = g_SaveData.GetMusicShuffle();
			this->SelectItem();
		}
		return;
	}
	// port: what a test's script steps on (host/script.cpp)
	HostScreen("garage page=%d item=%d", this->page, this->pages[this->page].selection);
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 4) {
		this->SelectItem();
		return;
	}
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 1) {
		this->SelectItem();
		return;
	}
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 8) {
		this->GoBack();
		return;
	}
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 2) {
		this->GoBack();
		return;
	}

	if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x1000) {
		this->CursorUp();
		return;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x1000) {
		if (++this->timers[0].count > this->timers[0].delay) {
			this->CursorUp();
			this->timers[0].count = 0;
			if (--this->timers[0].delay < 10) {
				this->timers[0].delay = 10;
			}
			return;
		}
	} else {
		this->timers[0].count = 0;
		this->timers[0].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.lStickY <= -0.5f) {
		if (this->timers[4].count == -1) {
			this->timers[4].count = 0;
			this->CursorUp();
			return;
		}
		if (++this->timers[4].count > this->timers[4].delay) {
			this->CursorUp();
			this->timers[4].count = 0;
			if (--this->timers[4].delay < 10) {
				this->timers[4].delay = 10;
			}
			return;
		}
	} else {
		this->timers[4].count = -1;
		this->timers[4].delay = 15;
	}

	if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x2000) {
		this->CursorDown();
		return;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x2000) {
		if (++this->timers[1].count > this->timers[1].delay) {
			this->CursorDown();
			this->timers[1].count = 0;
			if (--this->timers[1].delay < 10) {
				this->timers[1].delay = 10;
			}
			return;
		}
	} else {
		this->timers[1].count = 0;
		this->timers[1].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.lStickY >= 0.5f) {
		if (this->timers[5].count == -1) {
			this->timers[5].count = 0;
			this->CursorDown();
			return;
		}
		if (++this->timers[5].count > this->timers[5].delay) {
			this->CursorDown();
			this->timers[5].count = 0;
			if (--this->timers[5].delay < 10) {
				this->timers[5].delay = 10;
			}
			return;
		}
	} else {
		this->timers[5].count = -1;
		this->timers[5].delay = 15;
	}

	if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x4000) {
		this->CursorLeft();
		return;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x4000) {
		if (++this->timers[3].count > this->timers[3].delay) {
			this->CursorLeft();
			this->timers[3].count = 0;
			if (--this->timers[3].delay < 10) {
				this->timers[3].delay = 10;
			}
			return;
		}
	} else {
		this->timers[3].count = 0;
		this->timers[3].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.lStickX <= -0.5f) {
		if (this->timers[7].count == -1) {
			this->timers[7].count = 0;
			this->CursorLeft();
			return;
		}
		if (++this->timers[7].count > this->timers[7].delay) {
			this->CursorLeft();
			this->timers[7].count = 0;
			if (--this->timers[7].delay < 10) {
				this->timers[7].delay = 10;
			}
			return;
		}
	} else {
		this->timers[7].count = -1;
		this->timers[7].delay = 15;
	}

	if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x8000) {
		this->CursorRight();
		return;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x8000) {
		if (++this->timers[2].count > this->timers[2].delay) {
			this->CursorRight();
			this->timers[2].count = 0;
			if (--this->timers[2].delay < 10) {
				this->timers[2].delay = 10;
			}
			return;
		}
	} else {
		this->timers[2].count = 0;
		this->timers[2].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.lStickX >= 0.5f) {
		if (this->timers[6].count == -1) {
			this->timers[6].count = 0;
			this->CursorRight();
			return;
		}
		if (++this->timers[6].count > this->timers[6].delay) {
			this->CursorRight();
			this->timers[6].count = 0;
			if (--this->timers[6].delay < 10) {
				this->timers[6].delay = 10;
			}
		}
	} else {
		this->timers[6].count = -1;
		this->timers[6].delay = 15;
	}
}

// Address: 0x00077400
// Status: matching
// Fills the high score tables of the four test runs with the default scores:
// four from the per-stage target tables and a fixed fifth, by five
// characters. m_dwMinute is never written (the original leaves it
// uninitialized).
void resetHighScores() {
	ePLAYERCHARID characters[5] = {
		ePLAYERCHARID_BEAT, ePLAYERCHARID_CORN, ePLAYERCHARID_GUM, ePLAYERCHARID_COMBO, ePLAYERCHARID_YOYO
	};
	STestRunScoreUnpacked score;
	DWORD stageId;
	int i;
	int rank;

	for (i = 0; i < 13; i++) {
		stageId = g_iStageIndexToId[g_iJetGraffitiStageIds[i]];
		for (rank = 0; rank < 5; rank++) {
			score.m_Character = characters[rank];
			if (rank < 4) {
				score.m_dwScore = g_dwJetGraffitiScoresPerStage[3 - rank][i];
			} else {
				score.m_dwScore = 180000;
			}
			score.m_dwScoreRank = 0;
			score.m_dwTimeRank = 4 - rank;
			score.m_dwYear = 2002;
			score.m_dwMonth = i + 2;
			score.m_dwDay = rank + 1;
			score.m_dwHour = 0;
			score.m_dwSecond = 0;
			g_SaveData.AddHighScore(stageId, eTESTRUN_GRAFFITI, &score);
		}
	}
	for (i = 0; i < 13; i++) {
		stageId = g_iStageIndexToId[g_iJetTechStageIds[i]];
		for (rank = 0; rank < 5; rank++) {
			score.m_Character = characters[rank];
			if (rank < 4) {
				score.m_dwScore = g_dwJetTechScoresPerStage[4 - rank][i];
			} else {
				score.m_dwScore = 100;
			}
			score.m_dwScoreRank = 4 - rank;
			score.m_dwTimeRank = 0;
			score.m_dwYear = 2002;
			score.m_dwMonth = i + 2;
			score.m_dwDay = rank + 1;
			score.m_dwHour = 0;
			score.m_dwSecond = 0;
			g_SaveData.AddHighScore(stageId, eTESTRUN_TECH, &score);
		}
	}
	for (i = 0; i < 6; i++) {
		stageId = g_iStageIndexToId[g_iJetDashStageIds[i]];
		for (rank = 0; rank < 5; rank++) {
			score.m_Character = characters[rank];
			if (rank < 4) {
				score.m_dwScore = g_dwJetDashScoresPerStage[3 - rank][i];
			} else {
				score.m_dwScore = 54000;
			}
			score.m_dwScoreRank = 0;
			score.m_dwTimeRank = 4 - rank;
			score.m_dwYear = 2002;
			score.m_dwMonth = i + 2;
			score.m_dwDay = rank + 1;
			score.m_dwHour = 0;
			score.m_dwSecond = 0;
			g_SaveData.AddHighScore(stageId, eTESTRUN_DASH, &score);
		}
	}
	for (i = 0; i < 7; i++) {
		stageId = g_iStageIndexToId[g_iJetFlagStageIds[i]];
		for (rank = 0; rank < 5; rank++) {
			score.m_Character = characters[rank];
			if (rank < 4) {
				score.m_dwScore = g_dwJetFlagScoresPerStage[3 - rank][i];
			} else {
				score.m_dwScore = 108000;
			}
			score.m_dwScoreRank = 0;
			score.m_dwTimeRank = 4 - rank;
			score.m_dwYear = 2002;
			score.m_dwMonth = i + 2;
			score.m_dwDay = rank + 1;
			score.m_dwHour = 0;
			score.m_dwSecond = 0;
			g_SaveData.AddHighScore(stageId, eTESTRUN_FLAG, &score);
		}
	}
}

// Address: 0x0020CFC0
RoboyMenuPage g_roboyMenuPages[17] = {
	{ 0, 6, 0, -1 },
	{ 1, 2, 0, 0 },
	{ 2, 0, 0, 0 },
	{ 3, 0xd, 0, 0 },
	{ 4, 0, 0, 0 },
	{ 5, 0, 0, 0 },
	{ 6, 4, 0, 0 },
	{ 7, 0, 0, 1 },
	{ 8, 0xd, 0, 6 },
	{ 9, 0xd, 0, 6 },
	{ 0xa, 6, 0, 6 },
	{ 0xb, 7, 0, 6 },
	{ 0xc, 2, 0, 1 },
	{ 0xd, 6, 0, 1 },
	{ 0xe, 3, 0, 0xc },
	{ 0xf, 3, 0, 0xc },
	{ 0x10, 2, 0, 0 }
};

extern int g_iStageIndexToId[24];

extern int g_iJetGraffitiStageIds[13];

extern int g_iJetTechStageIds[13];

extern int g_iJetDashStageIds[13];

extern int g_iJetFlagStageIds[13];

// Address: 0x0020D0D0
RoboyMenuItem g_roboyMenuRootItems[6] = {
	{ 0, 1, 1, { 0 } },
	{ 1, 2, 1, { 0 } },
	{ 2, 3, 0, { 0 } },
	{ 3, 4, 1, { 0 } },
	{ 4, 5, 0, { 0 } },
	{ 5, 6, 0, { 0 } }
};

// Address: 0x0020D130
DWORD g_roboyCounts_MAYBE[4] = {
	5, 5, 5, 5
};
