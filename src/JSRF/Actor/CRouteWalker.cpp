/* JSRF Decompilation: JSRF/Actor/CRouteWalker.cpp
Object 0x000CBCD0-0x000CD1DF: the state machine CRouteWalker (vtable
0x001CE320) that walks a mission object (CFlock) along its route and
over the ground, with its abstract base CMissionComponent_MAYBE (vtable 0x001CE304).


Order. The file is written in the order of the vtable, the helpers behind it.
The states and helpers that call nothing come out first, with the thunks of
the state table at the end of that pass. The scalar deleting destructor of the
base waits for the base's destructor, which is defined behind its class; the
destructor waits for the inline stopSound and the slots 0, 9 and 15 and three
helpers for the helpers they call; the destructor's scalar deleting
destructor and the slots that call those three come last. The constructor
comes out in the second pass too, between 0x000CC600 and the destructor,
though it refers to nothing but its base: it waits as the first function to
use a constructor the compiler writes.
The base's destructor defined behind the constructor in this file gives the
same order, but the other objects that derive from the base expand that
destructor, so it is in the header.
*/

#include <string.h>
#include "CRouteWalker.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"


// Address: 0x000CC620
// Status: matching
CRouteWalker::CRouteWalker() {
	this->state = 0;
	this->handle = -1;
	memset(&this->baseDirection_MAYBE, 0, sizeof(this->baseDirection_MAYBE));
	memset(&this->floor, 0, sizeof(this->floor));
	this->floor.mask = 0x41B;
	memset(&this->around, 0, sizeof(this->around));
	this->around.mask = 0x824;
	this->radius = 7.0f;
}

// Address: 0x000CD030
// Status: matching
// CRouteWalker::`scalar_deleting_destructor'.

// Address: 0x000CC680
// Status: matching
CRouteWalker::~CRouteWalker() {
	this->stopSound();
}

// Address: 0x000CC600
// Status: matching
// CMissionComponent_MAYBE::`scalar_deleting_destructor'.

// Address: 0x000CC6E0
// Status: matching
// Runs the state function of the current state, then queues the collision
// queries and plays the sound of the moving group (louder with more nodes).
void CRouteWalker::Update() {
	UINT flags = this->owner->flags;
	if (flags & 0x20) {
		this->stopSound();
		return;
	}
	CPathNode * node = this->owner->first;
	if (flags & 0x10) {
		for (; node != NULL; node = node->next) {
			node->flags |= 0x10;
		}
		if (this->owner->chainPrev != NULL) {
			this->owner->chainPrev = this->owner->chainNext;
		}
		if (this->owner->chainNext != NULL) {
			this->owner->chainNext = this->owner->chainPrev;
			this->owner->chainNext->target = &g_missionPlayer->playerPosition;
		}
		this->owner->chainPrev = NULL;
		this->owner->chainNext = NULL;
		this->state = 11;
	}
	(this->*g_routeWalkerStates[this->state])();
	if (this->owner->flags & 0x20) {
		for (node = this->owner->first; node != NULL; node = node->next) {
			node->flags |= 0x20;
		}
	}
	PushIdentityMatrix();
	UINT count = 0;
	PushMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	int i = 0;
	for (node = this->owner->first; node != NULL; node = node->next) {
		TransformVertex(&node->origin.x, &this->owner->formation[i].x);
		if (node->flags & 0x40) {
			count++;
		}
		i++;
	}
	TransformVertex(&this->owner->followPoint.x,&this->owner->formation[this->owner->memberCount].x);
	PopMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	this->QueueCollisionQueries();
	if (this->owner->first == NULL && (UINT)this->owner->memberCount > 0) {
		count = this->owner->memberCount;
	}
	if (count > 0) {
		if (this->owner->speed > 0.0f && this->owner->playerDistance < 100.0f) {
			if (this->handle != -1) {
				this->owner->PlaySoundAt(this->handle, &this->owner->position);
			} else if (!g_frame) {
				// a sound is asked for once a frame
			} else if (count > 3) {
				this->handle = this->owner->RunCallback(2, &this->owner->position);
			} else if (count > 1) {
				this->handle = this->owner->RunCallback(1, &this->owner->position);
			} else {
				this->handle = this->owner->RunCallback(0, &this->owner->position);
			}
		} else {
			count = 0;
		}
	}
	if (count == 0) {
		this->owner->StopSoundHandle(&this->handle);
	}
	PopMatrix();
}

