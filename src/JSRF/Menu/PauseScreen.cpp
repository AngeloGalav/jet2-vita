/* JSRF Decompilation: JSRF/Menu/PauseScreen.cpp
Object 0x000776F0-0x00079B4F: CPauseScreen, its
helpers and input handlers, its creator SpawnMenuFromFlags and two globals
(SetMenuFlag, CreateUncoveredPause).

*/

#include <string.h>
#include "PauseScreen.hpp"
#include "../Event/CFadeManager.hpp"
#include "../Input/PadHost.hpp"
#include "../Player/CPlayer.hpp"
#include "../Mission/CMission.hpp"
#include "../Mission/CMissionOverlay.hpp"

// port: the settings on the pause screen (PauseSettings.cpp), drawn over it
void PauseSettingsReset();
BOOL PauseSettingsOpen();
BOOL NetGhostIs(const CPlayer * player);   // port: Player/NetGhost.cpp: another player of the online world
void PauseSettingsOverlay();
// port: Return to Title, on X (PauseSettings.cpp, Input/PauseScreenInput.cpp)
BOOL PauseTitleOffered();
void DrawTitleHint();

// Address: 0x00078520
// Status: matching
// GetHeldSoulsInStage reads the mission's stage id without the NULL check
// made above (as in the original).
CPauseScreen::CPauseScreen(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, int mode, DWORD missionId) : CDrawBase(lpParent, ActID, ActFlag) {
	LightSettings light;
	MissionStats out;
	CMission * mission;
	CMissionOverlay * child1163;
	int i;
	UINT n;

	PauseThirdADXTrack(1);
	PauseSettingsReset();
	this->state = 0;
	this->closed = 0;
	this->choice = 0;
	g_lpActMan->SetGlobal((eGLOBAL)0x1A1, 0);
	g_lpActMan->SetGlobal((eGLOBAL)0x1AE, 0);
	g_lpActMan->SetGlobal(eGLOBAL_EXITMISSION_MAYBE, 0);
	g_lpActMan->SetGlobal((eGLOBAL)0x19C, 0);
	g_lpActMan->SetGlobal((eGLOBAL)0x19D, 0);
	this->mode = mode;
	this->missionId = missionId;
	this->page = 0;
	this->pages = NULL;
	for (i = 0; i < 7; i++) {
		this->items[i] = NULL;
	}
	this->toggle = 0;
	this->pauseOptions = NULL;
	// -1 (no character, as after loading a save) reads the word before the array on the Xbox, charIdToIcon_MAYBE's
	// last; on x64 the DWORD index would be 4 GB past it
	UINT charId = g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1);
	this->player1Char = charId < 24 ? someCharIdMapping[charId] : (ePLAYERCHARID)0x29;
	FillPauseSummary(&out);
	this->pauseOptions = out.pauseOptions;
	for (i = 0; i < 10; i++) {
		this->timers[i].count = 0;
		this->timers[i].delay = 15;
	}
	this->timers[4].count = -1;
	this->timers[5].count = -1;
	this->returnMissionId_MAYBE = missionId;
	mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL) {
		this->stageId = mission->stageId;
		this->file = (mission->stageId >> 16);
		this->variant = mission->stageId & 0xFFFF;
	} else {
		this->stageId = 0;
		this->file = 0;
		this->variant = 0;
	}
	for (i = 0; i < 6; i++) {
		this->children[i] = (eACTID)0;
	}
	this->flags = 0;
	this->playerCount = 0;
	for (n = eACTID_PLAYER_MIN; n <= eACTID_PLAYER_MAX; n++) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction((eACTID)n);
		// port: not the other players of the online world, whom the map shows where they are now, not where they
		// were when the game was paused (PauseMapItems.cpp)
		if (player != NULL && !NetGhostIs(player)) {
			if (n == eACTID_PLAYER_MIN) {
				this->players[this->playerCount].charId = player->charID;
			} else {
				this->players[this->playerCount].charId = -1;
			}
			this->players[this->playerCount].position = player->position;
			this->players[this->playerCount].angle = player->angleY;
			this->playerCount++;
		}
	}
	child1163 = (CMissionOverlay *)g_lpActMan->GetAction(eACTID_MISSIONOVERLAY);
	this->mapObjectCnt = child1163->pointCount;
	if (this->mapObjectCnt != 0) {
		this->mapObjects = (MapObject *)operator new(this->mapObjectCnt * sizeof(MapObject));
		memcpy(this->mapObjects, child1163->points, this->mapObjectCnt * sizeof(MapObject));
	} else {
		this->mapObjects = NULL;
	}
	this->soulCount = g_SaveData.GetSoulCount();
	this->heldSouls = g_SaveData.GetHeldSoulsInStage(mission->stageId);
	this->finishedTags = out.finishedTags;
	this->totalTags = out.totalTags;
	if (out.totalTags > 0) {
		this->tagPercent = rint((float)out.finishedTags / (float)out.totalTags * 100.0f);
	} else {
		this->tagPercent = 0;
	}
	this->hasToggle = FALSE;
	for (n = 0; n < 23; n++) {
		if (n == 14 || (n > 15 && n <= 21) || !g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[n].presentFlag)) {
			this->specialEnabled[n] = FALSE;
		} else {
			this->specialEnabled[n] = TRUE;
			this->hasToggle = TRUE;
		}
	}
	this->pages = (RoboyMenuPage *)operator new(7 * sizeof(RoboyMenuPage));
	memcpy(this->pages, g_pauseMenuPages, 7 * sizeof(RoboyMenuPage));
	this->FillPage0Items();
	switch (this->mode) {
	case 1:
		this->FillCharacterItems();
	case 0:
		this->FillStageItems();
		break;
	}
	this->SetPageChildren(this->page, TRUE);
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
	g_lpActMan->SetFallbackBgColor(0x469696, TRUE);
	PauseAllSounds(1);
}

