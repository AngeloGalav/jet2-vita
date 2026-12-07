/* JSRF Decompilation: JSRF/Actor/CChaseWalker_MAYBE.cpp
Object 0x000CD8B0-0x000CFA8D: the state machine CChaseWalker_MAYBE (vtable
0x001CE3A0) of a mission object that is drawn from a model, with the callback
that the factory 0x000CF9C0 installs in the mission object (0x000CD8B0, first
in the object).

The whole object is written. The constructor 0x000CE9D0 and the destructor
0x000CEC70 are the first vtable-storing functions of the class; the scalar
deleting destructor 0x000CFA70 is the compiler's. 0x000CED90 calls 0x000D0A80,
PoseModel, which the next object defines with the animation states.
*/

#include "CChaseWalker_MAYBE.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"

ColliderResult * KeepContacts(const void * owner, ColliderResult * list);   // CBounceMachine.cpp
void ForgetContacts(const void * owner);

// The move of this tick at a speed that gravity takes from once a frame: over a frame's ticks it comes to the
// frame's move at 60 Hz (the speed itself falls by gravity * g_step a tick)
static float FallMove(float speed, float gravity) {
	return (speed + gravity * (1.0f - g_step) * 0.5f) * g_step;
}

// Where each walker's owner was when its model was last posed. The animation (Core/AnimationMachine.cpp) steps once
// a frame and reads how far the owner went since: a frame's move, not the move of the tick it runs on.
static struct {
	const void * walker;
	D3DVECTOR place;
} s_posedAt[8];

// Address: 0x000CD8B0
// Status: matching
// What the mission object asks of the sounds by the kind of the request.
int __cdecl PlaySoundForKind(int kind, D3DVECTOR * position) {
	int sound = g_missionGeometry->GetSoundGroup(0x13);
	int variant = -1;
	switch (kind) {
	case 8:
		variant = (int)(g_missionPlayer->random->get() * 2.0f);
		break;
	case 64:
		variant = 2;
		break;
	case 65:
		variant = 3;
		break;
	case 66:
		variant = 4;
		break;
	case 67:
	case 68:
		variant = 5;
		break;
	case 14:
		variant = 6;
		break;
	case 15:
		variant = 7;
		break;
	case 69:
		variant = 8;
		break;
	case 70:
		variant = 9;
		break;
	case 71:
		variant = 10;
		break;
	case 72:
		variant = 11;
		break;
	case 73:
		variant = 12;
		break;
	case 17:
		variant = 13;
		break;
	}
	if (variant != -1) {
		return g_missionPlayer->RequestSound(sound, variant, position);
	}
	return -1;
}

// Address: 0x000CDAC0
// Status: matching
// Slot 1: the sounds of the object by how close the player is, the position
// of the effect that is attached to the model, and the end of the object when
// the player has taken it.
void CChaseWalker_MAYBE::LateUpdate_MAYBE() {
	this->body.results = KeepContacts(this, this->body.results);
	if (this->owner->flags & 0x8000000) {
		return;
	}
	// the tag, its sounds and the points are the frame's; the effect on the head follows the model every tick
	if (!g_frame) {
	} else if (g_missionGeometry->UpdateTag(&this->tag, &this->tagGlowTo_MAYBE, &this->tagGlowFrom_MAYBE)) {
		this->owner->flags |= 0x8000000;
		this->state = 0x1B;
		this->counter = 0;
		this->owner->GiveBackCount(1);
		this->pointHeld = 1;
	} else {
		AddManagerPoint(this->owner->kind, &this->owner->position);
		if (this->tagGlowFrom_MAYBE > 0.7f && this->tagStage < 3) {
			this->tagStage++;
			this->soundHandle = this->owner->RunCallback(0x47, &this->owner->position);
		} else if (this->tagGlowFrom_MAYBE > 0.4f && this->tagStage < 2) {
			this->tagStage++;
			this->owner->RunCallback(0x48, &this->owner->position);
		} else if (this->tagGlowFrom_MAYBE > 0.1f && this->tagStage < 1) {
			this->tagStage++;
			this->owner->RunCallback(0x47, &this->owner->position);
		}
	}
	if (this->point != -1) {
		PushMatrix();
		SetTranslateTransformedCoord(&this->owner->position.x);
		RotateY(this->owner->angles.y + 0x8000);
		ProportionalScale(2.0f);
		this->parts[0]->Animate(this->pose1, 0.0f);
		this->parts[0]->LoadMeshMatrix(9);
		D3DVECTOR place;
		TransformVertex(&place.x, NULL);
		PopMatrix();
		if (g_frame) g_pointRegistry.SetPointPosition(this->point, &place);
	}
	if (this->headEffect_MAYBE >= 0) {
		D3DVECTOR direction;
		D3DVECTOR place;
		direction.x = 0.0f;
		direction.y = 0.0f;
		direction.z = -1.0f;
		PushMatrix();
		this->parts[0]->LoadMeshMatrix(8);
		TransformVertex(&place.x, &g_headOffset_MAYBE.x);
		TransformNormal(&direction.x, &direction.x);
		PopMatrix();
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			manager->SetDirection(this->headEffect_MAYBE, &place);
			manager->SetNormal(this->headEffect_MAYBE, &direction);
		}
	}
}

