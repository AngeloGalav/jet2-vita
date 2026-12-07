/* JSRF Decompilation: JSRF/Actor/CTrackCar.cpp
Object 0x000ACFB0-0x000ADE88: CTrackCar (vtable
0x001CD6E8, a car that follows a track of its owner): destructor, draw list,
helpers, constructor, scalar deleting destructor, Exec0Default, the contact
test and Exec1Default.

Order. The class is written constructor, destructor, Exec0Default, the contact
test, Exec1Default, the draw list, then the helpers. The constructor and the
three functions behind the destructor each call something defined further
down, so they wait and come out last in that order, the scalar deleting
destructor behind the constructor.

The object stores vtable 0x001CD6E8 in the destructor at 0x000ACFB0 and the
constructor at 0x000AD4B0, which share the unwind entry 0x001881B8, after the
pair 0x00188178 and 0x00188198 of CSparks.
*/

#include <string.h>
#include "TrackCarMethods.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Core/TickRate.hpp"
#include "../Files/Files.hpp"
#include "../../MUSASHI/MMath.hpp"

extern BOOL g_alphaBlendEnabled;

// Address: 0x000AD4B0
// Status: matching
// The entry is cleared by a memset: two fewer zero uses keep the -1 out of a register for the whole function.
CTrackCar::CTrackCar(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, CarSpec * spec, float startDistance)
	: CActBase(lpParent, ActID, Flags) {
	if (spec == NULL) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	} else {
		this->spec = *spec;
		if (((CCarGroup *)lpParent)->group.flags & 0x80000000) {
			this->spec.flags |= 0x80000000;
		} else {
			this->spec.flags &= 0x7FFFFFFF;
		}
		memset(&this->flags, 0, 0x30);
		this->flags = 0x4000000;
		this->segmentIndex_MAYBE = 0;
		this->distance = startDistance;
		this->lane = 0;
		this->length = 0.0f;
		this->lookAhead = 0.0f;
		this->model = NULL;
		this->tiltedModel_MAYBE = NULL;
		this->regionValue_MAYBE = 0;
		this->collider.parts = NULL;
		this->regionHandle = -1;
		this->effectHandle_MAYBE = -1;
		this->soundHandle = -1;
		this->state = 0;
		this->reserved_MAYBE = 0;
		this->ResetCar();
		this->fileIndex = this->spec.id >> 10;
		this->model = (Progress *)FileGet(eFILETYPE_CAROBJ, this->fileIndex, 2, this->spec.id);
		if (this->model != NULL) {
			this->model->drawMode = 5;
			ProgressMesh * front = FindNthMesh(this->model->meshes, 1);
			ProgressMesh * rear = FindNthMesh(this->model->meshes, 3);
			this->length = FAbs(rear->nodeMatrix.m[2] - front->nodeMatrix.m[2]);
		}
		if (this->model == NULL) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		} else {
			if (this->spec.flags & 0x20000000) {
				this->tiltedModel_MAYBE = (Progress *)FileGet(eFILETYPE_CAROBJ, this->fileIndex, 3, this->spec.id);
			}
			ObjectCollisionEntry * entry = &this->collisionEntry;
			memset(entry, 0, sizeof(*entry));
			this->collisionFile = (CollisionTreeNode *)FileGet(eFILETYPE_CAROBJ, this->fileIndex, 5, this->spec.id);
			if (this->collisionFile != NULL) {
				this->collisionObject = g_collisionManager.MakeObject(this->collisionFile, -1);
				entry->collision = this->collisionObject;
			}
			memset(&this->sphereQuery, 0, sizeof(this->sphereQuery));
			memset(&this->collider, 0, sizeof(this->collider));
			this->collider.parts = (ColliderSpherePart *)operator new(sizeof(ColliderSpherePart));
			memset(this->collider.parts, 0, sizeof(ColliderSpherePart));
			this->collider.parts->type = 3;
			this->collider.parts->subtype = 0;
			this->collider.parts->sphere.w = this->length * 2.5f;
			this->collider.partCnt = 1;
			memset(&this->boxQuery, 0, sizeof(this->boxQuery));
			memset(&this->box, 0, sizeof(this->box));
			this->boxTemplate = (ColliderBoxPart *)FileGet(eFILETYPE_CAROBJ, this->fileIndex, 8, this->spec.id);
			if (this->boxTemplate != NULL) {
				this->box.parts = (ColliderBoxPart *)operator new(sizeof(ColliderBoxPart));
				memset(this->box.parts, 0, sizeof(ColliderBoxPart));
				this->box.parts->type = 4;
				this->box.parts->subtype = 0;
				this->box.partCnt = 1;
			} else {
				this->box.parts = NULL;
			}
			((CCarGroup *)lpParent)->MoveAlongTrack(this);
		}
	}
}

