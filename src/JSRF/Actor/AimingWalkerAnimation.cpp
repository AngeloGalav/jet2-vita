/* JSRF Decompilation: JSRF/Actor/AimingWalkerAnimation.cpp
A separate object: functions of CAimingWalker call forward into it, and a function never lies below a callee of its own object.
*/

#include <string.h>
#include "CAimingWalker.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"


// Address: 0x000E19A0
// Status: matching
// Plays the animation of the model: the point's animation (or the rest) blended
// in, the throw layered over it and the head turned by the angle at 0x98.
void CAimingWalker::PlayAnimation() {
	if (!(this->owner->flags & 0x100)) {
		float * frame = &this->restFrame_MAYBE;
		if (this->pointAnimation == NULL) {
			PoseTreeAtTime(this->models[0]->meshes, this->blend, 0, this->animations->rest, *frame);
		} else {
			PoseTree(this->models[0]->meshes, this->blend, 0, this->pointAnimation, this->animationFrame, this->animations->rest, *frame);
		}
		addModOrClamp(this->animations->rest, frame, 0.5f * g_step, FALSE);
		if (this->owner->flags & 0x2000000) {
			PoseTree(this->models[0]->meshes, this->blend, 0, this->blend, 0, this->animations->throwAnim, this->throwFrame_MAYBE);
			addModOrClamp(this->animations->throwAnim, &this->throwFrame_MAYBE, 0.5f * g_step, FALSE);
		}
		int hold = this->neckPitch_MAYBE;
		if (hold > 0) {
			float weight = (float)hold * 0.0001220703125f;
			if (weight > 1.0f) {
				weight = 1.0f;
			}
			PoseTree(this->models[0]->meshes, this->blend, 0, this->blend, 0, this->animations->headAnim, weight);
		}
	}
}
