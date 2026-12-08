/* JSRF Decompilation: JSRF/Actor/HoverMember_MAYBE.cpp
Object 0x000F4C80-0x000F6A2F: the class
CHoverMember_MAYBE (vtable 0x001CF220, 53 slots; second vtable 0x001CF214 at 0x44;
0x200 bytes), a mission object that hovers and is hit, with the sound callback
that its factory 0x000F6930 stores in the owner (0xE8). It derives from
CActBase and from the path node CPathNode at offset 0x44, like
CObjectiveTarget, and it is the base of CHiddenHoverMember_MAYBE, whose
constructor 0x000E2F60 calls 0x000F5E70 and whose vtable copies slots 1 to 34.

Slot 15 is folded into 0x000B3DE0 like in the other classes.

Exec0Default calls forward into the next object (0x000F6A30, HoverAnimations_MAYBE), which holds the slots 36 to 52; the table g_standInAnimations (51 words) is read by slot 47.
*/

#include <string.h>
#include "HoverMember_MAYBE.hpp"

#include "../Mission/SpecialFlagRecord.hpp"
#include "../Files/Files.hpp"
#include "../Files/FileManager.hpp" // PeopleRecord
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

static void moveAhead(CHoverMember_MAYBE * enemy);

extern TagData g_hoverTagData;
extern ColliderSphere g_hoverCollider;
extern D3DVECTOR g_throwEffectPlace;
extern HoverConfig g_hoverConfig;
extern HoverDelays g_hoverDelays;
// Address: 0x000F4C80
// Status: matching
// The sound for an event of the owner (the callback that MakeHoverMembers stores
// in it): the events 10 and 16 pick one of a few at random.
int __cdecl HoverEventSound(int event, D3DVECTOR * position) {
	int sound = g_missionGeometry->GetSoundGroup(3);
	int id;
	switch (event) {
	case 8:
		id = 0;
		break;
	case 10:
		id = 6 - (int)(g_missionPlayer->random->get() * -2.0f);
		break;
	case 12:
		id = 0xC;
		break;
	case 16:
		id = 0x10 - (int)(g_missionPlayer->random->get() * -3.0f);
		break;
	case 17:
		id = 0x13;
		break;
	case 18:
		id = 0x19;
		break;
	case 4:
		sound = 0x22;
		id = 4;
		break;
	case 5:
		sound = 0x22;
		id = 5;
		break;
	default:
		return -1;
	}
	if (id == -1) {
		return -1;
	}
	return g_missionPlayer->RequestSound(sound, id, position);
}

// Address: 0x000F5E70
// Status: matching
CHoverMember_MAYBE::CHoverMember_MAYBE(CFlock * lpParent, eACTID ActID, eACTFLAG Flags, HoverRecord * record)
	: CActBase(lpParent, ActID, Flags) {
	switch (lpParent->kind) {
	case 0x18: {
		EnemyFile * file = (EnemyFile *)FileGet(eFILETYPE_ENEMY, 3, 0, 0);
		this->model = (EnemyModel *)file->models[1];
		this->file = (HoverAnims *)file->animation;
		break;
	}
	case 0x19: {
		EnemyFile * file = (EnemyFile *)FileGet(eFILETYPE_ENEMY, 5, 0, 0);
		this->model = (EnemyModel *)file->models[2];
		this->file = (HoverAnims *)file->animation;
		break;
	}
	}
	this->startPosition = record->position;
	this->startHeading = record->angles.y;
	this->lastAnimState = 0;
	this->animState = 0;
	this->animPhase = 0;
	this->animation = this->file->entries[15];
	this->turnFrame = 0.0f;
	this->frame = 0.0f;
	this->turnPoseTime = 0;
	this->blendFromFrame = 0.0f;
	this->state = 0;
	this->flags = 0x101;
	this->sphere = this->model->secondMesh->sphere;
	this->currentPose = NewAnimation(this->file->entries[0], 1);
	this->secondPose = NewAnimation(this->file->entries[0], 1);
	this->savedPose = NewAnimation(this->file->entries[0], 1);
	PoseTreeAtTime(this->model->meshes, this->currentPose, 0, this->animation, 0.0f);
	memset(&this->query, 0, sizeof(CollisionQuery));
	this->query.mask = 0x41B;
	this->collider = NULL;
	this->colliderTemplate = NULL;
	this->sphereQuery.results = NULL;
	this->config = &g_hoverConfig;
	this->delays = &g_hoverDelays;
	this->tag = -1;
	this->tagGlowFrom_MAYBE = 0.0f;
	this->tagGlowTo_MAYBE = 0.0f;
	this->point = g_pointRegistry.AddMember(1, FALSE, -1, -1);
	if (this->point != -1) {
		g_pointRegistry.SetPointEnabled(this->point, FALSE);
	}
	PeopleRecord * file = (PeopleRecord *)FileGet(eFILETYPE_ENEMY, 0x12, 0, 0);
	if (file != NULL) {
		this->shadowModel_MAYBE = (EnemyModel *)file->models[0];
	} else {
		this->shadowModel_MAYBE = NULL;
	}
	this->throwSound_MAYBE = -1;
	this->hoverSound_MAYBE = -1;
}

