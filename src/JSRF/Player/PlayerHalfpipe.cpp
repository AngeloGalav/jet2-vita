/* JSRF Decompilation: JSRF/Player/PlayerHalfpipe.cpp
The object after PlayerGrindView: the order the compiler emits PlayerGrindView in ends there.
*/

#include "PlayerGrindView.hpp"
#include "PlayerTick.hpp"

#define ABS(x) ((x) < 0 ? -(x) : (x))

// Address: 0x00098760
// Status: matching
void CPlayer::SteerTowardsPipe(int turnRate) {
	int target = this->downHeading;
	this->angleY = TurnAngle(this->angleY, target, PlayerWhole(&PlayerTickOf(this)->turnRest, turnRate / 60));
}

// Address: 0x000987A0
// Status: matching
void CPlayer::ApproachContactRatio() {
	float ratio = (float)this->slopeAngle;
	if (this->slopeAngle < 0) {
		ratio = ratio * -6.1035156e-05f;
	} else {
		ratio = ratio * 6.1035156e-05f;
	}
	ratio = fmin(ratio, 1.0f);
	this->contactRatio = Approach(this->contactRatio, ratio, (1.0f / 60.0f) * g_playerStep);
}

// Moves the rail speed (railSpeed_MAYBE) toward the target from the stick, the
// boost and the stats row of the movement block, and limits the speed by
// the boost speed or the top skate speed. The stats block is read as
// stats->move[invincible] in each expression: a pointer local to it gives
// lea of the block base, and a row view cast made VC7 hoist the shared
// index above the branch.
// Address: 0x00098800
// Status: matching
void CPlayer::UpdateRailSpeed() {
	float target = StickMagnitude();
	float limit;
	if (this->boostTimer > 0) {
		target = target * this->params->boostRailSpeedScale + this->params->boostRailSpeedBase;
		limit = this->stats->move[this->invincible].boostSpeed;
	} else {
		target = target * this->params->railSpeedScale + this->params->railSpeedBase;
		limit = this->stats->move[this->invincible].maxSkateSpeed;
	}
	float rail;
	if (g_playerStep == 1.0f) {
		rail = (target - this->railSpeed_MAYBE) / this->stats->move[this->invincible].maxSkateSpeed * this->stats->move[this->invincible].skateAccel + this->railSpeed_MAYBE;
	} else {
		// a share of what is left a frame, compounded over the ticks (PlayerApproach), as skating's speed
		float k = this->stats->move[this->invincible].skateAccel / this->stats->move[this->invincible].maxSkateSpeed;
		rail = (target - this->railSpeed_MAYBE) * (k > 0.0f && k < 1.0f ? PlayerApproach(k) : k * g_playerStep) + this->railSpeed_MAYBE;
	}
	this->railSpeed_MAYBE = rail;
	if (limit == 0.0f) {
		if (rail < 0.0f) {
			rail = -rail;
		}
		if (rail < this->stats->move[this->invincible].skateAccel) {
			this->railSpeed_MAYBE = 0;
		}
	}
	this->speedForwards = this->railBaseSpeed_MAYBE + this->railSpeed_MAYBE;
	if (this->boostTimer == 0) {
		if (this->speedForwards > limit) {
			this->speedForwards = limit;
		}
		if (this->speedForwards < -limit) {
			this->speedForwards = -limit;
		}
	}
}

// Address: 0x00098910
// Status: matching
void CPlayer::SaveHandplantAngles() {
	this->handplantAngleX = this->angleX;
	this->handplantAngleZ = this->angleZ;
	this->handplantHeading_MAYBE = this->downHeading;
	this->handplantFacing = this->downHeading + 0x8000;
	this->handplantAngleY = this->downHeading - AngleDiff(this->downHeading, this->angleY);
}

// Address: 0x00098970
// Status: matching
void CPlayer::SetPipeTurnLimit() {
	this->pipeTurnSide_MAYBE = 0;
	if (this->angleFromUp > 0x1555) {
		int back = this->downHeading + 0x8000;
		this->pipeBackHeading = back;
		int diff = AngleDiff(this->angleY, back);
		if (diff < -0x222) {
			this->pipeTurnSide_MAYBE = 1;
			return;
		}
		if (diff > 0x222) {
			this->pipeTurnSide_MAYBE = 2;
		}
	}
}

