/* JSRF Decompilation: JSRF/Stage/CGlowProp_MAYBE.cpp
Object 0x000F08E0-0x000F0CEF: the action CGlowProp_MAYBE (vtable 0x001CEFE8, the
16 slots of CActBase; 0x78 bytes) that shows a model of the enemy file with two
effects and two looping animations.
*/

#include "CGlowProp_MAYBE.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// The place that DrawListDefault moves to and the places of the effects
// Address: 0x0021A9A4
static D3DVECTOR g_glowPropModelOffset = { 0.0f, 297.5703125f, -5.668f };
// Address: 0x0021A9B0
static D3DVECTOR g_glowPropFarPoint = { 0.0f, 236.0f, -320.0f };
// Address: 0x0021A9BC
static D3DVECTOR g_glowPropNearPoint = { 0.0f, 236.0f, -30.0f };

// Address: 0x000F08E0
// Status: matching
CGlowProp_MAYBE::CGlowProp_MAYBE(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, PlacementRecord * record)
	: CActBase(lpParent, ActID, Flags) {
	this->position = record->position;
	this->angles = record->angles;
	GlowPropFile * file = (GlowPropFile *)FileGet(eFILETYPE_ENEMY, 0x15, 0, 0);
	this->models = file->models;
	this->animations = file->animations;
	this->frames[1] = 0.0f;
	this->frames[0] = 0.0f;
	EnemyModel * model = this->models[3];
	model->tagGlowFrom_MAYBE = 300.0f;
	model->tagGlowTo_MAYBE = 1.0f;
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		D3DVECTOR vertex;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		PushMatrix();
		TransformVertex(&vertex.x, &g_glowPropFarPoint.x);
		this->effects[0] = effects->CreateEffect(0x80, &vertex, NULL);
		PopMatrix();
		TransformVertex(&vertex.x, &g_glowPropNearPoint.x);
		this->effects[1] = effects->CreateEffect(0x81, &vertex, NULL);
		PopMatrix();
	}
	this->light = g_lightStack.LightValue(&this->position, -1);
}

// Address: 0x000F0A40
// Status: matching
CGlowProp_MAYBE::~CGlowProp_MAYBE() {
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->DeleteEffect(this->effects[1]);
		effects->DeleteEffect(this->effects[0]);
	}
}

// Address: 0x000F0AC0
// Status: matching
void CGlowProp_MAYBE::Exec0Default() {
	TICK_EVERY(this);
	addModOrClamp(this->animations->entries[0], &this->frames[0], 0.5f * g_step, FALSE);
	addModOrClamp(this->animations->entries[1], &this->frames[1], 0.5f * g_step, FALSE);
}

// Address: 0x000F0B00
// Status: matching
// Draw lists 3 poses the five parts of the model, 2 only takes the depth of
// the place, 17 and 18 pose the fourth part.
void CGlowProp_MAYBE::DrawListDefault(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	switch (phase) {
	case 3:
		RotateCoord(&this->angles.x, 0);
		this->models[0]->stage1AlphaOffset = this->light;
		this->models[0]->Draw(this->animations->entries[0], this->frames[0]);
		SetTranslateTransformedCoord(&g_glowPropModelOffset.x);
		this->models[1]->stage1AlphaOffset = this->light;
		this->models[1]->Draw(this->animations->entries[1], this->frames[1]);
		this->models[2]->stage1AlphaOffset = this->light;
		this->models[2]->DrawAt(this->models[1]);
		this->models[4]->stage1AlphaOffset = this->light;
		this->models[4]->DrawAt(this->models[1]);
		this->models[5]->stage1AlphaOffset = this->light;
		this->models[5]->DrawAt(this->models[1]);
		break;
	case 2: {
		D3DVECTOR4 vertex;
		TransformVertex(&vertex.x, NULL);
		this->m_fZ = vertex.z;
		break;
	}
	case 17:
	case 18:
		this->models[3]->DrawAt(this->models[1]);
		break;
	}
}

// Inline: folded into 0x000B3DE0
inline void CGlowProp_MAYBE::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

// Inline: folded into 0x000B3DE0
inline void CGlowProp_MAYBE::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000F0C30
// Status: matching
void __cdecl MakeGlowProps_MAYBE(CActBase * lpParent, PlacementList * record) {
	PlacementRecord * entry = record->placements;
	for (UINT i = 0; i < record->count; i++, entry++) {
		new CGlowProp_MAYBE(lpParent, (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOBJECT_MIN, eACTID_MISSIONOBJECT_MAX), (eACTFLAG)0x8010, entry);
	}
}

// Address: 0x000F0CD0
// Status: matching
// CGlowProp_MAYBE::`scalar_deleting_destructor', generated with the vtable.
