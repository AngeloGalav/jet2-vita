/* JSRF Decompilation: JSRF/Input/PauseScreenInput.cpp
CPauseScreen, 0x00078B50-0x00079740.
*/

#include "../Menu/PauseScreen.hpp"
#include "../Files/Language.hpp"
#include "PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"

// port: the settings on the pause screen (Menu/PauseSettings.cpp)
BOOL PauseSettingsInput();
void PauseSettingsShow();
// port: Return to Title (Menu/PauseSettings.cpp); the words are CUncoveredPauseMenu.cpp's
#include <stdio.h>
extern "C" int HostNetState(void);   // host/online.cpp
BOOL NetCharacterTake(int character);   // Hud/GangWar.cpp
BOOL PauseTitleOffered();
extern char ** g_uncoveredMenuTexts[5];
extern void HostGameEvent(const char * format, ...);   // host/log.cpp


// Address: 0x00078B50
// Status: matching
// Creates the 0x1167 action from the bits of global 0x1B3 (none while global
// 0x1B4 is set): CPauseScreen in mode 1 or 0 (bit 31, by bit 0) or
// mode 2 (bit 30), or CUncoveredPauseMenu (bit 29). Returns TRUE when it
// created one.
BOOL SpawnMenuFromFlags(CActBase * lpParent, DWORD missionId) {
	DWORD flags;
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1B4) != 0) {
		return FALSE;
	}
	flags = g_lpActMan->GetGlobal((eGLOBAL)0x1B3);
	if (flags & 0x80000000) {
		if (flags & 1) {
			new CPauseScreen(lpParent, eACTID_PAUSESCREEN, (eACTFLAG)0x10003, 1, missionId);
		} else {
			new CPauseScreen(lpParent, eACTID_PAUSESCREEN, (eACTFLAG)0x10003, 0, missionId);
		}
		g_lpActMan->setCoveredPauseNextFrame(TRUE);
		return TRUE;
	} else if (flags & 0x40000000) {
		new CPauseScreen(lpParent, eACTID_PAUSESCREEN, (eACTFLAG)0x10003, 2, missionId);
		g_lpActMan->setCoveredPauseNextFrame(TRUE);
		return TRUE;
	} else if (flags & 0x20000000) {
		new CUncoveredPauseMenu(lpParent, eACTID_PAUSESCREEN, (eACTFLAG)0x10003, 0);
		g_lpActMan->setUncoveredPauseNextFrame(TRUE);
		return TRUE;
	}
	return FALSE;
}

// Address: 0x00078CC0
// Status: matching
// The cases are in the order 6, 1, 0, and case 0 reads the selection into a
// local before it indexes the items: with case 0 first, or the selection
// inline, the temporaries from the inner switch on use other registers than
// the original (eax/ecx/edx rotated).
// Select (A or start).
void CPauseScreen::SelectItem() {
	SXboxSaveInfoHeader headers[9];
	int i;
	HostGameEvent("pause menu (mode %d): select on page %d, item %d", this->mode, this->page, this->pages[this->page].selection);   // port: the flight recorder
	switch (this->page) {
	case 6:
		this->page = 0;
		playSound(eSFXFILE_SYS, 0, NULL);
		break;
	case 1:
		// port: online, a character that is not the player's is bought by this press, if they can pay, and taken by
		// the next, as in the garage's character select (Hud/GangWar.cpp; Menu/CharacterPortraits.cpp shows it dark,
		// and what it costs)
		if (!NetCharacterTake(someCharIdArray[this->items[1][this->pages[1].selection].id])) break;
		g_lpActMan->SetGlobal((eGLOBAL)0x1AE, 1);
		g_lpActMan->SetGlobal(eGLOBAL_SOMECHARID, someCharIdArray[this->items[1][this->pages[1].selection].id]);
		this->flags |= 0x40000000;
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		playSound(eSFXFILE_SYS, 2, NULL);
		break;
	case 0:
		int selection = this->pages[0].selection;
		// port: nothing is saved in the online world, whose save data is not the player's own (Menu/NetLobby.cpp's
		// HostNetWorld): what they have there the server keeps
		if (this->items[0][selection].page == 2 && HostNetState() == 3) {
			playSound(eSFXFILE_SYS, 2, NULL);
			break;
		}
		this->page = this->items[0][selection].page;
		switch (this->page) {
		case 1:
			g_lpActMan->SetGlobal((eGLOBAL)0x1AE, 0);
			this->SetPageChildren(0, FALSE);
			for (i = 0; i < 24; i++) {
				if (this->items[1][i].enabled) {
					this->pages[1].selection = i;
					break;
				}
			}
			this->SetPageChildren(this->page, TRUE);
			break;
		case 2:
			if (g_XboxSaveManager.CheckHeadersSigned(headers)) {
				this->SetPageChildren(0, FALSE);
				CreateSaveMenu(0, headers);
			} else {
				this->state = 5;
				showInsufficientMemory(g_activeController_MAYBE);
			}
			break;
		case 3: {
			DWORD kind;
			this->SetPageChildren(0, FALSE);
			this->SetPageChildren(this->page, TRUE);
			kind = StageIndex(this->stageId);
			if (kind == 11 || (kind > 13 && kind <= 22)) {
				for (i = 0; i < 23; i++) {
					if (this->items[3][i].enabled == TRUE) {
						this->pages[3].selection = i;
						break;
					}
				}
			} else {
				for (i = 0; i < 23; i++) {
					if (this->items[3][i].id == (int)StageIndex(this->stageId)) {
						this->pages[3].selection = i;
						break;
					}
				}
			}
			this->SetStageChild(this->items[this->page][this->pages[3].selection].id, this->items[this->page][this->pages[3].selection].value, TRUE);
			playSound(eSFXFILE_SYS, 0, NULL);
			break;
		}
		case 4:
			this->flags |= 0x40000000;
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
			playSound(eSFXFILE_SYS, 2, NULL);
			break;
		case 5:
			playSound(eSFXFILE_SYS, 0, NULL);
			this->state = 6;
			this->closed = 0;
			new CChoiceBox(this, eACTID_NOTINDEXED, (eACTFLAG)0x100, (int *)&this->closed, (int *)&this->choice, 0, g_retryPrompts[g_Language.Get()], 0);
			break;
		}
		break;
	}
}

