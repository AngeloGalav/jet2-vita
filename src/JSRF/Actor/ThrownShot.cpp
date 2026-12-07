/* JSRF Decompilation: JSRF/Actor/ThrownShot.cpp
Object 0x000E69E0-0x000E765F: the action CThrownShot (vtable 0x001CEDA0,
0x5B0 bytes), a thrown object that moves in a straight line and is stopped by
the stage, derived from CActBase. Constructor 0x000E69E0, destructor
0x000E6C30, the states of g_thrownShotStates, the helpers, the draw of the trail
(0x000E6F70), the factory 0x000E73D0, the scalar deleting destructor 0x000E7450
(implicit), the slots 0x000E7470, 0x000E7540, 0x000E7550 and the state
0x000E7620 (a tail jump to 0x000E7260). The next object starts at 0x000E7670.
The vtable (0x001CEDA0) lies in the constant pool of the object: the
constants of the first half are before it, those of the second half (0x1CEDE0)
after it. Data is 0x00218E04-0x00218E6F.
*/

#include "ThrownShot.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"

// The sphere of the collider: one part of radius 3
// Address: 0x00218E04
static ColliderSpherePart g_thrownShotSphereParts[1] = {
	{ { 0.0f, 0.0f, -9.0f, 3.0f }, { 0.0f, 0.0f, 0.0f }, 1, 0x12 }
};
// Address: 0x00218E28
static ColliderSphere g_thrownShotSphere = { g_thrownShotSphereParts, 1, { 0.0f, 0.0f, -9.0f, 3.0f } };

// The place of the object in the frame of its direction
// Address: 0x00218E40
static D3DVECTOR g_thrownShotTip = { 0.0f, 0.0f, 24.0f };

// The table of the states
// Address: 0x00218E4C
ThrownShotState g_thrownShotStates[6] = {
	&CThrownShot::State0, &CThrownShot::State1, &CThrownShot::State2,
	&CThrownShot::State3, &CThrownShot::State4, &CThrownShot::Nop0Arg
};

// The axis that the trail is measured against
// Address: 0x00218E64
static D3DVECTOR g_trailAxis = { 0.0f, 0.0f, 1.0f };

// Address: 0x000E69E0
// Status: matching
// Initializes the thrown object and fills its trail with the transformed place.
// VC7 lowers the loop assigning the same local vector to every entry to one
// explicit vector store followed by a forward, overlapping rep-movsd copy.
// Writing that copy as memcpy reverses the count and destination setup.
CThrownShot::CThrownShot(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, D3DVECTOR * position, D3DVECTOR * direction, int objectId)
	: CActBase(lpParent, ActID, Flags) {
	this->segmentEnd = *position;
	this->segmentStart = *position;
	this->movedPlace = *position;
	this->place = *position;
	this->direction = *direction;
	this->speed = 0.0f;
	g_missionGeometry->TurnTowards(this->angles, direction, 0x8000);
	memcpy(this->segmentAngles, this->angles, sizeof(this->angles));
	this->state = 0;
	this->contactFlags = 0;
	this->counter = 0;
	this->trailIndex = 0;
	this->wobble = 0;
	this->wobbleAngle = 0;
	this->wobbleRoll_MAYBE = (int)(g_fRng.get() * 65536.0f);
	this->objectId = objectId;
	this->fade = 1.0f;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->place.x);
	RotateY(this->angles[1] + 0x8000);
	RotateX(this->angles[0]);
	RotateZ(this->angles[2]);
	D3DVECTOR place;
	TransformVertex(&place.x, &g_thrownShotTip.x);
	PopMatrix();
	D3DVECTOR * trail = this->trail;
	for (int i = 0; i < 95; i++) {
		trail[i] = place;
	}
	EnemyFile * file = (EnemyFile *)FileGet(eFILETYPE_ENEMY, 7, 0, 0);
	this->bodyModel = file->models[2];
	this->headModel = file->models[4];
	this->segmentModel = file->models[5];
	this->endModel = file->models[6];
	memset(&this->query, 0, sizeof(this->query));
	this->query.mask = 0x3F;
	this->body.collider = g_collisionManager.createColliderSphere(&g_thrownShotSphere);
	this->body.results = NULL;
	this->body.mask1 = 2;
	this->body.mask2 = 1;
	this->handle = -1;
}

