/* JSRF Decompilation: JSRF/Event/PlayerCamera.cpp
Object 0x000A5070-0x000A610F: Exec0Default of PlayerCamera
and the functions of the camera modes it runs. The camera itself is the
object before it (PlayerCameraModes.cpp), CPlayerInput the one behind it
(CPlayerInput.cpp).
*/

#include "PlayerCameraModes.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Player/PlayerTick.hpp"

// Evaluates x twice, as the original does (EnterMode7 calls AngleDiff
// again for the result)
#define ABS(x) ((x) < 0 ? -(x) : (x))

// Vector copies go through pointers (the original forms both addresses
// first, then copies the three components)
inline void CopyVector(D3DVECTOR * dst, D3DVECTOR * src) {
	*dst = *src;
}

// Moves v a fifth of the way to target in a 60 Hz frame
inline void ApproachVector(D3DVECTOR * v, D3DVECTOR * target) {
	float k = TickApproach(0.2f);
	v->x += (target->x - v->x) * k;
	v->y += (target->y - v->y) * k;
	v->z += (target->z - v->z) * k;
}

// Address: 0x000A5070
// Status: matching
// Sets the viewport of the screen, picks the camera mode (the player's
// cameraMode unless a special camera is on), runs the mode, and fades the
// overlay colour towards its target.
void PlayerCamera::Exec0Default() {
	this->copySomeVectors();
	this->m_Viewport = g_viewportsByPlayerCount[g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED)][this->viewportIndex];
	CPlayer * player = (CPlayer *)this->getParentAction();
	UINT mode = player->cameraMode;
	if (player->rightStickHeld_MAYBE != 0) {
		mode = 14;
	}
	if (player->cameraRegionActive != 0) {
		mode = 10;
	}
	if (player->sprayPlaying != 0 && player->sprayingBigTag_MAYBE != 0) {
		mode = 13;
	}
	if (mode != this->mode) {
		if (g_modeEnterFunctions[mode] != NULL) {
			(this->*g_modeEnterFunctions[mode])();
		}
		this->mode = mode;
	}
	if (g_modeExec0Functions[this->mode] != NULL) {
		(this->*g_modeExec0Functions[this->mode])();
	}
	if (this->fadeDone == 0) {
		int done = 0;
		for (int i = 0; i < 4; i++) {
			if (this->fadeColour[i] == this->fadeTarget[i]) {
				done++;
			}
			if (this->fadeColour[i] < this->fadeTarget[i]) {
				this->fadeColour[i] += this->fadeStep * g_tickStep;
				if (this->fadeColour[i] >= this->fadeTarget[i]) {
					this->fadeColour[i] = this->fadeTarget[i];
					done++;
				}
			}
			if (this->fadeColour[i] > this->fadeTarget[i]) {
				this->fadeColour[i] -= this->fadeStep * g_tickStep;
				if (this->fadeColour[i] <= this->fadeTarget[i]) {
					this->fadeColour[i] = this->fadeTarget[i];
					done++;
				}
			}
		}
		if (done == 4) {
			this->fadeDone = 1;
		}
		this->overlay = this->packVec4((D3DVECTOR4 *)this->fadeColour);
	}
}

