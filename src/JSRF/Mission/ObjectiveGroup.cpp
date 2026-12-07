/* JSRF Decompilation: JSRF/Mission/ObjectiveGroup.cpp
CObjectiveTarget, CMemberDrawer, 0x000E7CA0-0x000E7EB0.
*/

#include "CObjectiveTarget.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x000E7CA0
// Status: matching
// Slot 2: once the sphere has touched something, plays the sound and counts the objective.
void CObjectiveTarget::Exec1Default() {
	if (!g_frame) {
		return;
	}
	if (this->state == 1) {
		if (this->body.results != NULL) {
			this->state = 2;
			this->owner->RunCallback(0x11, &this->position);
		}
		AddManagerPoint(this->owner->kind, &this->position);
	}
}

// Address: 0x000E7CF0
// Status: matching
// The member's idle state: plays its animation in a loop and, while it is not hidden, keeps it colliding.
void CObjectiveTarget::LoopIdle() {
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, 0);
	if ((float)this->animation->frames - 1.0f < this->frame) {
		this->frame = 0.0f;
	}
	// the sphere is touched, and the touch read, once a frame
	if (!g_frame) {
		return;
	}
	if (this->flags & 0x100) {
		this->body.results = NULL;
	} else {
		g_collisionManager.addColliderSphereQuery(&this->body);
	}
}

// Address: 0x000E7D70
// Status: matching
// The vtable of the machine has the scalar deleting destructor in slot 4, folded into 0x000CD890.
// Makes the machine of the group and a member for each record whose
// objective is not done, and hands the owner the sound callback.
void __cdecl MakeObjectiveGroup(CFlock * owner, ObjectiveGroupRecord * record) {
	ObjectiveMember * entry = record->records;
	CPathNode * prev = NULL;
	DWORD objective = entry->flags / 10;
	for (UINT i = 0; i < record->count; i++, entry++, objective++) {
		if (!g_SaveData.GetMiscObjective(objective)) {
			CObjectiveTarget * member = new CObjectiveTarget(owner, (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOBJECT_MIN, eACTID_MISSIONOBJECT_MAX), (eACTFLAG)0, entry, objective);
			// The original does not test the new member for NULL before it takes the path node.
			member->AddToPath(prev, owner, i);
			prev = member;
		}
	}
	owner->callback = PlayObjectiveSound;
	owner->m_ActFlag = (eACTFLAG)(owner->m_ActFlag | 0x100);
	CMemberDrawer * machine = new CMemberDrawer;
	owner->walker = machine;
	machine->owner = owner;
	if (prev == NULL) {
		owner->flags |= 0x2020;
	}
}

// Address: 0x000E7EB0
// Symbol: ??1CMemberDrawer@@UAE@XZ
// Status: matching
// The destructor of the machine, which the compiler writes behind the
// factory that makes one. The linker folded the destructors of the classes
// derived from CMissionComponent_MAYBE into it, so it is also
// CPointWalker::~CPointWalker.

// Slot 3 of the machine: folded into the thunk 0x000AEE80 (a jump to slot 2)
inline void CMemberDrawer::DrawEvent_MAYBE(unsigned phase) {
	this->Draw(phase);
}
