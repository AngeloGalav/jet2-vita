/* JSRF Decompilation: JSRF/Stage/CSysTagManager.cpp
Object 0x0003E690-0x00040537: CSysTagManager, TagList and
Tag, the graffiti tags of a stage, and the functions that spawn them.
*/

#include <string.h>
#include "../Core/DrawDistance.hpp"
#include "CSysTagManager.hpp"
#include "../Core/CBatchBuffer.hpp" // BatchDrawRecord
#include "../../MUSASHI/MMatrix.hpp"
#include "CStageRegions.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// port: the graffiti of an online game (Graffiti/NetGraffiti.cpp)
int  NetGraffitiKey(UINT stageID, UINT tagIndex);
BOOL NetGraffitiPaint(int key, UINT mark, BOOL large, UINT * textureKey, UINT * part);
BOOL NetGraffitiShared();
BOOL NetGraffitiBare(int key, UINT mark);

// Address: 0x0003E690
// Status: matching
CSysTagManager::CSysTagManager() {
	this->nextTagID = 1;
	for (UINT i = 0; i < 256; i++) {
		this->byID[i] = NULL;
		this->byIDTail[i] = &this->byID[i];
	}
	this->tagRoot = NULL;
	this->tagPtr = &this->tagRoot;
	this->secondTagRoot_MAYBE = NULL;
	this->secondTagPtr_MAYBE = &this->secondTagRoot_MAYBE;
}

inline CSysTagManager::~CSysTagManager() {
}

// Address: 0x0003EE70
// Status: matching
// CSysTagManager::`scalar_deleting_destructor'. It waits for the destructor, and
// the members below wait for the search and TransformTag, so they all come
// out after the rest of the class.

// Address: 0x0003EE90
// Status: matching
// Copies a tag record of the mission file into a new CSysTagManagerChild with
// room for its marks, adds it to the lists and returns its id.
// The order of the field stores is the original's: VC7 schedules the loads of
// the parameters by it (excludeFromTagProgress is loaded first, ownerActID last),
// and it also decides the register assignment of the copy above (binData
// reloaded from its slot, cursor in ebp).
UINT CSysTagManager::registerTag_MAYBE(TagData * binData, UINT stageId, UINT tagID_MAYBE, BOOL excludeFromTagProgress, float gStamina, DWORD kind, DWORD ownerActID, DWORD team) {
	UINT size = binData->marks.count * (sizeof(TagMarkSource) + sizeof(TagMark)) + sizeof(CSysTagManagerChild);
	if (binData->pointsAndNormal.p != NULL) {
		size += sizeof(TagPointBlock) * 2;
	}
	if (binData->secondVolume.p != NULL) {
		size += sizeof(TagVolume) * 2;
	}
	if (binData->matrix.p != NULL) {
		size += sizeof(D3DMATRIX) * 2;
	}
	CSysTagManagerChild * tag = (CSysTagManagerChild *)operator new(size);
	memset(tag, 0, size);
	TagData * copy = &tag->bin;
	copy->volume = binData->volume;
	copy->position.x = binData->position.x;
	copy->position.y = binData->position.y;
	copy->position.z = binData->position.z;
	copy->type = binData->type;
	copy->marks.count = binData->marks.count;
	copy->marks.offset.p = copy + 1;
	for (UINT i = 0; i < copy->marks.count; i++) {
		((TagMarkSource *)copy->marks.offset.p)[i] = ((TagMarkSource *)binData->marks.offset.p)[i];
	}
	BYTE * cursor = (BYTE *)copy->marks.offset.p + copy->marks.count * sizeof(TagMarkSource);
	if (binData->pointsAndNormal.p != NULL) {
		copy->pointsAndNormal.p = cursor;
		memcpy(cursor, binData->pointsAndNormal.p, sizeof(TagPointBlock));
		cursor += sizeof(TagPointBlock);
	}
	if (binData->secondVolume.p != NULL) {
		copy->secondVolume.p = cursor;
		memcpy(cursor, binData->secondVolume.p, sizeof(TagVolume));
		cursor += sizeof(TagVolume);
	}
	if (binData->matrix.p != NULL) {
		copy->matrix.p = cursor;
		memcpy(cursor, binData->matrix.p, sizeof(D3DMATRIX));
		cursor += sizeof(D3DMATRIX);
	}
	tag->marks = (TagMark *)cursor;
	tag->stageID = stageId;
	tag->data = copy;
	tag->tagIndex = tagID_MAYBE;
	cursor += copy->marks.count * sizeof(TagMark);
	tag->GMarkCnt = copy->marks.count;
	tag->id = this->nextTagID << 4;
	tag->active = TRUE;
	tag->type = copy->type;
	tag->excludeFromTagProgress = excludeFromTagProgress;
	tag->stamina = gStamina * 60.0f;
	tag->kind_MAYBE = kind;
	tag->maxStamina = gStamina * 60.0f;
	tag->team = team;
	tag->ownerActID = ownerActID;
	tag->matrixEffect_MAYBE = 0;
	tag->somePlayerIndex = -1;
	tag->graffitiWarsOwner = -1;
	if (stageId == -1 || tagID_MAYBE == -1) {
		tag->frontTagState = -1;
		tag->backTagState = -1;
	} else {
		tag->frontTagState = g_SaveData.GetTagState(stageId, tagID_MAYBE, 0);
		tag->backTagState = g_SaveData.GetTagState(tag->stageID, tag->tagIndex, 1);
	}
	tag->backTagState2_MAYBE = tag->frontTagState;
	tag->rivalOwners = -1;
	tag->tagValue_MAYBE = tag->backTagState;
	for (UINT i = 0; i < tag->GMarkCnt; i++) {
		tag->marks[i].paintFade = 0.0f;
		tag->marks[i].paintState1_MAYBE = 0;
		tag->marks[i].paintState2_MAYBE = 0;
		tag->marks[i].paintState3_MAYBE = 0;
	}
	if (binData->pointsAndNormal.p != NULL) {
		tag->transformedPoints = (TagPointBlock *)cursor;
		cursor += 0x50;
	}
	if (binData->secondVolume.p != NULL) {
		tag->secondVolume = (TagVolume *)cursor;
		cursor += 0x90;
	}
	if (binData->matrix.p != NULL) {
		tag->transformedMatrix = (float *)cursor;
	}
	UINT bucket = tag->id & 0xFF;
	*this->byIDTail[bucket] = tag;
	tag->prevByID = this->byIDTail[bucket];
	this->byIDTail[bucket] = &tag->nextByID;
	tag->nextByID = NULL;
	*this->tagPtr = tag;
	tag->prevNext = this->tagPtr;
	this->tagPtr = &tag->next;
	tag->next = NULL;
	*this->secondTagPtr_MAYBE = tag;
	tag->secondTagPrevNext_MAYBE = this->secondTagPtr_MAYBE;
	this->secondTagPtr_MAYBE = &tag->secondTagNext_MAYBE;
	tag->secondTagNext_MAYBE = NULL;
	this->TransformTag(tag);
	this->nextTagID++;
	return tag->id;
}

