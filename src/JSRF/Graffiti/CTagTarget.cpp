/* JSRF Decompilation: JSRF/Graffiti/CTagTarget.cpp
Object 0x000ED420-0x000EDAF3: the mission object CTagTarget (vtable
0x001CEF68, 16 slots, second vtable 0x001CEF60 at 0x44; 0xF0 bytes), one for
each entry of the record of a mission object. It derives from CActBase and
from the path node CPathNode, like CPathThrower_MAYBE, and overrides the slots
below.

*/

#include "CTagTarget.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// The mark of the tag (an absolute pointer to it is in the tag) and the tag
// that the object registers
// Address: 0x0021A1A8
static TagMarkSource g_targetMark = {
	{ {
		{ 0.0f, -5.0f, 0.0f },
		{ 0.0f, 20.0f, 0.0f },
		{ 0.0f, 10.0f, -20.0f },
		{ 0.0f, 10.0f, 20.0f },
		{ -20.0f, 10.0f, 0.0f },
		{ 20.0f, 10.0f, 0.0f }
	}, {
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ -1.0f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f }
	} },
	{ 0.0f, 23.0f, 0.0f },
	{ 0.0f, 15.0f, 0.0f }
};

// Address: 0x0021A250
static TagData g_targetTag = {
	{ {
		{ 0.0f, -5.0f, 0.0f },
		{ 0.0f, 20.0f, 0.0f },
		{ 0.0f, 10.0f, -20.0f },
		{ 0.0f, 10.0f, 20.0f },
		{ -20.0f, 10.0f, 0.0f },
		{ 20.0f, 10.0f, 0.0f }
	}, {
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ -1.0f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f }
	} },
	{ 0.0f, 23.0f, 0.0f },
	{ { &g_targetMark }, 1 },
	(eTAGTYPE)1, 0, { 0 }, { 0 }, { 0 }
};

// Address: 0x000ED7E0
// Status: matching
CTagTarget::CTagTarget(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, TagTargetRecord * record, UINT index)
	: CActBase(lpParent, ActID, Flags) {
	this->position = record->position;
	this->angles = record->angles;
	this->flags = 0;
	TagTargetFile * file = (TagTargetFile *)FileGet(eFILETYPE_ENEMY, 0x16, 0, 0);
	switch (record->kind) {
	case 0:
		this->model = file->models[0];
		this->painted = (EnemyModel *)file->models[1];
		this->animation = file->animation->entries[0];
		this->animation2 = file->animation->entries[2];
		break;
	case 1:
		this->model = file->models[2];
		this->painted = (EnemyModel *)file->models[3];
		this->animation = file->animation->entries[0];
		this->animation2 = file->animation->entries[2];
		break;
	case 2:
		this->model = file->models[4];
		this->painted = (EnemyModel *)file->models[5];
		this->animation = file->animation->entries[2];
		this->animation2 = file->animation->entries[1];
		this->id = index;
		break;
	}
	this->kind = record->kind;
	this->effect = -1;
	this->frame = 0.0f;
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateCoord(&this->angles.x, 0);
	this->entry.collision = g_collisionManager.MakeObject(file->collisions[record->kind], -1);
	if (record->kind == 2 && g_SaveData.GetMiscObjective(index)) {
		this->tag = -1;
		this->tagFraction = 1.0f;
		this->tagGlowTo_MAYBE = 0.0f;
	} else {
		this->tag = g_lpTagManager.registerTag_MAYBE(&g_targetTag, -1, -1, TRUE, 0.1f, 1, this->m_ActID, -1);
		this->tagFraction = 0.0f;
		this->tagGlowTo_MAYBE = 0.0f;
	}
	PopMatrix();
	this->light = g_lightStack.LightValue(&this->position, -1);
}

// Address: 0x000ED420
// Status: matching
CTagTarget::~CTagTarget() {
	if (this->effect != -1) {
		CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			effects->DeleteEffect(this->effect);
		}
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->entry.collision != NULL) {
		g_collisionManager.RemoveNode(this->entry.collision);
	}
}