// Address: 0x000A5390
// Status: matching
// Eye and target of the lock-on camera (mode 9): the yaw lockOnYaw follows
// the direction to the lock-on point in steps of 0x222 once it is more
// than 0x71C off; the pitch follows the height of that point with a dead
// zone of 0x38E, limited to 60 degrees.
void PlayerCamera::LockOnCamera(D3DVECTOR * eye, D3DVECTOR * target) {
	UINT fov = g_cameraFov;
	CPlayer * player = (CPlayer *)this->getParentAction();
	CPlayer * lockon = (CPlayer *)this->getParentAction();
	int yaw = ATan(lockon->lockonCamPos.x - lockon->position.x, lockon->lockonCamPos.z - lockon->position.z);
	int diff = AngleDiff(this->lockOnYaw, yaw);
	if (diff < -0x71C) {
		int step = this->lockOnYaw - TickWhole(&g_cameraRest[this->viewportIndex & 3][0], 0x222);
		int left = AngleDiff(step, yaw);
		if (left < -0x71C) {
			this->lockOnYaw = step;
		} else {
			this->lockOnYaw = left + step + 0x71C;
		}
	}
	if (diff > 0x71C) {
		int step = this->lockOnYaw + TickWhole(&g_cameraRest[this->viewportIndex & 3][0], 0x222);
		int left = AngleDiff(step, yaw);
		if (left > 0x71C) {
			this->lockOnYaw = step;
		} else {
			this->lockOnYaw = left + step - 0x71C;
		}
	}
	D3DVECTOR eyeOffset = g_lockOnOffsets[0];
	eyeOffset.y = 0.0f;
	D3DVECTOR targetOffset = g_lockOnOffsets[1];
	targetOffset.y = 0.0f;
	D3DVECTOR e;
	D3DVECTOR t;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&player->position.x);
	RotateY(this->lockOnYaw);
	TransformVertex(&e.x, &eyeOffset.x);
	TransformVertex(&t.x, &targetOffset.x);
	PopMatrix();
	eye->x = e.x;
	eye->z = e.z;
	target->x = t.x;
	target->z = t.z;
	float dist = DistanceXZ(&player->position.x, &player->lockonCamPos.x);
	int pitch = ATan(g_lockOnOffsets[0].y + player->position.y - player->lockonCamPos.y, dist);
	if (ABS(pitch) < 0x38E) {
		pitch = 0;
	} else {
		if (pitch > 0) {
			pitch -= 0x38E;
			if (pitch > 0x2AAA) {
				pitch = 0x2AAA;
			}
		}
		if (pitch < 0) {
			pitch += 0x38E;
			if (pitch < -0x2AAA) {
				pitch = -0x2AAA;
			}
		}
	}
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&player->position.x);
	TranslateY(g_lockOnOffsets[0].y);
	RotateX(pitch);
	TransformVertex(&e.x, &eyeOffset.x);
	TransformVertex(&t.x, &targetOffset.x);
	PopMatrix();
	eye->y = e.y;
	target->y = t.y;
	this->fov = TurnAngle(this->fov, fov, TickWhole(&g_cameraRest[this->viewportIndex & 3][1], 0xB6));
	this->roll = TurnAngle(this->roll, 0, TickWhole(&g_cameraRest[this->viewportIndex & 3][2], 0xB6));
}