// Address: 0x000776F0
// Status: matching
// Fades in once (state 0 to 1).
void CPauseScreen::Exec0Default() {
	if (this->state == 0 && getSomeUnknownAllocated_0x6Field()) {
		g_lpActMan->setCoveredPauseNextFrame(TRUE);
		SetFadeEndColour(0, 1/12.f);
		this->state = 1;
	}
}

// Address: 0x00077730
// Status: matching
// Listed as CRoboyMenuFull::DrawListCoveredPause; CRoboyMenuFull's identical
// inline copy is folded into this body (both vtables point here).
void CPauseScreen::DrawListCoveredPause(unsigned) {
	D3DRECT viewport = { 0, 0, 640, 480 };
	g_pMGameGLInterface->SetDepthBias(0);
	g_pMGameGLInterface->setViewport(&viewport);
	g_pMGameGLInterface->SetProjection(0x222, 1.0f, 4000.0f);
	// port: while the settings are open they take the screen, on the pause screen's background
	BOOL pause = g_lpActMan->GetAction(eACTID_PAUSESCREEN) == this;
	if (!pause || !PauseSettingsOpen()) g_lpActMan->DrawChildren();
	if (pause) PauseSettingsOverlay();
	if (pause && !PauseSettingsOpen() && this->page == 0 && this->state == 3 && PauseTitleOffered()) DrawTitleHint();
}

// Address: 0x000777A0
// Status: matching
// Items of page 0 by mode: four items (two of them disabled in mode 0), or
// two in mode 2 (the second disabled for kinds 2 and 8 of the pause options).
extern "C" int HostNetState(void);          // host/online.cpp: 3 in the online world