// Address: 0x000CD050
// Status: matching
void CRouteWalker::LateUpdate_MAYBE() {
	this->PlaceOnFloor();
}

// Address: 0x000CBCD0
// Status: matching
// State 0: puts the object at its start.
void CRouteWalker::PlaceAtStart() {
	this->position = this->owner->home;
	this->owner->position = this->owner->home;
	this->owner->verticalSpeed = 0;
	this->owner->speed = 0;
	this->owner->angles = this->owner->homeAngles;
	this->owner->chainNext = NULL;
	this->owner->chainPrev = NULL;
	this->owner->target = &g_missionPlayer->playerPosition;
	this->arriveLimit_MAYBE = this->params->arriveDistance_MAYBE;
	this->owner->timer = 0;
	this->counter = 0;
	this->state = 1;
	this->owner->flags |= 0x101;
}

// Address: 0x000CBD90
// Status: matching
// State 1: leaves it when the nodes of the path no longer wait for it.
void CRouteWalker::WaitForPath() {
	CPathNode * node;
	if (this->owner->flags & 0x100) {
		node = this->owner->first;
		while (node != NULL) {
			if (g_missionGeometry->IsSphereInView_MAYBE(&node->sphere, this->params->goneDistance)) {
				return;
			}
			node = node->next;
		}
		this->owner->flags &= ~0x100;
		for (node = this->owner->first; node != NULL; node = node->next) {
			node->flags &= ~0x100;
		}
	}
	if (this->owner->IsPlayerInRegion()) {
		node = this->owner->first;  // loaded before the flag store, as in the original
		this->owner->flags &= ~1;
		for (; node != NULL; node = node->next) {
			node->flags &= ~1;
		}
		this->state = 2;
		this->owner->RunCallback(8, &this->owner->position);
	}
}

// Address: 0x000CBE60
// Status: matching
// State 2: looks for the box of the graph that the object is in.
void CRouteWalker::LocateInGraph() {
	this->counter = 0;
	this->owner->startNode = g_graphSearch->FindContainingBox(&this->owner->position.x);
	if (this->owner->startNode < 0) {
		int node = g_graphSearch->FindContainingBox(&this->spot.x);
		if (node < 0) {
			if (this->owner->speed > 0.0f) {
				this->owner->speed -= this->params->decelStep * g_step;
				if (this->owner->speed < 0.0f) {
					this->owner->speed = 0.0f;
				}
			}
		} else {
			this->owner->target = &g_graphSearch->graph->nodes[node].center;
			this->state = 6;
		}
	} else {
		int result = this->owner->UpdateRoute();
		if (result == 0) {
			this->state = 5;
		} else {
			this->state = (result != 1) ? 3 : 4;
		}
	}
}

// Address: 0x000CBF20
// Status: matching
// State 3: slows down, falls with the object and waits for the end of the time.
void CRouteWalker::SlowAndWait() {
	if (this->owner->speed > 0.0f) {
		this->owner->speed -= this->params->decelStep * g_step;
		if (this->owner->speed < 0.0f) {
			this->owner->speed = 0.0f;
		}
	}
	if (this->owner->flags & 0x80) {
		this->position.y += this->owner->verticalSpeed * g_step;
	}
	if (g_frame && this->counter++ > this->params->waitFrames) {
		this->state = 2;
	}
}

