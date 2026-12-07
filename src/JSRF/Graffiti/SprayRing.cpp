/* JSRF Decompilation: JSRF/Graffiti/SprayRing.cpp
Object 0x000EAD20-0x000EB283: the action CSprayRing (vtable 0x001CEE90),
derived from CActBase, a ring of 8.0 radius that grows and fades around a
place: the constructor (0x000EAD20), the destructor (0x000EADE0), the draw
(0x000EAE40, slot 3; in the pass 11 it draws the model with the vertex shader
of CMusashi), the method that puts the three spheres of the collider on the
ring (0x000EAFC0), the function that makes the action (0x000EB160), the scalar
deleting destructor (0x000EB1E0) and Exec0Default (0x000EB200, slot 1).
*/

#include "SprayRing.hpp"
#include "../CMusashi.hpp"
#include "../Core/TickRate.hpp"

// The three spheres of the collider and the collider itself
// Address: 0x00219260
static ColliderSpherePart g_sprayRingSpheres[3] = {
	{ { 0.0f, 0.0f, 0.0f, 1.5f }, { 0.0f, 0.0f, 0.0f }, 6, 0xC },
	{ { 0.0f, 0.0f, 0.0f, 1.5f }, { 0.0f, 0.0f, 0.0f }, 6, 0xC },
	{ { 0.0f, 0.0f, 0.0f, 1.5f }, { 0.0f, 0.0f, 0.0f }, 6, 0xC }
};
// Address: 0x002192CC
static ColliderSphere g_sprayRingSphere = { g_sprayRingSpheres, 3, { 0.0f, 0.0f, 0.0f, 4.5f } };

// The three corners of the ring, transformed to the place of the action
// Address: 0x002192E4
static D3DVECTOR g_sprayRingCorners[3] = {
	{ 0.0f, 0.0f, 0.0f },
	{ -3.0f, 0.0f, 0.0f },
	{ 3.0f, 0.0f, 0.0f }
};

// Address: 0x000EAD20
// Status: matching
CSprayRing::CSprayRing(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, D3DVECTOR * position)
	: CActBase(lpParent, ActID, Flags) {
	EnemyFile * file = (EnemyFile *)FileGet(eFILETYPE_ENEMY, 0xC, 0, 0);
	this->model = file->models[5];
	this->position = *position;
	this->radiusFade.x = 0.0f;
	this->radiusFade.y = 1.0f;
	this->radiusFade.z = 0.0f;
	this->body.collider = g_collisionManager.createColliderSphere(&g_sprayRingSphere);
	this->body.mask1 = 0x40;
	this->body.mask2 = 0x400;
}

// Address: 0x000EB1E0
// Status: matching
// CSprayRing::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000EB200
// Status: matching
// Grows the ring; after 300 frames deletes the action and its children, from
// 200 on fades it out, and while it is visible puts the spheres on it.
void CSprayRing::Exec0Default() {
	TICK_EVERY(this);
	float radius = this->radiusFade.x + 1.1574074f * g_step;
	this->radiusFade.x = radius;
	if (radius > 300.0f) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	} else if (radius > 200.0f) {
		this->radiusFade.y = 1.0f - (radius - 200.0f) * 0.01f;
	}
	if (this->radiusFade.y > 0.5f) {
		this->PlaceColliderSpheres();
	}
}

// Slots 12 and 15: bodies that the linker folded into 0x000B3DE0
inline void CSprayRing::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CSprayRing::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CSprayRing::Exec1Default() {
}

// Address: 0x000EADE0
// Status: matching
CSprayRing::~CSprayRing() {
	if (this->body.collider != NULL) {
		g_collisionManager.freeCollider(this->body.collider);
	}
}