// Address: 0x0003F280
// Status: matching
// Writes the tag's states to the save data and removes it from the lists.
void CSysTagManager::RemoveTag(UINT id) {
	CSysTagManagerChild * tag = this->FindTag(id);
	if (tag != NULL) {
		if (tag->stageID != -1 && tag->tagIndex != -1) {
			g_SaveData.SetTagState(tag->stageID, tag->tagIndex, 0, tag->frontTagState);
			g_SaveData.SetTagState(tag->stageID, tag->tagIndex, 1, tag->backTagState);
		}
		if (tag->prevByID != NULL) {
			*tag->prevByID = tag->nextByID;
			if (tag->nextByID != NULL) {
				tag->nextByID->prevByID = tag->prevByID;
			} else {
				this->byIDTail[id & 0xFF] = tag->prevByID;
			}
		}
		if (tag->prevNext != NULL) {
			*tag->prevNext = tag->next;
			if (tag->next != NULL) {
				tag->next->prevNext = tag->prevNext;
			} else {
				this->tagPtr = tag->prevNext;
			}
		}
		if (tag->secondTagPrevNext_MAYBE != NULL) {
			*tag->secondTagPrevNext_MAYBE = tag->secondTagNext_MAYBE;
			if (tag->secondTagNext_MAYBE != NULL) {
				tag->secondTagNext_MAYBE->secondTagPrevNext_MAYBE = tag->secondTagPrevNext_MAYBE;
				operator delete(tag);
				return;
			}
			this->secondTagPtr_MAYBE = tag->secondTagPrevNext_MAYBE;
		}
		operator delete(tag);
	}
}

// Address: 0x0003F3D0
// Status: matching
void CSysTagManager::RefreshTag(UINT id) {
	CSysTagManagerChild * tag = this->FindTag(id);
	if (tag != NULL) {
		this->TransformTag(tag);
	}
}

// Address: 0x0003F410
// Status: matching
void CSysTagManager::SetTagActive(UINT id, BOOL active) {
	CSysTagManagerChild * tag = this->FindTag(id);
	if (tag != NULL) {
		tag->active = active;
	}
}

// Address: 0x0003F450
// Status: matching
inline BOOL CSysTagManager::IsTagActive(UINT id) {
	CSysTagManagerChild * tag = this->FindTag(id);
	if (tag == NULL) {
		return FALSE;
	}
	return tag->active;
}

// Address: 0x0003F490
// Status: matching
void CSysTagManager::SetTagPosition(UINT id, D3DVECTOR * position) {
	CSysTagManagerChild * tag = this->FindTag(id);
	if (tag != NULL) {
		tag->position = *position;
	}
}

// Address: 0x0003E6F0
// Status: matching
void CSysTagManager::AddTagQuery(TagQuery * query) {
	*this->queryPtr = query;
	this->queryPtr = &query->next;
	query->tagID = 0;
	query->found = 0;
	query->next = NULL;
}

