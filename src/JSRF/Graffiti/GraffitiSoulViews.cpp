/* JSRF Decompilation: JSRF/Graffiti/GraffitiSoulViews.cpp
Object 0x00042820-0x00042CBD: CGraffitiSoulSpawnView
and CGraffitiSoulCollectView, the camera views shown when a graffiti soul
appears and when it is collected, and the functions that spawn them.

Folded methods. CGraffitiSoulSpawnView::Exec1FreezeCam and
CGraffitiSoulCollectView::Exec0FreezeCam are in the vtables but not in this
object's code: the linker folded them into identical bodies of other objects
(0x0001E3C0 of CopSpawnView, 0x000439F0 of CMysteryTapeCollectView), as it
did both views' DrawListFreezeCam into CopSpawnView's (0x0001E1A0). Without
/Gy only COMDATs can be dropped, so they are inline (COMDAT) here. Conversely CopSpawnView's
Exec0FreezeCam and its camera function were folded into 0x00042880 and
0x00042890 of this object.

*/

#include "GraffitiSoulViews.hpp"
#include "../Files/SaveData.hpp"
#include "../../MUSASHI/MMatrix.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../../MUSASHI/CMGameGL.hpp"
#include "../Core/TickRate.hpp"

void SampleCameraAnimSmooth(const CameraBlock * in, CameraAnim * anim, float frame, CameraBlock * out);   // CEventCamera.cpp

// Address: 0x00042B00
// Status: matching
// Defined first on purpose; see the unit header.
CGraffitiSoulSpawnView::CGraffitiSoulSpawnView(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, GraffitiSoul * soul) :
	CDrawBase(lpParent, ActID, ActFlag) {
	// Field by field: a D3DVECTOR assignment is a block copy
	this->position_MAYBE.x   = soul->position_MAYBE.x;
	this->position_MAYBE.y   = soul->position_MAYBE.y;
	this->position_MAYBE.z   = soul->position_MAYBE.z;
	this->cameraPos1_MAYBE.x = soul->appearCameraPos1_MAYBE.x;
	this->cameraPos1_MAYBE.y = soul->appearCameraPos1_MAYBE.y;
	this->cameraPos1_MAYBE.z = soul->appearCameraPos1_MAYBE.z;
	this->cameraPos2_MAYBE.x = soul->appearCameraPos2_MAYBE.x;
	this->cameraPos2_MAYBE.y = soul->appearCameraPos2_MAYBE.y;
	this->cameraPos2_MAYBE.z = soul->appearCameraPos2_MAYBE.z;

	this->fieldOfView = 0x471C;
	this->rollStart = 0x9BE;
	this->rollEnd = -0xC83;

	this->m_Viewport = fullscreenViewport;

	this->progress = 0.0f;
	this->progressStep = 1.0f / 90.0f;
	this->stage = 0;
	this->framesLeft = 90;

	g_lpActMan->setFreezeCamNextFrame(TRUE);
}

// Address: 0x00042C20
// Status: matching
// CGraffitiSoulSpawnView::`scalar_deleting_destructor', generated here
// with the vtable by the constructor 0x00042B00.

// Address: 0x00042C40
// Status: matching
// Called from CMission::runNonblockingCmd (0x000585E0) when a graffiti soul
// appears. The first parameter is a CMission *; CMission is not
// declared yet, so it is taken as its base.
void SpawnGraffitiSoulView(CActBase * mssn, GraffitiSoul * soul) {
	new CGraffitiSoulSpawnView(mssn, eACTID_NOTINDEXED, eACTFLAG_CAMERA, soul);
}

// Address: 0x00042820
// Status: matching
CGraffitiSoulSpawnView::~CGraffitiSoulSpawnView() {
	g_lpActMan->setFreezeCamNextFrame(FALSE);
}

// Address: 0x00042880
// Status: matching
// Shared body: slot 10 of this vtable and of CopSpawnView's, and slot 1
// (Exec0Default) of CFullScreenView's.
void CGraffitiSoulSpawnView::Exec0FreezeCam() {
	TICK_EVERY(this);
	this->copySomeVectors();
}

// Address: 0x00042890
// Status: matching
// Places the camera: eases from the first to the second camera position
// (1 - (1 - t)^2) and looks at the soul, rolling by the AngleDiff value
// scaled the same way.
void CGraffitiSoulSpawnView::PlaceCamera() {
	float t = 1.0f - this->progress;
	float s = 1.0f - t * t;

	D3DVECTOR pos;
	pos.x = (this->cameraPos2_MAYBE.x - this->cameraPos1_MAYBE.x) * s + this->cameraPos1_MAYBE.x;
	pos.y = (this->cameraPos2_MAYBE.y - this->cameraPos1_MAYBE.y) * s + this->cameraPos1_MAYBE.y;
	pos.z = (this->cameraPos2_MAYBE.z - this->cameraPos1_MAYBE.z) * s + this->cameraPos1_MAYBE.z;

	int roll = (int)(AngleDiff(this->rollStart, this->rollEnd) * s) + this->rollStart;

	this->cameraPosition[0] = pos.x;
	this->cameraPosition[1] = pos.y;
	this->cameraPosition[2] = pos.z;
	this->cameraTarget[0] = this->position_MAYBE.x;
	this->cameraTarget[1] = this->position_MAYBE.y;
	this->cameraTarget[2] = this->position_MAYBE.z;
	this->cameraFov    = this->fieldOfView;
	this->cameraRoll    = roll;
}

