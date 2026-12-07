/* JSRF Decompilation: JSRF/Actor/PaintWalkerBlend.cpp
The object after CPaintWalker_MAYBE: the order the compiler emits CPaintWalker_MAYBE in ends there.
*/

#include <string.h>
#include <math.h>
#include "CPaintWalker_MAYBE.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"


// Address: 0x000E93C0
// Status: matching
// The step is a float local, as in CBouncingWalker::UpdateAnimations: written into
// the call, it leaves lea edi, [esi+0xF4] below the fstp.
// Plays the animations of the walk and the turn, blended by how fast the
// object speeds up and turns; it is CBouncingWalker::UpdateAnimations without the
// test of the state and with one more frame at 0x100.
void CPaintWalker_MAYBE::BlendAnimations() {
	if (this->owner->flags & 0x100) {
		return;
	}
	float step = this->owner->speed * 0.16f * g_step;
	addModOrClamp(this->animations[0], &this->frame, step, FALSE);
	PoseTreeAtTime(this->models[0]->meshes, this->pose, 0, this->animations[0], this->frame);
	// the change of a frame: the last speed is the last tick's
	float change = (this->owner->speed - this->lastSpeed) / g_step;
	if (change != 0.0f || this->moveBlend != 1.0f) {
		if (change > 0.11111111f) {
			change = 0.11111111f;
		} else if (change < -0.11111111f) {
			change = -0.11111111f;
		}
		float target = change * 9.0f + 1.0f;
		if (FAbs(target - 1.0f) < 0.1f) {
			target = 1.0f;
		}
		if (this->moveBlend < target) {
			this->moveBlend = this->moveBlend + 0.16666667f * g_step;
			if (this->moveBlend > 2.0f) {
				this->moveBlend = 2.0f;
			}
		} else if (this->moveBlend > target) {
			this->moveBlend = this->moveBlend - 0.16666667f * g_step;
			if (this->moveBlend < 0.0f) {
				this->moveBlend = 0.0f;
			}
		}
		PoseTreeAdded(this->models[0]->meshes, this->pose, 0, this->pose, 0.0f, this->animations[1], this->moveBlend);
	}
	// the turn of a frame: the last yaw is the last tick's
	int turn = (int)((float)g_missionGeometry->AngleDifference(this->owner->angles.y, this->turn) / g_step);
	if (turn != 0 || this->turnBlend != 1.0f) {
		int limit = this->params->maxTurn >> 1;
		if (turn > limit || turn < -limit) {
			turn = (turn > limit) ? limit : -limit;
		}
		float ratio = (float)turn / (float)limit + 1.0f;
		float target = ratio;
		if (FAbs(ratio - 1.0f) < 0.1f) {
			target = 1.0f;
		}
		if (this->turnBlend < target) {
			this->turnBlend = this->turnBlend + 0.16666667f * g_step;
			if (this->turnBlend > 2.0f) {
				this->turnBlend = 2.0f;
			}
		} else if (this->turnBlend > target) {
			this->turnBlend = this->turnBlend - 0.16666667f * g_step;
			if (this->turnBlend < 0.0f) {
				this->turnBlend = 0.0f;
			}
		}
		PoseTreeAdded(this->models[0]->meshes, this->pose, 0, this->pose, 0.0f, this->animations[2], this->turnBlend);
		PoseTreeAdded(this->models[0]->meshes, this->pose, 0, this->pose, 0.0f, this->animations[3], ratio);
	}
	addModOrClamp(this->animations[4], &this->idleFrame_MAYBE, 0.5f * g_step, FALSE);
}