// Address: 0x0003E720
// Status: matching
// The chain search, expanded in every function of the object that uses it;
// this is the copy the other objects call. The bucket index is a variable of
// its own: written in the subscript, VC7 computes it in another register than
// the head it loads (eax) in the functions of Tag.
inline CSysTagManagerChild * CSysTagManager::FindTag(UINT id) {
	UINT idx = id & 0xFF;
	CSysTagManagerChild * tag = this->byID[idx];
	while (tag != NULL) {
		if (tag->id == id) {
			return tag;
		}
		tag = tag->nextByID;
	}
	return NULL;
}

// Address: 0x0003E750
// Status: matching
CSysTagManagerChild * CSysTagManager::getTagList() {
	return this->tagRoot;
}

// Address: 0x0003E760
// Status: matching
int CSysTagManager::getTotalTagCount() {
	int ret = 0;
	for (CSysTagManagerChild * tag = this->tagRoot; tag != NULL; tag = tag->next) {
		if (tag->excludeFromTagProgress == 0 && tag->tagIndex >= 3) {
			ret++;
		}
	}
	return ret;
}

// Address: 0x0003E7A0
// Status: matching
// The mark test is written twice: VC7 folds the second test away, but a
// state with two uses keeps its compare 32 bits wide (`cmp edx, 7`); with one
// use it is narrowed to `cmp dl, 7`. The test after the loop rereads
// tag->GMarkCnt so that VC7 does not thread the loop exit past it (it knows
// marksPainted >= marksTotal there).
UINT CSysTagManager::getFinishedTagCount(BOOL bBackLayer) {
	UINT tagCnt = 0;
	for (CSysTagManagerChild * tag = this->tagRoot; tag != NULL; tag = tag->next) {
		if (tag->excludeFromTagProgress == 0 && tag->tagIndex >= 3) {
			UINT marksTotal = tag->GMarkCnt;
			UINT marksPainted;
			for (marksPainted = 0; marksPainted < marksTotal; marksPainted++) {
				UINT state = ((bBackLayer != 0 ? tag->backTagState2_MAYBE : tag->frontTagState) >> marksPainted * 3) & 7;
				if (state == 7 || state == 7) {
					break;
				}
			}
			if (marksPainted >= tag->GMarkCnt) {
				tagCnt++;
			}
		}
	}
	return tagCnt;
}

// Address: 0x0003E830
// Status: matching
UINT CSysTagManager::countTagsByPlayer(UINT playerIndex, UINT flag_MAYBE) {
	UINT cnt = 0;
	for (CSysTagManagerChild * tag = this->tagRoot; tag != NULL; tag = tag->next) {
		if (tag->excludeFromTagProgress == 0 && tag->tagIndex >= 3 && tag->somePlayerIndex == playerIndex) {
			cnt++;
		}
	}
	return cnt;
}

// Address: 0x0003E870
// Status: matching
int CSysTagManager::getGraffitiWarsScore(UINT player) {
	int score = 0;
	for (CSysTagManagerChild * tag = this->tagRoot; tag != NULL; tag = tag->next) {
		if (tag->excludeFromTagProgress == 0 && tag->tagIndex >= 3 && tag->graffitiWarsOwner == player) {
			score++;
		}
	}
	return score;
}

// Address: 0x0003E8B0
// Status: matching
// The mark test matches getFinishedTagCount.
BOOL CSysTagManager::allTagsFinished(BOOL bBackLayer) {
	for (CSysTagManagerChild * tag = this->tagRoot; tag != NULL; tag = tag->next) {
		if (tag->excludeFromTagProgress == 0 && tag->tagIndex >= 3) {
			UINT marksTotal = tag->GMarkCnt;
			UINT marksPainted;
			for (marksPainted = 0; marksPainted < marksTotal; marksPainted++) {
				UINT state = ((bBackLayer != 0 ? tag->backTagState2_MAYBE : tag->frontTagState) >> marksPainted * 3) & 7;
				if (state == 7 || state == 7) {
					break;
				}
			}
			if (marksPainted < tag->GMarkCnt) {
				return FALSE;
			}
		}
	}
	return TRUE;
}

// Address: 0x0003E930
// Status: matching
void CSysTagManager::updateSaveDataTagState() {
	for (CSysTagManagerChild * tag = this->tagRoot; tag != NULL; tag = tag->next) {
		if (tag->stageID != -1 && tag->tagIndex != -1) {
			g_SaveData.SetTagState(tag->stageID, tag->tagIndex, 0, tag->frontTagState);
			g_SaveData.SetTagState(tag->stageID, tag->tagIndex, 1, tag->backTagState);
		}
	}
}

// Address: 0x0003E9A0
// Status: matching
void CSysTagManager::resetSomeList() {
	this->queryRoot = NULL;
	this->queryPtr = &this->queryRoot;
}

// Address: 0x0003E9C0
// Status: matching
extern "C" int HostNetInEvent(void);   // port: host/online.cpp

