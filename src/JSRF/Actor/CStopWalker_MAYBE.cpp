/* JSRF Decompilation: JSRF/Actor/CStopWalker_MAYBE.cpp
Object 0x000D7CF0-0x000DA1DF: the state machine CStopWalker_MAYBE (vtable 0x001CE63C, 0x1D0
bytes) of a mission object that follows a list of points, the sound callback
that its factory 0x000D9390 stores in the owner, and the factory.


Order. This file is the object up to 0x000D97CF; the functions from
0x000D97D0 on are the next one (StopWalkerAnimation.cpp): slot 0 calls forward into
them without having waited. The scalar deleting destructor waits for the
destructor, defined behind the constructor, and the six state functions behind
it are defined ahead of PushOutOfContact, which they call, so they wait too.
*/

#include <string.h>
#include "CStopWalker_MAYBE.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"


extern RouteState g_routeStates[12];

// The mark of the tag and the tag that the machine registers
// Address: 0x002171B8
static TagMarkSource g_routeTagMark = {
	{ {
		{ -30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, 30.0f },
		{ -30.0f, -40.0f, 30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ -30.0f, 40.0f, -30.0f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 0.0f, 24.06456f, 0.015944f },
	{ 0.0f, 14.56456f, 0.015944f }
};

// Address: 0x00217260
static TagData g_routeTag = {
	{ {
		{ -30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, 30.0f },
		{ -30.0f, -40.0f, 30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ -30.0f, 40.0f, -30.0f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 0.0f, 24.06456f, 0.015944f },
	{ { &g_routeTagMark }, 1 },
	eTAGTYPE_SS, 0, { 0 }, { 0 }, { 0 }
};

// The sphere of the collider: two parts of radius 4 and a bound of 9
// Address: 0x00217318
static ColliderSpherePart g_routeSphereParts[2] = {
	{ { 0.0f, 14.0f, 0.0f, 4.0f }, { 0.0f, 0.0f, 0.0f }, 1, 10 },
	{ { 0.0f, 4.0f, 0.0f, 4.0f }, { 0.0f, 0.0f, 0.0f }, 1, 10 }
};
// Address: 0x00217360
static ColliderSphere g_routeSphere = { g_routeSphereParts, 2, { 0.0f, 9.0f, 0.0f, 9.0f } };

// Address: 0x00217378
RouteState g_routeStates[12] = {
	&CStopWalker_MAYBE::State0, &CStopWalker_MAYBE::State1, &CStopWalker_MAYBE::State2, &CStopWalker_MAYBE::State3,
	&CStopWalker_MAYBE::State4, &CStopWalker_MAYBE::State5, &CStopWalker_MAYBE::State6, &CStopWalker_MAYBE::State7,
	&CStopWalker_MAYBE::State8, &CStopWalker_MAYBE::State9, &CStopWalker_MAYBE::State10, &CStopWalker_MAYBE::State11
};

// The vectors that LocateMeshPoint transforms (a normal and a point of the model)
// Address: 0x002173A8
static D3DVECTOR g_downNormal = { 0.0f, -1.0f, 0.0f };
// Address: 0x002173B4
static D3DVECTOR g_trailStartOffset = { 0.17f, -6.5f, -1.07f };

// Address: 0x000D7CF0
// Status: matching
// The sound for an event of the owner (the callback that MakeAnimMachine stores in
// it): the events 9, 10, 12, 14 and 16 pick one of a few at random. Every case sets
// the kind and the test is `kind != -1`, as RequestBounceSound.
int __cdecl PlayEventSound(int event, D3DVECTOR * soundPosition) {
	D3DVECTOR * position = soundPosition;
	int sound = g_missionGeometry->GetSoundGroup(10);
	int kind;
	switch (event) {
	case 0:
		sound = 0x22;
	case 8:
		kind = 0;
		break;
	case 1:
		sound = 0x22;
		kind = 1;
		break;
	case 2:
		sound = 0x22;
		kind = 2;
		break;
	case 10:
		kind = 1 - (int)(g_missionPlayer->random->get() * -2.0f);
		break;
	case 12:
		kind = 3 - (int)(g_missionPlayer->random->get() * -2.0f);
		break;
	case 14:
		kind = 5 - (int)(g_missionPlayer->random->get() * -2.0f);
		break;
	case 15:
		kind = 7;
		break;
	case 9:
		kind = 8 - (int)(g_missionPlayer->random->get() * -2.0f);
		break;
	case 16:
		kind = 10 - (int)(g_missionPlayer->random->get() * -2.0f);
		break;
	case 17:
		kind = 12;
		break;
	case 25:
		kind = 13;
		break;
	case 26:
		kind = 14;
		break;
	default:
		kind = -1;
		break;
	}
	if (kind != -1) {
		return g_missionPlayer->RequestSound(sound, kind, position);
	}
	return -1;
}

// Address: 0x000D7EC0
// Status: matching
void CStopWalker_MAYBE::Draw(unsigned phase) {
	SetTranslateTransformedCoord(&this->owner->position.x);
	switch (phase) {
	case 7:
		TransformVertex(&this->vertex.x, &this->models[0]->secondMesh->sphere.x);
		this->owner->m_fZ = this->vertex.z;
		break;
	case 8:
		if (this->pointHeld != 0) {
			g_missionGeometry->ReleasePoint(&this->point);
			this->pointHeld = 0;
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		EnemyModel * model = this->models[0];
		PushMatrix();
		RotateY(this->owner->angles.y + 0x8000);
		this->fade = g_missionGeometry->GetVisibility(model, &this->vertex, 100.0f, 500.0f, 700.0f);
		if (this->fade == 0) {
			PopMatrix();
			return;
		}
		if (this->fade == 1) {
			model->flags |= 0x10;
			this->models[this->index]->flags &= ~0x10;
			this->models[this->index]->flags |= 0x10;
		} else if (this->fade == 2) {
			model->flags |= 0x10;
			this->models[this->index]->flags &= ~0x10;
			this->models[this->index]->flags |= 0x10;
		} else {
			model->flags &= ~0x10;
			this->models[this->index]->flags &= ~0x10;
		}
		if (this->owner->flags & 0x8000) {
			g_missionGeometry->DrawTagProgress(this->tag);
		}
		model->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
		model->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
		model->alphaOverride = this->fadeAlpha * model->alphaOverride;
		model->stage1AlphaOffset = this->light;
		model->Draw(this->pose1, 0.0f);
		this->models[this->index]->alphaOverride = model->alphaOverride;
		this->models[this->index]->stage1AlphaOffset = this->light;
		this->models[this->index]->DrawAt(model);
		PopMatrix();
		if (this->overlay != NULL && (this->fade == 2 || this->fade == 1)) {
			g_pMGameGLInterface->SetBlendFunc(0x306, 0);
			RotateY(g_missionPlayer->angle);
			this->overlay->Draw(0, 0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
		break;
	}
}

// Address: 0x000D8130
// Status: matching
void CStopWalker_MAYBE::DrawEvent_MAYBE(unsigned phase) {
	SetTranslateTransformedCoord(&this->owner->position.x);
	switch (phase) {
	case 7:
		TransformVertex(&this->vertex.x, &this->models[0]->secondMesh->sphere.x);
		this->owner->m_fZ = this->vertex.z;
		break;
	case 8:
		EnemyModel * model = this->models[0];
		PushMatrix();
		RotateY(this->owner->angles.y + 0x8000);
		this->fade = g_missionGeometry->GetVisibility(model, &this->vertex, 100.0f, 500.0f, 700.0f);
		if (this->fade == 0) {
			PopMatrix();
			return;
		}
		if (this->fade == 1) {
			model->flags |= 0x10;
			this->models[this->index]->flags &= ~0x10;
			this->models[this->index]->flags |= 0x10;
		} else if (this->fade == 2) {
			model->flags |= 0x10;
			this->models[this->index]->flags &= ~0x10;
			this->models[this->index]->flags |= 0x10;
		} else {
			model->flags &= ~0x10;
			this->models[this->index]->flags &= ~0x10;
		}
		model->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
		model->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
		model->alphaOverride = this->fadeAlpha * model->alphaOverride;
		model->stage1AlphaOffset = this->light;
		model->Draw(0, 0);
		this->models[this->index]->alphaOverride = model->alphaOverride;
		this->models[this->index]->stage1AlphaOffset = this->light;
		this->models[this->index]->DrawAt(model);
		PopMatrix();
		if (this->overlay != NULL && (this->fade == 2 || this->fade == 1)) {
			g_pMGameGLInterface->SetBlendFunc(0x306, 0);
			RotateY(g_missionPlayer->angle);
			this->overlay->Draw(0, 0);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		}
		break;
	}
}

// Address: 0x000D8350
// Status: matching
// State 8.
void CStopWalker_MAYBE::State8() {
	if (this->animationState != 8) {
		this->state = 6;
	}
}

// Address: 0x000D8370
// Status: matching
// State 10.
void CStopWalker_MAYBE::State10() {
	if (this->animationState != 10) {
		this->state = 5;
	}
}

// Address: 0x000D8390
// Status: matching
// State 11: fades the model out and deletes the owner.
void CStopWalker_MAYBE::State11() {
	if (this->animationState == 12) {
		if (this->fadeLevel > 0.0f) {
			this->fadeLevel -= 0.0055555557f * g_step;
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
			if (this->frames & 1) {
				this->fadeAlpha = this->fadeLevel;
			} else {
				this->fadeAlpha = 0.0f;
			}
			this->frames++;
			if (this->frames >= 0x2D) {
				CActBase * owner = this->owner;
				if (owner != NULL) {
					owner->SetDelete(owner);
					owner->SetDeleteChild(owner->m_lpChild);
				}
				this->owner->flags |= 0x20;
			}
		}
	}
}

// Address: 0x000D8440
// Status: matching
// The backward walk starts in the variable that holds the current index (no separate
// copy: with one the original's edx goes to ebx and the loop counter to the stack);
// forward is declared before back for the FPU stack order.
// Finds the point of the list nearest to the player among those that stop, and
// which way along the list is shorter to it.
void CStopWalker_MAYBE::ChooseNextPoint() {
	float best = 10000.0f;
	UINT nearest = 0;
	for (UINT i = 0; i < this->count; i++) {
		if (this->points[i].frames > 0) {
			float distance = DistanceXZ(&g_missionPlayer->playerPosition.x, &this->points[i].position.x);
			if (distance < best) {
				best = distance;
				nearest = i;
			}
		}
	}
	int b = this->current;
	if ((int)nearest != b) {
		int count = this->count;
		float forward = 0.0f;
		float back = 0.0f;
		int f = b;
		for (UINT i = 0; i < this->count; i++) {
			if (f != (int)nearest) {
				forward += this->points[f].length;
				f++;
				if (f >= count) {
					f = 0;
				}
			} else if (forward <= back) {
				this->step = 1;
				break;
			}
			if (b != (int)nearest) {
				b--;
				if (b < 0) {
					b = count - 1;
				}
				back += this->points[b].length;
			} else if (back <= forward) {
				this->step = -1;
				break;
			}
		}
		this->current = this->step + this->current;
	}
	this->nearest = nearest;
	this->owner->target = &this->points[this->current].position;
}

// Address: 0x000D8560
// Status: matching
// Turns the owner towards the point; TRUE when it faces it.
BOOL CStopWalker_MAYBE::TurnToPoint() {
	this->angle = this->owner->angles.y;
	D3DVECTOR difference;
	vDiff(&difference, this->owner->target, &this->owner->position);
	Angles angles = this->owner->angles;
	g_missionGeometry->TurnTowards(&angles.x, &difference, TickWhole(TickRest(this, 0), 0x222));
	this->owner->angles.y = angles.y;
	return this->angle == angles.y;
}

// Address: 0x000D85E0
// Status: matching
// Walks towards the point, faster up to a limit; TRUE when it is near.
BOOL CStopWalker_MAYBE::WalkToPoint() {
	float distance = DistanceXZ(&this->owner->target->x, &this->position.x);
	if (this->owner->speed < 1.8518518f) {
		this->owner->speed = this->owner->speed + 0.013888889f * g_step;
		if (this->owner->speed > 1.8518518f) {
			this->owner->speed = 1.8518518f;
		}
	}
	this->TurnToPoint();
	g_missionGeometry->DirectionFromAngles(&this->owner->angles.x, &this->owner->offset.x);
	vAddProd(&this->position, &this->owner->offset,this->owner->speed * g_step);
	this->position.y = this->owner->verticalSpeed * g_step + this->position.y;
	if (distance > 15.0f) {
		return FALSE;
	}
	return TRUE;
}

// Address: 0x000D8690
// Status: matching
// `steps` is declared at the top of the function: declared in the branch, the copy of
// the owner's position loads y and z ahead of the first store (as DropToGround).
// Queues the collision queries of a frame: a box around the step of the owner
// and a sphere around it.
void CStopWalker_MAYBE::QueueQueries() {
	CFlock * owner = this->owner;
	D3DVECTOR steps[2];
	if (!(owner->flags & 0x80) && owner->speed == 0.0f && owner->verticalSpeed == 0.0f) {
		this->floor.results.objectResultCnt = 0;
		this->floor.results.stageResultCnt = 0;
		this->around.results.objectResultCnt = 0;
		this->around.results.stageResultCnt = 0;
	} else {
		steps[0] = owner->position;
		steps[0].y += 3.0f;
		steps[1] = this->position;
		steps[1].y -= 1.0f;
		g_collisionManager.PointsBounds(&this->floor.bounds, steps, 2);
		g_collisionManager.addQuery(&this->floor, -1);
	}
	if (this->owner->playerDistance < 80.0f && !(this->owner->flags & 0x1000000)) {
		g_collisionManager.setupSphereCollider(this->sphereQuery.collider, &g_routeSphere);
		g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
		return;
	}
	if (this->owner->playerDistance < 100.0f) {
		g_collisionManager.setupSphereCollider(this->sphereQuery.collider, &g_routeSphere);
	}
	this->sphereQuery.results = NULL;
}

// Address: 0x000D87E0
// Status: matching
// `from` is declared at the top of the function: declared where it is first used, the
// copy of the owner's position into the probe loads y ahead of the first store (as in
// PlaceOnFloor of CRouteWalker)\.
// Drops the owner onto the ground below it (or lets it fall).
void CStopWalker_MAYBE::DropToGround() {
	D3DVECTOR from;
	CFlock * owner = this->owner;
	if (!(owner->flags & 0x80) && owner->speed == 0.0f && owner->verticalSpeed == 0.0f) {
		return;
	}
	BOOL onGround = FALSE;
	if (this->floor.results.stageResultCnt > 0 || this->floor.results.objectResultCnt > 0) {
		from = owner->position;
		from.y += 3.0f;
		D3DVECTOR to = this->position;
		to.y -= 1.0f;
		SegmentHits probe;
		if (g_collisionManager.TraceSegment(&this->floor.results, &from, &to, &probe, 0xFFFF, -1)) {
			void * hit;
			if (g_collisionManager.NearestContact(&probe, &hit) == 0) {
				this->position = ((SegmentStageHit *)hit)->point;
				this->groundNormal = ((SegmentStageHit *)hit)->normal;
			} else {
				this->position = ((SegmentObjectHit *)hit)->point;
				this->groundNormal = ((SegmentObjectHit *)hit)->normal;
			}
			onGround = TRUE;
		}
	}
	if (onGround) {
		vDiff(&this->owner->offset,&this->position, &this->owner->position);
		if (!(this->owner->flags & 0x1000000)) {
			this->owner->verticalSpeed = this->owner->offset.y / g_step;   // the rise of a frame
		}
		this->owner->flags &= ~0x80;
	} else {
		if (this->owner->verticalSpeed > 0.0f) {
			this->owner->verticalSpeed = 0.0f;
		}
		this->owner->verticalSpeed -= 0.055555556f * g_step;
		if (this->owner->verticalSpeed < -1.3888888f) {
			this->owner->verticalSpeed = -1.3888888f;
		}
		this->owner->flags |= 0x80;
	}
	this->owner->position = this->position;
}

// Address: 0x000D89D0
// Status: matching
void CStopWalker_MAYBE::LocateMeshPoint(D3DVECTOR * out1, D3DVECTOR * out2) {
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	this->models[0]->Animate(this->pose1, 0.0f);
	this->models[0]->LoadMeshMatrix(0xF);
	TransformVertex(&out1->x, &g_trailStartOffset.x);
	TransformNormal(&out2->x, &g_downNormal.x);
	PopMatrix();
}

// Address: 0x000D8A40
// Status: matching
CStopWalker_MAYBE::CStopWalker_MAYBE(CFlock * owner) {
	RouteFile * file = (RouteFile *)FileGet(eFILETYPE_ENEMY, 10, 0, 0);
	this->models = file->models;
	this->file = file->animations;
	this->index = 1;
	this->vertex = this->models[0]->secondMesh->sphere;
	this->state = 0;
	this->lastAnimationState = 0;
	this->animationState = 0;
	this->animationPhase = 0;
	this->frame_walk = 0;
	this->frame_animation = 0;
	this->weight_overlay1 = 0;
	this->frame_blend = 0;
	this->animation = this->file->entries[0x10];
	this->overlay1 = 0;
	this->blend = 0;
	this->overlay2 = 0;
	this->weight_overlay2 = 0;
	this->trailAction = -1;
	this->pose1 = NewAnimation(this->file->entries[0], 1);
	this->pose2 = NewAnimation(this->file->entries[0], 1);
	this->pose3 = NewAnimation(this->file->entries[0], 1);
	PoseTreeAtTime(this->models[0]->meshes, this->pose1, 0, this->animation, 0.0f);
	memset(&this->floor, 0, sizeof(this->floor));
	this->floor.mask = 0x41B;
	memset(&this->around, 0, sizeof(this->around));
	this->around.mask = 0x824;
	this->sphereRadius_MAYBE = 3.0f;
	this->sphereQuery.collider = g_collisionManager.createColliderSphere(&g_routeSphere);
	this->sphereQuery.mask1 = 2;
	this->sphereQuery.mask2 = 1;
	this->sphereQuery.results = NULL;
	if (owner->flags & 0x4000) {
		this->tag = g_lpTagManager.registerTag_MAYBE(&g_routeTag, -1, -1, TRUE, 6.0f, 2, owner->m_ActID, -1);
		g_lpTagManager.SetTagActive(this->tag, FALSE);
		this->point = g_pointRegistry.AddMember(1, FALSE, -1, -1);
	} else {
		this->tag = -1;
		this->point = -1;
	}
	this->pointHeld = 0;
	this->tagGlowFrom_MAYBE = 0.0f;
	this->tagGlowTo_MAYBE = 0.0f;
	RouteFile * overlay = (RouteFile *)FileGet(eFILETYPE_ENEMY, 0x12, 0, 0);
	if (overlay != NULL) {
		this->overlay = overlay->models[0];
	} else {
		this->overlay = NULL;
	}
	this->handle = -1;
}

// Address: 0x000D8CA0
// Status: matching
CStopWalker_MAYBE::~CStopWalker_MAYBE() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->DeleteEffect(this->effectHandle);
	}
	this->owner->StopSoundHandle(&this->handle);
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->sphereQuery.collider != NULL) {
		g_collisionManager.freeCollider(this->sphereQuery.collider);
	}
	operator_delete_wrapper(this->pose1);
	operator_delete_wrapper(this->pose2);
	operator_delete_wrapper(this->pose3);
}

// Address: 0x000D8D80
// Status: matching
void CStopWalker_MAYBE::Update() {
	(this->*g_routeStates[this->state])();
	this->UpdateAnimation();
	this->lastOwnerPosition = this->owner->position;
	this->angle = this->owner->angles.y;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	this->QueueQueries();
	if (this->tag != -1) {
		UINT flags = this->owner->flags;
		if (!(flags & 1)) {
			if ((flags & 0x8000) && this->owner->playerDistance < 100.0f) {
				g_lpTagManager.SetTagActive(this->tag, TRUE);
				g_missionGeometry->RefreshTagPosition(this->tag);
			} else {
				g_lpTagManager.SetTagActive(this->tag, FALSE);
			}
		}
	}
	PopMatrix();
	if (this->animationState == 1) {
		if (this->owner->IsSoundHandlePlaying(this->handle)) {
			this->owner->PlaySoundAt(this->handle, &this->owner->position);
		} else if (g_frame) {
			this->handle = this->owner->RunCallback(0, &this->owner->position);
		}
	} else {
		this->owner->StopSoundHandle(&this->handle);
	}
}

// Address: 0x000D8E90
// Status: matching
void CStopWalker_MAYBE::LateUpdate_MAYBE() {
	this->DropToGround();
	if (!(this->owner->flags & 0x2000)) {
		if (g_missionGeometry->UpdateTag((UINT *)&this->tag, &this->tagGlowTo_MAYBE, &this->tagGlowFrom_MAYBE)) {
			this->owner->flags |= 0x2000;
			this->owner->flags &= ~0x1008000;
			this->state = 11;
		this->animationState = 11;
			this->owner->GiveBackCount(1);
			CTrailEffect * action = (CTrailEffect *)g_lpActMan->GetAction((eACTID)this->trailAction);
			if (action != NULL) {
				action->Stop();
				this->trailAction = -1;
			}
			this->pointHeld = 1;
			CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (effects != NULL) {
				effects->DeleteEffect(this->effectHandle);
			}
			this->owner->RunCallback(0x11, &this->owner->position);
		} else if (g_frame) {
			AddManagerPoint(this->owner->kind, &this->owner->position);
		}
		if (this->point != -1) {
			PushMatrix();
			SetTranslateTransformedCoord(&this->owner->position.x);
			this->models[0]->Animate(this->pose1, 0.0f);
			this->models[0]->LoadMeshMatrix(9);
			D3DVECTOR vertex;
			TransformVertex(&vertex.x, NULL);
			PopMatrix();
			g_pointRegistry.SetPointPosition(this->point, &vertex);
		}
		if (this->trailOn == 0) {
			D3DVECTOR a;
			D3DVECTOR b;
			this->LocateMeshPoint(&a, &b);
			CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (effects != NULL) {
				effects->SetDirection(this->effectHandle, &a);
				effects->SetNormal(this->effectHandle, &b);
			}
		}
	}
}

// Address: 0x000D9040
// Status: matching
// State 0: puts the owner at its start and finds the first point.
void CStopWalker_MAYBE::State0() {
	this->position = this->owner->home;
	this->owner->position = this->owner->home;
	this->owner->verticalSpeed = 0.0f;
	this->owner->speed = 0.0f;
	this->owner->angles = this->owner->homeAngles;
	this->owner->timer = 0;
	this->owner->flags = 0;
	this->pickupSpawned = 0;
	this->counter = 0;
	this->state = 1;
	this->lastAnimationState = 0;
	this->animationState = 0;
	this->pointHeld = 0;
	this->frames = 0;
	this->fadeAlpha = 1.0f;
	this->fadeLevel = 1.0f;
	this->current = 0;
	this->ChooseNextPoint();
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		this->effectHandle = effects->CreateEffect(0x47, NULL, NULL);
	}
	this->trailOn = 0;
	this->light = g_lightStack.LightValue(&this->owner->position, -1);
}

// Address: 0x000D9140
// Status: matching
// State 7.
void CStopWalker_MAYBE::State7() {
	CFlock * owner = this->owner;
	this->position.y = owner->verticalSpeed * g_step + this->position.y;
	if (this->animationPhase == 2 && !(owner->flags & 0x80)) {
		this->state = 8;
		this->animationState = 8;
		owner->flags |= 0x8000;
		this->owner->speed = 0.0f;
		if (this->pickupSpawned == 0) {
			SpawnPickupPair(&this->owner->position, &this->direction);
			this->pickupSpawned = 1;
		}
	}
}

// Address: 0x000D91B0
// Status: matching
// State 9.
void CStopWalker_MAYBE::State9() {
	CFlock * owner = this->owner;
	this->position.y = owner->verticalSpeed * g_step + this->position.y;
	if (this->animationPhase == 2 && !(owner->flags & 0x80)) {
		this->state = 10;
		this->animationState = 10;
		owner->flags |= 0x8000;
		this->owner->speed = 0.0f;
		if (this->pickupSpawned == 0) {
			SpawnPickupPair(&this->owner->position, &this->direction);
			this->pickupSpawned = 1;
		}
	}
}

// Address: 0x000D9430
// Status: matching
// State 1: walks to the nearest point and stops there.
void CStopWalker_MAYBE::State1() {
	int previous;
	if (this->WalkToPoint()) {
		previous = this->current;
		this->ChooseNextPoint();
		if (previous == (int)this->nearest) {
			this->state = 2;
			this->frame = 0;
			this->animationState = 2;
			this->owner->speed = 0;
			D3DVECTOR point = this->owner->position;
			point.y += 8.6f;
			D3DVECTOR difference;
			vDiff(&difference, this->owner->target, &point);
			this->turn = ATan(difference.y, FSqrt(difference.x * difference.x + difference.z * difference.z));
			this->owner->RunCallback(10, &this->owner->position);
		}
	}
	this->PushOutOfContact();
}

// Address: 0x000D9500
// Status: matching
// State 2: turns towards the place of the stop; when it faces it, makes the
// effect (and the sounds) and goes on to state 3.
void CStopWalker_MAYBE::State2() {
	this->owner->target = &this->points[this->nearest].route[this->frame];
	if (this->TurnToPoint() && this->animationPhase == 2) {
		D3DVECTOR a;
		D3DVECTOR b;
		this->state = 3;
		this->animationState = 3;
		this->counter = 0;
		this->LocateMeshPoint(&a, &b);
		CActBase * old = g_lpActMan->GetAction((eACTID)this->trailAction);
		if (old != NULL) {
			old->SetDelete(old);
			old->SetDeleteChild(old->m_lpChild);
		}
		this->trailAction = MakeTrailAction(&a, &b);
		CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			effects->RestartEffect(this->effectHandle, 1);
		}
		this->trailOn = 1;
		this->owner->RunCallback(0xC, &this->owner->position);
		this->owner->RunCallback(0x19, &a);
	}
	this->PushOutOfContact();
}

// Address: 0x000D9610
// Status: matching
// State 3.
void CStopWalker_MAYBE::State3() {
	CTrailEffect * action = (CTrailEffect *)g_lpActMan->GetAction((eACTID)this->trailAction);
	if (action != NULL) {
		D3DVECTOR a;
		D3DVECTOR b;
		this->LocateMeshPoint(&a, &b);
		action->SetNextEffect(&a, &b);
		this->PushOutOfContact();
		return;
	}
	if (this->trailOn != 0) {
		CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			effects->RestartEffect(this->effectHandle, 0);
		}
		this->trailOn = 0;
	}
	this->counter++;
	if (this->counter > 0) {
		this->state = 4;
		this->animationState = 4;
		this->counter = 0;
	}
	this->trailAction = -1;
	this->PushOutOfContact();
}

// Address: 0x000D96D0
// Status: matching
// State 4.
void CStopWalker_MAYBE::State4() {
	if (this->animationPhase == 2) {
		this->frame++;
		if (this->frame < this->points[this->nearest].frames) {
			this->state = 2;
			return;
		}
		this->state = 1;
		this->animationState = 0;
		this->ChooseNextPoint();
		this->PushOutOfContact();
	}
}

// Address: 0x000D9730
// Status: matching
// State 5.
void CStopWalker_MAYBE::State5() {
	this->owner->flags &= ~0x1000000;
	CFlock * owner = this->owner;
	this->position.y = owner->verticalSpeed * g_step + this->position.y;
	if (this->animationState != 5) {
		this->state = 1;
		this->animationState = 0;
		owner->flags &= ~0x8000;
	}
	this->PushOutOfContact();
}

// Address: 0x000D9780
// Status: matching
// State 6.
void CStopWalker_MAYBE::State6() {
	this->owner->flags &= ~0x1000000;
	CFlock * owner = this->owner;
	this->position.y = owner->verticalSpeed * g_step + this->position.y;
	if (this->animationState != 6) {
		this->state = 1;
		this->animationState = 0;
		owner->flags &= ~0x8000;
	}
	this->PushOutOfContact();
}
// Address: 0x000D9220
// Status: matching
// The side of the fall is the sign of cross.y.
// Pushes the owner out of the contact of the collider (or, when it hits a wall
// at speed, turns it into the state of a fall).
void CStopWalker_MAYBE::PushOutOfContact() {
	ColliderResult * contact = this->sphereQuery.results;
	if (contact == NULL) {
		return;
	}
	do {
		if (contact->otherType == 0) {
			goto found;
		}
		contact = contact->next;
	} while (contact != NULL);
	return;
found:
	g_missionGeometry->ReflectContact(&this->direction, contact, 0.0f, 1.0f);
	BOOL push = TRUE;
	if (!(this->direction.x == 0.0f && this->direction.z == 0.0f)) {
		this->direction.y = 0.0f;
		vNormalized(&this->direction, &this->direction);
		push = !(g_missionPlayer->playerSpeed > 1.3888888f);
	}
	if (push) {
		vProd(&this->direction, &contact->normal, -contact->depth);
		this->position.x = this->direction.x + this->position.x;
		this->position.z = this->direction.z + this->position.z;
		this->owner->flags |= 0x80;
		return;
	}
	this->owner->speed = 0.0f;
	D3DVECTOR cross;
	vVecProd(&cross, &this->owner->offset, &this->direction);
	int state;
	if (cross.y >= 0.0f) {
		this->owner->verticalSpeed = 0.9259259f;
		state = 7;
	} else {
		this->owner->verticalSpeed = 0.9259259f;
		state = 9;
	}
	this->state = state;
	this->animationState = state;
	this->owner->flags &= ~0x8000;
	this->owner->flags |= 0x1000000;
	CTrailEffect * action = (CTrailEffect *)g_lpActMan->GetAction((eACTID)this->trailAction);
	if (action != NULL) {
		action->Stop();
		this->trailAction = -1;
	}
	this->owner->RunCallback(0x10, &this->owner->position);
}

// Address: 0x000D9390
// Status: matching
void __cdecl MakeAnimMachine(CFlock * owner, MissionRecord * record) {
	CStopWalker_MAYBE * machine = new CStopWalker_MAYBE(owner);
	owner->m_ActFlag = (eACTFLAG)(owner->m_ActFlag | 0x100);
	machine->owner = owner;
	machine->points = (RoutePoint *)record->data;
	machine->count = record->count;
	owner->walker = machine;
	owner->callback = PlayEventSound;
}

// Address: 0x000D9410
// Status: matching
// CStopWalker_MAYBE::`scalar_deleting_destructor', generated with the vtable.