// Address: 0x000CC910
// Status: matching
// State 4: walks the route; stops when the player is near and the object may
// be seen (state 9).
void CRouteWalker::PatrolRoute() {
	if (g_missionPlayer->playerBox >= 0 && g_missionGeometry->IsPlayerReachable() && this->params->seeDistance > vDist(&g_missionPlayer->playerPosition, &this->owner->position)) {
		this->state = 9;
		this->owner->flags |= 2;
		this->IsFacingPlayerDirection();
		if (this->owner->chainPrev == NULL) {
			return;
		}
		this->owner->chainPrev->chainNext = NULL;
		this->owner->chainPrev = NULL;
		this->owner->target = &g_missionPlayer->playerPosition;
		return;
	}
	if (g_frame && this->counter++ > this->params->waitFrames) {
		this->state = 2;
	}
	if (this->WalkRoute()) {
		this->RaiseSpeedToLimit(this->params->walkSpeed);
		if (this->owner->chainPrev == NULL) {
			if (g_frame) {
				this->owner->timer++;
				this->JoinChain();
			}
			return;
		}
	} else {
		if (this->owner->speed > 0.0f) {
			this->owner->speed -= this->params->decelStep * g_step;
			if (this->owner->speed < 0.0f) {
				this->owner->speed = 0.0f;
			}
		}
		this->state = 2;
	}
}

// Address: 0x000CD060
// Status: matching
// State 5: follows the route to the point; leaves for state 9 when the player
// comes near.
void CRouteWalker::FollowToPoint() {
	if (this->owner->chainPrev == NULL && g_frame) {
		this->JoinChain();
		this->owner->timer++;
	}
	this->owner->playerDistance = this->StepTowardTarget();
	CFlock * owner = this->owner;
	if (owner->playerDistance < 0.0f || owner->startNode != g_graphSearch->FindContainingBox(&owner->target->x)) {
		this->state = 2;
		goto leave;
	}
	if (owner->chainPrev != NULL) {
		if (owner->playerDistance <= this->params->holdDistance_MAYBE) {
			owner->flags |= 0x40;
			return;
		}
	}
	if (owner->chainPrev != NULL && owner->playerDistance > this->params->holdDistance_MAYBE) {
		goto leave;
	}
	if (owner->playerDistance <= this->params->seeDistance && g_missionGeometry->IsPlayerReachable()) {
		this->state = 9;
		this->owner->flags |= 2;
		this->IsFacingPlayerDirection();
	}
	return;
leave:
	owner->flags &= ~0x40;
}

// Address: 0x000CD140
// Status: matching
// State 6.
void CRouteWalker::ApproachTarget() {
	this->RaiseSpeedToLimit(this->params->walkSpeed);
	this->AccelerateTowardTarget();
	this->owner->startNode = g_graphSearch->FindContainingBox(&this->owner->position.x);
	if (this->owner->startNode >= 0) {
		this->state = 2;
		this->owner->target = &g_missionPlayer->playerPosition;
	}
}

// Address: 0x000CD1A0
// Status: matching
// State 9.
void CRouteWalker::ChasePlayer() {
	if (!(this->owner->flags & 2)) {
		this->state = 10;
		return;
	}
	this->owner->flags |= 0x20000;
	if (!(this->owner->flags & 8)) {
		this->owner->playerDistance = this->StepTowardTarget();
	}
}

// The state functions by state number (states 7, 8, 13 and 15 do not exist);
// the pointers to virtual members make the compiler emit the vcall thunks
// 0x000CC580-0x000CC5F0.

// Address: 0x000CBF90
// Status: matching
void CRouteWalker::EndChase() {
	this->owner->timer = 0;
	this->owner->flags &= ~0x20000;
	this->owner->flags &= ~0x400;
	this->state = 2;
}

// Address: 0x000CBFC0
// Status: matching
void CRouteWalker::CheckKey_MAYBE() {
	if (this->owner->flags & 0x100) {
		this->owner->flags |= 0x20;
		this->state = 12;
		return;
	}
	if (!this->owner->IsInRange_MAYBE(this->params->goneDistance)) {
		this->owner->flags |= 0x20;
		this->state = 12;
		return;
	}
	this->owner->flags &= ~0x10;
	this->state = 12;
}