void CSysTagManager::calledDuringExec() {
	for (TagQuery * query = this->queryRoot; query != NULL; query = query->next) {
		// port: in a Tagger's Tag of the online world (Player/NetGhost.cpp) the tag on a player's back (team 7 there) is
		// the one a player is at, whatever tag of the stage they stand in as well. The first found was, which in the
		// versus game's arenas is a back; in a stage of the story a wall's came first and hid it.
		// And nobody in an event of that world sprays the stage's own meanwhile.
		BOOL hit = FALSE, event = HostNetInEvent();
		for (CSysTagManagerChild * tag = this->tagRoot; tag != NULL; tag = tag->next) {
			if (event && !(tag->team == 7 && tag->excludeFromTagProgress)) continue;
			if (tag->ownerActID != query->ownerActID) {
				if (tag->matrixEffect_MAYBE != 0 && tag->active == 0) {
					if (tag->secondVolume != NULL && someVecsDirectionCheck(&query->position, (D3DVECTOR *)tag->secondVolume)) {
						query->found = 1;
						query->tagID = tag->id;
					}
				}
				if (tag->active != 0) {
					if (someVecsDirectionCheck(&query->position, (D3DVECTOR *)&tag->volume)) {
						if (!hit) query->tagID = tag->id;
						hit = TRUE;
						if (tag->team != 7 || !tag->excludeFromTagProgress) continue;
						query->tagID = tag->id;
						break;
					}
				}
			}
		}
	}
}

// Address: 0x0003EA80
// Status: matching
void CSysTagManager::TransformTag(CSysTagManagerChild * tag) {
	TagData * data = tag->data;
	TransformVolume((D3DVECTOR *)&tag->volume, (D3DVECTOR *)&data->volume);
	for (UINT i = 0; i < tag->GMarkCnt; i++) {
		TransformVolume((D3DVECTOR *)&tag->marks[i].volume, (D3DVECTOR *)(&((TagMarkSource *)data->marks.offset.p)[i].volume));
		TransformVertex(&tag->marks[i].position.x, &((TagMarkSource *)data->marks.offset.p)[i].position.x);
		TransformVertex(&tag->marks[i].cameraPosition.x, &((TagMarkSource *)data->marks.offset.p)[i].cameraPosition.x);
	}
	if (tag->transformedPoints != NULL) {
		UINT i = 0;
		do {
			TransformVertex(&tag->transformedPoints->points[i].x, &((TagPointBlock *)data->pointsAndNormal.p)->points[i].x);
			i++;
		} while (i < 5);
		TransformNormal(&tag->transformedPoints->normal.x, &((TagPointBlock *)data->pointsAndNormal.p)->normal.x);
	}
	if (tag->secondVolume != NULL) {
		TransformVolume((D3DVECTOR *)tag->secondVolume, (D3DVECTOR *)((TagVolume *)data->secondVolume.p));
	}
	if (tag->transformedMatrix != NULL) {
		PushMatrix();
		MultiMatrix((float *)data->matrix.p);
		StoreMatrix(tag->transformedMatrix);
		PopMatrix();
	}
}

// Address: 0x0003F4E0
// Status: matching
Tag::Tag(CActBase * lpParent, eACTID ActID, eFLAGLIST Flags, UINT mssnID, UINT stageID, UINT tagID_MAYBE, TagData * binData) :
	CActBase(lpParent, ActID, (eACTFLAG)Flags) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x84);
	this->mssnID = mssnID;
	this->stageID = stageID;
	this->tagID_MAYBE = tagID_MAYBE;
	this->binData = binData;
	this->mode = 0;
	this->managerTagId = g_lpTagManager.registerTag_MAYBE(binData, stageID, tagID_MAYBE, 0, 0.0f, 0, -1, -1);
	this->statePlayer = g_SaveData.GetTagState(this->stageID, this->tagID_MAYBE, 0);
	this->stateRival = g_SaveData.GetTagState(this->stageID, this->tagID_MAYBE, 1);
	this->regionHandle = g_stageRegions.FindRegion(&binData->position, -1);
	this->miscFiles[0] = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 6);
	this->miscFiles[1] = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 7);
	this->miscFiles[2] = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 8);
	this->miscFiles[3] = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 9);
	this->miscFiles[4] = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 10);
	this->miscFiles[5] = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 8);
	this->miscFile7 = FileGet(eFILETYPE_MISC, 0, 4, 4);
	this->miscFile7Frame = 0.0f;
	this->mssnDatData1 = (TagMssnDat1 *)FileGet((eFILETYPE)0x1D, this->mssnID, 0, this->binData->idInMssnDat);
	this->mssnDatData2 = (BatchDrawRecord *)FileGet((eFILETYPE)0x1D, this->mssnID, 1, this->binData->idInMssnDat);
	if (this->mssnDatData1 != NULL) {
		this->texture.count = 1;
		switch (this->mssnDatData1->type) {
		case 0:
		case 1:
		case 2:
		case 3:
			this->texture.key = (UINT)(size_t)FileGet(eFILETYPE_MISC, 0, 0, 0x101);
			break;
		case 4:
			this->texture.key = (UINT)(size_t)FileGet(eFILETYPE_MISC, 0, 0, 0x100);
			break;
		case 5:
			this->texture.key = (UINT)(size_t)FileGet(eFILETYPE_MISC, 0, 0, 1);
			break;
		}		if (this->mssnDatData2 != NULL) {
			this->mssnDatData2->texture = &this->texture;
		}
	}
	CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->managerTagId);
	for (UINT i = 0; i < tag->GMarkCnt; i++) {
		if (((tag->frontTagState >> i * 3) & 7) != 7) {
			tag->marks[i].paintFade = 1.5f;
		}
	}
	this->viewCount = 0;
	this->effectHandle = -1;
}

