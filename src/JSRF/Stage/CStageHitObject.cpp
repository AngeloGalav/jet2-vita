/* JSRF Decompilation: JSRF/Stage/CStageHitObject.cpp
Object 0x000B8230-0x000B99CC: the action CStageHitObject (vtable 0x001CD998).
*/

#include "CStageHitObject.hpp"
#include "CStageChildObject.hpp" // CStageChildObject, the action made for each child (SetParent)
#include "CStageRegions.hpp"
#include "../Files/Files.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"

// The flags the draw list sets (drawn, visible) are read as "drawn in the last 60 Hz frame": the draws of a frame set
// bit 0, the frame's last Exec1 moves it to bit 1, where the ticks after the frame's first read it. A tick that is
// not drawn therefore takes nothing away, and at 60 Hz a flag is what it was.
// (In a race session, host/online.cpp, everything is as if drawn: what a racer meets is not for one machine's camera
// to say, when every machine has to have the same race.)
extern "C" int HostRaceBegun(void);
static inline BOOL Seen(int flag) {
	return HostRaceBegun() || (flag & (g_frame ? 1 : 2)) != 0;
}

static inline void SeenFrameEnd(int * flag) {
	if (g_frame) *flag = (*flag & 1) ? 2 : 0;
}

// Address: 0x000B8230
// Status: matching
// Copies the placement and the record it selects, and makes the models,
// motions and the collider (a sphere, or a box when the record has one). It
// then makes the actions the record lists as children. Without a placement
// the action deletes itself; without a model it goes to state 7.
CStageHitObject::CStageHitObject(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, StageObjectPlacement * placement)
	: CActBase(lpParent, ActID, Flags) {
	if (placement == NULL) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	} else {
		this->placement = *placement;
		UINT file = placement->id >> 10;
		if (file < 5) {
			this->fileIndex = file + 1;
		} else {
			this->fileIndex = 0;
		}
		UINT entry = placement->id - (file << 10);
		StageHitRecord * table = (StageHitRecord *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 5, 6);
		this->data = table[entry];
		this->inView = 1;
		this->drawn = 0;
		this->visible = 1;
		this->model = NULL;
		this->model2 = NULL;
		this->shown = NULL;
		this->extraFlags_MAYBE = 0;
		this->collider.parts = NULL;
		this->box.parts = NULL;
		this->handle_MAYBE = -1;
		this->motions[0] = NULL;
		this->motions[1] = NULL;
		this->blend = NULL;
		this->region = -1;
		this->regionValue = 0.0f;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->placement.position.x);
		RotateCoord(this->placement.angles, 0);
		SetTranslateTransformedCoord(&this->data.offset.x);
		D3DVECTOR4 here;
		GetTranslate(&here.x);
		GetRotationCoord(this->baseAngles, 0);
		PopMatrix();
		this->position.x = here.x;
		this->position.y = here.y;
		this->position.z = here.z;
		this->scale[0] = this->placement.scale[0];
		this->scale[1] = this->placement.scale[1];
		this->angles[0] = 0;
		this->angles[1] = 0;
		this->angles[2] = 0;
		this->scale[2] = this->placement.scale[2];
		this->velocity.x = 0.0f;
		this->velocity.y = 0.0f;
		this->velocity.z = 0.0f;
		this->lift = 0.0f;
		this->state = 0;
		this->counter_MAYBE = 0;
		this->flags = 0;
		this->alpha = 0xFF;
		this->radius = 0.0f;
		this->childCount = 0;
		this->soundHandle = -1;
		this->model = (Progress *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 2, this->data.modelKey);
		if (this->data.model2Key != -1) {
			this->model2 = (Progress *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 2, this->data.model2Key);
		} else {
			this->flags |= 0x40000000;
		}
		this->shown = this->model;
		if (this->model != NULL) {
			this->radius = this->model->meshes->sphere.w;
		} else {
			this->state = 7;
		}
		this->frame = 0.0f;
		if (this->data.motionKey != -1) {
			this->motions[0] = (Motion *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 3, this->data.motionKey);
		}
		this->motion = this->motions[0];
		if (this->data.motion2Key != -1) {
			this->motions[1] = (Motion *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 3, this->data.motion2Key);
		}
		if (this->data.motionKey != -1 && this->data.motion2Key != -1) {
			// The second argument is a member of the model that is not declared
			this->blend = NewAnimation(this->motions[0], this->shown->matrixCount);
		}
		this->collider.parts = (ColliderSpherePart *)operator new(sizeof(ColliderSpherePart));
		this->collider.parts->type = 3;
		this->collider.parts->subtype = 0;
		this->collider.parts->sphere.w = this->radius;
		this->collider.partCnt = 1;
		if (this->data.boxKey != -1) {
			this->boxTemplate = (ColliderBoxPart *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 7, this->data.boxKey);
			this->box.parts = (ColliderBoxPart *)operator new(sizeof(ColliderBoxPart));
			this->box.parts->type = 3;
			this->box.parts->subtype = 0;
			this->box.partCnt = 1;
		}
		for (int i = 0; i < 16; i++) {
			this->childActions[i] = (eACTID)0;
		}
		CStageObjectManager * act = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
		if (act != NULL) {
			StageObjectSpawn spawn;
			spawn.placement = *placement;
			spawn.kind = 0x17;
			for (int k = 0; k < 16; k++) {
				if (this->data.children[k] != -1) {
					spawn.placement.id = this->data.children[k];
					this->childActions[k] = act->SpawnFromRecord(&spawn, 0, -1, -1);
					CStageChildObject * child = (CStageChildObject *)g_lpActMan->GetAction(this->childActions[k]);
					child->SetParent(this->m_ActID);
					this->childCount++;
				}
			}
		}
	}
}

