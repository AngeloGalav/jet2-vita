/* JSRF Decompilation: JSRF/Actor/CPathEnemy.cpp
Object 0x000C7240-0x000C941F: the class CPathEnemy (vtable 0x001CE1C8, 77 slots), an enemy of the mission that
walks along the path and picks the player up: its constructor, destructor, Exec and draw functions and the states
of slots 16 to 46. It derives from CActBase and from the path node CPathNode (vtable 0x001CE1B8) at offset
0x44; its second vtable 0x001CE1C0 (slots 0x000C6090, 0x000C9EB0) is the node's, stored over 0x001CE1B8 by the
constructor. The rest of the class is the next object (PathEnemyMotion): Airborne calls forward into it.

Order. Constructor, destructor, Exec0Default, the other Exec and draw functions, the states in the order of the
vtable (slots 36 and 38 each right behind the slot whose body it repeats), then the functions they call. The
destructor and whatever calls nothing behind it come out first; the
constructor waits for the node's constructor, which the compiler writes, and heads the rest with the scalar
deleting destructor behind it; ten states wait for the functions at the end of the file, six of them only for
the inline step along the direction; Exec0Default waits a pass more, for Bounce.

Identical bodies the linker folds: slot 17 into CFlockMember's override 0x000D47F0 (CFlockMember),
slots 27 and 38 into 0x000C7CD0, 32 and 36 into 0x000C7DB0. Slot 15 is folded into 0x000B3DE0 like the other classes.
*/

#include <string.h>
#include <math.h>
#include "CPathEnemy.hpp"
#include "CRouteWalker.hpp"
#include "../Files/Files.hpp"
#include "../Files/FileManager.hpp" // PeopleRecord
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

static void moveAhead(CPathEnemy * enemy);

// Address: 0x002162D0
// The vectors that the draw of Exec0Default transforms into 0x108, 0x114 and 0x120
static D3DVECTOR g_footOffsets[3] = { { -3.0f, 0.0f, -8.0f }, { 3.0f, 0.0f, -8.0f }, { 0.0f, 0.0f, 8.0f } };

// Address: 0x000C8680
// Status: matching
CPathEnemy::CPathEnemy(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CActBase(lpParent, ActID, Flags) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x100);
	PeopleRecord * file = (PeopleRecord *)FileGet(eFILETYPE_ENEMY, 0x12, 0, 0);
	if (file != NULL) {
		this->extraModel_MAYBE = (EnemyModel *)file->models[0];
	} else {
		this->extraModel_MAYBE = NULL;
	}
	this->flags = 0;
	memset(&this->queries[0], 0, sizeof(CollisionQuery));
	this->queries[0].mask = 0x41B;
	memset(&this->queries[1], 0, sizeof(CollisionQuery));
	this->queries[1].mask = 0x824;
	memset(&this->queries[2], 0, sizeof(CollisionQuery));
	this->tag = -1;
	this->point = -1;
	this->bodyQuery.results = NULL;
	this->tagGlowFrom_MAYBE = 0.0f;
	this->tagGlowTo_MAYBE = 0.0f;
	this->queries[5].mask = 0x41B;
	this->queries[4].mask = 0x41B;
	this->queries[3].mask = 0x41B;
	this->bodyQuery.mask1 = 2;
	this->bodyQuery.mask2 = 0x207;
	this->queries[2].mask = 0x824;
}

// Address: 0x000C7240
// Status: matching
CPathEnemy::~CPathEnemy() {
	if (this->slot >= 0) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
		if (player != NULL) {
			player->holdSlots[this->slot] = 0;
		}
	}
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->bodyQuery.collider != NULL) {
		g_collisionManager.freeCollider(this->bodyQuery.collider);
	}
	operator_delete_wrapper(this->pose1);
	operator_delete_wrapper(this->pose2);
	operator_delete_wrapper(this->blendPose);
}