// Address: 0x000E7450
// Status: matching
// CThrownShot::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000E7470
// Status: matching
// Slot 0: runs the state, then queues the segment and the sphere, follows the
// sound and adds a point to the trail.
void CThrownShot::Exec0Default() {
	TICK_EVERY(this);
	(this->*g_thrownShotStates[this->state])();
	if (!(this->contactFlags & 1)) {
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->segmentEnd.x);
		RotateY(this->segmentAngles[1] + 0x8000);
		RotateX(this->segmentAngles[0]);
		RotateZ(this->segmentAngles[2]);
		this->QueueMoveQueries();
		if (g_frame) {
			if (IsSoundPlaying(this->handle)) {
				g_missionPlayer->MoveRequest(this->handle, &this->segmentEnd);
			} else {
				g_missionPlayer->RequestSound(0x2A, 3, &this->segmentEnd);
			}
			TransformVertex(&this->trail[this->trailIndex].x, &g_thrownShotTip.x);
			if ((UINT)++this->trailIndex >= 0x5F) {
				this->trailIndex = 0;
			}
		} else {
			// between frames the trail's newest point follows the shot; a point is added once a frame
			TransformVertex(&this->trail[this->trailIndex > 0 ? this->trailIndex - 1 : 0x5E].x, &g_thrownShotTip.x);
		}
		PopMatrix();
	}
}

// Address: 0x000E7540
// Status: matching
// Slot 1: moves while the sphere has touched nothing.
void CThrownShot::Exec1Default() {
	if (!(this->contactFlags & 1)) {
		this->StopAtContact();
	}
}

// Address: 0x000E7550
// Status: matching
// Slot 2: draws the model (kind 0), places the sort key (kind 7) and the
// trail (kind 8).
void CThrownShot::DrawListDefault(unsigned phase) {
	D3DVECTOR place;
	switch (phase) {
	case 8:
		this->headModel->alphaOverride = this->fade;
		this->segmentModel->alphaOverride = this->fade;
		this->endModel->alphaOverride = this->fade;
		this->DrawTrail();
		break;
	case 7:
		SetTranslateTransformedCoord(&this->segmentEnd.x);
		TransformVertex(&place.x, NULL);
		this->m_fZ = place.z;
		break;
	case 0:
		if (!(this->contactFlags & 1)) {
			SetTranslateTransformedCoord(&this->segmentEnd.x);
			RotateY(this->segmentAngles[1] + 0x8000);
			RotateX(this->segmentAngles[0]);
			RotateZ(this->segmentAngles[2]);
			this->bodyModel->Draw(0, 0);
		}
		break;
	}
}

// Address: 0x000E7620
// Status: matching
// State 2: speeds up toward the top speed, then MoveTowardPlayer.
void CThrownShot::State2() {
	if (this->speed < 1.6203704f) {
		this->speed += 0.027777778f * g_step;
		if (this->speed > 1.6203704f) {
			this->speed = 1.6203704f;
		}
	}
	this->MoveTowardPlayer();
}

// Address: 0x000E6C30
// Status: matching
CThrownShot::~CThrownShot() {
	StopSound(this->handle);
	if (this->body.collider != NULL) {
		g_collisionManager.freeCollider(this->body.collider);
	}
}

// Address: 0x000E6CA0
// Status: matching
// State 0: starts to move.
void CThrownShot::State0() {
	if (!g_frame) return;
	this->counter = 0;
	this->state = 1;
}

// Address: 0x000E6CC0
// Status: matching
// State 1: speeds up to the top speed and moves along the direction.
void CThrownShot::State1() {
	if (this->speed < 1.6203704f) {
		this->speed += 0.027777778f * g_step;
		if (this->speed > 1.6203704f) {
			this->speed = 1.6203704f;
		}
	}
	vAddProd(&this->movedPlace, &this->direction, this->speed * g_step);
	this->segmentEnd.x = this->movedPlace.x;
	this->segmentEnd.y = this->movedPlace.y;
	this->segmentEnd.z = this->movedPlace.z;
	if (g_frame && ++this->counter > 0x3C) {
		this->counter = 0;
		this->state = 2;
	}
}

