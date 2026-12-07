/* JSRF Decompilation: JSRF/Effect/CMotionTrail.cpp
Object 0x000CFA90-0x000D067F: the effect CMotionTrail (vtable 0x001CE3B8)
and the strip CMotionTrailStrip (vtable 0x001CE3F8) of which it owns eight.
*/

#include <string.h>
#include "CMotionTrail.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Core/TickRate.hpp"

// The sphere of the colliders of the strips (radius 1 in a sphere of radius 2)
// Address: 0x002166B8
static ColliderSpherePart g_trailSpherePart = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, 4, 0x13 };
// Address: 0x002166DC
static ColliderSphere g_trailSphere = { &g_trailSpherePart, 1, { 0.0f, 0.0f, 0.0f, 2.0f } };

// Address: 0x000D01A0
// Status: matching
CMotionTrail::CMotionTrail(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, D3DVECTOR * position) : CActBase(lpParent, ActID, Flags) {
	// The file in a local fixes which register keeps this.
	void * file = FileGet(eFILETYPE_ENEMY, 0x13, 0, 0);
	this->texture = ((EnemyFile *)file)->data->texture;
	this->state = 0;
	this->start = *position;
	this->frames = 1;
	this->alpha = 1.0f;
	this->flags = 0;
	UINT angle = 0;
	CMotionTrailStrip * * slot = this->strips;
	for (; angle < 0x10000; angle += 0x2000) {
		float direction[3] = { 0.0f, 0.707f, -0.707f };
		PushMatrix();
		RotateZ(angle + 0x1000);
		TransformNormal(direction, direction);
		PopMatrix();
		*slot = new CMotionTrailStrip(this, (D3DVECTOR *)direction, angle);
		slot++;
	}
}

// Address: 0x000CFA90
// Status: matching
CMotionTrail::~CMotionTrail() {
	for (int i = 0; i < 8; i++) {
		delete this->strips[i];
	}
}

// Address: 0x000D02D0
// Status: matching
// CMotionTrail::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000D02F0
// Status: matching
void CMotionTrail::DrawListDefault(unsigned phase) {
	if (phase == 0xB && this->frames > 1) {
		if (g_lighting) {
			g_lighting = FALSE;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(this->texture)) {
			g_texIndexPerStage[0] = g_textureSlots.getTexIndex(this->texture);
			g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(this->texture));
		}
		g_pMGameGLInterface->SetBlendFunc(0x302, 1);
		g_pMGameGLInterface->SetCullMode(0);
		for (int i = 0; i < 8; i++) {
			this->strips[i]->DrawStrip();
		}
		g_pMGameGLInterface->SetCullMode(1);
		g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
	}
}

// Address: 0x000CFB00
// Status: matching
void CMotionTrail::SetEndpoints(D3DVECTOR * start, D3DVECTOR * end) {
	this->start = *start;
	this->end = *end;
}

