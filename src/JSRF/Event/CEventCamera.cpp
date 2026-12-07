/* JSRF Decompilation: JSRF/Event/CEventCamera.cpp
Object 0x000239D0-0x0002423F: CEventCamera (vtable 0x001C4C88, id 0x1DDC), the
camera and screen fade of an event: the setters CEventPlayer calls on it, the
update (slot 4) and draw (slot 6) of the event states, and the constructor.

The constructor is defined first: VC7 emits the first function that stores
the vtable after the rest of the object (with the scalar deleting destructor
0x00024220), the destructor stays first. Slot 5 (Exec1Event) calls slot 4.
*/

#include "CEventCamera.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "../Core/TickRate.hpp"
#include <math.h>

// Whether the step between two frames' points is a cut and not a move: several times the steps before and after it
// (a move from rest, to rest or at speed has a step like it on one side)
BOOL CameraJumps(D3DVECTOR * from, D3DVECTOR * to, D3DVECTOR * before, D3DVECTOR * after) {
	float step = vDist(from, to);
	float around = vDist(before, from);
	float next = vDist(to, after);
	if (next > around) {
		around = next;
	}
	return step > around * 3.0f;
}

// SampleCameraAnim for the ticks between the 60 Hz frames. An animation has a key a frame and a cut is two keys apart
// like any others, so between two frames the camera goes part of the way to the next key unless that step is a cut
// (of the eye or of the target), which is held back to its frame: a camera half way through a cut is never shown.
// On a whole frame it is SampleCameraAnim.
void SampleCameraAnimSmooth(const CameraBlock * in, CameraAnim * anim, float frame, CameraBlock * out) {
	float whole = (float)floor(frame);
	if (frame == whole || frame < 0.0f) {
		SampleCameraAnim(in, anim, frame, out);
		return;
	}
	CameraBlock from, to, before, after;
	SampleCameraAnim(in, anim, whole, &from);
	SampleCameraAnim(in, anim, whole + 1.0f, &to);
	SampleCameraAnim(in, anim, whole >= 1.0f ? whole - 1.0f : whole, &before);
	SampleCameraAnim(in, anim, whole + 2.0f, &after);
	if (CameraJumps(&from.position, &to.position, &before.position, &after.position)
		|| CameraJumps(&from.direction, &to.direction, &before.direction, &after.direction)) {
		*out = from;
		return;
	}
	SampleCameraAnim(in, anim, frame, out);
}

// Address: 0x00024150
// Status: matching
CEventCamera::CEventCamera(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, DWORD unused) :
	CDrawBase(lpParent, ActID, ActFlag) {
	memset(&this->reserved_MAYBE, 0, sizeof(CEventCamera) - sizeof(CDrawBase));
	this->fov = 0x3555;
	new CSunFlareSpawner(this, eACTID_NOTINDEXED, (eACTFLAG)0, 0x64);
	PauseAllSounds(1);
	memset(&this->from, 0, sizeof(D3DVECTOR));
	memset(&this->to, 0, sizeof(D3DVECTOR));
	this->to.y = 1.0f;
}

// Address: 0x000239D0
// Status: matching
CEventCamera::~CEventCamera() {
	PauseAllSounds(0);
}

// Address: 0x00023A30
// Status: matching
void CEventCamera::SetFrom(D3DVECTOR * point) {
	this->from.x = point->x;
	this->from.y = point->y;
	this->from.z = point->z;
}

// Address: 0x00023A60
// Status: matching
void CEventCamera::SetTo(D3DVECTOR * point) {
	this->to.x = point->x;
	this->to.y = point->y;
	this->to.z = point->z;
}

// Address: 0x00023A90
// Status: matching
void CEventCamera::SetAngle(int newAngle) {
	this->angle = newAngle;
}

// Address: 0x00023AA0
// Status: matching
void CEventCamera::SetFov(int newFov) {
	this->fov = newFov;
}

// Address: 0x00023AB0
// Status: matching
void CEventCamera::SetUseFrom(int newUseFrom) {
	this->useFrom = newUseFrom;
}

// Address: 0x00023AC0
// Status: matching
void CEventCamera::SetDrawChildren(int newDrawChildren) {
	this->drawChildren = newDrawChildren;
}

// Address: 0x00023AD0
// Status: matching
// Sets the colour at once (A8R8G8B8).
void CEventCamera::SetColour(UINT newColour) {
	this->done = 1;
	this->colour[0] = (newColour >> 24) * (1.0f / 255.0f);
	this->colour[1] = ((newColour >> 16) & 0xFF) * (1.0f / 255.0f);
	this->colour[2] = ((newColour >> 8) & 0xFF) * (1.0f / 255.0f);
	this->colour[3] = (newColour & 0xFF) * (1.0f / 255.0f);
	this->packed = newColour;
}

// Address: 0x00023B90
// Status: matching
// Sets the colour to fade to (A8R8G8B8) and the step per frame.
void CEventCamera::StartColourFade(UINT targetColour, float step) {
	this->done = 0;
	this->target[0] = (targetColour >> 24) * (1.0f / 255.0f);
	this->target[1] = ((targetColour >> 16) & 0xFF) * (1.0f / 255.0f);
	this->target[2] = ((targetColour >> 8) & 0xFF) * (1.0f / 255.0f);
	this->target[3] = (targetColour & 0xFF) * (1.0f / 255.0f);
	this->speed = step;
}

