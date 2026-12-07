/* JSRF Decompilation: JSRF/Actor/HoverAnimations_MAYBE.cpp
Object 0x000F6A30-0x000F727B: the rest of CHoverMember_MAYBE (HoverMember_MAYBE.hpp), the
animation step 0x000F6A30 and the animation functions, slots 36 to 52
(0x000F6B70-0x000F727B), in the order of the vtable. Exec0Default (0x000F61D0,
HoverMember_MAYBE) calls the step forward, so this is another object; the next one
starts at 0x000F7280 (AnimatedSprite). The data of the class, 0x0021B628-0x0021B87F
(the mark and the tag, the numbers, the collider, two vectors of effects and the
table g_standInAnimations of 51 words that slot 47 reads), is defined here.
*/

#include "HoverMember_MAYBE.hpp"
#include "../Core/TickRate.hpp"
#include "../Core/KeyframeAnimation.hpp"

// The mark of the tag (an absolute pointer to it is in the tag) and the tag
// that the object registers
// Address: 0x0021B628
static TagMarkSource g_hoverTagMark = {
	{ {
		{ -30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, 30.0f },
		{ -30.0f, -40.0f, 30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ -30.0f, 40.0f, -30.0f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 0.0f, 24.0551662f, 0.0f },
	{ 0.0f, 14.1257563f, 0.0f }
};

// Address: 0x0021B6D0
TagData g_hoverTagData = {
	{ {
		{ -30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, 30.0f },
		{ -30.0f, -40.0f, 30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ -30.0f, 40.0f, -30.0f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 0.0f, 24.0551662f, 0.0f },
	{ { &g_hoverTagMark }, 1 },
	(eTAGTYPE)0, 0, { 0 }, { 0 }, { 0 }
};

// The numbers of the object
// Address: 0x0021B788
HoverConfig g_hoverConfig = {
	0x12C, 0.9259259f, 1.1574074f, 0.1388889f, 0.023148147f, 0.015277779f, 40.0f, 20.0f, 20.0f, 10.0f, 3.0f,
	5.0f, 100.0f, 300.0f, 600.0f, 0.05f, 1.3888888f, 80.0f, 0x30, 0x1555, 0x111, 0, 0xB4
};
// Address: 0x0021B7E4
HoverDelays g_hoverDelays = { 120, 1, 100.0f, 6, 6, 1, 30, 90, 0 };

// The sphere of the collider: two parts of radius 4 and a bound of 9
// Address: 0x0021B808
static ColliderSpherePart g_hoverColliderParts[2] = {
	{ { 0.0f, 14.0f, 0.0f, 4.0f }, { 0.0f, 0.0f, 0.0f }, 1, 24 },
	{ { 0.0f, 4.0f, 0.0f, 4.0f }, { 0.0f, 0.0f, 0.0f }, 1, 24 }
};
// Address: 0x0021B850
ColliderSphere g_hoverCollider = { g_hoverColliderParts, 2, { 0.0f, 9.0f, 0.0f, 9.0f } };

// The place of the effect that ThrowFromModel makes (0x0021B874 is the next
// vector, for the other effect)
// Address: 0x0021B868
D3DVECTOR g_throwEffectPlace = { 0.055f, -5.0f, -1.18f };

// The place of the other effect (nothing in this object reads it)
// Address: 0x0021B874
static D3DVECTOR g_otherEffectPlace_MAYBE = { 0.055f, -6.0f, -1.18f };

// Read by AnimationState11: for each of the first 51 animations of the file
// the index of the one that stands in for it
// Address: 0x0021B880
static int g_standInAnimations[0x33] = {
	0, 1, 32, 32, 32, 32, 0, 1, 32, 32, 0, 0, 1, 1, 32, 32, 32, 32, 32, 32, 1, 1, 32, 0, 0, 32,
	1, 32, 1, 1, 32, 0, 32, 32, 1, 32, 1, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32
};

// Address: 0x000F6A30
// Status: matching
// Runs the function of the animation (restarting it when the animation
// changed) and poses the model: the animation alone or blended with the one
// it comes from, then the second animation and, while it blends from the
// second pose, that pose into the first.
void CHoverMember_MAYBE::UpdateAnimation() {
	if (this->flags & 0x100) {
		return;
	}
	int animation = this->animState;
	if (animation != this->lastAnimState) {
		this->animPhase = 0;
		this->lastAnimState = animation;
		this->blendFrom = NULL;
		this->turnAnim = NULL;
		this->blendingFromSecond = 1;
	}
	(this->*g_hoverAnimationStates[animation])();
	Motion * pose;
	if (this->blendingFromSecond) {
		pose = this->secondPose;
	} else {
		pose = this->currentPose;
	}
	if (this->blendFrom != NULL) {
		PoseTreeBlend(this->model->meshes, pose, 0, this->animation, this->frame, this->blendFrom,
			this->blendFromFrame, this->blendWeight);
	} else {
		PoseTreeAtTime(this->model->meshes, pose, 0, this->animation, this->frame);
	}
	if (this->turnAnim != NULL) {
		PoseTree(this->model->meshes, pose, 0, pose, 0, this->turnAnim, this->turnPoseTime);
	}
	if (this->blendingFromSecond) {
		PoseTreeBlend(this->model->meshes, this->currentPose, 0, this->currentPose, 0.0f, this->secondPose, 0.0f, TickApproach(0.33f));
	}
}

// Address: 0x000F6B70
// Status: matching
// Slot 36: the animation 0 (from the pose of the third buffer).
void CHoverMember_MAYBE::AnimationState0() {
	if (this->animPhase == 0) {
		PoseTreeAtTime(this->model->meshes, this->savedPose, 0, this->currentPose, 0.0f);
		this->animation = this->file->entries[15];
		this->frame = 0.0f;
		this->animPhase++;
	} else {
		addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
	}
}

// Address: 0x000F6BF0
// Status: matching
// Slot 37: the animation 41, once.
void CHoverMember_MAYBE::AnimationState1() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[41];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE);
	}
}

// Address: 0x000F6C40
// Status: matching
// Slot 38: the animation 44, looped.
void CHoverMember_MAYBE::AnimationState2() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[44];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
	}
}

