/* JSRF Decompilation: JSRF/Stage/CAnimatedStageObject.cpp
Object 0x000AFEE0-0x000B0A1D: the action CAnimatedStageObject (vtable 0x001CD7F8). The
constructor, destructor and three methods are followed by the scalar deleting
destructor (0x000B0A00), which VC7 generates with the vtable.
*/

#include "CAnimatedStageObject.hpp"
#include "CStageRegions.hpp"
#include "../Files/Files.hpp"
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

// Slot 4: folded into the identical body at 0x000AECC0 (CSwingDoors_MAYBE)
void CAnimatedStageObject::Exec0Event() {
	this->Exec0Default();
}

// Address: 0x000AFEE0
// Status: matching
// Copies the placement and the record it selects, and makes the models and
// motions of its animations. The first model gives the radius of the
// collision sphere (and the optional collision file the object registers).
// Without a placement or a model the action deletes itself.
CAnimatedStageObject::CAnimatedStageObject(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, StageObjectPlacement * placement)
	: CActBase(lpParent, ActID, Flags) {
	this->drawn = 0;
	this->visible = 1;
	this->model = NULL;
	this->motion = NULL;
	this->collider.parts = NULL;
	this->regionHandle = -1;
	this->regionValue = 0.0f;
	for (int i = 0; i < 10; i++) {
		this->models[i] = NULL;
		this->motions[i] = NULL;
	}
	this->lastAnim_MAYBE = -1;
	this->anim = 0;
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
		AnimationSequence * table = (AnimationSequence *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 5, 9);
		this->data = table[entry];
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
		this->counter = 0;
		this->hitCount_MAYBE = 0;
		this->alpha = 0xFF;
		this->frame = 0.0f;
		for (int i = 0; i < 10; i++) {
			if (this->data.anims[i].model != -1) {
				this->models[i] = (Progress *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 2, this->data.anims[i].model);
			}
			if (this->data.anims[i].motion != -1) {
				this->motions[i] = (Motion *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 3, this->data.anims[i].motion);
			}
		}
		this->model = this->models[0];
		this->motion = this->motions[0];
		if (this->model != NULL) {
			this->radius = this->model->meshes->sphere.w;
			if ((this->data.flags & 0x40000000) && this->model->drawMode == 2) {
				this->model->flags &= ~8;
			}
			this->collider.parts = (ColliderSpherePart *)operator new(sizeof(ColliderSpherePart));
			this->collider.parts->type = 3;
			this->collider.parts->subtype = 0;
			this->collider.parts->sphere.w = this->radius;
			this->collider.partCnt = 1;
			if (this->data.collisionKey != -1) {
				this->collisionFile = (CollisionTreeNode *)FileGet(eFILETYPE_STAGEOBJ, this->fileIndex, 4, this->data.collisionKey);
				this->collisionObject = g_collisionManager.MakeObject(this->collisionFile, -1);
				this->collisionEntry.collision = this->collisionObject;
			}
		} else {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
	}
}

// Address: 0x000B0190
// Status: matching
CAnimatedStageObject::~CAnimatedStageObject() {
	if (this->collider.parts != NULL) {
		delete this->collider.parts;
	}
	if (this->data.collisionKey != -1) {
		g_collisionManager.RemoveNode(this->collisionObject);
	}
}

