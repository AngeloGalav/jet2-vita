/* JSRF Decompilation: JSRF/Actor/Ball.cpp
Object 0x000850C0-0x000862A5: CBall, a ball-like
action that moves under gravity, bounces off the stage collision and, in one
mode, follows a player.

State tables: the object has five states (field state). g_ballEnterStates holds the
function run when a state is entered, g_ballMoveStates the movement run by
Exec0Default while FLAG_POSITION_SET is clear and g_ballPlacedStates
the one run when it is set; g_ballResolveStates is run by Exec1Default.
*/

#include <string.h>
#include "Ball.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../Files/Files.hpp"
#include "../Effect/CRibbonTrail.hpp"
#include "../../MUSASHI/MMath.hpp"

void  __fastcall vAddProd(D3DVECTOR * u, D3DVECTOR * v, float a);
void  __fastcall vSub(D3DVECTOR * u, D3DVECTOR * v);
void  __fastcall vDiff(D3DVECTOR * out, D3DVECTOR * u, D3DVECTOR * v);
void  __fastcall vVecProd(D3DVECTOR * out, D3DVECTOR * u, D3DVECTOR * v);
void  __fastcall vMultNorm(D3DVECTOR * out, D3DVECTOR * v, float a);
void  __fastcall vNormalized(D3DVECTOR * out, D3DVECTOR * v);
float __fastcall vNormalizedEx(D3DVECTOR * out, D3DVECTOR * v);
float __fastcall vDot(D3DVECTOR * u, D3DVECTOR * v);
float       __fastcall vDist(D3DVECTOR * u, D3DVECTOR * v);
void AddRibbonPoint(eACTID index);
void MakeRibbon(CActBase * lpParent, eACTID ActID, struct TrailParam * param);

#include "../Core/TickRate.hpp"

extern ColliderSphere g_ballCollider;

// The move of this tick at a speed that gravity takes from once a frame: over a frame's ticks it comes to the
// frame's move at 60 Hz (the speed itself falls by gravity * g_step a tick)
static float FallMove(float speed, float gravity) {
	return (speed + gravity * (1.0f - g_step) * 0.5f) * g_step;
}
extern BallParams   g_ballParams;
extern BallParams   g_ballRiseParams;
extern BallParams   g_ballHighLaunchParams;
extern TrailParam g_ballRibbonParam;

// Address: 0x000850C0
// Status: matching
void CBall::Throw(int stateIndex, D3DVECTOR * position, D3DVECTOR * direction, D3DVECTOR * previousPosition, eACTID receiver) {
	this->state = stateIndex;
	if (previousPosition != NULL) {
		this->prevPosition = *previousPosition;
	} else {
		this->prevPosition = *position;
	}
	this->position = *position;
	this->receiver = receiver;
	this->stateFrames = 0;
	this->flags |= FLAG_POSITION_SET;
	if (direction != NULL) {
		this->heading = *direction;
		this->heading.y = 0;
		if (vNormalizedEx(&this->heading, &this->heading) <= 0.0f) {
			this->heading.z = 0;
			this->heading.x = 0;
			this->flags |= FLAG_NO_HEADING;
		}
	}
	memset(&this->moveDirection, 0, sizeof(this->moveDirection));
	this->moveDistance = 0;
	(this->*g_ballEnterStates[this->state])();
}

// Address: 0x000851A0
// Status: matching
void CBall::SetRestPosition(D3DVECTOR * position) {
	if (this->state == STATE_REST) {
		this->prevPosition = *position;
		this->position = *position;
	}
}

// Address: 0x000851E0
// Status: matching
void CBall::PlaceAt(int unused, D3DVECTOR * position) {
	this->flags &= ~FLAG_VISIBLE;
	this->state = STATE_REST;
	this->prevPosition = *position;
	this->position = *position;
	this->flags |= FLAG_POSITION_SET;
	this->receiver = eACTID_NOTINDEXED;
	this->stateFrames = 0;
	memset(&this->moveDirection, 0, sizeof(this->moveDirection));
	this->moveDistance = 0;
	(this->*g_ballEnterStates[this->state])();
	this->movementQuery.results.stageResultCnt = 0;
	this->movementQuery.results.objectResultCnt = 0;
}