// Address: 0x000CDCF0
// Status: matching
// Slot 2: draws the model and its parts; the argument is the pass (0 for the
// body, 0x11 and 0x12 for the one part that the others draw after).
void CChaseWalker_MAYBE::Draw(unsigned phase) {
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	ProportionalScale(2.0f);
	if (phase != 0) {
		if (phase > 0x10 && phase <= 0x12) {
			Progress * model;
			if (this->mode == 0) {
				model = this->parts[0];
			} else if (this->mode == 1) {
				model = this->parts[1];
			} else {
				model = this->parts[2];
			}
			this->parts[3]->DrawAt(model);
		}
	} else {
		if (this->pointHeld != 0) {
			g_missionGeometry->ReleasePoint(&this->point);
			this->pointHeld = 0;
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		Progress * model;
		if (this->mode == 0) {
			model = this->parts[0];
		} else if (this->mode == 1) {
			model = this->parts[1];
		} else {
			model = this->parts[2];
			((EnemyModel *)model)->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
			((EnemyModel *)model)->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
		}
		model->stage1AlphaOffset = this->light;
		model->Draw(this->pose1, 0.0f);
		this->overlayPart_MAYBE->stage1AlphaOffset = this->light;
		this->overlayPart_MAYBE->DrawAt(model);
		if (this->state != 6) {
			this->parts[8]->stage1AlphaOffset = this->light;
			this->parts[9]->stage1AlphaOffset = this->light;
			this->parts[8]->DrawAt(model);
			this->parts[9]->DrawAt(model);
		} else {
			this->parts[10]->stage1AlphaOffset = this->light;
			this->parts[11]->stage1AlphaOffset = this->light;
			this->parts[10]->DrawAt(model);
			this->parts[11]->DrawAt(model);
		}
		if (this->mode >= 2) {
			model->LoadMeshMatrix(8);
			g_missionGeometry->DrawTagProgress(this->tag);
		}
		PopMatrix();
		this->cloth1_MAYBE->DrawModel();
		this->cloth2_MAYBE->DrawModel();
		PushMatrix();
	}
}

// Address: 0x000CDE90
// Status: matching
// Slot 3: as slot 2, for the pass that the sounds and the tag do not need.
void CChaseWalker_MAYBE::DrawEvent_MAYBE(unsigned phase) {
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	ProportionalScale(2.0f);
	if (phase != 0) {
		if (phase > 0x10 && phase <= 0x12) {
			this->parts[3]->DrawAt(this->parts[0]);
		}
	} else {
		Progress * model;
		if (this->mode == 0) {
			model = this->parts[0];
		} else if (this->mode == 1) {
			model = this->parts[1];
		} else {
			model = this->parts[2];
			((EnemyModel *)model)->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
			((EnemyModel *)model)->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
		}
		model->stage1AlphaOffset = this->light;
		model->Draw(0, 0);
		this->overlayPart_MAYBE->stage1AlphaOffset = this->light;
		this->overlayPart_MAYBE->DrawAt(model);
		if (this->state != 6) {
			this->parts[8]->stage1AlphaOffset = this->light;
			this->parts[9]->stage1AlphaOffset = this->light;
			this->parts[8]->DrawAt(model);
			this->parts[9]->DrawAt(model);
		} else {
			this->parts[10]->stage1AlphaOffset = this->light;
			this->parts[11]->stage1AlphaOffset = this->light;
			this->parts[10]->DrawAt(model);
			this->parts[11]->DrawAt(model);
		}
		PopMatrix();
		this->cloth1_MAYBE->DrawModel();
		this->cloth2_MAYBE->DrawModel();
		PushMatrix();
	}
}

// Address: 0x000CDFC0
// Status: matching
// State 0: starts the state machine.
void CChaseWalker_MAYBE::State0() {
	this->owner->speed = 0;
	this->owner->timer = 0;
	this->owner->flags = 0;
	this->counter = 0;
	this->state = 1;
	this->pointHeld = 0;
	this->mode = 0;
	this->headEffect_MAYBE = -1;
	this->light = g_lightStack.LightValue(&this->owner->position, -1);
}

// Address: 0x000CE010
// Status: matching
// State 6: places the two effects on the hands, goes to state 4 when the
// record's kind is 2.
void CChaseWalker_MAYBE::State6() {
	D3DVECTOR place;
	PushMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	ProportionalScale(2.0f);
	this->parts[0]->Animate(this->pose1, 0.0f);
	this->parts[0]->LoadMeshMatrix(0xF);
	TranslateY(-5.0f);
	TransformVertex(&place.x, NULL);
	CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (manager) {
		manager->SetDirection(this->handEffectA_MAYBE, &place);
	}
	this->parts[0]->LoadMeshMatrix(0x13);
	TranslateY(-5.0f);
	TransformVertex(&place.x, NULL);
	manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (manager) {
		manager->SetDirection(this->handEffectB_MAYBE, &place);
	}
	PopMatrix();
	if (this->animationPhase == 2) {
		this->state = 4;
		this->animationState = 1;
	}
}

// Address: 0x000CE110
// Status: matching
// State 13: counts the frames of the effect and stops it; goes to state 14 when
// the action named by the field at 0x128 is gone.
void CChaseWalker_MAYBE::State13() {
	if (this->mode > 0 && g_frame) {
		this->counter++;
		if (this->counter > 0xB4) {
			this->mode = 0;
			if (this->headEffect_MAYBE >= 0) {
				CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
				if (manager) {
					manager->DeleteEffect(this->headEffect_MAYBE);
				}
				this->headEffect_MAYBE = -1;
			}
		}
	}
	if (g_lpActMan->GetAction(this->flickerId) == NULL) {
		this->state = 0xE;
		this->animationState = 10;
		this->counter = 0;
	}
}

// Address: 0x000CE1A0
// Status: matching
// State 19: waits 120 frames, then goes to state 16.
void CChaseWalker_MAYBE::State19() {
	if (g_frame && ++this->counter > 0x78) {
		this->state = 0x10;
		this->animationState = 0xC;
		this->owner->flags &= ~0x4000000;
		this->counter = 0;
	}
}

// Address: 0x000CE1E0
// Status: matching
// State 22: waits 120 frames, then goes to state 15.
void CChaseWalker_MAYBE::State22() {
	if (g_frame && ++this->counter > 0x78) {
		this->state = 0xF;
		this->animationState = 0xB;
		this->owner->flags &= ~0x4000000;
		this->counter = 0;
	}
}

// Address: 0x000CE220
// Status: matching
// States 21 and 24 (the table has this address twice): goes to state 19 when
// the kind of the record is 2.
void CChaseWalker_MAYBE::States21And24() {
	if (this->animationPhase == 2) {
		this->state = 0x13;
		this->counter = 0;
	}
}

// Address: 0x000CE240
// Status: matching
// States 18 and 26 (the table has this address twice): goes to state 22 when
// the kind of the record is 2.
void CChaseWalker_MAYBE::States18And26() {
	if (this->animationPhase == 2) {
		this->state = 0x16;
		this->counter = 0;
	}
}

// Address: 0x000CE260
// Status: matching
// State 27: stops the effect and goes to state 28.
void CChaseWalker_MAYBE::State27() {
	this->state = 0x1C;
	CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (manager) {
		manager->DeleteEffect(this->headEffect_MAYBE);
	}
	this->headEffect_MAYBE = -1;
}

// Address: 0x000CE2A0
// Status: matching
// State 28: after 60 frames lets the object be seen and touched.
void CChaseWalker_MAYBE::State28() {
	if (!(this->owner->flags & 0x2000)) {
		if (g_frame && ++this->counter > 0x3C) {
			this->owner->flags |= 0x2020;
		}
	}
}

// Address: 0x000CE2D0
// Status: matching
// What the object does when the player has touched it: turns the touch into
// a direction (state 0x11, 0x14, 0x17 or 0x19 by the normal of the contact),
// starts the effect and the sound of the hit, and returns TRUE; FALSE when
// nothing touched it or the player has no boost.
BOOL CChaseWalker_MAYBE::ReactToBoostTouch() {
	if (this->body.results != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
		if (player != NULL && player->boostTimer > 0) {
			this->mode++;
			this->owner->flags |= 0x4000000;
			vInverse(&this->pushDirection, &this->body.results->normal);
			g_missionGeometry->NudgeDirection(&g_missionPlayer->moveVector, &this->pushDirection);
			D3DVECTOR * normal = &this->body.results->normal;
			D3DVECTOR forward;
			D3DVECTOR place;
			forward.x = 0.0f;
			forward.y = 0.0f;
			forward.z = 1.0f;
			PushIdentityMatrix();
			RotateY(this->owner->angles.y);
			TransformNormal(&forward.x, &forward.x);
			PopMatrix();
			float dot = vDot(&forward, normal);
			if (dot >= 0.707f) {
				this->state = 0x11;
				this->animationState = 0xD;
			} else if (dot <= -0.707f) {
				this->state = 0x14;
				this->animationState = 0xF;
			} else {
				vVecProd(&forward, normal, &forward);
				if (forward.y >= 0.0f) {
					this->state = 0x17;
					this->animationState = 0x11;
				} else {
					this->state = 0x19;
					this->animationState = 0x13;
				}
			}
			this->owner->speed = 2.3148148f;
			this->owner->verticalSpeed = 0.9259259f;
			PushMatrix();
			SetTranslateTransformedCoord(&this->owner->position.x);
			ProportionalScale(2.0f);
			this->parts[0]->Animate(this->pose1, 0.0f);
			this->parts[0]->LoadMeshMatrix(8);
			TransformVertex(&place.x, &g_headOffset_MAYBE.x);
			PopMatrix();
			CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (manager) {
				manager->CreateEffect(0x7F, &place, NULL);
			}
			if (this->mode == 1) {
				if (this->headEffect_MAYBE >= 0) {
					manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (manager) {
						manager->DeleteEffect(this->headEffect_MAYBE);
					}
				}
				manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
				if (manager) {
					this->headEffect_MAYBE = manager->CreateEffect(0x57, &place, NULL);
				}
				this->owner->RunCallback(0x45, &place);
				return TRUE;
			}
			if (this->mode == 2) {
				if (this->headEffect_MAYBE >= 0) {
					manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (manager) {
						manager->DeleteEffect(this->headEffect_MAYBE);
					}
				}
				manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
				if (manager) {
					this->headEffect_MAYBE = manager->CreateEffect(0x58, &place, NULL);
				}
				this->owner->RunCallback(0x46, &place);
			}
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x000CE5A0
// Status: matching
// Sets the colliders of the body (and of the hands in states 5 and 6) from the
// model and offers them to the collision manager; the body's mask depends on
// whether the player has a boost.
void CChaseWalker_MAYBE::UpdateColliders() {
	UINT flags = this->owner->flags;
	if ((flags & 0x1000000) && !(flags & 0x4000000)) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
		// The boost test in a local puts the no-boost block first, as in the original.
		int hasBoost = player != NULL && player->boostTimer > 0;
		if (!hasBoost) {
			this->body.mask1 = 0x10;
			this->body.collider->parts[0].type = 4;
			this->body.collider->parts[1].type = 4;
		} else {
			this->body.mask1 = 2;
			this->body.collider->parts[0].type = 1;
			this->body.collider->parts[1].type = 1;
		}
		g_collisionManager.setupSphereCollider(this->body.collider, &g_bodySphere);
		g_collisionManager.addColliderSphereQuery(&this->body);
		if (this->state == 6 || this->state == 5) {
			PushMatrix();
			this->parts[0]->LoadMeshMatrix(0xF);
			g_collisionManager.setupSphereCollider(this->handL.collider, &g_handSphere);
			this->parts[0]->LoadMeshMatrix(0x13);
			g_collisionManager.setupSphereCollider(this->handR.collider, &g_handSphere);
			PopMatrix();
			if (this->state == 6) {
				g_collisionManager.addColliderSphereQuery(&this->handL);
				g_collisionManager.addColliderSphereQuery(&this->handR);
			}
		}
	} else {
		this->body.results = NULL;
	}
}

// Address: 0x000CE6F0
// Status: matching
// Turns the object toward the point, by at most 0x222 per frame.
void CChaseWalker_MAYBE::TurnToward(D3DVECTOR * target) {
	D3DVECTOR direction;
	int angles[3];
	vDiff(&direction, target, &this->owner->position);
	g_missionGeometry->TurnTowards(angles, &direction, 0x8000);
	this->owner->angles.y = g_missionGeometry->MoveAngleTowards(this->owner->angles.y, angles[1], TickWhole(TickRest(this, 130), 0x222));
	g_missionGeometry->AngleDifference(angles[1], this->angle);
}

// Address: 0x000CE770
// Status: matching
// Moves the object toward the point, speeding up to 1.5277778, and returns
// the distance that is left; it never leaves the player more than 200 units
// from where it was made.
float CChaseWalker_MAYBE::MoveTowardPoint(D3DVECTOR * target) {
	D3DVECTOR forward;
	D3DVECTOR next;
	forward.x = 0.0f;
	forward.y = 0.0f;
	forward.z = 1.0f;
	next = this->owner->position;
	this->owner->speed += 0.027777778f * g_step;
	if (this->owner->speed > 1.5277778f) {
		this->owner->speed = 1.5277778f;
	}
	this->TurnToward(target);
	PushIdentityMatrix();
	RotateY(this->owner->angles.y);
	TransformNormal(&forward.x, &forward.x);
	PopMatrix();
	vAddProd(&next, &forward, this->owner->speed * g_step);
	vDiff(&forward, &next, &this->owner->home);
	if (vNormalizedEx(&forward, &forward) > 200.0f) {
		this->owner->position = this->owner->home;
		vAddProd(&this->owner->position, &forward, 200.0f);
	} else {
		this->owner->position = next;
	}
	return DistanceXZ((float *)target, (float *)&this->owner->position);
}

// Address: 0x000CE8B0
// Status: matching
// Moves the object by its speed and its fall, never below the height at which
// it was made, and keeps it within 200 units of that place.
void CChaseWalker_MAYBE::StepWithFall() {
	D3DVECTOR target = this->owner->position;
	D3DVECTOR direction;
	target.x += this->pushDirection.x * this->owner->speed * g_step;
	target.y += FallMove(this->owner->verticalSpeed, 0.027777778f);
	target.z += this->pushDirection.z * this->owner->speed * g_step;
	if (target.y > this->owner->home.y) {
		this->owner->verticalSpeed -= 0.027777778f * g_step;
		this->owner->flags |= 0x80;
	} else {
		target.y = this->owner->home.y;
		this->owner->flags &= ~0x80;
	}
	vDiff(&direction, &target, &this->owner->home);
	direction.y = 0.0f;
	if (vNormalizedEx(&direction, &direction) > 200.0f) {
		this->owner->position = this->owner->home;
		vAddProd(&this->owner->position, &direction, 200.0f);
		this->owner->position.y = target.y;
	} else {
		this->owner->position = target;
	}
}

// Address: 0x000CE9D0
// Status: matching
// The animation is stored in the member and read back into its local only where the motions start: that read is the
// copy of the pointer in two registers.
// Takes the file of the enemy models (FileGet 5, 0x13), makes the two parts
// that are drawn from the models 12 and 13, the two motions of the animation,
// the three colliders, the tag and the point of the sounds.
CChaseWalker_MAYBE::CChaseWalker_MAYBE(CFlock * owner) {
	EnemyFile * file = (EnemyFile *)FileGet(eFILETYPE_ENEMY, 0x13, 0, 0);
	this->parts = file->models;
	this->overlayPart_MAYBE = this->parts[4];
	EnemyModel * glow = (EnemyModel *)this->parts[3];
	glow->tagGlowFrom_MAYBE = 100.0f;
	glow->tagGlowTo_MAYBE = 1.0f;
	this->cloth1_MAYBE = new CClothGrid_MAYBE(this->parts[12]);
	this->cloth1_MAYBE->MakeGrid();
	this->cloth1_MAYBE->gravity = 0;
	this->cloth1_MAYBE->velocityScale = 0.6f;
	this->cloth1_MAYBE->anchorPull = 0.08f;
	this->cloth1_MAYBE->windStrength = 0;
	this->cloth1_MAYBE->wobbleStrength = 0;
	this->cloth2_MAYBE = new CClothGrid_MAYBE(this->parts[13]);
	this->cloth2_MAYBE->MakeGrid();
	this->cloth2_MAYBE->gravity = 0;
	this->cloth2_MAYBE->velocityScale = 0.6f;
	this->cloth2_MAYBE->anchorPull = 0.04f;
	this->cloth2_MAYBE->windStrength = 0;
	this->cloth2_MAYBE->wobbleStrength = 0;
	this->animation = (AnimationTable *)file->animation;
	this->state = 0;
	this->previousAnimationState = 0;
	this->animationState = 0;
	this->animationPhase = 0;
	this->approachFrame = 0;
	this->frame = 0;
	this->overlayFrame = 0;
	this->blendFrame = 0;
	AnimationTable * animation = this->animation;
	this->currentAnimation = animation->entries[0];
	this->overlay = 0;
	this->blend = 0;
	this->usePose2 = 1;
	this->sequenceIndex = 0;
	this->pose1 = NewAnimation(animation->entries[0], 1);
	this->pose2 = NewAnimation(this->animation->entries[0], 1);
	PoseTreeAtTime(this->parts[0]->meshes, this->pose1, 0, this->currentAnimation, 0.0f);
	this->body.collider = g_collisionManager.createColliderSphere(&g_bodySphere);
	this->body.mask1 = 0x10;
	this->body.mask2 = 1;
	this->body.results = NULL;
	this->handL.collider = g_collisionManager.createColliderSphere(&g_handSphere);
	this->handL.mask1 = 0x10;
	this->handL.mask2 = 1;
	this->handL.results = NULL;
	this->handR.collider = g_collisionManager.createColliderSphere(&g_handSphere);
	this->handR.mask1 = 0x10;
	this->handR.mask2 = 1;
	this->handR.results = NULL;
	this->tag = g_lpTagManager.registerTag_MAYBE(&g_chaseTag_MAYBE, -1, -1, 1, 7.0f, 2, owner->m_ActID, -1);
	g_lpTagManager.SetTagActive(this->tag, 0);
	this->point = g_pointRegistry.AddMember(1, 0, -1, -1);
	this->pointHeld = 0;
	this->tagGlowFrom_MAYBE = 0;
	this->tagGlowTo_MAYBE = 0;
	this->trailId = -1;
	this->soundHandle = -1;
	this->tagStage = 0;
}

extern TagMarkSource g_chaseTagMark_MAYBE;

// Address: 0x00216480
TagData g_chaseTag_MAYBE = { { { { -30.0f, -18.226965f, -39.858143f }, { -30.0f, 21.773045f, -39.858143f }, { 30.0f, 21.773045f, -39.858143f }, { 30.0f, -18.226965f, -39.858143f }, { -30.0f, -18.226965f, 0.141845f }, { 30.0f, -18.226965f, -39.858143f } }, { { -1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, -1.0f, 0.0f } } }, { 0.0f, 12.080169f, -2.320136f }, { { &g_chaseTagMark_MAYBE }, 1 }, (eTAGTYPE)0, 0, { 0 }, { 0 }, { 0 } };

// Address: 0x00216538
ColliderSpherePart g_bodySphereParts[2] = {
	{ { 0.0f, 28.0f, 0.0f, 8.0f }, { 0.0f, 0.0f, 0.0f }, 4, 0x13 },
	{ { 0.0f, 8.0f, 0.0f, 8.0f }, { 0.0f, 0.0f, 0.0f }, 4, 0x13 }
};

extern ColliderSpherePart g_bodySphereParts[2];
// Address: 0x00216580
ColliderSphere g_bodySphere = { g_bodySphereParts, 2, { { 0.0f, 18.0f, 0.0f, 18.0f } } };

// Address: 0x00216598
ColliderSpherePart g_handSphereParts[1] = {
	{ { 0.0f, -5.0f, 0.0f, 5.0f }, { 0.0f, 0.0f, 0.0f }, 4, 0x13 }
};

extern ColliderSpherePart g_handSphereParts[1];
// Address: 0x002165BC
ColliderSphere g_handSphere = { g_handSphereParts, 1, { { 0.0f, -5.0f, 0.0f, 5.0f } } };

// Address: 0x002165D4
D3DVECTOR g_headOffset_MAYBE = { 0.0f, 0.16f, -3.15f };

extern D3DVECTOR g_effectOffset_MAYBE;
// Address: 0x002165E0
D3DVECTOR g_effectOffset_MAYBE = { -0.002f, 0.506f, -0.9143f };

// The states by their number (the field at 0x08). The table lists the address
// of 0x000CE220 and of 0x000CE240 twice: the linker folded the identical
// bodies of two states each.
// Address: 0x002165F0
ChaseWalkerState_MAYBE g_chaseWalkerStates_MAYBE[29] = {
	&CChaseWalker_MAYBE::State0, &CChaseWalker_MAYBE::State1, &CChaseWalker_MAYBE::State2, &CChaseWalker_MAYBE::State3,
	&CChaseWalker_MAYBE::State4, &CChaseWalker_MAYBE::State5, &CChaseWalker_MAYBE::State6, &CChaseWalker_MAYBE::State7,
	&CChaseWalker_MAYBE::State8, &CChaseWalker_MAYBE::State9, &CChaseWalker_MAYBE::State10, &CChaseWalker_MAYBE::State11,
	&CChaseWalker_MAYBE::State12, &CChaseWalker_MAYBE::State13, &CChaseWalker_MAYBE::State14, &CChaseWalker_MAYBE::State15,
	&CChaseWalker_MAYBE::State16, &CChaseWalker_MAYBE::State17, &CChaseWalker_MAYBE::States18And26, &CChaseWalker_MAYBE::State19,
	&CChaseWalker_MAYBE::State20, &CChaseWalker_MAYBE::States21And24, &CChaseWalker_MAYBE::State22, &CChaseWalker_MAYBE::State23,
	&CChaseWalker_MAYBE::States21And24, &CChaseWalker_MAYBE::State25, &CChaseWalker_MAYBE::States18And26, &CChaseWalker_MAYBE::State27,
	&CChaseWalker_MAYBE::State28
};

// Address: 0x000CEC70
// Status: matching
// Stops the sound and the effect, takes the point, the tag and the colliders
// back and deletes the models.
CChaseWalker_MAYBE::~CChaseWalker_MAYBE() {
	ForgetContacts(this);
	for (int i = 0; i < 8; i++) {
		if (s_posedAt[i].walker == this) {
			s_posedAt[i].walker = NULL;
		}
	}
	this->owner->StopSoundHandle(&this->soundHandle);
	if (this->headEffect_MAYBE >= 0) {
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			manager->DeleteEffect(this->headEffect_MAYBE);
		}
	}
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->handR.collider) {
		g_collisionManager.freeCollider(this->handR.collider);
	}
	if (this->handL.collider) {
		g_collisionManager.freeCollider(this->handL.collider);
	}
	if (this->body.collider) {
		g_collisionManager.freeCollider(this->body.collider);
	}
	operator_delete_wrapper(this->pose1);
	operator_delete_wrapper(this->pose2);
	delete this->cloth2_MAYBE;
	delete this->cloth1_MAYBE;
}

// Address: 0x000CED90
// Status: matching
// Slot 0, once per frame: tells the sounds when the object comes into the
// player's reach, runs the state, draws the colliders and the tag.
void CChaseWalker_MAYBE::Update() {
	if (!g_frame) {
		// whether the player has come up to it is looked at, and its sound asked for, once a frame
	} else if (this->owner->position.y - 15.0f < g_missionPlayer->playerPosition.y) {
		if (!(this->owner->flags & 0x1000000)) {
			this->owner->RunCallback(8, &this->owner->position);
			this->owner->flags |= 0x1000000;
		}
	} else {
		this->owner->flags &= ~0x1000000;
	}
	this->position = this->owner->position;
	this->angle = this->owner->angles.y;
	(this->*g_chaseWalkerStates_MAYBE[this->state])();
	if (g_frame) {
		this->timer--;
		// The animation steps once a frame (it is not made for the ticks), from the owner's move of a frame: above
		// 60 Hz that is the move since the last pose, at 60 Hz the move of this Update as it was.
		int kept = -1;
		for (int i = 0; i < 8; i++) {
			if (s_posedAt[i].walker == this) {
				kept = i;
			}
		}
		if (kept >= 0 && g_step != 1.0f) {
			this->position = s_posedAt[kept].place;
		}
		this->PoseModel();
		for (int i = 0; i < 8 && kept < 0; i++) {
			if (s_posedAt[i].walker == NULL) {
				kept = i;
			}
		}
		if (kept >= 0) {
			s_posedAt[kept].walker = this;
			s_posedAt[kept].place = this->owner->position;
		}
	}
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	ProportionalScale(2.0f);
	Progress * model = this->parts[0];
	model->Animate(this->pose1, 0.0f);
	// the cloth steps once a frame (CClothGrid_MAYBE is not made for the ticks)
	if (g_frame) {
		PushMatrix();
		model->LoadMeshMatrix(0xA);
		this->cloth1_MAYBE->StepNodes();
		model->LoadMeshMatrix(1);
		D3DVECTOR4 sphere;
		TransformVertex(&sphere.x, &g_clothPoint1_MAYBE.x);
		sphere.w = 3.1603f;
		this->cloth2_MAYBE->AddVector(&sphere);
		model->LoadMeshMatrix(2);
		TransformVertex(&sphere.x, &g_clothPoint2_MAYBE.x);
		sphere.w = 3.4805f;
		this->cloth2_MAYBE->AddVector(&sphere);
		model->LoadMeshMatrix(9);
		this->cloth2_MAYBE->StepNodes();
		PopMatrix();
	}
	if (!(this->owner->flags & 0x8000000)) {
		this->UpdateColliders();
		if (g_frame && this->tag != -1) {
			if (this->mode >= 2) {
				model->LoadMeshMatrix(8);
				g_lpTagManager.SetTagActive(this->tag, 1);
				g_missionGeometry->RefreshTagPosition(this->tag);
				PopMatrix();
				return;
			}
			g_lpTagManager.SetTagActive(this->tag, 0);
		}
	}
	PopMatrix();
}

// Address: 0x000CEF60
// Status: matching
// State 1: once the object is seen, goes to the state that the animation
// of its kind starts with.
void CChaseWalker_MAYBE::State1() {
	if (this->owner->flags & 0x1000000) {
		this->animationState = g_sequenceAnimations[this->sequenceIndex];
		this->timer = g_sequenceTimers[this->sequenceIndex];
		this->state = g_sequenceStates[this->sequenceIndex];
	}
}

// Address: 0x000CEFA0
// Status: matching
// State 2: as state 1; until it is seen the object goes toward its place and
// goes to state 1 when it is within 10 units of it.
void CChaseWalker_MAYBE::State2() {
	if (this->owner->flags & 0x1000000) {
		this->animationState = g_sequenceAnimations[this->sequenceIndex];
		this->timer = g_sequenceTimers[this->sequenceIndex];
		this->state = g_sequenceStates[this->sequenceIndex];
		return;
	}
	if (this->MoveTowardPoint(&this->owner->home) < 10.0f) {
		this->state = 1;
		this->animationState = 0;
	}
}

// Address: 0x000CF010
// Status: matching
// State 3: waits 120 frames, then goes to state 1.
void CChaseWalker_MAYBE::State3() {
	if (g_frame && ++this->counter > 0x78) {
		this->state = 1;
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF030
// Status: matching
// State 4: when the timer has run out goes to state 3 with the next
// animation; otherwise goes toward the player and attacks (state 5) when it
// is within 10 units or faces the player within 30.
void CChaseWalker_MAYBE::State4() {
	if (this->timer <= 0) {
		this->sequenceIndex++;
		this->state = 3;
		this->animationState = 0;
		this->counter = 0;
		this->ReactToBoostTouch();
		return;
	}
	if (this->owner->flags & 0x1000000) {
		float distance = this->MoveTowardPoint(&g_missionPlayer->playerPosition);
		if (distance < 30.0f) {
			if (distance > 10.0f) {
				D3DVECTOR forward;
				D3DVECTOR toPlayer;
				forward.x = 0.0f;
				forward.y = 0.0f;
				forward.z = 1.0f;
				vDiff(&toPlayer, &g_missionPlayer->playerPosition, &this->owner->position);
				vNormalized(&toPlayer, &toPlayer);
				PushIdentityMatrix();
				RotateY(this->owner->angles.y);
				TransformNormal(&forward.x, &forward.x);
				PopMatrix();
				if (!(vDot(&toPlayer, &forward) > 0.8f)) {
					this->ReactToBoostTouch();
					return;
				}
			}
			this->state = 5;
			this->animationState = 0;
			this->counter = 0;
		}
	} else {
		this->state = 2;
		this->animationState = 1;
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF170
// Status: matching
// State 5: after 30 frames starts the attack: the effects on the hands and
// the sound, and goes to state 6.
void CChaseWalker_MAYBE::State5() {
	if (g_frame && ++this->counter > 30.0f) {
		D3DVECTOR place;
		this->state = 6;
		this->animationState = 2;
		PushMatrix();
		SetTranslateTransformedCoord(&this->owner->position.x);
		RotateY(this->owner->angles.y + 0x8000);
		ProportionalScale(2.0f);
		this->parts[0]->Animate(this->pose1, 0.0f);
		this->parts[0]->LoadMeshMatrix(0xF);
		TranslateY(-5.0f);
		TransformVertex(&place.x, NULL);
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			this->handEffectA_MAYBE = manager->CreateEffect(0x54, &place, NULL);
		}
		this->parts[0]->LoadMeshMatrix(0x13);
		TranslateY(-5.0f);
		TransformVertex(&place.x, NULL);
		manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			this->handEffectB_MAYBE = manager->CreateEffect(0x54, &place, NULL);
		}
		PopMatrix();
		this->owner->RunCallback(0x44, &this->owner->position);
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF2A0
// Status: matching
// State 7: for the record's kind 2 goes to state 8, starts its effect and
// its sound.
void CChaseWalker_MAYBE::State7() {
	if (this->animationPhase == 2) {
		D3DVECTOR place;
		this->state = 8;
		this->animationState = 4;
		this->counter = 0;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->owner->position.x);
		RotateY(this->owner->angles.y + 0x8000);
		ProportionalScale(2.0f);
		this->parts[0]->Animate(this->pose1, 0.0f);
		this->parts[0]->LoadMeshMatrix(0xB);
		TransformVertex(&place.x, &g_effectOffset_MAYBE.x);
		PopMatrix();
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			this->handEffectA_MAYBE = manager->CreateEffect(0x55, &place, NULL);
		}
		this->owner->RunCallback(0x40, &place);
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF370
// Status: matching
// State 8: for the record's kind 2 replaces the action of the trail by a new
// one and goes to state 9; otherwise keeps the effect on the model.
void CChaseWalker_MAYBE::State8() {
	D3DVECTOR place;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	ProportionalScale(2.0f);
	this->parts[0]->Animate(this->pose1, 0.0f);
	this->parts[0]->LoadMeshMatrix(0xB);
	TransformVertex(&place.x, &g_effectOffset_MAYBE.x);
	if (this->animationPhase == 2) {
		this->state = 9;
		this->animationState = 5;
		CActBase * action = g_lpActMan->GetAction((eACTID)this->trailId);
		if (action) {
			action->SetDelete(action);
			action->SetDeleteChild(action->m_lpChild);
		}
		this->trailId = MakeTrailEffect(this->owner, &place);
		CMotionTrail * trail = (CMotionTrail *)g_lpActMan->GetAction((eACTID)this->trailId);
		if (trail) {
			trail->SetEndpoints(&place, &g_missionPlayer->olderPositionCopy);
		}
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			this->handEffectA_MAYBE = manager->CreateEffect(0x56, &place, NULL);
		}
		this->owner->RunCallback(0x43, &this->owner->position);
	} else {
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			manager->SetDirection(this->handEffectA_MAYBE, &place);
		}
		this->ReactToBoostTouch();
	}
	PopMatrix();
}

// Address: 0x000CF4E0
// Status: matching
// State 9: while nothing has touched the object follows the trail to the
// player and goes to state 10 when it has ended; when something has touched
// it takes the trail and the effect away.
void CChaseWalker_MAYBE::State9() {
	if (!this->ReactToBoostTouch()) {
		D3DVECTOR place;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->owner->position.x);
		RotateY(this->owner->angles.y + 0x8000);
		ProportionalScale(2.0f);
		this->parts[0]->Animate(this->pose1, 0.0f);
		this->parts[0]->LoadMeshMatrix(0xB);
		TransformVertex(&place.x, &g_effectOffset_MAYBE.x);
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			manager->SetDirection(this->handEffectA_MAYBE, &place);
		}
		PopMatrix();
		CMotionTrail * trail = (CMotionTrail *)g_lpActMan->GetAction((eACTID)this->trailId);
		if (trail) {
			// the trail's end is on the player: between frames where the player is now, not the frame's sample
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
			trail->SetEndpoints(&place, g_step != 1.0f && player != NULL ? &player->position : &g_missionPlayer->playerPosition);
			if (!trail->IsNotEnded()) {
				trail->SetDelete(trail);
				trail->SetDeleteChild(trail->m_lpChild);
				this->trailId = -1;
				this->state = 0xA;
				this->animationState = 6;
			}
		}
	} else {
		CMotionTrail * trail = (CMotionTrail *)g_lpActMan->GetAction((eACTID)this->trailId);
		if (trail) {
			trail->RequestStop();
			this->trailId = -1;
		}
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager) {
			manager->DeleteEffect(this->handEffectA_MAYBE);
		}
	}
}