// Address: 0x00079030
// Status: matching
// Back (B or back).
void CPauseScreen::GoBack() {
	HostGameEvent("pause menu (mode %d): back from page %d", this->mode, this->page);   // port: the flight recorder
	switch (this->page) {
	case 0:
		this->SetPageChildren(0, FALSE);
		this->flags |= 0x40000000;
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	case 1:
		this->SetPageChildren(1, FALSE);
		this->page = 0;
		this->SetPageChildren(0, TRUE);
		playSound(eSFXFILE_SYS, 2, NULL);
		return;
	case 3:
		this->SetStageChild(0, 0, FALSE);
		this->page = 0;
		this->SetPageChildren(0, TRUE);
		playSound(eSFXFILE_SYS, 2, NULL);
		return;
	}
	playSound(eSFXFILE_SYS, 2, NULL);
}

// Address: 0x000790D0
// Status: matching
void CPauseScreen::PreviousToggle() {
	if (this->page == 0 && this->hasToggle && (this->mode == 0 || this->mode == 1)) {
		this->SetToggleChild(this->toggle, FALSE);
		if (--this->toggle < 0) {
			this->toggle = 1;
		}
		playSound(eSFXFILE_SYS, 8, NULL);
		this->SetToggleChild(this->toggle, TRUE);
	}
}

// Address: 0x00079140
// Status: matching
void CPauseScreen::NextToggle() {
	if (this->page == 0 && this->hasToggle && (this->mode == 0 || this->mode == 1)) {
		this->SetToggleChild(this->toggle, FALSE);
		if (++this->toggle > 1) {
			this->toggle = 0;
		}
		playSound(eSFXFILE_SYS, 8, NULL);
		this->SetToggleChild(this->toggle, TRUE);
	}
}

// Address: 0x000791C0
// Status: matching
// Grid search: from start, follow the down links (wrapping to the next
// column through the left link of the column start) to the first enabled
// item; stop when reaching stop.
int CPauseScreen::FindEnabledInGrid(int page, int start, int stop) {
	PauseItem * items = this->items[page];
	int cur;
	for (;;) {
		cur = start;
		for (;;) {
			if (items[cur].enabled) {
				return cur;
			}
			cur = items[cur].link[3];
			if (cur == stop) {
				return stop;
			}
			if (cur == start) {
				break;
			}
		}
		start = items[start].link[0];
	}
}

// Address: 0x00079210
// Status: matching
// Follows a link of the items of a page to the next enabled item.
int CPauseScreen::FindEnabledDown(int page, int start, int stop) {
	int cur = start;
	while (!this->items[page][cur].enabled) {
		cur = this->items[page][cur].link[3];
		if (cur == stop) {
			return stop;
		}
		if (cur == start) {
			return this->FindEnabledInGrid(page, this->items[page][start].link[1], stop);
		}
	}
	return cur;
}