// Address: 0x000ACFB0
// Status: matching
CTrackCar::~CTrackCar() {
	if (this->box.parts != NULL) {
		delete this->box.parts;
	}
	if (this->collider.parts != NULL) {
		delete this->collider.parts;
	}
	if (this->collisionFile != NULL) {
		g_collisionManager.RemoveNode(this->collisionObject);
	}
}

// Address: 0x000AD7C0
// Status: matching
// Keeps the last position, runs the state (0 sets the queries up, 1 follows
// the owner's track, 2, 3 and 5 hand over to the owner's helpers, 4 retries
// the effect every 600 frames, 6 asks the owner to remove it), then queues the
// sphere and, while moving, the box collider.
void CTrackCar::Exec0Default() {
	TICK_EVERY(this);
	if (this->model == NULL) {
		return;
	}
	for (int i = 0; i < 3; i++) {
		(&this->previous.x)[i] = (&this->position.x)[i];
		this->prevAngles[i] = this->angles[i];
		this->prevPartAngles[0][i] = this->partAngles[0][i];
		this->prevPartAngles[1][i] = this->partAngles[1][i];
	}
	CCarGroup * owner = (CCarGroup *)this->getParentAction();
	switch (this->state) {
	case 0:
		this->ResetCar();
		this->state = 1;
		if (this->collider.parts != NULL) {
			this->sphereQuery.mask2 = 3;
			this->sphereQuery.mask1 = 0x800;
			this->sphereQuery.collider = &this->collider;
		}
		if (this->boxTemplate != NULL) {
			this->boxQuery.mask2 = 3;
			this->boxQuery.mask1 = 0x10;
			this->boxQuery.collider = &this->box;
		}
		// fall through
	case 1:
		owner->MoveAlongTrack(this);
		if (this->flags & 0x4000000) {
			for (int i = 0; i < 3; i++) {
				(&this->previous.x)[i] = (&this->position.x)[i];
			}
			this->flags &= ~0x4000000;
		}
		this->distance += this->spec.speed * g_step;
		if (this->distance >= (float)owner->tracks[this->lane]->length - this->lookAhead) {
			this->distance = 0.0f;
			this->segmentIndex_MAYBE = 0;
			this->lookAhead = 0.0f;
			this->lane = 0;
			if (this->spec.flags & 0x40000000) {
				this->state = 6;
				break;
			}
		}
		this->TurnByDistanceMoved();
		break;
	case 2:
		this->MoveAlongTrack(owner);
		if (!(this->flags & 0x80000000)) {
			this->state = 1;
			this->lane = this->lane == 0;
		}
		break;
	case 3:
		this->TurnBack(owner);
		if (!(this->flags & 0x40000000)) {
			this->flags |= 0x10000000;
			this->state = 4;
			this->parkedFrames = 0;
		}
		break;
	case 4:
		if (g_frame && ++this->parkedFrames > 600) {
			if (this->spec.soundCue != -1) {
				this->soundHandle = PlayObjectSound(this->fileIndex, 1, this->spec.soundCue, &this->position, this->soundHandle);
			}
			this->parkedFrames = 0;
		}
		break;
	case 5:
		this->Accelerate(owner);
		if (!(this->flags & 0x8000000)) {
			this->state = 1;
		}
		break;
	case 6:
		owner->DeleteCarByActID(this->m_ActID);
		break;
	}
	this->velocity.x = this->position.x - this->previous.x;
	this->velocity.y = this->position.y - this->previous.y;
	this->velocity.z = this->position.z - this->previous.z;
	if (g_step != 1.0f) {
		// the speed is a frame's move (what it hits reads it so, and the tests on it are a frame's): a tick's, by its part
		this->velocity.x /= g_step;
		this->velocity.y /= g_step;
		this->velocity.z /= g_step;
	}
	this->regionHandle = g_stageRegions.FindRegion(&this->position, this->regionHandle);
	g_collisionManager.SphereColliderBounds(&this->collider);
	this->collider.parts->sphere.x = this->position.x;
	this->collider.parts->sphere.y = this->position.y;
	this->collider.parts->sphere.z = this->position.z;
	this->collider.parts->offset = this->velocity;
	g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
	PushMatrix();
	IdentityMatrix();
	SetTranslateTransformedCoord(&this->previous.x);
	RotateCoord(this->prevAngles, 0);
	g_collisionManager.PoseObject(this->collisionObject);
	if (this->boxTemplate != NULL && vNormSquared(&this->velocity) >= 2.0f) {
		for (int i = 0; i < 8; i++) {
			TransformVertex(&this->box.parts->corners[i].x, &this->boxTemplate->corners[i].x);
		}
		this->box.parts->centre = this->velocity;
		g_collisionManager.BoxColliderBounds(&this->box);
		g_collisionManager.addColliderBoxQuery(&this->boxQuery);
	}
	PopMatrix();
	g_collisionManager.registerObjectCollisions(&this->collisionEntry);
}

