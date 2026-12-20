/* JSRF Decompilation: JSRF/Stage/CMotionStageObject.cpp
Object 0x000B2F40-0x000B3E0D: the action CMotionStageObject (vtable 0x001CD878).
*/

#include "CMotionStageObject.hpp"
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

// What a speed slowed by a friction a frame (TickApproach of it a tick) moves by in a tick, as a part of the speed:
// the ticks of a frame then move what the frame did, the speed its friction left
static inline float TickGlide(float friction) {
	if (g_step == 1.0f || friction <= 0.0f || friction >= 1.0f) return g_step;
	float keep = 1.0f - TickApproach(friction);
	return (1.0f - friction) * (1.0f - keep) / (keep * friction);
}

// Slots 4 and 5: folded into the identical bodies at 0x000AECC0 and
// 0x000AEE80 (CSwingDoors_MAYBE)
void CMotionStageObject::Exec0Event() {
	this->Exec0Default();
}

void CMotionStageObject::Exec1Event() {
	this->Exec1Default();
}

// Address: 0x000B2F40
// Status: matching
// Copies the placement and the record it selects, and makes the model, its
// motions and the collision sphere. Without a placement or a model the action
// deletes itself.
CMotionStageObject::CMotionStageObject(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, StageObjectPlacement * placement)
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
		MotionStageRecord * table = (MotionStageRecord *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 5, 0xD);
		this->data = table[entry];
		this->drawn = 0;
		this->visible = 1;
		this->model = NULL;
		this->motion = NULL;
		this->motions[0] = NULL;
		this->motions[1] = NULL;
		this->blend = NULL;
		this->collider.parts = NULL;
		this->regionHandle = -1;
		this->regionValue = 0.0f;
		this->frame = 0.0f;
		this->blendFrame = 0.0f;
		this->blendAmount = 0.0f;
		for (int i = 0; i < 3; i++) {
			this->angles[i] = 0;
			this->scale[i] = 1.0f;
		}
		this->position.x = 0.0f;
		this->position.y = 0.0f;
		this->position.z = 0.0f;
		this->velocity.x = 0.0f;
		this->velocity.y = 0.0f;
		this->velocity.z = 0.0f;
		this->state = 0;
		this->stateFrames = 0;
		this->flags = 0;
		this->alpha = 0xFF;
		this->radius = 0.0f;
		this->soundHandle = -1;
		this->model = (Progress *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 2, this->data.modelKey);
		if (this->model != NULL) {
			this->radius = this->model->meshes->sphere.w;
			if (this->data.motionKey != -1) {
				this->motions[0] = (Motion *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 3, this->data.motionKey);
				if (this->data.flags & 0x80000000) {
					float random = g_stageObjectRng.get();
					this->frame = (float)this->motions[0]->frames * random;
				}
				if (this->data.motionKey2 != -1) {
					this->motions[1] = (Motion *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 3, this->data.motionKey2);
				}
				this->blend = NewAnimation(this->motions[0], 1);
				this->motion = this->motions[0];
			} else {
				this->flags |= 0x40000000;
			}
			this->collider.parts = (ColliderSpherePart *)operator new(sizeof(ColliderSpherePart));
			this->collider.parts->type = 3;
			this->collider.parts->subtype = 0;
			this->collider.parts->sphere.w = this->data.colliderRadius;
			this->collider.partCnt = 1;
			this->flags |= 0x10000000;
		} else {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
	}
}

// Address: 0x000B3200
// Status: matching
CMotionStageObject::~CMotionStageObject() {
	if (this->collider.parts != NULL) {
		delete this->collider.parts;
	}
	if (this->blend != NULL) {
		operator_delete_wrapper(this->blend);
	}
}