// Address: 0x000B9940
// Status: matching
// CStageHitObject::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000B9960
// Status: matching
void CStageHitObject::Exec0Default() {
	TICK_EVERY(this);
	if (!(this->data.flags & 0x80000000)) {
		this->UpdateSliding();
	} else {
		this->UpdateSimple();
	}
}

// Address: 0x000B9980
// Status: matching
void CStageHitObject::Exec1Default() {
	if ((this->data.flags & 0x400000) && this->state == 3 && !Seen(this->inView)) {
		this->state = 7;
	}
	if (!(this->data.flags & 0x80000000)) {
		this->ResolveContact();
	} else {
		this->ReboundFromContact();
	}
	SeenFrameEnd(&this->drawn);
	SeenFrameEnd(&this->inView);
	SeenFrameEnd(&this->visible);
}

// Slots 4 to 6 and 12 to 15: bodies that the linker folded into other objects.
inline void CStageHitObject::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CStageHitObject::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CStageHitObject::Exec0Event() {
	this->Exec0Default();
}

inline void CStageHitObject::Exec1Event() {
	this->Exec1Default();
}

inline void CStageHitObject::DrawListEvent(unsigned phase) {
	CStageObjectManager * action = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (action == NULL || action->ready_MAYBE != 0) {
		this->DrawListDefault(phase);
	}
}

// Address: 0x000B8610
// Status: matching
// Deletes the actions it made, then frees the colliders and the blend motion.
CStageHitObject::~CStageHitObject() {
	for (int k = 0; k < 16; k++) {
		if (this->childActions[k] != 0) {
			CActBase * child = g_lpActMan->GetAction(this->childActions[k]);
			if (child != NULL) {
				child->SetDelete(child);
				child->SetDeleteChild(child->m_lpChild);
			}
		}
	}
	if (this->collider.parts != NULL) {
		delete this->collider.parts;
	}
	if (this->box.parts != NULL) {
		delete this->box.parts;
	}
	if (this->blend != NULL) {
		operator_delete_wrapper(this->blend);
	}
}

