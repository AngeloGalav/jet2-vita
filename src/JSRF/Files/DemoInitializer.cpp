/* JSRF Decompilation: JSRF/Files/DemoInitializer.cpp
Object 0x00079B50-0x0007BC0F: CUncoveredPauseMenu and
DemoInitializer with its camera child CDemoCamera. The next object is ActSequence (0x0007BC10).
*/

#include "../Menu/CUncoveredPauseMenu.hpp"
#include "../Event/CFadeManager.hpp"
#include "../Stage/CStageRegions.hpp"
#include "Files.hpp"
#include "FileTypeReaders.hpp" // EndingEntry
#include "../Core/KeyframeAnimation.hpp"
#include "../Mission/CMission.hpp"
#include "../Core/TickRate.hpp"

// Address: 0x0007AB40
// Status: matching
// Slot 13: opens (frame 0 to 30), fades the strings in, runs the input and
// the highlight pulse, cross-fades on a selection change, fades out and
// closes.
void CUncoveredPauseMenu::Exec0UncoveredPause() {
	switch (this->state) {
	case 0:
		this->selection = 1;
	case 1:
		this->frame += 1.0f;
		if (!(this->frame < 30.0f)) {
			this->frame = 29.0f;
			this->state = 2;
			this->alpha = 0;
		}
		break;
	case 2:
		this->alpha -= (UINT)((UINT)(0xFF - this->alpha) * -0.5f);
		if (this->alpha >= 0xFA) {
			this->state = 3;
		}
		break;
	case 3:
		if (!this->ShowReconnectMessage()) {
			if (this->mode == 0) {
				this->ReadInput();
			} else {
				this->ReadAllControllers();
			}
			this->angle += DegreesToAngle(90.0f) / 20;
			this->highlight[this->selection] = 0x3F - (int)((Cos(this->angle) + 1.0f) * -96.0f);
			this->highlight[this->selection] = ClampUnsigned(this->highlight[this->selection], 0, 0xFF);
		}
		break;
	case 4:
		this->fade += 0.1f;
		this->alpha = LerpColour(0xFF, 0, this->fade);
		this->alphaNext = LerpColour(0, 0xFF, this->fade);
		if (this->fade >= 1.0f) {
			this->state = 3;
			this->selection = this->selectionNext;
			this->selectionNext = 0;
			this->fade = 0.0f;
			this->alphaNext = 0;
			this->alpha = 0xFF;
		}
		break;
	case 5:
		this->alpha -= (UINT)(this->alpha * 0.5f);
		if (this->alpha < 10) {
			this->alpha = 0;
			this->state = 6;
		}
		break;
	case 6:
		this->frame -= 1.0f;
		if (this->frame <= 0.0f) {
			this->frame = 0.0f;
			this->state = 8;
		}
		break;
	case 7:
		if (IsMessageBoxAbsent()) {
			this->state = 3;
		}
		break;
	case 8:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x0007AE10
// Status: matching
DemoInitializer::DemoInitializer(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, DWORD unused) : CActBase(lpParent, ActID, ActFlag) {
	if (g_lpActMan->GetGlobal(eGLOBAL_ISENDING)) {
		this->file = (DemoFile *)FileGet(eFILETYPE_ENDING, 0, 1, 0);
		this->faded = TRUE;
	} else {
		this->file = (DemoFile *)FileGet(eFILETYPE_TITLE, 0, 1, 0);
		this->faded = FALSE;
		g_lpActMan->SetGlobal(eGLOBAL_CHARID_P1, this->file->charIds[0] - 1);
		g_lpActMan->SetGlobal(eGLOBAL_CHARID_P2, this->file->charIds[1] - 1);
		g_lpActMan->SetGlobal(eGLOBAL_CHARID_P3, this->file->charIds[2] - 1);
		g_lpActMan->SetGlobal(eGLOBAL_CHARID_P4, this->file->charIds[3] - 1);
	}
	g_lpActMan->SetGlobal(eGLOBAL_CHAPTER, this->file->bytes[1]);
	g_lpActMan->SetGlobal(eGLOBAL_MISSIONDIGITS34, this->file->missionCode & 0xFF);
	MissionCreate(g_lpActMan->GetGlobal(eGLOBAL_CHAPTER), g_lpActMan->GetGlobal(eGLOBAL_MISSIONDIGITS34), FALSE);
	this->index = 0;
	this->timer = 0;
	this->first = TRUE;
	this->loading = TRUE;
	this->waiting = TRUE;
}

// Address: 0x0007B830
// Status: matching
// DemoInitializer::`scalar_deleting_destructor', generated here with the
// vtable by the constructor.

// Address: 0x0007B850
// Status: matching
CDemoCamera::CDemoCamera(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, void * entries, DWORD entryCount) : CDrawBase(lpParent, ActID, ActFlag) {
	this->entries = entries;
	this->entry = 0;
	this->entryFrame = 0;
	this->keyTime = 0;
	this->ready = FALSE;
	this->entryCount = entryCount;
}

// Address: 0x0007B8B0
// Status: matching
// CDemoCamera::`scalar_deleting_destructor', generated here with the
// vtable by the constructor.

// Address: 0x0007B8D0
// Status: matching
// Waits for the mission to load and the music to start, then runs the
// entries of the demo file: each sets globals 0x14D-0x150, sets up the
// mission and creates a camera for the entry's frames; the first also
// creates the title overlay (CEndingPicturesParent in the ending, CTitleScreenHost
// otherwise unless global 9 is set). Fades out near the end of the last
// entry and deletes itself after it.
void DemoInitializer::Exec0Default() {
	UINT i;
	CActBase * act;
	if (this->waiting) {
		if (this->loading) {
			if (IsMissionSetUp()) {
				this->loading = FALSE;
				if (g_lpActMan->GetGlobal(eGLOBAL_ISENDING)) {
					setMusic(0x1B, 0);
				} else {
					setMusic(0, 0);
				}
			}
		} else if (GetMusicState() == 2) {
			this->waiting = FALSE;
		}
		return;
	}
	if (this->timer > 0) {
		if (--this->timer == 0) {
			act = g_lpActMan->GetAction(eACTID_MISSION);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			act = g_lpActMan->GetAction(eACTID_DEMOCAMERA);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
		} else if (this->index == this->file->count && this->timer <= 60 && !this->faded) {
			SetFadeEndColour(0xFF000000, 1/60.f);
			this->faded = TRUE;
		}
		return;
	}
	if (this->index < this->file->count) {
		g_lpActMan->SetGlobal((eGLOBAL)1, 1);
		for (i = 0; i < 4; i++) {
			g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SETBYMSSNMGR_BASE + i), ((EndingEntry *)&this->file->entries[this->index])->players[i]);
		}
		this->timer = this->file->entries[this->index].frames;
		if (this->first) {
			setupMssnFromBin(FALSE);
		} else {
			MissionCreate(g_lpActMan->GetGlobal(eGLOBAL_CHAPTER), g_lpActMan->GetGlobal(eGLOBAL_MISSIONDIGITS34), FALSE);
			setupMssnFromBin(TRUE);
		}
		new CDemoCamera(this, eACTID_DEMOCAMERA, (eACTFLAG)1, this->file->entries[this->index].cameraEntries, this->file->entries[this->index].cameraCount);
		if (this->first) {
			if (g_lpActMan->GetGlobal(eGLOBAL_ISENDING)) {
				new CEndingPicturesParent(this, eACTID_ENDINGPICTURESPARENT, (eACTFLAG)0x10003);
			} else if (g_lpActMan->GetGlobal((eGLOBAL)9) == 0) {
				new CTitleScreenHost(this, eACTID_TITLESCREENHOST, (eACTFLAG)0x10003);
			}
			this->first = FALSE;
		}
		this->index++;
		return;
	}
	act = g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
	if (act != NULL) {
		act->SetDelete(act);
		act->SetDeleteChild(act->m_lpChild);
	}
	this->SetDelete(this);
	this->SetDeleteChild(this->m_lpChild);
}