// Address: 0x000B3270
// Status: matching
// State 5 is written on the members, as state 3: VC7 forwards the stored speed
// and position itself (the z speed through a stack slot, previous.z copied from
// that slot as a dword); float locals for the three speeds store both z values
// from the FPU instead.
// State 0 sets the object up at its placement and goes on as state 1, which
// blends the motion in and queues the collision sphere once the object was
// drawn and is visible. State 3 slides and slows the object until it rests
// (state 4), state 5 lets it fall; state 6 starts over.
void CMotionStageObject::Exec0Default() {
	TICK_EVERY(this);
	float friction, glide;
	switch (this->state) {
	case 0:
		this->state = 1;
		for (int j = 0; j < 3; j++) {
			this->angles[j] = this->placement.angles[j];
			this->scale[j] = this->placement.scale[j];
		}
		this->position.x = this->placement.position.x;
		this->position.y = this->placement.position.y;
		this->position.z = this->placement.position.z;
		this->previous.x = this->placement.position.x;
		this->previous.y = this->placement.position.y;
		this->previous.z = this->placement.position.z;
		this->lastPosition.x = this->placement.position.x;
		this->lastPosition.y = this->placement.position.y;
		this->lastPosition.z = this->placement.position.z;
		this->velocity.x = 0.0f;
		this->velocity.y = 0.0f;
		this->velocity.z = 0.0f;
		this->alpha = 0xFF;
		this->stateFrames = 0;
		this->visibility = 0;
		this->query.mask = 0xF;
		if (this->collider.parts != NULL) {
			g_collisionManager.SphereColliderBounds(&this->collider);
			this->collider.parts->sphere.x = this->previous.x;
			this->collider.parts->sphere.y = this->previous.y;
			this->collider.parts->sphere.z = this->previous.z;
			this->collider.parts->offset = this->velocity;
			this->sphereQuery.mask2 = 3;
			this->sphereQuery.mask1 = 8;
			this->sphereQuery.collider = &this->collider;
			g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
		}
		this->regionHandle = g_stageRegions.FindRegion(&this->position, this->regionHandle);
		this->regionValue = g_stageRegions.GetRegionValue(&this->position, this->regionHandle);
		// fall through
	case 1:
		if (Seen(this->drawn) && Seen(this->visible)) {
			if (!(this->flags & 0x40000000) && !(this->data.flags & 0x80000000)) {
				if (!(this->flags & 0x20000000) && this->frame != 0.0f) {
					this->flags |= 0x20000000;
					this->blendFrame = this->frame;
					this->frame = 0.0f;
					this->motion = this->blend;
					this->blendAmount = 0.0f;
				}
				if (this->flags & 0x20000000) {
					PoseTreeBlend(this->model->meshes, this->blend, 0, this->motions[1], this->blendFrame, this->motions[0], 0, this->blendAmount);
					this->blendAmount = this->blendAmount + 0.02f * g_step;
					if (this->blendAmount >= 1.0f) {
						this->motion = this->motions[0];
						this->flags &= ~0x20000000;
					}
				}
			}
			g_collisionManager.SphereColliderBounds(&this->collider);
			g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
		}
		break;
	case 2:
		break;
	case 3:
		// the slide loses a tick's part of its speed and covers, over a frame's ticks, what the frame did
		friction = TickApproach(this->data.friction);
		glide = TickGlide(this->data.friction);
		this->velocity.x = this->velocity.x - this->velocity.x * friction;
		this->velocity.y = this->velocity.y - this->velocity.y * friction;
		this->velocity.z = this->velocity.z - this->velocity.z * friction;
		this->position.x = this->velocity.x * glide + this->position.x;
		this->position.y = this->velocity.y * glide + this->position.y;
		this->position.z = this->velocity.z * glide + this->position.z;
		if (this->velocity.y < 0.01f) {
			this->velocity.x = 0.0f;
			this->velocity.y = 0.0f;
			this->velocity.z = 0.0f;
			this->state = 4;
			if (!(this->flags & 0x40000000)) {
				this->flags |= 0x80000000;
			}
		}
		this->previous.x = this->position.x;
		this->previous.y = this->position.y;
		this->previous.z = this->position.z;
		g_collisionManager.makeAABB(&this->query.bounds, &this->previous, 1, this->radius);
		this->query.mask = 0xFFFF;
		g_collisionManager.addQuery(&this->query, -1);
		this->collider.parts->sphere.x = this->previous.x;
		this->collider.parts->sphere.y = this->previous.y;
		this->collider.parts->sphere.z = this->previous.z;
		this->collider.parts->offset = this->velocity;
		g_collisionManager.SphereColliderBounds(&this->collider);
		g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
		if (g_frame) {
			this->stateFrames++;
		}
		this->frame = this->frame + g_step;
		if (this->frame > (float)this->motion->frames) {
			this->frame = this->frame - (float)this->motion->frames;
		}
		break;
	case 4:
		if (!(this->flags & 0x40000000)) {
			if (!(this->flags & 0x20000000) && this->frame != 0.0f) {
				this->flags |= 0x20000000;
				this->blendFrame = this->frame;
				this->frame = 0.0f;
				this->motion = this->blend;
				this->blendAmount = 0.0f;
			}
			if (this->flags & 0x20000000) {
				PoseTreeBlend(this->model->meshes, this->blend, 0, this->motions[0], this->blendFrame, this->motions[1], 0, this->blendAmount);
				this->blendAmount = this->blendAmount + 0.02f * g_step;
				if (this->blendAmount >= 1.0f) {
					this->motion = this->motions[1];
					this->state = 5;
					this->flags &= ~0x20000000;
				}
			} else {
				this->motion = this->motions[1];
				this->state = 5;
				this->flags &= ~0x20000000;
			}
		}
		this->collider.parts->sphere.x = this->previous.x;
		this->collider.parts->sphere.y = this->previous.y;
		this->collider.parts->sphere.z = this->previous.z;
		this->collider.parts->offset = this->velocity;
		g_collisionManager.SphereColliderBounds(&this->collider);
		g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
		break;
	case 5:
		friction = TickApproach(this->data.friction);
		glide = TickGlide(this->data.friction);
		this->velocity.x = this->velocity.x - this->velocity.x * friction;
		this->velocity.y = this->velocity.y - this->data.friction * 0.01f * g_step;
		this->velocity.z = this->velocity.z - this->velocity.z * friction;
		if (this->velocity.y <= -0.5f) {
			this->velocity.y = -0.5f;
		}
		this->position.x = this->velocity.x * glide + this->position.x;
		this->position.y = this->position.y + this->velocity.y * g_step;
		this->position.z = this->velocity.z * glide + this->position.z;
		this->previous.x = this->position.x;
		this->previous.y = this->position.y;
		this->previous.z = this->position.z;
		g_collisionManager.makeAABB(&this->query.bounds, &this->previous, 1, this->radius);
		g_collisionManager.addQuery(&this->query, -1);
		this->collider.parts->sphere.x = this->previous.x;
		this->collider.parts->sphere.y = this->previous.y;
		this->collider.parts->sphere.z = this->previous.z;
		this->collider.parts->offset = this->velocity;
		g_collisionManager.SphereColliderBounds(&this->collider);
		g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
		if (!(this->flags & 0x40000000)) {
			this->frame = this->frame + 0.75f * g_step;
			if (this->frame > (float)this->motion->frames) {
				this->frame = this->frame - (float)this->motion->frames;
			}
		}
		break;
	case 6:
		this->state = 0;
		break;
	}
}