// Address: 0x000B86E0
// Status: matching
// Pass 2 places the object and records its depth (the nearest corner of its
// box, or its origin) and whether it is visible; pass 3 draws the model with
// the matrix stored then, alpha blended while it fades.
void CStageHitObject::DrawListDefault(unsigned phase) {
	BOOL blend = g_alphaBlendEnabled;
	if (this->region == -1 || !g_stageRegions.IsRegionMarked(this->region)) {
		return;
	}
	this->drawn |= 1;
	if (this->state == 7) {
		return;
	}
	switch (phase) {
	case 3:
		if (!(this->data.flags & 0x20000000) && (this->visibility == 2 || this->visibility == 3)) {
			break;
		}
		if (this->shown == NULL) {
			break;
		}
		if (this->flags & 0x10000000) {
			break;
		}
		if (!(this->data.flags & 0x20000000) && (this->visibility == 1 || this->alpha < 0xFF)) {
			if (g_alphaBlendEnabled != TRUE) {
				g_alphaBlendEnabled = TRUE;
				g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
			}
			if (this->alpha < 0xFF) {
				this->shown->alphaOverride = (float)this->alpha * 0.003921569f;
			} else {
				this->shown->alphaOverride = DepthFade(this->depth);
			}
		}
		if (this->alpha >= 0xFF) {
			if (this->data.flags & 0x40000000) {
				if (g_alphaBlendEnabled != TRUE) {
					g_alphaBlendEnabled = TRUE;
					g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
				}
			} else if (g_alphaBlendEnabled != FALSE) {
				g_alphaBlendEnabled = FALSE;
				g_pMGameGLInterface->setAlphaBlendEnabled(FALSE);
			}
		}
		PushMatrix();
		LoadMatrix(this->matrix);
		if (this->data.flags & 0x10000000) {
			g_pMGameGLInterface->SetCullMode(0);
		}
		this->shown->stage1AlphaOffset = this->regionValue;
		this->shown->Draw(this->motion, this->frame);
		if (this->data.flags & 0x10000000) {
			g_pMGameGLInterface->SetCullMode(1);
		}
		PopMatrix();
		if (!(this->data.flags & 0x20000000) && (this->visibility == 1 || this->alpha < 0xFF)) {
			this->shown->alphaOverride = -1.0f;
		}
		if (g_alphaBlendEnabled != blend) {
			g_alphaBlendEnabled = blend;
			g_pMGameGLInterface->setAlphaBlendEnabled(blend);
		}
		break;
	case 2: {
		PushMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		if (!(this->data.flags & 0x4000000)) {
			TranslateY(this->lift * -1.0f);
		}
		RotateCoord(this->baseAngles, 0);
		RotateCoord(this->angles, 0);
		ScaleCoord(this->scale);
		float depth;
		D3DVECTOR corner[8];
		if (this->alpha < 0xFF && !(this->data.flags & 0x8000000)) {
			for (int i = 0; i < 8; i++) {
				TransformVertex(&corner[i].x, &this->data.corners[i].x);
				if (i == 0) {
					depth = corner[0].z;
				} else if (corner[i].z > 0.0f && corner[i].z < depth) {
					depth = corner[i].z;
				}
			}
		} else {
			corner[0].x = 0.0f;
			corner[0].y = 0.0f;
			corner[0].z = 0.0f;
			TransformVertex(&corner[0].x, &corner[0].x);
			depth = corner[0].z;
		}
		this->visibility = TestModelVisible(this->shown, &this->depth);
		if ((this->data.flags & 0x400000) && (this->state != 3 || this->visibility == 0 || this->visibility == 1)) {
			this->inView |= 1;
		}
		if (this->visibility != 2 && this->visibility != 3) {
			this->visible |= 1;
		}
		this->m_fZ = depth;
		StoreMatrix(this->matrix);
		PopMatrix();
		break;
	}
	}
}

