/* JSRF Decompilation: JSRF/Player/RailModel.cpp
Object 0x000F3E60-0x000F46AB: the action CRailSlider (vtable 0x001CF098, 16
slots), a model that slides along a rail of the stage, started at a place by
the function at 0x000F43D0. It has five states (table at 0x0021B2DC, run by
Exec0Default): 0 starts the sound, 1 looks for a rail, 2 follows it, 3 bursts
when the collider touched something and 4 deletes the action.
*/

#include <string.h>
#include "RailModel.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

extern ColliderSphere g_railSliderBody;
// Address: 0x000F3E60
// Status: matching
CRailSlider::CRailSlider(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, D3DVECTOR * position, D3DVECTOR * direction)
	: CActBase(lpParent, ActID, Flags) {
	RailSliderFile * file = (RailSliderFile *)FileGet(eFILETYPE_ENEMY, 0xD, 0, 0);
	this->state = 0;
	this->position = *position;
	this->target = *position;
	direction->y = 0.0f;
	vNormalized(&this->direction, direction);
	this->counter = 0;
	this->model = file->models[3];
	this->animation = file->animation->entries[0x13];
	this->frame = 0.0f;
	memset(&this->railQuery, 0, sizeof(this->railQuery));
	this->railQuery.mask = 0x4000;
	this->body.collider = g_collisionManager.createColliderSphere(&g_railSliderBody);
	this->body.results = NULL;
	this->body.mask1 = 8;
	this->body.mask2 = 1;
}

// Address: 0x000F3F70
// Status: matching
CRailSlider::~CRailSlider() {
	StopSound(this->handle);
	if (this->body.collider != NULL) {
		g_collisionManager.freeCollider(this->body.collider);
	}
}

// Inline: folded into 0x000B3DE0
inline void CRailSlider::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000F3FE0
// Status: matching
void CRailSlider::DrawListDefault(unsigned phase) {
	if (phase == 8) {
		if (this->state > 0) {
			SetTranslateTransformedCoord(&this->position.x);
			RotateY(this->angle + 0x8000);
			this->model->Draw(this->animation, this->frame);
		}
	} else {
		SetTranslateTransformedCoord(&this->position.x);
		D3DVECTOR place;
		TransformVertex(&place.x, NULL);
		this->m_fZ = place.z;
	}
}

// Address: 0x000F4050
// Status: matching
void CRailSlider::DrawListFreezeCam(unsigned phase) {
	if (phase == 8) {
		if (this->state > 0) {
			SetTranslateTransformedCoord(&this->position.x);
			RotateY(this->angle + 0x8000);
			this->model->Draw(this->animation, this->frame);
		}
		{ extern float g_drawStep; addModOrClamp(this->animation, &this->frame, 0.5f * g_drawStep, FALSE); }
	} else {
		SetTranslateTransformedCoord(&this->position.x);
		D3DVECTOR place;
		TransformVertex(&place.x, NULL);
		this->m_fZ = place.z;
	}
}

// State 3: the body is done, a burst at the middle of the collider
// Address: 0x000F40E0
// Status: matching
void CRailSlider::State3() {
	MakeMissionObject(NULL, (D3DVECTOR *)&this->body.collider->parts[1], 1);
	this->state = 4;
	this->counter = 0;
	StopSound(this->handle);
	g_missionPlayer->RequestSound(0x30, 9, (D3DVECTOR *)&this->body.collider->parts[1]);
}

// State 4: gone after six calls
// Address: 0x000F4140
// Status: matching
void CRailSlider::State4() {
	if (!g_frame) {
		return;
	}
	this->counter++;
	if (this->counter > 5) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
}

// Address: 0x000F4170
// Status: matching
void CRailSlider::UpdateCollider() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->angle + 0x8000);
	g_collisionManager.setupSphereCollider(this->body.collider, &g_railSliderBody);
	g_collisionManager.addColliderSphereQuery(&this->body);
	PopMatrix();
}

// Moves the target by the direction and queues the query for the stage
// around the segment between the position and the target (ten above and below)
// Address: 0x000F41C0
// Status: matching
void CRailSlider::SearchRail() {
	float speed = 2.7777777f - g_missionPlayer->playerSpeed;
	if (speed < 0.46296296f) {
		speed = 0.46296296f;
	}
	vAddProd(&this->target, &this->direction, speed * g_step);
	D3DVECTOR segment[2];
	segment[0] = this->position;
	segment[0].y += 10.0f;
	segment[1] = this->target;
	segment[1].y -= 10.0f;
	g_collisionManager.PointsBounds(&this->railQuery.bounds, segment, 2);
	g_collisionManager.addQuery(&this->railQuery, -1);
}

// Moves along the rail: the position of the last call becomes the old one, the
// walker (a rail record, see FindRail) advances by a speed that falls as the
// player runs faster, and the direction of travel gives the angle: a second walk
// of the copy in the other direction ends behind the first one.
// Address: 0x000F4280
// Status: matching
void CRailSlider::FollowRail() {
	float speed = 2.7777777f - g_missionPlayer->playerSpeed;
	if (speed < 0.46296296f) {
		speed = 0.46296296f;
	}
	this->position = this->target;
	if (g_missionGeometry->WalkPath(&this->rail, speed * g_step, &this->direction)) {
		this->state = 1;
	}
	this->target = this->rail.position;
	RailWalker behind = this->rail;
	behind.backwards = behind.backwards == 0;
	D3DVECTOR step;
	g_missionGeometry->WalkPath(&behind, 15.0f, &step);
	vDiff(&step, &this->target, &behind.position);
	if (step.x != 0.0f || step.z != 0.0f) {
		this->angle = ATan(step.x, step.z);
	}
}

// The record nearest to the segment
// Address: 0x000F4390
// Status: matching
GrindPathHit * CRailSlider::NearestPathHit(GrindPathHits * hits) {
	GrindPathHit * hit = hits->stage;
	UINT n = hits->stageCnt;
	float best = hit->distance;
	GrindPathHit * nearest = hit;
	for (; n > 0; n--) {
		if (hit->distance < best) {
			best = hit->distance;
			nearest = hit;
		}
		hit++;
	}
	return nearest;
}

// Address: 0x000F43D0
// Status: matching
void __cdecl MakeRailSlider(D3DVECTOR * position, D3DVECTOR * direction) {
	CActBase * mission = g_lpActMan->GetAction(eACTID_MISSION);
	int id = g_lpActMan->GetFreeActionID(eACTID_EFFECT_MIN, eACTID_EFFECT_MAX);
	if (id >= 0) {
		new CRailSlider(mission, (eACTID)id, (eACTFLAG)0x100, position, direction);
	}
}

// Address: 0x000F4460
// Status: matching
// CRailSlider::`scalar_deleting_destructor', generated with the vtable.