// Address: 0x000E6D50
// Status: matching
// State 3: bursts (a kind 1 effect, the sound 0x2A).
void CThrownShot::State3() {
	MakeMissionObject(NULL, &this->place, 1);
	this->state = 4;
	g_missionPlayer->RequestSound(0x2A, 4, &this->segmentEnd);
	this->counter = 0;
}

// Slot 12: a body that the linker folded into 0x000B3DE0
inline void CThrownShot::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000E6D90
// Status: matching
// State 4: fades and deletes the object after a second.
void CThrownShot::State4() {
	this->fade -= 0.016949153f * g_step;
	if (this->fade < 0.0f) {
		this->fade = 0.0f;
	}
	if (!g_frame) return;
	this->counter++;
	if (this->counter > 0x3C) {
		this->state = 5;
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
}

// Address: 0x000E6DF0
// Status: matching
// Queues the segment of the move and the sphere.
void CThrownShot::QueueMoveQueries() {
	D3DVECTOR segment[2];
	segment[0] = this->segmentStart;
	segment[1] = this->segmentEnd;
	g_collisionManager.PointsBounds(&this->query.bounds, segment, 2);
	g_collisionManager.addQuery(&this->query, this->objectId);
	g_collisionManager.setupSphereCollider(this->body.collider, &g_thrownShotSphere);
	g_collisionManager.addColliderSphereQuery(&this->body);
}

// Address: 0x000E6E80
// Status: matching
// Stops the object at the first contact of the segment of its move.
void CThrownShot::StopAtContact() {
	SegmentHits probe;
	void * hit;
	if (this->body.results == NULL) {
		if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt > 0) {
			if (g_collisionManager.TraceSegment(&this->query.results, &this->segmentStart, &this->segmentEnd, &probe, 0xFFFF, -1)) {
				if (g_collisionManager.NearestContact(&probe, &hit) == 0) {
					this->movedPlace = ((SegmentStageHit *)hit)->point;
				} else {
					this->movedPlace = ((SegmentObjectHit *)hit)->tri.point;
				}
				DWORD flags = this->contactFlags | 1;
				this->state = 3;
				this->contactFlags = flags;
			}
		}
	} else {
		DWORD flags = this->contactFlags | 1;
		this->state = 3;
		this->contactFlags = flags;
	}
	this->place = this->movedPlace;
	this->segmentStart = this->segmentEnd;
}