// Address: 0x000B8A60
// Status: matching
// The flag `ok` is set again at the start of the turns, though it is already TRUE there. The second assignment is
// one more reference in a block of the state, which puts the flag ahead of the turn locals (34 against 31 without
// it): it takes edi, which still holds the 1 for `state = 1` in state 0. State 0 sets the state first and its
// statements in this order: written as the other state functions have them, the lea of the velocity comes ahead of
// the state's store and the z sum of state 3 loads position first (the order of the reads numbers them). The two
// extents of the last block are an array: the first is spilled and the second stays on the x87 stack, which is the
// original's 8-byte frame with its second slot never referenced.
// The states of an object that slides and turns to rest (the record's bit 31
// is clear). State 0 sets the object up at its placement and goes on as
// state 1, which queues the collider once the object was drawn and is
// visible. State 3 (after a hit) lets it fall, moves it and turns it towards
// rest; when it has rested it blends to its second motion (4) and plays it
// (5), then fades (6) and goes (7).
void CStageHitObject::UpdateSliding() {
	BOOL ok = TRUE;
	int spin;
	switch (this->state) {
	case 0: {
		this->state = 1;
		D3DVECTOR * v = &this->position;
		this->previous.x = this->position.x;
		this->previous.y = this->position.y;
		this->previous.z = this->position.z;
		this->pushFrom_MAYBE.x = this->position.x;
		this->pushFrom_MAYBE.y = this->position.y;
		this->pushFrom_MAYBE.z = this->position.z;
		this->angles[0] = 0;
		this->angles[1] = 0;
		this->angles[2] = 0;
		this->velocity.x = 0.0f;
		this->velocity.y = 0.0f;
		this->velocity.z = 0.0f;
		this->shown = this->model;
		this->counter_MAYBE = 0;
		this->visibility = 0;
		this->depth = 0.0f;
		this->alpha = 0xFF;
		this->query.mask = 0xF;
		this->collider.parts->sphere.x = this->previous.x;
		this->collider.parts->sphere.y = this->previous.y;
		this->collider.parts->sphere.z = this->previous.z;
		this->collider.parts->offset = this->velocity;
		this->sphereQuery.collider = &this->collider;
		this->sphereQuery.mask2 = 1;
		this->sphereQuery.mask1 = 0x800;
		if (this->data.boxKey != -1) {
			PushMatrix();
			SetTranslateTransformedCoord(&v->x);
			RotateCoord(this->baseAngles, 0);
			RotateCoord(this->angles, 0);
			ScaleCoord(this->scale);
			for (int i = 0; i < 8; i++) {
				TransformVertex(&this->box.parts->corners[i].x, &this->boxTemplate->corners[i].x);
			}
			PopMatrix();
			this->box.parts->centre = this->velocity;
			this->boxQuery.mask2 = 1;
			this->boxQuery.mask1 = 8;
			this->boxQuery.collider = &this->box;
		}
		this->region = g_stageRegions.FindRegion(v, this->region);
		this->regionValue = g_stageRegions.GetRegionValue(v, this->region);
	}
		// fall through
	case 1:
		if (Seen(this->drawn) && Seen(this->visible)) {
			if (this->data.boxKey == -1) {
				g_collisionManager.SphereColliderBounds(&this->collider);
				g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
			} else {
				g_collisionManager.BoxColliderBounds(&this->box);
				g_collisionManager.addColliderBoxQuery(&this->boxQuery);
			}
		}
		break;
	case 2:
		break;
	case 3:
		this->velocity.y = this->velocity.y - this->data.gravity * g_step;
		if (this->velocity.y < -this->radius) {
			this->velocity.y = -this->radius;
		}
		this->position.x = this->velocity.x * g_step + this->position.x;
		this->position.y = this->velocity.y * g_step + this->position.y;
		this->position.z = this->velocity.z * g_step + this->position.z;
		if (!(this->data.flags & 0x1000000)) {
			ok = TRUE;
			if (FAbs(this->velocity.z) >= this->data.spinSpeedZ) {
				spin = rint(this->velocity.z);
				float rate = (float)spin * 5.0f;
				this->angles[0] = AddTurn(this->angles[0], TickWhole(TickRest(this, 0), rate * 182.04445f));
			} else {
				int turn = this->angles[0];
				int target = (int)(this->data.rest[0] * -182.04445f);
				int diff = -turn - target;
				if (diff > 0x38E) {
					this->angles[0] = AddTurn(turn, TickWhole(TickRest(this, 0), 0x38E));
					ok = FALSE;
				} else if (diff < -0x38E) {
					this->angles[0] = AddTurn(turn, -TickWhole(TickRest(this, 0), 0x38E));
					ok = FALSE;
				} else {
					this->angles[0] = (int)(this->data.rest[0] * 182.04445f);
				}
			}
			if (FAbs(this->velocity.x) >= this->data.spinSpeedX) {
				spin = rint(this->velocity.x);
				float rate = (float)spin * -5.0f;
				this->angles[2] = AddTurn(this->angles[2], TickWhole(TickRest(this, 1), rate * 182.04445f));
			} else {
				int turn = this->angles[2];
				int target = (int)(this->data.rest[2] * -182.04445f);
				int diff = -turn - target;
				if (diff > 0x38E) {
					this->angles[2] = AddTurn(turn, TickWhole(TickRest(this, 1), 0x38E));
					ok = FALSE;
				} else if (diff < -0x38E) {
					this->angles[2] = AddTurn(turn, -TickWhole(TickRest(this, 1), 0x38E));
					ok = FALSE;
				} else {
					this->angles[2] = (int)(this->data.rest[2] * 182.04445f);
				}
			}
			int turn = this->angles[1];
			int target = (int)(this->data.rest[1] * -182.04445f);
			int diff = -turn - target;
			if (diff > 0x38E) {
				this->angles[1] = turn + TickWhole(TickRest(this, 2), 0x38E);
				ok = FALSE;
			} else if (diff < -0x38E) {
				this->angles[1] = turn - TickWhole(TickRest(this, 2), 0x38E);
				ok = FALSE;
			} else {
				this->angles[1] = (int)(this->data.rest[1] * 182.04445f);
			}
		} else {
			this->flags |= 0x20000000;
		}
		if ((this->flags & 0x20000000) && ok == TRUE
			&& FAbs(this->previous.x - this->position.x) <= 0.001f * g_step
			&& FAbs(this->previous.y - this->position.y) <= 0.002f * g_step
			&& FAbs(this->previous.z - this->position.z) <= 0.001f * g_step) {
			this->velocity.x = 0.0f;
			this->velocity.y = 0.0f;
			this->velocity.z = 0.0f;
			if (this->motions[1] == NULL) {
				this->state = 6;
			} else if (this->motions[0] == NULL) {
				this->motion = NULL;
				this->state = 5;
			} else {
				this->blendStartFrame = this->frame;
				this->motion = this->blend;
				this->frame = 0.0f;
				this->blendWeight = 0.0f;
				PoseTreeBlend(this->shown->meshes, this->blend, 0, this->motions[0], this->blendStartFrame, this->motions[1], 0, 0.0f);
				this->state = 4;
			}
		} else {
			if (this->motions[0] != NULL) {
				this->frame += g_step;
				if (this->frame >= (float)this->motions[0]->frames - 1.0f) {
					this->frame = 0.0f;
				}
			}
			this->previous.x = this->position.x;
			this->previous.y = this->position.y;
			this->previous.z = this->position.z;
			if (!(this->data.flags & 0x400000)) {
				g_collisionManager.makeAABB(&this->query.bounds, &this->previous, 1, this->collider.parts->sphere.w);
				g_collisionManager.addQuery(&this->query, -1);
			}
			if (!(this->data.flags & 0x4000000)) {
				float extent[2];
				extent[0] = FAbs(Cos(this->angles[0]) * this->data.corners[0].y * 1.4f);
				extent[1] = FAbs(Sin(this->angles[2]) * this->data.corners[0].x * 1.4f);
				if (extent[0] > extent[1]) {
					this->lift = extent[0];
				} else {
					this->lift = extent[1];
				}
				this->lift = this->radius - FAbs(this->lift);
			}
		}
		break;
	case 4:
		PoseTreeBlend(this->shown->meshes, this->blend, 0, this->motions[0], this->blendStartFrame, this->motions[1], 0, this->blendWeight);
		this->blendWeight += 0.2f * g_step;
		if (this->blendWeight >= 1.0f) {
			this->motion = this->motions[1];
			this->state = 5;
		}
		break;
	case 5:
		this->frame += g_step;
		if (this->frame >= (float)this->motions[1]->frames - 1.0f) {
			this->frame = (float)this->motions[1]->frames - 1.0f;
			this->state = 6;
		}
		break;
	case 6:
		this->alpha -= TickWhole(TickRest(this, 3), 5);
		if (this->alpha < 0) {
			this->alpha = 0;
			this->state = 7;
			this->flags |= 0x10000000;
		}
		break;
	}
	this->flags &= ~0x20000000;
}

