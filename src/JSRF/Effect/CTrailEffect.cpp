/* JSRF Decompilation: JSRF/Effect/CTrailEffect.cpp
Object 0x000DAC90-?: the action CTrailEffect (vtable 0x001CE6F8) that MakeTrailAction
makes. 0x000DAC90 calls the base constructor and stores
the vtable 0x001CE6F8 (exception handler 0x00188CE8), followed by its destructor
0x000DAD60 (same handler) and the methods 0x000DADD0, 0x000DADE0 (called by the
machine CStopWalker_MAYBE in CStopWalker_MAYBE), 0x000DAE30, 0x000DAED0 and 0x000DAF90.
The collider of its spheres (0x002174CC, 0x002174F0) is data of this object. It
continues past 0x000DB0EF: the functions 0x000DB0F0, MakeTrailAction (the factory),
the slots 0x000DB310 (scalar deleting destructor), 0x000DB330 and 0x000DB3D0
belong to it. The scalar deleting
destructor 0x000DB310 is the compiler's. The function at 0x000DB260
ends with its ret at 0x000DB305. The next
object starts at 0x000DB3E0 (CPlacedEffect).
*/

#include <string.h>
#include "CTrailEffect.hpp"
#include "../Core/TickRate.hpp"

// The collider of the effects: one sphere of radius 3
// Address: 0x002174CC
static ColliderSpherePart g_effectSphereParts[1] = {
	{ { 0.0f, 0.0f, 0.0f, 3.0f }, { 0.0f, 0.0f, 0.0f }, 7, 10 }
};
// Address: 0x002174F0
static ColliderSphere g_effectSphere = { g_effectSphereParts, 1, { 0.0f, 0.0f, 0.0f, 3.0f } };

// Address: 0x000DAC90
// Status: matching
CTrailEffect::CTrailEffect(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CActBase(lpParent, ActID, Flags) {
	this->state = 0;
	this->flags = 0;
	this->counter_MAYBE = 0;
	this->head = 0;
	this->tail = 0;
	this->toggle = 1;
	memset(&this->query, 0, sizeof(this->query));
	this->query.mask = 0x3F;
	for (int i = 0; i < 0x10; i++) {
		this->spheres[i].collider = g_collisionManager.createColliderSphere(&g_effectSphere);
		this->spheres[i].mask1 = 7;
		this->spheres[i].mask2 = 0x400;
		this->spheres[i].results = NULL;
	}
}

// Address: 0x000DAD60
// Status: matching
CTrailEffect::~CTrailEffect() {
	for (int i = 0; i < 0x10; i++) {
		if (this->spheres[i].collider != NULL) {
			g_collisionManager.freeCollider(this->spheres[i].collider);
		}
	}
}

// Address: 0x000DADD0
// Status: matching
// Stops the action (the machine calls it when it ends).
void CTrailEffect::Stop() {
	if (this->state == 0) {
		this->state = 3;
	}
}

// Address: 0x000DADE0
// Status: matching
// Sets the place and the movement of the effect that is made next.
void CTrailEffect::SetNextEffect(D3DVECTOR * a, D3DVECTOR * b) {
	this->effects[this->head].position = *a;
	this->effects[this->head].velocity = *b;
}

// Address: 0x000DAE30
// Status: matching
// Every second frame makes the effect of the current place and moves on to the
// next one, which starts as a copy.
void CTrailEffect::EmitEffect() {
	if (this->toggle != 0) {
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager != NULL) {
			this->effects[this->head].handle = manager->CreateEffect(0x46, &this->effects[this->head].position, &this->effects[this->head].velocity);
		}
		UINT next = this->head + 1;
		if (next >= 0x3C) {
			next = 0;
		}
		this->effects[next] = this->effects[this->head];
		this->head = next;
	}
	this->toggle = this->toggle == 0;
}