// Address: 0x0003FEA0
// Status: matching
// Tag::`scalar_deleting_destructor', generated here with the vtable by the
// constructor 0x0003F4E0.

// Address: 0x0003F760
// Status: matching
Tag::~Tag() {
	g_lpTagManager.RemoveTag(this->managerTagId);
	if (this->effectHandle >= 0) {
		CEffectManager * act = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (act != NULL) {
			act->StopEmission(this->effectHandle);
		}
	}
}

// Address: 0x0003FEC0
// Status: matching
// Case 1: the mask is written out twice (a mask variable reverses the operands
// of the `and` and stops the hoisting of frontTagState), the test after the
// search rereads tag->GMarkCnt (with the local bound VC7 threads the loop exit
// past it), and each branch looks the tag up again (VC7 hoists the common
// bucket load above the branch).
void Tag::Exec0Default() {
	TICK_EVERY(this);
	// The marker's animation and the fades move every tick; what the tag manager is told, and what is read of the
	// marks' states, is the 60 Hz frame's.
	addModOrClamp((Motion *)this->miscFile7, &this->miscFile7Frame, 0.5f * g_step, 0);
	switch (this->mode) {
	case 0:
		if (g_frame) {
			g_lpTagManager.SetTagActive(this->managerTagId, 0);
		}
		break;
	case 1: {
		CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->managerTagId);
		UINT total = tag->GMarkCnt;
		UINT i;
		CSysTagManagerChild * other;
		if (g_frame) {
			// port: in an online game a mark another player sprayed is there to spray over, as an empty one is
			// (not a save point's tag, type 5: NetGraffiti.cpp leaves those each player's own)
			BOOL shared = NetGraffitiShared() && this->mssnDatData1->type != 5;
			for (i = 0; i < total; i++) {
				if ((tag->frontTagState & (7 << i * 3)) == (7 << i * 3)) {
					break;
				}
				if (shared && (tag->frontTagState & (7 << i * 3)) != 0) {
					break;
				}
			}
			if (i < tag->GMarkCnt) {
				other = g_lpTagManager.FindTag(this->managerTagId);
				if (other != NULL) {
					other->active = 1;
				}
			} else {
				other = g_lpTagManager.FindTag(this->managerTagId);
				if (other != NULL) {
					other->active = 0;
				}
			}
			// port: a player in an event of the online world has none of the stage's tags to spray, nor their markers
			if (HostNetInEvent() && (other = g_lpTagManager.FindTag(this->managerTagId)) != NULL) other->active = 0;
		}
		for (i = 0; i < tag->GMarkCnt; i++) {
			if (((tag->frontTagState >> i * 3) & 7) != 7) {
				float * p = &tag->marks[i].paintFade;
				if (*p < 1.5f) {
					*p = *p + 0.05f * g_step;
				}
				if (tag->marks[i].paintFade > 1.5f) {
					tag->marks[i].paintFade = 1.5f;
				}
			}
		}
		if (g_frame && this->mssnDatData1->type == 5) {
			other = g_lpTagManager.FindTag(this->managerTagId);
			if (other != NULL) {
				other->matrixEffect_MAYBE = 1;
			}
		}
		if (tag->matrixEffect_MAYBE != 0 && tag->active == 0 && tag->transformedMatrix != NULL && !HostNetInEvent()) {
			CEffectManager * act = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (act != NULL) {
				D3DVECTOR position;
				D3DVECTOR normal;
				D3DVECTOR up;
				PushIdentityMatrix();
				LoadMatrix(tag->transformedMatrix);
				TransformVertex(&position.x, NULL);
				up.x = 0.0f;
				up.y = 1.0f;
				up.z = 0.0f;
				TransformNormal(&normal.x, &up.x);
				if (this->effectHandle < 0) {
					this->effectHandle = act->CreateEffect(0x1C, &position, &normal);
				}
				PopMatrix();
				this->UpdateViews();
				return;
			}
		}
		break;
	}
	case 2: {
		CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->managerTagId);
		UINT i;
		for (i = 0; g_frame && i < tag->GMarkCnt; i++) {
			UINT state = (UINT)this->statePlayer >> i * 3 & 7;
			if ((tag->frontTagState >> i * 3 & 7) != state) {
				tag->backTagState = ~(7 << i * 3) & tag->backTagState | state << i * 3;
				tag->marks[i].paintFade = 0.0f;
			}
		}
		for (i = 0; i < tag->GMarkCnt; i++) {
			if (((tag->frontTagState >> i * 3) & 7) != 7) {
				float * p = &tag->marks[i].paintFade;
				if (*p < 1.5f) {
					*p = *p + 0.05f * g_step;
				}
				if (tag->marks[i].paintFade > 1.5f) {
					tag->marks[i].paintFade = 1.5f;
				}
			}
		}
		if (g_frame) {
			this->statePlayer = tag->frontTagState;
			this->stateRival = tag->backTagState;
		}
		break;
	}
	}
	this->UpdateViews();
}