void CPauseScreen::FillPage0Items() {
	switch (this->mode) {
	case 0:
		this->pages[0].count = 4;
		this->items[0] = (PauseItem *)operator new(4 * sizeof(PauseItem));
		memcpy(this->items[0], g_pausePage0Items, 4 * sizeof(PauseItem));
		this->items[0][0].enabled = FALSE;
		this->items[0][1].enabled = FALSE;
		this->pages[this->page].selection = 3;
		break;
	case 1:
		this->pages[0].count = 4;
		this->items[0] = (PauseItem *)operator new(4 * sizeof(PauseItem));
		memcpy(this->items[0], g_pausePage0Items, 4 * sizeof(PauseItem));
		// port: nothing is saved in the online world (Input/PauseScreenInput.cpp), so Save is dark there
		if (HostNetState() == 3) this->items[0][1].enabled = FALSE;
		this->pages[this->page].selection = 3;
		break;
	case 2:
		this->pages[0].count = 2;
		this->items[0] = (PauseItem *)operator new(2 * sizeof(PauseItem));
		memcpy(this->items[0], g_pausePage0LastItems, 2 * sizeof(PauseItem));
		switch (this->pauseOptions->showPauseIntro) {
		case 2:
		case 8:
			this->items[0][1].enabled = FALSE;
			break;
		}
		this->pages[this->page].selection = 0;
		break;
	}
}

// Address: 0x000778D0
// Status: matching
// Items of page 3 (23), from the records at 0x0021C270: entries 11 and 14-22
// stay disabled; the others are enabled by their flag, and the value
// collects six more flags as bits 25-31. Disables item 2 of page 0 when none
// is enabled.
void CPauseScreen::FillStageItems() {
	BOOL any = FALSE;
	int i;
	this->items[3] = (PauseItem *)operator new(23 * sizeof(PauseItem));
	memset(this->items[3], 0, 23 * sizeof(PauseItem));
	for (i = 0; i < 23; i++) {
		this->items[3][i].id = i;
		if (i == 11 || (i > 13 && i <= 22)) {
			this->items[3][i].enabled = FALSE;
		} else if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[i].enableFlag)) {
			this->items[3][i].enabled = TRUE;
			any = TRUE;
			this->items[3][i].value = 0;
			if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[i].bit25Flag)) {
				this->items[3][i].value |= 0x2000000;
			}
			if (g_specialFlagRecords[i].bit31Flag != -1 && g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[i].bit31Flag)) {
				this->items[3][i].value |= 0x80000000;
				if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[i].bit30Flag)) {
					this->items[3][i].value |= 0x40000000;
				}
				if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[i].bit30Flag + 1)) {
					this->items[3][i].value |= 0x20000000;
				}
				if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[i].bit30Flag + 2)) {
					this->items[3][i].value |= 0x10000000;
				}
				if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[i].bit30Flag + 3)) {
					this->items[3][i].value |= 0x8000000;
				}
				if (g_SaveData.CheckFlagConditionUnpacked(eFLAGLIST_SPECIAL, g_specialFlagRecords[i].bit30Flag + 4)) {
					this->items[3][i].value |= 0x4000000;
				}
			}
		}
	}
	if (!any) {
		this->items[0][2].enabled = FALSE;
	}
}

// Address: 0x00077AE0
// Status: matching
// Items of page 1 (the 24 characters): unlocked characters are enabled,
// except player 1's own character, which is marked in its value instead.
// Disables item 0 of page 0 when none is enabled.
void CPauseScreen::FillCharacterItems() {
	BOOL any = FALSE;
	int i;
	this->items[1] = (PauseItem *)operator new(sizeof(g_menuItemTemplate));
	memcpy(this->items[1], g_menuItemTemplate, sizeof(g_menuItemTemplate));
	for (i = 0; i < 24; i++) {
		if (g_SaveData.IsCharacterUnlocked(someCharIdArray[this->items[1][i].id])) {
			if (this->items[1][i].id != this->player1Char) {
				this->items[1][i].enabled = TRUE;
				any = TRUE;
			} else {
				this->items[1][i].value = TRUE;
			}
		}
	}
	if (!any) {
		this->items[0][0].enabled = any;
	}
}

