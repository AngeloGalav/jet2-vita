/* JSRF Decompilation: JSRF/Stage/FallingStageObjectsExec.cpp
Object 0x000A8740-0x000AA17F: the CPlayer helpers
CreateObjectSets and ReleaseObjectSets and the stage object class CFallingStageObjects.

Order. Exec0Default is defined behind the destructor and ahead of the helpers
it calls, so it waits and comes out last, behind the scalar deleting
destructor (which waits for the destructor).
*/

#include <string.h>
#include "../Core/TickRate.hpp"
#include "../Effect/CShards.hpp"
#include "CStageRegions.hpp"
#include "../Files/Files.hpp"
#include "../../MUSASHI/MMath.hpp"

// The curves' points, which MakeCubicCurve needs 16-byte aligned (CurveBase::InitKeys refuses a table that is not).
// VC7 ignores __declspec(align) on a variable but keeps it on a type, so each table is the one member of an aligned
// union. Jet2's jump curve and spare blend curve (data_00215790.cpp) are float tables of their own, aligned to 4:
// CreateObjectSets copies each to an aligned table here (they were inside the default stats, aligned by chance).
union __declspec(align(16)) BlendCurvePoints { float points[11][4]; };
union __declspec(align(16)) JumpCurvePoints { float points[13][4]; };
extern BlendCurvePoints g_blendCurvePointsAligned;
static JumpCurvePoints s_jumpCurvePointsAligned;
static BlendCurvePoints s_spareBlendCurvePointsAligned;

// Slots 4 to 6 of CFallingStageObjects: not in this object's code; the linker folded
// the bodies with the identical ones of the other event slots at 0x000AECC0,
// 0x000AEE80 and 0x000AE660. The draw one runs only without the action of
// eACTID 0xEB or while its member 0xA4 is set.
void CFallingStageObjects::Exec0Event() {
	this->Exec0Default();
}

void CFallingStageObjects::Exec1Event() {
	this->Exec1Default();
}

void CFallingStageObjects::DrawListEvent(unsigned phase) {
	CStageObjectManager * action = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (action == NULL || action->ready_MAYBE != 0) {
		this->DrawListDefault(phase);
	}
}

// Address: 0x000A8740
// Status: matching
// Makes the three curves of the player (13, 11 and 11 points).
void CPlayer::CreateObjectSets() {
	this->jumpCurveCount = 13;
	memcpy(s_jumpCurvePointsAligned.points, g_jumpCurvePoints, sizeof(s_jumpCurvePointsAligned.points));
	MakeCubicCurve(s_jumpCurvePointsAligned.points, 16, 13, &this->jumpCurve);
	this->spareBlendCurveCount_MAYBE = 11;
	memcpy(s_spareBlendCurvePointsAligned.points, g_spareBlendCurvePoints_MAYBE, sizeof(s_spareBlendCurvePointsAligned.points));
	MakeCubicCurve(s_spareBlendCurvePointsAligned.points, 16, 11, &this->spareBlendCurve_MAYBE);
	this->blendCurveCount = 11;
	MakeCubicCurve(g_blendCurvePointsAligned.points, 16, 11, &this->blendCurve);
}

// Address: 0x000A87A0
// Status: matching
// Releases the three curves until their reference counts reach zero.
void CPlayer::ReleaseObjectSets() {
	while (this->jumpCurve->Release() != 0) {
	}
	while (this->spareBlendCurve_MAYBE->Release() != 0) {
	}
	while (this->blendCurve->Release() != 0) {
	}
}