// Address: 0x000CF640
// Status: matching
// State 10: for the record's kind 2 takes the next animation and goes to
// state 3 (state 2 when the object is not seen).
void CChaseWalker_MAYBE::State10() {
	if (this->animationPhase == 2) {
		this->sequenceIndex++;
		this->counter = 0;
		if (this->owner->flags & 0x1000000) {
			this->state = 3;
			this->animationState = 0;
		} else {
			this->state = 2;
			this->animationState = 1;
		}
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF690
// Status: matching
// State 11: for the record's kind 2 goes to state 12 and starts its sound.
void CChaseWalker_MAYBE::State11() {
	if (this->animationPhase == 2) {
		this->state = 0xC;
		this->animationState = 8;
		this->counter = 0;
		this->owner->RunCallback(0x41, &this->owner->position);
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF6D0
// Status: matching
// State 12: for the record's kind 2 goes to state 13, makes the effect on
// the model and starts its sound.
void CChaseWalker_MAYBE::State12() {
	if (this->animationPhase == 2) {
		D3DVECTOR place;
		this->state = 0xD;
		this->animationState = 9;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->owner->position.x);
		RotateY(this->owner->angles.y + 0x8000);
		ProportionalScale(2.0f);
		this->parts[0]->Animate(this->pose1, 0.0f);
		this->parts[0]->LoadMeshMatrix(8);
		TransformVertex(&place.x, NULL);
		PopMatrix();
		this->flickerId = (eACTID)MakeFlickerEffect(this->owner, &place);
		this->owner->RunCallback(0x42, &this->owner->position);
	} else {
		this->ReactToBoostTouch();
	}
}

// Address: 0x000CF790
// Status: matching
// State 14: waits 120 frames, then takes the first animation again.
void CChaseWalker_MAYBE::State14() {
	if (g_frame && ++this->counter > 0x78) {
		this->sequenceIndex = 0;
		this->counter = 0;
		if (this->owner->flags & 0x1000000) {
			this->state = 3;
			this->animationState = 0;
		} else {
			this->state = 2;
			this->animationState = 1;
		}
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF7E0
// Status: matching
// State 15: adds the fall to the field at 0x18; leaves the state for the one
// of the animation of the kind when the object is seen (state 2 when not).
void CChaseWalker_MAYBE::State15() {
	this->fallDistance = this->owner->verticalSpeed * g_step + this->fallDistance;
	if (this->animationState != 0xB) {
		this->owner->flags &= ~0x4000000;
		if (this->owner->flags & 0x1000000) {
			this->animationState = g_sequenceAnimations[this->sequenceIndex];
			this->timer = g_sequenceTimers[this->sequenceIndex];
			this->state = g_sequenceStates[this->sequenceIndex];
		} else {
			this->state = 2;
			this->animationState = 1;
		}
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF850
// Status: matching
// State 16: as state 15, for the animation 0xC.
void CChaseWalker_MAYBE::State16() {
	this->fallDistance = this->owner->verticalSpeed * g_step + this->fallDistance;
	if (this->animationState != 0xC) {
		this->owner->flags &= ~0x4000000;
		if (this->owner->flags & 0x1000000) {
			this->animationState = g_sequenceAnimations[this->sequenceIndex];
			this->timer = g_sequenceTimers[this->sequenceIndex];
			this->state = g_sequenceStates[this->sequenceIndex];
		} else {
			this->state = 2;
			this->animationState = 1;
		}
	}
	this->ReactToBoostTouch();
}

// Address: 0x000CF8C0
// Status: matching
// State 17: falls; goes to state 18 when it is on the ground and the kind
// is 2.
void CChaseWalker_MAYBE::State17() {
	this->StepWithFall();
	if (this->animationPhase == 2 && !(this->owner->flags & 0x80)) {
		this->state = 0x12;
		this->animationState = 0xE;
		this->owner->speed = 0;
	}
}

// Address: 0x000CF900
// Status: matching
// State 20: as state 17, goes to state 21.
void CChaseWalker_MAYBE::State20() {
	this->StepWithFall();
	if (this->animationPhase == 2 && !(this->owner->flags & 0x80)) {
		this->state = 0x15;
		this->animationState = 0x10;
		this->owner->speed = 0;
	}
}

// Address: 0x000CF940
// Status: matching
// State 23: as state 17, goes to state 24.
void CChaseWalker_MAYBE::State23() {
	this->StepWithFall();
	if (this->animationPhase == 2 && !(this->owner->flags & 0x80)) {
		this->state = 0x18;
		this->animationState = 0x12;
		this->owner->speed = 0;
	}
}

// Address: 0x000CF980
// Status: matching
// State 25: as state 17, goes to state 26.
void CChaseWalker_MAYBE::State25() {
	this->StepWithFall();
	if (this->animationPhase == 2 && !(this->owner->flags & 0x80)) {
		this->state = 0x1A;
		this->animationState = 0x14;
		this->owner->speed = 0;
	}
}

// Address: 0x000CF9C0
// Status: matching
// Makes the state machine for a mission object of this kind and puts the
// place and the heading of the record into the object.
void __cdecl MakeStateMachine(CFlock * object, MissionRecord * record) {
	CChaseWalker_MAYBE * machine = new CChaseWalker_MAYBE(object);
	object->m_ActFlag = (eACTFLAG)(object->m_ActFlag | 0x8004);
	machine->owner = object;
	MissionRecordData * data = record->data;
	object->home = data->position;
	object->position = data->position;
	object->angles.y = data->targetAngles.x;
	object->walker = machine;
	object->callback = PlaySoundForKind;
}

// Address: 0x000CFA70
// Status: matching
// CChaseWalker_MAYBE::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00216664
int g_sequenceStates[5] = { 4, 7, 7, 4, 0xb };

// Address: 0x00216678
int g_sequenceTimers[5] = { 0x4b0, 0, 0, 0x12c, 0 };

// Address: 0x0021668C
int g_sequenceAnimations[5] = { 1, 3, 3, 1, 7 };

// Address: 0x002166A0
D3DVECTOR g_clothPoint2_MAYBE = { -0.002f, 2.026f, -0.0081f };

// Address: 0x002166AC
D3DVECTOR g_clothPoint1_MAYBE = { -0.002f, 0.3996f, -0.6527f };
