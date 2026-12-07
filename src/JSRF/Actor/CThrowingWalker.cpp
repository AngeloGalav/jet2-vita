/* JSRF Decompilation: JSRF/Actor/CThrowingWalker.cpp
Object 0x000DB840-0x000DC9EE: the state machine CThrowingWalker (vtable
0x001CE780, 0x15C bytes) of a mission object that walks a list of points and
turns toward the player, derived from CPointWalker, the sound callback that
its factory 0x000DC3D0 stores in the owner, and the factory.
*/

#include <string.h>
#include "CThrowingWalker.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"


extern ThrowingWalkerState g_shotStates[12];
extern ColliderSphere g_shotCollider;
extern TagData g_shotTag;
extern PointWalkParams g_shotParams;
extern ThrowingWalkerRecord g_shotRecord;
// Address: 0x000DB840
// Status: matching
// The sound for an event of the owner (the callback that MakeThrowingWalker stores in
// it).
int __cdecl RequestThrowingWalkerSound(int event, D3DVECTOR * point) {
	D3DVECTOR * position = point;
	int sound = g_missionGeometry->GetSoundGroup(7);
	int kind;
	switch (event) {
	case 36:
		kind = 0;
		break;
	case 35:
		kind = 1;
		break;
	case 37:
		kind = 2;
		break;
	case 39:
		kind = 4;
		break;
	case 3:
		sound = 0x22;
	case 38:
		kind = 3;
		break;
	default:
		return -1;
	}
	return g_missionPlayer->RequestSound(sound, kind, position);
}

// Address: 0x000DB8F0
// Status: matching
CThrowingWalker::CThrowingWalker(CFlock * owner) {
	ThrowingWalkerFile * file = (ThrowingWalkerFile *)FileGet(eFILETYPE_ENEMY, 7, 0, 0);
	this->models = file->models;
	EnemyModel * model = this->models[1];
	model->tagGlowFrom_MAYBE = 300.0f;
	model->tagGlowTo_MAYBE = 3.0f;
	this->state = 0;
	this->mode = 0;
	this->vertex = this->models[0]->secondMesh->sphere;
	this->states = (PointWalkerState *)g_shotStates;
	this->collider = g_collisionManager.createColliderSphere(&g_shotCollider);
	this->shape = &g_shotCollider;
	this->objectCollision.collision = this->collision = g_collisionManager.MakeObject(file->collisions[0], owner->m_ActID);
	memset(&this->floor, 0, sizeof(this->floor));
	this->floor.mask = 0x43F;
	this->sphereQuery.mask1 = 2;
	this->sphereQuery.mask2 = 1;
	if (owner->flags & 0x4000) {
		this->tag = g_lpTagManager.registerTag_MAYBE(&g_shotTag, -1, -1, TRUE, 1.0f, 1, owner->m_ActID, -1);
		this->point = g_pointRegistry.AddMember(1, FALSE, -1, -1);
	} else {
		this->tag = -1;
		this->point = -1;
	}
	this->tagFraction = 0.0f;
	this->tagFrame_MAYBE = 0.0f;
	for (int i = 0; i < 2; i++) {
		this->effectHandles[i] = -1;
		this->effectHandles[i + 2] = -1;
	}
	this->handleB = -1;
	this->handleA = -1;
}

// Address: 0x000DBA90
// Status: matching
CThrowingWalker::~CThrowingWalker() {
	this->owner->StopSoundHandle(&this->handleB);
	this->owner->StopSoundHandle(&this->handleA);
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		for (int i = 0; i < 2; i++) {
			if (this->effectHandles[i] >= 0) {
				effects->DeleteEffect(this->effectHandles[i]);
			}
			if (this->effectHandles[i + 2] >= 0) {
				effects->DeleteEffect(this->effectHandles[i + 2]);
			}
		}
	}
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->collision != NULL) {
		g_collisionManager.RemoveNode(this->collision);
	}
	if (this->collider != NULL) {
		g_collisionManager.freeCollider(this->collider);
	}
}