// Address: 0x00085280
// Status: matching
CBall::CBall(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag) :
	CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)0x4100;
	this->state = STATE_REST;
	memset(&this->prevPosition, 0, sizeof(this->prevPosition));
	memset(&this->position, 0, sizeof(this->position));
	memset(&this->pitch, 0, 3 * sizeof(int));
	memset(&this->heading, 0, sizeof(this->heading));
	memset(&this->moveDirection, 0, sizeof(this->moveDirection));
	this->speed = 0;
	this->speedY = 0;
	this->moveDistance = 0;
	this->stateFrames = 0;
	this->queryDelay = 0;
	this->receiver = eACTID_NOTINDEXED;
	this->flags = 0x11;
	this->params = &g_ballParams;
	this->hitCount_MAYBE = 0;
	this->lastPlayerId_MAYBE = -1;
	this->model = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0xF);
	this->shadowModel_MAYBE = (Progress *)FileGet(eFILETYPE_MISC, 0, 3, 0);
	memset(&this->movementQuery, 0, sizeof(this->movementQuery));
	this->movementQuery.mask = 0xFFFF;
	this->sphereQuery.collider = g_collisionManager.createColliderSphere(&g_ballCollider);
	this->sphereQuery.mask1 = 0x1000;
	this->sphereQuery.mask2 = 1;
	this->sphereQuery.resultCnt = 0;
	g_ballRibbonParam.texKey = (UINT)(size_t)FileGet(eFILETYPE_MISC, 0, 0, 2);
	this->ribbonId = g_lpActMan->GetFreeActionID(eACTID_BALLRIBBON_MIN, eACTID_BALLRIBBON_MAX);
	MakeRibbon(this, (eACTID)this->ribbonId, &g_ballRibbonParam);
}

// Address: 0x00086180
// Status: matching
// CBall::`scalar_deleting_destructor', generated here with the vtable
// by the constructor.

// Address: 0x000861A0
// Status: matching
// One step of the ball against the stage: a hit bounces it, without one the direction and speed follow the move
// (unless FLAG_POSITION_SET holds them). The query sets a flag and the two outcomes are told apart behind it, the miss
// first: the compiler removes the second test, but its arms keep their places, so the miss lies between the query
// and the bounce until the bounce and the end are moved up behind the query.
void CBall::ResolveCollision() {
	void * hit = NULL;
	SegmentHits probe;
	BOOL isStageHit;
	BOOL found = FALSE;
	if ((this->movementQuery.results.stageResultCnt > 0 || this->movementQuery.results.objectResultCnt > 0) &&
	    g_collisionManager.TraceSweptSphere(&this->movementQuery.results, &this->prevPosition, &this->position, 3.5f, &probe, 0xFFFF, 0, -1)) {
		isStageHit = g_collisionManager.NearestContact(&probe, &hit) == 0;
		found = TRUE;
	}
	if (!found) {
		if (!(this->flags & FLAG_POSITION_SET)) {
			vDiff(&this->moveDirection, &this->position, &this->prevPosition);
			// the distance of a frame at this speed
			this->moveDistance = vNormalizedEx(&this->moveDirection, &this->moveDirection) / g_step;
		}
	} else {
		this->Bounce(hit, isStageHit);
		if (this->flags & FLAG_HOMING) {
			this->flags &= ~FLAG_HOMING;
			g_CarriedBall.SetState(0);
		}
	}
	this->prevPosition = this->position;
	this->movementQuery.results.objectGrindPathResultCnt = 0;
	this->movementQuery.results.stageGrindPathResultCnt = 0;
}

// Address: 0x000862A0
// Status: matching
void CBall::ResolveMovement() {
	this->ResolveCollision();
}

// Address: 0x00085410
// Status: matching
CBall::~CBall() {
	SetActionDelete((eACTID)this->ribbonId);
	if (this->sphereQuery.collider != NULL) {
		g_collisionManager.freeCollider(this->sphereQuery.collider);
	}
}