// Address: 0x000A87E0
// Status: matching
// Quality: stand-in (local copies of this and of the arguments, which emit no code, order the stores)
// Local copies of this and of the arguments the body uses set the [induction + array] order of the
// zero-angle stores: the copies change the numbering the optimizer orders those operands by, and emit
// no code of their own. Which arguments need a copy differs between the three sibling constructors.
CFallingStageObjects::CFallingStageObjects(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, StageObjectPlacement * placements, UINT count)
	: CActBase(lpParent, ActID, Flags) {
	CFallingStageObjects * self = this;
	StageObjectPlacement * list = placements;
	UINT total = count;
	if (list == NULL) {
		self->SetDelete(self);
		self->SetDeleteChild(self->m_lpChild);
	} else {
		self->count = total;
		self->objects = NULL;
		self->objects = (FallingObject *)operator new(total * sizeof(FallingObject));
		if (self->objects == NULL) {
			self->SetDelete(self);
			self->SetDeleteChild(self->m_lpChild);
		} else {
			memset(self->objects, 0, total * sizeof(FallingObject));
			for (UINT i = 0; i < total; i++) {
				self->objects[i].placement = list[i];
				UINT file = list[i].id >> 10;
				if (file < 5) {
					self->objects[i].fileIndex = file + 1;
				} else {
					self->objects[i].fileIndex = 0;
				}
				UINT entry = list[i].id - (file << 10);
				FallingObjectRecord * table = (FallingObjectRecord *)FileGet(eFILETYPE_STAGEOBJ, self->objects[i].fileIndex, 5, 0);
				self->objects[i].data = table[entry];
				self->objects[i].model = NULL;
				self->objects[i].collider.parts = NULL;
				self->objects[i].regionHandle = -1;
				self->objects[i].regionValue = 0.0f;
				self->objects[i].regionVisible = 0;
				self->objects[i].drawn_MAYBE = 1;
				self->objects[i].inView_MAYBE = 1;
				self->objects[i].soundHandle = -1;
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
				self->objects[i].frames_MAYBE = 0;
				self->objects[i].flags = 0;
				self->objects[i].alpha = 0xFF;
				self->objects[i].radius = 0.0f;
				self->objects[i].model = (Progress *)FileGet(eFILETYPE_STAGEOBJ, self->objects[i].fileIndex, 2, self->objects[i].data.modelKey);
				if (self->objects[i].model == NULL) {
					self->SetDelete(self);
					self->SetDeleteChild(self->m_lpChild);
					break;
				}
				self->objects[i].radius = self->objects[i].data.radiusScale * self->objects[i].placement.scale[0];
				self->objects[i].collider.parts = (ColliderSpherePart *)operator new(sizeof(ColliderSpherePart));
				self->objects[i].collider.parts->type = 3;
				self->objects[i].collider.parts->subtype = 0;
				self->objects[i].collider.parts->sphere.w = self->objects[i].radius;
				self->objects[i].collider.partCnt = 1;
				if (self->objects[i].data.collisionKey != -1) {
					self->objects[i].collisionFile = (CollisionTreeNode *)FileGet(eFILETYPE_STAGEOBJ, self->objects[i].fileIndex, 4, self->objects[i].data.collisionKey);
					self->objects[i].collisionObject = g_collisionManager.MakeObject(self->objects[i].collisionFile, -1);
					self->objects[i].collisionEntry.collision = self->objects[i].collisionObject;
				}
			}
		}
	}
}

// Address: 0x000A8B50
// Status: matching
CFallingStageObjects::~CFallingStageObjects() {
	if (this->objects != NULL) {
		for (UINT i = 0; i < this->count; i++) {
			if (this->objects[i].collider.parts != NULL) {
				delete this->objects[i].collider.parts;
			}
			if (this->objects[i].data.collisionKey != -1) {
				g_collisionManager.RemoveNode(this->objects[i].collisionObject);
			}
		}
		delete this->objects;
	}
}