// Address: 0x000DBBA0
// Status: matching
// The test of fades 1 and 2 is held in a BOOL: written directly in the if
// (else-if chains, the nested form, &&, a reversed test, a temporary for the
// new flags) the compiler lays the other fade block first; through the BOOL
// the || keeps the original cmp 1, je; cmp 2, jne layout.
void CThrowingWalker::Draw(unsigned phase) {
	if (this->owner->flags & 0x8000000) {
		return;
	}
	SetTranslateTransformedCoord(&this->owner->position.x);
	switch (phase) {
	case 0: {
		EnemyModel * model = this->models[0];
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		if (this->pointHeld != 0) {
			g_missionGeometry->ReleasePoint(&this->point);
			this->pointHeld = 0;
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		PointWalkParams * params = this->params;
		this->fade = g_missionGeometry->GetVisibility(model, &this->vertex, params->showDistance, params->fadeDistance, params->goneDistance);
		BOOL shown = this->fade == 1 || this->fade == 2;
		if (shown) {
			model->flags |= 0x10;
		} else if (this->fade == 3) {
			model->flags &= ~0x10;
		} else {
			this->owner->flags |= 0x400000;
			return;
		}
		this->owner->flags &= ~0x400000;
		g_missionGeometry->DrawTagProgress(this->tag);
		model->tagGlowFrom_MAYBE = this->tagFraction;
		model->tagGlowTo_MAYBE = this->tagFrame_MAYBE;
		model->stage1AlphaOffset = this->light;
		model->Draw(0, 0);
		break;
	}
	case 2:
		TransformVertex(&this->vertex.x, &this->models[0]->secondMesh->sphere.x);
		this->owner->m_fZ = this->vertex.z;
		break;
	case 0x11:
	case 0x12:
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		this->models[0]->Animate(0, 0);
		this->models[1]->DrawAt(this->models[0]);
		break;
	}
}

// Address: 0x000DBD80
// Status: matching
// The test of fades 1 and 2 is held in a BOOL: written directly in the if
// (else-if chains, the nested form, &&, a reversed test, a temporary for the
// new flags) the compiler lays the other fade block first; through the BOOL
// the || keeps the original cmp 1, je; cmp 2, jne layout.
void CThrowingWalker::DrawEvent_MAYBE(unsigned phase) {
	if (this->owner->flags & 0x8000000) {
		return;
	}
	SetTranslateTransformedCoord(&this->owner->position.x);
	switch (phase) {
	case 0: {
		EnemyModel * model = this->models[0];
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		PointWalkParams * params = this->params;
		this->fade = g_missionGeometry->GetVisibility(model, &this->vertex, params->showDistance, params->fadeDistance, params->goneDistance);
		BOOL shown = this->fade == 1 || this->fade == 2;
		if (shown) {
			model->flags |= 0x10;
		} else if (this->fade == 3) {
			model->flags &= ~0x10;
		} else {
			return;
		}
		model->tagGlowFrom_MAYBE = this->tagFraction;
		model->tagGlowTo_MAYBE = this->tagFrame_MAYBE;
		model->stage1AlphaOffset = this->light;
		model->Draw(0, 0);
		break;
	}
	case 2:
		TransformVertex(&this->vertex.x, &this->models[0]->secondMesh->sphere.x);
		this->owner->m_fZ = this->vertex.z;
		break;
	case 0x11:
	case 0x12:
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		this->models[0]->Animate(0, 0);
		this->models[1]->DrawAt(this->models[0]);
		break;
	}
}

// Address: 0x000DBF00
// Status: matching
// Puts the object on its first point, still, and lets it turn.
void CThrowingWalker::State0() {
	CPointWalker::State0();
	this->table = 0;
	this->state = 3;
	this->owner->angles.z = 0;
	this->owner->angles.x = 0;
	this->owner->flags &= ~0x101;
}

// Address: 0x000DBF40
// Status: matching
// Walks toward the current point; stops when the point is reached.
void CThrowingWalker::State2() {
	float scaled = this->points[this->index].speed * 10000.0f;
	this->AdjustSpeed(scaled * 4.6296295e-06f);
	if (this->WalkTowardPoint() < this->params->reachDistance) {
		this->state = 3;
		this->owner->speed = 0.0f;
		this->counter = 0;
		this->owner->angles.z = 0;
		this->owner->angles.x = 0;
	}
}

// Address: 0x000DBFA0
// Status: matching
// One store of the yaw at the bottom and no return: the compiler copies that
// last statement to the paths that reach it, and the copy on the unequal
// path loads the owner again.
// State 4: turns toward the point for a while.
void CThrowingWalker::State4() {
	Angles angles = this->owner->angles;
	D3DVECTOR direction;
	vDiff(&direction, &this->points[this->index].position, &this->owner->position);
	this->TurnTowardPoint(&angles.x, this->params->reachDistance, &direction.x);
	if (g_frame && ++this->counter > 0xB4) {
		if (angles.y - this->owner->angles.y == 0) {
			this->state = 2;
		}
	}
	this->owner->angles.y = angles.y;
}

// Address: 0x000DC030
// Status: matching
// State 5: the attack lands.
void CThrowingWalker::State5() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	RotateX(this->owner->angles.x);
	RotateZ(this->owner->angles.z);
	SpawnFadingModel(2);
	PopMatrix();
	MakeMissionObject(NULL, &this->owner->position, 2);
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->CreateEffect(0x32, &this->owner->position, NULL);
	}
	this->state = 6;
	this->counter = 0;
	this->owner->speed = 0.0f;
	if (this->handleA != 0) {
		this->owner->StopSoundHandle(&this->handleA);
	}
	if (this->handleB != 0) {
		this->owner->StopSoundHandle(&this->handleB);
	}
	this->owner->RunCallback(3, &this->owner->position);
	g_missionGeometry->ShowTextOverlay();
}