// Address: 0x00085480
// Status: matching
void CBall::Exec0Default() {
	TICK_EVERY(this);
	if (!(this->flags & FLAG_POSITION_SET)) {
		(this->*g_ballMoveStates[this->state])();
		return;
	}
	(this->*g_ballPlacedStates[this->state])();
	this->flags |= FLAG_MOVE_SKIPPED;
}

// Address: 0x000854B0
// Status: matching
void CBall::Exec1Default() {
	(this->*g_ballResolveStates[this->state])();
	if (this->flags & FLAG_MOVE_SKIPPED) {
		this->flags &= ~(FLAG_POSITION_SET | FLAG_MOVE_SKIPPED);
	}
	g_CarriedBall.SetPositionOnly(&this->prevPosition);
}

// Address: 0x000854E0
// Status: matching
void CBall::DrawListDefault(unsigned phase) {
	if (this->flags & FLAG_VISIBLE) {
		SetTranslateTransformedCoord(&this->prevPosition.x);
		switch (phase) {
		case 7: {
			float out[3];
			TransformVertex(out, NULL);
			this->m_fZ = out[2];
			return;
		}
		case 8:
			PushMatrix();
			RotateY(this->yaw);
			RotateX(this->pitch);
			this->model->Draw(0, 0);
			AddRibbonPoint((eACTID)this->ribbonId);
			PopMatrix();
			return;
		case 0xF:
		case 0x10:
			RotateY(this->yaw);
			RotateX(this->pitch);
			this->model->Animate(0, 0);
			this->shadowModel_MAYBE->DrawAt(this->model);
			break;
		}
	}
}

// Address: 0x000855D0
// Status: matching
void CBall::AddMovementQuery() {
	D3DVECTOR points[2];
	points[0] = this->prevPosition;
	points[1] = this->position;
	g_collisionManager.makeAABB(&this->movementQuery.bounds, points, 2, 3.5f);
	g_collisionManager.addQuery(&this->movementQuery, -1);
}

// Address: 0x00085640
// Status: matching
void CBall::UpdateColliderQuery() {
	if (this->stateFrames > this->queryDelay) {
		if (this->flags & FLAG_HOMING) {
			this->sphereQuery.collider->parts->subtype = 1;
		} else if (this->flags & FLAG_VISIBLE) {
			this->sphereQuery.collider->parts->subtype = 0;
		} else {
			this->sphereQuery.collider->parts->subtype = 2;
		}
		g_collisionManager.setupSphereCollider(this->sphereQuery.collider, &g_ballCollider);
		g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
	} else {
		if (g_frame) this->stateFrames++;
		this->sphereQuery.resultCnt = 0;
	}
}

