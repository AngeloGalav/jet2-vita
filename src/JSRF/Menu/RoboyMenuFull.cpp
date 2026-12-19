/* JSRF Decompilation: JSRF/Menu/RoboyMenuFull.cpp
Object 0x00074D60-0x000776EF: CRoboyMenuFull, the full
garage menu, and the global resetHighScores.

The code at
0x000776F0-0x0007820D belongs to CPauseScreen (0x000776F0 is slot 1 of
its vtable 0x001CCD18, the helpers after it work on its fields and are called
by its constructor), so it is in PauseScreen.cpp. See that file.
*/

#include <string.h>
#include "RoboyMenuFull.hpp"
#include "../Event/CFadeManager.hpp"
#include "../Files/Files.hpp"
#include "../Sound/TrtSoundXbox.hpp"

// port: the custom music (host/music.cpp): the garage's music list holds its songs after the game's, or alone
extern "C" int HostCustomMusicMode(void);
extern "C" int HostCustomMusicCount(void);
extern "C" int HostNetState(void);   // host/online.cpp: 3 in the online world
static int s_gameSongs = 30;   // how many of the list's first items are the game's songs (0x1E on), the rest custom (0x100 on)

BOOL IsTitleSettingsShortcutActive();
BOOL ConsumeTitleSettingsOpenInput();

// Address: 0x00075A30
// Status: matching
CRoboyMenuFull::CRoboyMenuFull(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) : CDrawBase(lpParent, ActID, ActFlag) {
	LightSettings light;
	int i;

	this->inputEnabled = TRUE;
	this->state = 0;
	g_lpActMan->SetGlobal((eGLOBAL)0x1A2, 0);
	this->inGarage = g_lpActMan->GetGlobal((eGLOBAL)0x1A9);
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1A9) == 0) {
		this->file = (RoboyMenuRecord *)FileGet(eFILETYPE_MAP, 0, 3, 6);
	} else {
		this->file = (RoboyMenuRecord *)FileGet(eFILETYPE_GARAGE, 0, 4, 0);
	}
	this->pages = g_roboyMenuPages;
	memset(this->items, 0, sizeof(this->items));
	this->items[0] = (RoboyMenuItem *)operator new(sizeof(g_roboyMenuRootItems));
	memcpy(this->items[0], g_roboyMenuRootItems, sizeof(g_roboyMenuRootItems));
	// port: Save is dark in the online world: nothing is saved there, and its Settings are the pause screen's
	if (HostNetState() == 3) this->items[0][0].enabled = FALSE;
	this->items[3] = (RoboyMenuItem *)operator new(13 * sizeof(RoboyMenuItem));
	this->FillFlagItems();
	this->items[13] = (RoboyMenuItem *)operator new(6 * sizeof(RoboyMenuItem));
	this->FillOptionItems();
	// port: the garage's music list: the game's 30 songs, then the custom music (Mixed), or it alone (Only); see s_gameSongs.
	// Only with no custom song encoded shows the game's songs, though any of them picked is the radio, which is silent.
	int customMode = HostCustomMusicMode();
	s_gameSongs = customMode == 2 && HostCustomMusicCount() > 0 ? 0 : 30;
	this->count = s_gameSongs + (customMode != 0 ? HostCustomMusicCount() : 0);
	if (this->count > 400) this->count = 400;
	this->pages[5].count = this->count;
	this->items[5] = (RoboyMenuItem *)operator new(this->count * sizeof(RoboyMenuItem));
	this->FillMusicItems();
	this->items[6] = (RoboyMenuItem *)operator new(4 * sizeof(RoboyMenuItem));
	this->items[8] = (RoboyMenuItem *)operator new(13 * sizeof(RoboyMenuItem));
	this->items[9] = (RoboyMenuItem *)operator new(13 * sizeof(RoboyMenuItem));
	this->items[10] = (RoboyMenuItem *)operator new(6 * sizeof(RoboyMenuItem));
	this->items[11] = (RoboyMenuItem *)operator new(7 * sizeof(RoboyMenuItem));
	this->FillStageItems();
	this->page = g_lpActMan->GetGlobal((eGLOBAL)0x1A3);
	this->pages[this->page].selection = g_lpActMan->GetGlobal((eGLOBAL)0x1A4);
	// port: (the cursor does not begin on Save where it is dark)
	if (this->page == 0) {
		for (i = 0; i < 6 && !this->items[0][this->pages[0].selection].enabled; i++) {
			this->pages[0].selection = (this->pages[0].selection + 1) % 6;
		}
	}
	for (i = 0; i < 10; i++) {
		this->timers[i].count = 0;
		this->timers[i].delay = 15;
	}
	this->timers[4].count = -1;
	this->timers[5].count = -1;
	for (i = 0; i < 11; i++) {
		this->children[i] = (eACTID)0;
	}
	this->SetPageChild(this->page, TRUE);
	g_lightStack.CopyDefaultPart(&light);
	light.lightDirection1.x = 0.0f;
	light.lightDirection1.y = 0.0f;
	light.lightDirection1.z = 1.0f;
	light.fogEnable = FALSE;
	light.lightColour = 0xFFFFFF;
	light.ambient = 0;
	g_lightStack.SetBasePart(&light);
	g_lightStack.SetPart(&light);
	g_lightStack.ApplyPartLights(FALSE);
	this->m_dwZSort = 0x14;
}