// Address: 0x000A9830
// Status: matching
// Moves the objects: sets them up in state 0, lets them fall and bounce in
// state 3 (rotating them with their speed) until they stop, and queues
// their collision queries.
void CFallingStageObjects::Exec0Default() {
	for (UINT i = 0; i < this->count; i++) {
		switch (this->objects[i].state) {
		case 0:
			this->objects[i].state = (this->objects[i].data.flags & 0x8000000) ? 5 : 1;
			for (int j = 0; j < 3; j++) {
				this->objects[i].angles[j] = 0;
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
			if (this->objects[i].data.flags & 0x1000000) {
				this->objects[i].previous.y = this->objects[i].radius + this->objects[i].previous.y;
				this->objects[i].sphereCenter_MAYBE.y = this->objects[i].radius + this->objects[i].sphereCenter_MAYBE.y;
			}
			this->objects[i].velocity.x = 0.0f;
			this->objects[i].velocity.y = 0.0f;
			this->objects[i].velocity.z = 0.0f;
			this->objects[i].alpha = 0xFF;
			this->objects[i].frames_MAYBE = 0;
			this->objects[i].visibility = 0;
			this->objects[i].query.mask = 0xF;
			this->objects[i].depth = 0.0f;
			if (this->objects[i].collider.parts != NULL) {
				g_collisionManager.SphereColliderBounds(&this->objects[i].collider);
				this->objects[i].collider.parts->sphere.x = this->objects[i].previous.x;
				this->objects[i].collider.parts->sphere.y = this->objects[i].previous.y;
				this->objects[i].collider.parts->sphere.z = this->objects[i].previous.z;
				this->objects[i].collider.parts->offset = this->objects[i].velocity;
				this->objects[i].sphereQuery.mask2 = 3;
				this->objects[i].sphereQuery.mask1 = 0x800;
				this->objects[i].sphereQuery.collider = &this->objects[i].collider;
				g_collisionManager.addColliderSphereQuery(&this->objects[i].sphereQuery);
			}
			if (this->objects[i].data.collisionKey != -1) {
				PushMatrix();
				IdentityMatrix();
				SetTranslateTransformedCoord(&this->objects[i].position.x);
				RotateCoord(this->objects[i].placement.angles, 0);
				RotateCoord(this->objects[i].angles, 0);
				ScaleCoord(this->objects[i].scale);
				g_collisionManager.PoseObject(this->objects[i].collisionObject);
				g_collisionManager.PoseObject(this->objects[i].collisionObject);
				PopMatrix();
			}
			this->objects[i].regionHandle = g_stageRegions.FindRegion(&this->objects[i].position, this->objects[i].regionHandle);
			this->objects[i].regionValue = g_stageRegions.GetRegionValue(&this->objects[i].position, this->objects[i].regionHandle);
			break;
		case 1:
			if (this->objects[i].regionVisible != 0 && this->objects[i].inView_MAYBE != 0) {
				g_collisionManager.SphereColliderBounds(&this->objects[i].collider);
				g_collisionManager.addColliderSphereQuery(&this->objects[i].sphereQuery);
				if (this->objects[i].data.collisionKey != -1) {
					g_collisionManager.registerObjectCollisions(&this->objects[i].collisionEntry);
				}
			}
			break;
		case 3: {
			this->objects[i].velocity.y = this->objects[i].velocity.y - this->objects[i].data.gravity;
			float limit = -this->objects[i].radius;
			if (this->objects[i].velocity.y < limit) {
				this->objects[i].velocity.y = limit;
			}
			float oldY = this->objects[i].position.y;
			this->objects[i].position.x = this->objects[i].velocity.x + this->objects[i].position.x;
			this->objects[i].position.y = this->objects[i].velocity.y + this->objects[i].position.y;
			this->objects[i].position.z = this->objects[i].velocity.z + this->objects[i].position.z;
			if (FAbs(this->objects[i].previous.x - this->objects[i].position.x) <= 0.001f
				&& FAbs(this->objects[i].previous.y - this->objects[i].position.y) <= 0.001f
				&& FAbs(this->objects[i].previous.z - this->objects[i].position.z) <= 0.001f
				&& (this->objects[i].flags & 0x80000000)) {
				this->objects[i].position.y = oldY;
				this->objects[i].velocity.x = 0.0f;
				this->objects[i].velocity.y = 0.0f;
				this->objects[i].velocity.z = 0.0f;
				this->objects[i].state = 1;
			} else {
				if (!(this->objects[i].data.flags & 0x4000000)) {
					if (FAbs(this->objects[i].velocity.z) >= this->objects[i].data.rollThresholdZ) {
						float turn = rint(this->objects[i].velocity.z) * 5.0f;
						this->objects[i].angles[0] = AddTurn(this->objects[i].angles[0], (int)(turn * 182.04445f));
						this->objects[i].flags &= 0x7FFFFFFF;
					} else if (!(this->objects[i].flags & 0x80000000)) {
						if (this->objects[i].velocity.z > 0.0f) {
							this->objects[i].angles[0] = AddTurn(this->objects[i].angles[0], 0x38E);
						} else {
							this->objects[i].angles[0] = AddTurn(this->objects[i].angles[0], -0x38E);
						}
					}
					if (FAbs(this->objects[i].velocity.x) >= this->objects[i].data.rollThresholdX) {
						float turn = rint(this->objects[i].velocity.x) * -5.0f;
						this->objects[i].angles[2] = AddTurn(this->objects[i].angles[2], (int)(turn * 182.04445f));
						this->objects[i].flags &= 0x7FFFFFFF;
					} else if (!(this->objects[i].flags & 0x80000000)) {
						if (this->objects[i].velocity.x > 0.0f) {
							this->objects[i].angles[2] = AddTurn(this->objects[i].angles[2], -0x38E);
						} else {
							this->objects[i].angles[2] = AddTurn(this->objects[i].angles[2], 0x38E);
						}
					}
				}
				if (this->CheckAtRest(i) == 1) {
					this->objects[i].flags |= 0x80000000;
				}
				this->objects[i].previous.x = this->objects[i].position.x;
				this->objects[i].previous.y = this->objects[i].position.y;
				if (this->objects[i].data.flags & 0x1000000) {
					this->objects[i].previous.y = this->objects[i].radius + this->objects[i].previous.y;
				}
				this->objects[i].previous.z = this->objects[i].position.z;
				if (!(this->objects[i].data.flags & 0x8000000)) {
					g_collisionManager.makeAABB(&this->objects[i].query.bounds, &this->objects[i].previous, 1, this->objects[i].collider.parts->sphere.w);
					this->objects[i].collider.parts->sphere.x = this->objects[i].previous.x;
					this->objects[i].collider.parts->sphere.y = this->objects[i].previous.y;
					this->objects[i].collider.parts->sphere.z = this->objects[i].previous.z;
					this->objects[i].collider.parts->offset = this->objects[i].velocity;
					g_collisionManager.makeAABB(&this->objects[i].query.bounds, &this->objects[i].previous, 1, this->objects[i].collider.parts->sphere.w);
					g_collisionManager.SphereColliderBounds(&this->objects[i].collider);
					g_collisionManager.addColliderSphereQuery(&this->objects[i].sphereQuery);
					g_collisionManager.addQuery(&this->objects[i].query, -1);
					if (this->objects[i].data.collisionKey != -1) {
						PushMatrix();
						IdentityMatrix();
						SetTranslateTransformedCoord(&this->objects[i].position.x);
						RotateCoord(this->objects[i].placement.angles, 0);
						RotateCoord(this->objects[i].angles, 0);
						ScaleCoord(this->objects[i].scale);
						g_collisionManager.PoseObject(this->objects[i].collisionObject);
						PopMatrix();
						g_collisionManager.registerObjectCollisions(&this->objects[i].collisionEntry);
					}
				}
			}
			break;
		}
		case 5:
			if (this->objects[i].flags & 0x20000000) {
				this->objects[i].regionHandle = g_stageRegions.FindRegion(&this->objects[i].position, this->objects[i].regionHandle);
				this->objects[i].regionValue = g_stageRegions.GetRegionValue(&this->objects[i].position, this->objects[i].regionHandle);
				this->objects[i].state = 3;
			}
			break;
		}
	}
}

// Address: 0x000A8C00
// Status: matching
void CFallingStageObjects::Exec1Default() {
	void * found;
	for (UINT i = 0; i < this->count; i++) {
		if (this->objects[i].data.flags & 0x8000000) {
			if (this->objects[i].state == 3 && this->objects[i].drawn_MAYBE == 0) {
				this->objects[i].state = 10;
			}
			if (g_drawFollows) {
				this->objects[i].drawn_MAYBE = 0;
				this->objects[i].regionVisible = 0;
			}
		} else {
			switch (this->objects[i].state) {
			case 1:
				if (this->objects[i].regionVisible != 0 && this->objects[i].inView_MAYBE != 0) {
					ColliderResult * hit = this->objects[i].sphereQuery.results;
					while (hit != NULL) {
						if (hit->otherType == 0 || hit->otherType == 1) {
							float n = vNorm(&hit->otherOffset);
							if (*(int *)&hit->normal.x != 0xFFC00000) {
								this->objects[i].velocity.x = n * hit->normal.x * -2.5f;
								if (this->objects[i].velocity.x >= 1.7f) {
									this->objects[i].velocity.x = 1.7f;
								}
							}
							if (!(this->objects[i].data.flags & 0x2000000) && *(int *)&hit->normal.y != 0xFFC00000) {
								this->objects[i].velocity.y = n;
								if (this->objects[i].velocity.y >= 2.0f) {
									this->objects[i].velocity.y = 2.0f;
								}
							}
							if (*(int *)&hit->normal.z != 0xFFC00000) {
								this->objects[i].velocity.z = n * hit->normal.z * -2.5f;
								if (this->objects[i].velocity.z >= 1.7f) {
									this->objects[i].velocity.z = 1.7f;
								}
							}
							this->objects[i].state = 3;
							if (this->objects[i].data.soundCue != -1) {
								this->objects[i].soundHandle = PlayObjectSound(this->objects[i].fileIndex, 0, this->objects[i].data.soundCue, &this->objects[i].position, this->objects[i].soundHandle);
							}
							break;
						}
						hit = hit->next;
					}
				}
				break;
			case 3: {
				ColliderResult * hit = this->objects[i].sphereQuery.results;
				while (hit != NULL) {
					if (hit->otherType == 0 || hit->otherType == 1) {
						float n = vNorm(&hit->otherOffset) * 0.7f;
						if (*(int *)&hit->normal.x != 0xFFC00000) {
							this->objects[i].velocity.x -= n * hit->normal.x + n * hit->normal.x;
							if (this->objects[i].velocity.x >= 1.7f) {
								this->objects[i].velocity.x = 1.7f;
							}
						}
						if (!(this->objects[i].data.flags & 0x2000000) && *(int *)&hit->normal.y != 0xFFC00000) {
							this->objects[i].velocity.y = n;
							if (this->objects[i].velocity.y >= 2.0f) {
								this->objects[i].velocity.y = 2.0f;
							}
						}
						if (*(int *)&hit->normal.z != 0xFFC00000) {
							this->objects[i].velocity.z -= n * hit->normal.z + n * hit->normal.z;
							if (this->objects[i].velocity.z >= 1.7f) {
								this->objects[i].velocity.z = 1.7f;
							}
						}
						if (this->objects[i].data.soundCue != -1) {
							this->objects[i].soundHandle = PlayObjectSound(this->objects[i].fileIndex, 0, this->objects[i].data.soundCue, &this->objects[i].position, this->objects[i].soundHandle);
						}
						this->objects[i].state = 3;
						break;
					}
					hit = hit->next;
				}
				if (this->objects[i].query.results.stageResultCnt > 0 || this->objects[i].query.results.objectResultCnt > 0) {
					if (g_collisionManager.TraceSphere(&this->objects[i].query.results, &this->objects[i].previous, this->objects[i].collider.parts->sphere.w, &this->objects[i].traceHits, 0xFFFF, -1)) {
						CollisionPlane plane;
						D3DVECTOR in;
						D3DVECTOR out;
						if (PickContact(&this->objects[i].traceHits, &found)) {
							SegmentObjectHit * contact = (SegmentObjectHit *)found;
							MakePlane((float *)&plane, (float *)&contact->vertices[0], (float *)&contact->vertices[1], (float *)&contact->vertices[2]);
							if (vDot(&plane.normal, &this->objects[i].velocity) < 0.0f) {
								in.x = this->objects[i].velocity.x + contact->tri.point.x;
								in.y = this->objects[i].velocity.y + contact->tri.point.y;
								in.z = this->objects[i].velocity.z + contact->tri.point.z;
								DistanceToPlane((float *)&out, (float *)&in, (float *)&plane);
								this->objects[i].velocity.x = ((out.x - in.x) + (out.x - in.x) + in.x) - contact->tri.point.x;
								this->objects[i].velocity.y = ((out.y - in.y) * (2.0f - this->objects[i].data.gravity) + in.y) - contact->tri.point.y;
								this->objects[i].velocity.z = ((out.z - in.z) + (out.z - in.z) + in.z) - contact->tri.point.z;
							}
							this->objects[i].position.x = contact->tri.offset.x + this->objects[i].position.x;
							this->objects[i].position.y = contact->tri.offset.y + this->objects[i].position.y;
							this->objects[i].position.z = contact->tri.offset.z + this->objects[i].position.z;
						} else {
							SegmentStageHit * contact = (SegmentStageHit *)found;
							MakePlane((float *)&plane, (float *)&contact->vertices[0], (float *)&contact->vertices[1], (float *)&contact->vertices[2]);
							if (vDot(&plane.normal, &this->objects[i].velocity) < 0.0f) {
								in.x = this->objects[i].velocity.x + contact->point.x;
								in.y = this->objects[i].velocity.y + contact->point.y;
								in.z = this->objects[i].velocity.z + contact->point.z;
								DistanceToPlane((float *)&out, (float *)&in, (float *)&plane);
								this->objects[i].velocity.x = ((out.x - in.x) + (out.x - in.x) + in.x) - contact->point.x;
								this->objects[i].velocity.y = ((out.y - in.y) * (2.0f - this->objects[i].data.gravity) + in.y) - contact->point.y;
								this->objects[i].velocity.z = ((out.z - in.z) + (out.z - in.z) + in.z) - contact->point.z;
							}
							this->objects[i].position.x = contact->offset.x + this->objects[i].position.x;
							this->objects[i].position.y = contact->offset.y + this->objects[i].position.y;
							this->objects[i].position.z = contact->offset.z + this->objects[i].position.z;
						}
						this->objects[i].velocity.x = this->objects[i].velocity.x - this->objects[i].data.friction * this->objects[i].velocity.x;
						this->objects[i].velocity.z = this->objects[i].velocity.z - this->objects[i].data.friction * this->objects[i].velocity.z;
					}
				}
				this->objects[i].sphereCenter_MAYBE = this->objects[i].previous;
				break;
			}
			}
			if (g_drawFollows) {
				this->objects[i].regionVisible = 0;
				this->objects[i].drawn_MAYBE = 0;
				this->objects[i].inView_MAYBE = 0;
			}
		}
	}
}

// Address: 0x000A9200
// Status: matching
// Draws the visible objects. Phase 1 draws and marks them for the next
// frame, phase 2 stores the matrix and the depth, phase 3 draws the stored
// ones with a fixed matrix.
void CFallingStageObjects::DrawListDefault(unsigned phase) {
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
				default: {
					PushMatrix();
					SetTranslateTransformedCoord(&this->objects[i].position.x);
					RotateCoord(this->objects[i].placement.angles, 0);
					RotateCoord(this->objects[i].angles, 0);
					ScaleCoord(this->objects[i].scale);
					StoreMatrix(this->objects[i].matrix);
					this->objects[i].visibility = TestModelVisible(this->objects[i].model, &this->objects[i].depth);
					if (this->objects[i].data.flags & 0x8000000) {
						if (this->objects[i].state != 3 || this->objects[i].visibility == 0 || this->objects[i].visibility == 1) {
							this->objects[i].drawn_MAYBE = 1;
						}
					} else if (this->objects[i].visibility != 2 && this->objects[i].visibility != 3) {
						this->objects[i].inView_MAYBE = 1;
					}
					PopMatrix();
					this->m_fZ = this->objects[i].depth;
								}
				}

				break;
			case 1:
				switch (this->objects[i].state) {
				case 5:
					this->objects[i].drawn_MAYBE = 1;
					break;
				case 10:
					break;
				default: {
					PushMatrix();
					SetTranslateTransformedCoord(&this->objects[i].position.x);
					RotateCoord(this->objects[i].placement.angles, 0);
					RotateCoord(this->objects[i].angles, 0);
					ScaleCoord(this->objects[i].scale);
					this->objects[i].visibility = TestModelVisible(this->objects[i].model, &this->objects[i].depth);
					if (this->objects[i].data.flags & 0x8000000) {
						if (this->objects[i].state == 3) {
							if (this->objects[i].visibility == 0 || this->objects[i].visibility == 1) {
								this->objects[i].drawn_MAYBE = 1;
								this->objects[i].inView_MAYBE = 1;
							}
						} else {
							this->objects[i].drawn_MAYBE = 1;
						}
					} else if (this->objects[i].visibility != 2 && this->objects[i].visibility != 3) {
						this->objects[i].inView_MAYBE = 1;
					}
					if (this->objects[i].inView_MAYBE == 1 && this->objects[i].model != NULL) {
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
								}
				}

				break;
			}
		}
	}
}