// Address: 0x000856D0
// Status: matching
void CBall::Bounce(void * hitInfo, BOOL isStageHit) {
	BOOL plainSurface_MAYBE = TRUE;
	D3DVECTOR up;
	D3DVECTOR normal;
	D3DVECTOR velocity;
	up.x = 0;
	up.y = 1.0f;
	up.z = 0;
	if (isStageHit) {
		SegmentStageHit * hit = (SegmentStageHit *)hitInfo;
		this->position = hit->point;
		vAddProd(&this->position, &hit->normal, 3.6f);
		normal = hit->normal;
		if (hit->flags & 0x200) {
			plainSurface_MAYBE = FALSE;
			if (vDot(&up, &normal) >= 0.999f) {
				normal.x = g_fRng.get() * 0.1f + normal.x;
				normal.z = g_fRng.get() * 0.1f + normal.z;
				vNormalized(&normal, &normal);
			}
		}
	} else {
		SegmentObjectHit * hit = (SegmentObjectHit *)hitInfo;
		this->position = hit->tri.point;
		vAddProd(&this->position, &hit->tri.normal, 3.6f);
		normal = hit->tri.normal;
		if (hit->tri.flags & 0x200) {
			plainSurface_MAYBE = FALSE;
			if (vDot(&up, &normal) >= 0.999f) {
				normal.x = g_fRng.get() * 0.1f + normal.x;
				normal.z = g_fRng.get() * 0.1f + normal.z;
				vNormalized(&normal, &normal);
			}
		}
	}
	D3DVECTOR * heading = &this->heading;
	velocity = *heading;
	velocity.x = velocity.x * this->speed;
	velocity.y = this->speedY;
	velocity.z = velocity.z * this->speed;
	float speed = vNormalizedEx(&velocity, &velocity) * this->params->bounceFactor;
	if (speed < 0.46296296f && (!plainSurface_MAYBE || vDot(&up, &normal) < 0.7f)) {
		speed = 0.46296296f;
	}
	this->moveDirection.x = velocity.x;
	this->moveDirection.y = velocity.y;
	this->moveDirection.z = velocity.z;
	this->moveDistance = this->params->bounceFactor * this->moveDistance;
	vAddProd(&velocity, &normal, vDot(&velocity, &normal) * -2.0f);
	vMultNorm(&velocity, &velocity, speed);
	this->speedY = velocity.y;
	velocity.y = 0;
	this->speed = vNormalizedEx(heading, &velocity);
	if (this->speed < 0.09259259f) {
		this->speed = 0;
		memset(heading, 0, sizeof(*heading));
	}
	if (this->speed == 0.0f && FAbs(this->speedY) < 0.18518518f) {
		this->speedY = 0;
	}
	if (this->speed == 0.0f && this->speedY == 0.0f) {
		this->state = STATE_REST;
		D3DVECTOR * v = &this->position;
		this->prevPosition = *v;
		this->position = *v;
		this->receiver = eACTID_NOTINDEXED;
		this->stateFrames = 0;
		this->flags |= FLAG_POSITION_SET;
		memset(&this->moveDirection, 0, sizeof(this->moveDirection));
		this->moveDistance = 0;
		(this->*g_ballEnterStates[this->state])();
	}
}

// Address: 0x00085A60
// Status: matching
// The rotate block of the second half is written in both arms and merged by VC7 after allocation: that merge
// is where mov ecx, edi before mov edx, edi comes from. A shared label for it gives the other order.
void CBall::FollowPlayer(CPlayer * player) {
	D3DVECTOR direction;
	MGLROTATE rotation;
	// the most it turns this tick: the frame's limit shared out over the ticks
	int turnLimit = TickWhole(TickRest(this, 0), (float)this->params->turnLimit);
	if (!(this->flags & FLAG_RISING)) {
		direction = player->position;
		direction.y = direction.y + 15.0f;
		vSub(&direction, &this->prevPosition);
		if (vNormalizedEx(&direction, &direction) > 0.0f) {
			D3DVECTOR * heading = &this->heading;
			float dot = vDot(&direction, heading);
			if (FAbs(dot) < 0.999f) {
				vVecProd((D3DVECTOR *)rotation.axis, heading, &direction);
				vNormalized((D3DVECTOR *)rotation.axis, (D3DVECTOR *)rotation.axis);
				int angle = ASin(dot) & 0xFFFF;
				int limit = turnLimit;
				if ((short)angle > limit) {
					rotation.angle = limit;
				} else {
					rotation.angle = -limit;
					if ((short)angle >= -limit) {
						rotation.angle = angle;
					}
				}
				PushMatrix();
				Rotate(&rotation);
				TransformNormal(&heading->x, &heading->x);
				PopMatrix();
			}
		}
		vAddProd(&this->position, &this->heading, this->speed * g_step);
		return;
	}
	vDiff(&direction, &player->position, &this->prevPosition);
	direction.y = 0;
	if (vNormalizedEx(&direction, &direction) > 0.0f) {
		D3DVECTOR * heading = &this->heading;
		float dot = vDot(&direction, heading);
		if (FAbs(dot) < 0.999f) {
			vVecProd((D3DVECTOR *)rotation.axis, heading, &direction);
			int angle = ASin(dot) & 0xFFFF;
			int limit = turnLimit;
			if ((short)angle > limit) {
				rotation.angle = limit;
			} else {
				rotation.angle = -limit;
				if ((short)angle >= -limit) {
					rotation.angle = angle;
				}
			}
			PushMatrix();
			Rotate(&rotation);
			TransformNormal((float *)heading, (float *)heading);
			PopMatrix();
		} else if (dot < 0.0f) {
			rotation.axis[0] = 0;
			rotation.axis[1] = 1.0f;
			rotation.axis[2] = 0;
			rotation.angle = turnLimit;
			PushMatrix();
			Rotate(&rotation);
			TransformNormal((float *)heading, (float *)heading);
			PopMatrix();
		}
	}
	this->position.x = this->heading.x * this->speed * g_step + this->position.x;
	this->position.z = this->heading.z * this->speed * g_step + this->position.z;
	this->position.y = this->position.y + FallMove(this->speedY, this->params->gravity);
	this->speedY = this->speedY - this->params->gravity * g_step;
	if (this->speedY <= 0.0f) {
		this->flags &= ~FLAG_RISING;
	}
}