// Address: 0x000B0210
// Status: matching
// State 0 sets the object up at its placement and goes on as state 1 (or
// state 3 when bit 27 of the flags is set). State 1 queues the sphere (unless
// bit 29 is set) and loops the motion of the current animation. State 3 plays
// each animation for its length, then the next one, and ends in state 8,
// which holds the last frame (bit 28) or loops. State 4 fades the object
// out; state 10 deletes the action. Every state registers the collision
// file of the object.
void CAnimatedStageObject::Exec0Default() {
	TICK_EVERY(this);
	switch (this->state) {
	case 0:
		this->position.x = this->placement.position.x;
		this->position.y = this->placement.position.y;
		this->position.z = this->placement.position.z;
		this->angles[0] = this->placement.angles[0];
		this->angles[1] = this->placement.angles[1];
		this->angles[2] = this->placement.angles[2];
		this->scale[0] = this->placement.scale[0];
		this->scale[1] = this->placement.scale[1];
		this->scale[2] = this->placement.scale[2];
		this->sphereCenter.x = this->placement.position.x;
		this->sphereCenter.y = this->placement.position.y;
		this->sphereCenter.z = this->placement.position.z;
		this->homePosition_MAYBE.x = this->placement.position.x;
		this->homePosition_MAYBE.y = this->placement.position.y;
		this->homePosition_MAYBE.z = this->placement.position.z;
		this->velocity.x = 0.0f;
		this->velocity.y = 0.0f;
		this->velocity.z = 0.0f;
		this->state = 1;
		this->alpha = 0xFF;
		this->counter = 0;
		this->visibility = 0;
		this->depth = 0.0f;
		this->frame = 0.0f;
		this->collider.parts->sphere.x = this->sphereCenter.x;
		this->collider.parts->sphere.y = this->sphereCenter.y;
		this->collider.parts->sphere.z = this->sphereCenter.z;
		this->collider.parts->offset = this->velocity;
		this->sphereQuery.mask2 = 3;
		this->sphereQuery.mask1 = 0x800;
		this->sphereQuery.collider = &this->collider;
		PushMatrix();
		IdentityMatrix();
		SetTranslateTransformedCoord(&this->placement.position.x);
		RotateCoord(this->placement.angles, 0);
		ScaleCoord(this->placement.scale);
		g_collisionManager.PoseObject(this->collisionObject);
		g_collisionManager.PoseObject(this->collisionObject);
		PopMatrix();
		this->regionHandle = g_stageRegions.FindRegion(&this->position, this->regionHandle);
		this->regionValue = g_stageRegions.GetRegionValue(&this->position, this->regionHandle);
		if (this->data.anims[0].model == 0x86B) {
			g_lpActMan->m_dwAnimStep_MAYBE = 0x3B3760;
		}
		if (this->data.flags & 0x8000000) {
			this->state = 3;
			break;
		}
		// fall through
	case 1:
		if (Seen(this->drawn)) {
			if (!(this->data.flags & 0x20000000)) {
				g_collisionManager.SphereColliderBounds(&this->collider);
				g_collisionManager.addColliderSphereQuery(&this->sphereQuery);
			}
			if (this->motions[this->anim] != NULL) {
				this->frame += g_step;
				if (this->frame >= (float)this->motions[this->anim]->frames - 1.0f) {
					this->frame = 0.0f;
				}
			}
		}
		break;
	case 3:
		if (g_frame) {
			this->counter++;
			if (this->counter >= this->data.anims[this->anim].frames) {
				this->anim++;
				this->frame = 0.0f;
				if (this->anim >= this->data.animCount - 1) {
					this->state = 8;
				}
				this->counter = 0;
			}
		}
		if (this->motions[this->anim] != NULL) {
			this->frame += g_step;
			if (this->frame >= (float)this->motions[this->anim]->frames - 1.0f) {
				this->frame = 0.0f;
			}
		}
		break;
	case 4:
		if (g_frame) {
			this->alpha -= 4;
			if (this->alpha < 0) {
				this->alpha = 0;
				this->state = 0;
			}
		}
		break;
	case 8:
		if (this->motions[this->anim] != NULL) {
			this->frame += g_step;
			float last = (float)this->motions[this->anim]->frames - 1.0f;
			if (this->frame >= last) {
				if (this->data.flags & 0x10000000) {
					this->frame = last;
				} else {
					this->frame = 0.0f;
				}
			}
		}
		break;
	case 10:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
	g_collisionManager.registerObjectCollisions(&this->collisionEntry);
}

// Address: 0x000B0600
// Status: matching
// Unless bit 29 of the flags is set: when something touched the sphere in
// state 1 with some strength, moves on to the next animation (state 3, or 8
// for the last one) and starts the effect of the record. Then forgets that
// the object was drawn. The search for the first stage contact never goes on
// to the next result (the original loops forever on a result of another
// type).
void CAnimatedStageObject::Exec1Default() {
	if (!(this->data.flags & 0x20000000)) {
		switch (this->state) {
		case 1:
			if (Seen(this->drawn) && this->sphereQuery.results != NULL) {
				ColliderResult * result = this->sphereQuery.results;
				while (result->otherType != 0 && result->otherType != 1) {
				}
				if (vNorm(&result->otherOffset) > 0.01f) {
					this->state = 3;
					this->anim++;
					if (this->anim >= this->data.animCount - 1) {
						this->state = 8;
					}
					this->frame = 0.0f;
					if (this->data.effect != -1) {
						this->soundHandle = PlayObjectSound(this->fileIndex, 0, this->data.effect, &this->position, this->soundHandle);
					}
				}
			}
			break;
		}
		SeenFrameEnd(&this->drawn);
		SeenFrameEnd(&this->visible);
	} else if (g_frame) {
		// never cleared with this flag: once drawn it stays so, for the ticks between frames too
		this->drawn |= (this->drawn & 1) << 1;
	}
}

// Slots 5 and 6: folded into the identical bodies at 0x000AEE80
// (CSwingDoors_MAYBE) and 0x000AE660 (CClothStageObject)
inline void CAnimatedStageObject::Exec1Event() {
	this->Exec1Default();
}

inline void CAnimatedStageObject::DrawListEvent(unsigned phase) {
	CStageObjectManager * action = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (action == NULL || action->ready_MAYBE != 0) {
		this->DrawListDefault(phase);
	}
}

// Slots 12 and 15: the folded body at 0x000B3DE0 (CActBase::callDrawDefault)
inline void CAnimatedStageObject::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CAnimatedStageObject::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000B06E0
// Status: matching
// Passes 0 and 5 draw the model of the animation; pass 2 and 7 place the
// object and record whether it is visible; passes 3 and 8 draw it with the
// matrix stored then (bit 31 of the flags draws it alpha blended, bit 30
// keeps the model's own frame). The original tests bit 30 a second time
// inside the branch that already knows it is clear, and restores the blend
// state there without testing bit 31; both are kept.
void CAnimatedStageObject::DrawListDefault(unsigned phase) {
	if (this->regionHandle == -1 || !g_stageRegions.IsRegionMarked(this->regionHandle)) {
		return;
	}
	this->drawn |= 1;
	BOOL blend = g_alphaBlendEnabled;
	switch (phase) {
	case 0:
	case 5:
		if (this->models[this->anim] != NULL) {
			this->models[this->anim]->stage1AlphaOffset = this->regionValue;
			if ((this->data.flags & 0x80000000) && g_alphaBlendEnabled != TRUE) {
				g_alphaBlendEnabled = TRUE;
				g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
			}
			PushMatrix();
			SetTranslateTransformedCoord(&this->position.x);
			RotateCoord(this->angles, 0);
			ScaleCoord(this->scale);
			this->models[this->anim]->Draw(this->motions[this->anim], this->frame);
			PopMatrix();
			if ((this->data.flags & 0x80000000) && g_alphaBlendEnabled != blend) {
				g_alphaBlendEnabled = blend;
				g_pMGameGLInterface->setAlphaBlendEnabled(blend);
			}
		}
		break;
	case 3:
	case 8:
		if (!(this->data.flags & 0x40000000)) {
			if (this->visibility != 2 && this->visibility != 3 && this->models[this->anim] != NULL) {
				if ((this->data.flags & 0x80000000) && g_alphaBlendEnabled != TRUE) {
					g_alphaBlendEnabled = TRUE;
					g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
				}
				if (this->visibility == 1) {
					if (g_alphaBlendEnabled != TRUE) {
						g_alphaBlendEnabled = TRUE;
						g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
					}
					if (!(this->data.flags & 0x40000000)) {
						this->models[this->anim]->alphaOverride = DepthFade(this->depth);
					}
				}
				if (this->models[this->anim]->alphaOverride != 0.0f) {
					PushMatrix();
					LoadMatrix(this->matrix);
					this->models[this->anim]->Draw(this->motions[this->anim], this->frame);
					PopMatrix();
				}
				if (this->visibility == 1) {
					this->models[this->anim]->alphaOverride = -1.0f;
				}
				if (g_alphaBlendEnabled != blend) {
					g_alphaBlendEnabled = blend;
					g_pMGameGLInterface->setAlphaBlendEnabled(blend);
				}
			}
		} else {
			if (this->visibility != 3 && this->models[this->anim] != NULL) {
				if ((this->data.flags & 0x80000000) && g_alphaBlendEnabled != TRUE) {
					g_alphaBlendEnabled = TRUE;
					g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
				}
				PushMatrix();
				LoadMatrix(this->matrix);
				this->models[this->anim]->Draw(this->motions[this->anim], this->frame);
				PopMatrix();
				if ((this->data.flags & 0x80000000) && g_alphaBlendEnabled != blend) {
					g_alphaBlendEnabled = blend;
					g_pMGameGLInterface->setAlphaBlendEnabled(blend);
				}
			}
		}
		break;
	case 2:
	case 7:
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

// Address: 0x000B0A00
// Status: matching
// CAnimatedStageObject::`scalar_deleting_destructor', generated with the vtable.