// Address: 0x000ED4D0
// Status: matching
// Registers the collision object and the tag while the player is near, and
// plays the animation once.
void CTagTarget::Exec0Default() {
	TICK_EVERY(this);
	// the collision and the tag go by the player's place of the frame; the animation moves every tick
	if (g_frame) {
		float distance = vDist(&g_missionPlayer->playerPosition, &this->position);
		if (distance < 100.0f) {
			g_collisionManager.registerObjectCollisions(&this->entry);
		}
		if (this->tag != -1) {
			if (distance < 100.0f) {
				g_lpTagManager.SetTagActive(this->tag, TRUE);
			} else {
				g_lpTagManager.SetTagActive(this->tag, FALSE);
			}
		}
	}
	if (this->animation != NULL) {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->frame = 0.0f;
		}
	}
}

// Address: 0x000ED570
// Status: matching
// When the tag is painted shows the second model and the second animation;
// the kind 2 starts an effect above it and tells the save data.
void CTagTarget::Exec1Default() {
	if (!g_frame) {
		return;
	}
	if (!(this->flags & 0x2000)) {
		if (g_missionGeometry->UpdateTag((UINT *)&this->tag, &this->tagGlowTo_MAYBE, &this->tagFraction)) {
			this->flags |= 0x2000;
			this->RemoveFromPath();
			this->animation = this->animation2;
			this->frame = 0.0f;
			if (this->kind == 2) {
				D3DVECTOR place = this->position;
				place.y += 21.0f;
				CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
				if (effects != NULL) {
					this->effect = effects->CreateEffect(0x7E, &place, NULL);
				}
				g_SaveData.SetMiscObjective(this->id);
			}
		}
		AddManagerPoint(this->owner->kind, &this->position);
	}
}

// Address: 0x000ED670
// Status: matching
void CTagTarget::DrawListDefault(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	if (phase == 8) {
		RotateCoord(&this->angles.x, 0);
		if (this->flags & 0x2000) {
			EnemyModel * lit = this->painted;
			lit->tagGlowFrom_MAYBE = this->tagFraction;
			lit->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
			lit->stage1AlphaOffset = this->light;
			lit->Draw(this->animation, this->frame);
		} else {
			this->model->stage1AlphaOffset = this->light;
			this->model->Draw(this->animation, this->frame);
		}
		g_missionGeometry->DrawTagProgress(this->tag);
		return;
	}
	D3DVECTOR place;
	TransformVertex(&place.x, NULL);
	this->m_fZ = place.z;
}

// Address: 0x000ED730
// Status: matching
void CTagTarget::DrawListFreezeCam(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	if (phase == 8) {
		RotateCoord(&this->angles.x, 0);
		if (this->flags & 0x2000) {
			EnemyModel * lit = this->painted;
			lit->tagGlowFrom_MAYBE = this->tagFraction;
			lit->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
			lit->stage1AlphaOffset = this->light;
			lit->Draw(this->animation, this->frame);
		} else {
			this->model->stage1AlphaOffset = this->light;
			this->model->Draw(this->animation, this->frame);
		}
		return;
	}
	D3DVECTOR place;
	TransformVertex(&place.x, NULL);
	this->m_fZ = place.z;
}

// Inline: folded into 0x000B3DE0
inline void CTagTarget::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000EDA10
// Status: matching
// CTagTarget::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000EDA30
// Status: matching
// Makes a member for each entry of the record and links them into a path.
void __cdecl MakeTagTargets(CFlock * owner, TagTargetRecords * record) {
	TagTargetRecord * entry = record->entries;
	CPathNode * prev = NULL;
	for (UINT i = 0; i < record->count; i++, entry++) {
		CTagTarget * member = new CTagTarget(owner, (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOBJECT_MIN, eACTID_MISSIONOBJECT_MAX), (eACTFLAG)0x100, entry, i);
		member->AddToPath(prev, owner, i);
		prev = member;
	}
	FileGet(eFILETYPE_ENEMY, 0x16, 0, 0);
}