// Address: 0x00079280
// Status: matching
// As FindEnabledDown, along another link.
int CPauseScreen::FindEnabledRight(int page, int start, int stop) {
	int cur = start;
	while (!this->items[page][cur].enabled) {
		cur = this->items[page][cur].link[1];
		if (cur == stop) {
			return stop;
		}
		if (cur == start) {
			return this->FindEnabledInGrid(page, this->items[page][start].link[2], stop);
		}
	}
	return cur;
}

// Address: 0x000792F0
// Status: matching
// As FindEnabledDown, along another link.
int CPauseScreen::FindEnabledRightDown(int page, int start, int stop) {
	int cur = start;
	while (!this->items[page][cur].enabled) {
		cur = this->items[page][cur].link[1];
		if (cur == stop) {
			return stop;
		}
		if (cur == start) {
			return this->FindEnabledInGrid(page, this->items[page][start].link[3], stop);
		}
	}
	return cur;
}

// Address: 0x00079360
// Status: matching
// Cursor up: previous enabled item on page 0, the up neighbour on page 1.
void CPauseScreen::MoveCursorUp() {
	switch (this->page) {
	case 0: {
		RoboyMenuPage * pg = this->pages;
		int sel = pg[0].selection - 1;
		if (sel < 0) {
			sel = pg[0].count - 1;
		}
		while (!this->items[0][sel].enabled) {
			if (--sel < 0) {
				sel = pg[0].count - 1;
			}
		}
		pg[0].selection = sel;
		break;
	}
	case 1: {
		PauseItem * items = this->items[1];
		RoboyMenuPage * pg = this->pages;
		int cur = pg[1].selection;
		int n = items[cur].link[2];
		PauseItem * p = &items[n];
		while (!p->enabled) {
			n = p->link[2];
			if (n == cur) {
				n = this->FindEnabledRight(1, items[cur].link[2], cur);
				break;
			}
			p = &items[n];
		}
		pg[1].selection = n;
		break;
	}
	}
	playSound(eSFXFILE_SYS, 3, NULL);
}

// Address: 0x00079440
// Status: matching
// Cursor down.
void CPauseScreen::MoveCursorDown() {
	switch (this->page) {
	case 0: {
		RoboyMenuPage * pg = this->pages;
		int sel = pg[0].selection + 1;
		if (sel >= pg[0].count) {
			sel = 0;
		}
		while (!this->items[0][sel].enabled) {
			if (++sel >= pg[0].count) {
				sel = 0;
			}
		}
		pg[0].selection = sel;
		break;
	}
	case 1: {
		PauseItem * items = this->items[1];
		RoboyMenuPage * pg = this->pages;
		int cur = pg[1].selection;
		int n = items[cur].link[3];
		PauseItem * p = &items[n];
		while (!p->enabled) {
			n = p->link[3];
			if (n == cur) {
				n = this->FindEnabledRightDown(1, items[cur].link[3], cur);
				break;
			}
			p = &items[n];
		}
		pg[1].selection = n;
		break;
	}
	}
	playSound(eSFXFILE_SYS, 3, NULL);
}

// Address: 0x00079520
// Status: matching
// Cursor left: the left neighbour on page 1; on page 3 the previous enabled
// entry, recreating child 4 for it.
void CPauseScreen::MoveCursorLeft() {
	switch (this->page) {
	case 1: {
		PauseItem * items = this->items[1];
		RoboyMenuPage * pg = this->pages;
		int cur = pg[1].selection;
		int n = items[cur].link[0];
		PauseItem * p = &items[n];
		while (!p->enabled) {
			n = p->link[0];
			if (n == cur) {
				n = this->FindEnabledInGrid(1, items[cur].link[0], cur);
				break;
			}
			p = &items[n];
		}
		pg[1].selection = n;
		break;
	}
	case 3: {
		RoboyMenuPage * pg;
		int sel;
		this->SetStageChild(0, 0, FALSE);
		pg = &this->pages[this->page];
		sel = this->pages[this->page].selection - 1;
		if (sel < 0) {
			sel = pg->count - 1;
		}
		while (!this->items[this->page][sel].enabled) {
			if (--sel < 0) {
				sel = pg->count - 1;
			}
		}
		pg->selection = sel;
		this->SetStageChild(this->items[this->page][sel].id, this->items[this->page][sel].value, TRUE);
		break;
	}
	}
	playSound(eSFXFILE_SYS, 8, NULL);
}