// Address: 0x000DC120
// Status: matching
// State 6: waits, then hides the owner.
void CThrowingWalker::State6() {
	if (!g_frame) return;
	this->counter++;
	if (this->counter > 0x78) {
		this->state = 7;
		return;
	}
	if (!(this->owner->flags & 0x8000000) && this->counter > 5) {
		this->owner->flags |= 0x8000000;
	}
}

// Address: 0x000DC160
// Status: matching
// State 7: deletes the owner.
void CThrowingWalker::State7() {
	CActBase * owner = this->owner;
	if (owner != NULL) {
		owner->SetDelete(owner);
		owner->SetDeleteChild(owner->m_lpChild);
	}
	this->owner->flags |= 0x2020;
}

// Address: 0x000DC1A0
// Status: matching
// State 9 (mode 1).
void CThrowingWalker::State9() {
	this->owner->flags |= 0x2000000;
	this->counter = 0;
	this->mode = 2;
}

// Address: 0x000DC1C0
// Status: matching
// State 11 (mode 3).
void CThrowingWalker::State11() {
	this->owner->flags &= ~0x2000000;
	if (!g_frame) return;
	this->countdown--;
	if (this->countdown <= 0) {
		this->mode = 0;
	}
}

// Address: 0x000DC1F0
// Status: matching
// The kind is read through a pointer set up ahead of the loop (add eax, 0xC before the count test).
// Looks for the part of the object collision that makes the object stop, and
// registers the collision.
void CThrowingWalker::UpdateCollision() {
	ObjectCollisionNode * collision = this->objectCollision.collision;
	int * kind = &collision->points[0].a;
	this->owner->flags &= ~0x1000000;
	UINT i = 0;
	while (i < this->objectCollision.collision->pointCnt) {
		if (*kind == 0x2C) {
			this->owner->flags |= 0x1000000;
			if (this->count > 1) {
				this->state = 4;
				if (this->mode != 0) {
					this->mode = 3;
				}
			}
			break;
		}
		i++;
	}
	g_collisionManager.PoseObject(this->collision);
	g_collisionManager.registerObjectCollisions((&this->objectCollision));
}

// Address: 0x000DC290
// Status: matching
// Both turns are limited by the member, read back behind its store: the
// first read is the stored value copied to the next scratch register, the
// second a load behind the call.
// Turns the object toward the direction by a limited angle; TRUE when it is
// within the distance of the point.
BOOL CThrowingWalker::TurnTowardPoint(int * angles, float distance, float * direction) {
	if (distance < this->params->reachDistance) {
		return TRUE;
	}
	int target[3];
	g_missionGeometry->TurnTowards(target, (D3DVECTOR *)direction, 0x8000);
	int turn = g_missionGeometry->AngleDifference(angles[1], target[1]);
	turn = max(turn, -turn);
	// the turn's speed is of a frame: it rises by this tick's share of its step, and turns by this tick's share
	if (this->turnSpeed < turn) {
		int fastest = this->params->maxTurn;
		if (turn > fastest) {
			turn = fastest;
		}
		this->turnSpeed = g_missionGeometry->MoveAngleTowards(this->turnSpeed, turn, TickWhole(TickRest(this, 150), (float)this->params->turnStep));
	} else {
		this->turnSpeed = turn;
	}
	int turned = TickWhole(TickRest(this, 151), (float)this->turnSpeed);
	angles[0] = g_missionGeometry->MoveAngleTowards(angles[0], target[0], turned);
	angles[1] = g_missionGeometry->MoveAngleTowards(angles[1], target[1], turned);
	angles[2] = 0;
	return FALSE;
}

// Address: 0x000DC360
// Status: matching
// TRUE when the player is within the height and the range of the attack.
BOOL CThrowingWalker::IsPlayerInAttackRange() {
	D3DVECTOR offset;
	vDiff(&offset, &g_missionPlayer->playerPosition, &this->owner->position);
	if (FAbs(offset.y) <= 40.0f) {
		ThrowingWalkerRecord * record = this->record;
		if (vNorm(&offset) < record->attackRange) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x000DC3D0
// Status: matching
// Makes the machine for a mission object and hands the owner its sound
// callback.
void __cdecl MakeThrowingWalker(CFlock * owner, MissionRecord * record) {
	CThrowingWalker * machine = new CThrowingWalker(owner);
	machine->owner = owner;
	machine->params = &g_shotParams;
	machine->record = &g_shotRecord;
	machine->count = record->count;
	machine->points = (WalkPoint *)record->data;
	owner->walker = machine;
	owner->first = NULL;
	owner->m_ActFlag = (eACTFLAG)(owner->m_ActFlag | 0x8010);
	owner->callback = RequestThrowingWalkerSound;
}

// Address: 0x000DC470
// Status: matching
// CThrowingWalker::`scalar_deleting_destructor', generated with the vtable.
