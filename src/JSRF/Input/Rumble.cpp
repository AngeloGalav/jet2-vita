/* JSRF PC port: JSRF/Input/Rumble.cpp (Jet2's file; a rumble pattern advances by the tick, CRumble::Advance)
CRumble, CSaveMenu, GraphicsSettings, CMusashi and others, 0x00067030-0x0006A190.
*/

#include <string.h>
#include "../Mission/RacePathManager.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../Core/TickRate.hpp"

extern UINT g_objectCount;

// The vertex shader contexts of CMusashi used by the model drawing code

// Address: 0x00067030
// Status: matching
void CRumble::Start(UINT controller, int pattern, RumblePattern * custom) {
	if (g_SaveData.GetRumbleEnabled()) {
		if (controller == 4) {
			controller = g_activeController_MAYBE;
		}
		if (pattern != 3) {
			this->pattern[controller] = g_rumblePatterns[pattern];
			this->time[controller] = 0;
		} else {
			this->pattern[controller] = custom;
			this->time[controller] = 0;
		}
	}
}

// Address: 0x00067090
// Status: matching
// Motor speeds at the current time, interpolated between keys: left in the
// high word, right in the low word.
UINT CRumble::GetSpeeds(int controller) {
	RumblePattern * pattern = this->pattern[controller];
	USHORT left = 0;
	USHORT right = 0;
	RumbleKey * key = pattern->left;
	if (key != NULL) {
		while ((float)key[1].time < this->time[controller]) {
			key++;
		}
		float f = (this->time[controller] - key[0].time) / (int)(key[1].time - key[0].time);
		left = (int)((1.0f - f) * key[0].value + key[1].value * f);
	}
	key = pattern->right;
	if (key != NULL) {
		while ((float)key[1].time < this->time[controller]) {
			key++;
		}
		float f = (this->time[controller] - key[0].time) / (int)(key[1].time - key[0].time);
		right = (int)((1.0f - f) * key[0].value + key[1].value * f);
	}
	return ((UINT)left << 16) | right;
}

// Address: 0x000671D0
// Status: matching
void CRumble::Advance(int controllerIndex) {
	// the pad is read every tick: a pattern's time is in 60 Hz frames
	this->time[controllerIndex] += g_tickStep;
	if (this->time[controllerIndex] >= this->pattern[controllerIndex]->length - 1.0f) {
		this->pattern[controllerIndex] = NULL;
		this->time[controllerIndex] = 0;
	}
}

// Address: 0x00067220
// Status: matching
void CRumble::Update(int controllerIndex, DWORD deviceIndex, IInputDevice * device) {
	if (this->pattern[controllerIndex] != NULL) {
		UINT speeds = GetSpeeds(controllerIndex);
		if (speeds != this->last[controllerIndex]) {
			RumbleRequest request;
			memset(&request, 0, sizeof(request));
			request.size = 0x18;
			request.headerSize = 0x10;
			request.object = deviceIndex;
			request.how = 0;
			request.left = speeds >> 16;
			request.right = speeds & 0xFFFF;
			device->WriteProperty(&g_rumbleProperty, &request);
			this->last[controllerIndex] = speeds;
		}
		Advance(controllerIndex);
	} else if (this->last[controllerIndex] != 0) {
		RumbleRequest request;
		memset(&request, 0, sizeof(request));
		request.size = 0x18;
		request.headerSize = 0x10;
		request.object = deviceIndex;
		request.how = 0;
		request.left = 0;
		request.right = 0;
		device->WriteProperty(&g_rumbleProperty, &request);
		this->last[controllerIndex] = 0;
	}
}

// Address: 0x00067310
// Status: matching
// Listed as CSaveMenu::DrawTreeDefault; it is slot 3 (DrawListDefault).
void CSaveMenu::DrawListDefault(unsigned) {
	D3DRECT viewport = { 0, 0, 640, 480 };
	g_pMGameGLInterface->SetDepthBias(0);
	g_pMGameGLInterface->setViewport(&viewport);
	g_pMGameGLInterface->SetProjection(0x222, 0.5f, 4000.0f);
	g_lpActMan->DrawChildren();
}

// Address: 0x00067380
// Status: matching
int CSaveMenu::GetMenuCursor(int menu) {
	return this->menus[menu].cursor;
}

// Address: 0x000673A0
// Status: matching
BOOL CSaveMenu::IsItemEnabled(int menu, int item) {
	if (this->lists[menu] != NULL) {
		return this->lists[menu][item].enabled;
	}
	return FALSE;
}