// Address: 0x000A5620
// Status: matching
// Eye and target of the graffiti camera (mode 13): as LockOnCamera with
// the graffiti point graffitiCamPos, the yaw graffitiYaw and the offsets
// g_graffitiOffsets.
void PlayerCamera::GraffitiCamera(D3DVECTOR * eye, D3DVECTOR * target) {
	UINT fov = g_cameraFov;
	CPlayer * player = (CPlayer *)this->getParentAction();
	CPlayer * graffiti = (CPlayer *)this->getParentAction();
	int yaw = ATan(graffiti->graffitiCamPos.x - graffiti->position.x, graffiti->graffitiCamPos.z - graffiti->position.z);
	int diff = AngleDiff(this->graffitiYaw, yaw);
	if (diff < -0x71C) {
		int step = this->graffitiYaw - TickWhole(&g_cameraRest[this->viewportIndex & 3][0], 0x222);
		int left = AngleDiff(step, yaw);
		if (left < -0x71C) {
			this->graffitiYaw = step;
		} else {
			this->graffitiYaw = left + step + 0x71C;
		}
	}
	if (diff > 0x71C) {
		int step = this->graffitiYaw + TickWhole(&g_cameraRest[this->viewportIndex & 3][0], 0x222);
		int left = AngleDiff(step, yaw);
		if (left > 0x71C) {
			this->graffitiYaw = step;
		} else {
			this->graffitiYaw = left + step - 0x71C;
		}
	}
	D3DVECTOR eyeOffset = g_graffitiOffsets[0];
	eyeOffset.y = 0.0f;
	D3DVECTOR targetOffset = g_graffitiOffsets[1];
	targetOffset.y = 0.0f;
	D3DVECTOR e;
	D3DVECTOR t;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&player->position.x);
	RotateY(this->graffitiYaw);
	TransformVertex(&e.x, &eyeOffset.x);
	TransformVertex(&t.x, &targetOffset.x);
	PopMatrix();
	eye->x = e.x;
	eye->z = e.z;
	target->x = t.x;
	target->z = t.z;
	float dist = DistanceXZ(&player->position.x, &player->graffitiCamPos.x);
	int pitch = ATan(g_graffitiOffsets[0].y + player->position.y - player->graffitiCamPos.y, dist);
	if (ABS(pitch) < 0x38E) {
		pitch = 0;
	} else {
		if (pitch > 0) {
			pitch -= 0x38E;
			if (pitch > 0x2AAA) {
				pitch = 0x2AAA;
			}
		}
		if (pitch < 0) {
			pitch += 0x38E;
			if (pitch < -0x2AAA) {
				pitch = -0x2AAA;
			}
		}
	}
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&player->position.x);
	TranslateY(g_graffitiOffsets[0].y);
	RotateX(pitch);
	TransformVertex(&e.x, &eyeOffset.x);
	TransformVertex(&t.x, &targetOffset.x);
	PopMatrix();
	eye->y = e.y;
	target->y = t.y;
	this->fov = TurnAngle(this->fov, fov, TickWhole(&g_cameraRest[this->viewportIndex & 3][1], 0xB6));
	this->roll = TurnAngle(this->roll, 0, TickWhole(&g_cameraRest[this->viewportIndex & 3][2], 0xB6));
}

// Address: 0x000A58B0
// Status: matching
// Entering modes 0 and 1: the camera animation starts.
void PlayerCamera::EnterAnimation() {
	this->animationFrame = 0.0f;
	this->hasKeptYaw = 0;
}

// Address: 0x000A58C0
// Status: matching
// Entering mode 2: as EnterAnimation, and only draw child mask 4.
void PlayerCamera::EnterMode2() {
	this->animationFrame = 0.0f;
	this->m_dwDrawChildMask = 4;
	this->hasKeptYaw = 0;
}

// Address: 0x000A58E0
// Status: matching
// Entering mode 3, the chase camera: places the eye behind the player
// (PlaceBehindPlayer) unless the previous mode leaves it where it is.
void FreeLookLost(PlayerCamera * camera);       // port: PlayerCameraModes.cpp
void FreeLookHandOver(PlayerCamera * camera);
void PlayerCamera::EnterChase() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	// port: another camera had the eye. A rail's, a wall's, a halfpipe's and a hand plant's leave it where it is (below),
	// so the view the player turned goes on after them (Camera Recentering's held view, Keep Angle's angle); the others'
	// is lost
	if (this->mode >= 4 && this->mode <= 7) {
		FreeLookHandOver(this);
	} else {
		FreeLookLost(this);
	}
	switch (this->mode) {
	case 0:
	case 4:
	case 5:
	case 6:
	case 7:
	case 15:
		break;
	case 9:
	case 10:
		this->KeepViewYaw();
		break;
	case 14:
		if (player->cameraBehind_MAYBE != 0) {
			this->PlaceBehindPlayer(&this->pos, &this->target);
		}
		break;
	default:
		this->PlaceBehindPlayer(&this->pos, &this->target);
		if (this->hasKeptYaw == 0) {
			this->keptYaw = this->viewYaw;
			this->hasKeptYaw = 1;
		}
		break;
	}
	player->cameraBehind_MAYBE = 0;
}