// Address: 0x000DAED0
// Status: matching
// Moves the effects that are still running on and drops the oldest ones that
// are over; when the newest is over too the action is done.
void CTrailEffect::UpdateEffects() {
	UINT index = this->tail;
	if (index != this->head) {
		do {
			CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (manager != NULL && manager->IsOver(this->effects[index].handle) == 0) {
				vAddProd(&this->effects[index].position, &this->effects[index].velocity, 2.0f * g_step);
				index++;
				if (index >= 0x3C) {
					index = 0;
				}
			} else {
				index++;
				if (index >= 0x3C) {
					index = 0;
				}
				this->tail = index;
			}
		} while (index != this->head);
	}
	CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (manager == NULL || manager->IsOver(this->effects[this->head].handle) != 0) {
		this->flags |= 1;
	}
}

// Address: 0x000DAF90
// Status: matching
// Registers the effects near the player as colliders, and the segment from
// the oldest to the newest as a query.
void CTrailEffect::QueueEffectQueries() {
	UINT used = 0;
	if (this->tail != this->head) {
		UINT index = this->tail;
		do {
			D3DVECTOR * point = &this->effects[index].position;
			if (vDistSquared(&g_missionPlayer->playerPosition, point) < 225.0f) {
				*(D3DVECTOR *)&this->spheres[used].collider->bounds = *point;
				*(D3DVECTOR *)&this->spheres[used].collider->parts->sphere = *point;
				g_collisionManager.addColliderSphereQuery(&this->spheres[used]);
				used++;
				if (used >= 0x10) {
					break;
				}
			}
			index++;
			if (index >= 0x3C) {
				index = 0;
			}
		} while (index != this->head);
	}
	D3DVECTOR ends[2];
	ends[0] = this->effects[this->head].position;
	ends[1] = this->effects[this->tail].position;
	if (vDistSquared(&ends[0], &ends[1]) > 0.0f) {
		g_collisionManager.PointsBounds(&this->query.bounds, ends, 2);
		g_collisionManager.addQuery(&this->query, -1);
		return;
	}
	this->query.results.stageResultCnt = 0;
	this->query.results.objectResultCnt = 0;
}

// Address: 0x000DB0F0
// Status: matching
// Tests the last segment of the ring against the stage; the first hit is
// kept as the new direction. The two points are one array: separate locals
// are laid out in another order.
void CTrailEffect::TestLastSegment() {
	if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt > 0) {
		D3DVECTOR segment[2];
		SegmentHits probe;
		segment[0] = this->effects[this->head].position;
		segment[1] = this->effects[this->tail].position;
		if (g_collisionManager.TraceSegment(&this->query.results, &segment[0], &segment[1], &probe, 0xFFFF, -1)) {
			if (!(this->flags & 2)) {
				void * hit;
				if (g_collisionManager.NearestContact(&probe, &hit) == 0) {
					this->hit = ((SegmentStageHit *)hit)->point;
				} else {
					this->hit = ((SegmentObjectHit *)hit)->point;
				}
				MakeTrail(&this->hit, &this->effects[this->tail].velocity);
				this->flags |= 2;
			}
			if (this->tail != this->head) {
				CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
				if (effects != NULL) {
					effects->DeleteEffect(this->effects[this->tail].handle);
				}
				this->tail++;
				if (this->tail >= 60) {
					this->tail = 0;
				}
			}
		}
	}
}

// Address: 0x000DB260
// Status: matching
// Makes the action under the mission object and hands it two points; -1 when
// there is no free id.
int __cdecl MakeTrailAction(D3DVECTOR * a, D3DVECTOR * b) {
	CActBase * mission = g_lpActMan->GetAction(eACTID_MISSION);
	int id = g_lpActMan->GetFreeActionID(eACTID_EFFECT_MIN, eACTID_EFFECT_MAX);
	if (id >= 0) {
		CTrailEffect * action = new CTrailEffect(mission, (eACTID)id, (eACTFLAG)0);
		if (action != NULL) {
			action->SetNextEffect(a, b);
		}
		return id;
	}
	return -1;
}

// Address: 0x000DB310
// Status: matching
// CTrailEffect::`scalar_deleting_destructor', generated with the vtable.