// Clamps the four channels to 0..1 and packs them as A8R8G8B8: the same code as PlayerCamera::packVec4,
// into which the linker folds it.
DWORD CEventCamera::packVec4(D3DVECTOR4 * v) {
	float * c = (float *)v;
	for (UINT i = 0; i < 4; i++) {
		c[i] = fmin(c[i], 1.0f);
		c[i] = fmax(c[i], 0.0f);
	}
	DWORD packed = (int)(v->x * 255.0f);
	packed = (packed << 8) | (int)(v->y * 255.0f);
	packed = (packed << 8) | (int)(v->z * 255.0f);
	packed = (packed << 8) | (int)(v->w * 255.0f);
	return packed;
}

// Address: 0x00023C50
// Status: matching
// Every tick: the event places the camera every tick, and the fade moves by the tick's share of its step (this runs
// twice a tick, from Exec1Event too, as it ran twice a frame).
void CEventCamera::Exec0Event() {
	TICK_EVERY(this);
	this->copySomeVectors();
	this->cameraPosition[0] = this->from.x;
	this->cameraPosition[1] = this->from.y;
	this->cameraPosition[2] = this->from.z;
	this->cameraTarget[0] = this->to.x;
	this->cameraTarget[1] = this->to.y;
	this->cameraTarget[2] = this->to.z;
	this->cameraFov = this->fov;
	this->cameraRoll = this->angle;
	if (this->done == 0) {
		int reached = 0;
		for (int i = 0; i < 4; i++) {
			if (this->colour[i] == this->target[i]) {
				reached++;
			}
			if (this->colour[i] < this->target[i]) {
				this->colour[i] += this->speed * g_step;
				if (this->colour[i] >= this->target[i]) {
					this->colour[i] = this->target[i];
					reached++;
				}
			}
			if (this->colour[i] > this->target[i]) {
				this->colour[i] -= this->speed * g_step;
				if (this->colour[i] <= this->target[i]) {
					this->colour[i] = this->target[i];
					reached++;
				}
			}
		}
		if (reached == 4) {
			this->done = 1;
		}
		this->packed = this->packVec4((D3DVECTOR4 *)this->colour);
	}
}

// Address: 0x00023F10
// Status: matching
void CEventCamera::Exec1Event() {
	this->Exec0Event();
}

// Address: 0x00023F20
// Status: matching
void CEventCamera::DrawListEvent(unsigned phase) {
	D3DVECTOR farAway = { 100000.0f, 100000.0f, 100000.0f };
	switch (phase) {
	case 0x14:
		if (this->packed & 0xFF000000) {
			BOOL blend = g_alphaBlendEnabled;
			if (g_alphaBlendEnabled != TRUE) {
				g_alphaBlendEnabled = TRUE;
				g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
			}
			g_fadeQuad[0].colour = this->packed;
			g_fadeQuad[1].colour = this->packed;
			if (g_texIndexPerStage[0] != -1) {
				g_texIndexPerStage[0] = -1;
				g_pMGameGLInterface->setTextureByIndex(0, -1);
			}
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}
			g_quadBatch->SetScale(1.51f, 0);
			g_quadBatch->DrawQuad(g_fadeQuad, 1);
			g_quadBatch->SetScale(5.0f, 0);
			if (g_alphaBlendEnabled != blend) {
				g_alphaBlendEnabled = blend;
				g_pMGameGLInterface->setAlphaBlendEnabled(blend);
			}
		}
		break;
	case 0x13: {
		if (this->to.x == this->from.x && this->to.y == this->from.y && this->to.z == this->from.z) {
			this->to.x += 1.0f;
		}
		g_pMGameGLInterface->setViewport(&g_viewports[this->viewport]);
		g_pMGameGLInterface->SetProjection(this->fov, 1.5f, 5000.0f);
		LookAt(&this->from.x, &this->to.x, this->angle);
		if (this->useFrom) {
			g_stageRegions.UpdateVisibleRegions(&this->from);
		} else {
			g_stageRegions.UpdateVisibleRegions(&farAway);
		}
		g_lightStack.LoadLightSettings((D3DVECTOR *)&this->cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_textureSlots.SetKey100Index(g_lightStack.ptrIntoArray1->key100Index);
		g_textureSlots.SetKey101Index(g_lightStack.ptrIntoArray1->key101Index);
		break;
	}
	default:
		return;
	}
	if (this->drawChildren != 0) {
		g_lpActMan->DrawChildren();
	}
}

// Address: 0x00024220
// Status: matching
// CEventCamera::`scalar_deleting_destructor', generated with the vtable of
// the constructor.

// Address: 0x001EBF20
D3DRECT g_viewports[12] = {
	{ 0, 0, 640, 480 },
	{ 0, 0, 640, 480 },
	{ 0, 0, 640, 240 },
	{ 0, 240, 640, 480 },
	{ 0, 0, 640, 160 },
	{ 0, 160, 640, 320 },
	{ 0, 320, 640, 480 },
	{ 0, 0, 320, 240 },
	{ 320, 0, 640, 240 },
	{ 0, 240, 320, 480 },
	{ 320, 240, 640, 480 },
	{ 0, 0, 0, 0 }
};

// Address: 0x001EBFE0
ScreenVertex g_fadeQuad[2] = {
	{ 0.0f, 0.0f, 0xffffffff, 0.0f, 0.0f, 0.0f },
	{ 640.0f, 480.0f, 0xffffffff, 0.0f, 1.0f, 1.0f }
};
