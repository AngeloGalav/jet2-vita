/* JSRF Decompilation: JSRF/Actor/CProjectile.cpp
The object 0x000862B0-0x000870AD: the projectiles thrown
or dropped by the player's items (CProjectile and its three derived
classes) and ThrowProjectile, which makes them.

Object edges. The functions up to the factory ThrowProjectile come out in the
order they are written in; what waited follows: the scalar deleting
destructor of CProjectile (0x00086F70, behind the constructor, ahead of the
destructor), the derived classes' destructors and scalar deleting
destructors, which the linker folds into one of each (0x00086F90,
0x00087090), and between them CHomingProjectile::UpdateFlight (0x00086FA0), which is
defined ahead of TurnTowardsTarget that it calls. The CPlayer methods from
0x000870B0 on start the next object (PlayerMethodsTwo). The vtables are
0x001CD120-0x001CD25F in .rdata; the CPlayer constants follow at 0x001CD260.
*/

#include <string.h>
#include "CProjectile.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../Stage/CSysTagManager.hpp" // CEffectManager
#include "../Player/PlayerHelpers.hpp" // PlayerModel
#include "../Files/Files.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"

// The move of this tick at a speed that gravity takes from once a frame: over a frame's ticks it comes to the
// frame's move at 60 Hz (the speed itself falls by gravity * g_step a tick)
static float FallMove(float speed, float gravity) {
	return (speed + gravity * (1.0f - g_step) * 0.5f) * g_step;
}

void  __fastcall vSub(D3DVECTOR * u, D3DVECTOR * v);
void  __fastcall vAddProd(D3DVECTOR * u, D3DVECTOR * v, float a);
void  __fastcall vNormalized(D3DVECTOR * out, D3DVECTOR * v);

// Address: 0x000862B0
// Status: matching
CProjectile::CProjectile(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, D3DVECTOR * position, D3DVECTOR * direction)
	: CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)0x8100;
	this->position = *position;
	this->prevPosition = *position;
	this->flightDirection = *direction;
	this->flightDirection.y = 0.0f;
	if (vNormalizedEx(&this->flightDirection, &this->flightDirection) > 0.0f) {
		this->noDirection = FALSE;
	} else {
		this->flightDirection.z = 0.0f;
		this->flightDirection.x = 0.0f;
		this->noDirection = TRUE;
	}
	this->rotationZ = 0;
	this->rotationY = 0;
	this->rotationX = 0;
	this->state = 0;
	this->stateFrames = 0;
	this->stageFrames = 0;
	this->aliveFrames = 0;
	this->model = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0xE);
	this->shadowModel = (struct PlayerModel *)FileGet(eFILETYPE_MISC, 0, 2, 0);
	this->modelAnim_MAYBE = (Progress *)FileGet(eFILETYPE_MISC, 0, 3, 0);
	this->radius = 10.0f;
	memset(&this->stageQuery, 0, sizeof(this->stageQuery));
	this->stageQuery.mask = 0xF3FF;
	this->projectileQuery.collider = g_collisionManager.createColliderSphere(&g_projectileCollider);
	this->projectileQuery.mask1 = 0x40;
	this->projectileQuery.mask2 = 0x41;
	this->projectileQuery.resultCnt = 0;
	this->blastQuery.collider = g_collisionManager.createColliderSphere(&g_blastCollider);
	this->blastQuery.mask1 = 0x40;
	this->blastQuery.mask2 = 1;
	this->blastQuery.resultCnt = 0;
}

// Address: 0x00086F70
// Status: matching
// CProjectile::`scalar deleting destructor', generated with the vtable.

// Address: 0x00086F90
// Status: matching
// Symbol: ??1CMine@@UAE@XZ
// The implicit destructor of CMine (a jump to ~CProjectile), folded
// with those of CHomingProjectile and CFallingProjectile: VC7 emits one per class and
// the linker folded them.

// PC port: what the online game does with a projectile (Mission/NetItems.cpp)
void NetItemFlies(CProjectile * projectile);
void NetItemBlast(CProjectile * projectile);
void NetItemGone(CProjectile * projectile);
void NetItemMine(const D3DVECTOR * at);

// Address: 0x00086460
// Status: matching
CProjectile::~CProjectile() {
	NetItemGone(this);   // PC port: however it ends (its blast, its 1200 frames, its mission's end), the online game forgets it
	if (this->projectileQuery.collider != NULL) {
		g_collisionManager.freeCollider(this->projectileQuery.collider);
	}
	if (this->blastQuery.collider != NULL) {
		g_collisionManager.freeCollider(this->blastQuery.collider);
	}
}

