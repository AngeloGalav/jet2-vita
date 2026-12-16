/* JSRF Decompilation: JSRF/Player/AirborneState.cpp
A separate object: functions of PlayerAirState call forward into it, and a function never lies below a callee of its own object.
*/

#include "PlayerAirState.hpp"
#include "PlayerStateTables.hpp" // PlayerStateEntry
#include "../Event/PlayerCameraModes.hpp" // TurnAngle
#include "PlayerGrindView.hpp" // ATan
#include "PlayerTick.hpp"

// Address: 0x00099CA0
// Status: matching
void CPlayer::UpdateAirborneState() {
	int first;
	int second;
	if (g_playerFrame) {
		TakePickups();
		spray_MAYBE();
		FollowTagStamina();
	}
	int kind = FindPriorityContact(&first, &second);
	int angle = 0;
	int turn = MoveAirborne(&angle, NULL);
	if (g_airborneContactMethods[kind] != NULL && (this->*g_airborneContactMethods[kind])(first, *(float *)&second)) {
		return;
	}
	if (g_airborneTurnMethods[turn] != NULL) {
		(this->*g_airborneTurnMethods[turn])(angle);
	}
}

// Address: 0x00099D20
// Status: matching
void CPlayer::DispatchAir0(int index) {
	(this->*g_airItemMethods[index])();
}

// Address: 0x00099D30
// Status: matching
void CPlayer::DispatchAir1(int index) {
	(this->*g_airLandingMethods[index])();
}

// Address: 0x00099D40
// Status: matching
void CPlayer::DispatchAir2(int index) {
	(this->*g_airGrindMethods[index])();
}

// Address: 0x00099D50
// Status: matching
void CPlayer::DispatchAir3(int index) {
	(this->*g_airWallrideMethods[index])();
}

// Address: 0x00099D60
// Status: matching
int CPlayer::UseItemWithoutButton() {
	useItem(0);
	return 1;
}

// Address: 0x00099D70
// Status: matching
int CPlayer::StartWallride() {
	wallride(0);
	return 1;
}

// The fall and the rise of the jump are triangular: the speed changes by a
// step each frame, and the steps add up to the distance over n frames
// (1 + 2 + ... + n). SetJumpCurve sets both, SetFallCurve the fall only.
// Address: 0x00099D80
// Status: matching
void CPlayer::SetJumpCurve(float distance, UINT riseFrames, UINT fallFrames) {
	UINT rise = 0;
	for (UINT i = 0; i < riseFrames; i++) {
		rise += i + 1;
	}
	this->riseStep = distance / rise;
	this->someSpeed = riseFrames * this->riseStep;
	UINT fall = 0;
	for (UINT j = 0; j < fallFrames; j++) {
		fall += j + 1;
	}
	this->fallStep = distance / fall;
	this->riseFrames = riseFrames + fallFrames;
	this->phaseFrame = 0;
}

// Address: 0x00099E20
// Status: matching
void CPlayer::SetFallCurve(float distance, int riseFrames, UINT fallFrames) {
	UINT fall = 0;
	for (UINT i = 0; i < fallFrames; i++) {
		fall += i + 1;
	}
	this->fallStep = this->stats->jumpDistance / fall;
	this->someSpeed = 0.0f;
}

// Sets someSpeed to the vertical difference of the curve between two frames
// Address: 0x00099E70
// Status: matching
void CPlayer::SetCurveSpeed() {
	float step = 1.0f / this->riseFrames;
	__declspec(align(16)) D3DVECTOR4 points[2];
	this->jumpCurve->GetPoint(&points[0], (UINT)(this->phaseFrame - 1) * step);
	this->jumpCurve->GetPoint(&points[1], this->phaseFrame * step);
	this->someSpeed = points[1].y - points[0].y;
}

