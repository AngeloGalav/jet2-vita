/* JSRF Decompilation: JSRF/Actor/CBouncingWalker.cpp
Object 0x000D62C0-0x000D7CEA: the sound helper of the owner and the mission
object CBouncingWalker (vtable 0x001CE5F0, 0x2E0 bytes) that walks a list of
points and bounces off the stage, derived from CPointWalker.
*/

#include <string.h>
#include "CBouncingWalker.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"

extern PointWalkerState g_bouncingStates[];
extern ColliderSphere g_bouncingCollider;
extern TagData g_bouncingTag;
extern D3DVECTOR g_bouncingBoxTops[4];
extern D3DVECTOR g_bouncingFeet[4];
extern WalkerParams g_bouncingParams;
// Address: 0x000D62C0
// Status: matching
// Plays the sound of a kind (the ids 0x1B-0x22) at a position; -1 for any
// other id.
int __cdecl PlayKindSound(int id, D3DVECTOR * position) {
	int sound = g_missionGeometry->GetSoundGroup(9);
	UINT kind;
	switch (id) {
	case 0x1B:
		kind = 0;
		break;
	case 0x1C:
		kind = 1;
		break;
	case 0x1D:
		kind = 2;
		break;
	case 0x1E:
		kind = 8;
		break;
	case 0x1F:
		kind = 4;
		break;
	case 0x20:
		kind = 5;
		break;
	case 0x21:
		kind = 6;
		break;
	case 0x22:
		kind = 7;
		break;
	default:
		return -1;
	}
	return g_missionPlayer->RequestSound(sound, kind, position);
}

// Address: 0x000D6350
// Status: matching
CBouncingWalker::CBouncingWalker(CFlock * owner) {
	BouncingWalkerFile * file = (BouncingWalkerFile *)FileGet(eFILETYPE_ENEMY, 9, 0, 0);
	this->models = file->models;
	this->animations = file->animations;
	this->models[0]->stage1Key = 0x299D7657;
	this->models[2]->stage1Key = 0x299D7657;
	this->state = 0;
	this->walkFrame = 0.0f;
	this->position4 = this->models[0]->secondMesh->sphere;
	this->states = g_bouncingStates;
	this->pose = NewAnimation(this->animations[0], 1);
	this->collider = g_collisionManager.createColliderSphere(&g_bouncingCollider);
	this->shape = &g_bouncingCollider;
	for (int i = 0; i < 4; i++) {
		memset(&this->queries[i], 0, sizeof(this->queries[i]));
		this->queries[i].mask = 0x43F;
	}
	this->body.mask1 = 0x10;
	this->body.mask2 = 1;
	this->collision = g_collisionManager.MakeObject(file->collisions[0], owner->m_ActID);
	this->entry.collision = this->collision;
	if (owner->flags & 0x4000) {
		this->tag = g_lpTagManager.registerTag_MAYBE(&g_bouncingTag, -1, -1, TRUE, 0.2f, 1, owner->m_ActID, -1);
		g_lpTagManager.SetTagActive(this->tag, FALSE);
		this->point = g_pointRegistry.AddMember(1, FALSE, -1, -1);
		if (this->point != -1) {
			g_pointRegistry.SetPointEnabled(this->point, FALSE);
		}
	} else {
		this->tag = -1;
		this->point = -1;
	}
	this->tagFraction = 0.0f;
	this->tagFrame_MAYBE = 0.0f;
}

// Address: 0x000D6530
// Status: matching
CBouncingWalker::~CBouncingWalker() {
	for (int i = 0; i < 4; i++) {
		this->owner->StopSoundHandle(&this->sounds[i]);
		if (this->handles[i] != 0) {
			CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (effects != NULL) {
				effects->DeleteEffect(this->handles[i]);
			}
		}
	}
	this->owner->StopSoundHandle(&this->handle);
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->collision != NULL) {
		g_collisionManager.RemoveNode(this->collision);
	}
	if (this->collider != NULL) {
		g_collisionManager.freeCollider(this->collider);
	}
	operator_delete_wrapper(this->pose);
}