// Address: 0x000402C0
// Status: matching
void Tag::DrawListDefault(unsigned phase) {
	if (g_stageRegions.IsRegionMarked(this->regionHandle) != 0) {
		if (phase == 0) {
			this->RegisterView();
		}
		this->DrawPaint(phase);
	}
}

// Address: 0x00040300
// Status: matching
void Tag::DrawListEvent(unsigned phase) {
	if (g_stageRegions.IsRegionMarked(this->regionHandle) != 0) {
		this->DrawPaint(phase);
	}
}

// Address: 0x0003EBC0
// Status: matching
void Tag::RegisterView() {
	UINT count = this->viewCount;
	UINT i = 0;
	if (count > 0) {
		for (; i < this->viewCount; i++) {
			if (this->views[i].actID == g_lpActMan->m_CurrentDrawActID) {
				TagView * view = &this->views[i];
				if (view != NULL) {
					view->distance = vDist((D3DVECTOR *)g_lpActMan->m_pCurrentDraw->cameraPosition, &this->binData->position);
					return;
				}
				break;
			}
		}
	}
	if (count < 4) {
		this->views[count].active = TRUE;
		this->views[this->viewCount].actID = g_lpActMan->m_CurrentDrawActID;
		this->views[this->viewCount].drawState_MAYBE = g_lpActMan->m_CurrentDrawSomeActID;
		this->views[this->viewCount].fade = 0.0f;
		this->views[this->viewCount].distance = 1000.0f;
		CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->managerTagId);
		for (i = 0; i < tag->GMarkCnt; i++) {
			if (((tag->frontTagState >> i * 3) & 7) != 7) {
				this->views[this->viewCount].marks[i] = 0.0f;
			} else {
				this->views[this->viewCount].marks[i] = 1.0f;
			}
		}
		this->viewCount++;
	}
}

// Address: 0x0003F7F0
// Status: matching
// The second loop removes the inactive views. It indexes views[kept] and
// views[k]: VC7 strength-reduces both to the original's pointers (a view
// pointer of our own walks them in other registers).
void Tag::UpdateViews() {
	UINT kept = 0;
	UINT i;
	for (i = 0; i < this->viewCount; i++) {
		TagView * view = &this->views[i];
		if (g_lpTagManager.IsTagActive(this->managerTagId)) {
			view->active = TRUE;
			if (view->distance < 200.0f * DrawScale()) {
				view->fade += (1.0f / 30.0f) * g_step;
				if (view->fade > 1.0f) {
					view->fade = 1.0f;
				}
			} else {
				view->fade -= (1.0f / 30.0f) * g_step;
				if (view->fade < 0.0f) {
					view->fade = 0.0f;
				}
			}
			CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->managerTagId);
			for (UINT j = 0; j < tag->GMarkCnt; j++) {
				if (((tag->frontTagState >> j * 3) & 7) != view->drawState_MAYBE) {
					view->marks[j] = 1.0f;
				} else {
					if (view->marks[j] > 0.0f) {
						view->marks[j] -= (1.0f / 30.0f) * g_step;
					}
					if (view->marks[j] < 0.0f) {
						view->marks[j] = 0.0f;
					}
				}
			}
		}
	}
	for (i = 0; i < this->viewCount; i++) {
		if (this->views[kept].active != 0) {
			kept++;
		} else {
			for (UINT k = kept; k < this->viewCount - 1; k++) {
				this->views[k] = this->views[k + 1];
			}
		}
	}
	this->viewCount = kept;
}

