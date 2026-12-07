/* JSRF Decompilation: JSRF/Actor/CPointWalker.cpp
Object 0x000CD1E0-0x000CD8AD: the state machine CPointWalker (vtable 0x001CE364) that
walks a mission object along a list of points. The object ends with the
scalar deleting destructor 0x000CD890 (0x000CD8AD):
the constructor 0x000CD7D0 and the slots 0x000CD800, 0x000CD850 follow the
helpers, and the destructor body is the one of the base CMissionComponent_MAYBE (0x000E7EB0,
which the scalar deleting destructor calls). The next function, 0x000CD8B0, is
the callback of the object of CChaseWalker_MAYBE. 0x000CD310 is not a slot: it is
called from 0x000CD850 and from objects that derive from the class. 0x000CD720
is a plain function (stdcall, three arguments) between the methods; 0x000CD5C0
is called by the slots 0x000CD800 and 0x000CD850 and by classes of other
objects. Slots 8 and 9 are pure.
*/

#include <string.h>
#include "CPointWalker.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x000CD1E0
// Status: matching
// Runs the state function of the current state, then the pure slot 8.
void CPointWalker::Update() {
	(this->*this->states[this->state])();
	this->Animate_MAYBE();
}

// Address: 0x000CD200
// Status: matching
void CPointWalker::LateUpdate_MAYBE() {
	this->Settle_MAYBE();
}

// Address: 0x000CD210
// Status: matching
// Puts the object on the first point of the list, facing the second.
void CPointWalker::State0() {
	this->index = 1;
	this->step = 1;
	this->nearest = 1;
	this->heading = this->points->heading;
	this->owner->verticalSpeed = 0;
	this->owner->speed = 0;
	this->owner->flags |= 0x420000;
	this->nextHeading = this->points[this->index].heading;
	this->position = this->points->position;
	this->owner->position = this->points->position;
	D3DVECTOR next = this->points[1].position;
	D3DVECTOR toNext;
	toNext.x = next.x - this->position.x;
	toNext.y = next.y - this->position.y;
	toNext.z = next.z - this->position.z;
	g_missionGeometry->TurnTowards(&this->owner->angles.x, &toNext, 0x8000);
	this->turnSpeed = 0;
	this->state = 1;
	this->light = g_lightStack.LightValue(&this->owner->position, -1);
}

// Address: 0x000CD310
// Status: matching
// Raises the speed of the object by a step toward the limit, or lowers it.
void CPointWalker::AdjustSpeed(float limit) {
	if (this->owner->speed < limit) {
		this->owner->speed += this->params->accel * g_step;
		if (this->owner->speed > limit) {
			this->owner->speed = limit;
		}
		this->owner->flags |= 0x40000;
		return;
	}
	this->owner->speed -= this->params->decel * g_step;
	if (this->owner->speed < limit) {
		this->owner->speed = limit;
	}
	this->owner->flags &= ~0x40000;
}

// Address: 0x000CD390
// Status: matching
// The store of the new turn to +0x64 is written in both arms (identical arms,
// docs/compiler.md) and the current yaw is read into a local before the call:
// with one store after the if, VC7 stores the turn before pushing it and loads
// the helper object ahead of the target.
// Turns the object toward the direction by a limited angle; TRUE when it is
// within the distance of the point.
BOOL CPointWalker::TurnTowardPoint(int * angles, float distance, float * direction) {
	if (distance < this->params->reachDistance) {
		return TRUE;
	}
	if (!(this->owner->flags & 0x80)) {
		int target = ATan(direction[0], direction[2]);
		int turn = g_missionGeometry->AngleDifference(angles[1], target);
		turn = max(turn, -turn);
		if (this->turnSpeed < turn) {
			int fastest = this->params->maxTurn;
			if (turn > fastest) {
				turn = fastest;
			}
			// the turn speed and the turn are whole angle units a frame: a tick takes its share, the rest is kept
			turn = g_missionGeometry->MoveAngleTowards(this->turnSpeed, turn, TickWhole(TickRest(this, 100), (float)this->params->turnStep));
			this->turnSpeed = turn;
		} else {
			this->turnSpeed = turn;
		}
		int yaw = angles[1];
		angles[1] = g_missionGeometry->MoveAngleTowards(yaw, target, TickWhole(TickRest(this, 101), (float)turn));
	}
	return FALSE;
}

// Address: 0x000CD440
// Status: matching
// Walks toward the current point; goes to the next (backwards or forwards,
// wrapping) when the slot 12 says the point is reached.
float CPointWalker::WalkTowardPoint() {
	D3DVECTOR toPoint;
	vDiff(&toPoint, &this->points[this->index].position, &this->position);
	float distance = vNorm(&toPoint);
	if (this->TurnTowardPoint(&this->owner->angles.x, distance, &toPoint.x)) {
		this->index = this->index + this->step;
		if (this->index == -1) {
			this->index = this->count - 1;
		} else if ((UINT)this->index >= this->count) {
			this->index = 0;
		}
	}
	g_missionGeometry->DirectionFromAngles(&this->owner->angles.x, &this->direction.x);
	vAddProd(&this->position, &this->direction, this->owner->speed * g_step);
	return distance;
}