// Address: 0x00074D60
// Status: matching
// Frees the item arrays; the implicit ~CDrawBase calls ~CActBase.
CRoboyMenuFull::~CRoboyMenuFull() {
	for (int i = 0; i < 17; i++) {
		if (this->items[i] != NULL) {
			operator delete(this->items[i]);
		}
	}
	g_lpActMan->SetGlobal((eGLOBAL)0x1A2, 1);
}

// Address: 0x00074DE0
// Status: matching
void CRoboyMenuFull::Exec0Default() {
	if (this->state == 3 && IsTitleSettingsShortcutActive()) {
		if (!ConsumeTitleSettingsOpenInput()) this->PollController();
		return;
	}
	switch (this->state) {
	case 0:
		if (getSomeUnknownAllocated_0x6Field()) {
			g_lpActMan->setCoveredPauseNextFrame(TRUE);
			SetFadeEndColour(0, 1/12.f);
			StopAllSounds();
			this->state = 3;
		}
		break;
	case 5:
		if (getSomeUnknownAllocated_0x6Field()) {
			g_lpActMan->setCoveredPauseNextFrame(TRUE);
			SetFadeEndColour(0, 1/12.f);
		}
		break;
	}
}

// Address: 0x00074E50
// Status: matching
// Selected item of a page (called by the child objects with ecx = the menu).
int CRoboyMenuFull::PageSelection(int page) {
	return this->pages[page].selection;
}

// Slot 9 of the vtable: the body is identical to
// CPauseScreen::DrawListCoveredPause (0x00077730), into which the
// linker folded it.
BOOL PauseSettingsOpen();       // port: Menu/PauseSettings.cpp
void PauseSettingsOverlay();
void PauseSettingsBackdrop();
inline void CRoboyMenuFull::DrawListCoveredPause(unsigned) {
	D3DRECT viewport = { 0, 0, 640, 480 };
	g_pMGameGLInterface->SetDepthBias(0);
	g_pMGameGLInterface->setViewport(&viewport);
	g_pMGameGLInterface->SetProjection(0x222, 1.0f, 4000.0f);
	g_lpActMan->DrawChildren();
	// port: the settings (opened from Save, Settings in the garage) over the menu, its page hidden meanwhile
	if (PauseSettingsOpen()) {
		PauseSettingsBackdrop();
		PauseSettingsOverlay();
	}
}

// Address: 0x00074E70
// Status: matching
// Id of an item, -1 for a page without items.
int CRoboyMenuFull::ItemId(int page, int item) {
	RoboyMenuItem * items = this->items[page];
	if (items != NULL) {
		return items[item].id;
	}
	return -1;
}

// Address: 0x00074EA0
// Status: matching
// Value of an item, -1 for a page without items.
int CRoboyMenuFull::ItemValue(int page, int item) {
	RoboyMenuItem * items = this->items[page];
	if (items != NULL) {
		return items[item].value;
	}
	return -1;
}

// Address: 0x00074ED0
// Status: matching
// Enabled flag of an item, FALSE for a page without items.
BOOL CRoboyMenuFull::IsItemEnabled(int page, int item) {
	RoboyMenuItem * items = this->items[page];
	if (items != NULL) {
		return items[item].enabled;
	}
	return FALSE;
}

// Address: 0x00074F00
// Status: matching
void CRoboyMenuFull::SetState(DWORD state) {
	this->state = state;
}