// Address: 0x000F60C0
// Status: matching
CHoverMember_MAYBE::~CHoverMember_MAYBE() {
	this->SetSoundsPlaying(FALSE);
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->collider != NULL) {
		g_collisionManager.freeCollider(this->collider);
	}
	operator_delete_wrapper(this->currentPose);
	operator_delete_wrapper(this->secondPose);
	operator_delete_wrapper(this->savedPose);
}

// Address: 0x000F6A10
// Status: matching
// CHoverMember_MAYBE::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000F61D0
// Status: matching
// Exec0Default: runs the state, moves the sounds, draws nothing itself but
// sets up the colliders and shows the tag when the player is near.
// Runs every tick: the states move by g_step and count on g_frame.
void CHoverMember_MAYBE::Exec0Default() {
	TICK_EVERY(this);
	this->distance = vDist(&this->position, &g_missionPlayer->playerPosition);
	(this->*g_hoverStateList[this->state])();
	this->UpdateAnimation();
	PushMatrix();
	SetTranslateTransformedCoord(&this->target.x);
	RotateY(this->angles.y + 0x8000);
	this->model->Animate(this->currentPose, 0.0f);
	this->SetupCollision();
	if (this->tag != -1 && !(this->flags & 0x1001)) {
		if ((this->flags & 0x8000) && this->distance < 100.0f) {
			g_lpTagManager.SetTagActive(this->tag, TRUE);
			g_missionGeometry->RefreshTagPosition(this->tag);
			PopMatrix();
			return;
		}
		g_lpTagManager.SetTagActive(this->tag, FALSE);
	}
	PopMatrix();
}

// Address: 0x000F62B0
// Status: matching
void CHoverMember_MAYBE::Exec1Default() {
	this->MoveAlongGround();
	this->position = this->target;
	if (!(this->flags & 0x2000)) {
		if (g_missionGeometry->UpdateTag((UINT *)&this->tag, &this->tagGlowTo_MAYBE, &this->tagGlowFrom_MAYBE)) {
			this->flags &= 0xFEDF7FFF;
			this->flags |= 0x2000;
			this->state = 0xF;
			this->animState = 0xB;
			this->RemoveFromPath();
			this->counter = 0;
			this->pointHeld = 1;
			this->owner->RunCallback(0x11, &this->position);
		} else if (g_frame) {
			AddManagerPoint(this->owner->kind, &this->position);
		}
		if (this->point != -1) {
			PushMatrix();
			SetTranslateTransformedCoord(&this->position.x);
			this->model->Animate(this->currentPose, 0.0f);
			this->model->LoadMeshMatrix(9);
			D3DVECTOR vertex;
			TransformVertex(&vertex.x, NULL);
			PopMatrix();
			g_pointRegistry.SetPointPosition(this->point, &vertex);
		}
	}
}