// Address: 0x000C87B0
// Status: matching
// CPathEnemy::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000C9280
// Status: matching
// Runs every tick (the classes derived from it too): the states move by g_step and count on g_frame.
void CPathEnemy::Exec0Default() {
	TICK_EVERY(this);
	this->distance = vDist(&this->position, &g_missionPlayer->playerPosition);
	(this->*this->states[this->state])();
	this->UpdateAnimation();
	if (this->animation_state != 4) {
		this->AnimateIdle_MAYBE();
	}
	if (this->slot >= 0 && this->state != 0x17) {
		this->slot = -1;
	}
	if (!(this->flags & 0x2000)) {
		this->Bounce();
		// the contacts of the last tick are read by now; the list is this tick's alone (the collider's results are
		// made again every tick, and one that is not asked for again is not left to be read later)
		this->bodyQuery.results = NULL;
		PushMatrix();
		SetTranslateTransformedCoord(&this->drawPosition.x);
		RotateY(this->angles.y + 0x8000);
		if (this->state != 0x17) {
			if (this->flags & 0x2000000) {
				RotateX(this->angles.x);
				RotateZ(this->angles.z);
				TransformVertex(&this->foot0.x, &g_footOffsets[0].x);
				TransformVertex(&this->foot1.x, &g_footOffsets[1].x);
				TransformVertex(&this->foot2.x, &g_footOffsets[2].x);
			}
			this->model->Animate(this->pose1, 0.0f);
			this->UpdateCollisionQueries();
		} else {
			RotateX(this->angles.x);
			RotateZ(this->angles.z);
			this->model->Animate(this->pose1, 0.0f);
			this->AddSweepQuery();
		}
		int tag = this->tag;
		if (tag != -1 && !(this->flags & 0x1001)) {
			if ((this->flags & 0x8000) && this->distance < 100.0f) {
				g_lpTagManager.SetTagActive(tag, 1);
				g_missionGeometry->RefreshTagPosition(this->tag);
				PopMatrix();
				return;
			}
			g_lpTagManager.SetTagActive(tag, 0);
		}
		PopMatrix();
	} else {
		this->bodyQuery.results = NULL;
	}
}

// Address: 0x000C7330
// Status: matching
void CPathEnemy::Exec1Default() {
	if (this->flags & 0x2000) {
		return;
	}
	if (this->state != 0x17) {
		this->MoveToDrawPosition();
	} else {
		this->ResolveSweptSphere();
	}
	if (this->owner->flags & 0x4000) {
		if (g_missionGeometry->UpdateTag((UINT *)&this->tag, &this->tagGlowTo_MAYBE, &this->tagGlowFrom_MAYBE)) {
			this->flags = (this->flags & 0xFEDF7FFF) | 0x2000;
			this->state = 0x1A;
			this->animation_state = 0x18;
			if (this->slot >= 0) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
				if (player != NULL) {
					player->holdSlots[this->slot] = 0;
				}
				this->slot = -1;
			}
			this->owner->RunCallback(0x11, &this->position);
			this->pointHeld = 1;
		} else if (g_frame) {
			AddManagerPoint(this->owner->kind, &this->position);
		}
	}
	if (this->point != -1) {
		D3DVECTOR vertex = { 0.0f };
		PushMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		this->model->Animate(this->pose1, 0.0f);
		this->model->LoadMeshMatrix(9);
		TransformVertex(&vertex.x, &vertex.x);
		PopMatrix();
		g_pointRegistry.SetPointPosition(this->point, &vertex);
	}
}

