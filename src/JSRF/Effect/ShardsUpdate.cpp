/* JSRF Decompilation: JSRF/Effect/ShardsUpdate.cpp
Object 0x000AA180-0x000AB29F : the shard class
CShards. Its scalar deleting destructor waits for the destructor, defined
behind the constructor, and ends the object.
*/

#include <string.h>
#include "CSparks.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"

// Slot 4: not in this object's code; folded with the identical body of
// CFallingStageObjects (see FallingStageObjectsExec.cpp), as are the other event slots
// below.
void CShards::Exec0Event() {
	this->Exec0Default();
}

// Address: 0x000AA180
// Status: matching
// Quality: stand-in (every member reached through a local copy of this that only orders the stores)
// Local copies of this and of the arguments the body uses set the [induction + array] order of the
// zero-angle stores: the copies change the numbering the optimizer orders those operands by, and emit
// no code of their own.
// which arguments need a copy differs between the three sibling constructors.
CShards::CShards(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, StageObjectPlacement * placements, UINT count)
	: CActBase(lpParent, ActID, Flags) {
	CShards * self = this;
	if (placements == NULL) {
		self->SetDelete(self);
		self->SetDeleteChild(self->m_lpChild);
	} else {
		self->count = count;
		self->objects = NULL;
		self->objects = (Shard *)operator new(count * sizeof(Shard));
		if (self->objects == NULL) {
			self->SetDelete(self);
			self->SetDeleteChild(self->m_lpChild);
		} else {
			memset(self->objects, 0, count * sizeof(Shard));
			for (UINT i = 0; i < count; i++) {
				self->objects[i].placement = placements[i];
				UINT file = placements[i].id >> 10;
				if (file < 5) {
					self->objects[i].fileIndex = file + 1;
				} else {
					self->objects[i].fileIndex = 0;
				}
				UINT entry = placements[i].id - (file << 10);
				ShardRecord * table = (ShardRecord *)FileGet(eFILETYPE_STAGEOBJ, self->objects[i].fileIndex, 5, 1);
				self->objects[i].data = table[entry];
				self->objects[i].regionVisible = 0;
				self->objects[i].inView_MAYBE = 1;
				self->objects[i].model = NULL;
				self->objects[i].collider.parts = NULL;
				self->objects[i].regionHandle = -1;
				self->objects[i].regionValue = 0.0f;
				for (int j = 0; j < 3; j++) {
					self->objects[i].angles[j] = 0;
					self->objects[i].scale[j] = 1.0f;
				}
				self->objects[i].position.x = 0.0f;
				self->objects[i].position.y = 0.0f;
				self->objects[i].position.z = 0.0f;
				self->objects[i].velocity.x = 0.0f;
				self->objects[i].velocity.y = 0.0f;
				self->objects[i].velocity.z = 0.0f;
				self->objects[i].state = 0;
				self->objects[i].fallFrames = 0;
				self->objects[i].flags = 0;
				self->objects[i].alpha = 0xFF;
				self->objects[i].radius = 0.0f;
				self->objects[i].soundHandle = -1;
				self->objects[i].impactEffectHandle_MAYBE = -1;
				self->objects[i].trailEffectHandle = -1;
				self->objects[i].model = (Progress *)FileGet(eFILETYPE_STAGEOBJ, self->objects[i].fileIndex, 2, self->objects[i].data.modelKey);
				if (self->objects[i].model != NULL) {
					if (self->objects[i].data.radius <= 0.0f) {
						self->objects[i].radius = self->objects[i].model->meshes->sphere.w;
					} else {
						self->objects[i].radius = self->objects[i].data.radius;
					}
				}
				self->objects[i].collider.parts = (ColliderSpherePart *)operator new(sizeof(ColliderSpherePart));
				self->objects[i].collider.parts->type = 3;
				self->objects[i].collider.parts->subtype = 0;
				self->objects[i].collider.parts->sphere.w = self->objects[i].radius;
				self->objects[i].collider.partCnt = 1;
			}
		}
	}
}