// Address: 0x000A59B0
// Status: matching
// Exec0Default of modes 3, 4, 5, 9 and 13: queries the stage collision in
// a box of 38 around the target.
void PlayerCamera::QueryStage() {
	this->getParentAction();
	g_collisionManager.makeAABB(&this->stageQuery.bounds, &this->target, 1, 38.0f);
	this->stageQuery.mask = 0x33B7;
	g_collisionManager.addQuery(&this->stageQuery, -1);
}

// Address: 0x000A5A00
// Status: matching
// Entering mode 9 (lock-on): the yaw starts at the direction to the
// lock-on point.
void PlayerCamera::EnterLockOn() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	this->lockOnYaw = ATan(player->lockonCamPos.x - player->position.x, player->lockonCamPos.z - player->position.z);
	this->LockOnCamera(&this->pos, &this->target);
	if (this->hasKeptYaw == 0) {
		this->keptYaw = this->viewYaw;
		this->hasKeptYaw = 1;
	}
}

// Address: 0x000A5A70
// Status: matching
// Entering mode 10: keeps the eye to blend from.
void PlayerCamera::EnterMode10() {
	this->mode10EyeFrom = this->pos;
	this->mode10Blend = 0.0f;
	if (this->hasKeptYaw == 0) {
		this->keptYaw = this->viewYaw;
		this->hasKeptYaw = 1;
	}
}

// Address: 0x000A5AC0
// Status: matching
// Entering mode 12.
void PlayerCamera::EnterMode12() {
	this->PlaceBehindPlayer(&this->pos, &this->target);
	this->hasKeptYaw = 0;
}

// Address: 0x000A5AF0
// Status: matching
// Entering mode 13 (graffiti): the yaw starts at the direction to the
// graffiti point.
void PlayerCamera::EnterGraffiti() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	this->graffitiYaw = ATan(player->graffitiCamPos.x - player->position.x, player->graffitiCamPos.z - player->position.z);
	this->GraffitiCamera(&this->pos, &this->target);
	if (this->hasKeptYaw == 0) {
		this->keptYaw = this->viewYaw;
		this->hasKeptYaw = 1;
	}
}

