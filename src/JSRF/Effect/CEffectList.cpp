/* JSRF Decompilation: JSRF/Effect/CEffectList.cpp
Object 0x000C3860-0x000C3B5F: the action CEffectList (vtable 0x001CDD60).
*/

#include "CEffectList.hpp"
#include "../Core/DrawDistance.hpp"
#include "../Core/TickRate.hpp"
#include "../Files/SaveData.hpp" // g_scratchPad

// Only as many of the people as the settings have: a share of each street's, the same ones every time
extern "C" int HostPedestrians(void);   // host/window.cpp: of every four people, how many there are
static BOOL Shown(const EffectElement * element) {
	static const int order[4] = { 0, 2, 1, 3 };
	return order[(size_t)element->record / sizeof(*element->record) % 4] < HostPedestrians();
}

// Address: 0x000C3860
// Status: matching
// Makes an element for each 20-byte record of the table (until a record that
// starts with 0xFF, or a kind above 0x30) and links them in order. Records
// with a second byte of 0x28 or more are skipped. Kinds 0x21 and 0x22 are the
// bigger class. The result of the first GetAction is not used. The pointer to
// the previous element is read before it is set for the first record
// (the original has this defect).
CEffectList::CEffectList(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, BYTE * table)
	: CActBase(lpParent, ActID, Flags) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x100);
	EffectElement * last;
	g_lpActMan->GetAction(eACTID_PLAYER_MIN);
	this->first = NULL;
	EffectPathRecord * record = (EffectPathRecord *)table;   // the records of the table MissionBin builds (WideMission.cpp)
	if (record->kind == 0xFF) {
		return;
	}
	BYTE next;
	do {
		if (record->kind >= 0x31) {
			break;
		}
		if (record->variant < 0x28) {
			EffectElement * element;
			if (record->kind == 0x21 || record->kind == 0x22) {
				element = new CScatterEffectFx_MAYBE((BYTE *)record);
			} else {
				element = new CScatterEffectPlain_MAYBE((BYTE *)record);
			}
			if (this->first != NULL) {
				last->next = element;
			} else {
				this->first = element;
			}
			last = element;
		}
		next = record[1].kind;
		record++;
	} while (next != 0xFF);
}

// Address: 0x000C3970
// Status: matching
// Frees the elements.
CEffectList::~CEffectList() {
	EffectElement * element = this->first;
	while (element != NULL) {
		EffectElement * victim = element;
		element = element->next;
		delete victim;
	}
}

// Slot 10: folded into the identical body at 0x000AECC0.
inline void CEffectList::Exec0FreezeCam() {
	this->Exec0Default();
}

// Address: 0x000C39E0
// Status: matching
// Runs the elements that are nearer than 400.
void CEffectList::Exec0Default() {
	TICK_EVERY(this);
	for (EffectElement * element = this->first; element != NULL; element = element->next) {
		if (element->cameraDistance < 400.0f * DrawScale() && Shown(element)) {
			element->Update();
		}
	}
}

// Address: 0x000C3A20
// Status: matching
// Runs the second phase of the elements that are not further than 400 and
// are active (bit 0 set, bit 1 clear).
void CEffectList::Exec1Default() {
	for (EffectElement * element = this->first; element != NULL; element = element->next) {
		if (element->cameraDistance <= 400.0f * DrawScale() && (element->flags & 2) == 0 && (element->flags & 1) != 0 && Shown(element)) {
			element->TryStart();
		}
	}
}

// Address: 0x000C3A60
// Status: matching
// Quality: stand-in (the unused pointer stands for the dead reference to an aligned global that the frame shows; which global it named is not known)
// The frame pointer is that of a function that refers to an aligned global (docs/compiler.md, "Frames with EBP"),
// here a pointer to the scratch pad, as the effects take it for their vertices, that nothing uses.
// The draw phase 7 only sets the depth. Otherwise every element is drawn,
// then the elements of kind 2 with one blend setting, then those of kind 2
// that are not further than 50 with another.
void CEffectList::DrawListDefault(unsigned phase) {
	ScratchPad * pad = &g_scratchPad;
	if (phase == 7) {
		this->m_fZ = 20.0f;
		return;
	}
	EffectElement * element;
	for (element = this->first; element != NULL; element = element->next) {
		if (!Shown(element)) continue;
		PushMatrix();
		element->Draw();
		PopMatrix();
	}
	element = this->first;
	g_pMGameGLInterface->SetBlendFunc(0x306, 0);
	for (; element != NULL; element = element->next) {
		if ((element->flags & 2) == 0 && element->visibility == 2 && Shown(element)) {
			PushMatrix();
			element->DrawShadow_MAYBE();
			PopMatrix();
		}
	}
	g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
	for (element = this->first; element != NULL; element = element->next) {
		if ((element->flags & 2) == 0 && element->visibility == 2 && element->cameraDistance <= 50.0f * DrawScale() && Shown(element)) {
			PushMatrix();
			element->DrawSecondPass_MAYBE();
			PopMatrix();
		}
	}
}

// Slots 11, 12 and 15: bodies that the linker folded into other objects.
inline void CEffectList::Exec1FreezeCam() {
	this->Exec1Default();
}

inline void CEffectList::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CEffectList::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000C3B40
// Status: matching
// CEffectList::`scalar_deleting_destructor', generated with the vtable.