// Address: 0x000AA4B0
// Status: matching
CShards::~CShards() {
	if (this->objects != NULL) {
		for (UINT i = 0; i < this->count; i++) {
			if (this->objects[i].collider.parts != NULL) {
				delete this->objects[i].collider.parts;
			}
		}
		delete this->objects;
	}
}

// Address: 0x000AA550
// Status: matching
// Runs the shards: state 0 sets one up, 1 waits for the collision queries,
// 3 lets it fall, spin and fade out, and queues its collision queries.
void CShards::Exec0Default() {
	TICK_EVERY(this);
	// A shard that waits (states 0 and 1) is set up, offered to the players and hit once a frame, as it is seen by the
	// draws of a frame; one that falls (state 3) moves every tick.
	for (UINT i = 0; i < this->count; i++) {
		switch (this->objects[i].state) {
		case 3:
			this->objects[i].velocity.y = this->objects[i].velocity.y - this->objects[i].data.gravity * g_step;
			this->objects[i].position.x = this->objects[i].velocity.x * g_step + this->objects[i].position.x;
			this->objects[i].position.y = this->objects[i].velocity.y * g_step + this->objects[i].position.y;
			this->objects[i].position.z = this->objects[i].velocity.z * g_step + this->objects[i].position.z;
			if (this->objects[i].model != NULL) {
				float vz = this->objects[i].velocity.z;
				float turnZ = vz / (this->objects[i].model->meshes->sphere.w * 6.28f) * 360.0f;
				this->objects[i].angles[0] += TickWhole(TickRest(&this->objects[i], 0), turnZ * 182.04445f);
				float turnX = this->objects[i].velocity.x * -1.0f / (this->objects[i].model->meshes->sphere.w * 6.28f) * 360.0f;
				this->objects[i].angles[2] += TickWhole(TickRest(&this->objects[i], 1), turnX * 182.04445f);
			}
			this->objects[i].previous.x = this->objects[i].position.x;
			this->objects[i].previous.y = this->objects[i].position.y;
			this->objects[i].previous.z = this->objects[i].position.z;
			g_collisionManager.makeAABB(&this->objects[i].query.bounds, &this->objects[i].previous, 1, this->objects[i].collider.parts->sphere.w);
			this->objects[i].query.mask = 0xFFFF;
			g_collisionManager.addQuery(&this->objects[i].query, -1);
			if (this->objects[i].data.trailEffect != -1) {
				CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
				if (effects != NULL) {
					D3DVECTOR direction;
					PushMatrix();
					SetTranslateTransformedCoord(&this->objects[i].position.x);
					RotateCoord(this->objects[i].angles, 0);
					TransformVertex(&direction.x, &this->objects[i].data.trailDirection.x);
					effects->SetDirection(this->objects[i].trailEffectHandle, &direction);
					TransformVertex(&direction.x, &this->objects[i].trailNormal.x);
					effects->SetNormal(this->objects[i].trailEffectHandle, &direction);
					PopMatrix();
					this->objects[i].trailNormal.y = this->objects[i].trailNormal.y + 0.1f * g_step;
					if (this->objects[i].trailNormal.y > 2.0f) {
						this->objects[i].trailNormal.y = 2.0f;
					}
				}
			}
			if (!g_frame) {
				break;
			}
			this->objects[i].fallFrames++;
			if (this->objects[i].position.y <= -50.0f) {
				this->objects[i].alpha -= 5;
				if (this->objects[i].alpha < 0) {
					this->objects[i].alpha = 0;
					this->objects[i].state = 4;
				}
			}
			break;
		case 0:
			if (!g_frame) {
				break;
			}
			this->objects[i].state = 1;
			for (int j = 0; j < 3; j++) {
				this->objects[i].angles[j] = this->objects[i].placement.angles[j];
				this->objects[i].scale[j] = this->objects[i].placement.scale[j];
			}
			this->objects[i].position.x = this->objects[i].placement.position.x;
			this->objects[i].position.y = this->objects[i].placement.position.y;
			this->objects[i].position.z = this->objects[i].placement.position.z;
			this->objects[i].previous.x = this->objects[i].placement.position.x;
			this->objects[i].previous.y = this->objects[i].placement.position.y;
			this->objects[i].previous.z = this->objects[i].placement.position.z;
			this->objects[i].sphereCenter_MAYBE.x = this->objects[i].placement.position.x;
			this->objects[i].sphereCenter_MAYBE.y = this->objects[i].placement.position.y;
			this->objects[i].sphereCenter_MAYBE.z = this->objects[i].placement.position.z;
			this->objects[i].velocity.x = 0.0f;
			this->objects[i].velocity.y = 0.0f;
			this->objects[i].velocity.z = 0.0f;
			this->objects[i].alpha = 0xFF;
			this->objects[i].fallFrames = 0;
			this->objects[i].trailEffectHandle = -1;
			this->objects[i].impactEffectHandle_MAYBE = -1;
			this->objects[i].trailNormal.x = 0.0f;
			this->objects[i].trailNormal.y = 0.0f;
			this->objects[i].trailNormal.z = 0.0f;
			this->objects[i].visibility = 0;
			this->objects[i].flags &= 0x7FFFFFFF;
			this->objects[i].query.mask = 0xF;
			this->objects[i].depth = 0.0f;
			if (this->objects[i].collider.parts != NULL) {
				g_collisionManager.SphereColliderBounds(&this->objects[i].collider);
				this->objects[i].collider.parts->sphere.x = this->objects[i].previous.x;
				this->objects[i].collider.parts->sphere.y = this->objects[i].previous.y;
				this->objects[i].collider.parts->sphere.z = this->objects[i].previous.z;
				this->objects[i].collider.parts->offset = this->objects[i].velocity;
				this->objects[i].sphereQuery.mask2 = 1;
				this->objects[i].sphereQuery.mask1 = 0x800;
				this->objects[i].sphereQuery.collider = &this->objects[i].collider;
				g_collisionManager.addColliderSphereQuery(&this->objects[i].sphereQuery);
			}
			this->objects[i].regionHandle = g_stageRegions.FindRegion(&this->objects[i].position, this->objects[i].regionHandle);
			this->objects[i].regionValue = g_stageRegions.GetRegionValue(&this->objects[i].position, this->objects[i].regionHandle);
			// fall through
		case 1:
			if (!g_frame) {
				break;
			}
			if (this->objects[i].regionVisible != 0 && this->objects[i].inView_MAYBE != 0 && this->objects[i].collider.parts != NULL) {
				g_collisionManager.SphereColliderBounds(&this->objects[i].collider);
				this->objects[i].collider.parts->sphere.x = this->objects[i].previous.x;
				this->objects[i].collider.parts->sphere.y = this->objects[i].previous.y;
				this->objects[i].collider.parts->sphere.z = this->objects[i].previous.z;
				this->objects[i].collider.parts->offset = this->objects[i].velocity;
				g_collisionManager.addColliderSphereQuery(&this->objects[i].sphereQuery);
			}
			break;
		}
	}
}

