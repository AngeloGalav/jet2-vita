/* JSRF Decompilation: JSRF/Actor/ThrownPickup.cpp
Object 0x000C6690-0x000C6B8F: the pickup that flies off, CThrownPickup (vtable
0x001CE030, an action that makes a PickupList of one pickup and moves it),
and the function that throws two of them.
*/

#include <string.h>
#include "ThrownPickup.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"

// The original treats PopMatrix as a function that cannot throw (the unwind state
// is not reset before the call at the end of 0x000C6950).
// Layout: stand-in (PopMatrix is declared again with throw() for this file alone, only for the unwind state of one call)
void __fastcall PopMatrix() throw();

// Address: 0x000C6690
// Status: matching
// A pickup of a type at a position, flying along the velocity: its PickupList
// is made at once. The locals are declared ahead of the first store and the position of
// the pickup is copied after the query mask, radius and list count, as in the original.
CThrownPickup::CThrownPickup(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, D3DVECTOR * position, D3DVECTOR * velocity, DWORD type)
	: CActBase(lpParent, ActID, Flags) {
	OffCnt list;
	MissionBinPickup pickup;
	this->position = *position;
	this->previous = *position;
	this->velocity = *velocity;
	this->state = 0;
	this->settleFrames = 0;
	this->flightFrames = 0;
	this->bounces = 0;
	memset(&this->query, 0, sizeof(this->query));
	list.offset.p = &pickup;
	this->query.mask = 0xC3F;
	this->radius = 4.0f;
	list.count = 1;
	pickup.position = this->previous;
	pickup.type = type;
	this->pickupList = spawnPickupList(this, &list);
}

// Address: 0x000C67A0
// Status: matching
// Puts the box of the query around the pickup at its position.
void CThrownPickup::PlaceQueryBox() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	D3DVECTOR up;
	up.x = 0.0f;
	up.y = this->radius;
	up.z = 0.0f;
	TransformVertex(&this->center.x, &up.x);
	g_collisionManager.makeAABB(&this->query.bounds, &this->center, 1, this->radius);
	g_collisionManager.addQuery(&this->query, -1);
	PopMatrix();
}

// Address: 0x000C6820
// Status: matching
// Bounces off the contact of the query (losing 30% of the velocity) and moves
// the pickup out of it; falls when there is none; ends after a time once it
// has bounced twice.
void CThrownPickup::Bounce() {
	BOOL touched = FALSE;
	if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt > 0) {
		SegmentHits probe;
		void * record;
		if (g_collisionManager.TraceSphere(&this->query.results, &this->center, this->radius, &probe, 0xFFFF, -1)) {
			int kind = g_collisionManager.NearestContact(&probe, &record);
			if (kind == 0) {
				SegmentStageHit * hit = (SegmentStageHit *)record;
				vProd(&this->velocity, &this->velocity, 0.7f);
				vAddProd(&this->velocity, &hit->normal, vDot(&this->velocity, &hit->normal) * -2.0f);
				vAdd(&this->position, &hit->offset);
			} else {
				SegmentObjectHit * hit = (SegmentObjectHit *)record;
				vProd(&this->velocity, &this->velocity, 0.7f);
				vAddProd(&this->velocity, &hit->normal, vDot(&this->velocity, &hit->normal) * -2.0f);
				vAdd(&this->position, &hit->offset);
			}
			touched = TRUE;
			this->bounces++;
		}
	}
	this->previous = this->position;
	if (!touched) {
		this->velocity.y = this->velocity.y - 1.0f / 18.0f * g_step;
	}
	if (this->bounces >= 2 && g_frame) {
		this->settleFrames++;
		if (this->settleFrames > 0x3C) {
			this->state = 1;
		}
	}
}

// Address: 0x000C6950
// Status: matching
void __cdecl SpawnPickupPair(D3DVECTOR * position, D3DVECTOR * direction) {
	CActBase * mission = g_lpActMan->GetAction(eACTID_MISSION);
	int angle = ATan(direction->x, direction->z);
	PushIdentityMatrix();
	RotateY(angle);
	D3DVECTOR spawn = *position;
	D3DVECTOR offset;
	TransformNormal(&offset.x, &g_pickupRightOffset_MAYBE.x);
	vAddProd(&spawn, &offset, 10.0f);
	new CThrownPickup(mission, (eACTID)-1, (eACTFLAG)0, &spawn, &offset, 1);
	spawn = *position;
	TransformNormal(&offset.x, &g_pickupLeftOffset_MAYBE.x);
	vAddProd(&spawn, &offset, 10.0f);
	new CThrownPickup(mission, (eACTID)-1, (eACTFLAG)0, &spawn, &offset, 1);
	PopMatrix();
}

// Address: 0x000C6A90
// Status: matching
// Takes the position from the pickup while it flies, and moves it on; ends
// after 1200 frames or when its PickupList is gone.
void CThrownPickup::Exec0Default() {
	TICK_EVERY(this);
	PickupList * list = (PickupList *)g_lpActMan->GetAction(this->pickupList);
	if (list == NULL) {
		this->state = 2;
	}
	switch (this->state) {
	case 0:
		if (g_frame) this->flightFrames++;
		if (this->flightFrames < 0x4B0) {
			list->allocatedPickups->position = this->previous;
			PushMatrix();
			SetTranslateTransformedCoord(&this->previous.x);
			g_collisionManager.setupSphereCollider(list->allocatedPickups->query.collider, &g_colliderSphereTemplatePickup);
			PopMatrix();
			// this tick's share of the move; the fall as FallMove of the other thrown things: the frame's move at 60 Hz
			this->position.x = this->previous.x + this->velocity.x * g_step;
			this->position.y = this->previous.y + (this->velocity.y + 1.0f / 18.0f * (1.0f - g_step) * 0.5f) * g_step;
			this->position.z = this->previous.z + this->velocity.z * g_step;
			this->PlaceQueryBox();
		} else {
			this->state = 2;
		}
		break;
	case 2:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x000C6B50
// Status: matching
void CThrownPickup::Exec1Default() {
	PickupList * list = (PickupList *)g_lpActMan->GetAction(this->pickupList);
	if (list != NULL) {
		if (list->allocatedPickups->visible != 0) {
			if (this->state == 0) {
				this->Bounce();
			}
		} else {
			this->state = 2;
		}
	}
}

// Address: 0x00216228
D3DVECTOR g_pickupRightOffset_MAYBE = { 0.4f, 1.0f, 0.0f };

// Address: 0x00216234
D3DVECTOR g_pickupLeftOffset_MAYBE = { -0.4f, 1.0f, 0.0f };
