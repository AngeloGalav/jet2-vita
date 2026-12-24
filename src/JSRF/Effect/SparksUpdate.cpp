/* JSRF Decompilation: JSRF/Effect/SparksUpdate.cpp
Object 0x000AB2A0-0x000ACDAD: the constructor, destructor,
methods and scalar deleting destructor of CSparks.
*/

#include <string.h>
#include "CSparks.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Files/Files.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"

// Slots 4 to 6 and 12 of CSparks: folded with the identical bodies of
// CFallingStageObjects (see FallingStageObjectsExec.cpp).
inline void CSparks::Exec0Event() {
	this->Exec0Default();
}

inline void CSparks::Exec1Event() {
	this->Exec1Default();
}

inline void CSparks::DrawListEvent(unsigned phase) {
	CStageObjectManager * action = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (action == NULL || action->ready_MAYBE != 0) {
		this->DrawListDefault(phase);
	}
}

inline void CSparks::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000AB2A0
// Status: matching
// Quality: stand-in (every member reached through a local copy of this, and the arguments copied to locals, only to order the stores)
// Local copies of this and of the arguments the body uses set the [induction + array] order of the
// zero-angle stores: the copies change the numbering the optimizer orders those operands by, and emit
// no code of their own. // The placement block handed to the factory MakeStageObjects is followed by the kind
// and one more dword; the original frame has room for both.
CSparks::CSparks(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, StageObjectPlacement * placements, UINT count)
	: CActBase(lpParent, ActID, Flags) {
	CSparks * self = this;
	StageObjectPlacement * list = placements;
	UINT total = count;
	if (list == NULL) {
		self->SetDelete(self);
		self->SetDeleteChild(self->m_lpChild);
	} else {
		self->count = total;
		self->objects = NULL;
		self->objects = (Spark *)operator new(total * sizeof(Spark));
		if (self->objects == NULL) {
			self->SetDelete(self);
			self->SetDeleteChild(self->m_lpChild);
		} else {
			memset(self->objects, 0, total * sizeof(Spark));
			for (UINT i = 0; i < total; i++) {
				self->objects[i].placement = list[i];
				UINT file = list[i].id >> 10;
				if (file < 5) {
					self->objects[i].fileIndex = file + 1;
				} else {
					self->objects[i].fileIndex = 0;
				}
				UINT entry = list[i].id - (file << 10);
				SparkRecord * table = (SparkRecord *)FileGet(eFILETYPE_STAGEOBJ, self->objects[i].fileIndex, 5, 2);
				self->objects[i].data = table[entry];
				self->objects[i].regionVisible = 0;
				self->objects[i].inView_MAYBE = 1;
				self->objects[i].drawn_MAYBE = 1;
				self->objects[i].model = NULL;
				self->objects[i].collider.parts = NULL;
				self->objects[i].regionHandle = -1;
				self->objects[i].regionValue = 0;
				self->objects[i].trailEffectHandle = -1;
				for (int j = 0; j < 3; j++) {
					self->objects[i].angles[j] = 0;
					self->objects[i].scale[j] = 1.0f;
				}
				self->objects[i].position.x = 0.0f;
				self->objects[i].position.y = 0.0f;
				self->objects[i].position.z = 0.0f;
				self->objects[i].spinAngle_MAYBE = 0;
				self->objects[i].velocity.x = 0.0f;
				self->objects[i].velocity.y = 0.0f;
				self->objects[i].velocity.z = 0.0f;
				self->objects[i].state = 0;
				self->objects[i].frames_MAYBE = 0;
				self->objects[i].flags = 0;
				self->objects[i].alpha = 0xFF;
				self->objects[i].radius = 0.0f;
				self->objects[i].soundHandle = -1;
				self->objects[i].childActID = (eACTID)0;
				self->objects[i].model = (Progress *)FileGet(eFILETYPE_STAGEOBJ, self->objects[i].fileIndex, 2, self->objects[i].data.modelKey);
				if (self->objects[i].model != NULL) {
					self->objects[i].radius = self->objects[i].model->meshes->sphere.w;
				}
				self->objects[i].collider.parts = (ColliderSpherePart *)operator new(sizeof(ColliderSpherePart));
				self->objects[i].collider.parts->type = 3;
				self->objects[i].collider.parts->subtype = 0;
				if (self->objects[i].data.flags & 0x80000000) {
					self->objects[i].collider.parts->sphere.w = self->objects[i].radius * 1.5f;
				} else {
					self->objects[i].collider.parts->sphere.w = self->objects[i].data.colliderRadius;
				}
				self->objects[i].collider.partCnt = 1;
				CActBase * mission = g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
				if (self->objects[i].data.modelKey == 0x43E || self->objects[i].data.modelKey == 0xC71) {
					StageObjectSpawn spawn;
					spawn.placement = self->objects[i].placement;
					spawn.placement.position.y = spawn.placement.position.y + 5.5656f;
					spawn.placement.id = self->objects[i].data.modelKey == 0x43E ? 0x12 : 0x822;
					spawn.kind = 7;
					if (mission != NULL) {
						self->objects[i].childActID = MakeStageObjects(self, 7, &spawn, 1);
					}
				}
			}
		}
	}
}