// Address: 0x000D6640
// Status: matching
// Slot 2: draws the model (pass 3) with its tag, or takes the place of the
// model in view space (pass 2); the passes 15 and 16 draw the extra model
// while the model is shown.
void CBouncingWalker::Draw(unsigned phase) {
	SetTranslateTransformedCoord(&this->owner->position.x);
	switch (phase) {
	case 3: {
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		EnemyModel * model;
		if (!(this->owner->flags & 0x1000000)) {
			model = (EnemyModel *)this->models[0];
		} else {
			model = (EnemyModel *)this->models[2];
		}
		if (this->pointHeld != 0) {
			g_missionGeometry->ReleasePoint(&this->point);
			this->pointHeld = 0;
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		PointWalkParams * params = this->params;
		this->fade = g_missionGeometry->GetVisibility(model, &this->position4, params->showDistance, params->fadeDistance, params->goneDistance);
		this->owner->flags &= ~0x400000;
		if (this->fade == 0) {
			this->owner->flags |= 0x400000;
			return;
		}
		g_missionGeometry->DrawTagProgress(this->tag);
		model->tagGlowFrom_MAYBE = this->tagFraction;
		model->tagGlowTo_MAYBE = this->tagFrame_MAYBE;
		model->stage1AlphaOffset = this->light;
		model->Draw(this->pose, 0.0f);
		return;
	}
	case 2:
		TransformVertex(&this->position4.x, &this->models[0]->secondMesh->sphere.x);
		this->owner->m_fZ = this->position4.z;
		return;
	case 0xF:
	case 0x10:
		if (this->fade != 1 && this->fade != 2) {
			return;
		}
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		TranslateY(-2.0f);
		this->models[1]->Draw(0, 0);
		return;
	}
}

// Address: 0x000D6830
// Status: matching
// Slot 3: as slot 2 without the tag.
void CBouncingWalker::DrawEvent_MAYBE(unsigned phase) {
	SetTranslateTransformedCoord(&this->owner->position.x);
	switch (phase) {
	case 3: {
		EnemyModel * model = (EnemyModel *)this->models[0];
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		PointWalkParams * params = this->params;
		this->fade = g_missionGeometry->GetVisibility(model, &this->position4, params->showDistance, params->fadeDistance, params->goneDistance);
		if (this->fade != 0) {
			model->tagGlowFrom_MAYBE = this->tagFraction;
			model->tagGlowTo_MAYBE = this->tagFrame_MAYBE;
			model->stage1AlphaOffset = this->light;
			model->Draw(0, 0);
			return;
		}
		break;
	}
	case 2:
		TransformVertex(&this->position4.x, &this->models[0]->secondMesh->sphere.x);
		this->owner->m_fZ = this->position4.z;
		break;
	case 0xF:
	case 0x10:
		if (this->fade == 1 || this->fade == 2) {
			RotateY(this->owner->angles.y + 0x8000);
			RotateX(this->owner->angles.x);
			RotateZ(this->owner->angles.z);
			this->models[1]->Draw(0, 0);
		}
		break;
	}
}

// Address: 0x000D6980
// Status: matching
// Puts the object on its first point, still, and clears the sounds.
void CBouncingWalker::State0() {
	CPointWalker::State0();
	this->owner->angles.z = 0;
	this->owner->angles.x = 0;
	this->footFallSpeed[0] = this->footFallSpeed[1] = this->footFallSpeed[2] = this->footFallSpeed[3] = this->owner->verticalSpeed = -0.01f;
	this->speedBlend_MAYBE = this->turnBlend_MAYBE = 1.0f;
	this->lastYaw_MAYBE = 0;
	this->handle = -1;
	for (int i = 0; i < 4; i++) {
		this->handles[i] = -1;
		this->sounds[i] = -1;
	}
}

// Address: 0x000D6A00
// Status: matching
// The parameters are cast in place, not held in a local: with a local
// pointer the allocator reuses eax for the limit and takes ecx for
// &position4, so the helper object is loaded after the address; cast in
// place the limit goes to ecx, the address to edx and the helper object is
// loaded between the pushes as in the original. count <= 2 (not < 3) gives
// the shared constant 2 in eax.
void CBouncingWalker::State1() {
	if (!g_frame) return;
	if (!g_missionGeometry->IsSphereInView_MAYBE(&this->position4, this->params->goneDistance)) {
		this->owner->flags &= ~0x101;
		if (this->count <= 2) {
			this->state = 5;
		} else {
			this->state = 2;
			this->counter = 0;
			this->ChooseWalkDirection();
		}
		if (this->point != -1) {
			g_pointRegistry.SetPointEnabled(this->point, 1);
		}
	}
}

// Address: 0x000D6A70
// Status: matching
// State 4: slides on for a while, slower every frame.
void CBouncingWalker::State4() {
	if (g_frame) this->counter++;
	if (this->counter < 0x78) {
		if (this->owner->speed > 0.0f) {
			this->position.x += this->direction.x * this->owner->speed * g_step;
			this->position.z += this->direction.z * this->owner->speed * g_step;
			this->owner->speed -= 0.083333336f * g_step;
			if (this->owner->speed < 0.0f) {
				this->owner->speed = 0.0f;
			}
		}
	} else {
		this->state = 2;
	}
}

// Address: 0x000D6AE0
// Status: matching
void CBouncingWalker::State6() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->CreateEffect(0x36, &this->owner->position, NULL);
	}
	this->state = 7;
	this->counter = 0;
	this->owner->speed = 0;
	this->owner->StopSoundHandle(&this->handle);
	this->owner->RunCallback(0x20, &this->owner->position);
	g_missionGeometry->ShowTextOverlay();
}