// Address: 0x000C74B0
// Status: matching
// Three-way if/else for the flag at 0x24 reproduces the original branches. The
// call on the model is written in both branches of the 0x1000 test, with the model
// in a local: VC7 then hoists its push 0 above the alpha store and loads the model
// once before the test.
void CPathEnemy::DrawListDefault(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	switch (phase) {
	case 7:
		TransformVertex(&this->sphere.x, &this->model->secondMesh->sphere.x);
		this->m_fZ = this->sphere.z;
		break;
	case 8:
		if (this->pointHeld != 0) {
			g_missionGeometry->ReleasePoint(&this->point);
			this->pointHeld = 0;
			this->point = -1;
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		if (this->flags & 0x100) {
			this->visibility = 0;
			return;
		}
		PushMatrix();
		RotateY(this->angles.y + 0x8000);
		if ((this->flags & 0x2000000) || this->state == 0x17) {
			RotateX(this->angles.x);
			RotateZ(this->angles.z);
		}
		this->visibility = g_missionGeometry->GetVisibility(this->model, &this->sphere,
			this->walker->params->showDistance, this->walker->params->fadeDistance, this->walker->params->goneDistance);
		if (this->visibility == 0) {
			this->flags |= 0x40000;
			PopMatrix();
			return;
		}
		this->flags &= ~0x40000;
		if (this->owner->kind != 0x1C) {
			if (this->visibility == 1) {
				this->model->flags &= ~0x10;
				this->model->flags |= 0x10;
			} else if (this->visibility == 2) {
				this->model->flags &= ~0x10;
				this->model->flags |= 0x10;
			} else {
				this->model->flags &= ~0x10;
			}
		}
		if ((this->flags & 0x8000) && !(this->flags & 0x1000)) {
			g_missionGeometry->DrawTagProgress(this->tag);
		}
		this->model->alphaOverride = this->fade * this->model->alphaOverride;
		this->model->stage1AlphaOffset = this->light;
		EnemyModel * model = this->model;
		if (!(this->flags & 0x1000)) {
			model->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
			model->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
			model->Draw(this->pose1, 0.0f);
		} else {
			model->Draw(this->pose1, 0.0f);
		}
		PopMatrix();
		if (this->extraModel_MAYBE != NULL && (this->visibility == 1 || this->visibility == 2)
			&& !(this->flags & 0x2000000) && this->state != 0x17) {
			RotateY(g_missionPlayer->angle);
			g_pMGameGLInterface->SetBlendFunc(0x306, 0);
			this->extraModel_MAYBE->Draw(0, 0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
		break;
	}
}

// Address: 0x000C7720
// Status: matching
// The call on the model is written in both branches, as in DrawListDefault.
void CPathEnemy::DrawListFreezeCam(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	switch (phase) {
	case 7:
		TransformVertex(&this->sphere.x, &this->model->secondMesh->sphere.x);
		this->m_fZ = this->sphere.z;
		break;
	case 8:
		PushMatrix();
		RotateY(this->angles.y + 0x8000);
		if ((this->flags & 0x2000000) || this->state == 0x17) {
			RotateX(this->angles.x);
			RotateZ(this->angles.z);
		}
		this->visibility = g_missionGeometry->GetVisibility(this->model, &this->sphere,
			this->walker->params->showDistance, this->walker->params->fadeDistance, this->walker->params->goneDistance);
		if (this->visibility == 0) {
			PopMatrix();
			return;
		}
		if (this->visibility == 1) {
			this->model->flags &= ~0x10;
			this->model->flags |= 0x10;
		} else if (this->visibility == 2) {
			this->model->flags &= ~0x10;
			this->model->flags |= 0x10;
		} else {
			this->model->flags &= ~0x10;
		}
		this->model->alphaOverride = this->fade * this->model->alphaOverride;
		this->model->stage1AlphaOffset = this->light;
		{ extern float g_drawStep; addModOrClamp(this->file->entries[15], &this->frame, 0.5f * g_drawStep, FALSE); }
		EnemyModel * model = this->model;
		if (!(this->flags & 0x1000)) {
			model->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
			model->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
			model->Draw(this->file->entries[15], this->frame);
		} else {
			model->Draw(this->file->entries[15], this->frame);
		}
		PopMatrix();
		if (this->extraModel_MAYBE != NULL && (this->visibility == 1 || this->visibility == 2)
			&& !(this->flags & 0x2000000) && this->state != 0x17) {
			RotateY(g_missionPlayer->angle);
			g_pMGameGLInterface->SetBlendFunc(0x306, 0);
			this->extraModel_MAYBE->Draw(0, 0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
		break;
	}
}

// Address: 0x000C7910
// Status: matching
void CPathEnemy::Reset() {
	this->FaceTarget();
	this->lastPosition = this->origin;
	this->drawPosition = this->origin;
	this->position = this->origin;
	this->fallStartY = this->position.y;
	this->queries[0].results.objectResultCnt = 0;
	this->queries[0].results.stageResultCnt = 0;
	this->animationPhase = 0;
	this->blendAnimation = NULL;
	this->overlay = 0;
	this->frame = 0.0f;
	this->overlayFrame = 0.0f;
	this->blendFrame = 0.0f;
	this->secondFrame = 0.0f;
	this->angles.z = 0;
	this->angles.x = 0;
	this->state = 1;
	this->animation_state = this->lastAnimationState = 6;
	this->arriveDistance = this->walker->params->arriveDistance_MAYBE;
	this->turnSpeed = 0;
	this->fall = 0.0f;
	this->speed = 0.0f;
	this->footFall[2] = 0.0f;
	this->footFall[1] = 0.0f;
	this->footFall[0] = 0.0f;
	this->pickupSpawned = 0;
	this->counter = 0;
	this->turnTimer = 0;
	this->heldFrames = 0;
	this->slot = -1;
	memset(&this->direction, 0, sizeof(D3DVECTOR));
	memset(&this->motion, 0, sizeof(D3DVECTOR));
	this->pointHeld = 0;
	this->blinkCount = 0;
	this->fadeTime = this->fade = 1.0f;
	this->light = g_lightStack.LightValue(&this->position, -1);
}

// Folded with CFlockMember's copy (0x000D47F0), which the linker keeps.
void CPathEnemy::Start_MAYBE() {
	if (!(this->flags & 0x100)) {
		if (this->point != -1) {
			g_pointRegistry.SetPointEnabled(this->point, 1);
		}
	}
	if (this->flags & 0x10) {
		this->state = 3;
		this->animation_state = 1;
		return;
	}
	if (!(this->flags & 1)) {
		this->state = 2;
		this->animation_state = 7;
		return;
	}
	this->HandleContacts();
}

// Address: 0x000C7A70
// Status: matching
void CPathEnemy::WaitForAnimEnd() {
	if ((float)(this->animation->frames - 1) <= this->frame) {
		this->state = 3;
		this->animation_state = 0;
	}
	this->HandleContacts();
}

// Address: 0x000C7AB0
// Status: matching
void CPathEnemy::FollowPath() {
	this->WalkPath();
	if (this->speed == 0.0f && this->fall == 0.0f) {
		if (g_frame && ++this->stillFrames > 0x3C) {
			this->flags |= 0x80;
			this->stillFrames = 0;
		}
	} else {
		this->stillFrames = 0;
	}
	if (this->flags & 2) {
		this->state = 4;
		this->flags &= 0xF7FFFFFF;
		return;
	}
	this->HandleContacts();
}

// Address: 0x000C7B30
// Status: matching
void CPathEnemy::StartHop() {
	this->AimAtWanderPoint();
	this->animation_state = 2;
	this->state = 5;
	this->flags = (this->flags & 0xFFFFFFBF) | 0x2000000;
	this->counter = 0;
	this->soundHandle = this->owner->RunCallback(0xC, &this->position);
	this->MoveForward();
}

// Address: 0x000C87D0
// Status: matching
// The stores are in the order that gives the original's schedule: the speed store last. MarkGroundHit is in the next
// object: defined in this one, VC7 would know it keeps ecx and drop the
// reload of this before the call to TryPickUpPlayer.
// 0x000C5B40 is called with the owner in ecx (a __thiscall member of
// CFlock).
void CPathEnemy::Airborne() {
	this->owner->PlaySoundAt(this->soundHandle, &this->position);
	this->MoveForward();
	this->MarkGroundHit();
	if (this->flags & 4) {
		if (this->TryPickUpPlayer()) {
			return;
		}
	}
	if (this->verticalSpeed < 0.0f) {
		if (!(this->flags & 0x80)) {
			this->angles.x = 0;
			this->state = 6;
			this->animation_state = 3;
			this->flags |= 0x8000;
			this->speed = 0.0f;
			this->owner->RunCallback(0x12, &this->position);
		}
	} else if (g_frame) {
		this->counter++;
	}
}

// Address: 0x000C7B90
// Status: matching
void CPathEnemy::AwaitLanding_MAYBE() {
	if (this->flags & 0x80000000) {
		this->state = 7;
		this->animation_state = 5;
	}
}

// Address: 0x000C7BB0
// Status: matching
void CPathEnemy::GetUp_MAYBE() {
	this->drawPosition.y = this->fall * g_step + this->drawPosition.y;
	if (!(this->flags & 0x10)) {
		if (this->CanStand_MAYBE()) {
			this->animation_state = 4;
			this->flags |= 0x2000000;
			return;
		}
	}
	this->animation_state = 5;
	this->flags = (this->flags & 0xFDFFFFFF) | 0x1000000;
	if ((float)(this->animation->frames - 1) == this->frame) {
		this->state = 8;
		this->animation_state = 1;
		this->flags &= 0xFEFF7FFF;
		this->counter = 0;
	}
}

// Address: 0x000C7C70
// Status: matching
void CPathEnemy::ReturnToPath_MAYBE() {
	float distance = this->WalkPath();
	if (distance <= this->walker->params->followDistance_MAYBE || (g_frame && this->counter++ > 600)) {
		this->flags &= 0x7FFFFFFD;
		this->state = 3;
		this->counter = 0;
	}
}

// Address: 0x000C8870
// Status: matching
void CPathEnemy::FlyForwardSoft_MAYBE() {
	moveAhead(this);
	if (this->animationPhase == 2) {
		this->flags |= 0x8000;
		this->state = 0xC;
		this->counter = 0;
		this->speed = 0.0f;
	}
}

// Address: 0x000C88E0
// Status: matching
void CPathEnemy::FlyForwardHard_MAYBE() {
	moveAhead(this);
	if (this->animationPhase == 2 && !(this->flags & 0x80)) {
		this->flags |= 0x8000;
		this->state = 0xB;
		this->animation_state = 0xA;
		this->speed = 0.0f;
		if (this->pickupSpawned == 0) {
			SpawnPickupPair(&this->position, &this->direction);
			this->pickupSpawned = 1;
		}
	}
}

// Address: 0x000C7CD0
// Status: matching
void CPathEnemy::LandForward_MAYBE() {
	if (this->animationPhase == 2) {
		this->state = 0xC;
		this->counter = 0;
	}
}

// Slot 38: the body of slot 27, written behind it; the linker keeps one copy.
inline void CPathEnemy::LandLeft_MAYBE() {
	if (this->animationPhase == 2) {
		this->state = 0xC;
		this->counter = 0;
	}
}

// Address: 0x000C7CF0
// Status: matching
void CPathEnemy::PauseForward_MAYBE() {
	if (g_frame && ++this->counter > this->walker->params->stateFrames) {
		UINT flags = this->flags | 0x1000000;
		this->state = 0xD;
		this->animation_state = 0xB;
		this->flags = flags;
		this->counter = 0;
	}
}

// Address: 0x000C7D40
// Status: matching
void CPathEnemy::RecoverForward_MAYBE() {
	this->drawPosition.y = this->fall * g_step + this->drawPosition.y;
	if (this->animation_state != 0xB) {
		this->flags &= 0xFEDF7FFF;
		if (this->flags & 1) {
			this->state = 1;
			this->animation_state = 6;
		} else {
			this->state = 3;
			this->animation_state = 0;
		}
	}
	this->HandleContacts();
}

// Address: 0x000C8980
// Status: matching
void CPathEnemy::FlyBackwardSoft_MAYBE() {
	moveAhead(this);
	if (this->animationPhase == 2) {
		this->flags |= 0x8000;
		this->state = 0x11;
		this->counter = 0;
		this->speed = 0.0f;
	}
}

// Address: 0x000C89F0
// Status: matching
void CPathEnemy::FlyBackwardHard_MAYBE() {
	moveAhead(this);
	if (this->animationPhase == 2 && !(this->flags & 0x80)) {
		this->flags |= 0x8000;
		this->state = 0x10;
		this->animation_state = 0xE;
		this->speed = 0.0f;
		if (this->pickupSpawned == 0) {
			SpawnPickupPair(&this->position, &this->direction);
			this->pickupSpawned = 1;
		}
	}
}

// Address: 0x000C7DB0
// Status: matching
void CPathEnemy::LandBackward_MAYBE() {
	if (this->animationPhase == 2) {
		this->state = 0x11;
		this->counter = 0;
	}
}

// Slot 36: the body of slot 32, written behind it; the linker keeps one copy.
inline void CPathEnemy::LandRight_MAYBE() {
	if (this->animationPhase == 2) {
		this->state = 0x11;
		this->counter = 0;
	}
}

// Address: 0x000C7DD0
// Status: matching
void CPathEnemy::PauseBackward_MAYBE() {
	if (g_frame && ++this->counter > this->walker->params->stateFrames) {
		UINT flags = this->flags | 0x1000000;
		this->state = 0x12;
		this->animation_state = 0xF;
		this->flags = flags;
		this->counter = 0;
	}
}

// Address: 0x000C7E20
// Status: matching
void CPathEnemy::RecoverBackward_MAYBE() {
	this->drawPosition.y = this->fall * g_step + this->drawPosition.y;
	if (this->animation_state != 0xF) {
		this->flags &= 0xFEDF7FFF;
		if (this->flags & 1) {
			this->state = 1;
			this->animation_state = 6;
		} else {
			this->state = 3;
			this->animation_state = 0;
		}
	}
	this->HandleContacts();
}

// Address: 0x000C8A90
// Status: matching
void CPathEnemy::FlyRight_MAYBE() {
	moveAhead(this);
	if (this->animationPhase == 2 && !(this->flags & 0x80)) {
		this->flags |= 0x8000;
		this->state = 0x14;
		this->animation_state = 0x11;
		this->speed = 0.0f;
		if (this->pickupSpawned == 0) {
			SpawnPickupPair(&this->position, &this->direction);
			this->pickupSpawned = 1;
		}
	}
}

// Address: 0x000C8B30
// Status: matching
void CPathEnemy::FlyLeft_MAYBE() {
	moveAhead(this);
	if (this->animationPhase == 2 && !(this->flags & 0x80)) {
		this->flags |= 0x8000;
		this->state = 0x16;
		this->animation_state = 0x13;
		this->speed = 0.0f;
		if (this->pickupSpawned == 0) {
			SpawnPickupPair(&this->position, &this->direction);
			this->pickupSpawned = 1;
		}
	}
}

// Address: 0x000C7E90
// Status: matching
void CPathEnemy::Held_MAYBE() {
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
	// follows the skater every tick
	if (player != NULL) {
		this->drawPosition = player->holdPositions[this->slot];
	}
	if (this->animation_state == 0x14) {
		// the share of the way to the hold that is left after a frame, compounded over its ticks
		float weight = this->blendWeight;
		if (g_step != 1.0f && weight > 0.0f) {
			weight = (float)pow(weight, g_step);
		}
		float s = 1.0f - weight;
		this->drawPosition.x = this->position.x * weight + s * this->drawPosition.x;
		this->drawPosition.y = this->position.y * weight + s * this->drawPosition.y;
		this->drawPosition.z = this->position.z * weight + s * this->drawPosition.z;
		return;
	}
	// the player's move is a frame's (sampled on the 60 Hz frames): a tick adds its share
	this->alarm_MAYBE = g_missionPlayer->moveLength * g_step + this->alarm_MAYBE;
	int turn = TickWhole(TickRest(this, 3), 0x38E);
	if (g_missionPlayer->moveLength > 0.0f) {
		Angles angles = this->angles;
		g_missionGeometry->TurnTowards(&angles.x, &g_missionPlayer->moveVector, turn);
		this->angles.x = angles.x;
		this->angles.y = angles.y;
	} else {
		this->angles.x = g_missionGeometry->MoveAngleTowards(this->angles.x, 0, turn);
	}
	if (g_frame && g_missionPlayer->prevMovement != 2 && g_missionPlayer->playerMovement == 2) {
		this->dropCounter_MAYBE--;
	}
	if (!(this->alarm_MAYBE > 400.0f) && g_missionGeometry->IsPlayerReachable() && !(this->flags & 0x10) && this->dropCounter_MAYBE > 0) {
		return;
	}
	{
		D3DVECTOR vertex = { 0.0f };
		PushMatrix();
		SetTranslateTransformedCoord(&this->drawPosition.x);
		RotateY(this->angles.y + 0x8000);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		this->model->Animate(this->pose1, 0.0f);
		if (this->slot == 0) {
			this->model->LoadMeshMatrix(4);
			TransformVertex(&this->drawPosition.x, &vertex.x);
			this->state = 0x19;
		} else {
			this->model->LoadMeshMatrix(8);
			TransformVertex(&this->drawPosition.x, &vertex.x);
			this->state = 0x18;
		}
		PopMatrix();
	}
	if (player != NULL) {
		player->holdSlots[this->slot] = 0;
		if (player->boostTimer > 0) {
			this->flags |= 0x100000;
		}
	}
	this->slot = -1;
	this->flags = (this->flags & 0xFBFFFFF9) | 0x200000;
	this->fall = -0.01f;
	g_pointRegistry.SetPointEnabled(this->point, 1);
	this->queries[1].mask &= 0xFFFFFBE4;
}

// Address: 0x000C8140
// Status: matching
void CPathEnemy::DropForward_MAYBE() {
	int s = this->animation_state;
	this->drawPosition.y = this->fall * g_step + this->drawPosition.y;
	if (s == 0x14 || s == 0x15) {
		this->animation_state = 0x16;
	} else if (s != 2 && !(this->flags & 0x80)) {
		if (this->flags & 0x100000) {
			this->state = 0xC;
			this->counter = 0;
			this->flags &= 0xFFEFFFFF;
		} else {
			this->state = 0xD;
			this->animation_state = 0xB;
		}
		this->flags |= 0x8000;
	}
}

// Address: 0x000C81C0
// Status: matching
void CPathEnemy::DropBackward_MAYBE() {
	int s = this->animation_state;
	this->drawPosition.y = this->fall * g_step + this->drawPosition.y;
	if (s == 0x14 || s == 0x15) {
		this->animation_state = 0x17;
	} else if (s != 2 && !(this->flags & 0x80)) {
		if (this->flags & 0x100000) {
			this->state = 0x11;
			this->counter = 0;
			this->flags &= 0xFFEFFFFF;
		} else {
			this->state = 0x12;
			this->animation_state = 0xF;
		}
		this->flags |= 0x8000;
	}
}

// Address: 0x000C8240
// Status: matching
void CPathEnemy::Tagged_MAYBE() {
	if (this->animation_state == 0x19) {
		this->state = 0x1D;
		this->counter = 0;
		D3DVECTOR vertex;
		PushMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		RotateY(this->angles.y + 0x8000);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		this->model->Animate(this->pose1, 0.0f);
		this->model->LoadMeshMatrix(8);
		TransformVertex(&vertex.x, NULL);
		PopMatrix();
		vertex.y = this->position.y + 1.0f;
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager != NULL) {
			manager->CreateEffect(0x26, &vertex, NULL);
		}
	}
}

// Address: 0x000C8BD0
// Status: matching
void CPathEnemy::Escape_MAYBE() {
	this->AdvanceDrawPosition();
	this->state = 0x1C;
	if ((UINT)this->animation_state >= 0xC && (UINT)this->animation_state <= 0x11) {
		this->animation_state = 0x1C;
		return;
	}
	this->animation_state = 0x1A;
}

// Address: 0x000C8C10
// Status: matching
void CPathEnemy::FallAway_MAYBE() {
	this->AdvanceDrawPosition();
	if (!(this->flags & 0x80) || this->fallStartY - this->position.y > 200.0f) {
		this->flags |= 0x2000;
		this->state = 0x1D;
		this->animationPhase = 2;
		this->counter = 0;
		this->speed = 0.0f;
		this->fall = 0.0f;
		D3DVECTOR vertex;
		PushMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		RotateY(this->angles.y + 0x8000);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		this->model->Animate(this->pose1, 0.0f);
		this->model->LoadMeshMatrix(8);
		TransformVertex(&vertex.x, NULL);
		PopMatrix();
		vertex.y = this->position.y + 1.0f;
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager != NULL) {
			manager->CreateEffect(0x26, &vertex, NULL);
		}
		g_lpTagManager.RemoveTag(this->tag);
		this->tag = -1;
		this->pointHeld = 1;
	}
}

// Address: 0x000C8300
// Status: matching
// The fade is set in both arms of the step test; one store after the test
// shifts the registers of the vtable load and of SetDeleteChild's argument.
void CPathEnemy::Vanish_MAYBE() {
	if (this->fadeTime > 0.0f) {
		this->fadeTime -= 1.0f / 180.0f * g_step;
		if (this->fadeTime < 0.0f) {
			this->fadeTime = 0.0f;
		}
	}
	if (g_frame && ++this->counter >= 4) {
		this->counter = 0;
		if (this->blinkCount & 1) {
			this->fade = this->fadeTime;
		} else {
			this->fade = 0.0f;
		}
		this->blinkCount++;
		if ((UINT)this->blinkCount >= 0x2D) {
			this->RemoveFromPath();
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
			this->flags |= 0x20;
		}
	}
}

// Address: 0x000C8D30
// Status: matching
void CPathEnemy::Bounce() {
	float * bounced = TickRest(this, 4);
	if (g_frame) {
		*bounced = 0.0f;
	}
	ColliderResult * hit = this->bodyQuery.results;
	if (hit == NULL) {
		return;
	}
	for (; hit != NULL; hit = hit->next) {
		if (hit->otherType == 9) {
			goto found;
		}
	}
	return;
found:
	// thrown once a 60 Hz frame of the contact, on whichever of its ticks finds it
	if (*bounced != 0.0f) {
		return;
	}
	*bounced = 1.0f;
	D3DVECTOR * direction = &this->direction;
	D3DVECTOR forward;
	D3DVECTOR cross;
	vInverse(direction, &hit->normal);
	this->direction.y = 0.0f;
	if (this->direction.x == 0.0f && this->direction.z == 0.0f) {
		vInverse(direction, &hit->selfOffset);
	} else {
		vNormalized(direction, direction);
	}
	g_missionGeometry->DirectionFromAngles(&this->angles.x, &forward.x);
	float dot = vDot(direction, &forward);
	this->speed = 1.3888888f;
	if (dot > 0.7f) {
		this->BounceForward();
	} else if (dot < -0.7f) {
		this->BounceBackward();
	} else {
		vVecProd(&cross, &forward, direction);
		if (cross.y >= 0.0f) {
			this->BounceRight();
		} else {
			this->BounceLeft();
		}
	}
	this->speed = 1.3888888f;
	if (hit->depth < 0.0f || hit->depth > this->bodyQuery.collider->parts->sphere.w) {
		hit->depth = this->bodyQuery.collider->parts->sphere.w;
	}
	vAddProd(&this->drawPosition, direction, hit->depth + 1.0f);
	this->flags = (this->flags & 0xF8FF7FF9) | 0xA00000;
	this->queries[1].mask &= 0xFFFFFBE4;
	if (this->slot >= 0) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
		if (player != NULL) {
			player->holdSlots[this->slot] = 0;
		}
		this->slot = -1;
	}
	this->owner->RunCallback(0x10, &this->position);
	if ((UINT)++this->heldFrames >= 10) {
		this->state = 0x1B;
		this->flags |= 0x400000;
	}
}

// Address: 0x000C8F30
// Status: matching
void CPathEnemy::HandleContacts() {
	float speed = 0.0f;
	BOOL bounce = FALSE;
	D3DVECTOR forward;
	D3DVECTOR cross;
	for (ColliderResult * hit = this->bodyQuery.results; hit != NULL; hit = hit->next) {
		if (hit->otherType == 0) {
			CFlock * owner = this->owner;
			if (owner->flags & 1) {
				owner->flags |= 0x800;
			}
			g_missionGeometry->ReflectContact(&this->direction, hit, 0.1f, 1.0f);
			if (this->direction.x != 0.0f || this->direction.z != 0.0f) {
				this->direction.y = 0.0f;
				vNormalized(&this->direction, &this->direction);
				speed = g_missionPlayer->playerSpeed;
				if (speed > 25.0f / 18.0f) {
					bounce = TRUE;
					break;
				}
			}
			if (this->TryPickUpPlayer()) {
				break;
			}
			vProd(&this->direction, &hit->normal, -hit->depth);
			this->flags |= 0x80;
			this->drawPosition.x = this->drawPosition.x + this->direction.x;
			this->drawPosition.z = this->direction.z + this->drawPosition.z;
			break;
		}
		if (hit->otherType == 1) {
			vProd(&this->direction, &hit->normal, hit->depth * -0.5f);
			this->drawPosition.x = this->drawPosition.x + this->direction.x;
			this->drawPosition.z = this->direction.z + this->drawPosition.z;
		} else if (hit->otherType == 2) {
			g_missionGeometry->ReflectContact(&this->direction, hit, 0.5f, 0.5f);
			if (this->direction.x != 0.0f || this->direction.y != 0.0f || this->direction.z != 0.0f) {
				speed = vNormalizedEx(&this->direction, &this->direction);
			}
			bounce = TRUE;
			break;
		}
	}
	if (bounce) {
		g_missionGeometry->DirectionFromAngles(&this->angles.x, &forward.x);
		float dot = vDot(&this->direction, &forward);
		this->speed = speed;
		if (dot > 0.7f) {
			this->BounceForward();
		} else if (dot < -0.7f) {
			this->BounceBackward();
		} else {
			vVecProd(&cross, &forward, &this->direction);
			if (cross.y >= 0.0f) {
				this->BounceRight();
			} else {
				this->BounceLeft();
			}
		}
		if (this->speed > 2.3148148f) {
			this->speed = 2.3148148f;
		}
		g_missionGeometry->NudgeDirection(&g_missionPlayer->moveVector, &this->direction);
		this->flags = (this->flags & 0xFAFF7FBF) | 0xA00000;
		this->queries[1].mask &= 0xFFFFFBE4;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		this->model->Animate(this->pose1, 0.0f);
		this->model->LoadMeshMatrix(8);
		TransformVertex(&forward.x, NULL);
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager != NULL) {
			manager->CreateEffect(0x24, &forward, NULL);
		}
		this->model->LoadMeshMatrix(0xB);
		TransformVertex(&forward.x, NULL);
		this->owner->RunCallback(0x10, &forward);
		PopMatrix();
		return;
	}
	this->flags &= 0xFF7FFFFF;
}

// Address: 0x000C83A0
// Status: matching
void CPathEnemy::BounceForward() {
	if (this->speed < 25.0f / 18.0f) {
		this->fall = 0.46296296f;
		this->state = 9;
		this->animation_state = 8;
		this->speed = this->speed * 1.5f;
	} else {
		this->fall = 0.9259259f;
		this->state = 10;
		this->animation_state = 9;
		this->speed = this->speed + this->speed;
	}
}

// Address: 0x000C8400
// Status: matching
void CPathEnemy::BounceBackward() {
	if (this->speed < 25.0f / 18.0f) {
		this->fall = 0.46296296f;
		this->state = 0xE;
		this->animation_state = 0xC;
		this->speed = this->speed * 1.5f;
	} else {
		this->fall = 0.9259259f;
		this->state = 0xF;
		this->animation_state = 0xD;
		this->speed = this->speed + this->speed;
	}
}

// Inline: folded into 0x000B3DE0
inline void CPathEnemy::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000C8460
// Status: matching
void CPathEnemy::BounceRight() {
	this->animation_state = 0x10;
	this->state = 0x13;
	if (this->speed < 25.0f / 18.0f) {
		this->fall = 0.46296296f;
		this->speed = this->speed * 1.5f;
	} else {
		this->fall = 0.9259259f;
		this->speed = this->speed + this->speed;
	}
}

// Address: 0x000C84B0
// Status: matching
void CPathEnemy::BounceLeft() {
	this->animation_state = 0x12;
	this->state = 0x15;
	if (this->speed < 25.0f / 18.0f) {
		this->fall = 0.46296296f;
		this->speed = this->speed * 1.5f;
	} else {
		this->fall = 0.9259259f;
		this->speed = this->speed + this->speed;
	}
}

// Address: 0x000C8500
// Status: matching
BOOL CPathEnemy::TryPickUpPlayer() {
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
	if (player != NULL && g_missionGeometry->IsPlayerReachable()) {
		for (UINT i = 0; i < 3; i++) {
			if (player->holdSlots[i] == 0) {
				player->holdSlots[i] = 1;
				this->flags = (this->flags & 0xFCDF7FB9) | 0x4000000;
				this->state = 0x17;
				this->animation_state = 0x14;
				this->alarm_MAYBE = 0.0f;
				this->slot = i;
				this->dropCounter_MAYBE = 10;
				this->fall = 0.0f;
				this->speed = 0.0f;
				g_pointRegistry.SetPointEnabled(this->point, 0);
				this->queries[1].mask |= 0x41B;
				vCopy(&this->sweepTo, &this->position);
				this->sweepTo.y += this->sweepTo.w;
				return TRUE;
			}
		}
	}
	return FALSE;
}

// A step along the direction
static inline void moveAhead(CPathEnemy * enemy) {
	enemy->drawPosition.x = enemy->direction.x * enemy->speed * g_step + enemy->drawPosition.x;
	enemy->drawPosition.y = enemy->fall * g_step + enemy->drawPosition.y;
	enemy->drawPosition.z = enemy->direction.z * enemy->speed * g_step + enemy->drawPosition.z;
}

// Address: 0x000C8600
// Status: matching
void CPathEnemy::AdvanceDrawPosition() {
	if (this->flags & 0x200000) {
		moveAhead(this);
		return;
	}
	this->drawPosition.x = this->motion.x * this->speed * g_step + this->drawPosition.x;
	this->drawPosition.y = this->fall * g_step + this->drawPosition.y;
	this->drawPosition.z = this->motion.z * this->speed * g_step + this->drawPosition.z;
}