// Address: 0x00077B70
// Status: matching
int CPauseScreen::GetPageSelection(int page) {
	return this->pages[page].selection;
}

// Address: 0x00077B90
// Status: matching
// kind 0: enabled flag of the page 0 item with the id key; kind 1: enabled
// flag of character item key.
BOOL CPauseScreen::IsItemEnabled(int kind, int key) {
	int i;
	switch (kind) {
	case 0:
		for (i = 0; i < this->pages[0].count; i++) {
			if (this->items[0][i].id == key) {
				return this->items[0][i].enabled;
			}
		}
		break;
	case 1:
		return this->items[1][key].enabled;
	}
	return FALSE;
}

// Address: 0x00077BF0
// Status: matching
int CPauseScreen::GetItemId(int page, int item) {
	return this->items[page][item].id;
}

// Address: 0x00077C10
// Status: matching
DWORD CPauseScreen::GetItemValue(int page, int item) {
	return this->items[page][item].value;
}

// Address: 0x00077C30
// Status: matching
// Creates (create TRUE) or deletes child 1 (kind 0) or child 2 (kind 1),
// children of the mission object.
void CPauseScreen::SetToggleChild(int kind, BOOL create) {
	CActBase * child;
	if (create) {
		switch (kind) {
		case 0:
			if (this->children[1] == 0) {
				this->children[1] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOVERLAYCHILD_MIN, eACTID_MISSIONOVERLAYCHILD_MAX);
				new CPauseMap(g_lpActMan->GetAction(eACTID_MISSION), this->children[1], (eACTFLAG)0x10003);
			}
			break;
		case 1:
			if (this->children[2] == 0) {
				this->children[2] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOVERLAYCHILD_MIN, eACTID_MISSIONOVERLAYCHILD_MAX);
				new CPinPanel(g_lpActMan->GetAction(eACTID_MISSION), this->children[2], (eACTFLAG)0x10003);
			}
			break;
		}
	} else {
		switch (kind) {
		case 0:
			if (this->children[1] != 0) {
				if (g_lpActMan->GetAction(this->children[1]) != NULL) {
					child = g_lpActMan->GetAction(this->children[1]);
					if (child != NULL) {
						child->SetDelete(child);
						child->SetDeleteChild(child->m_lpChild);
					}
				}
				this->children[1] = (eACTID)0;
			}
			break;
		case 1:
			if (this->children[2] != 0) {
				if (g_lpActMan->GetAction(this->children[2]) != NULL) {
					child = g_lpActMan->GetAction(this->children[2]);
					if (child != NULL) {
						child->SetDelete(child);
						child->SetDeleteChild(child->m_lpChild);
					}
				}
				this->children[2] = (eACTID)0;
			}
			break;
		}
	}
}

// Address: 0x00077E40
// Status: matching
// Replaces (create TRUE) or deletes child 4.
void CPauseScreen::SetStageChild(int page, DWORD stageFlags, BOOL create) {
	CActBase * child;
	if (create) {
		if (this->children[4] != 0) {
			if (g_lpActMan->GetAction(this->children[4]) != NULL) {
				child = g_lpActMan->GetAction(this->children[4]);
				if (child != NULL) {
					child->SetDelete(child);
					child->SetDeleteChild(child->m_lpChild);
				}
			}
		}
		this->children[4] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOVERLAYCHILD_MIN, eACTID_MISSIONOVERLAYCHILD_MAX);
		new CPausePage(this, this->children[4], (eACTFLAG)0x10003, page, stageFlags);
	} else {
		if (g_lpActMan->GetAction(this->children[4]) != NULL) {
			child = g_lpActMan->GetAction(this->children[4]);
			if (child != NULL) {
				child->SetDelete(child);
				child->SetDeleteChild(child->m_lpChild);
			}
		}
		this->children[4] = (eACTID)0;
	}
}

