/* JSRF Decompilation: JSRF/Actor/CAimingWalker.cpp
Object 0x000E03A0-0x000E1AFD: the state machine CAimingWalker (vtable
0x001CE804, 0x138 bytes) of a mission object that walks a list of points and
aims at the player, derived from CPointWalker, the sound callback that its
factory 0x000E1390 stores in the owner, and the factory.

The first three entries of the state table 0x00217DFC are vcall thunks, folded with the ones at 0x000C2F30 to 0x000C2FB0.
*/

#include <string.h>
#include "CAimingWalker.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"


// The mark of the tag and the tag that the machine registers
// Address: 0x00217BB0
static TagMarkSource g_throwTagMark = {
	{ {
		{ -62.219994f, -78.71531f, -133.3645f },
		{ 62.219994f, -78.71531f, -133.3645f },
		{ 62.219994f, -78.71531f, 84.022316f },
		{ -62.219994f, -78.71531f, 84.022316f },
		{ 62.219994f, -78.71531f, -133.3645f },
		{ -62.219994f, 65.22452f, -133.3645f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 0.0f, 28.0260086f, 0.0f },
	{ 0.0f, -2.268591f, 0.0f }
};

// Address: 0x00217C58
static TagData g_throwTag = {
	{ {
		{ -62.219994f, -78.71531f, -133.3645f },
		{ 62.219994f, -78.71531f, -133.3645f },
		{ 62.219994f, -78.71531f, 84.022316f },
		{ -62.219994f, -78.71531f, 84.022316f },
		{ 62.219994f, -78.71531f, -133.3645f },
		{ -62.219994f, 65.22452f, -133.3645f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 0.0f, 28.0260086f, 0.0f },
	{ { &g_throwTagMark }, 1 },
	(eTAGTYPE)0, 0, { 0 }, { 0 }, { 0 }
};

// Address: 0x00217D10
static PointWalkParams g_throwParams = {
	0.027777778f, 0.027777778f, 0.027777778f, 300.0f, 700.0f, 1000.0f, 30.0f, 0x16C, 1.3333334f, 5, 250.0f
};

// Address: 0x00217D3C
static AimingWalkerRecord g_throwRecord = {
	0x6B, 1, 250.0f, 10, 6, 1, 30, 0x5A, 0
};

// The sphere of the collider: three parts of radius 20 along the z axis
// Address: 0x00217D60
static ColliderSpherePart g_throwColliderParts[3] = {
	{ { 0.0f, 0.0f, -30.0f, 20.0f }, { 0.0f, 0.0f, 0.0f }, 1, 6 },
	{ { 0.0f, 0.0f, 0.0f, 20.0f }, { 0.0f, 0.0f, 0.0f }, 1, 6 },
	{ { 0.0f, 0.0f, 30.0f, 20.0f }, { 0.0f, 0.0f, 0.0f }, 1, 6 }
};
// Address: 0x00217DCC
static ColliderSphere g_throwCollider = { g_throwColliderParts, 3, { 0.0f, 8.0f, 0.0f, 11.0f } };

// The places of the effects of the throw (in the model's space)
// Address: 0x00217DE4
static D3DVECTOR g_throwEnds[2] = {
	{ 0.0f, 2.0f, -19.6f },
	{ 0.0f, 2.0f, -20.6f }
};

// The state functions by state number
// Address: 0x00217DFC
AimingWalkerState g_aimingStates[13] = {
	&CAimingWalker::State0, &CAimingWalker::State1, &CAimingWalker::State2, &CAimingWalker::State3,
	&CAimingWalker::State4, &CAimingWalker::State5, &CAimingWalker::State6, &CAimingWalker::State7,
	&CAimingWalker::State8, &CAimingWalker::State9, &CAimingWalker::State10, &CAimingWalker::State11,
	&CAimingWalker::WaitToRestart
};

// The effects that the throw starts
// Address: 0x00217E30
static int g_throwEffectIds[2] = { 0x2D, 0x2E };

// Address: 0x000E03A0
// Status: matching
// The sound for an event of the owner (the callback that the factory stores in
// it).
int __cdecl PlayMachineSound(int event, D3DVECTOR * soundPosition) {
	D3DVECTOR * position = soundPosition;
	int sound = g_missionGeometry->GetSoundGroup(6);
	int kind;
	switch (event) {
	case 35:
		kind = 0;
		break;
	case 36:
		kind = 1;
		break;
	case 4:
		kind = 2;
		break;
	case 3:
		sound = 0x22;
	case 5:
		kind = 3;
		break;
	default:
		return -1;
	}
	return g_missionPlayer->RequestSound(sound, kind, position);
}

// Address: 0x000E0440
// Status: matching
// The model array is stored in the member and read back: that read is the copy of the pointer in ecx and eax.
CAimingWalker::CAimingWalker(CFlock * owner) {
	AimingWalkerFile * file = (AimingWalkerFile *)FileGet(eFILETYPE_ENEMY, 6, 0, 0);
	this->models = file->models;
	EnemyModel * * models = this->models;
	this->animations = file->animations;
	EnemyModel * model = models[2];
	model->tagGlowFrom_MAYBE = 300.0f;
	model->tagGlowTo_MAYBE = 3.0f;
	this->state = 0;
	this->mode = 0;
	this->restFrame_MAYBE = 0;
	this->throwFrame_MAYBE = 0;
	this->vertex = this->models[1]->secondMesh->sphere;
	this->states = (PointWalkerState *)g_aimingStates;
	this->blend = NewAnimation(this->animations->rest, 1);
	this->collider = g_collisionManager.createColliderSphere(&g_throwCollider);
	this->shape = &g_throwCollider;
	this->sphereQuery.mask1 = 2;
	this->sphereQuery.mask2 = 1;
	if (owner->flags & 0x4000) {
		this->tag = g_lpTagManager.registerTag_MAYBE(&g_throwTag, -1, -1, TRUE, 0.3f, 1, owner->m_ActID, -1);
		g_lpTagManager.SetTagActive(this->tag, FALSE);
		this->point = g_pointRegistry.AddMember(1, FALSE, -1, -1);
	} else {
		this->tag = -1;
		this->point = -1;
	}
	this->modelRange_MAYBE = 0.0f;
	this->modelSize_MAYBE = 0.0f;
	this->effectsA[1] = -1;
	this->effectsA[0] = -1;
	this->handleB = -1;
	this->handleA = -1;
	this->effectsB[1] = -1;
	this->effectsB[0] = -1;
}

// Address: 0x000E05E0
// Status: matching
CAimingWalker::~CAimingWalker() {
	if (this->owner->IsSoundHandlePlaying(this->handleB)) {
		this->owner->StopSoundHandle(&this->handleB);
	}
	if (this->owner->IsSoundHandlePlaying(this->handleA)) {
		this->owner->StopSoundHandle(&this->handleA);
	}
	if (this->owner->IsSoundHandlePlaying(this->effectsB[1])) {
		this->owner->StopSoundHandle(&this->effectsB[1]);
	}
	if (this->owner->IsSoundHandlePlaying(this->effectsB[0])) {
		this->owner->StopSoundHandle(&this->effectsB[0]);
	}
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->collider != NULL) {
		g_collisionManager.freeCollider(this->collider);
	}
	operator_delete_wrapper(this->blend);
}

// Address: 0x000E0710
// Status: matching
void CAimingWalker::Draw(unsigned phase) {
	UINT flags = this->owner->flags;
	if (flags & 0x8000000) {
		return;
	}
	if (!(flags & 0x1000000)) {
		SetTranslateTransformedCoord(&this->owner->position.x);
		RotateCoord(&this->owner->angles.x, 0);
	}
	this->models[0]->Animate(this->blend, 0.0f);
	switch (phase) {
	case 3: {
		EnemyModel * model = this->models[0];
		this->owner->flags &= ~0x400000;
		model->LoadMeshMatrix(0);
		if (this->pointHeld != 0) {
			g_missionGeometry->ReleasePoint(&this->point);
			this->pointHeld = 0;
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		g_missionGeometry->DrawTagProgress(this->tag);
		model->tagGlowFrom_MAYBE = this->modelRange_MAYBE;
		model->tagGlowTo_MAYBE = this->modelSize_MAYBE;
		model->stage1AlphaOffset = this->light;
		model->SetShaderConstants();
		model->DrawAt(model);
		this->models[1]->alphaOverride = model->alphaOverride;
		this->models[1]->DrawAt(model);
		break;
	}
	case 2:
		this->models[0]->LoadMeshMatrix(1);
		TransformVertex(&this->vertex.x, NULL);
		this->owner->m_fZ = this->vertex.z;
		break;
	case 0x11:
	case 0x12:
		this->models[2]->DrawAt(this->models[0]);
		break;
	}
}

// Address: 0x000E08A0
// Status: matching
// The test of fades 1 and 2 is held in a BOOL: written directly in the if
// (else-if chains, the nested form, &&, a reversed test, a temporary for the
// new flags) the compiler lays the other fade block first; through the BOOL
// the || keeps the original cmp 1, je; cmp 2, jne layout.
void CAimingWalker::DrawEvent_MAYBE(unsigned phase) {
	if (this->owner->flags & 0x8000000) {
		return;
	}
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateCoord(&this->owner->angles.x, 0);
	switch (phase) {
	case 0: {
		EnemyModel * model = this->models[0];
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
		model->tagGlowFrom_MAYBE = this->modelRange_MAYBE;
		model->tagGlowTo_MAYBE = this->modelSize_MAYBE;
		model->stage1AlphaOffset = this->light;
		model->Draw(0, 0);
		this->models[1]->alphaOverride = model->alphaOverride;
		this->models[1]->DrawAt(model);
		break;
	}
	case 2:
		this->models[0]->Animate(this->blend, 0.0f);
		PushMatrix();
		this->models[0]->LoadMeshMatrix(1);
		TransformVertex(&this->vertex.x, NULL);
		PopMatrix();
		this->owner->m_fZ = this->vertex.z;
		break;
	case 0x11:
	case 0x12:
		this->models[0]->Animate(this->blend, 0.0f);
		this->models[2]->DrawAt(this->models[0]);
		break;
	}
}

// The empty state 9: folded into the identical body at 0x00011C90.
void CAimingWalker::State9() {
}

// Address: 0x000E0A20
// Status: matching
// Puts the object on its first point, still, and lets it turn.
void CAimingWalker::State0() {
	this->owner->flags &= ~0x101;
	this->pointIndex = rint(this->points[0].speed);
	this->nearest = 0;
	if (this->count <= 1) {
		this->state = 5;
		this->owner->position = this->points[0].position;
	} else {
		this->state = 4;
		Motion * animation = this->animations->entries[this->pointIndex * 2];
		AnimPose place;
		SampleBonePose(animation, (float)animation->frames - 1.0f, 0, &place);
		this->owner->position.x = place.translation.x;
		this->owner->position.y = place.translation.y;
		this->owner->position.z = place.translation.z;
		this->owner->angles.y = place.rotation[1];
		this->owner->angles.z = 0;
		this->owner->angles.x = 0;
	}
	this->turnSpeed = 0;
	this->neckPitch_MAYBE = 0;
	this->headRoll_MAYBE = 0;
	this->headPitch_MAYBE = 0;
	this->sinceThrow_MAYBE = -1.0f;
	this->modeFrames = 0;
	this->pointAnimation = NULL;
	this->animationFrame = 0.0f;
	this->light = g_lightStack.LightValue(&this->owner->position, -1);
}

// Address: 0x000E0B30
// Status: matching
// State 3: plays the animation of the point, then puts the object where it ends.
void CAimingWalker::State3() {
	if (addModOrClamp(this->pointAnimation, &this->animationFrame, 0.5f * g_step, TRUE)) {
		Motion * animation = this->pointAnimation;
		AnimPose place;
		SampleBonePose(animation, (float)animation->frames - 1.0f, 0, &place);
		this->owner->position.x = place.translation.x;
		this->owner->position.y = place.translation.y;
		this->owner->position.z = place.translation.z;
		this->owner->angles.y = place.rotation[1];
		this->owner->angles.z = 0;
		this->owner->angles.x = 0;
		this->pointAnimation = NULL;
		this->owner->flags &= ~0x1000000;
		this->state = 4;
	}
}

// Address: 0x000E0BF0
// Status: matching
// State 6: the attack lands.
void CAimingWalker::State6() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateCoord(&this->owner->angles.x, 0);
	SpawnFadingModel(3);
	PopMatrix();
	MakeMissionObject(NULL, &this->owner->position, 2);
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->CreateEffect(0x2F, &this->owner->position, NULL);
	}
	this->state = 7;
	this->counter = 0;
	this->owner->speed = 0.0f;
	g_missionGeometry->ShowTextOverlay();
}

// Address: 0x000E0C80
// Status: matching
// State 7: waits, then hides the owner.
void CAimingWalker::State7() {
	if (!g_frame) return;
	this->counter++;
	if (this->counter > 0x78) {
		this->state = 8;
		return;
	}
	if (!(this->owner->flags & 0x8000000) && this->counter > 5) {
		this->owner->flags |= 0x8000000;
	}
}

// State 8: deletes the owner. Folded into the identical CThrowingWalker::State7
// (0x000DC160).
void CAimingWalker::State8() {
	CActBase * owner = this->owner;
	if (owner != NULL) {
		owner->SetDelete(owner);
		owner->SetDeleteChild(owner->m_lpChild);
	}
	this->owner->flags |= 0x2020;
}

// Address: 0x000E0CC0
// Status: matching
// State 10 (mode 1).
void CAimingWalker::State10() {
	this->modeFrames = this->record->firstThrowFrames;
	this->mode = 2;
	this->throwsLeft = this->record->throwCount;
}

// Address: 0x000E0CF0
// Status: matching
// A UINT counter gives the original's jb loop test and the table offset
// addressing. The range test reads this->record after vNormalizedEx with the
// member on the left: a record local loaded before the call made VC7 swap edi
// and ebx (the constant 3 and the effect loop offset) at +0x44.
// State 11 (mode 2): follows the player's range, throws and plays the sounds.
void CAimingWalker::State11() {
	D3DVECTOR from;
	D3DVECTOR to;
	D3DVECTOR offset;
	PushMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateCoord(&this->owner->angles.x, 0);
	this->models[0]->Animate(this->blend, 0.0f);
	this->models[0]->LoadMeshMatrix(3);
	TransformVertex(&from.x, &g_throwEnds[0].x);
	TransformVertex(&to.x, &g_throwEnds[1].x);
	vSub(&to, &from);
	PopMatrix();
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		for (UINT i = 0; i < 2; i++) {
			if (this->effectsA[i] >= 0) {
				effects->SetDirection(this->effectsA[i], &from);
			} else {
				this->effectsA[i] = effects->CreateEffect(g_throwEffectIds[i], &from, NULL);
			}
		}
	}
	// the effects follow the model every tick; the throws are counted, and the sounds asked for, once a frame
	if (!g_frame) return;
	if (!(this->owner->flags & 0x4000000)) {
		vDiff(&offset, &g_missionPlayer->olderPositionCopy, &this->owner->position);
		offset.y = 0.0f;
		if (this->record->playerRange > vNormalizedEx(&offset, &offset)) {
			this->modeFrames--;
			if (this->modeFrames <= 0) {
				this->owner->flags |= 0x2000000;
				this->modeFrames = this->record->throwInterval;
				this->sinceThrow_MAYBE = 0.0f;
				SpawnThrownObject(NULL, &from, &to, 1);
				this->throwsLeft--;
				if (this->throwsLeft == 0) {
					this->mode = 3;
					this->owner->flags &= ~0x2000000;
					this->modeFrames = this->record->waitFrames;
				}
			}
		} else {
			this->mode = 3;
			this->owner->flags &= ~0x2000000;
			this->modeFrames = this->record->waitFrames;
		}
	} else {
		this->mode = 3;
		this->owner->flags &= ~0x2000000;
		this->modeFrames = 0x7FFFFFFF;
	}
	if (this->owner->IsSoundHandlePlaying(this->handleA)) {
		this->owner->PlaySoundAt(this->handleA, &this->owner->position);
	} else {
		this->handleA = this->owner->RunCallback(4, &this->owner->position);
	}
	if (this->owner->IsSoundHandlePlaying(this->handleB)) {
		this->owner->PlaySoundAt(this->handleB, &g_missionPlayer->playerPosition);
	} else {
		this->handleB = this->owner->RunCallback(5, &g_missionPlayer->playerPosition);
	}
}

// Address: 0x000E0F70
// Status: matching
// State 3 of the mode: stops the effects and waits to start again.
void CAimingWalker::WaitToRestart() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		for (int i = 0; i < 2; i++) {
			if (this->effectsA[i] >= 0) {
				effects->DeleteEffect(this->effectsA[i]);
				this->effectsA[i] = -1;
			}
		}
	}
	if (!g_frame) return;
	this->modeFrames--;
	if (this->modeFrames <= 0) {
		this->mode = 0;
		this->sinceThrow_MAYBE = -1.0f;
	}
	this->owner->StopSoundHandle(&this->handleA);
	this->owner->StopSoundHandle(&this->handleB);
}