// Address: 0x000EAE40
// Status: matching
// Slot 3: in the pass 11 draws the model, with the vertex shader of CMusashi
// that the context 0x548 holds, at the place of the action.
void CSprayRing::DrawListDefault(unsigned phase) {
	if (phase == 0xB) {
		CVertexShader * shader = g_lpMusashi->listShader_MAYBE;
		if (g_lighting != FALSE) {
			g_lighting = FALSE;
			g_pMGameGLInterface->setLighting(FALSE);
		}
		SetTranslateTransformedCoord(&this->position.x);
		if (shader->SelectShader() >= 0) {
			D3DVECTOR4 first;
			D3DVECTOR4 second;
			first.x = 0.0f;
			first.y = 0.0f;
			first.z = 0.0f;
			first.w = this->radiusFade.x;
			second.x = 1.0f;
			second.y = 1.0f;
			second.z = 1.0f;
			second.w = this->radiusFade.y;
			shader->SetShaderConstant(0, &first, 1);
			shader->SetShaderConstant(1, &second, 1);
			shader->SetShaderConstant(2, NULL, 2);
			shader->SetShaderConstant(6, NULL, 3);
			g_pMGameGLInterface->SetBlendFunc(0x302, 1);
			if (g_texIndexPerStage[0] != this->model->GetPartTexture(this->model->meshes->parts->partTextureIndex)) {
				g_texIndexPerStage[0] = this->model->GetPartTexture(this->model->meshes->parts->partTextureIndex);
				g_pMGameGLInterface->setTextureByIndex(0, this->model->GetPartTexture(this->model->meshes->parts->partTextureIndex));
			}
			this->model->entryList->DrawBufferEntry(this->model->meshes->entry);
			g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
			shader->ClearShaderHandle();
		}
	}
}

// Address: 0x000EAFC0
// Status: matching
// The reach of the ring is a float local where it is first passed on: its conversion leaves no code, but it is one
// more entry in the first 81 that the compiler schedules together, which end between the address of the second
// sphere's place and the first word of its corner. The spheres are copied as whole vectors.
// Turns the ring toward the player and puts the three spheres of the
// collider on it: the first corner of the ring is the middle of the first
// sphere, the other two are pushed out from the place of the action by the
// radius plus 8.0.
void CSprayRing::PlaceColliderSpheres() {
	ColliderSpherePart * parts = this->body.collider->parts;
	D3DVECTOR direction;
	D3DVECTOR first;
	D3DVECTOR second;
	D3DVECTOR third;
	vDiff(&direction, &g_missionPlayer->playerPosition, &this->position);
	int angle = ATan(direction.x, direction.z);
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(angle);
	float reach = this->radiusFade.x + 8.0f;
	TranslateZ(reach);
	TransformVertex(&first.x, &g_sprayRingCorners[0].x);
	TransformVertex(&second.x, &g_sprayRingCorners[1].x);
	TransformVertex(&third.x, &g_sprayRingCorners[2].x);
	PopMatrix();
	*(D3DVECTOR *)&this->body.collider->bounds = first;
	vNormalized(&parts[0].offset, &direction);
	*(D3DVECTOR *)&parts[0].sphere = first;
	vDiff(&direction, &second, &this->position);
	vMultNorm(&direction, &direction, this->radiusFade.x + 8.0f);
	vSum(&second, &this->position, &direction);
	vNormalized(&parts[1].offset, &direction);
	*(D3DVECTOR *)&parts[1].sphere = second;
	vDiff(&direction, &third, &this->position);
	vMultNorm(&direction, &direction, this->radiusFade.x + 8.0f);
	vSum(&third, &this->position, &direction);
	vNormalized(&parts[2].offset, &direction);
	*(D3DVECTOR *)&parts[2].sphere = third;
	g_collisionManager.addColliderSphereQuery(&this->body);
}

// Address: 0x000EB160
// Status: matching
// Makes the action at a place, with the ID that the manager gives it.
void __cdecl MakeSprayRing(CFlock * object, D3DVECTOR * position) {
	int id = g_lpActMan->GetFreeActionID(eACTID_EFFECT_MIN, eACTID_EFFECT_MAX);
	if (id >= 0) {
		new CSprayRing(object, (eACTID)id, (eACTFLAG)0x800, position);
	}
}