// Address: 0x00077F70
// Status: matching
// Sets or clears one bit of global 0x1B3: kind 0 bit 31, 1 bit 0, 2 bit 30,
// 3 bit 29.
void SetMenuFlag(int kind, BOOL set) {
	DWORD flags = g_lpActMan->GetGlobal((eGLOBAL)0x1B3);
	switch (kind) {
	case 0:
		if (set) {
			flags |= 0x80000000;
		} else {
			flags &= ~0x80000000;
		}
		break;
	case 1:
		if (set) {
			flags |= 1;
		} else {
			flags &= ~1;
		}
		break;
	case 2:
		if (set) {
			flags |= 0x40000000;
		} else {
			flags &= ~0x40000000;
		}
		break;
	case 3:
		if (set) {
			flags |= 0x20000000;
		} else {
			flags &= ~0x20000000;
		}
		break;
	}
	g_lpActMan->SetGlobal((eGLOBAL)0x1B3, flags);
}

// Address: 0x00078080
// Status: matching
void CreateUncoveredPause(CActBase * lpParent) {
	new CUncoveredPauseMenu(lpParent, eACTID_PAUSESCREEN, (eACTFLAG)0x10003, 1);
	g_lpActMan->setUncoveredPauseNextFrame(TRUE);
}

// Address: 0x000780F0
// Status: matching
CPauseScreen::~CPauseScreen() {
	int i;
	if (this->mode == 1) {
		g_lpActMan->SetGlobal((eGLOBAL)0x1B3, g_lpActMan->GetGlobal((eGLOBAL)0x1B3) & ~1);
	}
	g_lpActMan->setCoveredPauseNextFrame(FALSE);
	g_lpActMan->SetGlobal((eGLOBAL)0x1A1, 1);
	g_lpActMan->SetFallbackBgColor(0x72B1, FALSE);
	PauseAllSounds(0);
	PauseThirdADXTrack(0);
	if (this->mapObjects != NULL) {
		operator delete(this->mapObjects);
		this->mapObjects = NULL;
	}
	if (this->pages != NULL) {
		operator delete(this->pages);
		this->pages = NULL;
	}
	for (i = 0; i < 7; i++) {
		if (this->items[i] != NULL) {
			operator delete(this->items[i]);
			this->items[i] = NULL;
		}
	}
}