// Address: 0x000F6C90
// Status: matching
// Slot 39: the animation 42, with a second one (49 or 50) laid over it when
// the heading of the object turns.
void CHoverMember_MAYBE::AnimationState3() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[42];
		this->frame = 0.0f;
		this->animPhase = 1;
		return;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
	int turn = g_missionGeometry->AngleDifference(this->turnStartHeading, this->angles.y);
	if (turn != 0) {
		if (turn >= 0) {
			this->turnAnim = this->file->entries[50];
		} else {
			this->turnAnim = this->file->entries[49];
		}
		this->turnPoseTime = this->turnFrame;
		addModOrClamp(this->turnAnim, &this->turnFrame, 0.5f * g_step, FALSE);
	} else {
		this->turnAnim = NULL;
	}
}

// Address: 0x000F6D60
// Status: matching
// Slot 40: the animation 43, then back to the animation 0.
void CHoverMember_MAYBE::AnimationState4() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[43];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animState = 0;
		}
	}
}

// Address: 0x000F6DD0
// Status: matching
// Slot 41: the animation 7, then back to the animation 0.
void CHoverMember_MAYBE::AnimationState5() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[7];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animState = 0;
		}
	}
}

// Address: 0x000F6E30
// Status: matching
// Slot 42: the animation 6, then back to the animation 0.
void CHoverMember_MAYBE::AnimationState6() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[6];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animState = 0;
		}
	}
}

// Address: 0x000F6E90
// Status: matching
// Slot 43: the animation 33, once; the state functions wait for the 2.
void CHoverMember_MAYBE::AnimationState7() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[33];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animPhase = 2;
		}
	}
}

// Address: 0x000F6F00
// Status: matching
// Slot 44: the animation 34, once.
void CHoverMember_MAYBE::AnimationState8() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[34];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animPhase = 2;
		}
	}
}

// Address: 0x000F6F70
// Status: matching
// Slot 45: the animation 35, once.
void CHoverMember_MAYBE::AnimationState9() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[35];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animPhase = 2;
		}
	}
}

// Address: 0x000F6FE0
// Status: matching
// Slot 46: the animation 36, once.
void CHoverMember_MAYBE::AnimationState10() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[36];
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animPhase = 2;
		}
	}
}

// Address: 0x000F7050
// Status: matching
// Slot 47: the animation that the table g_standInAnimations gives for the one that
// runs (when it is one of the first 51 of the file), once.
void CHoverMember_MAYBE::AnimationState11() {
	if (this->animPhase == 0) {
		for (UINT i = 0; i < 0x33; i++) {
			if (this->animation == this->file->entries[i]) {
				this->animation = this->file->entries[g_standInAnimations[i]];
				break;
			}
		}
		this->frame = 0.0f;
		this->animPhase = 1;
	} else {
		if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
			this->animState = 0xC;
		}
	}
}

// Address: 0x000F70E0
// Status: matching
// Slot 48: starts on the last frame of the animation.
void CHoverMember_MAYBE::AnimationState12() {
	if (this->animPhase == 0) {
		int length = this->animation->frames;
		this->animPhase = 1;
		this->frame = (float)length - 1.0f;
	}
}

// Address: 0x000F7120
// Status: matching
// Slot 49: the animation 12, looped; the animation 0xE follows it.
void CHoverMember_MAYBE::AnimationState13() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[12];
		this->frame = 0.0f;
		this->animPhase = 1;
		return;
	}
	if (this->animPhase == 2) {
		this->animState = 0xE;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
}

// Address: 0x000F7180
// Status: matching
// Slot 50: the animation 13, once.
void CHoverMember_MAYBE::AnimationState14() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[13];
		this->frame = 0.0f;
		this->animPhase = 1;
		return;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE);
}

// Address: 0x000F71D0
// Status: matching
// Slot 51: the animation 10, looped; the animation 0x10 follows it.
void CHoverMember_MAYBE::AnimationState15() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[10];
		this->frame = 0.0f;
		this->animPhase = 1;
		return;
	}
	if (this->animPhase == 2) {
		this->animState = 0x10;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, FALSE);
}

// Address: 0x000F7230
// Status: matching
// Slot 52: the animation 11, once.
void CHoverMember_MAYBE::AnimationState16() {
	if (this->animPhase == 0) {
		this->animation = this->file->entries[11];
		this->frame = 0.0f;
		this->animPhase = 1;
		return;
	}
	addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE);
}