// Address: 0x000B9270
// Status: matching
void CStageHitObject::UpdateSimple() {
	switch (this->state) {
	case 0: {
		this->previous.x = this->position.x;
		this->previous.y = this->position.y;
		this->previous.z = this->position.z;
		this->pushFrom_MAYBE.x = this->position.x;
		this->pushFrom_MAYBE.y = this->position.y;
		this->pushFrom_MAYBE.z = this->position.z;
		this->velocity.x = 0.0f;
		this->velocity.y = 0.0f;
		this->velocity.z = 0.0f;
		this->shown = this->model;
		D3DVECTOR * v = &this->position;
		this->angles[0] = 0;
		this->angles[1] = 0;
		this->angles[2] = 0;
		this->counter_MAYBE = 0;
		this->visibility = 0;
		this->depth = 0.0f;
		this->state = 1;
		this->alpha = 0xFF;
		this->query.mask = 0xF;
		this->collider.parts->sphere.x = this->previous.x;
		this->collider.parts->sphere.y = this->previous.y;
		this->collider.parts->sphere.z = this->previous.z;
		this->collider.parts->offset = this->velocity;
		this->sphereQuery.collider = &this->collider;
		this->sphereQuery.mask2 = 3;
		this->sphereQuery.mask1 = 0x800;
		if (this->data.boxKey != -1) {
			PushMatrix();
			SetTranslateTransformedCoord(&v->x);
			RotateCoord(this->baseAngles, 0);
			RotateCoord(this->angles, 0);
			ScaleCoord(this->scale);
			for (int i = 0; i < 8; i++) {
				TransformVertex(&this->box.parts->corners[i].x, &this->boxTemplate->corners[i].x);
			}
			PopMatrix();
			this->box.parts->centre = this->velocity;
			this->boxQuery.mask2 = 1;
			this->boxQuery.mask1 = 8;
			this->boxQuery.collider = &this->box;
		}
		this->region = g_stageRegions.FindRegion(v, this->region);
		this->regionValue = g_stageRegions.GetRegionValue(v, this->region);
	}
		// fall through
	case 1:
		if (Seen(this->drawn) && Seen(this->visible)) {
			if (this->data.boxKey == -1) {
				g_collisionManager.SphereColliderBounds(&this->collider);
				g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
			} else {
				g_collisionManager.BoxColliderBounds(&this->box);
				g_collisionManager.addColliderBoxQuery(&this->boxQuery);
			}
		}
		break;
	}
}