// Address: 0x000D6B50
// Status: matching
void CBouncingWalker::State7() {
	if (!g_frame) return;
	this->counter++;
	if (this->counter > 10) {
		this->state = 8;
		this->owner->flags |= 0x1000000;
		this->owner->flags |= 0x20;
		this->owner->RunCallback(0x21, &this->owner->position);
	}
}

// Address: 0x000D6B90
// Status: matching
void CBouncingWalker::State8() {
	if (this->owner->playerDistance < 30.0f) {
		MakeMissionObject(NULL, &this->owner->position, 1);
		CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			effects->CreateEffect(0x38, &this->owner->position, NULL);
		}
		this->counter = 0;
		this->state = 9;
		PushMatrix();
		SetTranslateTransformedCoord(&this->owner->position.x);
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		SpawnFadingModel(1);
		PopMatrix();
		this->owner->RunCallback(0x22, &this->owner->position);
	}
}

// Address: 0x000D6C50
// Status: matching
// State 9: the object is done.
void CBouncingWalker::State9() {
	CFlock * owner = this->owner;
	if (owner != NULL) {
		owner->SetDelete(owner);
		owner->SetDeleteChild(owner->m_lpChild);
	}
}

// Address: 0x000D6C70
// Status: matching
// Slot 8's collision part: queues the boxes below the object (four queries,
// emptied while it stands still) and, unless it is a shell, the sphere and
// the collision object.
void CBouncingWalker::QueueFootQueries() {
	if (this->owner->speed == 0.0f && this->owner->verticalSpeed == 0.0f) {
		for (int i = 0; i < 4; i++) {
			this->queries[i].results.objectResultCnt = 0;
			this->queries[i].results.stageResultCnt = 0;
		}
	} else {
		for (UINT i = 0; i < 4; i++) {
			TransformVertex(&this->bounds[i].x, &g_bouncingBoxTops[i].x);
			TransformVertex(&this->bounds[4 + i].x, &g_bouncingFeet[i].x);
			g_collisionManager.makeAABB(&this->queries[i].bounds, &this->bounds[i], 1, 5.0f);
			g_collisionManager.addQuery(&this->queries[i], this->owner->m_ActID);
		}
	}
	if (!(this->owner->flags & 0x1000000)) {
		g_collisionManager.setupSphereCollider(this->collider, this->shape);
		this->body.collider = this->collider;
		g_collisionManager.addColliderSphereQuery(&this->body);
		g_collisionManager.PoseObject(this->collision);
		g_collisionManager.registerObjectCollisions(&this->entry);
	}
}