// Address: 0x000F4DD0
// Status: matching
// Draw of the passes 7 (the sort key) and 8 (the model), as in
// CPathEnemy::DrawListDefault. The call on the model is written in both
// branches of the 0x1000 test, with the model in a local.
void CHoverMember_MAYBE::DrawListDefault(unsigned phase) {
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
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		if (this->flags & 0x100) {
			this->visibility = 0;
			return;
		}
		PushMatrix();
		RotateY(this->angles.y + 0x8000);
		this->visibility = g_missionGeometry->GetVisibility(this->model, &this->sphere,
			this->config->fadeStart, this->config->fadeEnd, this->config->hideDistance_MAYBE);
		if (this->visibility == 0) {
			this->flags |= 0x40000;
			PopMatrix();
			return;
		}
		this->flags &= ~0x40000;
		if (this->visibility == 1) {
			this->model->flags &= ~0x10;
			this->model->flags |= 0x10;
		} else if (this->visibility == 2) {
			this->model->flags &= ~0x10;
			this->model->flags |= 0x10;
		} else {
			this->model->flags &= ~0x10;
		}
		this->model->alphaOverride = this->drawFade_MAYBE * this->model->alphaOverride;
		this->model->stage1AlphaOffset = this->light;
		EnemyModel * model = this->model;
		if (!(this->flags & 0x1000)) {
			model->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
			model->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
			model->Draw(this->currentPose, 0.0f);
			if (this->flags & 0x8000) {
				g_missionGeometry->DrawTagProgress(this->tag);
			}
		} else {
			model->Draw(this->currentPose, 0.0f);
		}
		PopMatrix();
		if (this->shadowModel_MAYBE != NULL && (this->visibility == 1 || this->visibility == 2)) {
			RotateY(g_missionPlayer->angle);
			g_pMGameGLInterface->SetBlendFunc(0x306, 0);
			this->shadowModel_MAYBE->Draw(0, 0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
		break;
	}
}

// Address: 0x000F4FF0
// Status: matching
// The same draw without the hide flags, with an animation that runs on.
void CHoverMember_MAYBE::DrawListFreezeCam(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	switch (phase) {
	case 7:
		TransformVertex(&this->sphere.x, &this->model->secondMesh->sphere.x);
		this->m_fZ = this->sphere.z;
		break;
	case 8:
		PushMatrix();
		RotateY(this->angles.y + 0x8000);
		this->visibility = g_missionGeometry->GetVisibility(this->model, &this->sphere,
			this->config->fadeStart, this->config->fadeEnd, this->config->hideDistance_MAYBE);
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
		this->model->alphaOverride = this->drawFade_MAYBE * this->model->alphaOverride;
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
		if (this->shadowModel_MAYBE != NULL && (this->visibility == 1 || this->visibility == 2)) {
			RotateY(g_missionPlayer->angle);
			g_pMGameGLInterface->SetBlendFunc(0x306, 0);
			this->shadowModel_MAYBE->Draw(0, 0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
		break;
	}
}

// Inline: folded into 0x000B3DE0 (slot 15, inherited; the vtable needs a copy)
inline void CHoverMember_MAYBE::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000F51A0
// Status: matching
// Slot 16: puts the object at the place it starts and registers its tag and
// its collider.
void CHoverMember_MAYBE::State0() {
	if (this->owner->flags & 0x4000) {
		this->tag = g_lpTagManager.registerTag_MAYBE(&g_hoverTagData, -1, -1, TRUE, 0.5f, 1, this->m_ActID, -1);
		g_lpTagManager.SetTagActive(this->tag, FALSE);
	}
	this->target = this->startPosition;
	this->position = this->startPosition;
	this->angles.y = this->startHeading;
	this->angles.z = 0;
	this->angles.x = 0;
	this->state = 1;
	this->lastAnimState = 0;
	this->animState = 0;
	this->animPhase = 0;
	this->blendFrom = NULL;
	this->turnAnim = NULL;
	this->frame = 0.0f;
	this->turnPoseTime = 0;
	this->blendFromFrame = 0.0f;
	this->turnFrame = 0.0f;
	this->fall = 0.0f;
	this->speed = 0.0f;
	this->pickupSpawned = 0;
	this->counter = 0;
	memset(&this->moveDirection, 0, sizeof(D3DVECTOR));
	memset(&this->step, 0, sizeof(D3DVECTOR));
	this->pointHeld = 0;
	this->fadeStep = 0;
	this->drawFade_MAYBE = 1.0f;
	this->fadeLevel = 1.0f;
	this->collider = g_collisionManager.createColliderSphere(&g_hoverCollider);
	this->colliderTemplate = &g_hoverCollider;
	this->sphereQuery.collider = this->collider;
	this->sphereQuery.mask1 = 2;
	this->sphereQuery.mask2 = 1;
	this->light = g_lightStack.LightValue(&this->position, -1);
}

// Address: 0x000F5310
// Status: matching
// Slot 17: back to rest once the hidden object is out of reach.
void CHoverMember_MAYBE::State1() {
	if (this->flags & 0x100) {
		if (!g_missionGeometry->IsSphereInView_MAYBE(&this->sphere, this->config->hideDistance_MAYBE)) {
			this->flags &= ~0x101;
			if (this->point != -1) {
				g_pointRegistry.SetPointEnabled(this->point, TRUE);
			}
			this->state = 2;
			this->animState = 0;
		}
	}
}

// Address: 0x000F5380
// Status: matching
// Slot 18: rest; the player comes within 150.
void CHoverMember_MAYBE::State2() {
	if (DistanceXZ(&this->position.x, &g_missionPlayer->playerPosition.x) <= 150.0f) {
		this->state = 3;
		this->animState = 1;
		this->owner->RunCallback(10, &this->position);
	}
	this->BounceOffStage();
}

// Address: 0x000F53E0
// Status: matching
// Slot 19: at the end of the animation, picks the state by the distance of
// the player.
void CHoverMember_MAYBE::State3() {
	if ((float)this->animation->frames - 1.0f <= this->frame) {
		this->counter = this->delays->firstThrowFrames;
		float distance = DistanceXZ(&this->position.x, &g_missionPlayer->playerPosition.x);
		if (distance <= 100.0f) {
			this->state = 5;
			this->animState = 3;
			this->owner->RunCallback(0xC, &this->position);
		} else if (distance <= 150.0f) {
			this->state = 4;
			this->animState = 2;
			this->owner->RunCallback(0xC, &this->position);
		} else {
			this->state = 6;
			this->animState = 4;
		}
	}
	this->BounceOffStage();
}

// Address: 0x000F63E0
// Status: matching
void CHoverMember_MAYBE::State4() {
	if (g_frame) {
		this->counter--;
		if (this->counter <= 0) {
			this->ThrowFromModel(FALSE);
			this->counter = this->delays->throwInterval;
		}
	}
	this->SetSoundsPlaying(TRUE);
	float distance = DistanceXZ(&this->position.x, &g_missionPlayer->playerPosition.x);
	if (distance <= 100.0f) {
		this->state = 5;
		this->animState = 3;
	} else if (distance > 150.0f) {
		this->state = 6;
		this->animState = 4;
	}
	this->BounceOffStage();
}

// Address: 0x000F6480
// Status: matching
void CHoverMember_MAYBE::State5() {
	this->TurnTowardPlayer();
	if (g_frame) {
		this->counter--;
		if (this->counter <= 0) {
			this->ThrowFromModel(TRUE);
			this->counter = this->delays->throwInterval;
		}
	}
	this->SetSoundsPlaying(TRUE);
	if (DistanceXZ(&this->position.x, &g_missionPlayer->playerPosition.x) > 150.0f) {
		this->state = 6;
		this->animState = 4;
	}
	this->BounceOffStage();
}

// Address: 0x000F6500
// Status: matching
void CHoverMember_MAYBE::State6() {
	this->SetSoundsPlaying(FALSE);
	if (this->animState != 4) {
		this->state = 2;
		this->animState = 0;
	}
	this->BounceOffStage();
}

// Address: 0x000F54C0
// Status: matching
// Slot 23: counts the frames of the state 7.
void CHoverMember_MAYBE::State7() {
	if (!g_frame) {
		return;
	}
	this->counter++;
	if (this->counter > this->config->hitFrames) {
		this->state = 8;
		this->animState = 5;
		this->flags |= 0x1000000;
		this->counter = 0;
	}
}

// Address: 0x000F5510
// Status: matching
// Slot 24
void CHoverMember_MAYBE::State8() {
	this->target.y = this->fall * g_step + this->target.y;
	if (this->animState != 5) {
		this->flags &= 0xFEDF7FFF;
		this->state = 2;
		this->animState = 0;
	}
	this->BounceOffStage();
}

// Address: 0x000F5550
// Status: matching
// Slot 25: as slot 23 for the state 9.
void CHoverMember_MAYBE::State9() {
	if (!g_frame) {
		return;
	}
	this->counter++;
	if (this->counter > this->config->hitFrames) {
		this->state = 10;
		this->animState = 6;
		this->flags |= 0x1000000;
		this->counter = 0;
	}
}

// Address: 0x000F55A0
// Status: matching
// Slot 26: as slot 24 for the animation 6.
void CHoverMember_MAYBE::State10() {
	this->target.y = this->fall * g_step + this->target.y;
	if (this->animState != 6) {
		this->flags &= 0xFEDF7FFF;
		this->state = 2;
		this->animState = 0;
	}
	this->BounceOffStage();
}

// Address: 0x000F6580
// Status: matching
void CHoverMember_MAYBE::State11() {
	moveAhead(this);
	if (this->animPhase == 2 && !(this->flags & 0x80)) {
		this->flags |= 0x8000;
		this->state = 0xC;
		this->animState = 8;
		this->speed = 0.0f;
		if (this->pickupSpawned == 0) {
			SpawnPickupPair(&this->position, &this->moveDirection);
			this->pickupSpawned = 1;
		}
	}
}

// Address: 0x000F55E0
// Status: matching
// Slot 28
void CHoverMember_MAYBE::State12() {
	if (this->animPhase == 2) {
		this->state = 9;
		this->counter = 0;
	}
}

// Address: 0x000F6620
// Status: matching
void CHoverMember_MAYBE::State13() {
	moveAhead(this);
	if (this->animPhase == 2 && !(this->flags & 0x80)) {
		this->flags |= 0x8000;
		this->state = 0xE;
		this->animState = 10;
		this->speed = 0.0f;
		if (this->pickupSpawned == 0) {
			SpawnPickupPair(&this->position, &this->moveDirection);
			this->pickupSpawned = 1;
		}
	}
}

// Address: 0x000F5600
// Status: matching
// Slot 30
void CHoverMember_MAYBE::State14() {
	if (this->animPhase == 2) {
		this->state = 7;
		this->counter = 0;
	}
}

// Address: 0x000F5620
// Status: matching
// Slot 31
void CHoverMember_MAYBE::State15() {
	if (this->animState == 0xC) {
		this->state = 0x12;
	}
}

// Address: 0x000F66C0
// Status: matching
void CHoverMember_MAYBE::State16() {
	this->AdvanceTarget();
	this->state = 0x11;
	if ((UINT)this->animState >= 6 && (UINT)this->animState <= 8) {
		this->animState = 0xF;
	} else {
		this->animState = 0xD;
	}
}

// Address: 0x000F6700
// Status: matching
// Slot 33
void CHoverMember_MAYBE::State17() {
	this->AdvanceTarget();
	if (!(this->flags & 0x80) || this->fallStartY - this->position.y > 200.0f) {
		this->flags |= 0x2000;
		this->state = 0x12;
		this->animPhase = 2;
		this->RemoveFromPath();
		this->counter = 0;
		this->pointHeld = 1;
	}
}

// Address: 0x000F5640
// Status: matching
// Slot 34: fades the object out and deletes it after 44 steps of 4 frames.
void CHoverMember_MAYBE::State18() {
	if (this->fadeLevel > 0.0f) {
		this->fadeLevel = this->fadeLevel - 0.0055555557f * g_step;
		if (this->fadeLevel < 0.0f) {
			this->fadeLevel = 0.0f;
		}
	}
	if (!g_frame) {
		return;
	}
	this->counter++;
	if (this->counter >= 4) {
		this->counter = 0;
		if (this->fadeStep & 1) {
			this->drawFade_MAYBE = this->fadeLevel;
		} else {
			this->drawFade_MAYBE = 0.0f;
		}
		this->fadeStep++;
		if (this->fadeStep >= 0x2D) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
			this->flags |= 0x20;
			g_missionGeometry->ShowTextOverlay();
		}
	}
}

// Address: 0x000F6770
// Status: matching
// Slot 35, which the states tail-call: bounces off the first contact with the
// stage that the collider has (the player has to be running fast enough),
// turns to the new direction and starts the hit effects and sounds; with
// nothing to bounce off it clears the bit 0x800000 of the flags.
void CHoverMember_MAYBE::BounceOffStage() {
	for (ColliderResult * hit = this->sphereQuery.results; hit != NULL; hit = hit->next) {
		if (hit->otherType == 0) {
			g_missionGeometry->ReflectContact(&this->moveDirection, hit, 0.0f, 1.0f);
			if (this->moveDirection.x != 0.0f || this->moveDirection.z != 0.0f) {
				this->moveDirection.y = 0.0f;
				vNormalized(&this->moveDirection, &this->moveDirection);
				if (g_missionPlayer->playerSpeed > 1.3888888f) {
					this->owner->speed = 0;
					D3DVECTOR vertex;
					vVecProd(&vertex, &this->step, &this->moveDirection);
					if (vertex.y >= 0.0f) {
						this->StartLaunch();
					} else {
						this->StartHighLaunch();
					}
					this->flags = (this->flags & 0xFCFF7FFF) | 0xA00000;
					PushIdentityMatrix();
					SetTranslateTransformedCoord(&this->position.x);
					this->model->Animate(this->currentPose, 0.0f);
					this->model->LoadMeshMatrix(9);
					TransformVertex(&vertex.x, NULL);
					CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (effects != NULL) {
						effects->CreateEffect(0x24, &vertex, NULL);
					}
					this->owner->RunCallback(0x10, &vertex);
					PopMatrix();
					this->SetSoundsPlaying(FALSE);
					return;
				}
			}
			break;
		}
	}
	this->flags &= 0xFF7FFFFF;
}

// Address: 0x000F56F0
// Status: matching
// Turns the heading towards the player, by the step of the numbers.
void CHoverMember_MAYBE::TurnTowardPlayer() {
	this->turnStartHeading = this->angles.y;
	D3DVECTOR direction;
	vDiff(&direction, &g_missionPlayer->playerPosition, &this->position);
	Angles angles = this->angles;
	g_missionGeometry->TurnTowards(&angles.x, &direction, TickWhole(TickRest(this, 0), (float)this->config->turnStep));
	this->angles.y = angles.y;
}

// Address: 0x000F5760
// Status: matching
// Makes the effects of a throw at the place of the model that the animation
// has moved to: a hit effect and a sound of the owner.
void CHoverMember_MAYBE::ThrowFromModel(BOOL aimAtPlayer) {
	D3DVECTOR direction = { 0.0f, -1.0f, 0.0f };
	D3DVECTOR point;
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->angles.y + 0x8000);
	this->model->Animate(this->currentPose, 0.0f);
	this->model->LoadMeshMatrix(0xF);
	TransformVertex(&point.x, &g_throwEffectPlace.x);
	TransformNormal(&direction.x, &direction.x);
	PopMatrix();
	if (aimAtPlayer) {
		D3DVECTOR player = g_missionPlayer->olderPositionCopy;
		player.y += 5.0f;
		vSub(&player, &point);
		direction.y = player.y / FSqrt(player.x * player.x + player.z * player.z);
	}
	SpawnThrownObject(NULL, &point, &direction, 0);
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->CreateEffect(0x1D, &point, NULL);
	}
}