// Address: 0x000B94B0
// Status: matching
// The product of the bounce of velocity.y is in parentheses: without them the
// first load of the bounce is the field at 0x244 where the original loads
// 0x368 first.
// In state 1 the first touching contact of the stage sets the speed from its
// normal (clamped to 2.0) and the object goes to state 3; in state 3 a
// contact with the stage bounces the object off the plane of the triangle.
void CStageHitObject::ResolveContact() {
	switch (this->state) {
	case 3: {
		if (this->data.flags & 0x400000) {
			return;   // Exec1Default clears the draw's flags
		}
		if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt > 0) {
			CollisionPlane plane;
			D3DVECTOR in;
			D3DVECTOR out;
			void * found;
			if (g_collisionManager.TraceSphere(&this->query.results, &this->previous, this->collider.parts->sphere.w, &this->contacts, 0xFFFF, -1)) {
				if (!PickContact(&this->contacts, &found)) {
					SegmentStageHit * contact = (SegmentStageHit *)found;
					MakePlane((float *)&plane, (float *)&contact->vertices[0], (float *)&contact->vertices[1], (float *)&contact->vertices[2]);
					if (vDot(&plane.normal, &this->velocity) < 0.0f) {
						in.x = contact->point.x + this->velocity.x;
						in.y = contact->point.y + this->velocity.y;
						in.z = contact->point.z + this->velocity.z;
						DistanceToPlane((float *)&out, (float *)&in, (float *)&plane);
						this->velocity.x = ((out.x - in.x) * 1.5f + in.x) - contact->point.x;
						this->velocity.y = (((out.y - in.y) * (1.5f - this->data.gravity)) + in.y) - contact->point.y;
						this->velocity.z = ((out.z - in.z) * 1.5f + in.z) - contact->point.z;
					}
					this->position.x = contact->offset.x + this->position.x;
					this->position.y = contact->offset.y + this->position.y;
					this->position.z = contact->offset.z + this->position.z;
				}
				this->flags |= 0x20000000;
				// the friction of a frame in contact, a tick's part of it
				this->velocity.x -= this->velocity.x * TickApproach(this->data.friction);
				this->velocity.z -= this->velocity.z * TickApproach(this->data.friction);
			}
		}
		this->pushFrom_MAYBE = this->previous;
		break;
	}
	case 1:
		if (Seen(this->drawn) && Seen(this->visible)) {
			ColliderResult * hit;
			if (this->data.boxKey == -1) {
				hit = this->sphereQuery.results;
			} else {
				hit = this->boxQuery.results;
			}
			if (hit != NULL) {
				for (; hit != NULL; hit = hit->next) {
					if (hit->otherType == 0) {
						break;
					}
				}
				if (hit == NULL) {
					return;
				}
				float n = vNorm(&hit->otherOffset) * 0.7f;
				this->velocity.x = n * hit->normal.x * -2.0f;
				if (this->velocity.x >= 2.0f) {
					this->velocity.x = 2.0f;
				}
				this->velocity.y = FAbs(n * hit->normal.y * 1.5f);
				if (this->velocity.y >= 2.0f) {
					this->velocity.y = 2.0f;
				}
				this->velocity.z = n * hit->normal.z * -2.0f;
				if (this->velocity.z >= 2.0f) {
					this->velocity.z = 2.0f;
				}
				this->flags |= 0x80000000;
				if (!(this->flags & 0x40000000)) {
					this->shown = this->model2;
				}
				if (this->data.effect != -1) {
					this->soundHandle = PlayObjectSound(this->fileIndex, 0, this->data.effect, &this->position, this->soundHandle);
				}
				this->state = 3;
			}
		}
		break;
	}
}