// Address: 0x000D6D80
// Status: matching
// FindHitWithFlags is an CPointWalker member that ignores this (the original
// passes this in ecx, as does its other caller 0x000E8A98). In the tails that level a pair of corners the half is
// computed before the middle: VC7 loads the operand of an add that the source mentions later first, so the half must be
// mentioned first to give the original's fld st(1); fadd st(1) (see docs/compiler.md).
// Notes: the found record is copied into a typed local before vSum (the
// original keeps it in edi across the call); the direction is cleared with memset, which keeps the zero register
// inside the branch (three 0.0f stores share it with the later store of 0).
// Slot 8's move: settles the four corners below the object on the floor that
// the queries of QueueFootQueries found (each corner keeps its own fall speed at
// 0xA8 while it is in the air), plays the effect and the sound of a corner
// that touches, levels the pairs of corners against each other, pushes the
// object out along the longest of the contact normals, and turns it to the
// slope of the corners.
void CBouncingWalker::SettleOnFloor() {
	if (this->owner->speed == 0.0f && this->owner->verticalSpeed == 0.0f && !(this->owner->flags & 0x1000000)) {
		return;
	}
	UINT n = 0;
	D3DVECTOR feet[4];
	BOOL grounded[4];
	D3DVECTOR normals[4];
	for (UINT i = 0; i < 4; i++) {
		grounded[i] = FALSE;
		if (this->queries[i].results.stageResultCnt > 0 || this->queries[i].results.objectResultCnt > 0) {
			SegmentHits hits;
			if (g_collisionManager.TraceSphere(&this->queries[i].results, &this->bounds[i], 5.0f, &hits, 0xFFFF, -1)) {
				void * found;
				BOOL second = this->FindHitWithFlags(&hits, &found, 0x413);
				if (found != NULL) {
					float height;
					if (!second) {
						SegmentStageHit * stage = (SegmentStageHit *)found;
						vSum(&feet[i], &this->bounds[4 + i], &stage->offset);
						height = stage->offset.y;
					} else {
						SegmentObjectHit * object = (SegmentObjectHit *)found;
						vSum(&feet[i], &this->bounds[4 + i], &object->tri.offset);
						height = object->tri.offset.y;
					}
					grounded[i] = TRUE;
					if (height >= 0.0f) {
						this->footFallSpeed[i] = height;
					} else {
						this->footFallSpeed[i] = 0.0f;
					}
					if (this->footFallSpeed[i] > this->params->fallStep) {
						this->footFallSpeed[i] = this->params->fallStep;
					}
				}
				second = g_missionGeometry->NearestContactOffset(&normals[n], &hits, &found, 0x2C);
				if (found != NULL) {
					D3DVECTOR * at;
					if (!second) {
						at = &((SegmentStageHit *)found)->point;
					} else {
						at = &((SegmentObjectHit *)found)->tri.point;
					}
					if (this->handles[i] >= 0) {
						CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
						if (effects != NULL && at != NULL) {
							effects->SetDirection(this->handles[i], at);
						}
					} else {
						CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
						if (effects != NULL) {
							this->handles[i] = effects->CreateEffect(0x35, at, NULL);
						}
					}
					if (!g_frame) {
						// the corner's sound is asked for and moved once a frame
					} else if (this->owner->IsSoundHandlePlaying(this->sounds[i])) {
						this->owner->PlaySoundAt(this->sounds[i], at);
					} else {
						this->sounds[i] = this->owner->RunCallback(0x1F, at);
					}
					n++;
				} else {
					if (this->handles[i] >= 0) {
						CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
						if (effects != NULL) {
							effects->DeleteEffect(this->handles[i]);
						}
						this->handles[i] = 0;
					}
					this->owner->StopSoundHandle(&this->sounds[i]);
				}
			}
		}
		if (!grounded[i]) {
			feet[i] = this->bounds[4 + i];
			feet[i].y = feet[i].y + this->footFallSpeed[i] * g_step;
			this->footFallSpeed[i] = this->footFallSpeed[i] - this->params->fallStep * g_step;
			if (this->footFallSpeed[i] < -2.3148148f) {
				this->footFallSpeed[i] = -2.3148148f;
			}
			if (this->handles[i] >= 0) {
				CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
				if (effects != NULL) {
					effects->DeleteEffect(this->handles[i]);
				}
				this->handles[i] = 0;
			}
			this->owner->StopSoundHandle(&this->sounds[i]);
		}
	}
	if (grounded[2] && grounded[3]) {
		float tilt = feet[2].y - feet[3].y;
		if (grounded[0]) {
			if (grounded[1] && tilt >= 0.0f) {
				feet[0].y = feet[1].y + tilt;
			} else {
				feet[1].y = feet[0].y - tilt;
			}
		} else if (grounded[1]) {
			feet[0].y = feet[1].y + tilt;
		} else {
			float middle = (feet[0].y + feet[1].y) * 0.5f;
			tilt *= 0.5f;
			feet[0].y = tilt + middle;
			feet[1].y = middle - tilt;
		}
		this->owner->flags &= ~0x80;
	} else if (grounded[0] && grounded[1]) {
		float tilt = feet[0].y - feet[1].y;
		if (grounded[2]) {
			feet[3].y = feet[2].y - tilt;
		} else if (grounded[3]) {
			feet[2].y = tilt + feet[3].y;
		} else {
			float middle = (feet[3].y + feet[2].y) * 0.5f;
			tilt *= 0.5f;
			feet[2].y = tilt + middle;
			feet[3].y = middle - tilt;
		}
		this->owner->flags &= ~0x80;
	} else if (!grounded[2] && !grounded[3]) {
		if (!grounded[0] && !grounded[1]) {
			float half = feet[2].y - feet[3].y;
			float middle = (feet[0].y + feet[1].y) * 0.5f;
			half *= 0.5f;
			feet[0].y = half + middle;
			feet[1].y = middle - half;
			CFlock * owner = this->owner;
			if (owner->flags & 0x80) {
				if (this->fallStartY - feet[0].y > 50.0f) {
					owner->flags |= 0x2000;
					this->owner->GiveBackCount(1);
					g_missionGeometry->ShowTextOverlay();
					owner = this->owner;
					if (owner != NULL) {
						owner->SetDelete(owner);
						owner->SetDeleteChild(owner->m_lpChild);
					}
				}
			} else {
				owner->flags |= 0x80;
				this->fallStartY = feet[0].y;
			}
		} else {
			float half = feet[0].y - feet[1].y;
			float middle = (feet[3].y + feet[2].y) * 0.5f;
			half *= 0.5f;
			feet[2].y = half + middle;
			feet[3].y = middle - half;
			this->owner->flags &= ~0x80;
		}
	} else {
		float tilt = feet[2].y - feet[3].y;
		if (grounded[0]) {
			feet[1].y = feet[0].y - tilt;
		} else if (grounded[1]) {
			feet[0].y = tilt + feet[1].y;
		} else {
			float middle = (feet[0].y + feet[1].y) * 0.5f;
			tilt *= 0.5f;
			feet[0].y = tilt + middle;
			feet[1].y = middle - tilt;
		}
		this->owner->flags &= ~0x80;
	}
	D3DVECTOR back;
	D3DVECTOR front;
	vSubScaleAdd(&back, &feet[2], &feet[3], 0.5f);
	vSubScaleAdd(&front, &feet[0], &feet[1], 0.5f);
	vSubScaleAdd(&this->position, &front, &back, 0.5f);
	vSub(&front, &back);
	if (n > 0) {
		float length = 0.0f;
		UINT longest = 0;
		for (UINT k = 0; k < n; k++) {
			float l = vNorm(&normals[k]);
			if (l > length) {
				length = l;
				longest = k;
			}
		}
		D3DVECTOR * push = &normals[longest];
		D3DVECTOR up;
		vNormalized(&up, push);
		for (UINT k = 0; k < n; k++) {
			if (k != longest) {
				D3DVECTOR other;
				vNormalized(&other, &normals[k]);
				float dot = vDot(&other, &up);
				float weight;
				if (dot > 0.0f) {
					weight = 1.0f - dot;
				} else {
					weight = 1.0f;
				}
				vAddProd(push, &normals[k], weight);
			}
		}
		vAdd(&this->position, push);
	}
	if (this->body.results != NULL && this->state != 4) {
		this->state = 4;
		this->counter = 0;
	}
	D3DVECTOR * direction = &this->direction;
	vDiff(direction, &this->position, &this->owner->position);
	if (vNormalizedEx(direction, direction) <= 0.0f) {
		memset(direction, 0, sizeof(*direction));
	}
	// the fall of a frame at this tick's rate
	this->owner->verticalSpeed = (this->position.y - this->owner->position.y) / g_step;
	if (this->owner->verticalSpeed > 0.0f) {
		this->owner->verticalSpeed = 0.0f;
	}
	if (this->owner->verticalSpeed < -2.3148148f) {
		this->owner->verticalSpeed = -2.3148148f;
	}
	this->owner->position = this->position;
	g_missionGeometry->TurnTowards(&this->owner->angles.x, &front, TickWhole(TickRest(this, 120), (float)this->params->maxTurn));
	D3DVECTOR axis;
	vDiff(&axis, &feet[2], &feet[3]);
	PushIdentityMatrix();
	RotateX(-this->owner->angles.x);
	RotateY(-this->owner->angles.y);
	TransformNormal(&axis.x, &axis.x);
	PopMatrix();
	this->owner->angles.z = -ATan(axis.y, axis.x);
}

