/* JSRF Decompilation: JSRF/Actor/TrackCarGroup.cpp
Object 0x000ACDB0-0x000ACFAF: three state functions of
CTrackCar (vtable 0x001CD6E8, a car that follows a track of its owner) that
work with the owner. They are an object of their own: two of them call
TurnByDistanceMoved, which lies behind them, without having waited for it, so it is
not defined in their object. The class itself is the next object
(CTrackCar.cpp).
*/

#include "TrackCarMethods.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x000ACDB0
// Status: matching
// The car turns back: its heading offset (partAngles[1][0]) moves while the
// car has speed left (speed, which deceleration eats) and unwinds
// when it has none, clearing bit 30 of the flags once it is straight.
void CTrackCar::TurnBack(CCarGroup * owner) {
	owner->MoveAlongTrack(this);
	this->speed = this->speed - this->deceleration * g_step;
	if (this->speed > 0.0f && this->deceleration > 0.0f) {
		this->partAngles[1][0] += -TickWhole(TickRest(this, 1), 0x5B);
		if (this->partAngles[1][0] <= -0x222) {
			this->partAngles[1][0] = -0x222;
		}
	} else {
		this->speed = 0.0f;
		this->partAngles[1][0] += TickWhole(TickRest(this, 2), 0x24);
		if (this->partAngles[1][0] >= 0) {
			this->partAngles[1][0] = 0;
			this->flags &= 0xBFFFFFFF;
		}
	}
	this->distance = this->speed * g_step + this->distance;
}

// Address: 0x000ACE60
// Status: matching
// Speeds the car up by 0.02 a frame until it reaches its speed (spec.speed),
// then clears bit 27 of the flags.
void CTrackCar::Accelerate(CCarGroup * owner) {
	owner->MoveAlongTrack(this);
	if (this->distance == 0.0f) {
		this->previous.x = this->position.x;
		this->previous.y = this->position.y;
		this->previous.z = this->position.z;
	}
	this->speed = this->speed + 0.02f * g_step;
	if (this->speed >= this->spec.speed) {
		this->speed = this->spec.speed;
		this->flags &= 0xF7FFFFFF;
	}
	this->distance = this->speed * g_step + this->distance;
	this->TurnByDistanceMoved();
}

// Address: 0x000ACEF0
// Status: matching
// Moves the car along the track by its speed and counts two fade values up
// (frontBlend always, rearBlend once the car is past blendStartDistance_MAYBE); bit 31 of the
// flags is cleared when both have reached 1.
void CTrackCar::MoveAlongTrack(CCarGroup * owner) {
	owner->MoveAlongBlendedTrack(this);
	// The comparison in a local fixes the order of the float loads.
	int stopped = this->distance == 0.0f;
	if (stopped) {
		this->previous.x = this->position.x;
		this->previous.y = this->position.y;
		this->previous.z = this->position.z;
	}
	float distance = this->speed * g_step + this->distance;
	this->distance = distance;
	float fade = this->frontBlend + this->blendStep * g_step;
	this->frontBlend = fade;
	if (this->blendStartDistance_MAYBE < distance) {
		this->rearBlend = this->rearBlend + this->blendStep * g_step;
	}
	if (fade >= 1.0f && this->rearBlend >= 1.0f) {
		this->flags &= 0x7FFFFFFF;
	}
	this->TurnByDistanceMoved();
}