// Address: 0x00074F10
// Status: matching
// Creates (create TRUE) or deletes the child object that draws a page. The
// cases are in the original's order (the order of their exception states
// and code): 0, 6, 1, 3, 8-11, 13, 5.
void CRoboyMenuFull::SetPageChild(int page, BOOL create) {
	CActBase * child;
	switch (page) {
	case 0:
		if (create) {
			if (this->children[0] == 0) {
				this->children[0] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new CMainPage(this, this->children[0], (eACTFLAG)0x100);
			}
		} else {
			child = g_lpActMan->GetAction(this->children[0]);
			if (child != NULL) {
				child->SetDelete(child);
				child->SetDeleteChild(child->m_lpChild);
			}
			this->children[0] = (eACTID)0;
		}
		break;
	case 6:
		if (create) {
			if (this->children[1] == 0) {
				this->children[1] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new CStageListPage(this, this->children[1], (eACTFLAG)0x100);
			}
		} else {
			child = g_lpActMan->GetAction(this->children[1]);
			if (child != NULL) {
				child->SetDelete(child);
				child->SetDeleteChild(child->m_lpChild);
			}
			this->children[1] = (eACTID)0;
		}
		break;
	case 1:
		if (create) {
			if (this->children[3] == 0) {
				this->children[3] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new CSaveSettingsPage_MAYBE(this, this->children[3], (eACTFLAG)0x100);
			}
		} else {
			child = g_lpActMan->GetAction(this->children[3]);
			if (child != NULL) {
				child->SetDelete(child);
				child->SetDeleteChild(child->m_lpChild);
			}
			this->children[3] = (eACTID)0;
		}
		break;
	case 3:
		if (create) {
			if (this->children[4] == 0) {
				this->children[4] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new CTutorialPage(this, this->children[4], (eACTFLAG)0x100);
			}
		} else {
			child = g_lpActMan->GetAction(this->children[4]);
			if (child != NULL) {
				child->SetDelete(child);
				child->SetDeleteChild(child->m_lpChild);
			}
			this->children[4] = (eACTID)0;
		}
		break;
	case 8:
	case 9:
	case 10:
	case 11:
		if (create) {
			if (this->children[2] == 0) {
				this->children[2] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new CStageScores(this, this->children[2], (eACTFLAG)0x100);
			}
		} else {
			child = g_lpActMan->GetAction(this->children[2]);
			child->SetDeleteChild(child);
			this->children[2] = (eACTID)0;
		}
		break;
	case 13:
		if (create) {
			if (this->children[8] == 0) {
				this->children[8] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new COptionsPage(this, this->children[8], (eACTFLAG)0x100);
			}
		} else {
			child = g_lpActMan->GetAction(this->children[8]);
			child->SetDeleteChild(child);
			this->children[8] = (eACTID)0;
		}
		break;
	case 5:
		if (create) {
			if (this->children[9] == 0) {
				this->children[9] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new CGarageMusicPage(this, this->children[9], (eACTFLAG)0x100);
			}
		} else {
			child = g_lpActMan->GetAction(this->children[9]);
			child->SetDeleteChild(child);
			this->children[9] = (eACTID)0;
		}
		break;
	}
}

// Address: 0x00075490
// Status: matching
// Items of page 3 (13 entries): an item is enabled when special flag
// 0x180 + n is set, and its value is special flag 0x1A0 + n. Any enabled item
// enables item 2 of page 0.
void CRoboyMenuFull::FillFlagItems() {
	int i;
	if (this->items[3] != NULL) {
		for (i = 0; i < 13; i++) {
			this->items[3][i].id = i;
			this->items[3][i].page = 0;
			this->items[3][i].enabled = FALSE;
			this->items[3][i].value = -1;
		}
		for (i = 0; i < 13; i++) {
			if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, 0x1A0 + i - 0x20)) {
				this->items[0][2].enabled = TRUE;
				this->items[3][i].enabled = TRUE;
				if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, 0x1A0 + i)) {
					this->items[3][i].value = 1;
				} else {
					this->items[3][i].value = 0;
				}
			}
		}
	}
}

// Address: 0x00075560
// Status: matching
// Items of page 13 (options): rumble, music volume and effect volume, from
// the save data. The volumes are also kept to restore them on cancel.
void CRoboyMenuFull::FillOptionItems() {
	float volMusic;
	float volSfx;
	this->pages[13].count = 6;
	if (this->items[13] != NULL) {
		this->items[13][0].id = 0;
		this->items[13][0].page = 0;
		this->items[13][0].enabled = TRUE;
		this->items[13][0].value = 0;
		this->items[13][1].id = 1;
		this->items[13][1].page = 0;
		this->items[13][1].enabled = TRUE;
		this->items[13][1].value = 0;
		this->items[13][2].id = 2;
		this->items[13][2].page = 0;
		this->items[13][2].enabled = TRUE;
		this->items[13][2].value = 0;
		this->items[13][3].id = 3;
		this->items[13][3].page = 0;
		this->items[13][3].enabled = TRUE;
		this->items[13][3].value = g_SaveData.GetMusicShuffle();
		for (int i = 4; i < 6; i++) {
			this->items[13][i].id = i;
			this->items[13][i].page = 0;
			this->items[13][i].enabled = TRUE;
			this->items[13][i].value = 0;
		}
		this->items[13][0].value = g_SaveData.GetRumbleEnabled();
		g_SaveData.GetVolumeSettings(&volMusic, &volSfx);
		this->items[13][1].fValue = volMusic;
		this->items[13][2].fValue = volSfx;
		this->musicVolume = volMusic;
		this->effectVolume = volSfx;
	}
}