// Steers the halfpipe skating towards the heading of the slope by a turn that
// falls with the speed, and keeps the angle within 0x4000 of the pipe's.
// Address: 0x000989D0
// Status: matching
void CPlayer::HalfpipeAirTricks() {
	if (StickMagnitude() != 0.0f) {
		float turn;
		if (this->boostTimer > 0) {
			turn = (1.0f - ABS(this->speedForwards) / this->stats->move[this->invincible].boostSpeed) * this->stats->move[this->invincible].pipeBoostTurnSpread + this->stats->move[this->invincible].pipeBoostTurnBase;
		} else {
			turn = (1.0f - ABS(this->speedForwards) / this->stats->move[this->invincible].maxSkateSpeed) * this->stats->move[this->invincible].pipeTurnSpread + this->stats->move[this->invincible].pipeTurnBase;
		}
		int yaw = StickAngle();
		if (this->tagOutline != NULL) {
			yaw = FollowTagOutline(this->angleY);
		}
		float down[3];
		down[0] = Sin(yaw) * 10.0f;
		down[1] = 0.0f;
		down[2] = Cos(yaw) * 10.0f;
		D3DVECTOR heading;
		PushIdentityMatrix();
		RotateX(this->angleX);
		RotateZ(this->angleZ);
		TransposeMatrix();
		TransformNormal((float *)&heading, down);
		PopMatrix();
		if (vNorm(&heading) > 0.1f) {
			int target = ATan(heading.x, heading.z);
			this->angleY = TurnAngle(this->angleY, target, PlayerWhole(&PlayerTickOf(this)->turnRest, turn * 1820.0f));
		}
		int diff = AngleDiff(this->angleY, this->downHeading);
		if (diff < 0) {
			diff = -AngleDiff(this->angleY, this->downHeading);
		} else {
			diff = AngleDiff(this->angleY, this->downHeading);
		}
		if (diff > 0x4000) {
			switch (this->pipeTurnSide_MAYBE) {
			case 1:
				if (AngleDiff(this->angleY, this->pipeBackHeading) > 0) {
					this->angleY = this->pipeBackHeading + 0x222;
				}
				break;
			case 2:
				if (AngleDiff(this->angleY, this->pipeBackHeading) < 0) {
					this->angleY = this->pipeBackHeading - 0x222;
				}
				break;
			}
		}
	}
	if (g_playerFrame) {
		this->halfpipeFrame_MAYBE = (UINT)(this->halfpipeFrame_MAYBE + 1) % 0x78;
	}
}

// Address: 0x00098C20
// Status: matching
void CPlayer::handplant() {
	this->cameraMode = CAMMODE_HANDPLANT;
	this->handplantFrames = 180;
	this->handplantPhase = 0;
	this->requestedAnimation = 120;
	this->halfpipeSkating_MAYBE = 0;
	this->angleX = this->handplantAngleX;
	this->angleZ = this->handplantAngleZ;
	this->angleY = this->handplantFacing;
	playLongVoice();
	ShowFlagPopup();
	wallrideHandlplantScore();
	this->handplantHeld = 1;
	this->layersDisabled = 0;
	this->movementState = MOVESTATE_HANDPLANT;
}

// Address: 0x00098CB0
// Status: matching
void CPlayer::UpdateHandplantFrame() {
	PlaceBackTag();
	UpdateTalkTrigger(0);
	SetupSphereQuery();
	if (this->handplantHeld != 0 && !(getInputMask_MAYBE() & 0x10)) {
		this->handplantHeld = 0;
	}
}

// Address: 0x00098CF0
// Status: matching
void CPlayer::UpdateHalfpipeAirState() {
	int first;
	int second;
	if (g_playerFrame) {
		TakePickups();
		spray_MAYBE();
		FollowTagStamina();
	}
	int kind = FindPriorityContact(&first, &second);
	UINT buttons = (BYTE)getInputMask_MAYBE();
	int angle = 0;
	int turn = MovePipeAir(&angle, buttons >> 4 & 1);
	if (g_halfpipeAirContactMethods[kind] != NULL && (this->*g_halfpipeAirContactMethods[kind])(first, *(float *)&second)) {
		return;
	}
	if (g_halfpipeTurnMethods[turn] != NULL) {
		(this->*g_halfpipeTurnMethods[turn])(angle);
	}
}