// Address: 0x00079630
// Status: matching
// Cursor right.
void CPauseScreen::MoveCursorRight() {
	switch (this->page) {
	case 1: {
		PauseItem * items = this->items[1];
		RoboyMenuPage * pg = this->pages;
		int cur = pg[1].selection;
		int n = items[cur].link[1];
		PauseItem * p = &items[n];
		while (!p->enabled) {
			n = p->link[1];
			if (n == cur) {
				n = this->FindEnabledDown(1, items[cur].link[1], cur);
				break;
			}
			p = &items[n];
		}
		pg[1].selection = n;
		break;
	}
	case 3: {
		RoboyMenuPage * pg;
		int sel;
		int count;
		this->SetStageChild(0, 0, FALSE);
		count = this->pages[this->page].count;
		pg = &this->pages[this->page];
		sel = pg->selection + 1;
		if (sel >= count) {
			sel = 0;
		}
		while (!this->items[this->page][sel].enabled) {
			if (++sel >= count) {
				sel = 0;
			}
		}
		pg->selection = sel;
		this->SetStageChild(this->items[this->page][sel].id, this->items[this->page][sel].value, TRUE);
		playSound(eSFXFILE_SYS, 8, NULL);
		return;
	}
	}
	playSound(eSFXFILE_SYS, 8, NULL);
}

// Address: 0x00079740
// Status: matching
// Reads the active controller, like CRoboyMenuFull::PollController; buttons
// 0x100 and 0x200 toggle the page (toggle).
void CPauseScreen::ReadInput() {
	if (PauseSettingsInput()) return;
	// port: what a test's script steps on (host/script.cpp): the page, its item under the cursor and whether it can be taken
	HostScreen("pause mode=%d page=%d map=%d item=%d enabled=%d", this->mode, this->page, this->toggle, this->pages[this->page].selection,
	           this->items[this->page] ? (int)this->items[this->page][this->pages[this->page].selection].enabled : 1);
	if (this->page == 0 && (g_activeControllerInput_MAYBE.pressedButtonMask & 0x40)) {   // Y
		PauseSettingsShow();
		return;
	}
	// port: X asks "Return to Title?" in the box Retry asks in; CPauseScreen::Exec0CoveredPause's state 8 takes the
	// answer. The words are the versus menu's entry, in the game's language.
	if (this->page == 0 && PauseTitleOffered() && (g_activeControllerInput_MAYBE.pressedButtonMask & 0x20)) {   // X
		char prompt[64];
		int language = g_Language.Get();
		sprintf(prompt, "%s%s", g_uncoveredMenuTexts[language][3], language == 0 ? "\201H" : "?");
		playSound(eSFXFILE_SYS, 0, NULL);
		this->state = 8;
		this->closed = 0;
		new CChoiceBox(this, eACTID_NOTINDEXED, (eACTFLAG)0x100, (int *)&this->closed, (int *)&this->choice, 0, prompt, 0);
		return;
	}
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
		this->MoveCursorUp();
		return;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x1000) {
		if (++this->timers[0].count > this->timers[0].delay) {
			this->MoveCursorUp();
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
			this->MoveCursorUp();
			return;
		}
		if (++this->timers[4].count > this->timers[4].delay) {
			this->MoveCursorUp();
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
		this->MoveCursorDown();
		return;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x2000) {
		if (++this->timers[1].count > this->timers[1].delay) {
			this->MoveCursorDown();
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
			this->MoveCursorDown();
			return;
		}
		if (++this->timers[5].count > this->timers[5].delay) {
			this->MoveCursorDown();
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
		this->MoveCursorLeft();
		return;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x4000) {
		if (++this->timers[3].count > this->timers[3].delay) {
			this->MoveCursorLeft();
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
			this->MoveCursorLeft();
			return;
		}
		if (++this->timers[7].count > this->timers[7].delay) {
			this->MoveCursorLeft();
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
		this->MoveCursorRight();
		return;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x8000) {
		if (++this->timers[2].count > this->timers[2].delay) {
			this->MoveCursorRight();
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
			this->MoveCursorRight();
			return;
		}
		if (++this->timers[6].count > this->timers[6].delay) {
			this->MoveCursorRight();
			this->timers[6].count = 0;
			if (--this->timers[6].delay < 10) {
				this->timers[6].delay = 10;
			}
			return;
		}
	} else {
		this->timers[6].count = -1;
		this->timers[6].delay = 15;
	}

	if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x100) {
		this->PreviousToggle();
		return;
	}
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x200) {
		this->NextToggle();
	}
}

// Address: 0x0020D240
char * g_retryPrompts[5] = {
	"\203\212\203g\203\211\203C\202\267\202\351\201H",
	"Retry?",
	"Retry?",
	"Retry?",
	"Retry?"
};