// Address: 0x000A5B60
// Status: matching
// Exec1Default of the moving cameras (modes 3, 4, 5, 9 and 13): computes
// the wanted eye and target, raises the eye (cameraHeight, up to 30) when a
// wall is in front of a grounded player or the player is below its ground
// height, moves eye and target a fifth of the way per frame, and pulls the
// eye in front of walls between target and eye.
void PlayerCamera::UpdateMoving() {
	CPlayer * player = (CPlayer *)this->getParentAction();
	D3DVECTOR eye;
	D3DVECTOR target;
	switch (this->mode) {
	case 5:
		this->WallCamera(&eye, &target);
		break;
	case 4:
		this->ChaseCamera(&eye, &target);
		break;
	case 9:
		this->LockOnCamera(&eye, &target);
		break;
	case 13:
		this->GraffitiCamera(&eye, &target);
		break;
	default:
		this->ChaseCameraKeepDistance(&eye, &target);
		break;
	}
	SegmentHits hit;
	if (player->position.y == player->groundY && this->mode == 3) {
		D3DVECTOR dir;
		dir.x = this->target.x - this->pos.x;
		dir.y = 0.0f;
		dir.z = this->target.z - this->pos.z;
		vNormalized(&dir, &dir);
		D3DVECTOR ahead;
		ahead.x = dir.x * 30.0f + player->position.x;
		ahead.y = player->position.y - 5.0f;
		ahead.z = dir.z * 30.0f + player->position.z;
		if (player->speedForwards >= 0.92592591f) {
			this->framesWithoutWall = 0;
		}
		if (g_collisionManager.TraceSegment(&this->stageQuery.results, &this->target, &ahead, &hit, 0x33B7, -1)) {
			if (player->groundY > player->position.y) {
				this->cameraHeight += 0.5f * g_tickStep;
				if (this->cameraHeight > 30.0f) {
					this->cameraHeight = 30.0f;
				}
			} else {
				this->cameraHeight -= 0.5f * g_tickStep;
				if (this->cameraHeight < 0.0f) {
					this->cameraHeight = 0.0f;
				}
			}
			this->framesWithoutWall = 0;
		} else {
			if (g_tick60) {
				this->framesWithoutWall++;
			}
			if (this->framesWithoutWall > 60) {
				this->cameraHeight += 0.5f * g_tickStep;
				if (this->cameraHeight > 30.0f) {
					this->cameraHeight = 30.0f;
				}
			}
		}
	} else if (player->groundY - 5.0f > player->position.y) {
		this->cameraHeight += 0.5f * g_tickStep;
		if (this->cameraHeight > 30.0f) {
			this->cameraHeight = 30.0f;
		}
	} else {
		this->cameraHeight -= 0.5f * g_tickStep;
		if (this->cameraHeight < 0.0f) {
			this->cameraHeight = 0.0f;
		}
	}
	if (player->cameraBehind_MAYBE != 0 && this->mode != 13) {
		this->PlaceBehindPlayer(&this->pos, &this->target);
		this->trackingCameraPos = this->pos;
		this->fpCameraPos = this->target;
		eye = this->pos;
		target = this->target;
		if (this->hasKeptYaw == 0) {
			this->keptYaw = this->viewYaw;
			this->hasKeptYaw = 1;
		}
		player->cameraBehind_MAYBE = 0;
	}
	ApproachVector(&this->target, &target);
	CopyVector(&this->fpCameraPos, &this->target);
	D3DVECTOR last;
	CopyVector(&last, &this->pos);
	ApproachVector(&this->pos, &eye);
	CopyVector(&this->trackingCameraPos, &this->pos);
	this->trackingCameraPos.y += this->cameraHeight;
	void * found;
	if (this->eyePushedIn != 0) {
		if (g_collisionManager.TraceSegment(&this->stageQuery.results, &this->fpCameraPos, &this->trackingCameraPos, &hit, 0x33B7, -1)) {
			if (g_collisionManager.NearestContact(&hit, &found)) {
				this->trackingCameraPos = ((SegmentObjectHit *)found)->point;
			} else {
				this->trackingCameraPos = ((SegmentStageHit *)found)->point;
			}
		} else {
			this->eyePushedIn = 0;
		}
	} else if (g_collisionManager.TraceSegment(&this->stageQuery.results, &last, &this->pos, &hit, 0x33B7, -1)
		&& g_collisionManager.TraceSegment(&this->stageQuery.results, &this->fpCameraPos, &this->trackingCameraPos, &hit, 0x33B7, -1)) {
		this->eyePushedIn = 1;
		if (g_collisionManager.NearestContact(&hit, &found)) {
			if (found != NULL) {
				this->trackingCameraPos = ((SegmentObjectHit *)found)->point;
			}
		} else if (found != NULL) {
			this->trackingCameraPos = ((SegmentStageHit *)found)->point;
		}
	}
	this->eyeDistanceXZ = DistanceXZ(&this->pos.x, &this->target.x);
	this->finalRoll = this->roll;
	this->finalFov = this->fov;
}

// Address: 0x000A60D0
// Status: matching
// Sets the viewport of the camera's screen.
void PlayerCamera::SetScreenViewport() {
	D3DRECT * viewport = &g_viewportsByPlayerCount[g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED)][this->viewportIndex];
	g_pMGameGLInterface->setViewport(viewport);
}

// Address: 0x000A6100
// Status: matching
// Exec1Default of modes 3, 4, 5, 9 and 13.
void PlayerCamera::ExecMoving() {
	this->UpdateMoving();
}