// Address: 0x00075640
// Status: matching
// Items of page 5 (garage music): count songs, values 0x1E onwards, all
// enabled; enables item 4 of page 0. The enabled flag is written twice and
// read back, as in the original.
void CRoboyMenuFull::FillMusicItems() {
	UINT i;
	if (this->items[5] != NULL) {
		for (i = 0; i < this->count; i++) {
			this->items[5][i].id = i;
			this->items[5][i].page = 0;
			this->items[5][i].enabled = TRUE;
			this->items[5][i].value = 0;
			this->items[5][i].value = i < (UINT)s_gameSongs ? i + 0x1E : 0x100 + (i - s_gameSongs);
			this->items[5][i].enabled = TRUE;
			if (this->items[5][i].enabled) {
				this->items[0][4].enabled = TRUE;
			}
		}
	}
}

// Address: 0x000756E0
// Status: matching
// Quality: stand-in (a copy of this in a local is used for the items and this for the file)
// Items of page 6 and pages 8 to 11 (only in chapter 9): one flag per stage
// for "all souls held", then the four pages from the four runs of file
// records; an item whose stage is complete is enabled and enables item 5 of
// page 0 and its page's item of page 6.
void CRoboyMenuFull::FillStageItems() {
	BOOL complete[14];
	int i;
	CRoboyMenuFull * self = this;
	if (self->items[6] != NULL && g_SaveData.GetReturnChapterNo() == 9) {
		for (i = 0; i < 14; i++) {
			DWORD total = g_SaveData.GetTotalSoulsInStage(g_iStageIndexToId[i]);
			complete[i] = total == g_SaveData.GetHeldSoulsInStage(g_iStageIndexToId[i]);
		}
		self->items[6][0].id = 0;
		self->items[6][0].page = 8;
		self->items[6][0].enabled = FALSE;
		self->items[6][0].value = -1;
		self->items[6][1].id = 1;
		self->items[6][1].page = 9;
		self->items[6][1].enabled = FALSE;
		self->items[6][1].value = -1;
		self->items[6][2].id = 2;
		self->items[6][2].page = 10;
		self->items[6][2].enabled = FALSE;
		self->items[6][2].value = -1;
		self->items[6][3].id = 3;
		self->items[6][3].page = 11;
		self->items[6][3].enabled = FALSE;
		self->items[6][3].value = -1;
		for (i = 0; i < 13; i++) {
			self->items[8][i].id = this->file[i].stageIndex;
			self->items[8][i].page = this->file[i].page;
			self->items[8][i].enabled = FALSE;
			self->items[8][i].value = this->file[i].value;
			if (complete[this->file[i].stageIndex] == TRUE) {
				self->items[8][i].enabled = TRUE;
				self->items[0][5].enabled = TRUE;
				self->items[6][0].enabled = TRUE;
			}
		}
		for (i = 0; i < 13; i++) {
			self->items[9][i].id = this->file[i + 13].stageIndex;
			self->items[9][i].page = this->file[i + 13].page;
			self->items[9][i].enabled = FALSE;
			self->items[9][i].value = this->file[i + 13].value;
			if (complete[this->file[i + 13].stageIndex] == TRUE) {
				self->items[9][i].enabled = TRUE;
				self->items[0][5].enabled = TRUE;
				self->items[6][1].enabled = TRUE;
			}
		}
		for (i = 0; i < 6; i++) {
			self->items[10][i].id = this->file[26 + i].stageIndex;
			self->items[10][i].page = this->file[26 + i].page;
			self->items[10][i].enabled = FALSE;
			self->items[10][i].value = this->file[26 + i].value;
			if (complete[this->file[26 + i].stageIndex] == TRUE) {
				self->items[10][i].enabled = TRUE;
				self->items[0][5].enabled = TRUE;
				self->items[6][2].enabled = TRUE;
			}
		}
		for (i = 0; i < 7; i++) {
			self->items[11][i].id = this->file[i + 32].stageIndex;
			self->items[11][i].page = this->file[i + 32].page;
			self->items[11][i].enabled = FALSE;
			self->items[11][i].value = this->file[i + 32].value;
			if (complete[this->file[i + 32].stageIndex] == TRUE) {
				self->items[11][i].enabled = TRUE;
				self->items[0][5].enabled = TRUE;
				self->items[6][3].enabled = TRUE;
			}
		}
	}
}

// Address: 0x00075CE0
// Status: matching
// CRoboyMenuFull::`scalar_deleting_destructor', generated here with the
// vtable by the constructor.

// Slot 13: not in this object's code; folded into the identical body at
// 0x000AECC0 (a virtual call of slot 1). Slot 15: folded into 0x000B3DE0 (a
// virtual call of slot 3).
inline void CRoboyMenuFull::Exec0UncoveredPause() {
	this->Exec0Default();
}

inline void CRoboyMenuFull::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

