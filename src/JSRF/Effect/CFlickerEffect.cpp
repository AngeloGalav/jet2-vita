/* JSRF Decompilation: JSRF/Effect/CFlickerEffect.cpp
Object 0x000D0680-0x000D0A7D: the effect CFlickerEffect (vtable 0x001CE400)
and the function that makes one (0x000D09E0).
*/

#include "CFlickerEffect.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// The sphere of the collider (the radius at 0x0C of the bounds is set by the
// constructor and scaled by every update)
// Address: 0x002166F4
static ColliderSpherePart g_flickerSpherePart = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, 6, 0x13 };
// Address: 0x00216718
static ColliderSphere g_flickerSphere = { &g_flickerSpherePart, 1, { 0.0f, 0.0f, 0.0f, 1.0f } };

// Address: 0x000D0680
// Status: matching
CFlickerEffect::CFlickerEffect(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, D3DVECTOR * position) : CActBase(lpParent, ActID, Flags) {
	EnemyFile * file = (EnemyFile *)FileGet(eFILETYPE_ENEMY, 0x13, 0, 0);
	this->model1 = file->models[14];
	this->model2 = file->models[15];
	this->data = file->data;
	this->animation = (Motion *)file->animation->animation;
	this->frame = 0.0f;
	this->position = *position;
	this->scale = 1.0f;
	this->fade = 1.0f;
	this->index = 0;
	this->angle = 0;
	g_flickerSphere.bounds.w = this->model1->secondMesh->sphere.w;
	this->query.collider = g_collisionManager.createColliderSphere(&g_flickerSphere);
	this->query.mask1 = 0x40;
	this->query.mask2 = 1;
	this->query.results = NULL;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	g_collisionManager.setupSphereCollider(this->query.collider, &g_flickerSphere);
	g_collisionManager.setupSphereCollider(this->query.collider, &g_flickerSphere);
	PopMatrix();
}

// Address: 0x000D07A0
// Status: matching
CFlickerEffect::~CFlickerEffect() {
	if (this->query.collider != NULL) {
		g_collisionManager.freeCollider(this->query.collider);
	}
}

// Address: 0x000D0800
// Status: matching
// Plays the animation, flickers the texture of the second model and keeps the
// collider at the radius that the scale gives while the effect is bright.
void CFlickerEffect::Exec0Default() {
	TICK_EVERY(this);
	if (addModOrClamp(this->animation, &this->frame, 0.5f * g_step, TRUE)) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
	AnimPose out;
	SampleBonePose(this->animation, this->frame, 0, &out);
	this->scale = out.scale.x;
	if ((float)this->animation->frames - 15.0f <= this->frame) {
		this->fade -= (1.0f / 30.0f) * g_step;
	}
	// the flicker is a texture a frame; the spin turns every tick
	this->model2->partTextures[1] = this->data->keys[this->index];
	if (g_frame) {
		this->index++;
		if (this->index >= 8) {
			this->index = 0;
		}
	}
	this->angle += TickWhole(TickRest(this, 0), 0x111);
	if (this->fade > 0.3f) {
		float radius = g_flickerSphere.bounds.w * this->scale;
		this->query.collider->bounds.w = radius;
		this->query.collider->parts->sphere.w = radius;
		g_collisionManager.addColliderSphereQuery(&this->query);
	}
}

// Address: 0x000D08F0
// Status: matching
// Draw 12 stores the depth for sorting; draw 13 turns the models to the
// current view and draws them.
void CFlickerEffect::DrawListDefault(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	switch (phase) {
	case 0xD: {
		CDrawBase * view = (CDrawBase *)g_lpActMan->GetAction(g_lpActMan->m_CurrentDrawActID);
		int angles[3] = { 0 };
		if (view != NULL) {
			D3DVECTOR direction;
			vDiff(&direction, (D3DVECTOR *)view->cameraPosition, &this->position);
			g_missionGeometry->TurnTowards(angles, &direction, 0x8000);
		}
		RotateY(angles[1] + 0x8000);
		RotateX(angles[0]);
		RotateZ(this->angle);
		ProportionalScale(this->scale);
		this->model1->alphaOverride = this->fade;
		this->model1->Draw(0, 0);
		this->model2->alphaOverride = this->fade;
		this->model2->Draw(0, 0);
		break;
	}
	case 0xC: {
		D3DVECTOR vertex;
		TransformVertex(&vertex.x, NULL);
		this->m_fZ = vertex.z;
		break;
	}
	}
}

// Address: 0x000D09E0
// Status: matching
int MakeFlickerEffect(CActBase * parent, D3DVECTOR * position) {
	int ActID = g_lpActMan->GetFreeActionID(eACTID_EFFECT_MIN, eACTID_EFFECT_MAX);
	if (ActID >= 0) {
		new CFlickerEffect(parent, (eACTID)ActID, (eACTFLAG)0x1000, position);
	}
	return ActID;
}

// Address: 0x000D0A60
// Status: matching
// CFlickerEffect::`scalar_deleting_destructor', generated with the vtable.