// Address: 0x000F5890
// Status: matching
void CHoverMember_MAYBE::StartLaunch() {
	this->animState = 7;
	this->state = 0xB;
	if (this->speed < 1.3888888f) {
		this->fall = 0.46296296f;
		this->speed = this->speed * 1.5f;
	} else {
		this->fall = 0.9259259f;
		this->speed = this->speed + this->speed;
	}
}

// Address: 0x000F58E0
// Status: matching
void CHoverMember_MAYBE::StartHighLaunch() {
	this->animState = 9;
	this->state = 0xD;
	if (this->speed < 1.3888888f) {
		this->fall = 0.46296296f;
		this->speed = this->speed * 1.5f;
	} else {
		this->fall = 0.9259259f;
		this->speed = this->speed + this->speed;
	}
}

// A step along the direction
static inline void moveAhead(CHoverMember_MAYBE * enemy) {
	enemy->target.x = enemy->moveDirection.x * enemy->speed * g_step + enemy->target.x;
	enemy->target.y = enemy->fall * g_step + enemy->target.y;
	enemy->target.z = enemy->moveDirection.z * enemy->speed * g_step + enemy->target.z;
}

// Address: 0x000F5930
// Status: matching
// Moves the end point by the step of the move (flag 0x200000: by the other
// vector) and the fall.
void CHoverMember_MAYBE::AdvanceTarget() {
	if (this->flags & 0x200000) {
		moveAhead(this);
		return;
	}
	this->target.x = this->step.x * this->speed * g_step + this->target.x;
	this->target.y = this->fall * g_step + this->target.y;
	this->target.z = this->step.z * this->speed * g_step + this->target.z;
}