// Address: 0x000CCA40
// Status: matching
// State 12.
void CRouteWalker::WalkOnRoute() {
	CPathNode * node = this->owner->first;
	if (!(this->owner->flags & 0x20)) {
		for (; node != NULL; node = node->next) {
			if (!(node->flags & 0x40000)) {
				break;
			}
		}
		if (node == NULL) {
			this->owner->flags |= 0x20;
		}
		float limit = this->params->walkSpeed;
		if (this->owner->speed < limit + limit) {
			float step = this->params->accelStep;
			this->owner->speed = (step + step) * g_step + this->owner->speed;
			limit = this->params->walkSpeed;
			limit = limit + limit;
			if (limit < this->owner->speed) {
				this->owner->speed = limit;
			}
		}
		if (!this->WalkRoute()) {
			this->owner->flags |= 0x20;
			this->owner->speed = 0.0f;
		}
	}
}

// Address: 0x000CC020
// Status: matching
void CRouteWalker::WaitIdle() {
	if (g_frame && ++this->counter > this->params->idleFrames_MAYBE) {
		this->state = 2;
	}
}

// Address: 0x00216398
RouteWalkerState g_routeWalkerStates[16] = {
	&CRouteWalker::PlaceAtStart, &CRouteWalker::WaitForPath, &CRouteWalker::LocateInGraph, &CRouteWalker::SlowAndWait,
	&CRouteWalker::PatrolRoute, &CRouteWalker::FollowToPoint, &CRouteWalker::ApproachTarget, NULL,
	NULL, &CRouteWalker::ChasePlayer, &CRouteWalker::EndChase, &CRouteWalker::CheckKey_MAYBE,
	&CRouteWalker::WalkOnRoute, NULL, &CRouteWalker::WaitIdle, NULL
};

// Address: 0x002163D8
// The chase tag's mark (0xA8 bytes), read by CChaseWalker's tag record
TagMarkSource g_chaseTagMark_MAYBE = {
	{ {
		{ -30.0f, -18.226965f, -39.858143f },
		{ -30.0f, 21.773045f, -39.858143f },
		{ 30.0f, 21.773045f, -39.858143f },
		{ 30.0f, -18.226965f, -39.858143f },
		{ -30.0f, -18.226965f, 0.141845f },
		{ 30.0f, -18.226965f, -39.858143f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f }
	} },
	{ 0.0f, 12.080169f, -2.320136f },
	{ 0.0f, 3.680262f, -5.760337f }
};

// Address: 0x000CCAE0
// Status: matching
// Assign slowest before nearLimit in both branches to keep their values in
// the same x87 stack order at the merge (the reverse order spills slowest).
// The speed is read as the float member it is: through a cast the load of params comes behind it.
// Moves toward the point at 0xA8 of the object by one frame (speed up when far,
// slow down when near, follow the object before it in the chain); returns the
// distance left, or -1 when the step would leave the graph.
float CRouteWalker::StepTowardTarget() {
	D3DVECTOR * target = this->owner->target;
	D3DVECTOR direction;
	direction.x = target->x - this->position.x;
	direction.y = 0.0f;
	float * speed = &this->owner->speed;
	direction.z = target->z - this->position.z;
	float distance = direction.x * direction.x + direction.z * direction.z;
	distance = FSqrt(distance);
	float slowest;
	float nearLimit;
	if (this->owner->chainPrev != NULL) {
		slowest = this->owner->chainPrev->speed;
		nearLimit = this->params->followDistance_MAYBE;
	} else {
		slowest = FAbs(g_missionPlayer->playerSpeed);
		nearLimit = this->params->nearDistance_MAYBE;
	}
	if (distance < nearLimit) {
		if (distance < this->arriveLimit_MAYBE) {
			this->arriveLimit_MAYBE = this->params->arriveDistanceNear_MAYBE;
			if (slowest > this->params->chaseSpeed) {
				*speed = this->params->chaseSpeed;
			} else {
				*speed = slowest;
			}
			if (distance < *speed) {
				*speed = distance;
			}
		} else {
			this->arriveLimit_MAYBE = this->params->arriveDistance_MAYBE;
			if (slowest < *speed) {
				*speed -= this->params->decelStep * g_step;
				if (*speed < slowest) {
					*speed = slowest;
				}
			}
		}
	} else {
		this->arriveLimit_MAYBE = this->params->arriveDistance_MAYBE;
		if (this->owner->flags & 2) {
			this->RaiseSpeedToLimit(this->params->chaseSpeed);
		} else {
			this->RaiseSpeedToLimit(this->params->walkSpeed);
		}
	}
	if (*speed < 0.0f) {
		*speed = 0.0f;
	}
	if (this->owner->flags & 0x200) {
		g_missionGeometry->TurnToSide(&this->direction.x, &this->owner->angles.x, 1);
	} else {
		g_missionGeometry->TurnTowards(&this->owner->angles.x, &direction, TickWhole(TickRest(this, 102), (float)this->params->turnStep));
	}
	g_missionGeometry->DirectionFromAngles(&this->owner->angles.x, &direction.x);
	D3DVECTOR next;
	next.x = direction.x * *speed * g_step + this->position.x;
	next.y = this->owner->verticalSpeed * g_step + this->position.y;
	next.z = direction.z * *speed * g_step + this->position.z;
	int node = g_graphSearch->FindContainingBox(&next.x);
	if (node < 0) {
		return -1.0f;
	}
	this->spot = this->owner->position;
	this->owner->startNode = node;
	this->position = next;
	this->heading = direction;
	return distance - *speed;
}