// Address: 0x000B3970
// Status: matching
// States 3 and 5 break to the shared reset of drawn/visible (VC7 copies
// it into both paths); a return with its own copy splits the zero register
// and loads the first result count. The two rotation calls and the two FAbs
// calls are written per branch: VC7 merges each pair and keeps the constant
// pushes (and the hoisted argument slot) per arm.
// In state 1 a strong enough hit sends the object off (state 3) in the
// direction of the hit, rotated a quarter turn to the side it came from. In
// states 3 and 5 a contact with the stage moves the object out of it, and a
// contact with something solid stops it.
void CMotionStageObject::Exec1Default() {
	switch (this->state) {
	case 3:
	case 5:
		if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt > 0) {
			void * found;
			if (g_collisionManager.TraceSphere(&this->query.results, &this->previous, this->radius, &this->traceHits, 0xFFFF, -1)) {
				if (g_collisionManager.NearestContact(&this->traceHits, (void * *)&found)) {
					SegmentObjectHit * contact = (SegmentObjectHit *)found;
					this->position.x = contact->tri.offset.x + this->position.x;
					this->position.y = FAbs(contact->tri.offset.y) + this->position.y;
					this->position.z = contact->tri.offset.z + this->position.z;
				} else {
					SegmentStageHit * contact = (SegmentStageHit *)found;
					this->position.x = contact->offset.x + this->position.x;
					if (contact->flags & 3) {
						this->position.y = FAbs(contact->offset.y) + this->position.y;
					}
					this->position.z = contact->offset.z + this->position.z;
				}
				for (UINT i = 0; i < this->query.results.stageResultCnt; i++) {
					if (this->query.results.stageResults[i].flags & 3) {
						this->velocity.x = 0.0f;
						this->velocity.y = 0.0f;
						this->velocity.z = 0.0f;
						if (this->state == 3) {
							this->state = 5;
						}
						if (this->state == 5) {
							this->state = 1;
						}
					}
				}
			}
		}
		this->lastPosition = this->previous;
		break;
	case 1:
		if (Seen(this->drawn) && Seen(this->visible)) {
			StageHitInfo hit;
			D3DVECTOR rotated;
			if (StageHitFromContacts(&this->sphereQuery.results, &hit) == 1 && hit.strength > 0.4f) {
				if (hit.sideTurn_MAYBE < 0.0f) {
					RotateVectorY(&rotated.x, &hit.direction.x, 0x4000);
				} else {
					RotateVectorY(&rotated.x, &hit.direction.x, -0x4000);
				}
				float side = 1.0f - hit.sideTurn_MAYBE;
				this->velocity.x = rotated.x * side * hit.strength * this->data.hitSpeed;
				if (hit.strength > 0.5f) {
					this->velocity.y = FAbs(side * this->data.hardHitLift * hit.strength);
				} else {
					this->velocity.y = FAbs(side * hit.strength);
				}
				this->state = 3;
				this->velocity.z = rotated.z * side * hit.strength * this->data.hitSpeed;
				if (this->flags & 0x20000000) {
					this->flags &= ~0x20000000;
					this->motion = this->motions[0];
				}
				if (this->data.soundCue != -1) {
					this->soundHandle = PlayObjectSound(this->fileIndex, 0, this->data.soundCue, &this->position, this->soundHandle);
				}
			}
		}
		break;
	}
	SeenFrameEnd(&this->drawn);
	SeenFrameEnd(&this->visible);
}