// Address: 0x000E6F70
// Status: matching
// Draws the trail: a model (+0x538) at the newest point, then the 19 meshes
// of the model +0x53C placed one after the other along the trail (each
// turned from the axis g_trailAxis to the direction of its segment), five
// times, and the end (+0x540). The test of the length of the segment can
// never fail (the length is not negative).
void CThrownShot::DrawTrail() {
	int newest = this->trailIndex - 1;
	if (newest < 0) {
		newest = 0x5E;
	}
	int older = newest - 1;
	if (older < 0) {
		older = 0x5E;
	}
	Progress * model = this->segmentModel;
	UINT drawn = 0;
	MGLROTATE rotation;
	D3DVECTOR direction;
	rotation.angle = 0;
	rotation.axis[0] = 0.0f;
	rotation.axis[1] = 1.0f;
	rotation.axis[2] = 0.0f;
	vDiff(&direction, &this->trail[older], &this->trail[newest]);
	vNormalized(&direction, &direction);
	float cosine = vDot(&direction, &g_trailAxis);
	if (FAbs(cosine) < 0.999f) {
		vVecProd((D3DVECTOR *)rotation.axis, &g_trailAxis, &direction);
		vNormalized((D3DVECTOR *)rotation.axis, (D3DVECTOR *)rotation.axis);
		rotation.angle = ASin(cosine);
	} else if (cosine < 0.0f) {
		rotation.angle = 0x8000;
	}
	PushMatrix();
	SetTranslateTransformedCoord(&this->trail[newest].x);
	Rotate(&rotation);
	StoreMatrix(model->matrices[19].m);
	this->headModel->Draw(0, 0);
	PopMatrix();
	do {
		PushMatrix();
		model->LoadMeshMatrix(0x13);
		StoreMatrix(model->matrices[0].m);
		PopMatrix();
		for (UINT mesh = 1; mesh < 20; mesh++) {
			BOOL turn = TRUE;
			if (drawn < 0x5E) {
				vDiff(&direction, &this->trail[older], &this->trail[newest]);
				turn = vNormalizedEx(&direction, &direction) >= 0.0f;
			}
			if (turn) {
				cosine = vDot(&direction, &g_trailAxis);
				if (FAbs(cosine) < 0.999f) {
					vVecProd((D3DVECTOR *)rotation.axis, &g_trailAxis, &direction);
					vNormalized((D3DVECTOR *)rotation.axis, (D3DVECTOR *)rotation.axis);
					rotation.angle = ASin(cosine);
				} else if (cosine < 0.0f) {
					rotation.axis[0] = rotation.axis[2] = 0.0f;
					rotation.axis[1] = 1.0f;
					rotation.angle = 0x8000;
				} else {
					rotation.axis[0] = rotation.axis[2] = 0.0f;
					rotation.axis[1] = 1.0f;
					rotation.angle = 0;
				}
			}
			PushMatrix();
			SetTranslateTransformedCoord(&this->trail[newest].x);
			Rotate(&rotation);
			TranslateTransformed(model->meshes[mesh].nodeMatrix.m);
			StoreMatrix(model->matrices[mesh].m);
			PopMatrix();
			drawn++;
			if (--newest < 0) {
				newest = 0x5E;
			}
			if (--older < 0) {
				older = 0x5E;
			}
		}
		model->SetShaderConstants();
		model->DrawAt(model);
	} while (drawn < 0x5F);
	PushMatrix();
	model->LoadMeshMatrix(0x13);
	this->endModel->Draw(0, 0);
	PopMatrix();
}

// Address: 0x000E7260
// Status: matching
// State 2: turns toward the player, moves along the direction and wobbles
// (a sine of +0x524 times 20, along the direction turned by +0x528).
void CThrownShot::MoveTowardPlayer() {
	D3DVECTOR toPlayer;
	D3DVECTOR vector;
	vDiff(&toPlayer, &g_missionPlayer->playerPosition, &this->place);
	g_missionGeometry->TurnTowards(this->angles, &toPlayer, TickWhole(TickRest(this, 0), 0x111));
	g_missionGeometry->DirectionFromAngles(this->angles, &this->direction.x);
	vAddProd(&this->movedPlace, &this->direction, this->speed * g_step);
	vector.x = 0.0f;
	vector.y = 1.0f;
	vector.z = 0.0f;
	PushIdentityMatrix();
	RotateY(this->angles[1] + 0x8000);
	RotateX(this->angles[0]);
	RotateZ(this->wobbleRoll_MAYBE);
	TransformNormal(&vector.x, &vector.x);
	PopMatrix();
	vProd(&vector, &vector, this->wobble);
	vSum(&this->segmentEnd, &this->movedPlace, &vector);
	this->wobbleAngle += TickWhole(TickRest(this, 1), 0x36);
	// the half wave's end takes a random number: on a frame
	if (this->wobbleAngle >= 0x8000 && g_frame) {
		this->wobbleAngle = 0;
		this->wobbleRoll_MAYBE += 0x6000 - (int)(g_fRng.get() * -16384.0f);
		this->wobbleRoll_MAYBE &= 0xFFFF;
	}
	this->wobble = Sin(this->wobbleAngle) * 20.0f;
	vDiff(&vector, &this->segmentEnd, &this->segmentStart);
	g_missionGeometry->TurnTowards(this->segmentAngles, &vector, 0x8000);
}

inline void CThrownShot::Nop0Arg() {
}

// Address: 0x000E73D0
// Status: matching
// Makes the object for the mission object (parent: the action 9).
void __cdecl SpawnThrownShot(D3DVECTOR * position, D3DVECTOR * normal, int id) {
	CActBase * parent = g_lpActMan->GetAction(eACTID_MISSION);
	new CThrownShot(parent, (eACTID)-1, (eACTFLAG)0x104, position, normal, id);
}

// Slot 15: a body that the linker folded into 0x000B3DE0
inline void CThrownShot::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}