// Address: 0x000ADBE0
// Status: matching
// Looks for a stage contact in front of the object, between two directions
// 20 degrees either side of its heading (0x1C71 = 40 degrees apart). Returns
// 1 when one is on the side LaneSide expects, 2 when one is on the other
// side (or the car is not on a track, bit 31 of spec.flags), else 0.
// side is read uninitialized when that bit is set (it is only compared on the
// other path), as in the original.
UINT CTrackCar::ContactSide(ColliderResult ** results) {
	D3DVECTOR back;
	D3DVECTOR left;
	D3DVECTOR right;
	UINT found = 0;
	back.x = 0.0f;
	back.y = 0.0f;
	back.z = -1.0f;
	int side;
	if (!(this->spec.flags & 0x80000000)) {
		side = this->LaneSide();
	}
	PushMatrix();
	IdentityMatrix();
	RotateY(this->angles[1] - 0xE38);
	TransformVertex(&left.x, &back.x);
	RotateY(0x1C71);
	TransformVertex(&right.x, &back.x);
	PopMatrix();
	for (ColliderResult * result = *results; result != NULL; result = result->next) {
		if (result->otherType == 0 || result->otherType == 1) {
			float cross[2];
			cross[0] = left.z * result->normal.x - left.x * result->normal.z;
			cross[1] = right.x * result->normal.z - right.z * result->normal.x;
			if (cross[0] > 0.0f && cross[1] > 0.0f) {
				if (this->spec.flags & 0x80000000) {
					return 2;
				}
				if (this->velocity.z * result->normal.x - this->velocity.x * result->normal.z < 0.0f) {
					if (side != 1) {
						return 2;
					}
				} else if (side == 1) {
					return 2;
				}
				found = 1;
			}
		}
	}
	return found;
}