// Address: 0x000F59B0
// Status: matching
// Moves the object along the ground: looks for stage geometry from the
// position to the end point and falls when there is none.
void CHoverMember_MAYBE::MoveAlongGround() {
	if (this->flags & 0x2000100) {
		return;
	}
	this->flags &= ~0x200;
	if (!(this->flags & 0x80) && this->speed == 0.0f && this->fall == 0.0f) {
		return;
	}
	SegmentHits out;
	D3DVECTOR from;
	D3DVECTOR to;
	void * hit;
	if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt > 0) {
		from = this->position;
		from.y += 3.0f;
		to = this->target;
		if (!(this->flags & 0x200000)) {
			to.y -= 1.0f;
		}
		if (g_collisionManager.TraceSegment(&this->query.results, &from, &to, &out, 0xFFFF, -1)) {
			if (g_collisionManager.NearestContact(&out, &hit) == 0) {
				this->flags &= ~0x4000000;
				this->target = ((SegmentStageHit *)hit)->point;
			} else {
				this->flags |= 0x4000000;
				this->target = ((SegmentObjectHit *)hit)->point;
			}
			vDiff(&this->step, &this->target, &this->position);
			if (g_step != 1.0f) {
				// the move of a frame at this rate: the states read it as a speed
				vProd(&this->step, &this->step, 1.0f / g_step);
			}
			if (!(this->flags & 0x200000)) {
				this->fall = this->step.y;
			}
			this->flags &= ~0x80;
			return;
		}
	}
	if (!(this->flags & 0x200000) && this->fall > 0.0f) {
		this->fall = 0.0f;
	}
	this->fall = this->fall - this->config->fallAccel * g_step;
	float limit = -this->config->fallLimit;
	if (this->fall < limit) {
		this->fall = limit;
	}
	this->angles.x = 0;
	if (this->flags & 0x80) {
		if (!(this->flags & 0x400000) && 30.0f < this->fallStartY - this->target.y) {
			this->state = 0x10;
			this->flags |= 0x400000;
		}
	} else {
		this->flags |= 0x80;
		this->fallStartY = this->target.y;
	}
}