// Address: 0x000A95B0
// Status: matching
// Sets the stopped flag (bit 31) when one of the object's axes, turned by its
// rotation, points straight up or down, and returns whether it did.
BOOL CFallingStageObjects::CheckAtRest(UINT index) {
	CollisionPlane up;
	CollisionPlane axis;
	up.point.x = this->objects[index].position.x;
	up.point.y = this->objects[index].position.y;
	up.point.z = this->objects[index].position.z;
	up.normal.x = 0.0f;
	up.normal.y = 1.0f;
	up.normal.z = 0.0f;
	axis.point.x = this->objects[index].position.x;
	axis.point.y = this->objects[index].position.y;
	axis.point.z = this->objects[index].position.z;
	axis.normal.x = 0.0f;
	axis.normal.y = 0.0f;
	axis.normal.z = 0.0f;
	PushMatrix();
	RotateCoord(this->objects[index].angles, 0);
	axis.normal.x = 1.0f;
	axis.normal.y = 0.0f;
	axis.normal.z = 0.0f;
	TransformVertex(&axis.normal.x, &axis.normal.x);
	if (AreParallel((float *)&axis, (float *)&up) == 1) {
		this->objects[index].flags |= 0x80000000;
		PopMatrix();
		return TRUE;
	}
	axis.normal.x = 0.0f;
	axis.normal.y = 0.0f;
	axis.normal.z = 1.0f;
	TransformVertex(&axis.normal.x, &axis.normal.x);
	if (AreParallel((float *)&axis, (float *)&up) == 1) {
		this->objects[index].flags |= 0x80000000;
		PopMatrix();
		return TRUE;
	}
	axis.normal.x = 0.0f;
	axis.normal.y = 1.0f;
	axis.normal.z = 0.0f;
	TransformVertex(&axis.normal.x, &axis.normal.x);
	if (AreParallel((float *)&axis, (float *)&up) == 1) {
		this->objects[index].flags |= 0x80000000;
		PopMatrix();
		return TRUE;
	}
	PopMatrix();
	return FALSE;
}