// Address: 0x000ADD20
// Status: matching
// Reacts to the contacts of the sphere: in state 1 a contact (or the owner's
// IsBlockedByCar returning 1) starts the effect and state 3; in state 4 the
// object goes to state 5 once nothing touches it; in state 5 a new contact
// sends it back to state 3.
void CTrackCar::Exec1Default() {
	CCarGroup * owner = (CCarGroup *)this->getParentAction();
	switch (this->state) {
	case 5:
		if (this->ContactSide(&this->sphereQuery.results) > 0 || owner->IsBlockedByCar(this) == 1) {
			this->flags = (this->flags & ~0x8000000) | 0x40000000;
			this->deceleration = vNorm(&this->velocity) * 0.02f;
			this->state = 3;
		}
		break;
	case 4:
		if (this->ContactSide(&this->sphereQuery.results) == 0 && owner->IsBlockedByCar(this) != 1) {
			this->flags = (this->flags & ~0x10000000) | 0x8000000;
			this->speed = 0.0f;
			this->state = 5;
		}
		break;
	case 1: {
		UINT contact = this->ContactSide(&this->sphereQuery.results);
		int touched = owner->IsBlockedByCar(this);
		if (touched == 1 || contact > 0) {
			if (touched == 0 && this->spec.soundCue != -1) {
				this->soundHandle = PlayObjectSound(this->fileIndex, 1, this->spec.soundCue, &this->position, this->soundHandle);
			}
			this->flags |= 0x40000000;
			this->speed = this->spec.speed;
			this->deceleration = vNorm(&this->velocity) * 0.02f;
			this->state = 3;
		}
		break;
	}
	}
}

// Address: 0x000AD040
// Status: matching
// Draws the car and its second model (tiltedModel_MAYBE). Phases 0, 3 and 8 pose the
// model's parts (the wheels turn with the heading offsets) and draw it with
// alpha blending; phases 0, 2, 3, 7 and 8 then store the car's matrix and
// depth for the next frame.
void CTrackCar::DrawListDefault(unsigned phase) {
	BOOL blend = g_alphaBlendEnabled;
	float local[16];
	if (this->regionHandle != -1 && g_stageRegions.IsRegionMarked(this->regionHandle) != 0) {
		switch (phase) {
		case 0:
		case 3:
		case 8:
			if (this->model != NULL) {
				if (g_alphaBlendEnabled != TRUE) {
					g_alphaBlendEnabled = TRUE;
					g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
				}
				PushMatrix();
				LoadMatrix(this->matrix);
				StoreMatrix(this->model->matrices[0].m);
				ProgressMesh * node = FindNthMesh(this->model->meshes, 2);
				PushMatrix();
				SetTranslateTransformedCoord(node->nodeMatrix.m);
				RotateCoord(this->prevPartAngles[0], 0);
				TranslateTransformed(node->nodeMatrix.m);
				StoreMatrix(this->model->matrices[2].m);
				PopMatrix();
				node = FindNthMesh(this->model->meshes, 1);
				PushMatrix();
				SetTranslateTransformedCoord(node->nodeMatrix.m);
				RotateCoord(this->prevPartAngles[0], 0);
				TranslateTransformed(node->nodeMatrix.m);
				StoreMatrix(this->model->matrices[1].m);
				PopMatrix();
				node = FindNthMesh(this->model->meshes, 3);
				PushMatrix();
				SetTranslateTransformedCoord(node->nodeMatrix.m);
				RotateX(this->prevPartAngles[0][0]);
				TranslateTransformed(node->nodeMatrix.m);
				StoreMatrix(this->model->matrices[3].m);
				PopMatrix();
				PushMatrix();
				RotateCoord(this->prevPartAngles[1], 0);
				StoreMatrix(local);
				StoreMatrix(this->model->matrices[4].m);
				PopMatrix();
				this->model->SetShaderConstants();
				this->model->DrawAt(this->model);
				if (this->tiltedModel_MAYBE != NULL) {
					PushMatrix();
					LoadMatrix(local);
					this->tiltedModel_MAYBE->Draw(0, 0);
					PopMatrix();
				}
				PopMatrix();
				if (g_alphaBlendEnabled != blend) {
					g_alphaBlendEnabled = blend;
					g_pMGameGLInterface->setAlphaBlendEnabled(blend);
				}
			}
			// fall through
		case 2:
		case 7:
			PushMatrix();
			SetTranslateTransformedCoord(&this->previous.x);
			RotateCoord(this->prevAngles, 0);
			ScaleCoord(this->scale);
			StoreMatrix(this->matrix);
			this->visibility = TestModelVisible(this->model, &this->depth);
			PopMatrix();
			this->m_fZ = this->depth;
			break;
		}
	}
}

