/* JSRF Decompilation: JSRF/Mission/MissionMachine.cpp
Object 0x000C3D90-0x000C44FF: the state machines CFlockState_MAYBE (vtable
0x001CDDB8) and CFlockChain_MAYBE (vtable 0x001CDDCC) of the mission objects, with
their abstract base CMissionMachine_MAYBE (vtable 0x001CDDA4).
The scalar deleting destructor shared by both vtables (0x000C44F0) calls the
base destructor 0x000C4060.
*/

#include "MissionMachine.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x000C3D90
// Status: matching
// Runs the state function of the current state.
void CFlockState_MAYBE::Exec0() {
	// the states count frames and decide: once a frame, whatever the rate of the flock that runs them
	if (!g_frame) {
		return;
	}
	(this->*g_flockStateFuncs[this->state])();
}

// Address: 0x000C3DA0
// Status: matching
// State 0: takes the time of the state from the parameters and the first
// node of the path of the owner.
void CFlockState_MAYBE::State0() {
	this->state = 1;
	this->counter = this->params->limit_MAYBE;
	this->current = this->owner->first;
}

// Address: 0x000C3DC0
// Status: matching
// State 1: when the owner has flag 2, clears it if another object of its kind has it, else goes to state 2.
void CFlockState_MAYBE::State1() {
	CFlock * owner = this->owner;
	UINT flags = owner->flags;
	if (flags & 2) {
		MissionObjectNode * node = g_missionPlayer->lists[owner->kind];
		CPathNode * element = owner->first;
		while (node != NULL) {
			CFlock * other = node->object;
			if (other != owner && (other->flags & 2)) {
				owner->flags = flags & ~2;
				return;
			}
			node = node->next;
		}
		while (element != NULL && (element->flags & 0x40) == 0) {
			element = element->next;
		}
		this->state = 2;
		if (element != NULL) {
			if (owner->flags & 0x400) {
				this->counter = 1;
			}
		} else {
			this->current = NULL;
			this->counter = 1;
		}
	}
}

// Address: 0x000C3E60
// Status: matching
// State 3: counts frames up to the time in the parameters, then marks the active nodes (0x80000000) and goes to state 4.
void CFlockState_MAYBE::State3() {
	CFlock * owner = this->owner;
	CPathNode * element = owner->first;
	if (owner->flags & 0x10) {
		if (element != NULL) {
			do {
				if (element->flags & 2) {
					element->flags = (element->flags & ~2) | 0x80000000;
				}
				element = element->next;
			} while (element != NULL);
		}
		this->state = 4;
		return;
	}
	if (this->counter == 0.0f && element != NULL) {
		while (element != NULL && (element->flags & 2) == 0) {
			element = element->next;
		}
		if (element == NULL) {
			this->state = 0;
			owner->flags &= ~2;
			this->owner->flags &= ~8;
		}
	}
	this->counter++;
	if (this->counter > this->params->interval_MAYBE) {
		element = this->owner->first;
		if (element != NULL) {
			do {
				if (element->flags & 2) {
					element->flags = (element->flags & ~2) | 0x80000000;
				}
				element->flags &= ~4;
				element = element->next;
			} while (element != NULL);
		}
		this->counter = 0;
		this->state = 4;
	}
}

// Address: 0x000C3F30
// Status: matching
// State 4: waits until no node is marked (0x80000000) or 600 frames have passed, then returns to state 0.
void CFlockState_MAYBE::State4() {
	int count = this->counter;
	this->counter = count + 1;
	if (count < 600) {
		for (CPathNode * element = this->owner->first; element != NULL; element = element->next) {
			if (element->flags & 0x80000000) {
				return;
			}
		}
	}
	this->state = 0;
	this->owner->flags &= ~2;
	this->owner->flags &= ~8;
	this->owner->flags &= ~4;
}

// Address: 0x000C3F90
// Status: matching
// The point on the curve through the three last positions of the player
// that the first parameter of the node's path selects (a quadratic).
void CFlockState_MAYBE::PointOnCurve(D3DVECTOR * out) {
	UINT t = *this->params->hopFrames;
	D3DVECTOR a;
	D3DVECTOR b;
	D3DVECTOR c;
	vDiff(&a, &g_missionPlayer->prevPosition, &g_missionPlayer->olderPosition);
	vDiff(&b, &g_missionPlayer->playerPosition, &g_missionPlayer->prevPosition);
	vDiff(&c, &b, &a);
	out->x = (c.x * (float)t * 0.5f + b.x) * (float)t + g_missionPlayer->playerPosition.x;
	out->y = (c.y * (float)t * 0.5f + b.y) * (float)t + g_missionPlayer->playerPosition.y;
	out->z = (c.z * (float)t * 0.5f + b.z) * (float)t + g_missionPlayer->playerPosition.z;
}

// Address: 0x00216148
FlockStateFunc g_flockStateFuncs[5] = {
	&CFlockState_MAYBE::State0,
	&CFlockState_MAYBE::State1,
	&CFlockState_MAYBE::PlaceNextNode,
	&CFlockState_MAYBE::State3,
	&CFlockState_MAYBE::State4
};