// Address: 0x000AAB90
// Status: matching
// Lets the shards react to what they touched: in state 1 the first contact
// of a hit gives a shard its speed, in state 3 a stage hit stops it and
// retires it.
void CShards::Exec1Default() {
	void * found;
	for (UINT i = 0; i < this->count; i++) {
		switch (this->objects[i].state) {
		case 3:
			if (this->objects[i].query.results.stageResultCnt > 0 || this->objects[i].query.results.objectResultCnt > 0) {
				if (g_collisionManager.TraceSphere(&this->objects[i].query.results, &this->objects[i].previous, this->objects[i].collider.parts->sphere.w, &this->objects[i].traceHits, 0xFFFF, -1)) {
					if (g_collisionManager.NearestContact(&this->objects[i].traceHits, &found)) {
						SegmentObjectHit * contact = (SegmentObjectHit *)found;
						this->objects[i].position.x = contact->tri.offset.x + this->objects[i].position.x;
						this->objects[i].position.y = contact->tri.offset.y + this->objects[i].position.y;
						this->objects[i].position.z = contact->tri.offset.z + this->objects[i].position.z;
					} else {
						SegmentStageHit * contact = (SegmentStageHit *)found;
						this->objects[i].position.x = contact->offset.x + this->objects[i].position.x;
						this->objects[i].position.y = contact->offset.y + this->objects[i].position.y;
						this->objects[i].position.z = contact->offset.z + this->objects[i].position.z;
					}
					this->objects[i].velocity.x = 0.0f;
					this->objects[i].velocity.y = 0.0f;
					this->objects[i].velocity.z = 0.0f;
					this->objects[i].flags |= 0x80000000;
					CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (effects != NULL && this->objects[i].trailEffectHandle != -1) {
						effects->StopEmission(this->objects[i].trailEffectHandle);
					}
					effects->CreateEffect(this->objects[i].data.impactEffect, &this->objects[i].position, NULL);
					if (this->objects[i].data.soundCue != -1) {
						this->objects[i].soundHandle = PlayObjectSound(this->objects[i].fileIndex, 0, 0, &this->objects[i].position, this->objects[i].soundHandle);
					}
					this->objects[i].state = 4;
				}
			}
			this->objects[i].sphereCenter_MAYBE = this->objects[i].previous;
			break;
		case 1:
			if (g_frame && this->objects[i].regionVisible != 0 && this->objects[i].inView_MAYBE != 0) {
				ColliderResult * hit = this->objects[i].sphereQuery.results;
				while (hit != NULL) {
					if (hit->otherType == 0 || hit->otherType == 1) {
						float n = vNorm(&hit->otherOffset);
						if (n > 0.1f) {
							if (*(int *)&hit->normal.x != 0xFFC00000) {
								this->objects[i].velocity.x = n * hit->normal.x * -2.0f;
								if (this->objects[i].velocity.x >= 2.0f) {
									this->objects[i].velocity.x = 2.0f;
								}
							}
							if (*(int *)&hit->normal.y != 0xFFC00000) {
								this->objects[i].velocity.y = n;
								if (this->objects[i].velocity.y >= 2.0f) {
									this->objects[i].velocity.y = 2.0f;
								}
								float scatter = g_stageObjectRng.get();
								this->objects[i].velocity.y = scatter * this->objects[i].velocity.y;
							}
							if (*(int *)&hit->normal.z != 0xFFC00000) {
								this->objects[i].velocity.z = n * hit->normal.z * -2.0f;
								if (this->objects[i].velocity.z >= 2.0f) {
									this->objects[i].velocity.z = 2.0f;
								}
							}
							if (this->objects[i].data.flags & 0x80000000) {
								this->objects[i].flags |= 0x80000000;
								CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
								this->objects[i].impactEffectHandle_MAYBE = effects->CreateEffect(this->objects[i].data.impactEffect, &this->objects[i].position, NULL);
								this->objects[i].state = 4;
							} else {
								if (this->objects[i].data.trailEffect != -1) {
									D3DVECTOR direction;
									PushMatrix();
									SetTranslateTransformedCoord(&this->objects[i].position.x);
									RotateCoord(this->objects[i].angles, 0);
									TransformVertex(&direction.x, &this->objects[i].data.trailDirection.x);
									PopMatrix();
									CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
									if (effects != NULL) {
										this->objects[i].trailEffectHandle = effects->CreateEffect(this->objects[i].data.trailEffect, &direction, NULL);
									}
								}
								this->objects[i].state = 3;
							}
							break;
						}
					}
					hit = hit->next;
				}
			}
			break;
		}
		// the draws of a frame say anew whether the shard is seen (a tick's draw may be skipped)
		if (g_frame && g_drawFollows) {
			this->objects[i].regionVisible = 0;
			this->objects[i].inView_MAYBE = 0;
		}
	}
}

