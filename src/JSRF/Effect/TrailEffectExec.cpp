/* JSRF Decompilation: JSRF/Effect/TrailEffectExec.cpp
The object after CTrailEffect: the order the compiler emits CTrailEffect in ends there.
*/

#include <string.h>
#include "CTrailEffect.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x000DB330
// Status: matching
void CTrailEffect::Exec0Default() {
	TICK_EVERY(this);
	switch (this->state) {
	case 0:
		// an effect every second frame, for 61 frames; the effects made move every tick
		if (g_frame) {
			this->EmitEffect();
			this->counter_MAYBE++;
			if (this->counter_MAYBE > 60) {
				this->state = 1;
				this->UpdateEffects();
				this->QueueEffectQueries();
				return;
			}
		}
		break;
	case 1:
		if (this->flags & 1) {
			this->state = 2;
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
		break;
	case 2:
		return;
	case 3:
		if (this->flags & 1) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
		break;
	}
	this->UpdateEffects();
	this->QueueEffectQueries();
}

// Address: 0x000DB3D0
// Status: matching
void CTrailEffect::Exec1Default() {
	// a hit takes the oldest effect off, one a frame
	if (!g_frame) {
		return;
	}
	if (this->state != 2) {
		this->TestLastSegment();
	}
}