// Address: 0x000CD4F0
// Status: matching
// The same walk in the XZ plane.
float CPointWalker::WalkTowardPointXZ() {
	D3DVECTOR toPoint;
	toPoint.x = this->points[this->index].position.x - this->position.x;
	toPoint.y = 0.0f;
	toPoint.z = this->points[this->index].position.z - this->position.z;
	float distance = FSqrt(toPoint.x * toPoint.x + toPoint.z * toPoint.z);
	if (this->TurnTowardPoint(&this->owner->angles.x, distance, &toPoint.x)) {
		this->index = this->index + this->step;
		if (this->index == -1) {
			this->index = this->count - 1;
		} else if ((UINT)this->index >= this->count) {
			this->index = 0;
		}
	}
	g_missionGeometry->DirectionFromAngles(&this->owner->angles.x, &this->direction.x);
	this->position.x += this->direction.x * this->owner->speed * g_step;
	this->position.z += this->direction.z * this->owner->speed * g_step;
	return distance;
}

// Address: 0x000CD5C0
// Status: matching
// Each side of the walk tests for the end with != and steps in the then-arm,
// the arrival test in the else; the back copy is declared first. Written the
// other way round (arrival first), VC7 puts the back index in edx and the
// forward index in ecx.
// Finds the point of the list nearest to the player and, from it, which way
// along the list the object walks: the neighbour (previous or next) that the
// walk reaches first. The distances of the walk around the list from each
// neighbour to the nearest point are summed until one side gets there.
void CPointWalker::ChooseWalkDirection() {
	UINT nearest = 0;
	D3DVECTOR * player = &g_missionPlayer->playerPosition;
	float best = vDistSquared(&this->points->position, player);
	for (UINT i = 1; i < this->count; i++) {
		float d = vDistSquared(&this->points[i].position, player);
		if (d < best) {
			best = d;
			nearest = i;
		}
	}
	this->nearest = nearest;
	int back;
	int forward;
	if (this->step >= 0) {
		forward = this->index;
		if (forward != 0) {
			back = forward - 1;
		} else {
			back = this->count - 1;
		}
	} else {
		back = this->index;
		if (back != (int)this->count - 1) {
			forward = back + 1;
		} else {
			forward = 0;
		}
	}
	float backDist = vDist(player, &this->points[back].position);
	float forwardDist = vDist(player, &this->points[forward].position);
	int walkBack = back;
	int walkForward = forward;
	for (;;) {
		if (walkBack != (int)this->nearest) {
			if (walkBack == 0) {
				walkBack = this->count;
			}
			walkBack--;
			backDist += this->points[walkBack].segmentLength;
		} else {
			if (backDist <= forwardDist) {
				this->index = back;
				this->step = -1;
				return;
			}
		}
		if (walkForward != (int)this->nearest) {
			if (walkForward != (int)this->count - 1) {
				walkForward++;
			} else {
				walkForward = 0;
			}
			forwardDist += this->points[walkForward].segmentLength;
		} else {
			if (forwardDist <= backDist) {
				this->index = forward;
				this->step = 1;
				return;
			}
		}
	}
}

// Address: 0x000CD720
// Status: matching
// Finds the record whose mask has a bit of the argument and whose distance is
// the least below 1000; the second list only wins with a smaller distance.
// Returns whether the record came from the second list.
BOOL CPointWalker::FindHitWithFlags(SegmentHits * lists, void ** found, DWORD mask) {
	BOOL second = FALSE;
	float best = 1000.0f;
	*found = NULL;
	for (UINT i = 0; i < lists->stageCnt; i++) {
		if ((lists->stage[i].flags & mask) && lists->stage[i].distance < best) {
			best = lists->stage[i].distance;
			*found = &lists->stage[i];
		}
	}
	for (UINT i = 0; i < lists->objectCnt; i++) {
		SegmentObjectHit * record = &lists->object[i];
		if ((mask & record->tri.flags) && record->tri.distance < best) {
			second = TRUE;
			best = record->tri.distance;
			*found = record;
		}
	}
	return second;
}

// Address: 0x000CD7D0
// Status: matching
CPointWalker::CPointWalker() {
	this->nearest = 0;
	this->index = 0;
	this->counter = 0;
	this->soundHandle_MAYBE = 0;
	this->secondSoundHandle_MAYBE = 0;
	this->state = 0;
	this->pointHeld = 0;
	memset(&this->direction, 0, sizeof(this->direction));
}

// The empty destructor: the linker folded it into the identical one of
// CMemberDrawer at 0x000E7EB0. The scalar deleting destructor waits for it.
CPointWalker::~CPointWalker() {
}

// Address: 0x000CD800
// Status: matching
// Starts the walk: puts the speed of the first point on the object and finds
// which way to go.
void CPointWalker::State1() {
	if (this->owner->IsPlayerInRegion()) {
		this->owner->speed = this->points->speed;
		this->owner->flags &= ~0x100;
		this->owner->flags &= ~1;
		this->state = 2;
		this->counter = 0;
		this->ChooseWalkDirection();
	}
}

// Address: 0x000CD850
// Status: matching
// Every 61 frames looks for the way again, then walks.
void CPointWalker::State2() {
	if (g_frame) {
		int count = this->counter;
		this->counter = count + 1;
		if (count > 0x3C) {
			this->ChooseWalkDirection();
			this->counter = 0;
		}
	}
	this->AdjustSpeed(1.388888836f);
	this->stepDistance = this->WalkTowardPointXZ();
}

// Address: 0x000CD890
// Status: matching
// CPointWalker::`scalar_deleting_destructor'.