// Address: 0x00085CE0
// Status: matching
void CBall::EnterRest() {
	this->queryDelay = 10;
	this->prevPosition = this->position;
}

// Address: 0x00085D10
// Status: matching
void CBall::RelaxPitch() {
	if (this->flags & FLAG_VISIBLE) {
		PushMatrix();
		SetTranslateTransformedCoord(&this->prevPosition.x);
		this->UpdateColliderQuery();
		PopMatrix();
		int angle = this->pitch;
		if (angle != 0) {
			int step;
			int most = TickWhole(TickRest(this, 1), 0x222);
			if ((short)angle > most) {
				step = most;
			} else {
				step = (short)angle < -most ? -most : angle;
			}
			this->pitch = angle - step;
		}
	}
}

// The spin a moving ball gets from the distance it covered, and its yaw along its heading
inline void CBall::Spin() {
	this->pitch += (int)(this->moveDistance * 546.0f * g_step);
	this->yaw = ATan(this->heading.x, this->heading.z);
}

// Address: 0x00085D70
// Status: matching
void CBall::EnterLaunchAtPlayer() {
	D3DVECTOR direction;
	this->flags |= FLAG_VISIBLE | FLAG_HOMING | FLAG_RISING;
	this->speed = this->params->speed;
	this->queryDelay = 10;
	this->params = &g_ballParams;
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->receiver);
	float factor = 1.0f;
	if (player != NULL) {
		if (this->flags & FLAG_NO_HEADING) {
			vDiff(&direction, &player->position, &this->prevPosition);
			direction.y = 0;
			if (vNormalizedEx(&direction, &direction) > 0.0f) {
				this->heading = direction;
			} else {
				this->heading.x = 0;
				this->heading.z = 1.0f;
			}
		}
		this->flags &= ~FLAG_NO_HEADING;
		factor = vDist(&player->position, &this->prevPosition);
		if (factor < 150.0f) {
			factor = factor * 0.0066666669f;
		} else {
			factor = 1.0f;
		}
	} else if (this->flags & FLAG_NO_HEADING) {
		this->heading.x = 0;
		this->heading.z = 1.0f;
	}
	this->speedY = factor * this->params->speedY;
}

// Address: 0x00085EA0
// Status: matching
void CBall::MoveLaunched() {
	if (this->flags & FLAG_HOMING) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(this->receiver);
		if (player != NULL) {
			this->FollowPlayer(player);
		} else {
			this->flags &= ~FLAG_HOMING;
			this->speedY = this->speed * this->heading.y;
		}
		if (this->flags & FLAG_HOMING) {
			goto rotate;
		}
	}
	this->position.x = this->heading.x * this->speed * g_step + this->position.x;
	this->position.z = this->heading.z * this->speed * g_step + this->position.z;
	this->position.y = FallMove(this->speedY, this->params->gravity) + this->position.y;
	this->speedY = this->speedY - this->params->gravity * g_step;
rotate:
	this->Spin();
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	this->AddMovementQuery();
	this->UpdateColliderQuery();
	PopMatrix();
}

// Address: 0x00085F80
// Status: matching
void CBall::EnterLaunch() {
	this->flags |= FLAG_VISIBLE;
	this->speed = this->params->speed;
	this->speedY = this->params->speedY;
	this->queryDelay = 10;
	this->params = &g_ballParams;
}