// Address: 0x000B97E0
// Status: matching
void CStageHitObject::ReboundFromContact() {
	switch (this->state) {
	case 1:
		if (Seen(this->drawn) && Seen(this->visible)) {
			ColliderResult * hit;
			if (this->data.boxKey == -1) {
				hit = this->sphereQuery.results;
			} else {
				hit = this->boxQuery.results;
			}
			if (hit != NULL) {
				for (; hit != NULL; hit = hit->next) {
					if (hit->otherType == 0 || hit->otherType == 1) {
						break;
					}
				}
				if (hit == NULL) {
					return;
				}
				float n = vNorm(&hit->otherOffset) * 0.7f;
				if (n > 0.01f) {
					this->velocity.x = n * hit->otherOffset.x;
					this->velocity.y = n * hit->otherOffset.y;
					this->velocity.z = n * hit->otherOffset.z;
					float * v = &this->velocity.x;
					for (int i = 0; i < 3; i++) {
						if (v[i] > 1.5f) {
							v[i] = 1.5f;
						} else if (v[i] < -1.5f) {
							v[i] = -1.5f;
						}
					}
					this->flags |= 0x80000000;
					if (!(this->flags & 0x40000000)) {
						this->shown = this->model2;
					}
					if (this->data.flags & 0x800000) {
						this->state = 7;
					} else {
						this->state = 3;
					}
					if (this->data.effect != -1) {
						this->soundHandle = PlayObjectSound(this->fileIndex, 0, this->data.effect, &this->position, this->soundHandle);
					}
				}
			}
		}
		break;
	}
}