// Starts the landing animation chosen by the height of the fall
// Address: 0x00099F10
// Status: matching
void CPlayer::StartLanding() {
	int state;
	switch (this->airState) {
	case 2:
		state = 8;
		break;
	case 3:
		state = 9;
		break;
	case 4:
		state = 10;
		break;
	default: {
		float drop = this->airTop - this->position.y;
		if (drop < 5.0f) {
			state = 1;
		} else if (drop < 20.0f) {
			state = 4;
		} else if (drop < 40.0f) {
			state = 3;
		} else {
			state = 2;
		}
		break;
	}
	}
	g_ChallengeRegionManager.SetMemberState(this->challengeRegionMember, &this->position, 7, 0);
	NextState(state);
}

// Written with explicit returns in this order so that VC7 shares the turn
// and zero stores between the cases as the original does (jnp to the shared
// tails, zero kept in esi); plain ifs falling through to one store invert
// the floating-point branches.
// Address: 0x00099FC0
// Status: matching
void CPlayer::SetAirTurn() {
	int turn = this->slopeAngle;
	this->angleX = 0;
	this->angleZ = 0;
	if (turn > 0) {
		if (this->speedForwards < 0.0f) {
			this->pitch = 0;
			return;
		}
		this->pitch = turn;
		return;
	}
	if (this->surfaceFlags & 0x2000) {
		this->pitch = -turn;
		return;
	}
	if (!(this->speedForwards < 0.0f)) {
		this->pitch = 0;
		return;
	}
	this->pitch = turn;
}

// Address: 0x0009A030
// Status: matching
void CPlayer::AccelerateWhileHeld() {
	float held = StickMagnitude();
	if (this->speedForwards < this->stats->airAccel && held > 0.2f) {
		this->speedForwards += this->stats->airAccel;
		if (this->stats->airAccel < this->speedForwards) {
			this->speedForwards = this->stats->airAccel;
		}
	}
}

// Turns towards the direction held, by at most the step of the parameters
// Address: 0x0009A090
// Status: matching
void CPlayer::TurnToStick() {
	if (StickMagnitude() > 0.5f) {
		UINT direction = StickAngle();
		if (this->tagOutline) {
			direction = FollowTagOutline(this->angleY);
		}
		PlayerParams * params = this->params;
		int diff = (int)(AngleDiff(direction, this->angleY) * params->turnScale);
		int size = diff < 0 ? -diff : diff;
		if (size < params->turnLimit) {
			int step = params->turnStep;
			if (diff > step) {
				this->angleY -= step;
			} else if (diff < -step) {
				this->angleY += step;
			} else {
				this->angleY -= diff;
			}
		}
	}
}

// Address: 0x0009A140
// Status: matching
int CPlayer::ResolveJumpLanding() {
	if (IsOnHalfpipe()) {
		StartHalfpipeSkate(1, 1, 1, 0.0f);
		return 1;
	}
	StartLanding();
	return 1;
}