// Address: 0x000CCD10
// Status: matching
// The move of StepTowardTarget toward the same point without the changes of speed
// except the rise to the limit.
void CRouteWalker::AccelerateTowardTarget() {
	D3DVECTOR * target = this->owner->target;
	D3DVECTOR direction;
	direction.x = target->x - this->position.x;
	direction.y = 0.0f;
	float * speed = &this->owner->speed;
	direction.z = target->z - this->position.z;
	this->RaiseSpeedToLimit(this->params->walkSpeed);
	if (this->owner->flags & 0x200) {
		g_missionGeometry->TurnToSide(&this->direction.x, &this->owner->angles.x, 1);
	} else {
		g_missionGeometry->TurnTowards(&this->owner->angles.x, &direction, TickWhole(TickRest(this, 102), (float)this->params->turnStep));
	}
	g_missionGeometry->DirectionFromAngles(&this->owner->angles.x, &direction.x);
	D3DVECTOR next;
	next.x = direction.x * *speed * g_step + this->position.x;
	next.y = this->owner->verticalSpeed * g_step + this->position.y;
	next.z = direction.z * *speed * g_step + this->position.z;
	this->position = next;
	this->heading = direction;
}

// Address: 0x000CCE00
// Status: matching
// `from` is declared at the top of the function and the probe before the copy: declared
// where it is first used, the copy of the owner's position into the probe loads y before
// the first store. The two tests of the stage and object counts of `around` each call
// PushAwayFromContacts, as the original has two calls.
// Puts the object on the ground below its step: the stage or the object that
// the box below it hits gives the position and the direction of the floor.
void CRouteWalker::PlaceOnFloor() {
	D3DVECTOR from;
	CFlock * owner = this->owner;
	if (owner->speed == 0.0f && owner->verticalSpeed == 0.0f && !(owner->flags & 0x80)) {
		owner->angles.x = 0;
	} else {
		BOOL onGround = FALSE;
		if (this->floor.results.stageResultCnt > 0 || this->floor.results.objectResultCnt > 0) {
			SegmentHits probe;
			from = owner->position;
			from.y += 3.0f;
			D3DVECTOR to = this->position;
			to.y -= 1.0f;
			if (g_collisionManager.TraceSegment(&this->floor.results, &from, &to, &probe, 0xFFFF, -1)) {
				void * hit;
				if (g_collisionManager.NearestContact(&probe, &hit) == 0) {
					this->position = ((SegmentStageHit *)hit)->point;
					this->direction = ((SegmentStageHit *)hit)->normal;
				} else {
					this->position = ((SegmentObjectHit *)hit)->point;
					this->direction = ((SegmentObjectHit *)hit)->normal;
				}
				onGround = TRUE;
			}
		}
		this->owner->flags &= ~0x200;
		if (this->around.results.stageResultCnt > 0) {
			this->PushAwayFromContacts();
		} else if (this->around.results.objectResultCnt > 0) {
			this->PushAwayFromContacts();
		}
		if (onGround) {
			vDiff(&this->owner->offset,&this->position, &this->owner->position);
			this->owner->verticalSpeed = this->owner->offset.y / g_step;   // the rise of a frame
			this->owner->flags &= ~0x80;
		} else {
			if (this->owner->verticalSpeed > 0.0f) {
				this->owner->verticalSpeed = 0.0f;
			}
			this->owner->verticalSpeed -= this->params->fallStep * g_step;
			float limit = -this->params->maxFallSpeed;
			if (this->owner->verticalSpeed < limit) {
				this->owner->verticalSpeed = limit;
			}
			this->owner->angles.x = 0;
			this->owner->flags |= 0x80;
		}
	}
	this->owner->position = this->position;
}