// Address: 0x000A9760
// Status: matching
// Sets or clears the bits of mask in the flags of an object: which is 1 for
// the object's own flags, anything else for the flags of its data record.
void CFallingStageObjects::SetFlags(UINT index, UINT which, UINT mask, BOOL set) {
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

// Address: 0x000A97C0
// Status: matching
// Throws the object: sets its velocity from a direction.
void CFallingStageObjects::Throw(UINT index, UINT unused, D3DVECTOR * direction) {
	this->objects[index].velocity.x = direction->x * 0.8f;
	this->objects[index].velocity.y = direction->y * 0.6f;
	this->objects[index].velocity.z = direction->z * 0.8f;
}

// Address: 0x000A9810
// Status: matching
// CFallingStageObjects::`scalar_deleting_destructor', generated with the vtable by the
// constructor (so it is part of this object's code even though the original
// places it after the other methods).

// Slots 12 and 15: the folded body at 0x000B3DE0 (CActBase::callDrawDefault)
inline void CFallingStageObjects::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CFallingStageObjects::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x00215C10
// Aligned to 16 bytes, as it is on the Xbox: CurveBase::InitKeys refuses a table that is not, and a player without
// its blend curve crashes when it is deleted (leaving the title for VS mode). See BlendCurvePoints.
BlendCurvePoints g_blendCurvePointsAligned = { {
	{ 0, 0, 0, 0 },
	{ 0, 0.015f, 0, 0 },
	{ 0, 0.058f, 0, 0 },
	{ 0, 0.125f, 0, 0 },
	{ 0, 0.214f, 0, 0 },
	{ 0, 0.32f, 0, 0 },
	{ 0, 0.441f, 0, 0 },
	{ 0, 0.572f, 0, 0 },
	{ 0, 0.712f, 0, 0 },
	{ 0, 0.855f, 0, 0 },
	{ 0, 1.0f, 0, 0 }
} };