// Address: 0x0003F9E0
// Status: matching
// Draws the paint on the tag (phase 6): first the mission data record with
// the state of every mark, then the model of the tag for the marks of every
// camera view.
// The second lookup is CSysTagManager::IsTagActive expanded in place, as in
// UpdateViews. The temporary `level` changes no code of its own, but VC7
// numbers it with its own temporaries, and without it the address of the mark
// source in the fade loop comes out as [index + base] instead of the
// original's [base + index] (`[ecx + edi + 0x90]`; docs/compiler.md,
// commutative operand order (4)).
void Tag::DrawPaint(UINT phase) {
	if (phase != 6) {
		return;
	}
	CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->managerTagId);
	if (tag != NULL) {
		if ((tag->frontTagState != -1 || tag->backTagState != -1) && this->mssnDatData2 != NULL && this->mssnDatData1 != NULL) {
			// port: the marks other players of an online game sprayed are drawn from the textures that hold those
			// players' graffiti (Graffiti/NetGraffiti.cpp), each texture's marks in a draw of their own with the
			// others' paint hidden as an empty mark's is. The game's own texture is drawn first, with the paint
			// underneath (the back state).
			UINT ownKey = this->texture.key;
			UINT otherKey[11];
			UINT otherPart[11];
			UINT others = 0;
			int key = NetGraffitiKey(this->stageID, this->tagID_MAYBE);
			for (UINT i = 0; i < tag->GMarkCnt; i++) {
				float level;
				UINT state = (tag->frontTagState >> i * 3) & 7;
				otherKey[i] = 0;
				// port: online a wall nobody of the world sprayed is bare, whatever the story's mission painted on it
				BOOL bare = this->mssnDatData1->type < 5 && NetGraffitiBare(key, i);
				if (state == 7 || (bare && state != 0)) {
					this->mssnDatData2->pos[i][1] = 0.0f;
					this->mssnDatData2->pos2[i][1] = 1.75f;
				} else if (this->mssnDatData1->type < 5 && NetGraffitiPaint(key, i, this->mssnDatData1->type == 4, &otherKey[i], &otherPart[i])) {
					this->mssnDatData2->pos[i][1] = 0.0f;
					this->mssnDatData2->pos2[i][1] = 1.75f;
					others++;
				} else {
					this->mssnDatData2->pos[i][1] = tag->marks[i].paintFade;
					level = (float)state * 0.25f;
					this->mssnDatData2->pos2[i][1] = level;
				}
				state = (tag->backTagState >> i * 3) & 7;
				if (state == 7 || (this->mssnDatData1->type < 5 && NetGraffitiShared())) {
					this->mssnDatData2->pos[i][0] = 0.0f;
					this->mssnDatData2->pos2[i][0] = 1.75f;
				} else {
					this->mssnDatData2->pos[i][0] = 1.5f;
					level = (float)state * 0.25f;
					this->mssnDatData2->pos2[i][0] = level;
				}
			}
			PushMatrix();
			MultiMatrix(this->mssnDatData1->matrix);
			this->mssnDatData2->DrawBatch();
			while (others > 0) {
				UINT drawn = 0;
				for (UINT i = 0; i < tag->GMarkCnt; i++) {
					this->mssnDatData2->pos[i][0] = 0.0f;
					this->mssnDatData2->pos2[i][0] = 1.75f;
					this->mssnDatData2->pos[i][1] = 0.0f;
					this->mssnDatData2->pos2[i][1] = 1.75f;
					if (otherKey[i] != 0 && (drawn == 0 || otherKey[i] == drawn)) {
						drawn = otherKey[i];
						otherKey[i] = 0;
						others--;
						this->mssnDatData2->pos[i][1] = tag->marks[i].paintFade;
						this->mssnDatData2->pos2[i][1] = (float)otherPart[i] * 0.25f;
					}
				}
				this->texture.key = drawn;
				this->mssnDatData2->DrawBatch();
			}
			this->texture.key = ownKey;
			PopMatrix();
		}
	}
	if (g_lighting != 1) {
		g_lighting = 1;
		g_pMGameGLInterface->setLighting(1);
	}
	if (g_lpTagManager.IsTagActive(this->managerTagId)) {
		TagView * view = NULL;
		for (UINT i = 0; i < this->viewCount; i++) {
			if (this->views[i].actID == g_lpActMan->m_CurrentDrawActID) {
				view = &this->views[i];
				break;
			}
		}
		if (view != NULL) {
			tag = g_lpTagManager.FindTag(this->managerTagId);
			if (tag != NULL) {
				if (view->fade != 0.0f) {
					for (UINT j = 0; j < tag->GMarkCnt; j++) {
						if (view->marks[j] > 0.0f) {
							D3DVECTOR position;
							position.x = (((TagMarkSource *)this->binData->marks.offset.p)[j].position.x - this->binData->position.x) * view->fade + this->binData->position.x;
							position.y = (((TagMarkSource *)this->binData->marks.offset.p)[j].position.y - this->binData->position.y) * view->fade + this->binData->position.y;
							position.z = (((TagMarkSource *)this->binData->marks.offset.p)[j].position.z - this->binData->position.z) * view->fade + this->binData->position.z;
							PushMatrix();
							SetTranslateTransformedCoord(&position.x);
							IdentityRotate();
							this->miscFiles[this->mssnDatData1->type]->alphaOverride = view->marks[j];
							this->miscFiles[this->mssnDatData1->type]->Draw((Motion *)this->miscFile7, this->miscFile7Frame);
							PopMatrix();
						}
					}
				} else {
					UINT painted = 0;
					for (UINT j = 0; j < tag->GMarkCnt; j++) {
						if (view->marks[j] == 1.0f) {
							painted++;
						}
					}
					if (painted > 0) {
						PushMatrix();
						SetTranslateTransformedCoord(&this->binData->position.x);
						IdentityRotate();
						this->miscFiles[this->mssnDatData1->type]->Draw((Motion *)this->miscFile7, this->miscFile7Frame);
						PopMatrix();
					}
				}
			}
		}
	}
	if (g_lighting != 0) {
		g_lighting = 0;
		g_pMGameGLInterface->setLighting(0);
	}
}

