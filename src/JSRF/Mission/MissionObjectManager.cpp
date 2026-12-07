/* JSRF Decompilation: JSRF/Mission/MissionObjectManager.cpp
Object 0x000C0470-0x000C0DFD: the action CMissionObjectManager (vtable
0x001CDC18) with the free functions that sit among its methods.
*/

#include <string.h>
#include "MissionObjectManager.hpp"
#include "../Effect/CEffectList.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x000C0470
// Status: matching
void CMissionObjectManager::Exec0Default() {
	TICK_EVERY(this);
	// The players' snapshot and the sounds asked for are the 60 Hz frame's. Between frames only the animation of the
	// marker over a tag being sprayed moves (MissionPlayerState::tagFrame, half a frame a frame).
	if (!g_frame) {
		if (g_missionPlayer != NULL) {
			addModOrClamp(g_missionPlayer->tagMotion, &g_missionPlayer->tagFrame, 0.5f * g_step, 0);
		}
		return;
	}
	if (g_playerSnapshot != NULL) {
		g_playerSnapshot->CopyPlayers();
	}
	if (g_missionPlayer != NULL) {
		g_missionPlayer->UpdateFromPlayer();
		// UpdateFromPlayer moved the marker's animation by a whole frame's step: leave it this tick's share
		if (g_step != 1.0f) {
			addModOrClamp(g_missionPlayer->tagMotion, &g_missionPlayer->tagFrame, 0.5f * g_step - 0.5f, 0);
		}
	}
}

// Address: 0x000C0490
// Status: matching
void CMissionObjectManager::Exec1Default() {
	if (!g_frame) {
		return;
	}
	if (g_missionPlayer != NULL) {
		g_missionPlayer->Exec1_MAYBE();
	}
}

// Address: 0x000C04A0
// Status: matching
void CMissionObjectManager::DrawListDefault(unsigned phase) {
	if (g_playerSnapshot != NULL) {
		g_playerSnapshot->SetAngleFromDirection();
	}
	if (g_missionPlayer != NULL) {
		g_missionPlayer->SetHeading();
	}
}

// Address: 0x000C04D0
// Status: matching
// Makes the random generator-like object (g_missionGeometry) and the graph search
// (g_graphSearch); a second call reports itself with a debug string (Shift-JIS:
// the initialization is called twice, or the termination was not called).
void CMissionObjectManager::InitSingletons() {
	if (g_missionGeometry == NULL) {
		g_missionGeometry = new CMissionGeometry;
	} else {
		OutputDebugStringA("\217\211\212\372\211\273\202\252\223\361\223x\214\304\202\316\202\352\202\304\202\242\202\351\202\251\217I\227\271\217\210\227\235\202\252\214\304\202\316\202\352\202\304\202\242\202\310\202\242");
	}
	if (g_graphSearch == NULL) {
		g_graphSearch = new GraphSearch;
	} else {
		OutputDebugStringA("\217\211\212\372\211\273\202\252\223\361\223x\214\304\202\316\202\352\202\304\202\242\202\351\202\251\217I\227\271\217\210\227\235\202\252\214\304\202\316\202\352\202\304\202\242\202\310\202\242");
	}
	this->defeatedCount = 0;
	this->totalCount = 0;
}

// Address: 0x000C05A0
// Status: matching
void CMissionObjectManager::SetGraph(BoxGraph * graph) {
	if (g_graphSearch != NULL) {
		g_graphSearch->graph = graph;
	}
}

// Address: 0x000C05C0
// Status: matching
void CMissionObjectManager::ForcePlayerInRegion(eACTID ActID) {
	CFlock * object = (CFlock *)g_lpActMan->GetAction(ActID);
	if (object != NULL) {
		object->flags |= 0x800;
	}
}

// Address: 0x000C05F0
// Status: matching
BOOL CMissionObjectManager::IsTagged_MAYBE(eACTID ActID) {
	CFlock * object = (CFlock *)g_lpActMan->GetAction(ActID);
	if (object != NULL && (object->flags & 0x2000) == 0) {
		return 0;
	}
	return 1;
}

// Address: 0x000C0620
// Status: matching
BOOL CMissionObjectManager::IsDefeated(eACTID ActID) {
	CFlock * object = (CFlock *)g_lpActMan->GetAction(ActID);
	if (object != NULL && (object->flags & 0x20) == 0) {
		return 0;
	}
	return 1;
}

// Address: 0x000C0650
// Status: matching
void CMissionObjectManager::StopRoute_MAYBE(eACTID ActID) {
	CFlock * object = (CFlock *)g_lpActMan->GetAction(ActID);
	if (object != NULL) {
		object->flags |= 0x10;
	}
}