// Address: 0x000AAFB0
// Status: matching
// Draws the shards that are in sight and not retired: phase 1 draws them,
// phase 2 stores their matrix and depth, phase 3 draws the stored ones.
void CShards::DrawListDefault(unsigned phase) {
	for (UINT i = 0; i < this->count; i++) {
		if (this->objects[i].state != 4 && this->objects[i].regionHandle != -1 && g_stageRegions.IsRegionMarked(this->objects[i].regionHandle) != 0) {
			this->objects[i].regionVisible = 1;
			switch (phase) {
			case 3:
				if (this->objects[i].visibility != 2 && this->objects[i].visibility != 3 && this->objects[i].model != NULL) {
					this->objects[i].model->stage1AlphaOffset = this->objects[i].regionValue;
					if (this->objects[i].visibility == 1) {
						this->objects[i].model->alphaOverride = DepthFade(this->objects[i].depth);
					}
					if (this->objects[i].model->alphaOverride != 0.0f) {
						PushMatrix();
						LoadMatrix(this->objects[i].matrix);
						this->objects[i].model->Draw(0, 0);
						PopMatrix();
					}
					if (this->objects[i].visibility == 1) {
						this->objects[i].model->alphaOverride = -1.0f;
					}
				}
				break;
			case 2:
				PushMatrix();
				SetTranslateTransformedCoord(&this->objects[i].position.x);
				RotateCoord(this->objects[i].angles, 0);
				ScaleCoord(this->objects[i].scale);
				StoreMatrix(this->objects[i].matrix);
				this->objects[i].visibility = TestModelVisible(this->objects[i].model, &this->objects[i].depth);
				if (this->objects[i].visibility != 2 && this->objects[i].visibility != 3) {
					this->objects[i].inView_MAYBE = 1;
				}
				PopMatrix();
				this->m_fZ = this->objects[i].depth;
				break;
			case 1:
				PushMatrix();
				SetTranslateTransformedCoord(&this->objects[i].position.x);
				RotateCoord(this->objects[i].angles, 0);
				ScaleCoord(this->objects[i].scale);
				this->objects[i].visibility = TestModelVisible(this->objects[i].model, &this->objects[i].depth);
				if (this->objects[i].visibility != 2 && this->objects[i].visibility != 3) {
					this->objects[i].inView_MAYBE = 1;
					if (this->objects[i].model != NULL) {
						this->objects[i].model->stage1AlphaOffset = this->objects[i].regionValue;
						if (this->objects[i].visibility == 1) {
							this->objects[i].model->alphaOverride = DepthFade(this->objects[i].depth);
						}
						if (this->objects[i].model->alphaOverride != 0.0f) {
							this->objects[i].model->Draw(0, 0);
						}
						if (this->objects[i].visibility == 1) {
							this->objects[i].model->alphaOverride = -1.0f;
						}
					}
				}
				PopMatrix();
				break;
			}
		}
	}
}

// Address: 0x000AB280
// Status: matching
// CShards::`scalar_deleting_destructor', generated with the vtable by the
// constructor.

// Slots 5, 6, 12 and 15 of CShards: not in this object's code; folded
// with the identical bodies of CFallingStageObjects (see FallingStageObjectsExec.cpp).
inline void CShards::Exec1Event() {
	this->Exec1Default();
}

inline void CShards::DrawListEvent(unsigned phase) {
	CStageObjectManager * action = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (action == NULL || action->ready_MAYBE != 0) {
		this->DrawListDefault(phase);
	}
}

inline void CShards::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CShards::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}
