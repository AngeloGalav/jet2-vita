/* JSRF Decompilation: JSRF/Menu/CopSpawnView.cpp
CopSpawnView, 0x0001E140-0x0001E4CF. The constructor is defined first: it waits for the implicit
~CDrawBase its unwinding needs, which makes that compile at once, so the destructor and the slots
after it come out in place and the constructor and the scalar deleting destructor follow them.
Exec1FreezeCam, defined ahead of the PlaceCamera it calls, waits and follows those two.
*/

#include "../Event/EventPlayerTypes.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x0001E280
// Status: matching
CopSpawnView::CopSpawnView(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, CopSpawnData * mssnData) :
	CDrawBase(lpParent, ActID, ActFlag) {
	this->position   = mssnData->position;
	this->cameraPos1 = mssnData->cameraPos1;
	this->cameraPos2 = mssnData->cameraPos2;

	this->fieldOfView = 0x471C;
	this->rollStart = 0x9BE;
	this->rollEnd = -0xC83;

	this->m_Viewport = g_fullScreenViewport;

	this->progress = 0.0f;
	this->progressStep = 1.0f / 90.0f;
	this->stage = 0;
	this->framesLeft = 90;

	g_lpActMan->setFreezeCamNextFrame(TRUE);
}

// Address: 0x0001E3A0
// Status: matching
// CopSpawnView::`scalar_deleting_destructor', generated with the vtable by
// the constructor.

// Address: 0x0001E140
// Status: matching
CopSpawnView::~CopSpawnView() {
	g_lpActMan->setFreezeCamNextFrame(FALSE);
}

// Slot 10 of the vtable. Not in this object's code: the linker folded it into
// the identical CGraffitiSoulSpawnView method at 0x00042880 (GraffitiSoulViews),
// so it was a COMDAT, i.e. inline; it is verified by content there.
inline void CopSpawnView::Exec0FreezeCam() {
	TICK_EVERY(this);
	this->copySomeVectors();
}

// Address: 0x0001E3C0
// Status: matching
// Slot 11 of the vtable: the same as CGraffitiSoulSpawnView::Exec1FreezeCam
// (GraffitiSoulViews defines that one inline and it is folded into this one).
// Phase 0 advances the move and clamps it at 1; when its frame count runs out
// it switches to phase 1 for 30 frames, after which the view deletes itself
// and its children. The camera is placed every frame (PlaceCamera, folded
// into the identical method of that class).
void CopSpawnView::Exec1FreezeCam() {
	switch (this->stage) {
		case 0:
			// the move takes the tick's share of a frame's step; the frames left are counted on the 60 Hz frames
			this->progress += this->progressStep * g_step;
			if (this->progress > 1.0f) {
				this->progress = 1.0f;
			}
			// > 0 rather than != 0: the original tests with jbe
			if (g_frame && this->framesLeft > 0 && --this->framesLeft == 0) {
				this->stage = 1;
				this->framesLeft = 30;
			}
			break;
		case 1:
			if (g_frame && this->framesLeft > 0 && --this->framesLeft == 0) {
				this->SetDelete(this);
				this->SetDeleteChild(this->m_lpChild);
			}
			break;
	}
	this->PlaceCamera();
}

// Places the camera: eases from the first to the second camera position
// (1 - (1 - t)^2) and looks at the target, rolling by the AngleDiff value
// scaled the same way. Not in this object's code: the linker folded it into
// the identical CGraffitiSoulSpawnView method at 0x00042890 (GraffitiSoulViews),
// so it was a COMDAT; it is verified by content there.
inline void CopSpawnView::PlaceCamera() {
	float t = 1.0f - this->progress;
	float s = 1.0f - t * t;

	D3DVECTOR pos;
	pos.x = (this->cameraPos2.x - this->cameraPos1.x) * s + this->cameraPos1.x;
	pos.y = (this->cameraPos2.y - this->cameraPos1.y) * s + this->cameraPos1.y;
	pos.z = (this->cameraPos2.z - this->cameraPos1.z) * s + this->cameraPos1.z;

	int roll = (int)(AngleDiff(this->rollStart, this->rollEnd) * s) + this->rollStart;

	this->cameraPosition[0] = pos.x;
	this->cameraPosition[1] = pos.y;
	this->cameraPosition[2] = pos.z;
	this->cameraTarget[0] = this->position.x;
	this->cameraTarget[1] = this->position.y;
	this->cameraTarget[2] = this->position.z;
	this->cameraFov    = this->fieldOfView;
	this->cameraRoll    = roll;
}

// Address: 0x0001E1A0
// Status: matching
// Slot 12 of the vtable: phase 0x13 places the camera and draws the children
// in a view of its own, phase 0x14 draws the children again with the viewport
// and projection only. The three other camera views have the same method,
// folded into this one.
void CopSpawnView::DrawListFreezeCam(unsigned phase) {
	switch (phase) {
	case 0x14:
		g_pMGameGLInterface->setViewport(&this->m_Viewport);
		g_pMGameGLInterface->SetProjection(this->cameraFov, 1.0f, 5000.0f);
		g_lpActMan->DrawChildren();
		break;
	case 0x13:
		if (g_texIndex != -1) {
			g_texIndex = -1;
			g_pMGameGLInterface->setRenderTargetFromArray(-1);
		}
		g_pMGameGLInterface->setViewport(&this->m_Viewport);
		g_pMGameGLInterface->SetProjection(this->cameraFov, 1.0f, 5000.0f);
		LookAt(this->cameraPosition, this->cameraTarget, this->cameraRoll);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)this->cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)this->cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
		break;
	}
}

// Address: 0x0001E460
// Status: matching
// Called from CMission::MakeCopSpawnView. The first parameter is the mission, taken
// as CActBase because CMission is not declared yet.
int createCopSpawnView(CActBase * mssn, CopSpawnData * mssnData) {
	g_lpActMan->GetAction(eACTID_COPSPAWNVIEW);
	new CopSpawnView(mssn, eACTID_COPSPAWNVIEW, eACTFLAG_CAMERA, mssnData);
	return eACTID_COPSPAWNVIEW;
}


extern D3DRECT g_fullScreenViewport;
// Address: 0x001EBAD0
D3DRECT g_fullScreenViewport = { 0, 0, 0x280, 0x1E0 };