// Address: 0x00098D80
// Status: matching
void CPlayer::DispatchHalfpipeAir0(int index) {
	(this->*g_halfpipeItemMethods[index])();
}

// Address: 0x00098D90
// Status: matching
void CPlayer::DispatchHalfpipeAir1(int index) {
	(this->*g_halfpipeLandingMethods[index])();
}

// Address: 0x00098DA0
// Status: matching
void CPlayer::DispatchHalfpipeAir2(int index) {
	(this->*g_halfpipeGrindMethods[index])();
}

// Address: 0x00098DB0
// Status: matching
void CPlayer::DispatchHalfpipeAir3(int index) {
	(this->*g_halfpipeWallrideMethods_MAYBE[index])();
}

// Address: 0x00098DC0
// Status: matching
int CPlayer::StartGrindAtVerticalSpeed() {
	this->speedForwards = this->someSpeed < 0.0f ? -this->someSpeed : this->someSpeed;
	grind(0);
	return 1;
}

// Air tricks of the halfpipe jump: the buttons come from the player or, for
// the computer player, from the scripted list in comboList. Two tricks may be
// chained in the window of airTrickFirst..airTrickLast frames; leaving the
// window ends the chance. The stage of the fall (airState) follows the
// height lost since airStartY.
// Address: 0x00098DF0
// Status: matching
void CPlayer::UpdateAirTricks() {
	BOOL expired = FALSE;
	if (this->airTrickPlaying_MAYBE != 0 && this->animationDone != 0) {
		this->requestedAnimation = 0x7E;
	}
	BOOL hit = FALSE;
	BOOL miss = FALSE;
	if (g_playerFrame && this->comboList != NULL && parentStateIsFour() && this->airComboTimer >= this->minAirComboTime_MAYBE) {
		ComboList * list = this->comboList;
		UINT index = this->comboIndex;
		if (index < list->count) {
			if (list->values[index] != 0) {
				hit = TRUE;
			} else {
				miss = TRUE;
			}
			this->comboIndex = index + 1;
		}
	}
	if (((getInputMask_MAYBE() & 0x100000) || miss) && this->consecutiveAirTricks_MAYBE != 0) {
		if (this->airComboTimer < this->minAirComboTime_MAYBE || this->airComboTimer > this->maxAirComboTime_MAYBE) {
			PlayTrickFail();
			this->consecutiveAirTricks_MAYBE = 0;
		} else {
			this->currentAnimation = this->airAnim;
			int node = NextYTrickAnimation();
			this->airAnim = node;
			this->requestedAnimation = node;
			ShowAnimationPopup(node);
			airScore(2);
			new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0xD, 0xB);
			playLongVoice();
			this->airComboTimer = 0;
			this->minAirComboTime_MAYBE = 0x2D;
			this->maxAirComboTime_MAYBE = 0x44;
			this->airAnim = 0x6A;
			this->airXTricks++;
			this->airTricks++;
		}
	}
	if (((getInputMask_MAYBE() & 0x80000) || hit) && this->consecutiveAirTricks_MAYBE != 0) {
		if (this->airComboTimer < this->minAirComboTime_MAYBE || this->airComboTimer > this->maxAirComboTime_MAYBE) {
			PlayTrickFail();
			this->consecutiveAirTricks_MAYBE = 0;
		} else {
			this->currentAnimation = this->airAnim;
			int node = NextXTrickAnimation();
			this->airAnim = node;
			this->requestedAnimation = node;
			ShowAnimationPopup(node);
			airScore(3);
			playLongVoice();
			this->airComboTimer = 0;
			this->minAirComboTime_MAYBE = 0x3E;
			this->maxAirComboTime_MAYBE = 0x57;
			new CPickupEffect(this, (eACTID)-1, (eACTFLAG)0, 0xD, 0xB);
			this->airAnim = 0x6A;
			this->airYTricks++;
			this->airTricks++;
		}
	}
	if (this->airTrickPlaying_MAYBE != 0 && g_playerFrame && ++this->airComboTimer > this->maxAirComboTime_MAYBE) {
		this->airTrickPlaying_MAYBE = 0;
		expired = TRUE;
	}
	switch (this->airState) {
	case 0:
		if (this->animationDone == 0 || this->airTrickPlaying_MAYBE != 0) {
			break;
		}
		if (!expired) {
			this->requestedAnimation = 0x7E;
		}
		this->airState = 1;
		this->airStartY = this->position.y;
		break;
	case 1:
		if (this->airStartY - this->position.y > 25.0f) {
			this->requestedAnimation = 0x7E;
			this->airStartY = this->position.y;
			this->airState = 2;
		}
		break;
	case 2:
		if (this->airStartY - this->position.y > 200.0f) {
			this->airStartY = this->position.y;
			this->requestedAnimation = 0x9C;
			this->airState = 3;
			StartLoopSound();
		}
		break;
	case 3:
		if (this->airStartY - this->position.y > 125.0f) {
			this->requestedAnimation = 0x80;
			this->airState = 4;
			this->airStartY = this->position.y;
		}
		break;
	}
	this->someSpeed = this->someSpeed - this->fallStep * g_playerStep;
	float fastest = -this->stats->maxFallSpeed;
	if (this->someSpeed < fastest) {
		this->someSpeed = fastest;
	} else {
		// the speed changes before the move here: this tick's move (MovePipeAir) takes the correction
		PlayerTickOf(this)->fallAdd = PlayerFallAdd(this->fallStep, -1.0f);
	}
	if ((this->someSpeed < 0.0f ? -this->someSpeed : this->someSpeed) < this->halfpipeMinSpeed_MAYBE) {
		int turn = AngleDiff(this->halfpipeAirYaws[0], this->halfpipeAirYaws[1]);
		this->angleY = (int)(turn * this->airTurnBlend) + this->halfpipeAirYaws[0];
		this->airTurnBlend = this->airTurnBlend + (1.0f / 60.0f) * g_playerStep;
		if (this->airTurnBlend > 1.0f) {
			this->airTurnBlend = 1.0f;
		}
	}
	fastest = -this->stats->maxFallSpeed;
	if (this->someSpeed < fastest) {
		this->someSpeed = fastest;
	}
	if (this->position.y > this->airTop) {
		this->airTop = this->position.y;
	}
}

