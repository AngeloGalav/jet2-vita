/* JSRF Decompilation: JSRF/Actor/CTagWalker_MAYBE.cpp
Object 0x000EDB00-0x000F0689 (continues past the part written here): the
state machine CTagWalker_MAYBE (vtable 0x001CEFAC, 0x3C8 bytes) of a mission
object, derived from CPointWalker, with the sound callback that its factory
0x000EF890 stores in the owner and the factory.


The object is 0x000EDB00-0x000F08D1 (padding to 0x000F08DF).
*/

#include <string.h>
#include "CTagWalker_MAYBE.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"


// Address: 0x0021A308
static TagMarkSource g_tagWalkerRightMark = {
	{ {
		{ -0.003f, -40.0f, -74.86397f },
		{ 57.55899f, -40.0f, -74.86397f },
		{ 57.55899f, -40.0f, 82.97058f },
		{ -0.003f, -40.0f, 82.97058f },
		{ 57.55899f, -40.0f, -74.86397f },
		{ -0.003f, 55.003155f, -74.86397f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 9.624187f, 31.096062f, 0.0f },
	{ 9.624187f, 15.179533f, 0.0f }
};

// Address: 0x0021A3B0
static TagData g_tagWalkerRightTag = {
	{ {
		{ -0.003f, -40.0f, -74.86397f },
		{ 57.55899f, -40.0f, -74.86397f },
		{ 57.55899f, -40.0f, 82.97058f },
		{ -0.003f, -40.0f, 82.97058f },
		{ 57.55899f, -40.0f, -74.86397f },
		{ -0.003f, 55.003155f, -74.86397f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 9.624187f, 31.096062f, 0.0f },
	{ { &g_tagWalkerRightMark }, 1 },
	(eTAGTYPE)0, 0, { 0 }, { 0 }, { 0 }
};

// Address: 0x0021A468
static TagMarkSource g_tagWalkerLeftMark = {
	{ {
		{ 0.002989f, 55.003155f, -74.86397f },
		{ -57.559002f, 55.003155f, -74.86396f },
		{ -57.55898f, 55.003155f, 82.97059f },
		{ 0.003013f, 55.003155f, 82.97058f },
		{ 0.002989f, -40.0f, -74.86397f },
		{ -57.559002f, 55.003155f, -74.86396f }
	}, {
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ -9.624187f, 31.096062f, 0.0f },
	{ -9.624187f, 15.179533f, 0.0f }
};

// Address: 0x0021A510
static TagData g_tagWalkerLeftTag = {
	{ {
		{ 0.002989f, 55.003155f, -74.86397f },
		{ -57.559002f, 55.003155f, -74.86396f },
		{ -57.55898f, 55.003155f, 82.97059f },
		{ 0.003013f, 55.003155f, 82.97058f },
		{ 0.002989f, -40.0f, -74.86397f },
		{ -57.559002f, 55.003155f, -74.86396f }
	}, {
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ -9.624187f, 31.096062f, 0.0f },
	{ { &g_tagWalkerLeftMark }, 1 },
	(eTAGTYPE)0, 0, { 0 }, { 0 }, { 0 }
};

// Address: 0x0021A5C8
static TagMarkSource g_tagWalkerBodyMark = {
	{ {
		{ -30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, 30.0f },
		{ -30.0f, -40.0f, 30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ -30.0f, 40.0f, -30.0f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 0.0f, 24.067516f, 0.0f },
	{ 0.0f, 14.110692f, 0.0f }
};

// Address: 0x0021A670
static TagData g_tagWalkerBodyTag = {
	{ {
		{ -30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ 30.0f, -40.0f, 30.0f },
		{ -30.0f, -40.0f, 30.0f },
		{ 30.0f, -40.0f, -30.0f },
		{ -30.0f, 40.0f, -30.0f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 0.0f, 24.067516f, 0.0f },
	{ { &g_tagWalkerBodyMark }, 1 },
	(eTAGTYPE)0, 0, { 0 }, { 0 }, { 0 }
};

// Address: 0x0021A728
static PointWalkParams g_tagWalkerParams = {
	0.055555556f, 2.3148148f, 0.027777778f, 100.0f, 300.0f, 700.0f, 10.0f, 0x88, 1.3333334f, 5, 300.0f
};

// Address: 0x0021A754
static TagWalkerRecord g_tagWalkerThrowRecord = {
	0x6B, 1, 250.0f, 6, 0x6B, 1, 0x6B, 0x5A
};
// Address: 0x0021A774
static TagWalkerRecord g_tagWalkerShootRecord = {
	0x78, 1, 150.0f, 6, 6, 1, 0x1E, 0x5A
};

// The sphere of the body: two parts of radius 13 along the z axis
// Address: 0x0021A798
static ColliderSpherePart g_tagWalkerBodyParts[2] = {
	{ { 0.0f, 10.0f, -10.0f, 13.0f }, { 0.0f, 0.0f, 0.0f }, 1, 8 },
	{ { 0.0f, 10.0f, 16.0f, 13.0f }, { 0.0f, 0.0f, 0.0f }, 1, 8 }
};
// Address: 0x0021A7E0
static ColliderSphere g_tagWalkerBody = { g_tagWalkerBodyParts, 2, { 0.0f, 10.0f, 3.0f, 26.0f } };

// The sphere of each of the four probes
// Address: 0x0021A7F8
static ColliderSpherePart g_tagWalkerProbeParts[1] = {
	{ { 0.0f, 0.0f, 0.0f, 3.0f }, { 0.0f, 0.0f, 0.0f }, 4, 8 }
};
// Address: 0x0021A81C
static ColliderSphere g_tagWalkerProbe = { g_tagWalkerProbeParts, 1, { 0.0f, 0.0f, 0.0f, 3.0f } };

// The corners of the boxes of the floor probes in the space of the model: the
// upper four and then the lower four
// Address: 0x0021A834
static D3DVECTOR g_tagWalkerFloorTop[4] = {
	{ -10.0f, 8.0f, -15.0f },
	{ 10.0f, 8.0f, -15.0f },
	{ -10.0f, 8.0f, 25.0f },
	{ 10.0f, 8.0f, 25.0f }
};
// Address: 0x0021A864
static D3DVECTOR g_tagWalkerFloorBottom[4] = {
	{ -10.0f, 0.0f, -15.0f },
	{ 10.0f, 0.0f, -15.0f },
	{ -10.0f, 0.0f, 25.0f },
	{ 10.0f, 0.0f, 25.0f }
};

// Address: 0x0021A894
static D3DVECTOR g_tagWalkerThrowPoints[2] = {
	{ 0.0f, 0.13f, -42.5f },
	{ 0.0f, 0.13f, -44.5f }
};

// Address: 0x0021A8AC
static D3DVECTOR g_tagWalkerPlaceOffset[1] = {
	{ -3.6407f, 16.3158f, 5.522f }
};

// Address: 0x0021A8B8
static D3DVECTOR g_tagWalkerMuzzlePoints[2] = {
	{ 0.055f, -5.0f, -1.18f },
	{ 0.055f, -6.0f, -1.18f }
};
// Address: 0x0021A8D0
static D3DVECTOR g_tagWalkerEffectPoints[4] = {
	{ -10.5f, 15.5f, -15.0f },
	{ 10.5f, 15.5f, -15.0f },
	{ -15.5f, 5.3f, 15.5f },
	{ 15.5f, 5.3f, 15.5f }
};

// The state functions by state number; the stages follow from entry 11
// Address: 0x0021A900
static TagWalkerState g_tagWalkerStates[20] = {
	&CTagWalker_MAYBE::State0, &CTagWalker_MAYBE::State1, &CTagWalker_MAYBE::State2, &CTagWalker_MAYBE::State3,
	&CTagWalker_MAYBE::State4, &CTagWalker_MAYBE::State5, &CTagWalker_MAYBE::State6, &CTagWalker_MAYBE::TurnToPlayer,
	&CTagWalker_MAYBE::State8, &CTagWalker_MAYBE::EmptyState, &CTagWalker_MAYBE::EmptyState, &CTagWalker_MAYBE::EmptyState,
	&CTagWalker_MAYBE::StartThrowing, &CTagWalker_MAYBE::ThrowAtPlayer, &CTagWalker_MAYBE::WaitToIdle, &CTagWalker_MAYBE::StartSwaying,
	&CTagWalker_MAYBE::SwayAtPlayer, &CTagWalker_MAYBE::StartShooting, &CTagWalker_MAYBE::ShootAtPlayer, &CTagWalker_MAYBE::EndShooting
};

// The point that the rail starts from, copied into the scratch area
// Address: 0x0021A950
static GrindPathNode g_tagWalkerRailStart = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } };

// Address: 0x0021A968
static D3DVECTOR g_tagWalkerChainStart[1] = {
	{ 0.0f, 0.0f, -8.0f }
};

// Address: 0x0021A974
static D3DVECTOR g_tagWalkerRailPoints[2] = {
	{ 0.0f, 2.77701f, -43.35218f },
	{ 0.0f, 2.77701f, -0.7942f }
};

// Address: 0x0021A98C
static D3DVECTOR g_tagWalkerEffectDirections[2] = {
	{ -6.3f, 12.65f, 42.2f },
	{ 6.3f, 12.65f, 42.2f }
};

// Address: 0x000EDB00
// Status: matching
// The sound for an event of the owner (the callback that the factory stores
// in it): the event 17 picks one of a few at random.
int __cdecl RequestTagWalkerSound_MAYBE(int event, D3DVECTOR * position) {
	int sound = g_missionGeometry->GetSoundGroup(8);
	int id;
	switch (event) {
	case 0:
		id = 0;
		break;
	case 37:
		id = 1;
		break;
	case 38:
		id = 2;
		break;
	case 17:
		id = 6 - (int)(g_missionPlayer->random->get() * -3.0f);
		break;
	case 3:
		sound = 0x22;
	case 39:
		id = 3;
		break;
	case 4:
		sound = 0x22;
	case 40:
		id = 4;
		break;
	case 5:
		sound = 0x22;
	case 41:
		id = 5;
		break;
	default:
		return -1;
	}
	if (id == -1) {
		return -1;
	}
	return g_missionPlayer->RequestSound(sound, id, position);
}

// Address: 0x000EDC30
// Status: matching
CTagWalker_MAYBE::CTagWalker_MAYBE(CFlock * owner) {
	TagWalkerFile * file = (TagWalkerFile *)FileGet(eFILETYPE_ENEMY, 8, 0, 0);
	this->models = file->models;
	this->animations = file->animations;
	this->state = 0;
	this->stage = 0;
	this->walkFrame_MAYBE = 0.0f;
	this->vertex = this->models[0]->secondMesh->sphere;
	this->states = (PointWalkerState *)g_tagWalkerStates;
	this->pose = NewAnimation(this->animations->entries[0], 1);
	this->collider = g_collisionManager.createColliderSphere(&g_tagWalkerBody);
	this->shape = &g_tagWalkerBody;
	for (int i = 1; i < 5; i++) {
		this->sphereQueries[i].collider = g_collisionManager.createColliderSphere(&g_tagWalkerProbe);
		this->sphereQueries[i].mask1 = 0x10;
		this->sphereQueries[i].mask2 = 1;
		this->sphereQueries[i].results = NULL;
	}
	for (int i = 0; i < 4; i++) {
		memset(&this->floors[i], 0, sizeof(this->floors[i]));
		this->floors[i].mask = 0x43F;
	}
	this->sphereQueries[0].mask1 = 2;
	this->sphereQueries[0].mask2 = 2;
	this->sphereQueries[0].collider = this->collider;
	this->entry.collision = this->collision = g_collisionManager.MakeObject(*file->collisions, owner->m_ActID);
	GrindPathNode * points = (GrindPathNode *)&g_scratchPad;
	points[0] = g_tagWalkerRailStart;
	points[1] = g_tagWalkerRailStart;
	ObjectGrindPathFile rail = { points, 2, 0 };
	this->rail = g_collisionManager.MakeRail(&rail, -1);
	if (owner->flags & 0x4000) {
		this->tags[0] = g_lpTagManager.registerTag_MAYBE(&g_tagWalkerRightTag, -1, -1, TRUE, 0.3f, 1, owner->m_ActID, -1);
		this->tags[1] = g_lpTagManager.registerTag_MAYBE(&g_tagWalkerLeftTag, -1, -1, TRUE, 0.3f, 1, owner->m_ActID, -1);
		this->tags[2] = g_lpTagManager.registerTag_MAYBE(&g_tagWalkerBodyTag, -1, -1, TRUE, 0.1f, 1, owner->m_ActID, -1);
		g_lpTagManager.SetTagActive(this->tags[0], FALSE);
		g_lpTagManager.SetTagActive(this->tags[1], FALSE);
		g_lpTagManager.SetTagActive(this->tags[2], FALSE);
		this->point = g_pointRegistry.AddMember(1, FALSE, -1, -1);
		if (this->point != -1) {
			g_pointRegistry.SetPointEnabled(this->point, FALSE);
		}
	} else {
		this->tags[0] = -1;
		this->tags[1] = -1;
		this->tags[2] = -1;
		this->point = -1;
	}
	this->secondGlowFrom_MAYBE = 0.0f;
	this->tagGlows[1] = 0.0f;
	this->tagGlows[0] = 0.0f;
	this->secondGlowTo_MAYBE = 0.0f;
	this->tagPaint[1] = 0.0f;
	this->tagPaint[0] = 0.0f;
	this->pointHeld = 0;
	this->handles[2] = -1;
	this->handles[1] = -1;
	this->handles[0] = -1;
}

// Address: 0x000EDF40
// Status: matching
void CTagWalker_MAYBE::Draw(unsigned phase) {
	SetTranslateTransformedCoord(&this->owner->position.x);
	switch (phase) {
	case 2:
		TransformVertex(&this->vertex.x, &this->models[0]->secondMesh->sphere.x);
		this->owner->m_fZ = this->vertex.z;
		return;
	case 3: {
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		if (this->pointHeld != 0) {
			g_missionGeometry->ReleasePoint(&this->point);
			this->pointHeld = 0;
			this->point = -1;
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		EnemyModel * model = this->models[0];
		PointWalkParams * params = this->params;
		this->fade = g_missionGeometry->GetVisibility(model, &this->vertex, params->showDistance, params->fadeDistance, params->goneDistance);
		DWORD visible;
		if (this->fade == 1) {
			visible = model->flags | 0x10;
		} else if (this->fade == 2) {
			visible = model->flags | 0x10;
		} else if (this->fade == 3) {
			visible = model->flags & ~0x10;
		} else {
			this->owner->flags |= 0x400000;
			return;
		}
		model->flags = visible;
		this->owner->flags &= ~0x400000;
		if (!(this->owner->flags & 0x2000000)) {
			g_missionGeometry->DrawTagProgress(this->tags[0]);
			g_missionGeometry->DrawTagProgress(this->tags[1]);
		}
		model->tagGlowFrom_MAYBE = this->tagGlows[0] + this->tagGlows[0];
		model->tagGlowMid_MAYBE = this->tagGlows[1] + this->tagGlows[1];
		model->tagPaint[0] = this->tagPaint[0];
		model->tagPaint[1] = this->tagPaint[1];
		model->stage1AlphaOffset = this->light;
		model->Draw(this->pose, 0.0f);
		if (this->owner->flags & 0x2000000) {
			EnemyModel * second = this->models[1];
			PopMatrix();
			PushMatrix();
			SetTranslateTransformedCoord(&this->place.x);
			RotateY(this->angles.y + 0x8000);
			RotateX(this->angles.x);
			RotateZ(this->angles.z);
			if (!(this->owner->flags & 0x1000)) {
				g_missionGeometry->DrawTagProgress(this->tags[2]);
			}
			second->tagGlowFrom_MAYBE = this->secondGlowFrom_MAYBE;
			second->tagGlowTo_MAYBE = this->secondGlowTo_MAYBE;
			second->stage1AlphaOffset = this->light;
			second->Draw(this->clip, this->frame);
			PopMatrix();
			PushMatrix();
		}
		break;
	}
	case 0x11:
	case 0x12:
		if ((this->fade == 1 || this->fade == 2) && (phase == 0x11 || phase == 0x12)) {
			RotateY(this->owner->angles.y + 0x8000);
			RotateX(this->owner->angles.x);
			RotateZ(this->owner->angles.z);
			this->models[3]->Draw(0, 0);
		}
		break;
	}
}

// Address: 0x000EE220
// Status: matching
void CTagWalker_MAYBE::DrawEvent_MAYBE(unsigned phase) {
	SetTranslateTransformedCoord(&this->owner->position.x);
	switch (phase) {
	case 2:
		TransformVertex(&this->vertex.x, &this->models[0]->secondMesh->sphere.x);
		this->owner->m_fZ = this->vertex.z;
		return;
	case 3: {
		RotateY(this->owner->angles.y + 0x8000);
		RotateX(this->owner->angles.x);
		RotateZ(this->owner->angles.z);
		EnemyModel * model = this->models[0];
		PointWalkParams * params = this->params;
		this->fade = g_missionGeometry->GetVisibility(model, &this->vertex, params->showDistance, params->fadeDistance, params->goneDistance);
		DWORD visible;
		if (this->fade == 1) {
			visible = model->flags | 0x10;
		} else if (this->fade == 2) {
			visible = model->flags | 0x10;
		} else if (this->fade == 3) {
			visible = model->flags & ~0x10;
		} else {
			this->owner->flags |= 0x400000;
			return;
		}
		model->flags = visible;
		this->owner->flags &= ~0x400000;
		if (!(this->owner->flags & 0x2000000)) {
			g_missionGeometry->DrawTagProgress(this->tags[0]);
			g_missionGeometry->DrawTagProgress(this->tags[1]);
		}
		model->tagGlowFrom_MAYBE = this->tagGlows[0] + this->tagGlows[0];
		model->tagGlowMid_MAYBE = this->tagGlows[1] + this->tagGlows[1];
		model->tagPaint[0] = this->tagPaint[0];
		model->tagPaint[1] = this->tagPaint[1];
		model->stage1AlphaOffset = this->light;
		model->Draw(0, 0);
		if (this->owner->flags & 0x2000000) {
			EnemyModel * second = this->models[1];
			PopMatrix();
			PushMatrix();
			SetTranslateTransformedCoord(&this->place.x);
			RotateY(this->angles.y + 0x8000);
			RotateX(this->angles.x);
			RotateZ(this->angles.z);
			if (!(this->owner->flags & 0x1000)) {
				g_missionGeometry->DrawTagProgress(this->tags[2]);
			}
			second->tagGlowFrom_MAYBE = this->secondGlowFrom_MAYBE;
			second->tagGlowTo_MAYBE = this->secondGlowTo_MAYBE;
			second->stage1AlphaOffset = this->light;
			second->Draw(0, 0);
			PopMatrix();
			PushMatrix();
		}
		break;
	}
	case 0x11:
	case 0x12:
		if ((this->fade == 1 || this->fade == 2) && (phase == 0x11 || phase == 0x12)) {
			RotateY(this->owner->angles.y + 0x8000);
			RotateX(this->owner->angles.x);
			RotateZ(this->owner->angles.z);
			this->models[3]->Draw(0, 0);
		}
		break;
	}
}

// Address: 0x000EE4C0
// Status: matching
void CTagWalker_MAYBE::State0() {
	CPointWalker::State0();
	this->owner->angles.z = 0;
	this->owner->angles.x = 0;
	this->headYaw = this->owner->angles.y;
	this->headPitch = 0;
	this->owner->verticalSpeed = -0.01f;
	this->frames[0] = -1.0f;
	this->frames[1] = -1.0f;
	this->frames[2] = -1.0f;
	this->footHeights[3] = -0.01f;
	this->footHeights[2] = -0.01f;
	this->footHeights[1] = -0.01f;
	this->footHeights[0] = -0.01f;
	this->timer = 0;
	this->clip = this->animations->entries[7];
	this->frame = 0.0f;
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		this->effects[0] = effects->CreateEffect(0x2C, NULL, NULL);
	}
	effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		this->effects[1] = effects->CreateEffect(0x2C, NULL, NULL);
	}
	memset(this->effects2, 0, sizeof(this->effects2));
}

// Address: 0x000EE5A0
// Status: matching
void CTagWalker_MAYBE::State1() {
	if (!g_frame) return;
	if (!g_missionGeometry->IsSphereInView_MAYBE(&this->vertex, this->params->goneDistance)) {
		this->owner->flags &= 0xFFFFFEFE;
		this->state = this->count > 2 ? 2 : 4;
		if (this->point != -1) {
			g_pointRegistry.SetPointEnabled(this->point, TRUE);
		}
	}
}

// Address: 0x000EE600
// Status: matching
void CTagWalker_MAYBE::State2() {
	if (this->owner->playerDistance > this->record->attackRange) {
		CPointWalker::State2();
	} else {
		this->state = 3;
		this->AdjustSpeed(0.0f);
		this->WalkTowardPointXZ();
	}
	int headStep = TickWhole(TickRest(this, 140), 0x3C);
	this->headYaw = g_missionGeometry->MoveAngleTowards(this->headYaw, 0, headStep);
	this->headPitch = g_missionGeometry->MoveAngleTowards(this->headPitch, 0, headStep);
}

// Address: 0x000EE680
// Status: matching
// State 5: the model turns toward the player.
void CTagWalker_MAYBE::State5() {
	D3DVECTOR direction;
	direction.x = 0.0f;
	direction.y = 0.0f;
	direction.z = -1.0f;
	PushMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	RotateX(this->owner->angles.x);
	RotateZ(this->owner->angles.z);
	this->models[0]->Animate(this->pose, 0.0f);
	this->models[0]->LoadMeshMatrix(1);
	TransformVertex(&this->place.x, &g_tagWalkerPlaceOffset[0].x);
	TransformNormal(&direction.x, &direction.x);
	PopMatrix();
	g_missionGeometry->TurnTowards(&this->angles.x, &direction, 0x8000);
	this->clip = this->animations->entries[7];
	this->frame = 0.0f;
	this->frames[2] = 0.0f;
	this->record = &g_tagWalkerShootRecord;
	this->state = 6;
}

// Address: 0x000EE780
// Status: matching
void CTagWalker_MAYBE::State6() {
	if (addModOrClamp(this->clip, &this->frame, 0.5f * g_step, TRUE)) {
		this->state = 7;
		this->clip = this->animations->entries[8];
		this->stage = 0;
		this->frame = 0.0f;
		this->owner->flags &= 0xFFFFEFFF;
	}
}

// Address: 0x000EE7E0
// Status: matching
void CTagWalker_MAYBE::TurnToPlayer() {
	if (!(this->owner->flags & 0x2000)) {
		D3DVECTOR place;
		D3DVECTOR direction;
		place.x = 0.0f;
		place.y = 0.0f;
		place.z = 0.0f;
		PushMatrix();
		SetTranslateTransformedCoord(&this->place.x);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		TransformVertex(&place.x, &place.x);
		vDiff(&direction, &g_missionPlayer->playerPosition, &place);
		TransposeMatrix();
		TransformNormal(&direction.x, &direction.x);
		PopMatrix();
		int angle = ATan(direction.x, direction.z);
		this->angles.y = g_missionGeometry->MoveAngleTowards(this->angles.y, angle, TickWhole(TickRest(this, 141), 0x222));
	} else {
		addModOrClamp(this->clip, &this->frame, 0.5f * g_step, TRUE);
	}
}

// Address: 0x000EE8D0
// Status: matching
void CTagWalker_MAYBE::State8() {
	if (addModOrClamp(this->clip, &this->frame, 0.5f * g_step, TRUE)) {
		this->walkFrame_MAYBE = 0.0f;
		this->counter = 0;
		this->state = 9;
		this->owner->speed = 0.0f;
		this->owner->flags |= 0x20;
		g_missionGeometry->ShowTextOverlay();
	}
}

// Address: 0x000EE930
// Status: matching
void CTagWalker_MAYBE::StartThrowing() {
	this->timer = this->record->windupFrames_MAYBE;
	this->stage = 2;
	this->repeatsLeft = this->record->repeats;
}

// Address: 0x000EE960
// Status: matching
void CTagWalker_MAYBE::ThrowAtPlayer() {
	if (this->frames[0] >= 0.0f) {
		if (addModOrClamp(this->animations->entries[6], &this->frames[0], 0.5f * g_step, TRUE)) {
			this->frames[0] = -1.0f;
		}
	}
	if (this->frames[1] >= 0.0f) {
		if (addModOrClamp(this->animations->entries[2], &this->frames[1], 0.5f * g_step, TRUE)) {
			this->frames[1] = -1.0f;
		}
	}
	if (!(this->owner->flags & 0x2000000)) {
		D3DVECTOR direction;
		vDiff(&direction, &g_missionPlayer->playerPosition, &this->owner->position);
		float distance = vNormalizedEx(&direction, &direction);
		if (60.0f > distance) {
			this->stage = 4;
			return;
		}
		if (distance < this->record->attackRange) {
			int angles[3];
			D3DVECTOR facing;
			angles[0] = 0;
			angles[1] = this->owner->angles.y + this->headYaw;
			angles[2] = 0;
			g_missionGeometry->DirectionFromAngles(angles, &facing.x);
			// the wait between the throws is counted, and a throw made, on a frame
			if (g_frame && vDot(&direction, &facing) > 0.7f) {
				this->timer--;
				if (this->timer <= 0) {
					this->timer = this->record->intervalFrames_MAYBE;
					this->frames[0] = 0.0f;
					this->frames[1] = 0.0f;
					D3DVECTOR from;
					D3DVECTOR to;
					PushMatrix();
					SetTranslateTransformedCoord(&this->position.x);
					RotateY(this->owner->angles.y + 0x8000);
					RotateX(this->owner->angles.x);
					RotateZ(this->owner->angles.z);
					this->models[0]->Animate(this->pose, 0.0f);
					this->models[0]->LoadMeshMatrix(2);
					TransformVertex(&from.x, &g_tagWalkerThrowPoints[0].x);
					TransformVertex(&to.x, &g_tagWalkerThrowPoints[1].x);
					vSub(&to, &from);
					SpawnThrownObject(NULL, &from, &to, 2);
					this->owner->RunCallback(0x25, &from);
					PopMatrix();
					this->repeatsLeft--;
					if (this->repeatsLeft == 0) {
						this->stage = 3;
						this->timer = this->record->rearmFrames_MAYBE;
					}
				}
			}
		} else {
			this->stage = 3;
			this->timer = this->record->rearmFrames_MAYBE;
		}
	} else {
		this->stage = 3;
		this->timer = 0x7FFFFFFF;
	}
}

// Address: 0x000EEBE0
// Status: matching
void CTagWalker_MAYBE::WaitToIdle() {
	float * first = &this->frames[0];
	if (*first >= 0.0f) {
		if (addModOrClamp(this->animations->entries[6], first, 0.5f * g_step, TRUE)) {
			*first = -1.0f;
		}
	}
	float * second = &this->frames[1];
	if (*second >= 0.0f) {
		if (addModOrClamp(this->animations->entries[2], second, 0.5f * g_step, TRUE)) {
			*second = -1.0f;
		}
	}
	if (!g_frame) return;
	this->timer--;
	if (this->timer <= 0) {
		this->stage = 0;
		*first = -1.0f;
		*second = -1.0f;
	}
}

// Address: 0x000EEC90
// Status: matching
void CTagWalker_MAYBE::StartSwaying() {
	if (this->frames[0] >= 0.0f) {
		if (addModOrClamp(this->animations->entries[6], &this->frames[0], 0.5f * g_step, TRUE)) {
			this->frames[0] = -1.0f;
		}
	}
	if (this->frames[1] >= 0.0f) {
		if (addModOrClamp(this->animations->entries[2], &this->frames[1], 0.5f * g_step, TRUE)) {
			this->frames[1] = -1.0f;
		}
	}
	this->timer = 0;
	this->stage = 5;
	this->swayAngle = 0;
	this->swayStep = 0x111;
}

// Address: 0x000EED40
// Status: matching
void CTagWalker_MAYBE::SwayAtPlayer() {
	if (this->frames[0] >= 0.0f) {
		if (addModOrClamp(this->animations->entries[6], &this->frames[0], 0.5f * g_step, TRUE)) {
			this->frames[0] = -1.0f;
		}
	}
	if (this->frames[1] >= 0.0f) {
		if (addModOrClamp(this->animations->entries[2], &this->frames[1], 0.5f * g_step, TRUE)) {
			this->frames[1] = -1.0f;
		}
	}
	if (!(this->owner->flags & 0x2000000)) {
		D3DVECTOR direction;
		vDiff(&direction, &g_missionPlayer->playerPosition, &this->owner->position);
		float distance = vNormalizedEx(&direction, &direction);
		if (distance < 60.0f) {
			if (this->timer > 0x78) {
				int sway = TickWhole(TickRest(this, 142), 0x111);
				if (this->swayStep < 0) {
					sway = -sway;
				}
				this->swayAngle += sway;
				this->headYaw += sway;
				if (this->swayAngle > 0x2AAA) {
					this->swayStep = -0x111;
				} else if (this->swayAngle < -0x2AAA) {
					this->swayStep = 0x111;
				}
			} else if (g_frame) {
				this->timer++;
			}
		} else {
			this->stage = 0;
		}
	} else {
		this->stage = 3;
		this->timer = 0x7FFFFFFF;
	}
}

// Address: 0x000EEEA0
// Status: matching
void CTagWalker_MAYBE::StartShooting() {
	this->timer = this->record->windupFrames_MAYBE;
	this->stage = 7;
	this->repeatsLeft = this->record->repeats;
	this->frame = 0.0f;
}

// Address: 0x000EEED0
// Status: matching
// Poses the probes and the collision objects of the machine for the frame.
void CTagWalker_MAYBE::PoseCollision() {
	if (this->owner->speed == 0.0f && this->owner->verticalSpeed == 0.0f) {
		for (int i = 0; i < 4; i++) {
			this->floors[i].results.objectResultCnt = 0;
			this->floors[i].results.stageResultCnt = 0;
		}
		this->sphereQueries[0].results = NULL;
	} else {
		for (UINT i = 0; i < 4; i++) {
			TransformVertex(&this->corners[i].x, &g_tagWalkerFloorTop[i].x);
			TransformVertex(&this->corners[i + 4].x, &g_tagWalkerFloorBottom[i].x);
			g_collisionManager.makeAABB(&this->floors[i].bounds, &this->corners[i], 1, 8.0f);
			g_collisionManager.addQuery(&this->floors[i], this->owner->m_ActID);
		}
	}
	g_collisionManager.MoveObjectCollision(this->collision, this->pose, 0.0f);
	g_collisionManager.registerObjectCollisions(&this->entry);
	ObjectGrindPathNode * object = g_collisionManager.FindGrindPathNode(this->rail);
	if (object != NULL) {
		PushMatrix();
		this->models[0]->LoadMeshMatrix(2);
		TransformVertex(&object->nodes[0][0].pos.x, &g_tagWalkerRailPoints[0].x);
		TransformVertex(&object->nodes[0][1].pos.x, &g_tagWalkerRailPoints[1].x);
		object->nodes[1][0].pos = object->nodes[0][0].pos;
		object->nodes[1][1].pos = object->nodes[0][1].pos;
		g_collisionManager.PathBounds(&object->bounds, object->nodes[0], object->nodeCnt);
		PopMatrix();
	}
	if (this->stage != 5 && this->stage != 4) {
		return;
	}
	PushMatrix();
	this->models[0]->LoadMeshMatrix(2);
	SetTranslateTransformedCoord(&g_tagWalkerChainStart[0].x);
	ColliderSphereQuery * query = &this->sphereQueries[1];
	for (int i = 4; i != 0; i--) {
		TranslateZ(-6.0f);
		g_collisionManager.setupSphereCollider(query->collider, &g_tagWalkerProbe);
		if (this->stage == 5) {
			g_collisionManager.addColliderSphereQuery(query);
		}
		query++;
	}
	PopMatrix();
}

// Address: 0x000EF0E0
// Status: matching
// The probes of the four floors: each probe asks the collision manager for the contacts
// of its box (the corners, 8 above and 0 below), takes the height of the nearest contact
// below the corner as the place of the foot (footHeights) or, without one, lets the foot fall
// by the step of the fall. The four feet are then evened out (a foot without a contact
// follows the one next to it) and the middle of the two pairs gives the new position, the
// pull of the contacts' normals is added, and the angles of the owner follow the slope.
// The loop indexes every array by i. Written with pointers stepped side by side, the loop pass
// pairs the two 12-byte cursors and puts the lower corner's step behind the foot's; the normal
// is chosen in an if/else of two calls, as a local it outranks the foot's pointer for ebp.
void CTagWalker_MAYBE::FollowFloor() {
	SegmentHits lists;
	D3DVECTOR back;
	D3DVECTOR front;
	D3DVECTOR slope;
	int onFloor[4];
	D3DVECTOR sum;
	UINT count;
	D3DVECTOR feet[4];
	UINT i;
	if (this->owner->speed == 0.0f && this->owner->verticalSpeed == 0.0f) {
		return;
	}
	sum.x = 0.0f;
	memset(&sum.y, 0, 2 * sizeof(float));
	count = 0;
	for (i = 0; i < 4; i++) {
		onFloor[i] = 0;
		void * found;
		if ((this->floors[i].results.stageResultCnt > 0 || this->floors[i].results.objectResultCnt > 0) &&
			g_collisionManager.TraceSphere(&this->floors[i].results, &this->corners[i], 8.0f, &lists, 0xFFFF, -1)) {
			BOOL second = this->FindHitWithFlags(&lists, &found, 0x413);
			if (found != NULL) {
				float height;
				if (!second) {
					SegmentStageHit * stage = (SegmentStageHit *)found;
					vSum(&feet[i], &this->corners[i + 4], &stage->offset);
					height = stage->offset.y;
				} else {
					SegmentObjectHit * object = (SegmentObjectHit *)found;
					vSum(&feet[i], &this->corners[i + 4], &object->tri.offset);
					height = object->tri.offset.y;
				}
				this->footHeights[i] = height;
				onFloor[i] = 1;
				if (height > this->params->fallStep) {
					this->footHeights[i] = this->params->fallStep;
				}
			}
			second = this->FindHitWithFlags(&lists, &found, 0x24);
			if (found != NULL) {
				if (!second) {
					vAdd(&sum, &((SegmentStageHit *)found)->offset);
				} else {
					vAdd(&sum, &((SegmentObjectHit *)found)->tri.offset);
				}
				count++;
			}
		}
		if (onFloor[i] == 0) {
			feet[i] = this->corners[i + 4];
			feet[i].y += this->footHeights[i] * g_step;
			this->footHeights[i] = this->footHeights[i] - this->params->fallStep * g_step;
			if (this->footHeights[i] < -2.3148148f) {
				this->footHeights[i] = -2.3148148f;
			}
		}
	}
	if (onFloor[2] && onFloor[3]) {
		float diff = feet[2].y - feet[3].y;
		if (onFloor[0]) {
			if (onFloor[1] && diff >= 0.0f) {
				feet[0].y = feet[1].y + diff;
			} else {
				feet[1].y = feet[0].y - diff;
			}
		} else if (onFloor[1]) {
			feet[0].y = feet[1].y + diff;
		} else {
			float middle = (feet[0].y + feet[1].y) * 0.5f;
			diff *= 0.5f;
			feet[0].y = middle + diff;
			feet[1].y = middle - diff;
		}
	} else if (onFloor[0] && onFloor[1]) {
		float diff = feet[0].y - feet[1].y;
		if (onFloor[2]) {
			feet[3].y = feet[2].y - diff;
		} else if (onFloor[3]) {
			feet[2].y = diff + feet[3].y;
		} else {
			float middle = (feet[3].y + feet[2].y) * 0.5f;
			diff *= 0.5f;
			feet[2].y = middle + diff;
			feet[3].y = middle - diff;
		}
	} else if (!onFloor[2] && !onFloor[3]) {
		if (!onFloor[0] && !onFloor[1]) {
			float half = (feet[2].y - feet[3].y);
			float middle = (feet[0].y + feet[1].y) * 0.5f;
			half *= 0.5f;
			feet[0].y = middle + half;
			feet[1].y = middle - half;
		} else {
			float half = (feet[0].y - feet[1].y);
			float middle = (feet[3].y + feet[2].y) * 0.5f;
			half *= 0.5f;
			feet[2].y = middle + half;
			feet[3].y = middle - half;
		}
	} else {
		float diff = feet[2].y - feet[3].y;
		if (onFloor[0]) {
			feet[1].y = feet[0].y - diff;
		} else if (onFloor[1]) {
			feet[0].y = diff + feet[1].y;
		} else {
			float middle = (feet[0].y + feet[1].y) * 0.5f;
			diff *= 0.5f;
			feet[0].y = middle + diff;
			feet[1].y = middle - diff;
		}
	}
	vSubScaleAdd(&back, &feet[2], &feet[3], 0.5f);
	vSubScaleAdd(&front, &feet[0], &feet[1], 0.5f);
	vSubScaleAdd(&this->position, &front, &back, 0.375f);
	vSub(&front, &back);
	if (count > 0) {
		vProd(&sum, &sum, 1.0f / (float)count);
		// the most the contacts push it in a frame, shared out over the ticks
		if (vNorm(&sum) > 2.7777777f * g_step) {
			vMultNorm(&sum, &sum, 2.7777777f * g_step);
		}
		vAdd(&this->position, &sum);
	}
	vDiff(&this->direction, &this->position, &this->owner->position);
	// the fall of a frame at this tick's rate
	this->owner->verticalSpeed = (this->position.y - this->owner->position.y) / g_step;
	if (this->owner->verticalSpeed > 0.0f) {
		this->owner->verticalSpeed = 0.0f;
	}
	if (this->owner->verticalSpeed < -2.3148148f) {
		this->owner->verticalSpeed = -2.3148148f;
	}
	this->owner->position = this->position;
	g_missionGeometry->TurnTowards(&this->owner->angles.x, &front, TickWhole(TickRest(this, 143), (float)this->params->maxTurn));
	vDiff(&slope, &feet[2], &feet[3]);
	PushIdentityMatrix();
	RotateX(-this->owner->angles.x);
	RotateY(-this->owner->angles.y);
	TransformNormal(&slope.x, &slope.x);
	PopMatrix();
	this->owner->angles.z = -ATan(slope.y, slope.x);
}

// Address: 0x000EF5F0
// Status: matching
// Turns the head toward the player and plays the sound of the turn.
void CTagWalker_MAYBE::TurnHeadToPlayer() {
	D3DVECTOR place;
	D3DVECTOR direction;
	place.x = 0.0f;
	place.y = 18.0f;
	place.z = 0.0f;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->owner->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	RotateX(this->owner->angles.x);
	RotateZ(this->owner->angles.z);
	TransformVertex(&place.x, &place.x);
	vDiff(&direction, &g_missionPlayer->playerPosition, &place);
	TransposeMatrix();
	TransformNormal(&direction.x, &direction.x);
	PopMatrix();
	int turn = (short)(ATan(direction.x, direction.z) - 0x8000);
	int headStep = TickWhole(TickRest(this, 144), 0x3C);
	if (turn != this->headYaw) {
		this->headYaw = (short)g_missionGeometry->MoveAngleTowards(this->headYaw, turn, headStep);
		if (!g_frame) {
			// the sound of the turn is asked for and moved once a frame
		} else if (this->owner->IsSoundHandlePlaying(this->handles[2])) {
			this->owner->PlaySoundAt(this->handles[2], &this->owner->position);
		} else {
			this->handles[2] = this->owner->RunCallback(0x28, &this->owner->position);
		}
	} else {
		this->owner->StopSoundHandle(&this->handles[2]);
	}
	int tilt;
	if (direction.y > 0.0f) {
		tilt = ATan(direction.y, FSqrt(direction.x * direction.x + direction.z * direction.z));
		if (tilt > 0xAAA) {
			tilt = 0xAAA;
		}
	} else if (direction.y < 0.0f) {
		tilt = ATan(direction.y, FSqrt(direction.x * direction.x + direction.z * direction.z));
		if (tilt < -0x2B3) {
			tilt = -0x2B3;
		}
	} else {
		tilt = 0;
	}
	this->headPitch = g_missionGeometry->MoveAngleTowards(this->headPitch, tilt, headStep);
}

// Address: 0x000EF7C0
// Status: matching
// Starts, moves or stops the two sounds of the second model.
void CTagWalker_MAYBE::SetSecondModelSounds(int enabled) {
	if (enabled != 0) {
		if (this->owner->IsSoundHandlePlaying(this->chargeSound_MAYBE)) {
			this->owner->PlaySoundAt(this->chargeSound_MAYBE, &this->place);
		} else {
			this->chargeSound_MAYBE = this->owner->RunCallback(4, &this->place);
		}
		if (this->owner->IsSoundHandlePlaying(this->fireSound_MAYBE)) {
			this->owner->PlaySoundAt(this->fireSound_MAYBE, &this->place);
			return;
		}
		this->fireSound_MAYBE = this->owner->RunCallback(5, &this->place);
	} else {
		if (this->owner->IsSoundHandlePlaying(this->chargeSound_MAYBE)) {
			this->owner->StopSoundHandle(&this->chargeSound_MAYBE);
		}
		if (this->owner->IsSoundHandlePlaying(this->fireSound_MAYBE)) {
			this->owner->StopSoundHandle(&this->fireSound_MAYBE);
		}
	}
}

// Address: 0x000EF890
// Status: matching
// Makes the machine for a mission object and hands the owner its sound
// callback.
void __cdecl MakeTagWalker_MAYBE(CFlock * owner, MissionRecord * record) {
	owner->flags |= 0x4000;
	CTagWalker_MAYBE * machine = new CTagWalker_MAYBE(owner);
	machine->owner = owner;
	machine->params = &g_tagWalkerParams;
	machine->record = &g_tagWalkerThrowRecord;
	machine->count = record->count;
	machine->points = (WalkPoint *)record->data;
	owner->walker = machine;
	owner->first = NULL;
	owner->m_ActFlag = (eACTFLAG)0x8010;
	owner->callback = RequestTagWalkerSound_MAYBE;
}

// Address: 0x000F0670
// Status: matching
// CTagWalker_MAYBE::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000EF940
// Status: matching
CTagWalker_MAYBE::~CTagWalker_MAYBE() {
	this->owner->StopSoundHandle(&this->handles[0]);
	this->owner->StopSoundHandle(&this->handles[1]);
	this->owner->StopSoundHandle(&this->handles[2]);
	if (this->owner->IsSoundHandlePlaying(this->chargeSound_MAYBE)) {
		this->owner->StopSoundHandle(&this->chargeSound_MAYBE);
	}
	if (this->owner->IsSoundHandlePlaying(this->fireSound_MAYBE)) {
		this->owner->StopSoundHandle(&this->fireSound_MAYBE);
	}
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->DeleteEffect(this->effects[0]);
		effects->DeleteEffect(this->effects[1]);
		for (int i = 0; i < 4; i++) {
			if (this->effects2[i] != 0) {
				effects->DeleteEffect(this->effects2[i]);
			}
		}
	}
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tags[0] != -1) {
		g_lpTagManager.RemoveTag(this->tags[0]);
	}
	if (this->tags[1] != -1) {
		g_lpTagManager.RemoveTag(this->tags[1]);
	}
	if (this->tags[2] != -1) {
		g_lpTagManager.RemoveTag(this->tags[2]);
	}
	if (this->rail != -1) {
		g_collisionManager.RemoveRail(this->rail);
	}
	if (this->collision != NULL) {
		g_collisionManager.RemoveNode(this->collision);
	}
	for (int i = 1; i < 5; i++) {
		if (this->sphereQueries[i].collider != NULL) {
			g_collisionManager.freeCollider(this->sphereQueries[i].collider);
		}
	}
	if (this->collider != NULL) {
		g_collisionManager.freeCollider(this->collider);
	}
	operator_delete_wrapper(this->pose);
}

// Address: 0x000EFB20
// Status: matching
// The transformed effect position uses a four-float buffer; only its first
// three components are passed to the effect. The fourth is not initialized.
void CTagWalker_MAYBE::Animate_MAYBE() {
	if (this->stage == 0) {
		D3DVECTOR direction;
		vDiff(&direction, &g_missionPlayer->playerPosition, &this->owner->position);
		float distance = vNormalizedEx(&direction, &direction);
		if (!(this->owner->flags & 0x2000000)) {
			if (60.0f > distance) {
				this->stage = 4;
			} else if (distance < this->record->attackRange) {
				int angles[3];
				D3DVECTOR facing;
				angles[0] = 0;
				angles[1] = this->owner->angles.y + this->headYaw;
				angles[2] = 0;
				g_missionGeometry->DirectionFromAngles(angles, &facing.x);
				if (vDot(&direction, &facing) > 0.7f) {
					this->stage = 1;
				}
			}
		} else if (distance < this->record->attackRange) {
			int angles[3];
			D3DVECTOR facing;
			angles[0] = 0;
			angles[1] = this->angles.y;
			angles[2] = 0;
			g_missionGeometry->DirectionFromAngles(angles, &facing.x);
			if (vDot(&direction, &facing) > 0.7f) {
				this->stage = 6;
			}
		}
	} else {
		(this->*g_tagWalkerStates[11 + this->stage])();
	}
	this->PoseFirstModel();
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->owner->angles.y + 0x8000);
	RotateX(this->owner->angles.x);
	RotateZ(this->owner->angles.z);
	this->models[0]->Animate(this->pose, 0.0f);
	this->PoseCollision();
	UINT flags = this->owner->flags;
	if (g_frame && !(flags & 1) && (flags & 0x4000)) {
		if (this->tags[0] != -1) {
			if (this->owner->playerDistance < 200.0f) {
				g_lpTagManager.SetTagActive(this->tags[0], TRUE);
				g_missionGeometry->RefreshTagPosition(this->tags[0]);
			} else {
				g_lpTagManager.SetTagActive(this->tags[0], FALSE);
			}
		}
		if (this->tags[1] != -1) {
			if (this->owner->playerDistance < 200.0f) {
				g_lpTagManager.SetTagActive(this->tags[1], TRUE);
				g_missionGeometry->RefreshTagPosition(this->tags[1]);
			} else {
				g_lpTagManager.SetTagActive(this->tags[1], FALSE);
			}
		}
		flags = this->owner->flags;
		if ((flags & 0x2000000) && !(flags & 0x1000) && this->tags[2] != -1) {
			PushIdentityMatrix();
			SetTranslateTransformedCoord(&this->place.x);
			RotateY(this->angles.y + 0x8000);
			RotateX(this->angles.x);
			RotateZ(this->angles.z);
			if (this->owner->playerDistance < 200.0f) {
				g_lpTagManager.SetTagActive(this->tags[2], TRUE);
				g_missionGeometry->RefreshTagPosition(this->tags[2]);
			} else {
				g_lpTagManager.SetTagActive(this->tags[2], FALSE);
			}
			PopMatrix();
		}
	}
	if (!(this->owner->flags & 0x2000000)) {
		float vertex[4];
		TransformVertex(vertex, &g_tagWalkerEffectDirections[0].x);
		CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			effects->SetDirection(this->effects[0], (D3DVECTOR *)vertex);
		}
		TransformVertex(vertex, &g_tagWalkerEffectDirections[1].x);
		effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			effects->SetDirection(this->effects[1], (D3DVECTOR *)vertex);
		}
		if (!g_frame) {
			// the sounds are asked for and moved once a frame
		} else if (this->owner->playerDistance < 300.0f) {
			if (this->state != 2) {
				this->owner->StopSoundHandle(&this->handles[0]);
				if (this->owner->IsSoundHandlePlaying(this->handles[1])) {
					this->owner->PlaySoundAt(this->handles[1], &this->owner->position);
				} else {
					this->handles[1] = this->owner->RunCallback(0, &this->owner->position);
				}
			} else {
				this->owner->StopSoundHandle(&this->handles[1]);
				if (this->owner->IsSoundHandlePlaying(this->handles[0])) {
					this->owner->PlaySoundAt(this->handles[0], &this->owner->position);
				} else {
					this->handles[0] = this->owner->RunCallback(0, &this->owner->position);
				}
			}
		} else {
			this->owner->StopSoundHandle(&this->handles[0]);
			this->owner->StopSoundHandle(&this->handles[1]);
		}
		PopMatrix();
	} else {
		CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			effects->DeleteEffect(this->effects[0]);
		}
		effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
		if (effects != NULL) {
			effects->DeleteEffect(this->effects[1]);
		}
		this->owner->StopSoundHandle(&this->handles[0]);
		this->owner->StopSoundHandle(&this->handles[1]);
		this->owner->StopSoundHandle(&this->handles[2]);
		PopMatrix();
	}
}

// Address: 0x000EFFF0
// Status: matching
// Slot 9. In the first part of the fight (flag 0x2000000 clear) two of the
// floor tags have to touch the player to start the second part (the four
// effects, a sound); in the second part one tag ends it.
void CTagWalker_MAYBE::Settle_MAYBE() {
	this->FollowFloor();
	// the tags and the points are the frame's
	if (!g_frame) return;
	UINT flags = this->owner->flags;
	if (!(flags & 0x2000)) {
		if (flags & 0x4000) {
			if (!(flags & 0x2000000)) {
				UINT touched = 0;
				if (g_missionGeometry->UpdateTag((UINT *)&this->tags[0], &this->tagPaint[0], &this->tagGlows[0])) {
					touched = 1;
				}
				if (g_missionGeometry->UpdateTag((UINT *)&this->tags[1], &this->tagPaint[1], &this->tagGlows[1])) {
					touched++;
				}
				if (touched >= 2) {
					this->owner->flags |= 0x2001000;
					this->state = 3;
					this->stage = 3;
					this->timer = 0x7FFFFFFF;
					CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (effects != NULL) {
						D3DVECTOR4 vertex;
						PushMatrix();
						SetTranslateTransformedCoord(&this->owner->position.x);
						RotateY(this->owner->angles.y + 0x8000);
						RotateX(this->owner->angles.x);
						RotateZ(this->owner->angles.z);
						D3DVECTOR * corner = g_tagWalkerEffectPoints;
						int * handle = this->effects2;
						int n = 4;
						do {
							TransformVertex(&vertex.x, &corner->x);
							*handle = effects->CreateEffect(0x2B, (D3DVECTOR *)&vertex, NULL);
							handle++;
							corner++;
							n--;
						} while (n != 0);
						PopMatrix();
					}
					this->owner->RunCallback(0x29, &this->owner->position);
				}
			} else if (g_missionGeometry->UpdateTag((UINT *)&this->tags[2], &this->secondGlowTo_MAYBE, &this->secondGlowFrom_MAYBE)) {
				this->clip = this->animations->entries[10];
				this->frame = 0.0f;
				this->owner->flags |= 0x2000;
				this->owner->GiveBackCount(1);
				this->state = 8;
				this->stage = 3;
				this->timer = 0x7FFFFFFF;
				this->pointHeld = 1;
				this->owner->RunCallback(0x11, &this->place);
			}
		}
		AddManagerPoint(this->owner->kind, &this->owner->position);
		if (this->point != -1) {
			D3DVECTOR position;
			if (!(this->owner->flags & 0x2000000)) {
				position = this->owner->position;
			} else {
				position = this->place;
			}
			position.y = position.y + 10.0f;
			g_pointRegistry.SetPointPosition(this->point, &position);
		}
	}
}

// Address: 0x000F0260
// Status: matching
// State 3 (table entry 3): stops, then in the first part of the fight waits
// for the player to be out of range, in the second part for the speed to be
// gone.
void CTagWalker_MAYBE::State3() {
	if (this->owner->speed > 0.0f) {
		this->AdjustSpeed(0);
		this->WalkTowardPointXZ();
	}
	if (!(this->owner->flags & 0x2000000)) {
		this->TurnHeadToPlayer();
		if (this->owner->playerDistance > this->record->attackRange) {
			this->ChooseWalkDirection();
			this->state = 2;
			this->counter = 0;
		}
	} else if (this->owner->speed <= 0.0f) {
		this->state = 5;
	}
}

// Address: 0x000F02F0
// Status: matching
// State 4: probes while the player is in range.
void CTagWalker_MAYBE::State4() {
	if (this->owner->playerDistance < this->record->attackRange) {
		this->TurnHeadToPlayer();
	}
}

// Address: 0x000F0310
// Status: matching
// Stage 7 (table entry 18): the attack of the second part of the fight. While
// the player is in front and in range the timer counts down; when it runs out
// the model shoots (flag 0x1000000, a sound and two effects) and counts the
// repetitions of the record; out of range or with the flag 0x2000 it ends.
void CTagWalker_MAYBE::ShootAtPlayer() {
	if (this->owner->flags & 0x1000000) {
		addModOrClamp(this->clip, &this->frame, 0.5f * g_step, TRUE);
		if (g_frame) this->SetSecondModelSounds(1);
	} else {
		if (this->owner->IsSoundHandlePlaying(this->chargeSound_MAYBE)) {
			this->owner->StopSoundHandle(&this->chargeSound_MAYBE);
		}
		if (this->owner->IsSoundHandlePlaying(this->fireSound_MAYBE)) {
			this->owner->StopSoundHandle(&this->fireSound_MAYBE);
		}
	}
	if (!(this->owner->flags & 0x2000)) {
		D3DVECTOR direction;
		vDiff(&direction, &g_missionPlayer->playerPosition, &this->owner->position);
		float distance = vNormalizedEx(&direction, &direction);
		if (distance < this->record->attackRange) {
			int angles[3];
			D3DVECTOR facing;
			angles[0] = 0;
			angles[1] = this->angles.y;
			angles[2] = 0;
			g_missionGeometry->DirectionFromAngles(angles, &facing.x);
			// the wait between the shots is counted, and a shot made, on a frame
			if (g_frame && vDot(&direction, &facing) > 0.7f) {
				if (--this->timer <= 0) {
					this->timer = this->record->intervalFrames_MAYBE;
					this->owner->flags |= 0x1000000;
					D3DVECTOR target;
					target = g_missionPlayer->olderPositionCopy;
					D3DVECTOR muzzle;
					PushMatrix();
					SetTranslateTransformedCoord(&this->place.x);
					RotateY(this->angles.y + 0x8000);
					RotateX(this->angles.x);
					RotateZ(this->angles.z);
					this->models[1]->Animate(this->clip, this->frame);
					this->models[1]->LoadMeshMatrix(0xF);
					TransformVertex(&muzzle.x, &g_tagWalkerMuzzlePoints[0].x);
					PopMatrix();
					target.y = target.y + 5.0f;
					vSub(&target, &muzzle);
					SpawnThrownObject(NULL, &muzzle, &target, 0);
					CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
					if (effects != NULL) {
						TransformVertex(&target.x, &g_tagWalkerMuzzlePoints[1].x);
						vSub(&target, &muzzle);
						effects->CreateEffect(0x1D, &muzzle, &target);
					}
					if (--this->repeatsLeft == 0) {
						this->stage = 8;
						this->timer = this->record->rearmFrames_MAYBE;
					}
				}
			}
		} else {
			this->stage = 8;
			this->timer = this->record->rearmFrames_MAYBE;
		}
	} else {
		this->stage = 8;
		this->timer = 0x7FFFFFFF;
	}
}

// Address: 0x000F05C0
// Status: matching
// Stage 8 (table entry 19): ends the attack, stops the sounds and waits for
// the timer, then goes back to stage 0 with both frames cleared.
void CTagWalker_MAYBE::EndShooting() {
	this->owner->flags &= ~0x1000000;
	addModOrClamp(this->clip, &this->frame, 0.5f * g_step, TRUE);
	if (this->owner->IsSoundHandlePlaying(this->chargeSound_MAYBE)) {
		this->owner->StopSoundHandle(&this->chargeSound_MAYBE);
	}
	if (this->owner->IsSoundHandlePlaying(this->fireSound_MAYBE)) {
		this->owner->StopSoundHandle(&this->fireSound_MAYBE);
	}
	if (g_frame && --this->timer <= 0) {
		this->stage = 0;
		this->frames[0] = -1.0f;
		this->frames[1] = -1.0f;
	}
}
