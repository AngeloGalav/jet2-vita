/* JSRF Decompilation: JSRF/Mission/CObjectiveTarget.cpp
Object 0x000E7670-0x000E7EB6: the mission object CObjectiveTarget (vtable
0x001CEDF0, second vtable 0x001CEDE8 at 0x44, 0x104 bytes), a member of the
group that the factory 0x000E7D70 makes for a mission object, and the machine
of the group (CMemberDrawer, vtable 0x001CEE30). It derives from CActBase and
from the path node CPathNode, like CPathThrower_MAYBE (CPathThrower_MAYBE), and
overrides only the slots below.
*/

#include "CObjectiveTarget.hpp"
#include "../Files/Files.hpp"
#include "../Core/TickRate.hpp"

// The sphere that the members register for their collisions: two parts
// Address: 0x00218E70
static ColliderSpherePart g_objectiveSphereParts[2] = {
	{ { 0.0f, 14.0f, 0.0f, 4.0f }, { 0.0f, 0.0f, 0.0f }, 1, 0xF },
	{ { 0.0f, 4.0f, 0.0f, 4.0f }, { 0.0f, 0.0f, 0.0f }, 1, 0xF }
};
// Address: 0x00218EB8
static ColliderSphere g_objectiveSphere = { g_objectiveSphereParts, 2, { 0.0f, 9.0f, 0.0f, 9.0f } };

// Address: 0x000E7A60
// Status: matching
CObjectiveTarget::CObjectiveTarget(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, ObjectiveMember * record, UINT index)
	: CActBase(lpParent, ActID, Flags) {
	this->position = record->position;
	this->angles = record->angles;
	this->flags = 0x100;
	this->state = 0;
	this->index = index;
	ObjectiveFile * file = (ObjectiveFile *)FileGet(eFILETYPE_ENEMY, 0xF, 0, 0);
	this->model = (EnemyModel *)file->models[0];
	this->sphere = this->model->secondMesh->sphere;
	if (!(record->flags & 1)) {
		this->animation = file->animations[0];
	} else {
		this->animation = file->animations[1];
	}
	this->frame = g_fRng.get() * ((float)this->animation->frames - 1.0f);
	this->body.collider = g_collisionManager.createColliderSphere(&g_objectiveSphere);
	this->body.mask1 = 2;
	this->body.mask2 = 1;
	this->body.results = NULL;
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->angles.y + 0x8000);
	RotateX(this->angles.x);
	RotateZ(this->angles.z);
	g_collisionManager.setupSphereCollider(this->body.collider, &g_objectiveSphere);
	PopMatrix();
	this->pointId = g_pointRegistry.AddMember(1, FALSE, -1, -1);
	if (this->pointId != -1) {
		g_pointRegistry.SetPointEnabled(this->pointId, FALSE);
	}
	this->releasePoint_MAYBE = 0;
	EnemyFile * second = (EnemyFile *)FileGet(eFILETYPE_ENEMY, 0x12, 0, 0);
	if (second != NULL && record->flags == 0) {
		this->extraModel_MAYBE = second->models[0];
	} else {
		this->extraModel_MAYBE = NULL;
	}
	this->light = g_lightStack.LightValue(&this->position, -1);
}

// Address: 0x000E7670
// Status: matching
// The sound for an event of the owner (the callback that MakeObjectiveGroup stores
// in it).
int __cdecl PlayObjectiveSound(int eventId, D3DVECTOR * position) {
	int sound = g_missionGeometry->GetSoundGroup(0xF);
	int id;
	switch (eventId) {
	case 3:
		id = 5;
		break;
	case 0x10:
		id = (int)(g_missionPlayer->random->get() * 4.0f);
		break;
	case 0x2A:
		id = 4;
		break;
	default:
		return -1;
	}
	if (id != -1) {
		return g_missionPlayer->RequestSound(sound, id, position);
	}
	return -1;
}

// Address: 0x000E76F0
// Status: matching
CObjectiveTarget::~CObjectiveTarget() {
	if (this->pointId != -1) {
		g_pointRegistry.RemovePoint(this->pointId);
	}
	if (this->body.collider != NULL) {
		g_collisionManager.freeCollider(this->body.collider);
	}
}