// Address: 0x000F5C00
// Status: matching
// Sets up the collider of the object (when the player is near) and the query
// of the ground under the move.
void CHoverMember_MAYBE::SetupCollision() {
	if (this->flags & 0x2000100) {
		this->query.results.objectResultCnt = 0;
		this->query.results.stageResultCnt = 0;
		this->sphereQuery.results = NULL;
		return;
	}
	if (this->distance < 80.0f && ((this->flags & 0x1000000) || !(this->flags & 0x200000))) {
		g_collisionManager.setupSphereCollider(this->collider, this->colliderTemplate);
		g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
	} else {
		if (this->distance < 100.0f) {
			g_collisionManager.setupSphereCollider(this->collider, this->colliderTemplate);
		}
		this->sphereQuery.results = NULL;
	}
	if (!(this->flags & 0x80) && this->speed == 0.0f && this->fall == 0.0f) {
		this->query.results.objectResultCnt = 0;
		this->query.results.stageResultCnt = 0;
		return;
	}
	D3DVECTOR points[2];
	points[0] = this->position;
	points[0].y += 3.0f;
	points[1] = this->target;
	points[1].y -= 1.0f;
	g_collisionManager.PointsBounds(&this->query.bounds, points, 2);
	g_collisionManager.addQuery(&this->query, -1);
}

