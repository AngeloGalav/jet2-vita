/* JSRF Decompilation: JSRF/Actor/CPathThrower_MAYBE.cpp
Object 0x000E3720-?: the mission object CPathThrower_MAYBE (vtable 0x001CED20, 16
slots, second vtable 0x001CED18 at 0x44; 0x22C bytes), a member of the group
that the factory 0x000E4E10 makes for a mission object, the sound callback
that the factory stores in its owner, and the machine of the group
(CShadowVolumes, vtable 0x001CED6C: its methods start at 0x000E5030 and are not
written in this file yet). It derives from CActBase and from the path node
CPathNode, like CPathEnemy, but overrides only the slots below.
*/

#include "CPathThrower_MAYBE.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

// The mark of the tag (an absolute pointer to it is in the tag) and the tag
// that the object registers
// Address: 0x002188E8
static TagMarkSource g_pathThrowerTagMark = {
	{ {
		{ -30.0f, -24.0f, -30.0f },
		{ 30.0f, -24.0f, -30.0f },
		{ 30.0f, -24.0f, 10.0f },
		{ -30.0f, -24.0f, 10.0f },
		{ 30.0f, -24.0f, -30.0f },
		{ -30.0f, 20.0f, -30.0f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 3.2e-05f, 12.066109f, -3.690448f },
	{ 4.2e-05f, 1.467461f, -3.69045f }
};

// Address: 0x00218990
static TagData g_pathThrowerTag = {
	{ {
		{ -30.0f, -24.0f, -30.0f },
		{ 30.0f, -24.0f, -30.0f },
		{ 30.0f, -24.0f, 10.0f },
		{ -30.0f, -24.0f, 10.0f },
		{ 30.0f, -24.0f, -30.0f },
		{ -30.0f, 20.0f, -30.0f }
	}, {
		{ -1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, -1.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		{ 0.0f, -1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f }
	} },
	{ 3.2e-05f, 12.066109f, -3.690448f },
	{ { &g_pathThrowerTagMark }, 1 },
	(eTAGTYPE)0, 0, { 0 }, { 0 }, { 0 }
};

// A sphere collider that no code of this object uses
// Address: 0x00218A48
ColliderSpherePart g_spareSphereParts[1] = {
	{ { 0.0f, 5.0f, 0.0f, 5.0f }, { 0.0f, 0.0f, 0.0f }, 3, 0x10 }
};
// Address: 0x00218A6C
ColliderSphere g_spareSphere = { g_spareSphereParts, 1, { 0.0f, 5.0f, 0.0f, 5.0f } };

// The cylinder that the members register for their collisions
// Address: 0x00218A84
static ColliderCylinderPart g_memberCylinderParts[1] = {
	{ { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 10.0f, { 0.0f, 0.0f, 0.0f }, 3, 0x10 }
};
// Address: 0x00218AB4
static ColliderCylinder g_memberCylinder = { g_memberCylinderParts, 1, { 0.0f, 0.0f, 0.0f, 10.0f } };

// Address: 0x00218ACC
static D3DVECTOR g_sphereOffset = { 0.0f, 1.9f, -6.5f };
// Address: 0x00218AD8
static D3DVECTOR g_muzzleOffset = { -6.6f, -0.84f, -13.9f };
// Address: 0x00218AE4
D3DVECTOR4 g_drawSphereTemplate = { 0.0f, 0.0f, 0.0f, 300.0f };

// The points that the two collision objects of a member are moved to
// Address: 0x00218AF4
static D3DVECTOR g_longRailNormals[3] = {
	{ 0.270837f, 0.94984f, 0.156368f },
	{ 0.769085f, 0.459723f, 0.444031f },
	{ 0.828019f, -0.292995f, 0.478057f }
};
// Address: 0x00218B18
static D3DVECTOR g_longRailPoints[3] = {
	{ 2.862633f, 13.760762f, 25.381582f },
	{ -23.852676f, 23.91756f, 9.957493f },
	{ -16.975729f, 49.8304f, 13.9279f }
};
// Address: 0x00218B3C
static D3DVECTOR g_shortRailNormals[2] = {
	{ -0.826548f, 0.298483f, -0.477207f },
	{ -0.826548f, 0.298483f, -0.477207f }
};
// Address: 0x00218B54
static D3DVECTOR g_shortRailPoints[2] = {
	{ -29.6062f, 21.834105f, 6.635691f },
	{ -21.600464f, 51.392967f, 11.257809f }
};

// Address: 0x000E3720
// Status: matching
// The sound for an event of the owner (the callback that MakePathGroup stores
// in it).
int __cdecl PlayGroupSound(int event, D3DVECTOR * position) {
	int sound = g_missionGeometry->GetSoundGroup(0x10);
	int id;
	switch (event) {
	case 12:
		id = (int)(g_missionPlayer->random->get() * 3.0f);
		break;
	case 20:
		id = 8;
		break;
	case 17:
		id = 0xB;
		break;
	case 37:
		sound = 0x22;
		id = 4;
		break;
	case 39:
		sound = 0x22;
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

// Address: 0x000E45D0
// Status: matching
CPathThrower_MAYBE::CPathThrower_MAYBE(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, PathRecord * record)
	: CActBase(lpParent, ActID, Flags) {
	this->position = record->position;
	this->angles = record->angles;
	this->points = record->points;
	this->pointCount = record->count;
	this->flags = 0;
	this->state = 0;
	this->tilt = 0;
	this->turn = 0;
	this->target = this->points[0];
	this->probeTo = this->position;
	this->index = 0;
	this->probeFrom = this->position;
	this->turnSpeed = 0xF;
	this->cooldown_MAYBE = 0;
	PathThrowerFile * file = (PathThrowerFile *)FileGet(eFILETYPE_ENEMY, 0x10, 0, 0);
	this->models = file->models;
	this->sphere = this->models[0]->secondMesh->sphere;
	// g_drawSphereTemplate is a global: VC7 would move the loads of a static above the stores of the point before, as it
	// may not when the data could alias them.
	this->drawSphere = g_drawSphereTemplate;
	this->file = file->animation;
	this->secondFrame_MAYBE = 0.0f;
	this->pose = NewAnimation(this->file->entries[0], 1);
	this->startPose = NewAnimation(this->file->entries[0], 1);
	this->entry.collision = g_collisionManager.MakeObject(*file->collision, this->m_ActID);
	ObjectGrindPathFile rail = { (GrindPathNode *)&g_scratchPad, 2, 0 };
	this->shortRail = g_collisionManager.MakeRail(&rail, -1);
	rail.nodeCnt = 3;
	this->longRail = g_collisionManager.MakeRail(&rail, -1);
	this->cylinderQuery.collider = g_collisionManager.createColliderCylinder(&g_memberCylinder);
	this->cylinderQuery.mask1 = 8;
	this->cylinderQuery.mask2 = 1;
	this->cylinderQuery.results = NULL;
	memset(&this->query, 0, sizeof(this->query));
	this->query.mask = 0xF3FF;
	if (((CFlock *)this->m_lpParent)->flags & 0x4000) {
		PushMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		RotateY(this->angles.y + 0x8000);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		this->tag = g_lpTagManager.registerTag_MAYBE(&g_pathThrowerTag, -1, -1, TRUE, 0.1f, 1, this->m_ActID, -1);
		PopMatrix();
		this->point = g_pointRegistry.AddMember(1, FALSE, -1, -1);
	} else {
		this->tag = -1;
		this->point = -1;
	}
	this->tagGlowFrom_MAYBE = 0.0f;
	this->tagGlowTo_MAYBE = 0.0f;
	this->pointHeld = 0;
	this->sound = -1;
	this->light = g_lightStack.LightValue(&this->position, -1);
}

// Address: 0x000E48F0
// Status: matching
// CPathThrower_MAYBE::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000E3830
// Status: matching
CPathThrower_MAYBE::~CPathThrower_MAYBE() {
	this->owner->StopSoundHandle(&this->sound);
	if (this->point != -1) {
		g_pointRegistry.RemovePoint(this->point);
	}
	if (this->tag != -1) {
		g_lpTagManager.RemoveTag(this->tag);
	}
	if (this->cylinderQuery.collider != NULL) {
		g_collisionManager.freeCollider(this->cylinderQuery.collider);
	}
	if (this->longRail != -1) {
		g_collisionManager.RemoveRail(this->longRail);
	}
	if (this->shortRail != -1) {
		g_collisionManager.RemoveRail(this->shortRail);
	}
	if (this->entry.collision != NULL) {
		g_collisionManager.RemoveNode(this->entry.collision);
	}
	operator_delete_wrapper(this->startPose);
	operator_delete_wrapper(this->pose);
}

// Address: 0x000E3930
// Status: matching
void CPathThrower_MAYBE::DrawListDefault(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	switch (phase) {
	case 7:
		TransformVertex(&this->sphere.x, &this->models[0]->secondMesh->sphere.x);
		this->m_fZ = this->sphere.z;
		break;
	case 8: {
		if (this->pointHeld != 0) {
			g_missionGeometry->ReleasePoint(&this->point);
			this->pointHeld = 0;
		}
		g_missionGeometry->UpdatePointSprite(this->point);
		RotateY(this->angles.y + 0x8000);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		EnemyModel * model;
		if (!(this->flags & 0x2000)) {
			model = (EnemyModel *)this->models[0];
		} else {
			model = (EnemyModel *)this->models[1];
		}
		PushMatrix();
		model->Animate(this->pose, 0.0f);
		model->LoadMeshMatrix(2);
		SetTranslateTransformedCoord(&g_sphereOffset.x);
		StoreMatrix(this->matrix);
		TransformVertex(&this->drawSphere.x, NULL);
		PopMatrix();
		if (this->drawSphere.z > 600.0f || !g_pMGameGLInterface->SphereVisibility(&this->drawSphere)) {
			this->flags |= 0x1000000;
		} else {
			this->flags &= ~0x1000000;
		}
		int visible = g_missionGeometry->GetVisibility(model, &this->sphere, 300.0f, 500.0f, 700.0f);
		if (visible == 0) {
			return;
		}
		if (visible == 1) {
			model->flags &= ~0x10;
			model->flags |= 0x10;
		} else if (visible == 2) {
			model->flags &= ~0x10;
			model->flags |= 0x10;
		} else {
			model->flags &= ~0x10;
		}
		model->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
		model->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
		model->stage1AlphaOffset = this->light;
		model->Draw(this->pose, 0.0f);
		model->LoadMeshMatrix(2);
		g_missionGeometry->DrawTagProgress(this->tag);
		break;
	}
	case 13:
		if (this->flags & 0x2000) {
			return;
		}
		RotateY(this->angles.y + 0x8000);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		this->models[4]->Draw(this->file->entries[2], this->secondFrame_MAYBE);
		LoadMatrix(this->matrix);
		g_pMGameGLInterface->SetBlendFunc(0x302, 1);
		this->models[2]->Draw(0, 0);
		g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		break;
	}
}

// Address: 0x000E3BB0
// Status: matching
void CPathThrower_MAYBE::DrawListFreezeCam(unsigned phase) {
	SetTranslateTransformedCoord(&this->position.x);
	switch (phase) {
	case 7:
		TransformVertex(&this->sphere.x, &this->models[0]->secondMesh->sphere.x);
		this->m_fZ = this->sphere.z;
		break;
	case 8: {
		RotateY(this->angles.y + 0x8000);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		EnemyModel * model;
		if (!(this->flags & 0x2000)) {
			model = (EnemyModel *)this->models[0];
		} else {
			model = (EnemyModel *)this->models[1];
		}
		PushMatrix();
		model->Animate(0, 0);
		model->LoadMeshMatrix(2);
		SetTranslateTransformedCoord(&g_sphereOffset.x);
		StoreMatrix(this->matrix);
		TransformVertex(&this->drawSphere.x, NULL);
		PopMatrix();
		if (this->drawSphere.z > 600.0f || !g_pMGameGLInterface->SphereVisibility(&this->drawSphere)) {
			this->flags |= 0x1000000;
		} else {
			this->flags &= ~0x1000000;
		}
		int visible = g_missionGeometry->GetVisibility(model, &this->sphere, 300.0f, 500.0f, 700.0f);
		if (visible == 0) {
			return;
		}
		if (visible == 1) {
			model->flags &= ~0x10;
			model->flags |= 0x10;
		} else if (visible == 2) {
			model->flags &= ~0x10;
			model->flags |= 0x10;
		} else {
			model->flags &= ~0x10;
		}
		model->tagGlowFrom_MAYBE = this->tagGlowFrom_MAYBE;
		model->tagGlowTo_MAYBE = this->tagGlowTo_MAYBE;
		model->Draw(0, 0);
		break;
	}
	case 13:
		if (this->flags & 0x2000) {
			return;
		}
		LoadMatrix(this->matrix);
		g_pMGameGLInterface->SetBlendFunc(0x302, 1);
		this->models[2]->Draw(0, 0);
		g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
		break;
	}
}

// Inline: folded into 0x000B3DE0
inline void CPathThrower_MAYBE::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x000E3D80
// Status: matching
void CPathThrower_MAYBE::EnterAimAtPlayer() {
	this->target = g_missionPlayer->playerPosition;
	this->target.y += 10.0f;
	this->cylinderQuery.collider->parts->radius = 15.0f;
	this->cylinderQuery.collider->parts->radius = 15.0f;
	this->counter = 0xC;
	this->state = 2;
	this->owner->RunCallback(0xC, &this->position);
}

// Address: 0x000E3E00
// Status: matching
void CPathThrower_MAYBE::EnterWalk() {
	this->target = this->points[this->index];
	this->cylinderQuery.collider->parts->radius = 10.0f;
	this->cylinderQuery.collider->parts->radius = 10.0f;
	this->turnSpeed = 0xF;
	this->cooldown_MAYBE = 0x3C;
	this->state = 0;
	this->owner->StopSoundHandle(&this->sound2);
}

// Address: 0x000E3E80
// Status: matching
void CPathThrower_MAYBE::EnterFinished() {
	this->flags |= 0x2000;
	this->state = 5;
	this->RemoveFromPath();
	this->finishBlend = 0.0f;
	PoseTreeAtTime(this->models[0]->meshes, this->startPose, 0, this->pose, 0.0f);
	this->owner->StopSoundHandle(&this->sound);
	this->owner->RunCallback(0x11, &this->position);
	g_missionGeometry->ShowTextOverlay();
}

// The empty state 5: folded into the identical body at 0x00011C90.
void CPathThrower_MAYBE::State5() {
}

// Address: 0x000E3F10
// Status: matching
void CPathThrower_MAYBE::UpdateCollision() {
	if (this->flags & 0x100) {
		this->cylinderQuery.results = NULL;   // not asked for this tick: no list of an earlier one is left to be read
		return;
	}
	PushMatrix();
	g_collisionManager.MoveObjectCollision(this->entry.collision, this->pose, 0.0f);
	g_collisionManager.registerObjectCollisions(&this->entry);
	if (!(this->flags & 0x2000)) {
		this->models[0]->LoadMeshMatrix(2);
		if (this->distance < 300.0f && this->cooldown_MAYBE == 0) {
			this->cylinderQuery.collider->parts->from = this->probeFrom;
			this->cylinderQuery.collider->parts->to = this->probeTo;
			vSubScaleAdd(&this->cylinderQuery.collider->centre, &this->probeFrom, &this->probeTo, 0.5f);
			this->cylinderQuery.collider->radius = this->length * 0.5f + 10.0f;
			g_collisionManager.addColliderCylinderQuery(&this->cylinderQuery);
		} else {
			this->cylinderQuery.results = NULL;
		}
		D3DVECTOR direction = { 0.0f, 0.0f, -1.0f };
		TransformVertex(&this->probeFrom.x, NULL);
		TransformNormal(&direction.x, &direction.x);
		this->normal = direction;
		vProd(&direction, &direction, 300.0f);
		vSum(&this->probeTo, &this->probeFrom, &direction);
		if (this->distance < 300.0f) {
			g_collisionManager.PointsBounds(&this->query.bounds, &this->probeFrom, 2);
			g_collisionManager.addQuery(&this->query, this->m_ActID);
		} else {
			this->query.results.stageResultCnt = 0;
			this->query.results.objectResultCnt = 0;
		}
	}
	ObjectGrindPathNode * object = g_collisionManager.FindGrindPathNode(this->shortRail);
	this->models[0]->LoadMeshMatrix(0);
	if (object != NULL) {
		for (int i = 0; i < (int)object->nodeCnt; i++) {
			TransformVertex(&object->nodes[0][i].pos.x, &g_shortRailPoints[i].x);
			TransformNormal(&object->nodes[0][i].normal.x, &g_shortRailNormals[i].x);
			object->nodes[1][i].pos = object->nodes[0][i].pos;
			object->nodes[1][i].normal = object->nodes[0][i].normal;
		}
		g_collisionManager.PathBounds(&object->bounds, object->nodes[0], object->nodeCnt);
	}
	object = g_collisionManager.FindGrindPathNode(this->longRail);
	if (object != NULL) {
		for (int i = 0; i < (int)object->nodeCnt; i++) {
			TransformVertex(&object->nodes[0][i].pos.x, &g_longRailPoints[i].x);
			TransformNormal(&object->nodes[0][i].normal.x, &g_longRailNormals[i].x);
			object->nodes[1][i].pos = object->nodes[0][i].pos;
			object->nodes[1][i].normal = object->nodes[0][i].normal;
		}
		g_collisionManager.PathBounds(&object->bounds, object->nodes[0], object->nodeCnt);
	}
	PopMatrix();
}

// Address: 0x000E4910
// Status: matching
// Runs every tick: the turn takes its share of a frame's, the waits count on g_frame.
void CPathThrower_MAYBE::Exec0Default() {
	TICK_EVERY(this);
	(this->*g_pathThrowerStates[this->state])();
	this->UpdatePose();
	this->distance = vDist(&this->position, &g_missionPlayer->playerPosition);
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->angles.y + 0x8000);
	RotateX(this->angles.x);
	RotateZ(this->angles.z);
	this->models[0]->Animate(this->pose, 0.0f);
	this->UpdateCollision();
	if (this->tag != -1) {
		this->models[0]->LoadMeshMatrix(2);
		if (this->distance < 100.0f) {
			g_lpTagManager.SetTagActive(this->tag, TRUE);
			g_missionGeometry->RefreshTagPosition(this->tag);
		} else {
			g_lpTagManager.SetTagActive(this->tag, FALSE);
		}
	}
	PopMatrix();
}

// Address: 0x000E4250
// Status: matching
void CPathThrower_MAYBE::UpdatePose() {
	if (!(this->flags & 0x2000)) {
		float blend = (float)this->turn * 3.0517578e-05f + 1.0f;
		float weight = 1.0f - (float)this->tilt * 0.00012207031f;
		weight = fmax(weight, 0.0f);
		weight = fmin(weight, 2.0f);
		PoseTree(this->models[0]->meshes, this->pose, 0, this->file->entries[0], blend, this->file->entries[1], weight);
		addModOrClamp(this->file->entries[2], &this->secondFrame_MAYBE, 0.5f * g_step, FALSE);
	} else if (this->finishBlend < 1.0f) {
		this->finishBlend = this->finishBlend + (1.0f / 60.0f) * g_step;
		PoseTreeBlend(this->models[0]->meshes, this->pose, 0, this->startPose, 0.0f, this->file->entries[3], 0.0f, this->finishBlend);
	}
}

// Address: 0x000E4A00
// Status: matching
void CPathThrower_MAYBE::SteerAlongPoints() {
	int turn = this->TurnToTarget();
	if (turn == 0) {
		this->index++;
		if (this->index >= this->pointCount) {
			this->index = 0;
		}
		this->target = this->points[this->index];
	} else if (g_frame) {
		if (max(turn, -turn) < 0x888) {
			this->turnSpeed--;
			if (this->turnSpeed < 0xF) {
				this->turnSpeed = 0xF;
			}
		} else if (this->turnSpeed < 0x3C) {
			this->turnSpeed++;
		}
	}
	if (g_frame && this->cooldown_MAYBE > 0) {
		this->cooldown_MAYBE--;
	}
}

// Address: 0x000E4AB0
// Status: matching
void CPathThrower_MAYBE::ThrowAtPlayer() {
	this->turnSpeed = (int)((2.0f - this->distance * 0.0033333334f) * 91.0f);
	this->target = g_missionPlayer->playerPosition;
	this->target.y += 10.0f;
	this->TurnToTarget();
	if (g_frame) {
		this->counter--;
	}
	if (g_frame && this->counter <= 0) {
		this->counter = 0xC;
		D3DVECTOR direction = g_missionPlayer->olderPositionCopy;
		PushMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		RotateY(this->angles.y + 0x8000);
		RotateX(this->angles.x);
		RotateZ(this->angles.z);
		this->models[0]->Animate(this->pose, 0.0f);
		this->models[0]->LoadMeshMatrix(2);
		D3DVECTOR muzzle;
		TransformVertex(&muzzle.x, &g_muzzleOffset.x);
		PopMatrix();
		vSub(&direction, &muzzle);
		SpawnThrownObject(NULL, &muzzle, &direction, 0);
	}
	if (this->owner->IsSoundHandlePlaying(this->sound2)) {
		this->owner->PlaySoundAt(this->sound2, &this->position);
	} else if (g_frame) {
		this->sound2 = this->owner->RunCallback(0x25, &this->owner->position);
	}
}

// Address: 0x000E4370
// Status: matching
// Turns the member toward the point it walks to: the tilt and the turn follow
// the direction (in the frame of the model) at the speed of +0x144. Returns
// how far the turn still has to go.
int CPathThrower_MAYBE::TurnToTarget() {
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->angles.y + 0x8000);
	RotateX(this->angles.x);
	RotateZ(this->angles.z);
	this->models[0]->Animate(0, 0);
	this->models[0]->LoadMeshMatrix(2);
	D3DVECTOR direction;
	D3DVECTOR here;
	TransformVertex(&here.x, NULL);
	vDiff(&direction, &this->target, &here);
	if (this->owner->IsSoundHandlePlaying(this->sound)) {
		this->owner->PlaySoundAt(this->sound, &here);
	} else if (g_frame) {
		this->sound = this->owner->RunCallback(0x14, &here);
	}
	TransposeMatrix();
	TransformNormal(&direction.x, &direction.x);
	PopMatrix();
	int tilt;
	if (direction.y > 0.0f) {
		tilt = ATan(direction.y, FSqrt(direction.x * direction.x + direction.z * direction.z));
		if (tilt > 0x2000) {
			tilt = 0x2000;
		}
	} else if (direction.y < 0.0f) {
		tilt = ATan(direction.y, FSqrt(direction.x * direction.x + direction.z * direction.z));
		if (tilt < -0x2000) {
			tilt = -0x2000;
		}
	} else {
		tilt = 0;
	}
	// the turn speed is whole angle units a frame: a tick takes its share, the rest is kept
	this->tilt = g_missionGeometry->MoveAngleTowards(this->tilt, tilt, TickWhole(TickRest(this, 0), (float)this->turnSpeed));
	int turn = (short)(ATan(direction.x, direction.z) - 0x8000);
	this->turn = (short)g_missionGeometry->MoveAngleTowards(this->turn, turn, TickWhole(TickRest(this, 1), (float)this->turnSpeed));
	return turn - this->turn;
}

// Address: 0x000E4C20
// Status: matching
// Quality: stand-in (one UINT holds the contact pointer and then the found flag; separate pointers take a slot more)
// Pushes the end of the segment out of the walls: the segment from +0xDC to
// +0xE8 is tested against the stage and the objects, and again from the other
// end; the end point moves to the middle of the two contacts, or is pushed along
// the normal by 10.
// The variables first and second hold the contact (a pointer) and then 1, which keeps them in one stack slot.
// A contact behind the start reverses the push, and VC7 threads the tests of reversed straight to the arms.
void CPathThrower_MAYBE::PushOutOfWalls() {
	if (this->cylinderQuery.results != NULL) {
		if (this->state != 2) {
			this->state = 1;
		}
	} else if (this->state == 2) {
		this->state = 3;
	}
	if (this->query.results.stageResultCnt > 0 || this->query.results.objectResultCnt != 0) {
		void * first = 0;
		void * second = 0;
		BOOL reversed = FALSE;
		SegmentHits hits;
		float distance;
		D3DVECTOR pointA;
		D3DVECTOR pointB;
		if (g_collisionManager.TraceSegment(&this->query.results, &this->probeFrom, &this->probeTo, &hits, 0xFFFF, -1)) {
			if (g_collisionManager.NearestContact(&hits, (void * *)&first) == 0) {
				pointA = ((SegmentStageHit *)first)->point;
				distance = ((SegmentStageHit *)first)->distance;
			} else {
				pointA = ((SegmentObjectHit *)first)->tri.point;
				distance = ((SegmentObjectHit *)first)->tri.distance;
			}
			first = (void *)1;
		}
		if (g_collisionManager.TraceSegment(&this->query.results, &this->probeTo, &this->probeFrom, &hits, 0xFFFF, -1)) {
			if (this->FindFarthestContact(&hits, (void * *)&second) == 0) {
				pointB = ((SegmentStageHit *)second)->point;
			} else {
				pointB = ((SegmentObjectHit *)second)->tri.point;
			}
			second = (void *)1;
			if (first != 0 && vDist(&this->probeFrom, &pointB) < distance) {
				reversed = TRUE;
			}
		}
		if (!reversed && first != 0 && second != 0) {
			vSubScaleAdd(&this->probeTo, &pointA, &pointB, 0.5f);
		} else if (!reversed && first != 0) {
			D3DVECTOR push = this->normal;
			vProd(&push, &push, 10.0f);
			vAdd(&this->probeTo, &push);
		} else if (second != 0) {
			D3DVECTOR push = this->normal;
			vProd(&push, &push, -10.0f);
			vAdd(&this->probeTo, &push);
		}
	}
}

// Address: 0x000E4540
// Status: matching
// Finds the contact with the greatest distance among the hits of the stage and
// of the objects; returns 1 if it is one of the objects.
int CPathThrower_MAYBE::FindFarthestContact(SegmentHits * hits, void * * best) {
	float nearest = 0.0f;
	int object = 0;
	*best = NULL;
	if (hits->stageCnt > 0) {
		for (UINT i = 0; i < hits->stageCnt; i++) {
			if (nearest < hits->stage[i].distance) {
				nearest = hits->stage[i].distance;
				*best = &hits->stage[i];
			}
		}
	}
	if (hits->objectCnt > 0) {
		for (UINT i = 0; i < hits->objectCnt; i++) {
			if (nearest < hits->object[i].tri.distance) {
				object = 1;
				nearest = hits->object[i].tri.distance;
				*best = &hits->object[i];
			}
		}
	}
	return object;
}

// Address: 0x000E4E10
// Status: matching
// Makes the machine of the group and one member for each record, hands the
// owner the sound callback and links the members into a path.
void __cdecl MakePathGroup(CFlock * owner, PathRecords * record) {
	PathRecord * entry = record->records;
	CPathNode * prev = NULL;
	CShadowVolumes * machine = new CShadowVolumes;
	owner->walker = machine;
	machine->owner = owner;
	owner->m_ActFlag = (eACTFLAG)0x400;
	owner->callback = PlayGroupSound;
	for (UINT i = 0; i < record->count; i++, entry++) {
		CPathThrower_MAYBE * member = new CPathThrower_MAYBE(owner, (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONOBJECT_MIN, eACTID_MISSIONOBJECT_MAX), (eACTFLAG)0x1100, entry);
		member->AddToPath(prev, owner, i);
		prev = member;
	}
}

// Address: 0x00258470
PathThrowerState g_pathThrowerStates[] = {
	&CPathThrower_MAYBE::SteerAlongPoints, &CPathThrower_MAYBE::EnterAimAtPlayer, &CPathThrower_MAYBE::ThrowAtPlayer,
	&CPathThrower_MAYBE::EnterWalk, &CPathThrower_MAYBE::EnterFinished, &CPathThrower_MAYBE::State5,
};

// Address: 0x0018BF30
// Status: matching
// Symbol: _$E1