// Address: 0x000E7770
// Status: matching
void CObjectiveTarget::Exec0Default() {
	TICK_EVERY(this);
	// only the idle state has something that moves; the others wait and decide, once a frame
	if (!g_frame && this->state != 1) {
		return;
	}
	(this->*g_objectiveTargetStates[this->state])();
}

// Address: 0x000E7790
// Status: matching
// Draws the member: places the model, fades it with the distance and animates it.
void CObjectiveTarget::DrawMember() {
	SetTranslateTransformedCoord(&this->position.x);
	if (this->releasePoint_MAYBE != 0) {
		g_missionGeometry->ReleasePoint(&this->pointId);
		this->releasePoint_MAYBE = 0;
	}
	g_missionGeometry->UpdatePointSprite(this->pointId);
	TransformVertex(&this->sphere.x, &this->model->secondMesh->sphere.x);
	int fade = g_missionGeometry->GetVisibility(this->model, &this->sphere, 100.0f, 300.0f, 500.0f);
	if (fade == 0) {
		return;
	}
	if (fade == 1) {
		this->model->flags &= ~0x10;
		this->model->flags |= 0x10;
	} else if (fade == 2) {
		this->model->flags &= ~0x10;
		this->model->flags |= 0x10;
	} else {
		this->model->flags = this->model->flags & ~0x10;
	}
	RotateY(this->angles.y + 0x8000);
	RotateX(this->angles.x);
	RotateZ(this->angles.z);
	this->model->stage1AlphaOffset = this->light;
	this->model->Draw(this->animation, this->frame);
}

// Address: 0x000E7890
// Status: matching
// State 0: waits until the player is near.
void CObjectiveTarget::State0() {
	if (!g_missionGeometry->IsSphereInView_MAYBE(&this->sphere, 500.0f)) {
		this->flags &= ~0x100;
		if (this->pointId != -1) {
			g_pointRegistry.SetPointEnabled(this->pointId, TRUE);
		}
		this->state = 1;
	}
}

// Address: 0x000E78F0
// Status: matching
// State 2, entered when the sphere was touched: takes the member off the path, records the
// objective and shows the effect; it sets the state 3 itself.
void CObjectiveTarget::State2() {
	this->state = 3;
	this->counter = 0;
	this->RemoveFromPath();
	g_SaveData.SetMiscObjective(this->index);
	PushMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateY(this->angles.y + 0x8000);
	RotateX(this->angles.x);
	RotateZ(this->angles.z);
	SpawnFadingModel(4);
	PopMatrix();
	D3DVECTOR effect = this->position;
	effect.y += 10.0f;
	CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (effects != NULL) {
		effects->CreateEffect(0x45, &effect, NULL);
	}
	this->owner->RunCallback(3, &effect);
}

// Address: 0x000E79C0
// Status: matching
// State 3: goes on to the state 4, which deletes the member.
void CObjectiveTarget::State3() {
	this->state = 4;
}

// Address: 0x000E79D0
// Status: matching
void CObjectiveTarget::DeleteMember() {
	if (this != NULL) {
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
	this->flags |= 0x20;
}

// Address: 0x000E7A00
// Status: matching
// Draw hook for the passes 7 and 8: the sort key of the owner, and the
// members of the path.
void CMemberDrawer::Draw(unsigned phase) {
	switch (phase) {
	case 7:
		this->owner->m_fZ = 20.0f;
		break;
	case 8: {
		CPathNode * first = this->owner->first;
		if (first != NULL) {
			CObjectiveTarget * member = (CObjectiveTarget *)first;
			while (member != NULL) {
				PushMatrix();
				member->DrawMember();
				PopMatrix();
				if (member->next == NULL) {
					break;
				}
				member = (CObjectiveTarget *)(CPathNode *)member->next;
			}
		}
		break;
	}
	}
}

// Address: 0x000E7C80
// Status: matching
// CObjectiveTarget::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x0018BFA0
// Status: matching
// Symbol: _$E1
// Address: 0x002584A0
ObjectiveTargetState g_objectiveTargetStates[] = {
	&CObjectiveTarget::State0, &CObjectiveTarget::LoopIdle, &CObjectiveTarget::State2,
	&CObjectiveTarget::State3, &CObjectiveTarget::DeleteMember,
};