// Address: 0x000CC040
// Status: matching
// Walks toward the next point of the route; TRUE while the route goes on.
// Update the position through a vector pointer, as in WalkToPoint. Direct
// member updates let VC7 hoist the next query's owner address through the
// position stores and change the scheduling of the heading copy.
BOOL CRouteWalker::WalkRoute() {
	CFlock * owner = this->owner;
	RouteStep * route = owner->route;
	D3DVECTOR * target = route->point;
	if (route->node < 0) {
		return FALSE;
	}
	D3DVECTOR direction;
	direction.x = target->x - this->position.x;
	direction.y = 0.0f;
	direction.z = target->z - this->position.z;
	g_missionGeometry->TurnTowards(&owner->angles.x, &direction, TickWhole(TickRest(this, 102), (float)this->params->turnStep));
	float distance = direction.x * direction.x + direction.z * direction.z;
	g_missionGeometry->DirectionFromAngles(&this->owner->angles.x, &direction.x);
	D3DVECTOR * position = &this->position;
	position->x += direction.x * owner->speed * g_step;
	position->y += this->owner->verticalSpeed * g_step;
	position->z += direction.z * owner->speed * g_step;
	this->heading = direction;
	if ((int)g_graphSearch->FindContainingBox(&this->owner->position.x) >= 0) {
		this->spot = this->owner->position;
	}
	// the point is reached within the step of a tick
	if (owner->speed * g_step * (owner->speed * g_step) >= distance) {
		this->owner->startNode = route->node;
		this->owner->route = route->next;
		if (this->owner->route->node < 0) {
			owner->speed = 0.0f;
		}
		RouteStep * next = this->owner->route;
		if (next->kind == 4) {
			return FALSE;
		}
		if (next->next->node < 0) {
			return FALSE;
		}
	}
	return TRUE;
}

// Address: 0x000CC1A0
// Status: matching
// Joins the chain of the objects of its kind that stand in the same box of the
// graph: the one that is nearer to the player goes first.
void CRouteWalker::JoinChain() {
	CFlock * owner = this->owner;
	MissionObjectNode * node = g_missionPlayer->lists[owner->kind];
	if (node == NULL) {
		return;
	}
	while (node->object == owner || (node->object->flags & 0x2001B) || node->object->chainPrev != NULL || node->object->startNode != owner->startNode) {
		node = node->next;
		if (node == NULL) {
			return;
		}
	}
	float ownDistance = vDist(&owner->position, &g_missionPlayer->playerPosition);
	float otherDistance = vDist(&node->object->position, &g_missionPlayer->playerPosition);
	CFlock * first;
	CFlock * second;
	if (otherDistance >= ownDistance) {
		first = this->owner;
		second = node->object;
	} else {
		first = node->object;
		second = this->owner;
	}
	while (first->chainNext != NULL) {
		first = first->chainNext;
	}
	first->chainNext = second;
	second->chainPrev = first;
	second->target = &first->followPoint;
}