// Address: 0x000AB670
// Status: matching
CSparks::~CSparks() {
	if (this->objects != NULL) {
		for (UINT i = 0; i < this->count; i++) {
			if (this->objects[i].childActID != 0) {
				CActBase * child = g_lpActMan->GetAction(this->objects[i].childActID);
				if (child != NULL) {
					child->SetDelete(child);
					child->SetDeleteChild(child->m_lpChild);
				}
			}
			if (this->objects[i].collider.parts != NULL) {
				delete this->objects[i].collider.parts;
			}
		}
		delete this->objects;
	}
}

// Address: 0x000AB740
// Status: matching
// Moves the sparks: state 0 sets one up (and falls through into state 1),
// 1 waits for the collision queries, 3 lets it fall and spin until it comes
// to rest, 8 lets it slide to a stop; states 3 and 8 then queue their
// collision queries.
// States 3 and 8 each write the queueing out: the merge after allocation keeps state 8's copy and state 3 jumps
// into it, as in the original, and the temporaries of state 3's copy are what turn state 8's registers to the
// original's. The state selection is two tests (`!(flags & 0x20000000) && !(flags & 0x40000000)`), which VC7 merges
// into one `test`; a single mask test, a switch or a ternary gives a branch-free select. The index is unsigned.
void CSparks::Exec0Default() {
	D3DVECTOR forward;
	forward.x = 1.0f;
	forward.y = 0.0f;
	forward.z = 0.0f;
	TICK_EVERY(this);
	// An object that rests (states 0 and 1) is set up, offered to the players and hit once a frame, as it is seen by
	// the draws of a frame; one that flies (3) or slides (8) moves every tick.
	for (UINT i = 0; i < this->count; i++) {
		switch (this->objects[i].state) {
		case 0:
			if (!g_frame) {
				break;
			}
			this->objects[i].state = (this->objects[i].data.flags & 0x10000000) ? 5 : 1;
			for (int j = 0; j < 3; j++) {
				if (!(this->objects[i].data.flags & 0x20000000)) {
					this->objects[i].angles[j] = this->objects[i].placement.angles[j];
				} else {
					this->objects[i].angles[j] = 0;
				}
				this->objects[i].scale[j] = this->objects[i].placement.scale[j];
			}
			this->objects[i].position.x = this->objects[i].placement.position.x;
			this->objects[i].position.y = this->objects[i].placement.position.y;
			this->objects[i].position.z = this->objects[i].placement.position.z;
			this->objects[i].trailNormal.x = 0.0f;
			this->objects[i].trailNormal.y = 0.0f;
			this->objects[i].trailNormal.z = 0.0f;
			this->objects[i].spinAngle_MAYBE = 0;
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
			this->objects[i].frames_MAYBE = 0;
			this->objects[i].visibility = 0;
			this->objects[i].query.mask = 0xF;
			this->objects[i].depth = 0.0f;
			if (this->objects[i].collider.parts != NULL) {
				this->objects[i].collider.parts->sphere.x = this->objects[i].previous.x;
				this->objects[i].collider.parts->sphere.y = this->objects[i].previous.y;
				this->objects[i].collider.parts->sphere.z = this->objects[i].previous.z;
				this->objects[i].collider.parts->offset = this->objects[i].velocity;
				this->objects[i].sphereQuery.mask2 = 1;
				this->objects[i].sphereQuery.mask1 = 0x800;
				this->objects[i].sphereQuery.collider = &this->objects[i].collider;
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
				g_collisionManager.addColliderSphereQuery(&this->objects[i].sphereQuery);
			}
			break;
		case 3:
			if (g_frame) {
				*TickRest(&this->objects[i], 2) = 0.0f;   // the ground's friction is taken once a frame (Exec1Default)
			}
			this->objects[i].velocity.y = this->objects[i].velocity.y - this->objects[i].data.gravity * g_step;
			if (this->objects[i].velocity.y < -1.5f) {
				this->objects[i].velocity.y = -1.5f;
			}
			this->objects[i].position.x = this->objects[i].velocity.x * g_step + this->objects[i].position.x;
			this->objects[i].position.y = this->objects[i].velocity.y * g_step + this->objects[i].position.y;
			this->objects[i].position.z = this->objects[i].velocity.z * g_step + this->objects[i].position.z;
			if (this->objects[i].trailEffectHandle != -1) {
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
			// at rest by how far it moved: the limits are a frame's
			if (FAbs(this->objects[i].previous.x - this->objects[i].position.x) <= 0.1f * g_step
				&& FAbs(this->objects[i].previous.y - this->objects[i].position.y) <= 0.005f * g_step
				&& FAbs(this->objects[i].previous.z - this->objects[i].position.z) <= 0.1f * g_step
				&& (this->objects[i].flags & 0x40000000)) {
				this->objects[i].velocity.x = 0.0f;
				this->objects[i].velocity.y = 0.0f;
				this->objects[i].velocity.z = 0.0f;
				if (!(this->objects[i].data.flags & 0x20000000) && !(this->objects[i].data.flags & 0x40000000)) {
					this->objects[i].state = 8;
				} else {
					this->objects[i].state = 1;
				}
				this->objects[i].flags &= 0xBFFFFFFF;
				if (g_stageObjectRng.get() > 0.5f) {
					forward.x = -1.0f;
					this->objects[i].spinSpeed = -5.0f;
				} else {
					this->objects[i].spinSpeed = 5.0f;
				}
				PushMatrix();
				RotateCoord(this->objects[i].angles, 0);
				TransformVertex(&forward.x, &forward.x);
				PopMatrix();
				this->objects[i].velocity.x = forward.x * 0.1f;
				this->objects[i].velocity.z = forward.z * 0.1f;
				if (this->objects[i].trailEffectHandle != -1) {
					CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (effects != NULL) {
						effects->StopEmission(this->objects[i].trailEffectHandle);
						this->objects[i].trailEffectHandle = -1;
					}
				}
			}
			if (this->objects[i].tiltsLeft_MAYBE > 1) {
				this->objects[i].angles[0] = AddTurn(this->objects[i].angles[0], TickWhole(TickRest(&this->objects[i], 0), 0x1C71));
			} else {
				this->objects[i].angles[0] = AddTurn(this->objects[i].angles[0], TickWhole(TickRest(&this->objects[i], 0), 0xE38));
			}
			// the tilts are counted by the frames the angle is past the tilt
			if (g_frame && this->objects[i].angles[0] >= (int)(this->objects[i].data.tiltAngle * 182.04445f)) {
				this->objects[i].tiltsLeft_MAYBE--;
				if (this->objects[i].tiltsLeft_MAYBE <= 0) {
					this->objects[i].flags |= 0x40000000;
					this->objects[i].angles[0] = (int)(this->objects[i].data.tiltAngle * 182.04445f);
				}
			}
			this->objects[i].previous.x = this->objects[i].position.x;
			this->objects[i].previous.y = this->objects[i].position.y;
			this->objects[i].previous.z = this->objects[i].position.z;
			g_collisionManager.makeAABB(&this->objects[i].query.bounds, &this->objects[i].previous, 1, this->objects[i].collider.parts->sphere.w);
			g_collisionManager.SphereColliderBounds(&this->objects[i].collider);
			this->objects[i].collider.parts->sphere.x = this->objects[i].previous.x;
			this->objects[i].collider.parts->sphere.y = this->objects[i].previous.y;
			this->objects[i].collider.parts->sphere.z = this->objects[i].previous.z;
			this->objects[i].collider.parts->offset = this->objects[i].velocity;
			g_collisionManager.addColliderSphereQuery(&this->objects[i].sphereQuery);
			g_collisionManager.addQuery(&this->objects[i].query, -1);
			break;
		case 8:
			this->objects[i].position.x = this->objects[i].velocity.x * g_step + this->objects[i].position.x;
			this->objects[i].position.z = this->objects[i].velocity.z * g_step + this->objects[i].position.z;
			this->objects[i].spinAngle_MAYBE += TickWhole(TickRest(&this->objects[i], 1), this->objects[i].spinSpeed * 182.04445f);
			this->objects[i].velocity.x = this->objects[i].velocity.x - this->objects[i].velocity.x * TickApproach(0.01f);
			this->objects[i].velocity.z = this->objects[i].velocity.z - this->objects[i].velocity.z * TickApproach(0.01f);
			this->objects[i].spinSpeed = this->objects[i].spinSpeed - this->objects[i].spinSpeed * TickApproach(0.01f);
			if (FAbs(this->objects[i].velocity.x) <= 0.02f && FAbs(this->objects[i].velocity.z) <= 0.02f) {
				this->objects[i].velocity.x = 0.0f;
				this->objects[i].velocity.y = 0.0f;
				this->objects[i].velocity.z = 0.0f;
				this->objects[i].state = 1;
			}
			this->objects[i].previous.x = this->objects[i].position.x;
			this->objects[i].previous.y = this->objects[i].position.y;
			this->objects[i].previous.z = this->objects[i].position.z;
			g_collisionManager.makeAABB(&this->objects[i].query.bounds, &this->objects[i].previous, 1, this->objects[i].collider.parts->sphere.w);
			g_collisionManager.SphereColliderBounds(&this->objects[i].collider);
			this->objects[i].collider.parts->sphere.x = this->objects[i].previous.x;
			this->objects[i].collider.parts->sphere.y = this->objects[i].previous.y;
			this->objects[i].collider.parts->sphere.z = this->objects[i].previous.z;
			this->objects[i].collider.parts->offset = this->objects[i].velocity;
			g_collisionManager.addColliderSphereQuery(&this->objects[i].sphereQuery);
			g_collisionManager.addQuery(&this->objects[i].query, -1);
			break;
		case 5:
			if (this->objects[i].flags & 0x8000000) {
				this->objects[i].regionHandle = g_stageRegions.FindRegion(&this->objects[i].position, this->objects[i].regionHandle);
				this->objects[i].regionValue = g_stageRegions.GetRegionValue(&this->objects[i].position, this->objects[i].regionHandle);
				this->objects[i].state = 3;
			}
			break;
		}
	}
}

// Address: 0x000AC0B0
// Status: matching
// Quality: stand-in (flat views of the object hit and the normal)
// Lets the sparks react to what they touched. The first contact of a spark
// that rests (state 1) or flies (states 3 and 8) gives it its speed from the
// hit and sets it flying; in flight the stage triangles it hit push it out
// and bounce it. Reads through contact->tri and hit->normal.x instead of the
// flat names give the same code with base and index swapped at every objects[i].
void CSparks::Exec1Default() {
	void * found;
	for (UINT i = 0; i < this->count; i++) {
		if (this->objects[i].data.flags & 0x10000000) {
			// whether the frame's draws saw it (a tick's draw may be skipped)
			if (g_frame && g_drawFollows) {
				if (this->objects[i].state == 3 && this->objects[i].drawn_MAYBE == 0) {
					this->objects[i].state = 10;
				}
				this->objects[i].drawn_MAYBE = 0;
				this->objects[i].regionVisible = 0;
			}
		} else {
			switch (this->objects[i].state) {
			case 3:
			case 8: {
				// a player's touch throws it again (with its sound) once a frame; the stage is met every tick
				ColliderResult * hit = g_frame ? (ColliderResult *)this->objects[i].sphereQuery.results : NULL;
				while (hit != NULL) {
					if (hit->otherType == 0 || hit->otherType == 1) {
						float n = vNorm(&hit->otherOffset);
						if (n > 0.01f) {
							if (*(int *)&hit->normalX != 0xFFC00000) {
								this->objects[i].velocity.x = n * hit->normalX * -2.0f;
								if (this->objects[i].velocity.x >= 1.7f) {
									this->objects[i].velocity.x = 1.7f;
								}
							}
							if (*(int *)&hit->normalY != 0xFFC00000) {
								if (!(this->objects[i].data.flags & 0xC0000000)) {
									this->objects[i].velocity.y = n * 0.5f;
									this->objects[i].tiltsLeft_MAYBE = 2;
								} else {
									this->objects[i].velocity.y = n * 0.7f;
									this->objects[i].tiltsLeft_MAYBE = rint(this->objects[i].velocity.y / this->objects[i].data.gravity * 0.25f);
								}
								if (this->objects[i].velocity.y >= 1.5f) {
									this->objects[i].velocity.y = 1.5f;
								}
							}
							if (*(int *)&hit->normalZ != 0xFFC00000) {
								this->objects[i].velocity.z = n * hit->normalZ * -2.0f;
								if (this->objects[i].velocity.z >= 1.7f) {
									this->objects[i].velocity.z = 1.7f;
								}
							}
							this->objects[i].flags &= 0xBFFFFFFF;
							this->objects[i].hitSpeed_MAYBE = n * 0.7f;
							if (!(this->objects[i].data.flags & 0x20000000)) {
								this->objects[i].angles[1] = ATan(-hit->normalX, -hit->normalZ);
							}
							this->objects[i].spinAngle_MAYBE = 0;
							this->objects[i].state = 3;
							this->objects[i].flags |= 0x10000000;
							if (this->objects[i].data.soundCue != -1) {
								this->objects[i].soundHandle = PlayObjectSound(this->objects[i].fileIndex, 0, this->objects[i].data.soundCue, &this->objects[i].position, this->objects[i].soundHandle);
							}
						}
						break;
					}
					hit = hit->next;
				}
				this->objects[i].flags &= 0xEFFFFFFF;
				if (this->objects[i].query.results.stageResultCnt > 0 || this->objects[i].query.results.objectResultCnt > 0) {
					if (g_collisionManager.TraceSphere(&this->objects[i].query.results, &this->objects[i].previous, this->objects[i].collider.parts->sphere.w, &this->objects[i].traceHits, 0xFFFF, -1)) {
						CollisionPlane plane;
						if (PickContact(&this->objects[i].traceHits, &found)) {
							SegmentObjectHit * contact = (SegmentObjectHit *)found;
							D3DVECTOR in;
							D3DVECTOR out;
							MakePlane((float *)&plane, (float *)&contact->vertices[0], (float *)&contact->vertices[1], (float *)&contact->vertices[2]);
							if (vDot(&plane.normal, &this->objects[i].velocity) < 0.0f) {
								in.x = this->objects[i].velocity.x + contact->point.x;
								in.y = this->objects[i].velocity.y + contact->point.y;
								in.z = this->objects[i].velocity.z + contact->point.z;
								DistanceToPlane((float *)&out, (float *)&in, (float *)&plane);
								this->objects[i].velocity.x = ((out.x - in.x) + (out.x - in.x) + in.x) - contact->point.x;
								if (this->objects[i].state == 3) {
									this->objects[i].velocity.y = ((out.y - in.y) * (2.0f - this->objects[i].data.gravity * 5.0f) + in.y) - contact->point.y;
								}
								this->objects[i].velocity.z = ((out.z - in.z) + (out.z - in.z) + in.z) - contact->point.z;
							}
							this->objects[i].position.x = contact->offset.x + this->objects[i].position.x;
							if (this->objects[i].state == 3) {
								this->objects[i].position.y = contact->offset.y + this->objects[i].position.y;
							}
							this->objects[i].position.z = contact->offset.z + this->objects[i].position.z;
						} else {
							SegmentStageHit * contact = (SegmentStageHit *)found;
							D3DVECTOR in;
							D3DVECTOR out;
							MakePlane((float *)&plane, (float *)&contact->vertices[0], (float *)&contact->vertices[1], (float *)&contact->vertices[2]);
							if (vDot(&plane.normal, &this->objects[i].velocity) < 0.0f) {
								in.x = this->objects[i].velocity.x + contact->point.x;
								in.y = this->objects[i].velocity.y + contact->point.y;
								in.z = this->objects[i].velocity.z + contact->point.z;
								DistanceToPlane((float *)&out, (float *)&in, (float *)&plane);
								this->objects[i].velocity.x = ((out.x - in.x) + (out.x - in.x) + in.x) - contact->point.x;
								if (this->objects[i].state == 3) {
									this->objects[i].velocity.y = ((out.y - in.y) * (2.0f - this->objects[i].data.gravity * 5.0f) + in.y) - contact->point.y;
								}
								this->objects[i].velocity.z = ((out.z - in.z) + (out.z - in.z) + in.z) - contact->point.z;
							}
							this->objects[i].position.x = contact->offset.x + this->objects[i].position.x;
							if (this->objects[i].state == 3) {
								this->objects[i].position.y = contact->offset.y + this->objects[i].position.y;
							}
							this->objects[i].position.z = contact->offset.z + this->objects[i].position.z;
						}
						// the friction of a frame on the ground: on the frame's first tick that touches
						if (this->objects[i].state == 3 && (g_step == 1.0f || *TickRest(&this->objects[i], 2) == 0.0f)) {
							*TickRest(&this->objects[i], 2) = 1.0f;
							this->objects[i].velocity.x = this->objects[i].velocity.x - this->objects[i].data.friction * this->objects[i].velocity.x;
							this->objects[i].velocity.z = this->objects[i].velocity.z - this->objects[i].data.friction * this->objects[i].velocity.z;
						}
					}
				}
				this->objects[i].sphereCenter_MAYBE = this->objects[i].previous;
				break;
			}
			case 1: {
				if (g_frame && this->objects[i].regionVisible != 0 && this->objects[i].visibility != 2 && this->objects[i].visibility != 3) {
					ColliderResult * hit = this->objects[i].sphereQuery.results;
					while (hit != NULL) {
						if (hit->otherType == 0 || hit->otherType == 1) {
							float n = vNorm(&hit->otherOffset);
							if (n > 0.01f) {
								if (*(int *)&hit->normalX != 0xFFC00000) {
									this->objects[i].velocity.x = n * hit->normalX * -2.0f;
									if (this->objects[i].velocity.x >= 1.7f) {
										this->objects[i].velocity.x = 1.7f;
									}
								}
								if (*(int *)&hit->normalY != 0xFFC00000) {
									if (!(this->objects[i].data.flags & 0xC0000000)) {
										this->objects[i].velocity.y = n * 0.5f;
										this->objects[i].tiltsLeft_MAYBE = 1;
									} else {
										this->objects[i].velocity.y = n;
										this->objects[i].tiltsLeft_MAYBE = rint(this->objects[i].velocity.y / this->objects[i].data.gravity * 0.25f);
									}
									if (this->objects[i].velocity.y >= 1.5f) {
										this->objects[i].velocity.y = 1.5f;
									}
								}
								if (*(int *)&hit->normalZ != 0xFFC00000) {
									this->objects[i].velocity.z = n * hit->normalZ * -2.0f;
									if (this->objects[i].velocity.z >= 1.7f) {
										this->objects[i].velocity.z = 1.7f;
									}
								}
								this->objects[i].hitSpeed_MAYBE = n * 0.7f;
								if (!(this->objects[i].data.flags & 0x20000000)) {
									this->objects[i].angles[1] = ATan(-hit->normalX, -hit->normalZ);
								}
								this->objects[i].spinAngle_MAYBE = 0;
								this->objects[i].flags &= 0xBFFFFFFF;
								this->objects[i].flags |= 0x10000000;
								this->objects[i].state = 3;
								if (!(this->objects[i].flags & 0x20000000) && this->objects[i].data.trailEffect != -1) {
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
									this->objects[i].flags |= 0x20000000;
								}
								if (this->objects[i].data.soundCue != -1) {
									this->objects[i].soundHandle = PlayObjectSound(this->objects[i].fileIndex, 0, this->objects[i].data.soundCue, &this->objects[i].position, this->objects[i].soundHandle);
								}
							}
							break;
						}
						hit = hit->next;
					}
				}
				break;
			}
			}
			if (g_frame && g_drawFollows) {
				this->objects[i].regionVisible = 0;
				this->objects[i].drawn_MAYBE = 0;
				this->objects[i].inView_MAYBE = 0;
			}
		}
	}
}

// Address: 0x000AC950
// Status: matching
// Draws the sparks that are in sight. Phase 1 draws them, phase 2 stores
// their matrix and depth, phase 3 draws the stored ones with a fixed matrix.
void CSparks::DrawListDefault(unsigned phase) {
	for (UINT i = 0; i < this->count; i++) {
		if (this->objects[i].regionHandle != -1 && g_stageRegions.IsRegionMarked(this->objects[i].regionHandle) != 0) {
			this->objects[i].regionVisible = 1;
			switch (phase) {
			case 3:
				if (this->objects[i].state != 5 && this->objects[i].state != 10 && this->objects[i].visibility != 2 && this->objects[i].visibility != 3 && this->objects[i].model != NULL) {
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
				switch (this->objects[i].state) {
				case 5:
					this->objects[i].drawn_MAYBE = 1;
					break;
				case 10:
					break;
				default:
					PushMatrix();
					SetTranslateTransformedCoord(&this->objects[i].position.x);
					if (!(this->objects[i].data.flags & 0x20000000)) {
						RotateCoord(this->objects[i].placement.angles, 0);
					}
					RotateCoord(this->objects[i].angles, 0);
					ScaleCoord(this->objects[i].scale);
					StoreMatrix(this->objects[i].matrix);
					this->objects[i].visibility = TestModelVisible(this->objects[i].model, &this->objects[i].depth);
					if (this->objects[i].data.flags & 0x10000000) {
						if (this->objects[i].state != 3 || this->objects[i].visibility == 0 || this->objects[i].visibility == 1) {
							this->objects[i].drawn_MAYBE = 1;
						}
					} else if (this->objects[i].visibility != 2 && this->objects[i].visibility != 3) {
						this->objects[i].inView_MAYBE = 1;
					}
					PopMatrix();
					this->m_fZ = this->objects[i].depth;
					break;
				}
				break;
			case 1:
				switch (this->objects[i].state) {
				case 5:
					this->objects[i].drawn_MAYBE = 1;
					break;
				case 10:
					break;
				default:
					PushMatrix();
					SetTranslateTransformedCoord(&this->objects[i].position.x);
					if (!(this->objects[i].data.flags & 0x20000000)) {
						RotateCoord(this->objects[i].placement.angles, 0);
					}
					RotateCoord(this->objects[i].angles, 0);
					ScaleCoord(this->objects[i].scale);
					this->objects[i].visibility = TestModelVisible(this->objects[i].model, &this->objects[i].depth);
					if (this->objects[i].data.flags & 0x10000000) {
						if (this->objects[i].state != 3 || this->objects[i].visibility == 0 || this->objects[i].visibility == 1) {
							this->objects[i].drawn_MAYBE = 1;
						}
					} else if (this->objects[i].visibility != 2 && this->objects[i].visibility != 3) {
						this->objects[i].inView_MAYBE = 1;
					}
					if ((this->objects[i].drawn_MAYBE != 0 || this->objects[i].inView_MAYBE != 0) && this->objects[i].model != NULL) {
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
					PopMatrix();
					break;
				}
				break;
			}
		}
	}
}

// Address: 0x000ACCE0
// Status: matching
// Sets or clears the bits of mask in the flags of an object: which is 1 for
// the object's own flags, anything else for the flags of its data record.
void CSparks::SetObjectFlags(UINT index, UINT which, UINT mask, BOOL set) {
	if (set) {
		switch (which) {
		case 1:
			this->objects[index].flags |= mask;
			break;
		default:
			this->objects[index].data.flags |= mask;
			break;
		}
	} else {
		switch (which) {
		case 1:
			this->objects[index].flags &= ~mask;
			break;
		default:
			this->objects[index].data.flags &= ~mask;
			break;
		}
	}
}

// Address: 0x000ACD40
// Status: matching
// Throws the object: sets its velocity from a direction.
void CSparks::ThrowObject(UINT index, UINT unused, D3DVECTOR * direction) {
	this->objects[index].velocity.x = direction->x * 0.8f;
	this->objects[index].velocity.y = direction->y * 0.6f;
	this->objects[index].velocity.z = direction->z * 0.8f;
}

// Address: 0x000ACD90
// Status: matching
// CSparks::`scalar_deleting_destructor', generated with the vtable by the
// constructor.

// Slot 15 of CSparks: folded with the identical body of CFallingStageObjects
// (see FallingStageObjectsExec.cpp).
inline void CSparks::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x0018AFA0
// Status: matching
// Symbol: _$E1
// Address: 0x00257C80
FRNG g_stageObjectRng;