// Address: 0x000F5D70
// Status: matching
// Starts (or moves) the two sounds of the object at its position, or stops them.
inline void CHoverMember_MAYBE::SetSoundsPlaying(BOOL playing) {
	if (playing) {
		if (this->owner->IsSoundHandlePlaying(this->hoverSound_MAYBE)) {
			this->owner->PlaySoundAt(this->hoverSound_MAYBE, &this->position);
		} else if (g_frame) {
			this->hoverSound_MAYBE = this->owner->RunCallback(4, &this->position);
		}
		if (this->owner->IsSoundHandlePlaying(this->throwSound_MAYBE)) {
			this->owner->PlaySoundAt(this->throwSound_MAYBE, &this->position);
		} else if (g_frame) {
			this->throwSound_MAYBE = this->owner->RunCallback(5, &this->position);
		}
	} else {
		if (this->owner->IsSoundHandlePlaying(this->hoverSound_MAYBE)) {
			this->owner->StopSoundHandle(&this->hoverSound_MAYBE);
		}
		if (this->owner->IsSoundHandlePlaying(this->throwSound_MAYBE)) {
			this->owner->StopSoundHandle(&this->throwSound_MAYBE);
		}
	}
}

// Address: 0x000F6930
// Status: matching
// Makes an object for each record of the mission object and hands the owner
// the sound callback.
void __cdecl MakeHoverMembers(CFlock * owner, HoverRecords * record) {
	HoverRecord * entry = record->records;
	CPathNode * prev = NULL;
	for (UINT i = 0; i < record->count; i++, entry++) {
		CHoverMember_MAYBE * member = new CHoverMember_MAYBE(owner, (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOBJECT_MIN, eACTID_MISSIONOBJECT_MAX), (eACTFLAG)0x100, entry);
		member->AddToPath(prev, owner, i);
		prev = member;
	}
	owner->callback = HoverEventSound;
}