// Slot 12 of the vtable: CopSpawnView's method, folded into it at 0x0001E1A0.
void CGraffitiSoulSpawnView::DrawListFreezeCam(unsigned phase) {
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

// Address: 0x00042970
// Status: matching
CGraffitiSoulCollectView::CGraffitiSoulCollectView(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, DWORD dwSoulID) :
	CDrawBase(lpParent, ActID, Flags) {
	this->m_Viewport    = fullscreenViewport;
	this->m_lpvMiscFile = FileGet(eFILETYPE_MISC, 0, 5, 0);
	this->animFrame      = 0;
	this->soundPlayed      = 0;
	this->m_dwSoulID    = dwSoulID;
	g_lpActMan->setFreezeCamNextFrame(TRUE);
}

// Slot 10 of the vtable. Identical to CMysteryTapeCollectView::Exec0FreezeCam
// (CPlayer) and folded by the linker into that body at 0x000439F0, so
// it was a COMDAT, i.e. inline; it is verified by content there. Plays the
// collect sound once, then places the camera from the misc-file animation
// relative to the first player and deletes the view when the animation ends.
inline void CGraffitiSoulCollectView::Exec0FreezeCam() {
	TICK_EVERY(this);
	if (this->soundPlayed == FALSE) {
		playSound(eSFXFILE_P_CMN, 0x17, NULL);
		this->soundPlayed = TRUE;
	}
	this->copySomeVectors();

	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
	if (state == NULL) {
		return;
	}
	CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
	if (player == NULL) {
		return;
	}

	CameraBlock in;
	CameraBlock out;

	PushIdentityMatrix();
	SetTranslateTransformedCoord(&player->position.x);
	RotateX(player->someAngleYZ);
	RotateZ(player->someAngleXY);
	RotateY(player->someAngleXZ + 0x8000);

	void * file = this->m_lpvMiscFile;
	in.position.x  = 0.0f;
	in.position.y  = 0.0f;
	in.position.z  = 0.0f;
	in.direction.x = 0.0f;
	in.direction.y = 0.0f;
	in.direction.z = 1.0f;
	in.roll    = 0x3555;
	in.fov    = 0;
	if (file != NULL) {
		// the animation runs a frame's keys in a 60 Hz frame, the ticks between taking the camera part of the way
		SampleCameraAnimSmooth(&in, (CameraAnim *)file, this->animFrame, &out);
		if (AdvanceFrame((CameraAnim *)file, &this->animFrame, 1.0f * g_step, 1)) {
			this->SetDelete(this);
			this->SetDeleteChild(this->m_lpChild);
		}
	} else {
		out = in;
	}
	PopMatrix();

	this->cameraPosition[0] = out.position.x;
	this->cameraPosition[1] = out.position.y;
	this->cameraPosition[2] = out.position.z;
	this->cameraTarget[0] = out.direction.x;
	this->cameraTarget[1] = out.direction.y;
	this->cameraTarget[2] = out.direction.z;
	this->cameraFov    = out.fov;
	this->cameraRoll    = out.roll;
}

// Address: 0x00042CA0
// Status: matching
// CGraffitiSoulCollectView::`scalar_deleting_destructor'.

// Address: 0x001F90B0
D3DRECT fullscreenViewport = { 0, 0, 640, 480 };

// Address: 0x00042A30
// Status: matching
CGraffitiSoulCollectView::~CGraffitiSoulCollectView() {
	g_SaveData.SetSoulCollected(this->m_dwSoulID);
	g_lpActMan->setFreezeCamNextFrame(FALSE);
}

// Slot 12 of the vtable: phase 0x13 places the camera and draws the children in
// a view of its own, phase 0x14 draws the children again with the viewport and
// projection only. Folded into the identical method at 0x0001E1A0.
void CGraffitiSoulCollectView::DrawListFreezeCam(unsigned phase) {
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

// Address: 0x00042AA0
// Status: matching
// Called from CPlayer::TakePickups when the player collects a soul.
void createGraffitiSoulCollectView(CActBase * lpParent, DWORD dwSoulID) {
	new CGraffitiSoulCollectView(lpParent, eACTID_NOTINDEXED, eACTFLAG_CAMERA, dwSoulID);
}

// Slot 11 of the vtable. Not in this object's code: the linker folded it
// into the identical CopSpawnView method at 0x0001E3C0
// (CopSpawnView::Exec1FreezeCam), so it was a COMDAT, i.e. inline; it is verified by content
// there. Phase 0 advances the move and clamps it at 1; when its frame count
// runs out it switches to phase 1 for 30 frames, after which the view
// deletes itself and its children. The camera is placed every frame.
inline void CGraffitiSoulSpawnView::Exec1FreezeCam() {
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