// Address: 0x0020E554
PlayerAngleMethod g_halfpipeTurnMethods[4] = {
	&CPlayer::DispatchHalfpipeAir0,
	&CPlayer::DispatchHalfpipeAir1,
	&CPlayer::DispatchHalfpipeAir2,
	&CPlayer::DispatchHalfpipeAir3
};


// Address: 0x0020E564
PlayerMethod g_halfpipeItemMethods[8] = {
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton
};

// Address: 0x0020E584
PlayerMethod g_halfpipeLandingMethods[8] = {
	(PlayerMethod)&CPlayer::ResolveLanding,
	(PlayerMethod)&CPlayer::ResolveLanding,
	(PlayerMethod)&CPlayer::ResolveLanding,
	(PlayerMethod)&CPlayer::ResolveLanding,
	(PlayerMethod)&CPlayer::ResolveLanding,
	(PlayerMethod)&CPlayer::ResolveLanding,
	(PlayerMethod)&CPlayer::ResolveLanding,
	(PlayerMethod)&CPlayer::ResolveLanding
};

// Address: 0x0020E5A4
PlayerMethod g_halfpipeGrindMethods[8] = {
	(PlayerMethod)&CPlayer::StartGrindAtVerticalSpeed,
	(PlayerMethod)&CPlayer::StartGrindAtVerticalSpeed,
	(PlayerMethod)&CPlayer::StartGrindAtVerticalSpeed,
	(PlayerMethod)&CPlayer::StartGrindAtVerticalSpeed,
	(PlayerMethod)&CPlayer::StartGrindAtVerticalSpeed,
	(PlayerMethod)&CPlayer::StartGrindAtVerticalSpeed,
	(PlayerMethod)&CPlayer::StartGrindAtVerticalSpeed,
	(PlayerMethod)&CPlayer::StartGrindAtVerticalSpeed
};

// Address: 0x0020E5C4
PlayerMethod g_halfpipeWallrideMethods_MAYBE[8] = {
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::UseItemWithoutButton
};