// Address: 0x0018C5B0
// Status: matching
// Symbol: _$E1
// Address: 0x00258800
HoverState g_hoverStateList[19] = {
	&CHoverMember_MAYBE::State0, &CHoverMember_MAYBE::State1, &CHoverMember_MAYBE::State2,
	&CHoverMember_MAYBE::State3, &CHoverMember_MAYBE::State4, &CHoverMember_MAYBE::State5,
	&CHoverMember_MAYBE::State6, &CHoverMember_MAYBE::State7, &CHoverMember_MAYBE::State8,
	&CHoverMember_MAYBE::State9, &CHoverMember_MAYBE::State10, &CHoverMember_MAYBE::State11,
	&CHoverMember_MAYBE::State12, &CHoverMember_MAYBE::State13, &CHoverMember_MAYBE::State14,
	&CHoverMember_MAYBE::State15, &CHoverMember_MAYBE::State16, &CHoverMember_MAYBE::State17,
	&CHoverMember_MAYBE::State18,
};

// Address: 0x0018C6F0
// Status: matching
// Symbol: _$E3
// Address: 0x00258778
HoverState g_hoverAnimationStates[17] = {
	&CHoverMember_MAYBE::AnimationState0, &CHoverMember_MAYBE::AnimationState1, &CHoverMember_MAYBE::AnimationState2,
	&CHoverMember_MAYBE::AnimationState3, &CHoverMember_MAYBE::AnimationState4, &CHoverMember_MAYBE::AnimationState5,
	&CHoverMember_MAYBE::AnimationState6, &CHoverMember_MAYBE::AnimationState7, &CHoverMember_MAYBE::AnimationState8,
	&CHoverMember_MAYBE::AnimationState9, &CHoverMember_MAYBE::AnimationState10, &CHoverMember_MAYBE::AnimationState11,
	&CHoverMember_MAYBE::AnimationState12, &CHoverMember_MAYBE::AnimationState13, &CHoverMember_MAYBE::AnimationState14,
	&CHoverMember_MAYBE::AnimationState15, &CHoverMember_MAYBE::AnimationState16,
};