// Address: 0x000CC270
// Status: matching
// Queues the two collision queries of a frame, a box around the step of the
// object and a sphere around its position, unless it stands still on the ground.
void CRouteWalker::QueueCollisionQueries() {
	D3DVECTOR steps[2];
	CFlock * owner = this->owner;
	if (owner->speed == 0.0f && owner->verticalSpeed == 0.0f && !(owner->flags & 0x80)) {
		this->floor.results.objectResultCnt = 0;
		this->floor.results.stageResultCnt = 0;
		this->around.results.objectResultCnt = 0;
		this->around.results.stageResultCnt = 0;
		return;
	}
	{
		steps[0] = owner->position;
		steps[0].y += 3.0f;
		steps[1] = this->position;
		steps[1].y -= 1.0f;
		g_collisionManager.PointsBounds(&this->floor.bounds, steps, 2);
		g_collisionManager.addQuery(&this->floor, -1);
	}
	{
		steps[0].x = 0.0f;
		steps[0].y = 7.0f;
		steps[0].z = 0.0f;
		TransformVertex(&this->center.x, &steps[0].x);
	}
	g_collisionManager.makeAABB(&this->around.bounds, &this->center, 1, this->radius);
	g_collisionManager.addQuery(&this->around, -1);
}

// Address: 0x000CC390
// Status: matching
// The pointer steps in the for clause (`i++, stage++`): with the step as a
// statement in the body VC7 swaps the counter and pointer registers.
// Pushes the object away from the stage and the objects that touch the sphere
// around it: the average of their normals is added to the position.
void CRouteWalker::PushAwayFromContacts() {
	SegmentHits contacts;
	D3DVECTOR sum;
	if (g_collisionManager.TraceSphere(&this->around.results, &this->center, this->radius, &contacts, 0xFFFF, -1)) {
		UINT i;
		sum.x = 0.0f;
		sum.y = 0.0f;
		sum.z = 0.0f;
		SegmentStageHit * stage = contacts.stage;
		for (i = 0; i < contacts.stageCnt; i++, stage++) {
			vAdd(&sum, &stage->offset);
		}
		SegmentObjectHit * object = contacts.object;
		for (i = 0; i < contacts.objectCnt; i++, object++) {
			vAdd(&sum, &object->tri.offset);
		}
		vProd(&sum, &sum, 1.0f / (float)(contacts.stageCnt + contacts.objectCnt));
		vAdd(&this->position, &sum);
		this->direction = sum;
		this->owner->flags |= 0x200;
	}
}

// Address: 0x000CC4B0
// Status: matching
// Keep the final owner lookup before the limit adjustment: its lifetime across
// the params access preserves the original register allocation.
// Raises the speed of the object by a step toward the limit.
void CRouteWalker::RaiseSpeedToLimit(float limit) {
	if (this->owner->speed < limit) {
		this->owner->speed += this->params->accelStep * g_step;
		if (this->owner->speed > limit) {
			this->owner->speed = limit;
		}
	}
	CFlock * owner = this->owner;
	if (owner->chainPrev != NULL) {
		if (owner->flags & 0x40) {
			owner->speed = owner->chainPrev->speed;
			return;
		}
		owner->speed += this->params->accelStep * g_step;
		CFlock * current = this->owner;
		limit += this->params->chainBoost_MAYBE;
		if (limit < current->speed) {
			current->speed = limit;
		}
	}
}

// Address: 0x000CC540
// Status: matching
// Marks the object (0x400) when it faces the direction that the player moves in.
BOOL CRouteWalker::IsFacingPlayerDirection() {
	if (vDot(&g_missionPlayer->moveVector, &this->heading) > 0.85f) {
		this->owner->flags |= 0x400;
		return TRUE;
	}
	return FALSE;
}

// Stops the sound, if one is playing.
inline void CRouteWalker::stopSound() {
	if (this->handle != -1) {
		this->owner->StopSoundHandle(&this->handle);
	}
}

void CMissionComponent_MAYBE::DrawEvent_MAYBE(unsigned phase) {
}

void CMissionComponent_MAYBE::LateUpdate_MAYBE() {
}

// Address: 0x000CC5E0
// Status: matching
// Symbol: ??_9@$BDE@AE
// The vcall thunk of the pointer to the virtual member at vtable offset 0x34
// (compiler-generated, for the state table).

// Address: 0x000CC5F0
// Status: matching
// Symbol: ??_9@$BDI@AE
// The vcall thunk for vtable offset 0x38 (nothing calls it; the state table
// holds the pointer).