// Address: 0x000864E0
// Status: matching
void CProjectile::Exec0Default() {
	TICK_EVERY(this);
	switch (this->state) {
	case 0:
		this->UpdateFlight();
		NetItemFlies(this);
		return;
	case 1:
		NetItemBlast(this);
		this->state = 2;
		this->stateFrames = 0;
		PushMatrix();
		SetTranslateTransformedCoord(&this->prevPosition.x);
		g_collisionManager.setupSphereCollider(this->blastQuery.collider, &g_blastCollider);
		PopMatrix();
		{
			CEffectManager * child = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (child != NULL) {
				child->CreateEffect(0x14, &this->prevPosition, NULL);
			}
		}
		playSound(eSFXFILE_P_CMN, 0x15, &this->prevPosition);
		// fall through
	case 2:
		// the blast is there on every tick of its 36 frames
		g_collisionManager.addColliderSphereQuery(&this->blastQuery);
		if (g_frame && ++this->stateFrames > 35) {
			this->state = 3;
		}
		break;
	case 3:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x000865D0
// Status: matching
void CProjectile::Exec1Default() {
	if (this->state == 0) {
		this->CheckHit();
	}
}

// Address: 0x000865E0
// Status: matching
void CProjectile::DrawListDefault(unsigned phase) {
	if (this->state <= 1) {
		SetTranslateTransformedCoord(&this->prevPosition.x);
		switch (phase) {
		case 7: {
			D3DVECTOR v;
			TransformVertex(&v.x, NULL);
			this->m_fZ = v.z;
			return;
		}
		case 8:
			PushMatrix();
			RotateY(this->rotationY);
			RotateX(this->rotationX);
			RotateZ(this->rotationZ);
			this->model->Draw(0, 0);
			PopMatrix();
			this->DrawShadow(phase);
			return;
		case 0x11:
		case 0x12:
			RotateY(this->rotationY);
			RotateX(this->rotationX);
			RotateZ(this->rotationZ);
			this->model->Animate(0, 0);
			this->modelAnim_MAYBE->DrawAt(this->model);
			break;
		}
	}
}

// Address: 0x000866F0
// Status: matching
void CProjectile::DrawShadow(unsigned phase) {
	PlayerModel * shadow = this->shadowModel;
	TransformNormal(&shadow->shadowDirection.x, &this->moveDirection.x);
	shadow->shaderValues[2] = 70.0f;
	shadow->alphaOverride = 1.0f;
	shadow->DrawAt(this->model);
}

// Address: 0x00086730
// Status: matching
// Moves out of the stage where the projectile touches it (after 120 frames
// a touch makes it hit), then updates the direction of the last movement.
// Each arm reads the hit record itself: VC7 hoists that read and &position late, past the test of kind, so the record is in eax.
void CProjectile::PushOutOfStage() {
	void * hit;
	SegmentHits probe;
	if (g_frame) this->stageFrames++;
	if (this->stageQuery.results.stageResultCnt > 0 || this->stageQuery.results.objectResultCnt > 0) {
		if (g_collisionManager.TraceSphere(&this->stageQuery.results, &this->worldPosition, this->radius, &probe, 0xFFFF, -1)) {
			int kind = g_collisionManager.NearestContact(&probe, &hit);
			if (kind == 0) {
				SegmentStageHit * record = (SegmentStageHit *)hit;
				vAdd(&this->position, &record->offset);
				this->hitNormal = record->normal;
			} else {
				SegmentObjectHit * record = (SegmentObjectHit *)hit;
				vAdd(&this->position, &record->tri.offset);
				this->hitNormal = record->tri.normal;
			}
			if (this->stageFrames > 120) {
				this->state = 1;
			}
		}
	}
	vDiff(&this->moveDirection, &this->position, &this->prevPosition);
	if (vNormalizedEx(&this->moveDirection, &this->moveDirection) <= 0.0f) {
		this->moveDirection.x = 0.0f;
		this->moveDirection.y = 0.0f;
		this->moveDirection.z = 0.0f;
	}
	this->prevPosition = this->position;
}

// Address: 0x00086850
// Status: matching
// Queries the projectile's collider once colliderDelay frames have passed.
void CProjectile::QueryAfterDelay() {
	if (this->stateFrames > this->colliderDelay) {
		g_collisionManager.setupSphereCollider(this->projectileQuery.collider, &g_projectileCollider);
		g_collisionManager.addColliderSphereQuery(&this->projectileQuery);
		return;
	}
	if (g_frame) this->stateFrames++;
	this->projectileQuery.resultCnt = 0;
}

// Address: 0x000868A0
// Status: matching
// Flies one frame under gravity; deleted after 1200 frames.
void CProjectile::FlyOneFrame() {
	this->position.x += this->flightDirection.x * this->horizontalSpeed * g_step;
	this->position.z += this->flightDirection.z * this->horizontalSpeed * g_step;
	this->position.y += FallMove(this->verticalSpeed, this->flightParams->gravity);
	this->verticalSpeed -= this->flightParams->gravity * g_step;
	if (g_frame && ++this->aliveFrames > 1200) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
}

// Address: 0x00086900
// Status: matching
CMine::CMine(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, D3DVECTOR * position, D3DVECTOR * direction)
	: CProjectile(lpParent, ActID, ActFlag, position, direction) {
	this->colliderDelay = 10;
}

// Address: 0x00086940
// Status: matching
void CMine::UpdateFlight() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->prevPosition.x);
	this->QueryAfterDelay();
	PopMatrix();
}