// Address: 0x000AD2D0
// Status: matching
// Resets the car's position, heading and scale and its speed vectors.
void CTrackCar::ResetCar() {
	for (int i = 0; i < 3; i++) {
		((float *)&this->position)[i] = 0.0f;
		this->angles[i] = 0;
		this->scale[i] = 1.0f;
		this->partAngles[0][i] = 0;
		this->partAngles[1][i] = 0;
	}
	this->partOffsets_MAYBE[0].x = 0.0f;
	this->partOffsets_MAYBE[0].y = 0.0f;
	this->partOffsets_MAYBE[0].z = 0.0f;
	this->partOffsets_MAYBE[1].x = 0.0f;
	this->partOffsets_MAYBE[1].y = 0.0f;
	this->partOffsets_MAYBE[1].z = 0.0f;
	this->velocity.x = 0.0f;
	this->velocity.y = 0.0f;
	this->velocity.z = 0.0f;
	this->visibility = 0;
}

// Address: 0x000AD340
// Status: matching
// Turns the first heading offset by the distance moved since the last frame.
void CTrackCar::TurnByDistanceMoved() {
	D3DVECTOR delta;
	delta.x = this->position.x - this->previous.x;
	delta.y = this->position.y - this->previous.y;
	delta.z = this->position.z - this->previous.z;
	float scaled = vNorm(&delta) * 10.0f;
	if (g_step == 1.0f) {
		this->partAngles[0][0] += (int)(scaled * -182.04445f);
	} else {
		// a tick's turn with the part of a unit the last tick left
		float * rest = TickRest(this, 0);
		float turn = scaled * -182.04445f + *rest;
		int whole = (int)turn;
		*rest = turn - (float)whole;
		this->partAngles[0][0] += whole;
	}
}

// Address: 0x000AD3A0
// Status: matching
// Which side of the line between two lane points the car's next point is on:
// 0 when on it, 1 or 2 for the two sides. offset holds the XZ offsets of p[0]
// and p[1] from p[2]. Keeping the offsets in one array, with p[1] computed
// first, retains all four differences on the x87 stack before the cross
// product. Four scalar locals instead let VC7 multiply each pair early.
int CTrackCar::LaneSide() {
	CCarGroup * owner = (CCarGroup *)this->getParentAction();
	D3DVECTOR p[3];
	if (this->lane == 0) {
		owner->PointOnTrackAt_MAYBE(1, this->distance + this->lookAhead, &p[0]);
		owner->PointOnTrackAt_MAYBE(0, this->distance + this->lookAhead, &p[1]);
		owner->PointOnTrackAt_MAYBE(0, this->distance, &p[2]);
	} else {
		owner->PointOnTrackAt_MAYBE(0, this->distance + this->lookAhead, &p[0]);
		owner->PointOnTrackAt_MAYBE(1, this->distance + this->lookAhead, &p[1]);
		owner->PointOnTrackAt_MAYBE(1, this->distance, &p[2]);
	}
	float offset[2][2];
	offset[1][0] = p[1].x - p[2].x;
	offset[1][1] = p[1].z - p[2].z;
	offset[0][0] = p[0].x - p[2].x;
	offset[0][1] = p[0].z - p[2].z;
	float side = offset[1][1] * offset[0][0] - offset[0][1] * offset[1][0];
	if (side == 0.0f) {
		return 0;
	}
	if (side > 0.0f) {
		return 1;
	}
	return 2;
}

// Address: 0x000AD7A0
// Status: matching
// CTrackCar::`scalar_deleting_destructor', generated with the vtable by the
// constructor.

// Slots 4 to 6, 12 and 15 of CTrackCar: folded with the identical bodies of
// CFallingStageObjects (see FallingStageObjectsExec.cpp).
inline void CTrackCar::Exec0Event() {
	this->Exec0Default();
}

inline void CTrackCar::Exec1Event() {
	this->Exec1Default();
}

inline void CTrackCar::DrawListEvent(unsigned phase) {
	CStageObjectManager * action = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (action == NULL || action->ready_MAYBE != 0) {
		this->DrawListDefault(phase);
	}
}

inline void CTrackCar::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CTrackCar::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}
