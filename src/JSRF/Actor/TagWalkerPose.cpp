/* JSRF Decompilation: JSRF/Actor/TagWalkerPose.cpp
A separate object: functions of CTagWalker_MAYBE call forward into it, and a function never lies below a callee of its own object.
*/

#include <string.h>
#include "CTagWalker_MAYBE.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"


// Address: 0x000F0690
// Status: matching
// The step is a float local, as in CBouncingWalker::UpdateAnimations: written into
// the call, it leaves lea edi, [esi+0x100] below the fstp.
// Poses the first model: the walk or the attack animation of the fight, the
// turn and the lean blended over it, and the animation of the second tag.
void CTagWalker_MAYBE::PoseFirstModel() {
	UINT flags = this->owner->flags;
	if (!(flags & 0x100)) {
		if (flags == 0x2000000) {
			PoseTreeAtTime(this->models[0]->meshes, this->pose, 0, this->animations->entries[5], this->walkFrame_MAYBE);
			addModOrClamp(this->animations->entries[5], &this->walkFrame_MAYBE, 0.5f * g_step, TRUE);
		} else if (this->frames[1] < 0.0f) {
			float step = this->owner->speed * 0.16f * g_step;
			addModOrClamp(this->animations->entries[0], &this->walkFrame_MAYBE, step, FALSE);
			PoseTreeAtTime(this->models[0]->meshes, this->pose, 0, this->animations->entries[0], this->walkFrame_MAYBE);
		} else {
			PoseTreeAtTime(this->models[0]->meshes, this->pose, 0, this->animations->entries[2], this->frames[1]);
		}
		if (this->headYaw != this->owner->angles.y) {
			float weight = (float)this->headYaw * 3.0517578e-05f + 1.0f;
			PoseTree(this->models[0]->meshes, this->pose, 0, this->pose, 0, this->animations->entries[3], weight);
		}
		if (this->headPitch != 0) {
			float weight;
			if (this->headPitch < 0) {
				weight = (float)this->headPitch * 0.0014471779f + 1.0f;
				if (weight < 0.0f) {
					weight = 0.0f;
				}
			} else {
				weight = (float)this->headPitch * 0.00036630037f + 1.0f;
				if (weight > 2.0f) {
					weight = 2.0f;
				}
			}
			PoseTree(this->models[0]->meshes, this->pose, 0, this->pose, 0, this->animations->entries[4], weight);
		}
		if (this->frames[2] >= 0.0f) {
			PoseTree(this->models[0]->meshes, this->pose, 0, this->pose, 0, this->animations->entries[1], this->frames[2]);
			addModOrClamp(this->animations->entries[1], &this->frames[2], 0.5f * g_step, TRUE);
		}
	}
}