// Address: 0x000B3C30
// Status: matching
// Draws the object when it is in sight: phase 2 stores its matrix and depth,
// phase 3 draws the model with the motion at the current frame.
void CMotionStageObject::DrawListDefault(unsigned phase) {
	if (this->regionHandle != -1 && g_stageRegions.IsRegionMarked(this->regionHandle) != 0) {
		this->drawn |= 1;
		switch (phase) {
		case 3:
			if (this->visibility != 2 && this->visibility != 3 && this->model != NULL) {
				if (this->visibility == 1) {
					if (g_alphaBlendEnabled != TRUE) {
						g_alphaBlendEnabled = TRUE;
						g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
					}
					this->model->alphaOverride = DepthFade(this->depth);
				}
				if (this->model->alphaOverride != 0.0f) {
					D3DVECTOR origin = { 0.0f, 0.0f, 0.0f };
					PushMatrix();
					LoadMatrix(this->matrix);
					TransformVertex(&origin.x, NULL);
					this->model->stage1AlphaOffset = this->regionValue;
					this->model->Draw(this->motion, this->frame);
					PopMatrix();
				}
				if (this->visibility == 1) {
					this->model->alphaOverride = -1.0f;
				}
			}
			break;
		case 2:
			PushMatrix();
			SetTranslateTransformedCoord(&this->position.x);
			RotateCoord(this->angles, 0);
			ScaleCoord(this->scale);
			StoreMatrix(this->matrix);
			this->visibility = TestModelVisible(this->model, &this->depth);
			if (this->visibility != 2 && this->visibility != 3) {
				this->visible |= 1;
			}
			PopMatrix();
			this->m_fZ = this->depth;
			break;
		}
	}
}

// Slots 12 and 15: the folded body at 0x000B3DE0, emitted by this object
// (it follows the last method). Slot 6 is folded into the body at 0x000AE660.
// Address: 0x000B3DE0
// Status: matching
// Symbol: ?DrawListFreezeCam@CMotionStageObject@@UAEXI@Z
inline void CMotionStageObject::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CMotionStageObject::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CMotionStageObject::DrawListEvent(unsigned phase) {
	CStageObjectManager * action = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (action == NULL || action->ready_MAYBE != 0) {
		this->DrawListDefault(phase);
	}
}

// Address: 0x000B3DF0
// Status: matching
// CMotionStageObject::`scalar_deleting_destructor', generated with the vtable.