// Address: 0x000673D0
// Status: matching
// Creates (create) or deletes the child action that shows menu `which`.
void CSaveMenu::ShowMenu(int which, BOOL create) {
	CActBase * child;
	switch (which) {
	case 0:
		if (create) {
			if (this->children[0] == 0) {
				this->children[0] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new CSaveFileMenu(this, this->children[0], (eACTFLAG)0x100, this->mode);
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
	case 1:
		if (create) {
			if (this->children[1] == 0) {
				this->children[1] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				if (this->menus[0].cursor == 0) {
					new CSaveSlots(this, this->children[1], (eACTFLAG)0x100, this->mode, 0);
				} else {
					new CSaveSlots(this, this->children[1], (eACTFLAG)0x100, this->mode, 1);
				}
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
	case 2:
		if (create) {
			if (this->children[2] == 0) {
				this->children[2] = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MENUCHILD_MAYBE_MIN, eACTID_MENUCHILD_MAYBE_MAX);
				new CSaveConfirmMenu(this, this->children[2], (eACTFLAG)0x100);
			}
		} else {
			child = g_lpActMan->GetAction(this->children[2]);
			if (child != NULL) {
				child->SetDelete(child);
				child->SetDeleteChild(child->m_lpChild);
			}
			this->children[2] = (eACTID)0;
		}
		break;
	}
}

// Address: 0x000676A0
// Status: matching
void CSaveMenu::InitMenus() {
	memset(this->menus, 0, 3 * sizeof(SaveMenuList));
	this->menus[0].id = 0;
	this->menus[0].count = 9;
	this->menus[0].parentMenu_MAYBE = -1;
	this->menus[1].id = 1;
	this->menus[1].count = 3;
	this->menus[1].parentMenu_MAYBE = 0;
	this->menus[2].id = 2;
	this->menus[2].count = 2;
	this->menus[2].parentMenu_MAYBE = 1;
}

// Address: 0x00067730
// Status: matching
// Fills the slot menu (menu 1): source 0 from the save file (only used slots
// are enabled when loading), 1 all slots empty and enabled.
void CSaveMenu::FillSlotMenu(int source) {
	if (this->lists[1] != NULL) {
		memset(this->lists[1], 0, this->menus[1].count * sizeof(SaveMenuItem));
		switch (source) {
		case 0: {
			SaveFile * data = this->m_lpvSaveData;
			if (data != NULL) {
				for (int i = 0; i < this->menus[1].count; i++) {
					this->lists[1][i].index = i;
					this->lists[1][i].next = 2;
					if (this->mode == 0) {
						this->lists[1][i].enabled = TRUE;
					} else if (data->slots[i].used == TRUE) {
						this->lists[1][i].enabled = TRUE;
					}
					this->lists[1][i].slotUsed_MAYBE = data->slots[i].used;
				}
			}
			break;
		}
		case 1:
			for (int i = 0; i < this->menus[1].count; i++) {
				this->lists[1][i].index = i;
				this->lists[1][i].next = 2;
				this->lists[1][i].enabled = TRUE;
				this->lists[1][i].slotUsed_MAYBE = 0;
			}
			break;
		}
	}
}

// Address: 0x001FB8FC
RumbleKey g_rumbleLongLeftKeys[3] = {
	{ 0, 0xffff },
	{ 0x14, 0xffff },
	{ 0x3b, 0 }
};

// Address: 0x001FB908
RumbleKey g_rumbleLongRightKeys[3] = {
	{ 0, 0xffff },
	{ 0x1e, 0xffff },
	{ 0x3b, 0 }
};

// Address: 0x001FB914
RumblePattern g_rumbleLongPattern[1] = {
	{ 0x3c, g_rumbleLongLeftKeys, g_rumbleLongRightKeys }
};

// Address: 0x001FB920
RumbleKey g_rumbleShortLeftKeys[2] = {
	{ 0, 0xffff },
	{ 0x1e, 0xffff }
};

// Address: 0x001FB928
RumbleKey g_rumbleShortRightKeys[2] = {
	{ 0, 0xffff },
	{ 0x1e, 0xffff }
};

// Address: 0x001FB930
RumblePattern g_rumbleShortPattern[1] = {
	{ 0x1e, g_rumbleShortLeftKeys, g_rumbleShortRightKeys }
};

extern RumbleKey g_rumbleLongLeftKeys[3];
extern RumbleKey g_rumbleLongRightKeys[3];
extern RumbleKey g_rumbleShortLeftKeys[2];
extern RumbleKey g_rumbleShortRightKeys[2];
extern RumblePattern g_rumbleLongPattern[1];
extern RumblePattern g_rumbleShortPattern[1];
// Address: 0x001FB93C
RumblePattern * g_rumblePatterns[3] = {
	g_rumbleLongPattern,
	g_rumbleShortPattern,
	0
};

// Address: 0x00251F2C
CRumble g_rumble;