// Address: 0x00086960
// Status: matching
void CMine::CheckHit() {
	if (this->projectileQuery.resultCnt > 0) {
		this->state = 1;
	}
}

// Address: 0x00086980
// Status: matching
CHomingProjectile::CHomingProjectile(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, D3DVECTOR * position, D3DVECTOR * direction, eACTID target)
	: CProjectile(lpParent, ActID, ActFlag, position, direction) {
	this->flightParams = &g_flightParams;
	this->horizontalSpeed = g_flightParams.speed;
	this->verticalSpeed = g_flightParams.speedY;
	this->colliderDelay = 10;
	this->targetID = target;
	this->homing = TRUE;
	this->rising = TRUE;
	if (this->noDirection) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(target);
		if (player != NULL) {
			D3DVECTOR dir;
			vDiff(&dir, &player->position, &this->prevPosition);
			dir.y = 0.0f;
			if (vNormalizedEx(&dir, &dir) > 0.0f) {
				this->flightDirection = dir;
			} else {
				this->flightDirection.x = 0.0f;
				this->flightDirection.z = 1.0f;
			}
		} else {
			this->flightDirection.x = 0.0f;
			this->flightDirection.z = 1.0f;
		}
		this->noDirection = FALSE;
	}
}

// Address: 0x00086FA0
// Status: matching
void CHomingProjectile::UpdateFlight() {
	this->rotationX -= TickWhole(TickRest(this, 0), 0x222);
	this->rotationY += TickWhole(TickRest(this, 1), 0x111);
	this->rotationZ -= TickWhole(TickRest(this, 2), 0x111);
	if (this->homing) {
		CPlayer * target = (CPlayer *)g_lpActMan->GetAction(this->targetID);
		if (target != NULL && !target->invisible) {
			this->TurnTowardsTarget(target);
		} else {
			this->homing = FALSE;
			this->verticalSpeed = this->horizontalSpeed * this->flightDirection.y;
		}
	}
	if (!this->homing) {
		this->FlyOneFrame();
	}
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	TransformVertex(&this->worldPosition.x, NULL);
	g_collisionManager.makeAABB(&this->stageQuery.bounds, &this->worldPosition, 1, this->radius);
	g_collisionManager.addQuery(&this->stageQuery, -1);
	this->QueryAfterDelay();
	PopMatrix();
}

// Address: 0x00086AA0
// Status: matching
void CHomingProjectile::CheckHit() {
	this->PushOutOfStage();
	if (this->projectileQuery.resultCnt > 0) {
		this->state = 1;
	}
}

// Address: 0x00086AC0
// Status: matching
// Turns the direction towards the target by at most the turn limit (while
// rising about the up axis only, then towards a point 15 units above the
// target), then moves.
void CHomingProjectile::TurnTowardsTarget(CPlayer * target) {
	D3DVECTOR dir;
	MGLROTATE rot;
	// the most it turns this tick: the frame's limit shared out over the ticks
	int turnLimit = TickWhole(TickRest(this, 3), (float)this->flightParams->turnLimit);
	if (!this->rising) {
		dir = target->position;
		dir.y += 15.0f;
		vSub(&dir, &this->prevPosition);
		if (vNormalizedEx(&dir, &dir) > 0.0f) {
			float d = vDot(&dir, &this->flightDirection);
			if (FAbs(d) < 0.999f) {
				vVecProd((D3DVECTOR *)rot.axis, &this->flightDirection, &dir);
				vNormalized((D3DVECTOR *)rot.axis, (D3DVECTOR *)rot.axis);
				int angle = ASin(d) & 0xFFFF;
				int limit = turnLimit;
				if ((short)angle > limit) {
					rot.angle = limit;
				} else if ((short)angle < -limit) {
					rot.angle = -limit;
				} else {
					rot.angle = angle;
				}
				PushMatrix();
				Rotate(&rot);
				TransformNormal(&this->flightDirection.x, &this->flightDirection.x);
				PopMatrix();
			}
		}
		vAddProd(&this->position, &this->flightDirection, this->horizontalSpeed * g_step);
		return;
	}
	vDiff(&dir, &target->position, &this->prevPosition);
	dir.y = 0.0f;
	if (vNormalizedEx(&dir, &dir) > 0.0f) {
		float d = vDot(&dir, &this->flightDirection);
		if (FAbs(d) < 0.999f) {
			vVecProd((D3DVECTOR *)rot.axis, &this->flightDirection, &dir);
			int angle = ASin(d) & 0xFFFF;
			if ((short)angle > turnLimit) {
				rot.angle = turnLimit;
			} else if ((short)angle < -turnLimit) {
				rot.angle = -turnLimit;
			} else {
				rot.angle = angle;
			}
			PushMatrix();
			Rotate(&rot);
			TransformNormal(&this->flightDirection.x, &this->flightDirection.x);
			PopMatrix();
		} else if (d < 0.0f) {
			rot.axis[0] = 0.0f;
			rot.axis[1] = 1.0f;
			rot.axis[2] = 0.0f;
			rot.angle = turnLimit;
			PushMatrix();
			Rotate(&rot);
			TransformNormal(&this->flightDirection.x, &this->flightDirection.x);
			PopMatrix();
		}
	}
	this->position.x += this->flightDirection.x * this->horizontalSpeed * g_step;
	this->position.z += this->flightDirection.z * this->horizontalSpeed * g_step;
	this->position.y += FallMove(this->verticalSpeed, this->flightParams->gravity);
	if ((this->verticalSpeed -= this->flightParams->gravity * g_step) <= 0.0f) {
		this->rising = FALSE;
	}
}