// Address: 0x000789F0
// Status: matching
void CPauseScreen::Exec0CoveredPause() {
	switch (this->state) {
	case 0:
		this->state = 1;
	case 1:
		this->state = 3;
	case 3:
		switch (this->page) {
		case 2:
			if (g_lpActMan->GetAction(eACTID_SAVEMENU) == NULL) {
				this->page = 0;
				this->SetPageChildren(0, TRUE);
			}
			break;
		default:
			if (!g_inputs[g_activeController_MAYBE].connected) {
				showReconnectNAndStartMessage1(g_activeController_MAYBE);
				this->state = 5;
				return;
			}
			this->ReadInput();
			return;
		}
		break;
	case 5:
		if (IsMessageBoxAbsent()) {
			this->state = 3;
		}
		break;
	case 6:
		if (this->closed) {
			if (!this->choice) {
				g_lpActMan->SetGlobal(eGLOBAL_EXITMISSION_MAYBE, 1);
				this->state = 7;
			} else {
				this->page = 0;
				this->state = 3;
			}
		}
		break;
	case 8:   // port: "Return to Title?" was asked (ReadInput); yes sets the global CMission::RunTransition leaves by
		if (this->closed) {
			if (!this->choice) {
				g_lpActMan->SetGlobal((eGLOBAL)0x19D, 1);
				this->state = 7;
			} else {
				this->state = 3;
			}
		}
		break;
	case 7:
		if (getSomeUnknownAllocated_0x6Field()) {
			SetFadeEndColour(0, 1/12.f);
			this->flags |= 0x40000000;
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
		break;
	}
}

// Address: 0x00078210
// Status: matching
// Creates or deletes the children of a page: kind 0 the toggle child
// (SetToggleChild), child 0 (by mode) and child 3; kind 1 child 5.
void CPauseScreen::SetPageChildren(int kind, BOOL create) {
	CActBase * child;
	switch (kind) {
	case 0:
		if (create) {
			this->SetToggleChild(this->toggle, TRUE);
			if (this->children[0] == 0) {
				this->children[0] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOVERLAYCHILD_MIN, eACTID_MISSIONOVERLAYCHILD_MAX);
				if (this->mode != 2) {
					new CSoulCounters(this, this->children[0], (eACTFLAG)0x100);
				} else {
					new CStageCounters(this, this->children[0], (eACTFLAG)0x100);
				}
			}
			if (this->children[3] == 0 && this->pauseOptions != NULL && this->pauseOptions->pauseMarquee != NULL) {
				this->children[3] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOVERLAYCHILD_MIN, eACTID_MISSIONOVERLAYCHILD_MAX);
				new CScrollingText(this, this->children[3], (eACTFLAG)0x100, 5.0f, 50.0f, 2.0f, this->pauseOptions->pauseMarquee);
			}
		} else {
			this->SetToggleChild(this->toggle, FALSE);
			if (this->children[0] != 0) {
				if (g_lpActMan->GetAction(this->children[0]) != NULL) {
					child = g_lpActMan->GetAction(this->children[0]);
					if (child != NULL) {
						child->SetDelete(child);
						child->SetDeleteChild(child->m_lpChild);
					}
				}
				this->children[0] = (eACTID)0;
			}
			if (this->children[3] != 0) {
				if (g_lpActMan->GetAction(this->children[3]) != NULL) {
					child = g_lpActMan->GetAction(this->children[3]);
					if (child != NULL) {
						child->SetDelete(child);
						child->SetDeleteChild(child->m_lpChild);
					}
				}
				this->children[3] = (eACTID)0;
			}
		}
		break;
	case 1:
		if (create) {
			if (this->children[5] == 0) {
				this->children[5] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOVERLAYCHILD_MIN, eACTID_MISSIONOVERLAYCHILD_MAX);
				new CCharacterPortraits(this, this->children[5], (eACTFLAG)0x100);
			}
		} else {
			if (this->children[5] != 0) {
				if (g_lpActMan->GetAction(this->children[5]) != NULL) {
					child = g_lpActMan->GetAction(this->children[5]);
					if (child != NULL) {
						child->SetDelete(child);
						child->SetDeleteChild(child->m_lpChild);
					}
				}
				this->children[5] = (eACTID)0;
			}
		}
		break;
	}
}

// Address: 0x000789D0
// Status: matching
// CPauseScreen::`scalar_deleting_destructor', generated here with the
// vtable by the constructor.

// Address: 0x0020D140
RoboyMenuPage g_pauseMenuPages[6] = {
	{ 0, 4, 0, -1 },
	{ 1, 0x18, 0, -1 },
	{ 2, 0, 0, -1 },
	{ 3, 0x17, 0, -1 },
	{ 4, 0, 0, -1 },
	{ 5, 0, 0, -1 }
};

// Address: 0x0020D1A0
PauseItem g_pausePage0Items[5] = {
	{ 0, 1, 1, 0, { 0, 0, 0, 0 } },
	{ 1, 2, 1, 0, { 0, 0, 0, 0 } },
	{ 2, 3, 1, 0, { 0, 0, 0, 0 } },
	{ 3, 4, 1, 0, { 0, 0, 0, 0 } },
	{ 4, 5, 1, 0, { 0, 0, 0, 0 } }
};

extern ePLAYERCHARID someCharIdArray[24];

extern PauseItem g_menuItemTemplate[24];