// Address: 0x000E1000
// Status: matching
// Turns the object toward the direction by a limited angle; TRUE when it is
// within the distance of the point.
BOOL CAimingWalker::TurnTowardPoint(int * angles, float distance, float * direction) {
	if (distance < this->params->reachDistance) {
		return TRUE;
	}
	int target[3];
	g_missionGeometry->TurnTowards(target, (D3DVECTOR *)direction, 0x8000);
	int turnA = g_missionGeometry->AngleDifference(angles[0], target[0]);
	int turnB = g_missionGeometry->AngleDifference(angles[1], target[1]);
	turnA = max(turnA, -turnA);
	turnB = max(turnB, -turnB);
	int turn = max(turnA, turnB);
	// the turn's speed is of a frame: it changes by this tick's share of its step, and turns by this tick's share
	int turnStep = TickWhole(TickRest(this, 100), (float)this->params->turnStep);
	if (this->turnSpeed >= turn) {
		this->turnSpeed -= turnStep;
		if (this->turnSpeed < turn) {
			this->turnSpeed = turn;
		}
	} else {
		int fastest = this->params->maxTurn;
		if (turn > fastest) {
			turn = fastest;
		}
		this->turnSpeed = g_missionGeometry->MoveAngleTowards(this->turnSpeed, turn, turnStep);
	}
	int turned = TickWhole(TickRest(this, 101), (float)this->turnSpeed);
	angles[0] = g_missionGeometry->MoveAngleTowards(angles[0], target[0], turned);
	angles[1] = g_missionGeometry->MoveAngleTowards(angles[1], target[1], turned);
	angles[2] = 0;
	return FALSE;
}