// Address: 0x0007AF70
// Status: matching
DemoInitializer::~DemoInitializer() {
}

// Address: 0x0007AF80
// Status: matching
CDemoCamera::~CDemoCamera() {
}

// Address: 0x0007AF90
// Status: matching
// The empty-looking test of flag 8 holds an inline `nop` (the original has
// test/je over a single nop). The __asm block is also why `this` lives in a
// stack slot reloaded at every use and the flags are cleared only after the
// camera copy. The buffers handed to SampleCameraAnim are 16 entries each (the
// frame is 0xC4 bytes), of which eight are filled and read.
// Slot 1: steps the camera along the path (entries points to the entries,
// entry is the current one) and sets ready when the camera is ready.
// The eye and target are the entry's own, taken through the current matrix,
// or come from the animation SampleCameraAnim reads. The flags of an entry attach
// the camera to players found through action 0xB (which holds a table of
// action ids at 0x1244, each of which holds at 0x8D4 the id of the action
// with the position at 0xCA4 and the angle at 0xCC0): bits 0-3 apply the
// transform of the player of the mode (below 4), bits 4-7 put the target at
// the average position of the players they select.
#define ENTRY (((DemoCamEntry *)this->entries)[this->entry])
#define PLAYER_ID(manager, slot) (((CPlayerSlots *)(manager))->stateIDs[slot])
#define PLAYER_POS(act) (&((CPlayer *)(act))->position.x)
void CDemoCamera::Exec0Default() {
	DemoCameraPose camera;
	float sum[3];
	UINT counted;
	UINT mask;
	BOOL average;
	BOOL averaged;
	BOOL followed;
	BOOL followedOk;

	// every tick: the players it follows move every tick, and its keys run at their speed; the entries are counted in
	// 60 Hz frames, so a cut to the next entry comes on a frame
	TICK_EVERY(this);
	this->ready = FALSE;
	this->copySomeVectors();
	camera = *(DemoCameraPose *)&ENTRY.eye;
	counted = 0;
	mask = 0;
	average = FALSE;
	averaged = FALSE;
	followed = FALSE;
	followedOk = FALSE;
	PushIdentityMatrix();

	if (ENTRY.mode < 4) {
		followed = TRUE;
		CActBase * manager = g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		if (manager) {
			CActBase * player = g_lpActMan->GetAction(PLAYER_ID(manager, ENTRY.mode));
			if (player) {
				CActBase * target = g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
				if (target) {
					if (ENTRY.flags & 1) SetTranslateTransformedCoord(PLAYER_POS(target));
					if (ENTRY.flags & 2) g_lpActMan->EnableSomeExtraDrawListCode();
					if (ENTRY.flags & 8) {
						__asm nop
					}
					if (ENTRY.flags & 4) RotateY(((CPlayer *)target)->angleY);
					followedOk = TRUE;
				}
			}
		}
	}

	if (ENTRY.keys) {
		if (ENTRY.flags & 0x100) {
			float length = (float)ENTRY.keys->count;
			if (length <= this->keyTime) this->keyTime -= length;
		} else {
			float last = (float)(ENTRY.keys->count - 1);
			if (last <= this->keyTime) this->keyTime = last;
		}
		CameraBlock in;
		in.position.x = ENTRY.eye.x;
		in.position.y = ENTRY.eye.y;
		in.position.z = ENTRY.eye.z;
		in.direction.x = ENTRY.target.x - ENTRY.eye.x;
		in.direction.y = ENTRY.target.y - ENTRY.eye.y;
		in.direction.z = ENTRY.target.z - ENTRY.eye.z;
		in.roll = ENTRY.angle_MAYBE;
		in.fov = ENTRY.projection_MAYBE;
		CameraBlock out;
		SampleCameraAnim(&in, (CameraAnim *)ENTRY.keys, this->keyTime, &out);
		camera.eye.x    = out.position.x;
		camera.eye.y    = out.position.y;
		camera.eye.z    = out.position.z;
		camera.target.x = out.direction.x;
		camera.target.y = out.direction.y;
		camera.target.z = out.direction.z;
		camera.projection = out.fov;
		camera.angle = out.roll;
		this->keyTime += 0.5f * g_step;
	} else {
		TransformVertex(&camera.eye.x, &ENTRY.eye.x);
		TransformVertex(&camera.target.x, &ENTRY.target.x);
	}

	if (ENTRY.flags & 0xF0) {
		average = TRUE;
		mask = 0;
		sum[0] = 0;
		sum[1] = 0;
		sum[2] = 0;
		counted = 0;
		CActBase * manager = g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		if (manager) {
			if (ENTRY.flags & 0x10) {
				CActBase * player = g_lpActMan->GetAction(PLAYER_ID(manager, 0));
				if (player) {
					CActBase * target = g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
					if (target) {
						sum[0] = PLAYER_POS(target)[0];
						sum[1] = PLAYER_POS(target)[1];
						sum[2] = PLAYER_POS(target)[2];
						counted = 1;
						mask = 0x10;
					}
				}
			}
			if (ENTRY.flags & 0x20) {
				CActBase * player = g_lpActMan->GetAction(PLAYER_ID(manager, 1));
				if (player) {
					CActBase * target = g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
					if (target) {
						counted++;
						mask |= 0x20;
						sum[0] += PLAYER_POS(target)[0];
						sum[1] += PLAYER_POS(target)[1];
						sum[2] += PLAYER_POS(target)[2];
					}
				}
			}
			if (ENTRY.flags & 0x40) {
				CActBase * player = g_lpActMan->GetAction(PLAYER_ID(manager, 2));
				if (player) {
					CActBase * target = g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
					if (target) {
						counted++;
						mask |= 0x40;
						sum[0] += PLAYER_POS(target)[0];
						sum[1] += PLAYER_POS(target)[1];
						sum[2] += PLAYER_POS(target)[2];
					}
				}
			}
			if (ENTRY.flags & 0x80) {
				CActBase * player = g_lpActMan->GetAction(PLAYER_ID(manager, 3));
				if (player) {
					CActBase * target = g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
					if (target) {
						counted++;
						mask |= 0x80;
						sum[0] += PLAYER_POS(target)[0];
						sum[1] += PLAYER_POS(target)[1];
						sum[2] += PLAYER_POS(target)[2];
					}
				}
			}
			if (mask == (ENTRY.flags & 0xF0)) averaged = TRUE;
			if (counted > 0) {
				float scale = 1.0f / (float)counted;
				camera.target.x = sum[0] * scale;
				camera.target.y = sum[1] * scale;
				camera.target.z = sum[2] * scale;
				camera.target.y += 12.0f;
			}
		}
	}
	PopMatrix();

	this->ready = TRUE;
	if (average && !averaged) this->ready = FALSE;
	if (followed && !followedOk) this->ready = FALSE;
	*(DemoCameraPose *)&this->eye = camera;

	if (g_frame) {
		this->entryFrame++;
	}
	while (g_frame && this->entryFrame > ENTRY.frames) {
		if (this->entry < this->entryCount - 1) {
			this->entry++;
			this->keyTime = 0;
		} else {
			this->entry = this->entryCount - 1;
			break;
		}
	}

	this->cameraPosition[0] = this->eye.x;
	this->cameraPosition[1] = this->eye.y;
	this->cameraPosition[2] = this->eye.z;
	this->cameraTarget[0] = this->target.x;
	this->cameraTarget[1] = this->target.y;
	this->cameraTarget[2] = this->target.z;
	this->cameraFov = this->projection;
	this->cameraRoll = this->angle;
}
#undef ENTRY
#undef PLAYER_ID
#undef PLAYER_POS

// Address: 0x0007B750
// Status: matching
// Slot 3: draws the scene from the camera in pass 0x13 once it is ready.
void CDemoCamera::DrawListDefault(unsigned phase) {
	D3DRECT viewport = { 0, 0, 640, 480 };
	this->getParentAction();
	if (phase == 0x13 && this->ready) {
		if (g_texIndex != -1) {
			g_texIndex = -1;
			g_pMGameGLInterface->setRenderTargetFromArray(-1);
		}
		g_pMGameGLInterface->setViewport(&viewport);
		g_pMGameGLInterface->SetProjection(this->projection, 1.0f, 5000.0f);
		LookAt(&this->eye.x, &this->target.x, this->angle);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)this->cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)this->cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
	}
}