// A state of the objects that walk: keeps the object on the line to the
// player, pushing it along that line with the speed of slot 12 of the object.
// Folded into the identical method of CPaintWalker_MAYBE (0x000E90A0).
void CBouncingWalker::WalkToPlayer() {
	float distance;
	D3DVECTOR toPlayer;
	toPlayer.x = g_missionPlayer->playerPosition.x - this->position.x;
	toPlayer.y = 0.0f;
	toPlayer.z = g_missionPlayer->playerPosition.z - this->position.z;
	distance = FSqrt(toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z);
	if (!(this->owner->flags & 0x80)) {
		this->AdjustSpeed(1.7592592f);
	}
	this->TurnTowardPoint(&this->owner->angles.x, distance, &toPlayer.x);
	g_missionGeometry->DirectionFromAngles(&this->owner->angles.x, &this->direction.x);
	this->position.x = this->direction.x * this->owner->speed * g_step + this->position.x;
	this->position.z = this->direction.z * this->owner->speed * g_step + this->position.z;
}

// Address: 0x000D7540
// Status: matching
// Symbol: ?IsOnRoute@CBouncingWalker@@QAEHH@Z
// Defect of the original: the neighbour before the nearest point is `i - 1` (the loop
// counter, the count after the search) where `nearest - 1` was meant; the original
// computes lea eax, [edi - 1] from the counter. One segment local serves both neighbours
// (the frame is 0x50 bytes); the first dot product is its own local (reusing best swaps
// the slots of best and nearest); the limit FAbs(dot) is taken before FAbs(along).
// Whether the object is on the route (within the reach of the segments around
// the point nearest to the player); otherwise it picks the neighbour that the
// player is more in line with and stores it as the next index (0x3C).
BOOL CBouncingWalker::IsOnRoute(BOOL updateIndex) {
	UINT nearest = 0;
	D3DVECTOR * player = &g_missionPlayer->playerPosition;
	float best = vDistSquared(&this->points->position, player);
	UINT i;
	for (i = 1; i < this->count; i++) {
		float distance = vDistSquared(&this->points[i].position, player);
		if (distance < best) {
			best = distance;
			nearest = i;
		}
	}
	float reach = this->params->routeDistance;
	if (best < reach * reach) {
		return TRUE;
	}
	int before;
	D3DVECTOR hit;
	D3DVECTOR direction;
	if (nearest > 0) {
		before = i - 1;
	} else {
		before = this->count - 1;
	}
	SegmentRecord segment;
	MakeSegment((float *)&segment, (float *)&this->points[nearest].position, (float *)&this->points[before].position);
	if (this->params->routeDistance > DistanceToLine((float *)&hit, (float *)player, (float *)&segment) &&
		IsPointBetween((float *)&segment, (float *)&hit)) {
		return TRUE;
	}
	float dot;
	if (updateIndex) {
		vNormalized(&direction, &this->direction);
		dot = vDot(&direction, &segment.direction);
	}
	UINT after = nearest < this->count - 1 ? nearest + 1 : 0;
	MakeSegment((float *)&segment, (float *)&this->points[nearest].position, (float *)&this->points[after].position);
	if (this->params->routeDistance > DistanceToLine((float *)&hit, (float *)player, (float *)&segment) &&
		IsPointBetween((float *)&segment, (float *)&hit)) {
		return TRUE;
	}
	if (updateIndex) {
		float along = vDot(&direction, &segment.direction);
		float limit = FAbs(dot);
		if (FAbs(along) <= limit) {
			this->index = nearest;
		} else {
			this->index = after;
		}
	}
	return FALSE;
}

// Address: 0x000D7720
// Status: matching
// Makes the object for a mission object and hands the object its sound
// callback.
void __cdecl MakeWalker(CFlock * object, MissionRecord * record) {
	CBouncingWalker * machine = new CBouncingWalker(object);
	machine->owner = object;
	machine->params = &g_bouncingParams.walk;
	machine->count = record->count;
	machine->points = (WalkPoint *)record->data;
	object->walker = machine;
	object->first = NULL;
	object->m_ActFlag = (eACTFLAG)0x4010;
	object->callback = PlayKindSound;
}


// Address: 0x000D77B0
// Status: matching
// CBouncingWalker::`scalar_deleting_destructor', generated with the vtable.