// Address: 0x000E1110
// Status: matching
// Turns the head toward the player (angles at 0x94 and 0x98).
void CAimingWalker::TurnHeadToPlayer() {
	D3DVECTOR place = { 0.0f, -18.0f, -18.0f };
	D3DVECTOR direction;
	PushMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateCoord(&this->owner->angles.x, 0);
	TransformVertex(&place.x, &place.x);
	vDiff(&direction, &g_missionPlayer->playerPosition, &place);
	direction.y += 1.0f;
	TransposeMatrix();
	TransformNormal(&direction.x, &direction.x);
	PopMatrix();
	float ground = FSqrt(direction.x * direction.x + direction.z * direction.z);
	int angle = ATan(direction.y, ground);
	int headStep = TickWhole(TickRest(this, 102), 0xB6);
	this->neckPitch_MAYBE = g_missionGeometry->MoveAngleTowards(this->neckPitch_MAYBE, -angle, headStep);
	if (this->neckPitch_MAYBE > 0x2000) {
		// The original computes -0x2000 - angle and negates it; the local keeps it from folding.
		int lowered = -0x2000 - ATan(ground, direction.y);
		this->headPitch_MAYBE = g_missionGeometry->MoveAngleTowards(this->headPitch_MAYBE, -lowered, headStep);
	} else {
		this->headPitch_MAYBE = g_missionGeometry->MoveAngleTowards(this->headPitch_MAYBE, 0, headStep);
	}
}

