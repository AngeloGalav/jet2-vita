/* JSRF Decompilation: JSRF/Actor/TagWalkerSlots.cpp
The object after CPaintWalker_MAYBE: the order the compiler emits CPaintWalker_MAYBE in ends there.
*/

#include <string.h>
#include <math.h>
#include "CPaintWalker_MAYBE.hpp"
#include "../Core/TickRate.hpp"


// Address: 0x000E9200
// Status: matching
void CPaintWalker_MAYBE::Animate_MAYBE() {
	this->BlendAnimations();
	this->turn = this->owner->angles.y;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	RotateX(this->owner->angles.x);
	RotateZ(this->owner->angles.z);
	this->QueueCollision();
	if (g_frame && this->tag != -1 && !(this->owner->flags & 1)) {
		if (this->owner->playerDistance < 100.0f) {
			g_lpTagManager.SetTagActive(this->tag, TRUE);
			g_missionGeometry->RefreshTagPosition(this->tag);
		} else {
			g_lpTagManager.SetTagActive(this->tag, FALSE);
		}
	}
	PopMatrix();
}

// Address: 0x000E92B0
// Status: matching
void CPaintWalker_MAYBE::Settle_MAYBE() {
	this->SettleCorners();
	if (!(this->owner->flags & 0x2000)) {
		// the tag and the points are the frame's
		if (g_frame) {
			if (g_missionGeometry->UpdateTag((UINT *)&this->tag, &this->tagGlowTo_MAYBE, &this->tagFraction)) {
				this->owner->flags |= 0x2000;
				this->state = 6;
				this->owner->GiveBackCount(1);
				this->pointHeld = 1;
			} else {
				AddManagerPoint(this->owner->kind, &this->owner->position);
			}
			if (this->point != -1) {
				D3DVECTOR place = this->owner->position;
				place.y += 10.0f;
				g_pointRegistry.SetPointPosition(this->point, &place);
			}
		}
		this->lastSpeed = this->owner->speed;
	}
}

// Address: 0x000E9380
// Status: matching
void CPaintWalker_MAYBE::ChasePlayer() {
	this->WalkToPlayer();
	if (!this->IsOnRoute(1) || !this->owner->IsPlayerInRegion() || !g_missionGeometry->IsPlayerReachable()) {
		this->state = 2;
	}
}
