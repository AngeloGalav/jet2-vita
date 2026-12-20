/* JSRF Decompilation: JSRF/Stage/CStage.cpp
Object 0x00074BD0-0x00074D5D: CStage, a stage object
that holds a loaded stage file. Functions are in original address order; the
scalar deleting destructor 0x00074D40 is generated with the vtable by the
constructor.
*/

#include "CStage.hpp"
#include "CStageRegions.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"

UINT getMissionFlags5Inverted();
void NetDoorsGuestTick(StageBin * stage);

// Address: 0x00074BD0
// Status: matching
// Sets three flag bits (0x20810C) and takes the stage file; the lookup of the
// file manager (id 7) has no use, and the file's GetVisuals value goes to
// g_stageRegions.
CStage::CStage(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, StageBin * stageBin) :
	CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x20810C);
	this->stageFile = stageBin;
	g_lpActMan->GetAction(eACTID_FILEMANAGER);
	g_stageRegions.setFirstMember(this->stageFile->GetVisuals());
}

// Address: 0x00074C60
// Status: matching
// Empty; the compiler stores the vtable and jumps to ~CActBase.
CStage::~CStage() {
}

// Address: 0x00074C70
// Status: matching
// Registers the stage file's collisions and grind paths with the collision
// manager, then calls AddTextureAnimations on the file.
void CStage::Exec0Default() {
	TICK_EVERY(this);
	this->collisions.header = (Collisions *)this->stageFile->GetCollisions();
	g_collisionManager.registerStageCollisions(&this->collisions);
	NetDoorsGuestTick(this->stageFile);   // port: the online world's tower in the Rokkaku Expo Stadium site (Mission/NetDoors.cpp)
	this->grindPaths.header = (GrindPathGroup * *)this->stageFile->GetRails();
	g_collisionManager.registerStageGrindPath(&this->grindPaths);
	// StageBin::AddTextureAnimations, by the tick's share of a frame: the stage's scrolling textures move every tick
	StageBin * file = this->stageFile;
	for (UINT k = 0; k < 5; k++) {
		if (file->textureAnims[file->animGroup][k] != NULL) {
			addModOrClamp((Motion *)file->textureAnims[file->animGroup][k], &file->animFrames[file->animGroup][k], g_textureAnimIncrements[k] * g_step, FALSE);
		}
	}
}

// Slots 6 and 12: not in this object's code; folded into the identical body
// at 0x000B3DE0 (a virtual call of slot 3), as is slot 15 below.
inline void CStage::DrawListEvent(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CStage::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x00074CB0
// Status: matching
// Draw phases (the argument) of the stage file: 0 and 1 and 8 call one
// method each, 7 stores the float ListSorted returns in m_fZ, 17 and 18
// call DrawOwnMatrix only when bit 0x100 of getMissionFlags5Inverted is set.
// Other values do nothing.
void CStage::DrawListDefault(unsigned phase) {
	switch (phase) {
	case 0:
		this->stageFile->DrawStatic();
		break;
	case 1:
		this->stageFile->DrawTransparent();
		break;
	case 7:
		this->m_fZ = this->stageFile->ListSorted();
		break;
	case 8:
		this->stageFile->DrawSorted();
		break;
	case 17:
	case 18:
		if (getMissionFlags5Inverted() & 0x100) {
			this->stageFile->DrawOwnMatrix();
		}
		break;
	}
}

// Slot 15, folded with slots 6 and 12 into 0x000B3DE0.
inline void CStage::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

// Address: 0x00074D40
// Status: matching
// CStage::`scalar_deleting_destructor', generated here with the vtable
// by the constructor 0x00074BD0.