// Address: 0x00040330
// Status: matching
TagList::TagList(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, UINT mssnID, UINT stageID, OffCnt * mssnBinTagList) :
	CActBase(lpParent, ActID, Flags) {
	this->missionID = mssnID;
	this->stageID = stageID;
	this->mssnBinTagList = mssnBinTagList;
	UINT len = mssnBinTagList->count;
	this->len = len;
	this->tags = new TagMeta[len];
	UINT i = 0;
	if (this->len > 0) {
		MssnBinTag * entries = (MssnBinTag *)this->mssnBinTagList->offset.p;
		do {
			eACTID actID;
			switch (entries[i].kind) {
			case 0:
				this->tags[i].kind = 0;
				actID = allocateTag(this, this->missionID, this->stageID, entries[i].tagID_MAYBE, (TagData *)entries[i].tagData);
				this->tags[i].actID = actID;
				break;
			case 1: {
				CStageObjectManager * act = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
				if (act != NULL) {
					UINT value = (UINT)(size_t)entries[i].tagData;
					this->tags[i].kind = 1;
					actID = act->SpawnFromRecord((StageObjectSpawn *)&value, this->stageID, entries[i].tagID_MAYBE, -1);
					this->tags[i].actID = actID;
				}
				break;
			}
			case 2: {
				CStageObjectManager * act = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
				if (act != NULL) {
					UINT value = (UINT)(size_t)entries[i].tagData;
					this->tags[i].kind = 2;
					actID = act->SpawnFromRecord((StageObjectSpawn *)&value, this->stageID, entries[i].tagID_MAYBE, -1);
					this->tags[i].actID = actID;
				}
				break;
			}
			}
			i++;
		} while (i < this->len);
	}
}

// Address: 0x0003FE00
// Status: matching
// TagList::`scalar_deleting_destructor', generated here with the vtable by the
// constructor 0x00040330.

// Address: 0x0003ED40
// Status: matching
TagList::~TagList() {
	if (this->tags != NULL) {
		delete this->tags;
	}
}

// Address: 0x0003EDA0
// Status: matching
void TagList::setFieldForAllTags(UINT val) {
	for (UINT i = 0; i < this->len; i++) {
		if (this->tags[i].kind == 0) {
			Tag * tag = (Tag *)g_lpActMan->GetAction(this->tags[i].actID);
			if (tag != NULL) {
				tag->mode = val;
			}
		}
	}
}

// Address: 0x0003FE20
// Status: matching
eACTID allocateTag(CActBase * parent, UINT mssnID, UINT stageID, UINT tagID_MAYBE, TagData * binData) {
	eACTID ActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_GENERICMISSIONSTORAGE_MAYBE_MIN, eACTID_GENERICMISSIONSTORAGE_MAYBE_MAX);
	new Tag(parent, ActID, eFLAGLIST_MISSION, mssnID, stageID, tagID_MAYBE, binData);
	return ActID;
}

// Address: 0x0003EDF0
// Status: matching
void setFieldForAllTagsInList(eACTID TagListActID, UINT Value) {
	TagList * list = (TagList *)g_lpActMan->GetAction(TagListActID);
	if (list != NULL) {
		list->setFieldForAllTags(Value);
	}
}

// Address: 0x0003EE20
// Status: matching
// Relocates the offsets of a tag record in the mission file to pointers.
#if defined(_WIN32) && !defined(_WIN64)   // the old relocation: the 64-bit build builds the tag records
void RelocateTagRecord(TagData * record) {
	OffPtr * slots[4] = { &record->marks.offset, &record->pointsAndNormal, &record->secondVolume, &record->matrix };
	for (int i = 0; i < 4; i++) {
		if (slots[i]->p != NULL) {
			slots[i]->p = (BYTE *)record + (size_t)slots[i]->p;
		}
	}
}
#endif

// Address: 0x000404C0
// Status: matching
eACTID spawnTags(CMission * mssn, UINT mssnID, UINT stageID, OffCnt * mssnBinTagList) {
	eACTID ActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_GENERICMISSIONSTORAGE_MAYBE_MIN, eACTID_GENERICMISSIONSTORAGE_MAYBE_MAX);
	new TagList((CActBase *)mssn, ActID, eACTFLAG_NONE, mssnID, stageID, mssnBinTagList);
	return ActID;
}

// Address: 0x0018AD80
// Status: matching
// Symbol: _$E1
// Address: 0x0018C9B0
// Status: matching
// Symbol: _$E2
// Address: 0x002314B0
CSysTagManager g_lpTagManager;