// Address: 0x000E1240
// Status: matching
// Whether the player is within the range of the other end of the point's animation.
BOOL CAimingWalker::IsPlayerNearOtherEnd() {
	int other = 1 - this->nearest;
	Motion * animation = this->animations->entries[other + this->pointIndex * 2];
	AnimPose place;
	SampleBonePose(animation, (float)animation->frames - 1.0f, 0, &place);
	if (vDist(&place.translation, &g_missionPlayer->playerPosition) < this->owner->playerDistance) {
		this->nearest = other;
		return TRUE;
	}
	return FALSE;
}

// Address: 0x000E12C0
// Status: matching
// Turns the object toward the heading at the start of the animation of the
// point by a limited angle; TRUE when it has arrived.
BOOL CAimingWalker::TurnToStartHeading() {
	Motion * animation = this->animations->entries[this->nearest + this->pointIndex * 2];
	AnimPose place;
	SampleBonePose(animation, 0.0f, 0, &place);
	int turn = TickWhole(TickRest(this, 103), (float)this->params->maxTurn);
	this->owner->angles.x = g_missionGeometry->MoveAngleTowards(this->owner->angles.x, place.rotation[0], turn);
	this->owner->angles.y = g_missionGeometry->MoveAngleTowards(this->owner->angles.y, place.rotation[1], turn);
	this->owner->angles.z = g_missionGeometry->MoveAngleTowards(this->owner->angles.z, place.rotation[2], turn);
	int difference = memcmp(&this->owner->angles.x, place.rotation, 12);
	return difference == 0;
}

// Address: 0x000E1390
// Status: matching
// Makes the machine for a mission object and hands the owner its sound
// callback.
void __cdecl MakeAimingWalker(CFlock * owner, MissionRecord * record) {
	CAimingWalker * machine = new CAimingWalker(owner);
	machine->owner = owner;
	machine->params = &g_throwParams;
	machine->record = &g_throwRecord;
	machine->count = record->count;
	machine->points = (WalkPoint *)record->data;
	owner->walker = machine;
	owner->first = NULL;
	owner->m_ActFlag = (eACTFLAG)(owner->m_ActFlag | 0x8010);
	owner->callback = PlayMachineSound;
}

// Address: 0x000E1430
// Status: matching
// CAimingWalker::`scalar_deleting_destructor', generated with the vtable.
