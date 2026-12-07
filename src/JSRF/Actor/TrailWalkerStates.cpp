/* JSRF Decompilation: JSRF/Actor/TrailWalkerStates.cpp
Object 0x000D5170-0x000D5E5F: the animation states of the component
CTrailWalker (CTrailWalker).
*/

#include "CTrailWalker.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// The states by number
typedef void (CTrailWalker::*TrailWalkerState)();
// Address: 0x00216DC8
static TrailWalkerState g_motionStates[24] = {
	&CTrailWalker::LoopWithBlend,
	&CTrailWalker::StartLoop,
	&CTrailWalker::PlayOnceWithOverlay,
	&CTrailWalker::PlayLooping,
	&CTrailWalker::LoopOnTrail,
	&CTrailWalker::PlayOnce,
	&CTrailWalker::PlayFall,
	&CTrailWalker::PlayChosenOnce,
	&CTrailWalker::StartChosenLoop,
	&CTrailWalker::PlayOnceWithOverlay,
	&CTrailWalker::PlayLooping,
	&CTrailWalker::ContinueLooping,
	&CTrailWalker::ContinueLooping,
	&CTrailWalker::PlayAfterRetract,
	&CTrailWalker::PlayRecoverB,
	&CTrailWalker::PlayRecoverA,
	&CTrailWalker::PlayKnockedDownA,
	&CTrailWalker::PlayLyingA,
	&CTrailWalker::PlayKnockedDownB,
	&CTrailWalker::PlayLyingB,
	&CTrailWalker::LoopAnimation,
	&CTrailWalker::PlayLyingThrown,
	&CTrailWalker::PlayCounterpart,
	&CTrailWalker::HoldLastFrame
};

// Address: 0x000D5170
// Status: matching
// Runs the state (restarting its phase when it changed) and poses the model
// with the animation, the blend and the overlay.
void CTrailWalker::UpdateAnimation() {
	if (this->motion != this->previous) {
		this->phase = 0;
		this->previous = this->motion;
		this->blendFrame = 0.0f;
		this->frame = 0.0f;
		this->blend = NULL;
		this->overlay = NULL;
		this->second = 1;
		this->blendWeight = 0.0f;
	}
	(this->*g_motionStates[this->motion])();
	Motion * pose;
	if (this->second) {
		pose = this->pose2;
	} else {
		pose = this->pose1;
	}
	if (this->blend) {
		PoseTreeBlend(this->models[0]->meshes, pose, 0, this->animation, this->frame, this->blend, this->blendFrame, this->blendWeight);
	} else {
		PoseTreeAtTime(this->models[0]->meshes, pose, 0, this->animation, this->frame);
	}
	if (this->overlay) {
		PoseTree(this->models[0]->meshes, pose, 0, pose, 0, this->overlay, this->overlayFrame);
	}
	if (this->second) {
		PoseTreeBlend(this->models[0]->meshes, this->pose1, 0, this->pose1, 0.0f, this->pose2, 0.0f, TickApproach(0.25f));
	}
}

// Address: 0x000D52A0
// Status: matching
// Blends in the extra animation while the owner does not face the way the
// component does, and out when it does.
void CTrailWalker::UpdateFacingBlend() {
	if (this->surface == 0) {
		if (this->owner->angles.y != this->angle) {
			this->blendWeight += 0.1f * g_step;
			if (this->blendWeight > 1.0f) {
				this->blendWeight = 1.0f;
			}
		} else {
			this->blendWeight -= 0.1f * g_step;
			if (this->blendWeight < 0.0f) {
				this->blendWeight = 0.0f;
			}
		}
		if (this->blendWeight > 0.0f) {
			this->blend = this->animations[54];
			addModOrClamp(this->blend, &this->blendFrame, 0.5f * g_step, FALSE);
			return;
		}
		this->blend = NULL;
		this->blendFrame = 0.0f;
	}
}