// Address: 0x000C0670
// Status: matching
void CMissionObjectManager::GetCounts(int * outDefeated, int * outTotal) {
	*outDefeated = this->defeatedCount;
	*outTotal = this->totalCount;
}

// Address: 0x000C0690
// Status: matching
void CMissionObjectManager::AddToCount(int amount) {
	this->defeatedCount += amount;
}

// Address: 0x000C06A0
// Status: matching
BOOL CMissionObjectManager::IsKnockedOver_MAYBE(eACTID ActID) {
	CFlock * object = (CFlock *)g_lpActMan->GetAction(ActID);
	if (object != NULL && (object->flags & 0x10000) != 0) {
		return 1;
	}
	return 0;
}

// Address: 0x000C06D0
// Status: matching
// Whether the action has the flag 0x10000 (TRUE when there is no such action).
BOOL CMissionObjectManager::IsKnockedOverOrGone_MAYBE(eACTID ActID) {
	CFlock * object = (CFlock *)g_lpActMan->GetAction(ActID);
	if (object != NULL) {
		if ((object->flags & 0x10000) != 0) {
			return TRUE;
		}
		return FALSE;
	}
	return TRUE;
}

// Address: 0x000C0700
// Status: matching
// Makes the singleton of the people file (g_playerSnapshot) if there is none and
// an action with an unused ID among 0x12B2-0x13B2 that holds the kinds of
// objects of the table; returns the ID.
int CMissionObjectManager::CreateEffectList(CActBase * lpParent, BYTE * table) {
	if (g_playerSnapshot == NULL) {
		g_playerSnapshot = new CPlayerSnapshot;
	}
	int ActID = g_lpActMan->GetFreeActionID(eACTID_MISSIONOBJECT_MIN, eACTID_MISSIONOBJECT_MAX);
	new CEffectList(lpParent, (eACTID)ActID, eACTFLAG_NONE, table);
	return ActID;
}

// Slots 10 and 11: folded into the identical bodies at 0x000AECC0 and
// 0x000AEE80.
void CMissionObjectManager::Exec0FreezeCam() {
	this->Exec0Default();
}

void CMissionObjectManager::Exec1FreezeCam() {
	this->Exec1Default();
}

// Address: 0x000C07B0
// Status: matching
void CMissionObjectManager::SetupRoute(CFlock * object, MissionRecord * record) {
	MissionRecordData * data = record->data;
	object->home = data->position;
	object->position = data->position;
	object->angles = data->targetAngles;
	object->homeAngles = data->targetAngles;
	UINT count = data->nodeCount;
	object->memberCount = count;
	if (count > 5) {
		object->memberCount = 5;
	} else if ((int)count <= 0) {
		object->memberCount = 0;
		object->flags |= 0x20;
	}
	RouteStep * value = object->MakeStepRing(100);
	object->route = value;
	object->routeBuffer = value;
	object->StartRoute();
}

// Address: 0x000C0880
// Status: matching
void CMissionObjectManager::SetupStill(CFlock * object, MissionRecord * record) {
	MissionRecordData * data = record->data;
	object->memberCount = 1;
	object->home = data->position;
	object->position = data->position;
	memset(&object->angles, 0, sizeof(Angles));
	memset(&object->homeAngles, 0, sizeof(Angles));
}

// Address: 0x000C08F0
// Status: matching
void CMissionObjectManager::SetupRouteLift_MAYBE(CFlock * object, MissionRecord * record) {
	MissionRecordData * data = record->data;
	object->home = data->position;
	object->position = data->position;
	memset(&object->angles, 0, sizeof(Angles));
	memset(&object->homeAngles, 0, sizeof(Angles));
	int value = data->targetAngles.x;
	object->homeAngles.y = value;
	object->angles.y = value;
	object->memberCount = 1;
	RouteStep * handle = object->MakeStepRing(100);
	object->route = handle;
	object->routeBuffer = handle;
	object->StartRoute();
}

// Address: 0x000C0980
// Status: matching
void CMissionObjectManager::SetupFacing(CFlock * object, MissionRecord * record) {
	MissionRecordData * data = record->data;
	object->memberCount = 1;
	object->home = data->position;
	object->position = data->position;
	D3DVECTOR direction;
	vDiff(&direction, &data->target, &data->position);
	Angles * angles = &object->angles;
	memset(angles, 0, sizeof(Angles));
	g_missionGeometry->TurnTowards(&angles->x, &direction, 0x8000);
	angles->x = 0;
	object->homeAngles = object->angles;
}

// Address: 0x000C0A20
// Status: matching
void CMissionObjectManager::SetCountFromRecord(CFlock * object, MissionRecord * record) {
	object->memberCount = record->count;
	if (object->memberCount <= 0) {
		object->memberCount = 0;
		object->flags |= 0x2020;
	}
}