// Address: 0x00085FC0
// Status: matching
void CBall::MoveAirborne() {
	this->position.x = this->heading.x * this->speed * g_step + this->position.x;
	this->position.z = this->heading.z * this->speed * g_step + this->position.z;
	this->position.y = FallMove(this->speedY, this->params->gravity) + this->position.y;
	this->speedY = this->speedY - this->params->gravity * g_step;
	this->Spin();
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	this->AddMovementQuery();
	this->UpdateColliderQuery();
	PopMatrix();
}

// Address: 0x00086060
// Status: matching
void CBall::UpdateQueries() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	this->AddMovementQuery();
	this->UpdateColliderQuery();
	PopMatrix();
}

// Address: 0x00086090
// Status: matching
void CBall::EnterRise() {
	this->flags |= FLAG_VISIBLE;
	this->queryDelay = 10;
	this->params = &g_ballRiseParams;
	this->speed = 0;
	this->speedY = g_ballRiseParams.speedY;
}

// Address: 0x000860D0
// Status: matching
void CBall::EnterHighLaunch() {
	this->flags |= FLAG_VISIBLE;
	this->queryDelay = 10;
	this->params = &g_ballHighLaunchParams;
	this->speed = g_ballHighLaunchParams.speed;
	this->speedY = g_ballHighLaunchParams.speedY;
}

// Address: 0x00086110
// Status: matching
void CreateBall(CActBase * parent, eACTID type) {
	if (parent == NULL) {
		parent = g_lpActMan->GetAction(eACTID_MISSION);
	}
	new CBall(parent, type, eACTFLAG_NONE);
}

// Address: 0x0020D924
ColliderSpherePart g_ballColliderParts[1] = {
	{ { 0.0f, 0.0f, 0.0f, 3.5f }, { 0.0f, 0.0f, 0.0f }, 0xc, 0 }
};

extern ColliderSpherePart g_ballColliderParts[1];
// Address: 0x0020D948
ColliderSphere g_ballCollider = { g_ballColliderParts, 1, { { 0.0f, 0.0f, 0.0f, 3.5f } } };

// Address: 0x0020D960
BallParams g_ballParams = { 3.2407408f, 0.8333333f, 0.027777778f, 0x222, 0.7f };

// Address: 0x0020D974
BallParams g_ballRiseParams = { 3.2407408f, 1.6666666f, 0.027777778f, 0x444, 0.7f };

// Address: 0x0020D988
BallParams g_ballHighLaunchParams = { 1.8518518f, 3.3333333f, 0.027777778f, 0x444, 0.7f };

// Address: 0x0020D99C
TrailParam g_ballRibbonParam = { { 0, 0, 0 }, 1.0f, 30, 0xFFFFFFFF, 0xFFFFFFFF, 0.0f, 0.0f, 0.98f, 1.0f };

// Address: 0x0020D9C8
BallStateFunc g_ballEnterStates[5] = {
	&CBall::EnterRest,
	&CBall::EnterLaunchAtPlayer,
	&CBall::EnterLaunch,
	&CBall::EnterRise,
	&CBall::EnterHighLaunch
};

// Address: 0x0020D9DC
BallStateFunc g_ballMoveStates[5] = {
	&CBall::RelaxPitch,
	&CBall::MoveLaunched,
	&CBall::MoveAirborne,
	&CBall::MoveAirborne,
	&CBall::MoveAirborne
};

// Address: 0x0020D9F0
BallStateFunc g_ballPlacedStates[5] = {
	&CBall::RelaxPitch,
	&CBall::UpdateQueries,
	&CBall::UpdateQueries,
	&CBall::UpdateQueries,
	&CBall::UpdateQueries
};

// Address: 0x0020DA04
BallStateFunc g_ballResolveStates[5] = {
	&CBall::Nop0Arg,
	&CBall::ResolveMovement,
	&CBall::ResolveMovement,
	&CBall::ResolveMovement,
	&CBall::ResolveMovement
};