// Address: 0x000CFB40
// Status: matching
// Whether bit 0 of the flags is clear. Written as a test with two returns:
// VC7 turns it into mov al; not al; movzx; and. A computed `~flags & 1` (in
// any width) zeroes eax first instead.
BOOL CMotionTrail::IsNotEnded() {
	if (!(this->flags & 1)) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x000CFB50
// Status: matching
void CMotionTrail::RequestStop() {
	if (this->state == 0) {
		this->state = 1;
	}
	this->flags |= 2;
}

// Address: 0x000CFB70
// Status: matching
// The strip of the effect that leaves its start in the direction. The handle
// stays uninitialized when the mission manager does not exist (the
// destructor then tests garbage).
CMotionTrailStrip::CMotionTrailStrip(CMotionTrail * owner, D3DVECTOR * direction, int phase) {
	this->owner = owner;
	this->points[0] = owner->start;
	vNormalized(&this->direction, direction);
	this->turnRate = 0;
	this->phase = phase;
	for (int i = 0; i < 10; i++) {
		this->queries[i].collider = g_collisionManager.createColliderSphere(&g_trailSphere);
		this->queries[i].mask1 = 0x10;
		this->queries[i].mask2 = 0x400;
		this->queries[i].results = NULL;
	}
	g_pMGameGLInterface->CreateBuffers(0x142, 0x4B0, 0, 0, &this->buffer);
	float inverse[4];
	vInverse((D3DVECTOR *)inverse, direction);
	CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (manager != NULL) {
		this->handle = manager->CreateEffect(0x83, &this->points[0], (D3DVECTOR *)inverse);
	}
}

// Address: 0x000D03F0
// Status: matching
// CMotionTrailStrip::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000D0410
// Status: matching
// Both arrays are indexed: the walking pointers VC7 makes of them are its own, and written out in the
// source they move the lea of the query pointer above the loop test.
// Follows the effect: copies its start into the first point, extends the
// trail while it is short and offers the points near the player to the
// collision manager (at most ten).
void CMotionTrailStrip::UpdateStrip() {
	this->points[0] = this->owner->start;
	if (this->owner->frames < 600) {
		if (g_frame) {
			this->SwayDirection();
			this->ExtendTrail();
		} else if (this->owner->state == 0 && this->owner->frames > 1) {
			// between frames the newest point goes on along the direction, and the effect at the trail's end with it
			D3DVECTOR * head = &this->points[this->owner->frames - 1];
			vAddProd(head, &this->direction, 1.6203704f * g_step);
			CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
			if (manager != NULL) {
				manager->SetDirection(this->handle, head);
			}
		}
	}
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
	UINT count = 0;
	if (player != NULL && player->invulnerableTimer == 0 && this->owner->alpha > 0.5f) {
		for (UINT i = 0; i < this->owner->frames; i++) {
			if (vDistSquared(&g_missionPlayer->playerPosition, &this->points[i]) < 400.0f) {
				ColliderSphere * collider = this->queries[count].collider;
				ColliderSpherePart * part = collider->parts;
				*(D3DVECTOR *)&collider->bounds = this->points[i];
				*(D3DVECTOR *)&part->sphere = this->points[i];
				g_collisionManager.addColliderSphereQuery(&this->queries[count]);
				count++;
				if (count >= 10) {
					return;
				}
			}
		}
	}
}

// Address: 0x000D0530
// Status: matching
int MakeTrailEffect(CActBase * parent, D3DVECTOR * position) {
	int ActID = g_lpActMan->GetFreeActionID(eACTID_EFFECT_MIN, eACTID_EFFECT_MAX);
	if (ActID >= 0) {
		new CMotionTrail(parent, (eACTID)ActID, (eACTFLAG)0x800, position);
		return ActID;
	}
	return -1;
}

// Address: 0x000D05C0
// Status: matching
void CMotionTrail::Exec0Default() {
	TICK_EVERY(this);
	switch (this->state) {
	case 2:
		this->flags |= 1;
		if (this->flags & 2) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
		this->state++;
		break;
	case 1:
		for (int i = 0; i < 8; i++) {
			this->strips[i]->UpdateStrip();
		}
		this->alpha -= (1.0f / 60.0f) * g_step;
		if (this->alpha <= 0.0f) {
			this->alpha = 0.0f;
			this->state = 2;
		}
		break;
	case 0:
		for (int i = 0; i < 8; i++) {
			this->strips[i]->UpdateStrip();
		}
		// a point a frame
		if (g_frame) {
			this->frames++;
			if (this->frames >= 600) {
				this->frames = 600;
				this->state = 1;
			}
		}
		break;
	}
}

// Address: 0x000CFC70
// Status: matching
CMotionTrailStrip::~CMotionTrailStrip() {
	if (this->handle >= 0) {
		CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (manager != NULL) {
			manager->DeleteEffect(this->handle);
		}
	}
	if (this->buffer != NULL) {
		this->buffer->Release();
	}
	for (int i = 0; i < 10; i++) {
		if (this->queries[i].collider != NULL) {
			g_collisionManager.freeCollider(this->queries[i].collider);
		}
	}
}

// Address: 0x000CFCE0
// Status: matching
// Draws the strip: a ribbon of two vertices per point (and a closing pair),
// written in the scratch pad and copied into the buffer.
void CMotionTrailStrip::DrawStrip() {
	MotionTrailVertex * vertex = (MotionTrailVertex *)&g_scratchPad;
	DWORD colour = ((int)(this->owner->alpha * 255.0f) << 24) | 0xFFFFFF;
	D3DVECTOR previous;
	PushMatrix();
	SetTranslateTransformedCoord(&this->points[0].x);
	TransformVertex(&previous.x, NULL);
	PopMatrix();
	UINT i = 1;
	if (this->owner->frames > i) {
		do {
			D3DVECTOR current;
			PushMatrix();
			SetTranslateTransformedCoord(&this->points[i].x);
			TransformVertex(&current.x, NULL);
			PopMatrix();
			D3DVECTOR side;
			vDiff(&side, &current, &previous);
			if (vNormalizedEx(&side, &side) > 0.0f) {
				D3DVECTOR normal;
				vNormalized(&normal, &previous);
				vVecProd(&side, &side, &normal);
				vNormalized(&side, &side);
			} else {
				side.x = 1.0f;
				side.y = 0.0f;
				side.z = 0.0f;
			}
			vProd(&side, &side, 2.0f);
			vSum(&vertex->position, &previous, &side);
			float u = (float)i;
			vertex->u = u;
			vertex->v = 0.0f;
			vertex->colour = colour;
			vertex++;
			vDiff(&vertex->position, &previous, &side);
			vertex->u = u;
			vertex->v = 1.0f;
			vertex->colour = colour;
			vertex++;
			if (i < this->owner->frames - 1) {
				previous = current;
			} else {
				vCopy(&vertex->position, &current);
				vertex->u = u;
				vertex->v = 0.0f;
				vertex->colour = colour;
				vertex++;
				vCopy(&vertex->position, &current);
				vertex->u = u;
				vertex->v = 1.0f;
				vertex->colour = colour;
				vertex++;
			}
			i++;
		} while (i < this->owner->frames);
	}
	if (this->buffer->LockVertices((BYTE * *)&vertex, 0) >= 0) {
		memcpy(vertex, &g_scratchPad, this->owner->frames * sizeof(MotionTrailVertex) * 2);
		this->buffer->UnlockVertices();
	}
	PushIdentityMatrix();
	g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
	this->buffer->SelectVertexShader();
	this->buffer->SetStreamSource(0);
	this->buffer->DrawTriangleStrip(this->owner->frames * 2 - 2);
	PopMatrix();
}

// Address: 0x000CFFE0
// Status: matching
// Extends the trail by a point (1.62 along the direction), turning the
// direction toward the end of the effect first.
void CMotionTrailStrip::ExtendTrail() {
	UINT frames = this->owner->frames;
	D3DVECTOR toEnd;
	vDiff(&toEnd, &this->owner->end, &this->points[frames - 1]);
	if (vNormalizedEx(&toEnd, &toEnd) > 0.0f) {
		float dot = vDot(&toEnd, &this->direction);
		if (FAbs(dot) < 0.999f) {
			MGLROTATE rotation;
			vVecProd((D3DVECTOR *)rotation.axis, &this->direction, &toEnd);
			vNormalized((D3DVECTOR *)rotation.axis, (D3DVECTOR *)rotation.axis);
			int angle = ASin(dot) & 0xFFFF;
			rotation.angle = g_missionGeometry->MoveAngleTowards(0, angle, this->turnRate);
			PushMatrix();
			Rotate(&rotation);
			TransformNormal(&this->direction.x, &this->direction.x);
			PopMatrix();
		}
	}
	this->points[frames] = this->points[frames - 1];
	D3DVECTOR * next = &this->points[frames];
	// the new point starts this tick's part of the way along and goes the rest of it over the frame's other ticks
	// (UpdateStrip); the last point of all is whole at once, the trail growing no more after it
	vAddProd(next, &this->direction, frames + 1 >= 600 ? 1.6203704f : 1.6203704f * g_step);
	vInverse(&toEnd, &this->direction);
	CEffectManager * manager = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (manager != NULL) {
		if (next != NULL) {
			manager->SetDirection(this->handle, next);
		}
		manager->SetNormal(this->handle, &toEnd);
	}
}

// Address: 0x000D0140
// Status: matching
// Sways the direction once the trail is longer than 30 points.
void CMotionTrailStrip::SwayDirection() {
	if ((double)this->owner->frames > 30.0) {
		this->turnRate = 0x16C - (int)(Cos(this->phase) * -182.0f);
		this->phase += 0x111;
	}
}