// Address: 0x000D5350
// Status: matching
void CTrailWalker::LoopWithBlend() {
	if (this->phase == 0) {
		this->phase = 1;
		return;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
	this->UpdateFacingBlend();
}

// Address: 0x000D5390
// Status: matching
void CTrailWalker::StartLoop() {
	this->animation = this->animations[44];
	this->frame = 0.0f;
	this->motion = MOTION_WALK;
}

// Address: 0x000D53C0
// Status: matching
void CTrailWalker::PlayLooping() {
	if (this->phase == 0) {
		if (this->trailBone == 0x12) {
			if (this->surface != 0) {
				this->overlay = this->animations[27];
				goto overlay;
			}
			this->animation = this->animations[26];
		} else {
			if (this->surface != 0) {
				this->overlay = this->animations[37];
				goto overlay;
			}
			this->animation = this->animations[36];
		}
		this->frame = 0.0f;
overlay:
		this->overlayFrame = 0.0f;
		this->phase = 1;
		return;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
	if (this->surface != 0) {
		addModOrClamp(this->overlay, &this->overlayFrame, 0.5f * g_step, FALSE);
	}
}

// Address: 0x000D54A0
// Status: matching
void CTrailWalker::LoopOnTrail() {
	if (this->phase == 0) {
		if (this->trailBone == 0x12) {
			this->animation = this->animations[15];
		} else {
			this->animation = this->animations[17];
		}
		this->frame = 0.0f;
		this->second = 0;
		this->phase = 1;
		return;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
}

// Address: 0x000D5500
// Status: matching
void CTrailWalker::PlayOnce() {
	if (this->phase == 0) {
		if (this->trailBone == 0x12) {
			this->animation = this->animations[8];
		} else {
			this->animation = this->animations[11];
		}
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->phase = 2;
	}
}

// Address: 0x000D5580
// Status: matching
void CTrailWalker::PlayFall() {
	if (this->phase == 0) {
		if (this->trailBone == 0x12) {
			this->animation = this->animations[10];
		} else {
			this->animation = this->animations[13];
		}
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->phase = 2;
	}
}

// Address: 0x000D5600
// Status: matching
// The floor (surface 0) has no animation: the original reads the uninitialized index.
void CTrailWalker::PlayChosenOnce() {
	int index;
	if (this->phase == 0) {
		switch (this->surface) {
		case 1:
			index = (this->trailBone != 0x12) * 2 + 3;
			break;
		case 2:
			index = (this->trailBone != 0x12) * 2 + 0x32;
			break;
		}
		this->animation = this->animations[index];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->motion = MOTION_CHOSEN_LOOP;
	}
}

// Address: 0x000D56A0
// Status: matching
void CTrailWalker::StartChosenLoop() {
	int index;
	switch (this->surface) {
	case 0:
		index = 0x2c;
		this->second = 0;
		break;
	case 1:
		index = (this->trailBone != 0x12) * 2 + 4;
		break;
	case 2:
		index = (this->trailBone != 0x12) * 2 + 0x33;
		break;
	}
	this->animation = this->animations[index];
	this->frame = 0.0f;
	this->motion = MOTION_WALK;
}

// Address: 0x000D5710
// Status: matching
// The animation stores and the phase test are written in both arms and merged by VC7: that keeps the zero in eax for the
// whole function.
void CTrailWalker::PlayOnceWithOverlay() {
	if (this->phase == 0) {
		Motion * start;
		if (this->trailBone == 0x12) {
			if (this->surface != 0) {
				this->overlay = this->animations[25];
				goto overlay;
			}
			start = this->animations[24];
			this->animation = start;
			this->frame = 0.0f;
		} else {
			if (this->surface != 0) {
				this->overlay = this->animations[35];
				goto overlay;
			}
			start = this->animations[34];
			this->animation = start;
			this->frame = 0.0f;
		}
overlay:
		this->overlayFrame = 0.0f;
		this->phase = 1;
		return;
	}
	BOOL done;
	if (this->surface != 0) {
		addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
		done = addModOrClamp(this->overlay, &this->overlayFrame, 0.5f * g_step, TRUE);
		if (done) {
			this->phase = 2;
		}
	} else {
		done = addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE);
		if (done) {
			this->phase = 2;
		}
	}
}

// Address: 0x000D5800
// Status: matching
void CTrailWalker::ContinueLooping() {
	if (this->phase == 0) {
		if (this->trailBone == 0x12) {
			if (this->surface != 0) {
				this->overlay = this->animations[27];
				this->phase = 1;
				return;
			}
			this->animation = this->animations[26];
			this->phase = 1;
			return;
		}
		if (this->surface != 0) {
			this->overlay = this->animations[37];
			this->phase = 1;
			return;
		}
		this->animation = this->animations[36];
		this->phase = 1;
		return;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
	if (this->surface != 0) {
		addModOrClamp(this->overlay, &this->overlayFrame, 0.5f * g_step, FALSE);
	}
}

// Address: 0x000D58E0
// Status: matching
void CTrailWalker::PlayAfterRetract() {
	if (this->phase == 0) {
		if (this->trailBone == 0x12) {
			if (this->surface != 0) {
				this->overlay = this->animations[29];
			} else {
				this->animation = this->animations[28];
				this->frame = 0.0f;
			}
		} else {
			if (this->surface != 0) {
				this->overlay = this->animations[39];
			} else {
				this->animation = this->animations[38];
				this->frame = 0.0f;
			}
		}
		this->overlayFrame = 0.0f;
		this->phase = 1;
		return;
	}
	if (this->surface != 0) {
		addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
		if (addModOrClamp(this->overlay, &this->overlayFrame, 0.5f * g_step, TRUE)) {
			this->phase = 2;
		}
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animation = this->animations[44];
			this->frame = 0.0f;
			this->phase = 2;
		}
	}
}

// Address: 0x000D5A00
// Status: matching
void CTrailWalker::PlayRecoverB() {
	if (this->phase == 0) {
		this->animation = this->animations[19];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->motion = MOTION_RESTART_WALK;
	}
}

// Address: 0x000D5A60
// Status: matching
void CTrailWalker::PlayRecoverA() {
	if (this->phase == 0) {
		this->animation = this->animations[18];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->motion = MOTION_RESTART_WALK;
	}
}

// Address: 0x000D5AC0
// Status: matching
void CTrailWalker::PlayKnockedDownA() {
	if (this->phase == 0) {
		this->animation = this->animations[46];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->phase = 2;
	}
}

// Address: 0x000D5B30
// Status: matching
void CTrailWalker::PlayLyingA() {
	if (this->phase == 0) {
		this->animation = this->animations[47];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->phase = 2;
	}
}

// Address: 0x000D5BA0
// Status: matching
void CTrailWalker::PlayKnockedDownB() {
	if (this->phase == 0) {
		this->animation = this->animations[48];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->phase = 2;
	}
}

// Address: 0x000D5C10
// Status: matching
void CTrailWalker::PlayLyingB() {
	if (this->phase == 0) {
		this->animation = this->animations[49];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->phase = 2;
	}
}

// Address: 0x000D5C80
// Status: matching
void CTrailWalker::LoopAnimation() {
	if (this->phase == 0) {
		this->animation = this->animations[20];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
}

// Address: 0x000D5CD0
// Status: matching
void CTrailWalker::PlayLyingThrown() {
	if (this->phase == 0) {
		this->animation = this->animations[21];
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->phase = 2;
	}
}

// Address: 0x000D5D30
// Status: matching
// Looks for the playing animation in the 55 entries of the table and starts
// its counterpart: 0 and 1 (and 0x2E-0x31 after them) swap, the others go to
// entry 0x2D.
void CTrailWalker::PlayCounterpart() {
	if (this->phase == 0) {
		Motion * * table = this->animations;
		UINT i = 0;
		Motion * * entry = table;
		do {
			if (this->animation == *entry) {
				switch (i) {
				case 0:
				case 0x2E:
				case 0x2F:
					this->animation = table[0];
					break;
				case 1:
				case 0x30:
				case 0x31:
					this->animation = table[1];
					break;
				default:
					this->animation = table[0x2D];
				}
				break;
			}
			i++;
			entry++;
		} while (i < 0x37);
		this->frame = 0.0f;
		this->phase = 1;
		return;
	}
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->motion = MOTION_HOLD_LAST_FRAME;
	}
}

// Address: 0x000D5E20
// Status: matching
// The animation is played backwards from its last frame: its second word is
// the frame count.
void CTrailWalker::HoldLastFrame() {
	if (this->phase == 0) {
		int frames = this->animation->frames;
		this->phase = 1;
		this->frame = (float)frames - 1.0f;
	}
}