// Address: 0x00086D30
// Status: matching
CFallingProjectile::CFallingProjectile(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, D3DVECTOR * position, D3DVECTOR * direction)
	: CProjectile(lpParent, ActID, ActFlag, position, direction) {
	this->flightParams = &g_flightParams;
	this->horizontalSpeed = g_flightParams.speed;
	this->verticalSpeed = g_flightParams.speedY;
	this->colliderDelay = 10;
}

// Address: 0x00087090
// Status: matching
// Symbol: ??_GCFallingProjectile@@UAEPAXI@Z
// CFallingProjectile::`scalar deleting destructor', folded with those of
// CMine and CHomingProjectile. The copy kept lies behind
// CHomingProjectile::UpdateFlight, so it is this class's, the last one made.

// Address: 0x00086D90
// Status: matching
void CFallingProjectile::UpdateFlight() {
	this->rotationX -= TickWhole(TickRest(this, 0), 0x222);
	this->rotationY += TickWhole(TickRest(this, 1), 0x111);
	this->rotationZ -= TickWhole(TickRest(this, 2), 0x111);
	this->FlyOneFrame();
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	TransformVertex(&this->worldPosition.x, NULL);
	g_collisionManager.makeAABB(&this->stageQuery.bounds, &this->worldPosition, 1, this->radius);
	g_collisionManager.addQuery(&this->stageQuery, -1);
	this->QueryAfterDelay();
	PopMatrix();
}

// Address: 0x00086E30
// Status: matching
void ThrowProjectile(D3DVECTOR * position, D3DVECTOR * direction, int target, int kind) {
	CActBase * mission = g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL) {
		switch (kind) {
		case 0:
			new CMine(mission, eACTID_NOTINDEXED, eACTFLAG_NONE, position, direction);
			NetItemMine(position);
			break;
		case 1: {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction((eACTID)target);
			if (player != NULL && !player->invisible) {
				new CHomingProjectile(mission, eACTID_NOTINDEXED, eACTFLAG_NONE, position, direction, (eACTID)target);
				break;
			}
		}
			// fall through: a missing or invisible target gets a plain throw
		case 2:
			new CFallingProjectile(mission, eACTID_NOTINDEXED, eACTFLAG_NONE, position, direction);
			break;
		}
	}
}

// Address: 0x0020DA18
ColliderSpherePart g_projectileColliderParts[1] = {
	{ { 0.0f, 0.0f, 0.0f, 10.0f }, { 0.0f, 0.0f, 0.0f }, 3, 0 }
};

extern ColliderSpherePart g_projectileColliderParts[1];
// Address: 0x0020DA3C
ColliderSphere g_projectileCollider = { g_projectileColliderParts, 1, { { 0.0f, 0.0f, 0.0f, 10.0f } } };

// Address: 0x0020DA54
ColliderSpherePart g_blastColliderParts[1] = {
	{ { 0.0f, 0.0f, 0.0f, 12.5f }, { 0.0f, 0.0f, 0.0f }, 6, 0 }
};

extern ColliderSpherePart g_blastColliderParts[1];
// Address: 0x0020DA78
ColliderSphere g_blastCollider = { g_blastColliderParts, 1, { { 0.0f, 0.0f, 0.0f, 12.5f } } };

// Address: 0x0020DA90
FlightParams g_flightParams = { 4.1666665f, 0.54444444f, 0.027222224f, 0x444 };