// Address: 0x000C0AC0
// Status: matching
// Frees the singletons.
void CMissionObjectManager::FreeSingletons() {
	if (g_playerSnapshot != NULL) {
		delete g_playerSnapshot;
		g_playerSnapshot = NULL;
	}
	if (g_missionPlayer != NULL) {
		delete g_missionPlayer;
		g_missionPlayer = NULL;
	}
	if (g_graphSearch != NULL) {
		delete g_graphSearch;
		g_graphSearch = NULL;
	}
	if (g_missionGeometry != NULL) {
		delete g_missionGeometry;
		g_missionGeometry = NULL;
	}
}

// Address: 0x000C0B30
// Status: matching
// Makes a mission object from a record (kinds 1 to 0x1B select how its
// fields are set) and appends it to the list of its kind; the function of the
// kind in g_missionSpawnFuncs finishes it. Returns the action ID, or -1 without a
// function for the kind or without data.
int CMissionObjectManager::SpawnMissionObject(CActBase * lpParent, MissionRecord * record, BOOL flagged_MAYBE) {
	if (g_missionSpawnFuncs[record->kind] == NULL) {
		return -1;
	}
	if (record->data == NULL) {
		return -1;
	}
	int ActID = g_lpActMan->GetFreeActionID(eACTID_MISSIONOBJECT_MIN, eACTID_MISSIONOBJECT_MAX);
	CFlock * object = new CFlock(lpParent, (eACTID)ActID, eACTFLAG_NONE);
	if (g_missionPlayer == NULL) {
		g_missionPlayer = new MissionPlayerState;
	}
	object->chainPrev = 0;
	object->chainNext = 0;
	object->flags = 0x101;
	object->kind = record->kind;
	object->regionKind = record->testIndex;
	object->region = record->region;
	object->targetNode = -1;
	if (flagged_MAYBE != 0) {
		object->flags = 0x4101;
	}
	switch (record->kind) {
	case 2:
	case 6:
	case 7:
	case 8:
	case 9:
	case 0xb:
		this->SetupStill(object, record);
		break;
	case 1:
		this->SetupRouteLift_MAYBE(object, record);
		break;
	case 10:
	case 0xc:
		this->SetupFacing(object, record);
		break;
	case 0xd:
	case 0xf:
	case 0x10:
	case 0x12:
	case 0x13:
	case 0x16:
	case 0x18:
	case 0x19:
	case 0x1b:
		this->SetCountFromRecord(object, record);
		break;
	case 0x11:
	case 0x14:
	case 0x15:
	case 0x17:
	case 0x1a:
		this->SetEmpty(object, record);
		break;
	default:
		this->SetupRoute(object, record);
		break;
	}
	this->totalCount += object->memberCount;
	if (object->kind < 0x18) {
		MissionObjectNode * head = g_missionPlayer->lists[object->kind];
		if (head == NULL) {
			MissionObjectNode * node = new MissionObjectNode;
			g_missionPlayer->lists[object->kind] = node;
			node->object = object;
			node->next = head;
		} else {
			while (head->next != NULL) {
				head = head->next;
			}
			MissionObjectNode * node = new MissionObjectNode;
			head->next = node;
			node->object = object;
			node->next = NULL;
		}
	} else {
		g_missionPlayer->lists[object->kind] = NULL;
	}
	if (g_missionSpawnFuncs[object->kind] != NULL) {
		g_missionSpawnFuncs[object->kind](object, record);
	}
	return ActID;
}

// Address: 0x000C0A60
// Status: matching
void CMissionObjectManager::SetEmpty(CFlock * object, MissionRecord * record) {
	object->memberCount = 0;
	object->flags |= 0x2020;
}

// Address: 0x000C0A90
// Status: matching
CMissionObjectManager::CMissionObjectManager(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag)
	: CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 4);
	this->spare_MAYBE = 0;
}

// Address: 0x000C0D90
// Status: matching
CMissionObjectManager::~CMissionObjectManager() {
	this->FreeSingletons();
}

// Slots 12 and 15: folded into the identical body at 0x000B3DE0.
inline void CMissionObjectManager::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CMissionObjectManager::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000C0DE0
// Status: matching
// CMissionObjectManager::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00257CE0
GraphSearch * g_graphSearch = 0;

// Address: 0x00257CE4
MissionPlayerState * g_missionPlayer = 0;

// Address: 0x00257CE8
CMissionGeometry * g_missionGeometry = 0;

// Address: 0x00257CEC
CPlayerSnapshot * g_playerSnapshot = 0;