// The per-frame update of the air movement: air tricks (two kinds, started
// by the buttons or by the script of the idle animation), the rise and the
// fall, the stage of the fall by drop height, and the steering.
// The trick flags are declared after the first if, yTrick first: VC7 then
// keeps xTrick's register (ebp) as the zero for the early compares and zeroes
// yTrick late. Case 0x6A has its own copy of the default store (merged by
// VC7, but it keeps its own jump table index).
// Address: 0x0009A170
// Status: matching
void CPlayer::UpdateAir() {
	BOOL stop = FALSE;
	if (this->airTrickPlaying_MAYBE && this->animationDone) {
		this->requestedAnimation = 0x7E;
	}
	BOOL yTrick = FALSE;
	BOOL xTrick = FALSE;
	if (g_playerFrame && this->comboList && parentStateIsFour() && this->airComboTimer >= this->minAirComboTime_MAYBE) {
		ComboList * list = this->comboList;
		if ((UINT)this->comboIndex < list->count) {
			if (list->values[this->comboIndex] != 0) {
				xTrick = TRUE;
			} else {
				yTrick = TRUE;
			}
			this->comboIndex++;
		}
	}
	if (((getInputMask_MAYBE() & 0x100000) || yTrick) && this->consecutiveAirTricks_MAYBE) {
		if (this->airComboTimer < this->minAirComboTime_MAYBE || this->airComboTimer > this->maxAirComboTime_MAYBE) {
			PlayTrickFail();
			this->consecutiveAirTricks_MAYBE = 0;
		} else {
			this->currentAnimation = this->airAnim;
			this->airAnim = NextYTrickAnimation();
			this->requestedAnimation = this->airAnim;
			ShowAnimationPopup(this->airAnim);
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
	if (((getInputMask_MAYBE() & 0x80000) || xTrick) && this->consecutiveAirTricks_MAYBE) {
		if (this->airComboTimer < this->minAirComboTime_MAYBE || this->airComboTimer > this->maxAirComboTime_MAYBE) {
			PlayTrickFail();
			this->consecutiveAirTricks_MAYBE = 0;
		} else {
			this->currentAnimation = this->airAnim;
			this->airAnim = NextXTrickAnimation();
			this->requestedAnimation = this->airAnim;
			ShowAnimationPopup(this->airAnim);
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
	if (this->airTrickPlaying_MAYBE && g_playerFrame) {
		if (++this->airComboTimer > this->maxAirComboTime_MAYBE) {
			this->airTrickPlaying_MAYBE = 0;
			stop = TRUE;
		}
	}
	if (this->airTrickQueued_MAYBE && this->animationDone) {
		this->airTrickQueued_MAYBE = 0;
		this->requestedAnimation = 0x7E;
		stop = TRUE;
	}
	// The rise follows the jump curve frame by frame (the steps of a frame are shared by its ticks, MoveAirborne);
	// the fall gains its speed tick by tick
	PlayerTickOf(this)->riseWaits = FALSE;
	BOOL falls = FALSE;
	switch (this->airPhase) {
	case 0:
		if (!g_playerFrame) {
			// the jump began on a tick between frames: the rise's first step is the next frame's, as on the Xbox, where
			// the speed SetJumpCurve leaves is replaced before anything moves by it (a jump was up to 5% higher)
			if (this->phaseFrame == 0) {
				PlayerTickOf(this)->riseWaits = TRUE;
			}
			break;
		}
		this->airFrames++;
		this->phaseFrame++;
		if (!this->jumpHeld && !this->airTrickPlaying_MAYBE && this->airFrames >= this->stats->minRiseFrames) {
			if (this->someSpeed > 0.0f) {
				this->someSpeed = 0.0f;
			}
			this->phaseFrame = this->riseFrames;
		} else {
			SetCurveSpeed();
		}
		if (CountSetEntries() && this->airFrames > this->stats->airCutFrames_MAYBE) {
			if (this->someSpeed > 0.0f) {
				this->someSpeed = 0.0f;
			}
			this->phaseFrame = this->riseFrames;
		}
		if (this->someSpeed < 0.0f) {
			this->pitch = 0;
		}
		if (this->phaseFrame < this->riseFrames) {
			break;
		}
	case 1:
		this->airPhase = 2;
		this->pitch = 0;
		// the step of the rise's last frame is the whole frame's: the fall begins with the next frame, not the next tick
		PlayerTickOf(this)->fallWaitFrame = this->frameCounter + 1;
		break;
	case 2:
		this->pitch = 0;
		if (!g_playerFrame && PlayerTickOf(this)->fallWaitFrame == this->frameCounter) {
			break;
		}
		this->someSpeed = this->someSpeed - this->fallStep * g_playerStep;
		falls = TRUE;
		break;
	}
	switch (this->airState) {
	case 0:
		if (this->airTrickPlaying_MAYBE || this->airTrickQueued_MAYBE || (!this->animationDone && this->airPhase != 2)) {
			break;
		}
		switch (this->airAnim) {
		case 0x6D:
			this->airAnim = 0x6E;
			break;
		case 0x70:
			this->airAnim = 0x71;
			break;
		case 0x73:
			this->airAnim = 0x74;
			break;
		case 0x13:
			this->airAnim = 0x14;
			break;
		case 0x1E:
			this->airAnim = 0x1F;
			break;
		case 0x26:
			this->airAnim = 0x27;
			break;
		case 0x2E:
			this->airAnim = 0x2F;
			break;
		case 0x36:
			this->airAnim = 0x37;
			break;
		case 0x3E:
			this->airAnim = 0x3F;
			break;
		case 0x46:
			this->airAnim = 0x47;
			break;
		case 0x4A:
			this->airAnim = 0x4B;
			break;
		case 0x4E:
			this->airAnim = 0x4F;
			break;
		case 0x6A:
			this->airAnim = 0x6B;
			break;
		default:
			this->airAnim = 0x6B;
			break;
		}
		if (!stop) {
			this->requestedAnimation = this->airAnim;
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
			this->requestedAnimation = 0x9C;
			this->airStartY = this->position.y;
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
	float limit = -this->stats->maxFallSpeed;
	if (this->someSpeed < limit) {
		this->someSpeed = limit;
	} else if (falls) {
		// the speed changes before the move here: this tick's move takes the correction
		PlayerTickOf(this)->fallAdd = PlayerFallAdd(this->fallStep, -1.0f);
	}
	if (this->position.y > this->airTop) {
		this->airTop = this->position.y;
	}
	if (this->ramTimer > 0) {
		if (this->ramTimer > 0x12) {
			this->speedForwards = this->speedForwards + 0.011022927f * g_playerStep;
		} else {
			this->speedForwards = this->speedForwards - 0.025720164f * g_playerStep;
		}
		if (this->speedForwards < this->ramSpeed) {
			this->ramTimer = 0;
		}
	} else {
		float * target = (float *)g_pointRegistry.FindPoint(this->boostTargetPoint);
		if (this->boostTimer > 0 && target != NULL) {
			D3DVECTOR to;
			D3DVECTOR local;
			to.x = target[0] - this->position.x;
			to.y = target[1] - this->position.y;
			to.z = target[2] - this->position.z;
			PushIdentityMatrix();
			RotateX(this->angleX);
			RotateZ(this->angleZ);
			TransposeMatrix();
			TransformNormal(&local.x, &to.x);
			PopMatrix();
			int angle = ATan(local.x, local.z);
			this->angleY = TurnAngle(this->angleY, angle, PlayerWhole(&PlayerTickOf(this)->turnRest, this->stats->move[this->invincible].cornering));
		} else if (StickMagnitude() > 0.5f) {
			UINT direction = StickAngle();
			if (this->tagOutline) {
				direction = FollowTagOutline(this->angleY);
			}
			int diff = AngleDiff(direction, this->angleY);
			int size = diff < 0 ? -diff : diff;
			PlayerStats * s = this->stats;
			int brake = s->move[this->invincible].brakeAngle;
			if (size < brake) {
				if (this->speedForwards < s->airAccel) {
					this->speedForwards = this->speedForwards + s->airAccel * g_playerStep;
					if (this->speedForwards > s->airAccel) {
						this->speedForwards = s->airAccel;
					}
				}
				if (diff < -s->move[this->invincible].turnDeadZone) {
					this->angleY += PlayerWhole(&PlayerTickOf(this)->turnRest, s->move[this->invincible].cornering);
				}
				if (diff > s->move[this->invincible].turnDeadZone) {
					this->angleY -= PlayerWhole(&PlayerTickOf(this)->turnRest, s->move[this->invincible].cornering);
				}
			} else {
				this->speedForwards = this->speedForwards - s->airBrake * g_playerStep;
				if (this->speedForwards < 0.0f) {
					this->speedForwards = 0.0f;
				}
			}
		}
		if (this->autoskateSpraying_MAYBE && this->speedForwards > 1.3888888f) {
			this->speedForwards = 1.3888888f;
		}
	}
}

// Starts a jump. `flags` says which movements the jump sets up: bit 0 the
// hop or the air trick, 1 and 2 the fall, 4 the wall jump, 0x10 the
// backflip, 0x2000 the steering, 0x800 SetAirTurn, 0x40 AccelerateWhileHeld.
// The abs() of the speed is a conditional expression (fld, fcomp, fld, fchs).
// The air trick branch reads this->stats in each expression (a stats local
// is spilled to the frame), and the copy of the position to bodyPoint6 comes
// after the clears of grindMaskFlag_MAYBE/stageMaskFlag_MAYBE (its last store is scheduled there).
// SetFallCurve takes the float at stats 0x5C as it is (no conversion).
// Address: 0x0009AA70
// Status: matching
void CPlayer::jumpSub_MAYBE(UINT flags) {
	this->airTop = this->position.y;
	this->bodyPoint5 = this->position;
	this->angleX = 0;
	this->angleZ = 0;
	this->pitch = 0;
	this->jumpHeld = 0;
	this->airFrames = 0;
	this->airTrickPlaying_MAYBE = 0;
	this->airTrickFlag_MAYBE = 0;
	this->airTrickCount_MAYBE = 0;
	this->grindMaskFlag_MAYBE = 0;
	this->stageMaskFlag_MAYBE = 0;
	this->bodyPoint6 = this->position;
	this->airTrickQueued_MAYBE = 0;
	this->consecutiveAirTricks_MAYBE = 0;
	this->airComboTimer = 0;
	this->minAirComboTime_MAYBE = 0;
	this->maxAirComboTime_MAYBE = 0;
	if (flags & 1) {
		g_ChallengeRegionManager.SetMemberState(this->challengeRegionMember, &this->position, 6, 0);
		float speed = this->speedForwards < 0.0f ? -this->speedForwards : this->speedForwards;
		if (speed > this->stats->move[0].trickJumpThresh && (flags & 0x20)) {
			this->consecutiveAirTricks_MAYBE = 1;
			this->airAnim = NextJumpTrickAnimation();
			this->minAirComboTime_MAYBE = 0x2D;
			this->maxAirComboTime_MAYBE = 0x44;
			ShowAnimationPopup(this->airAnim);
			airScore(1);
			int frames = (int)EntryAnimationFrames(GetStateEntry(this->airAnim)->firstAnimation);
			SetJumpCurve(this->stats->jumpDistance, frames / 2, frames / 2);
			this->speedForwards = g_airTrickSpeedFactor * this->speedForwards;
			this->airTrickPlaying_MAYBE = 1;
			this->requestedAnimation = this->airAnim;
			this->airAnim = 0x6A;
			playLongVoice();
			this->consecutiveAirTricks_MAYBE = 1;
			g_ChallengeRegionManager.SetMemberState(this->challengeRegionMember, &this->position, 3, 0);
		} else {
			switch (this->currentAnimation) {
			case 0x18:
			case 0x19:
			case 0x1A:
			case 0x1B:
				this->airAnim = 0x1D;
				break;
			case 0x20:
			case 0x21:
			case 0x22:
			case 0x23:
				this->airAnim = 0x25;
				break;
			case 0x28:
			case 0x29:
			case 0x2A:
			case 0x2B:
				this->airAnim = 0x2D;
				break;
			case 0x30:
			case 0x31:
			case 0x32:
			case 0x33:
				this->airAnim = 0x35;
				break;
			case 0x38:
			case 0x39:
			case 0x3A:
			case 0x3B:
				this->airAnim = 0x3D;
				break;
			case 0x40:
			case 0x41:
			case 0x42:
			case 0x43:
				this->airAnim = 0x45;
				break;
			case 0x48:
				this->airAnim = 0x49;
				break;
			case 0x4C:
				this->airAnim = 0x4D;
				break;
			default:
				speed = this->speedForwards < 0.0f ? -this->speedForwards : this->speedForwards;
				if (speed > 0.6944444f) {
					this->airAnim = 0x6A;
				} else {
					speed = this->speedForwards < 0.0f ? -this->speedForwards : this->speedForwards;
					if (speed > 0.46296296f) {
						this->airAnim = 0x6D;
					} else {
						speed = this->speedForwards < 0.0f ? -this->speedForwards : this->speedForwards;
						if (speed > 0.0f) {
							this->airAnim = 0x70;
						} else {
							this->airAnim = 0x73;
						}
					}
				}
				break;
			}
			this->requestedAnimation = this->airAnim;
			SetJumpCurve(this->stats->jumpDistance, (int)((float)this->stats->jumpFrames * this->stats->riseShare), (int)((1.0f - this->stats->riseShare) * (float)this->stats->jumpFrames));
			playShortVoice();
		}
		this->jumpHeld = 1;
		this->airPhase = 0;
		this->airState = 0;
	}
	if (flags & 2) {
		PlayerStats * s = this->stats;
		SetFallCurve(s->jumpDistance, (int)((float)s->jumpFrames * s->riseShare), (int)((1.0f - s->riseShare) * (float)s->jumpFrames));
		this->airPhase = 1;
		this->airState = 1;
		this->airFrames = 0x24;
		this->airAnim = 0x7E;
		this->requestedAnimation = 0x7E;
	}
	if (flags & 4) {
		this->airState = 1;
		PlayerStats * s = this->stats;
		this->airPhase = 2;
		SetFallCurve(s->jumpDistance, (int)((float)s->jumpFrames * s->riseShare), (int)((1.0f - s->riseShare) * (float)s->jumpFrames));
		this->requestedAnimation = 0xA0;
	}
	if (flags & 0x10) {
		vAdd(&this->position, &this->railPoint);
		this->airTrickQueued_MAYBE = 1;
		PlayerStats * s = this->stats;
		this->airPhase = 2;
		this->airState = 0;
		SetFallCurve(s->jumpDistance, (int)((float)s->jumpFrames * s->riseShare), (int)((1.0f - s->riseShare) * (float)s->jumpFrames));
		this->pitch = 0;
		if (IsMirrored() != this->railMirrored_MAYBE) {
			this->airAnim = 0x77;
			this->backflipCount_MAYBE++;
		} else {
			this->airAnim = 0x76;
		}
		this->angleY = this->grindYaw;
		this->speedForwards = this->speedForwards * 0.5f;
		this->someAngleYZ = 0;
		this->someAngleXY = 0;
		this->someAngleXZ = this->grindYaw;
		this->requestedAnimation = this->airAnim;
		playShortVoice();
	}
	if (flags & 0x2000) {
		if (this->speedForwards < 0.0f) {
			if (this->slopeAngle < -this->params->slopeLimit) {
				this->airTrickFlag_MAYBE = 1;
			}
		} else if (this->slopeAngle > this->params->slopeLimit) {
			this->airTrickFlag_MAYBE = 1;
		}
		if (this->verticalGrind) {
			this->pitch = 0;
			this->angleY = this->grindYaw;
			PlayerStats * s = this->stats;
			SetFallCurve(s->jumpDistance, (int)((float)s->jumpFrames * s->riseShare), (int)((1.0f - s->riseShare) * (float)s->jumpFrames));
			this->airPhase = 2;
		}
	}
	if (flags & 0x10000) {
		this->grindMaskFlag_MAYBE = 1;
	}
	if (flags & 0x20000) {
		this->stageMaskFlag_MAYBE = 1;
	}
	if (flags & 0x800) {
		SetAirTurn();
	}
	if (flags & 0x40) {
		AccelerateWhileHeld();
	}
	if (flags & 0x2000) {
		TurnToStick();
	}
	if (flags & 0x4000) {
		this->pitch = this->savedPitch;
	}
	this->bodyPoint5 = this->position;
	this->bodyPoint6 = this->position;
	this->railSearchY_MAYBE = this->position.y;
	this->triangleOffset = this->triangleMove;
	this->triangleOffset.y = 0;
}

// Address: 0x0009B190
// Status: matching
void CPlayer::jump_MAYBE(int jumpKind) {
	if (this->cameraMode != CAMMODE_LOCKON) {
		this->cameraMode = CAMMODE_DEFAULT;
	}
	jumpSub_MAYBE(g_jumpFlags[jumpKind]);
	setTwoArrayMembers();
	StopLoopSound();
	this->layersDisabled = 0;
	this->movementState = MOVESTATE_AIR;
	this->comboList = &g_comboLists[playerRNG(g_comboListCount << 8) >> 8];
	this->comboIndex = 0;
	if (this->airState == 0) {
		if (this->jumpCountDelay > 0) {
			this->jumpCount++;
		}
		this->jumpCountDelay = 0x1E;
	}
	this->airXTricks = 0;
	this->airYTricks = 0;
	this->airTricks = 0;
}

// Address: 0x0009B240
// Status: matching
void CPlayer::UpdateAirFrame() {
	if (this->jumpHeld != 0) {
		this->jumpHeld = getInputMask_MAYBE() & 1;
	}
	UpdateAir();
	AddStageQuery();
	UpdateTalkTrigger(0);
	QueueTagLookup();
	PlaceBackTag();
	SetupSphereQuery();
}

// Address: 0x0009B290
// Status: matching
void CPlayer::ResetParentState_MAYBE() {
	this->requestedAnimation = 3;
	((CPlayerInput *)getParentAction())->state = 0;
}

// Address: 0x0009B2B0
// Status: matching
void CPlayer::NextStateIfVictoryDance() {
	if (this->willPlayVictoryDance) {
		NextState(1);
	}
}

// Address: 0x0009B2D0
// Status: matching
void CPlayer::talk() {
	this->movementState = MOVESTATE_TALK;
	this->requestedAnimation = g_dialogueAnimations[((CPlayerInput *)getParentAction())->dialogueAnimation];
	this->currentAnimation = 0;
	this->layersDisabled = 1;
	this->angleY = this->otherAngle;
	this->someAngleXZ = this->otherAngle;
	this->cameraMode = CAMMODE_TALK;
}

// Address: 0x0009B330
// Status: matching
void CPlayer::SetStateAnimation() {
	this->requestedAnimation = g_dialogueAnimations[((CPlayerInput *)getParentAction())->dialogueAnimation];
}

// Address: 0x0009B350
// Status: matching
void CPlayer::EnterTalkWait_MAYBE(int unused) {
	this->movementState = 0x18;
	this->requestedAnimation = g_dialogueAnimations[((CPlayerInput *)getParentAction())->dialogueAnimation];
}

// Address: 0x0009B380
// Status: matching
void CPlayer::UpdateTalkWaitFrame_MAYBE() {
	this->requestedAnimation = g_dialogueAnimations[((CPlayerInput *)getParentAction())->dialogueAnimation];
	SetupSphereQuery();
}

// What the tables hold for a state that always passes; folded into the
// identical body at 0x001434B0.
inline BOOL CPlayer::methodReturn1() {
	return TRUE;
}

// Address: 0x0009B3B0
// Status: matching
void CPlayer::UpdateTalkWaitState_MAYBE() {
	int first;
	int second;
	FindPriorityContact(&first, &second);
	ClearOverlayState();
}

// Address: 0x0009B3E0
// Status: matching
void CPlayer::EnterTalkTurn_MAYBE() {
	this->movementState = 0x19;
	this->requestedAnimation = g_dialogueAnimations[((CPlayerInput *)getParentAction())->dialogueAnimation];
	this->currentAnimation = 0;
	this->angleY = this->otherAngle;
	this->someAngleXZ = this->otherAngle;
}

// Address: 0x0009B430
// Status: matching
void CPlayer::UpdateTalkTurnFrame_MAYBE() {
	this->requestedAnimation = g_dialogueAnimations[((CPlayerInput *)getParentAction())->dialogueAnimation];
	SetupSphereQuery();
	ClearOverlayState();
	DWORD global = g_lpActMan->GetGlobal((eGLOBAL)0x196);
	if (global != 0xFFFFFFFF) {
		PlayPlayerCue(global);
		g_lpActMan->SetGlobal((eGLOBAL)0x196, 0xFFFFFFFF);
	}
}

// Address: 0x0009B490
// Status: matching
void CPlayer::UpdateTalkTurnState_MAYBE() {
	int first;
	int second;
	FindPriorityContact(&first, &second);
}

// Address: 0x0009B4B0
// Status: matching
void CPlayer::ResetMovementState() {
	this->movementState = MOVESTATE_UNKNOWN;
	this->cameraMode = 0;
}

// Address: 0x0020E5E4
UINT g_jumpFlags[10] = { 0x98e1, 0xd961, 0x3b861, 0x10010, 0x9008, 0x802, 0x4902, 0x10802, 0x904, 0xe04 };

// Address: 0x0020E60C
PlayerContactMethod g_airborneContactMethods[12] = {
	0,
	(PlayerContactMethod)&CPlayer::DispatchContact,
	(PlayerContactMethod)&CPlayer::damageCop_MAYBE,
	(PlayerContactMethod)&CPlayer::damageCop_MAYBE,
	(PlayerContactMethod)&CPlayer::damageMisc1,
	(PlayerContactMethod)&CPlayer::damageMisc2,
	(PlayerContactMethod)&CPlayer::damageExplosion,
	(PlayerContactMethod)&CPlayer::damageFire,
	(PlayerContactMethod)&CPlayer::AirGunContact,
	(PlayerContactMethod)&CPlayer::ResetBoostToFlatSkate,
	(PlayerContactMethod)&CPlayer::AirTimedContact_MAYBE,
	(PlayerContactMethod)&CPlayer::damageMisc1
};


// Address: 0x0020E63C
PlayerAngleMethod g_airborneTurnMethods[4] = {
	&CPlayer::DispatchAir0,
	&CPlayer::DispatchAir1,
	&CPlayer::DispatchAir2,
	&CPlayer::DispatchAir3
};

// Address: 0x0020E64C
PlayerMethod g_airItemMethods[8] = {
	(PlayerMethod)&CPlayer::UseItemWithoutButton,
	(PlayerMethod)&CPlayer::methodReturn1,
	(PlayerMethod)&CPlayer::methodReturn1,
	(PlayerMethod)&CPlayer::methodReturn1,
	(PlayerMethod)&CPlayer::methodReturn1,
	(PlayerMethod)&CPlayer::methodReturn1,
	(PlayerMethod)&CPlayer::methodReturn1,
	(PlayerMethod)&CPlayer::methodReturn1
};


// Address: 0x0020E66C
PlayerMethod g_airLandingMethods[8] = {
	(PlayerMethod)&CPlayer::ResolveJumpLanding,
	(PlayerMethod)&CPlayer::ResolveJumpLanding,
	(PlayerMethod)&CPlayer::ResolveJumpLanding,
	(PlayerMethod)&CPlayer::ResolveJumpLanding,
	(PlayerMethod)&CPlayer::ResolveJumpLanding,
	(PlayerMethod)&CPlayer::ResolveJumpLanding,
	(PlayerMethod)&CPlayer::ResolveJumpLanding,
	(PlayerMethod)&CPlayer::ResolveJumpLanding
};

// Address: 0x0020E68C
PlayerMethod g_airGrindMethods[8] = {
	(PlayerMethod)&CPlayer::StartGrind,
	(PlayerMethod)&CPlayer::StartGrind,
	(PlayerMethod)&CPlayer::StartGrind,
	(PlayerMethod)&CPlayer::StartGrind,
	(PlayerMethod)&CPlayer::StartGrind,
	(PlayerMethod)&CPlayer::StartGrind,
	(PlayerMethod)&CPlayer::StartGrind,
	(PlayerMethod)&CPlayer::StartGrind
};

// Address: 0x0020E6AC
PlayerMethod g_airWallrideMethods[8] = {
	(PlayerMethod)&CPlayer::StartWallride,
	(PlayerMethod)&CPlayer::StartWallride,
	(PlayerMethod)&CPlayer::StartWallride,
	(PlayerMethod)&CPlayer::StartWallride,
	(PlayerMethod)&CPlayer::StartWallride,
	(PlayerMethod)&CPlayer::StartWallride,
	(PlayerMethod)&CPlayer::StartWallride,
	(PlayerMethod)&CPlayer::StartWallride
};


// Address: 0x0020E6CC
float g_airTrickSpeedFactor = 0.8f;

// Address: 0x0020E6D0
int g_dialogueAnimations[10] = { 0xaa, 0xab, 0xab, 0xad, 0xae, 0xaf, 0xbb, 0xbc, 0xbd, 0xbe };
