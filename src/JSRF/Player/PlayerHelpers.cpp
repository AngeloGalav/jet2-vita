// CompileFlags: /Ogityb2 /GF /GX /Gy
// Layout: stand-in (/Ob2 for this unit alone; a game project is built with one set of flags)
/* JSRF Decompilation: JSRF/Player/PlayerHelpers.cpp
The object 0x0007E830-0x000850BC: the methods of CPlayer,
geometry helpers used by the player code, and two small classes made by
other objects (SprayTagTimer and CPlayerHolder).

The object has 79 functions.

Order. The file is written from the top down: CPlayer's constructor and
destructor, the two Exec functions, the draw function, the path and contact
functions, then the small members they use, then the two small classes. The
destructor calls nothing and comes out first; everything else in front of
the small members waits for them and follows the first pass in the order it
is written in, headed by the scalar deleting destructor, which waits for the
destructor from its place behind the constructor. The constructor and
PlaceOnPath stand ahead of functions that are themselves waiting and come
out last. Nine of the small members are inline: the functions in front
expand them, and the object still holds each one for its callers elsewhere.
*/

#include <string.h>
#include "PlayerHelpers.hpp"
#include "../Files/WidePeople.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Files/Files.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "PlayerTick.hpp"

extern "C" int HostFreeLook(void);   // host/window.cpp
BOOL NetGhostIs(const CPlayer * player);   // NetGhost.cpp: another player of a network game, shown by this one
void NetGhostPose(CPlayer * player);
void NetGhostMeet(CPlayer * player);
void NetGhostNameplate(CPlayer * player);
void NetGhostPlainModels(CPlayer * player);

#define ABS(x) ((x) < 0 ? -(x) : (x))

// Scales a vector in place. The scale expression is repeated per component;
// VC7 computes it once and consumes it in the last multiply, which a float
// local does not reproduce (PathPointIndex).
// Graphics settings (GST_ values are eGRAPHICSSETTINGTYPE),
// and the interpolation in place of v from the range of the first pair of a
// group to the range of the second. GS_LERP is three statements, each stored
// into v (DrawPlayer keeps the steps of the depth in the vector's z, and
// pushes the argument of the second GS(n) before it spills GS(x)); one
// expression keeps the steps in stack temporaries and spills GS(x) first.
#define GS(x) g_graphicsSettings.getGraphicsSetting((eGRAPHICSSETTINGTYPE)(x))
#define GS_LERP(v, n, x, nv, xv) { v -= GS(n); v /= GS(x) - GS(n); v = v * (GS(xv) - GS(nv)) + GS(nv); }
enum {
	GST_GIZA_CAMZ_ND     = 58,
	GST_GIZA_CAMZ_XD     = 59,
	GST_GIZA_CAMZ_NR     = 60,
	GST_GIZA_CAMZ_XR     = 61,
	GST_GIZA_CAMTRT_ND   = 63,
	GST_GIZA_CAMTRT_XD   = 64,
	GST_GIZA_CAMTRT_NR   = 65,
	GST_GIZA_CAMTRT_XR   = 66,
	GST_GIZA_CAMANG_XA   = 68,
	GST_GIZA_CAMANG_NR   = 69,
	GST_GIZA_CAMANG_XR   = 70,
	GST_GIZA_MESH        = 71
};

#define VSCALE(v, s) { (v).x = (v).x * (s); (v).y = (v).y * (s); (v).z = (v).z * (s); }

typedef char CPlayerSizeCheck[sizeof(CPlayer) == 0x1178 ? 1 : -1];

// Address: 0x00084200
// Status: matching
// The stamina is set from staminaMax after the other resets (the original's
// mov edx, [eax]; mov eax, edx); the effect points of file 6 + 0x1328 are
// 16-byte entries (indexed as D3DVECTOR4), and the effect parameters at
// 0x1C/0x20 are floats (stored as immediates although ebx holds 0).
// Built by the player state (CPlayerInput::CPlayerInput) from its
// mission manager slot.
CPlayer::CPlayer(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, PlayerSetup * slot)
	: CPlayerBase(lpParent, ActID, Flags) {
	this->m_dwDrawChildMask = 4;
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x805040);
	this->controllerIndex = slot->controllerIndex;
	this->team = slot->team;
	this->charID = slot->charId_MAYBE;
	this->cameraActID = slot->cameraActID;
	this->params = &g_playerParams;

	PlayerStats * stats = (PlayerStats *)FileGet(eFILETYPE_CURRENT_PLAYER, slot->charId_MAYBE, 6, 0);
	this->somePlayerFile1 = (D3DVECTOR *)((BYTE *)stats + 0x1E0);
	this->colliderSphereTemplate = WideBuildPlayerSphere(stats);
	this->statsBack_MAYBE = stats;
	this->stats = stats;
	this->animationParts = (AnimationPartRecord *)((BYTE *)stats + 0xB58);
	this->attachPoints = (AttachPoint *)((BYTE *)stats + 0x1328);
	this->parts = (PlayerPart *)((BYTE *)stats + 0x1648);
	BYTE * file7 = (BYTE *)FileGet(eFILETYPE_CURRENT_PLAYER, slot->charId_MAYBE, 7, 0);
	this->popupTable = file7 + 0x40;
	this->somePlayerFile2 = (int *)file7;
	this->backTagCorners = (D3DVECTOR *)(file7 + 0x240);
	this->comboPathRows_MAYBE = (ComboPathRow *)(file7 + 0x300);
	this->frameFlagLists = WideBuildFrameFlags(file7);
	this->attachCurrentPlayerFiles_MAYBE(slot->charId_MAYBE);

	this->frameCounter = 0;
	this->randomSeed = 1;
	this->rank = 1;
	this->lap = 0;
	this->finished = 0;
	this->m_dwSomeOnscreenTimerTimestamp_MAYBE = 0;
	this->cameraRegionActive = 0;
	this->cameraRegionMode = 0;
	this->cameraRegionPosition.x = 0.0f;
	this->cameraRegionPosition.y = 0.0f;
	this->cameraRegionPosition.z = 0.0f;
	memset(this->cameraRegionSettings, 0, sizeof(this->cameraRegionSettings));
	this->teleported = 0;
	this->rightStickHeld_MAYBE = 0;
	this->standingIdle_MAYBE = 0;
	this->cansMax = this->stats->maxCans;
	this->staminaMax = this->stats->maxStamina;
	this->dead = FALSE;
	this->cans = 0;
	this->heldItem = ITEM_NONE;
	this->stamina = this->staminaMax;
	if (this->controllerIndex == 0 && this->cameraActID != eACTID_NOTINDEXED) {
		this->cans = g_lpActMan->GetGlobal(eGLOBAL_SAVEDCANCOUNT);
		if (this->cans > this->cansMax) {
			this->cans = this->cansMax;
		}
		if ((int)g_lpActMan->GetGlobal((eGLOBAL)(this->charID + eGLOBAL_SOMESTAMINA_BASE)) != -1) {
			this->stamina = g_lpActMan->GetGlobal((eGLOBAL)(this->charID + eGLOBAL_SOMESTAMINA_BASE));
		}
		if (this->stamina == 0) {
			this->stamina = 1;
		}
	}
	this->score = 0;
	this->maxSkateSpeed = this->stats->move[0].maxSkateSpeed;
	this->CreateObjectSets();

	new CPlayerEffects(this, eACTID_NOTINDEXED, eACTFLAG_NONE);
	if (getMissionFlags5Inverted() & 2) {
		new CWindEffect(this, eACTID_NOTINDEXED, eACTFLAG_NONE);
	}
	if (getMissionFlags5Inverted() & 0x20) {
		new CSkateRibbon(this, eACTID_NOTINDEXED, eACTFLAG_NONE);
	}
	if (getMissionFlags5Inverted() & 8) {
		new CSkateRibbonAlt_MAYBE(this, eACTID_NOTINDEXED, eACTFLAG_NONE);
	}

	this->portalMember = g_PortalManager.AddMember();
	this->teleporterMember = g_TeleporterManager.AddMember();
	this->planeRegionMember = g_PlaneRegionManager.AddMember();
	this->planeRegionMember->controllerIndex = this->controllerIndex;
	this->boxRegionMember = g_BoxRegionManager.AddMember();
	this->boxRegionMember->regionData_MAYBE = 0;
	this->boxRegionMember->regionState_MAYBE = 0;
	this->talkTrigger.index = 0;
	this->routeSectionMember = (void *)g_routeSectionManager.AddMember(this->controllerIndex, this->team);
	this->exitNameRegionMember = g_ExitNameRegionManager.AddMember();
	this->racePathMember = g_RacePathManager.addMember(1);
	this->racePlaneCrossed = 0;
	this->wrongWayShown = 0;
	this->wrongWayFrames = 0;
	this->cameraRegionMember = g_CameraRegionManager.AddMember();
	this->deathWarpMember = g_DeathWarpManager.AddMember();
	this->challengeRegionMember = g_ChallengeRegionManager.AddMember(this->controllerIndex);
	this->commonSfxFileID = (UINT)(size_t)FileGet(eFILETYPE_CURRENT_PLAYER, slot->charId_MAYBE, 9, 0);
	this->playerSfxFileID = (UINT)(size_t)FileGet(eFILETYPE_CURRENT_PLAYER, slot->charId_MAYBE, 10, 0);
	this->ownLockOnPoint = g_pointRegistry.AddMember(0, FALSE, this->m_ActID, this->team);
	new PointDrawAction(this, eACTID_NOTINDEXED, eACTFLAG_NONE, this->ownLockOnPoint);

	this->sphereQuery.collider = this->colliderSphere1 = g_collisionManager.createColliderSphere(this->colliderSphereTemplate);
	this->colliderCylinderTemplate = &g_PlayerColliderCylinderTemplate;
	ColliderCylinder * cylinder = g_collisionManager.createColliderCylinder(&g_PlayerColliderCylinderTemplate);
	this->contactController = -1;
	this->contactTeam = -1;
	this->colliderCylinder1 = cylinder;
	this->cylinderQuery.collider = cylinder;
	this->cylinderQuery.mask1 = 0x800;
	this->cylinderQuery.mask2 = 0x402;
	memset(&this->tagQuery, 0, sizeof(this->tagQuery));
	memset(&this->talkTrigger, 0, sizeof(this->talkTrigger));
	this->tagOverlayShown = 0;
	this->markOverlayShown = 0;
	this->moveLoopKind = 0;
	this->moveLoopSound = -1;
	this->boostLoopSound = -1;
	this->tiredLoopSound = -1;
	this->loopSound = -1;
	this->animationLoopSound = -1;
	this->ResetAtStart(slot->member, slot->willPlayVictoryDance);
	if (this->cameraActID >= 0) {
		new PlayerCamera(this, this->cameraActID, eACTFLAG_CAMERA, slot);
	}

	// The tag on the player's back: one part whose shape is the two
	// corners from the character file, each repeated three times
	this->region = (UINT)-1;
	this->hasBackTag = slot->hasBackTag;
	if (this->hasBackTag != 0) {
		this->backTag = (TagData *)operator new(sizeof(TagData) + sizeof(TagMarkSource));
		this->backTag->marks.offset.p = (BYTE *)this->backTag + sizeof(TagData);
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[0].x = this->backTagCorners[0].x;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[0].y = this->backTagCorners[0].y;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[0].z = this->backTagCorners[0].z;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[1].x = this->backTagCorners[0].x;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[1].y = this->backTagCorners[0].y;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[1].z = this->backTagCorners[0].z;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[2].x = this->backTagCorners[0].x;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[2].y = this->backTagCorners[0].y;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[2].z = this->backTagCorners[0].z;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[3].x = this->backTagCorners[1].x;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[3].y = this->backTagCorners[1].y;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[3].z = this->backTagCorners[1].z;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[4].x = this->backTagCorners[1].x;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[4].y = this->backTagCorners[1].y;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[4].z = this->backTagCorners[1].z;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[5].x = this->backTagCorners[1].x;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[5].y = this->backTagCorners[1].y;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.points[5].z = this->backTagCorners[1].z;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[0].x = -1.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[0].y = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[0].z = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[1].x = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[1].y = -1.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[1].z = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[2].x = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[2].y = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[2].z = -1.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[3].x = 1.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[3].y = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[3].z = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[4].x = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[4].y = 1.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[4].z = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[5].x = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[5].y = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->volume.normals[5].z = 1.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->position.x = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->position.y = 14.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->position.z = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->cameraPosition.x = 0.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->cameraPosition.y = 14.0f;
		((TagMarkSource *)this->backTag->marks.offset.p)->cameraPosition.z = 0.0f;
		this->backTag->volume = ((TagMarkSource *)this->backTag->marks.offset.p)->volume;
		this->backTag->position.x = 0.0f;
		this->backTag->position.y = 14.0f;
		this->backTag->position.z = 0.0f;
		this->backTag->marks.count = 1;
		this->backTag->type = eTAGTYPE_SS;
		this->backTag->idInMssnDat = (UINT)-1;
		this->backTag->pointsAndNormal.p = NULL;
		this->backTag->secondVolume.p = NULL;
		this->backTag->matrix.p = NULL;
		if (this->stats->gStamina > 0.0f) {
			this->backTagId = g_lpTagManager.registerTag_MAYBE(this->backTag, (UINT)-1, (UINT)-1, TRUE, this->stats->gStamina, 0, this->m_ActID, this->team);
			this->gStamina = this->stats->gStamina;
		} else {
			this->backTagId = g_lpTagManager.registerTag_MAYBE(this->backTag, (UINT)-1, (UINT)-1, TRUE, 5.0f, 0, this->m_ActID, this->team);
			this->gStamina = 5.0f;
		}
	} else {
		this->backTagId = (UINT)-1;
		this->backTag = NULL;
		this->gStamina = 0.0f;
	}
	this->gStaminaMax_MAYBE = 1;

	// Three effects: at a point of the character file, and at the middle of
	// two pairs of points of it (scaled by half their distance)
	PlayerRibbonParam param;
	AttachPoint * points = this->attachPoints;
	memset(&param, 0, sizeof(param));
	param.position = points[19].position;
	param.width = 1.0f;
	param.maxPoints = 30;
	param.colour = -1;
	param.texFile = FileGet(eFILETYPE_MISC, 0, 0, 2);
	param.alphaStart = 0.0f;
	param.acrossFirst_MAYBE = 0.0f;
	param.alphaEnd = 0.98f;
	param.acrossSecond_MAYBE = 0.98f;
	this->ballRibbon = (eACTID)g_lpActMan->GetFreeActionID(eACTID_BALLRIBBON_MIN, eACTID_BALLRIBBON_MAX);
	MakeRibbon(this, this->ballRibbon, (TrailParam *)&param);

	memset(&param, 0, sizeof(param));
	points = this->attachPoints;
	param.position.x = (points[15].position.x + points[16].position.x) * 0.5f;
	param.position.y = (points[15].position.y + points[16].position.y) * 0.5f;
	param.position.z = (points[15].position.z + points[16].position.z) * 0.5f;
	param.width = vDist(&points[15].position, &points[16].position) * 0.5f;
	param.maxPoints = 30;
	param.colour = -1;
	param.texFile = FileGet(eFILETYPE_CURRENT_PLAYER, this->charID, 5, 0);
	param.alphaStart = 0.0f;
	param.acrossFirst_MAYBE = 0.0f;
	param.alphaEnd = 0.98f;
	param.acrossSecond_MAYBE = 0.98f;
	this->ribbonA = (eACTID)g_lpActMan->GetFreeActionID(eACTID_BALLRIBBON_MIN, eACTID_BALLRIBBON_MAX);
	MakeRibbon(this, this->ribbonA, (TrailParam *)&param);

	memset(&param, 0, sizeof(param));
	points = this->attachPoints;
	param.position.x = (points[17].position.x + points[18].position.x) * 0.5f;
	param.position.y = (points[17].position.y + points[18].position.y) * 0.5f;
	param.position.z = (points[17].position.z + points[18].position.z) * 0.5f;
	param.width = vDist(&points[17].position, &points[18].position) * 0.5f;
	param.maxPoints = 30;
	param.colour = -1;
	param.texFile = FileGet(eFILETYPE_CURRENT_PLAYER, this->charID, 5, 0);
	param.alphaStart = 0.0f;
	param.acrossFirst_MAYBE = 0.0f;
	param.alphaEnd = 0.98f;
	param.acrossSecond_MAYBE = 0.98f;
	this->ribbonB = (eACTID)g_lpActMan->GetFreeActionID(eACTID_BALLRIBBON_MIN, eACTID_BALLRIBBON_MAX);
	MakeRibbon(this, this->ribbonB, (TrailParam *)&param);

	CRibbonTrail * effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ballRibbon);
	if (effect != NULL) {
		effect->SetEnabled(FALSE);
	}
	this->ballRibbonOn = 0;
	effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonA);
	if (effect != NULL) {
		effect->SetEnabled(FALSE);
	}
	effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonB);
	if (effect != NULL) {
		effect->SetEnabled(FALSE);
	}
	this->ribbonsOn = 0;
	TickRateConvert(*(const void * const *)this);
}

// Address: 0x00080320
// Status: matching
// CPlayer::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x0007E830
// Status: matching
CPlayer::~CPlayer() {
	this->StopLoopSounds();
	this->FreePoses();
	g_PortalManager.UnlinkMember(this->portalMember);
	g_TeleporterManager.UnlinkMember(this->teleporterMember);
	g_PlaneRegionManager.RemoveMember(this->planeRegionMember);
	g_BoxRegionManager.RemoveMember(this->boxRegionMember);
	g_ExitNameRegionManager.RemoveMember(this->exitNameRegionMember);
	g_RacePathManager.RemoveMember(this->racePathMember);
	g_CameraRegionManager.RemoveCameraMember(this->cameraRegionMember);
	g_DeathWarpManager.UnlinkMember(this->deathWarpMember);
	g_ChallengeRegionManager.RemoveMember(this->challengeRegionMember);
	g_routeSectionManager.RemoveMember(this->routeSectionMember);
	g_pointRegistry.RemovePoint(this->ownLockOnPoint);
	this->ReleaseObjectSets();
	if (this->colliderSphere1 != NULL) {
		g_collisionManager.freeCollider(this->colliderSphere1);
	}
	if (this->colliderCylinder1 != NULL) {
		g_collisionManager.freeCollider(this->colliderCylinder1);
	}
	for (int i = 0; i < 10; i++) {
		delete this->partObjects[i];
	}
	if (this->backTag != NULL) {
		delete this->backTag;
	}
	g_lpTagManager.RemoveTag(this->backTagId);
	if (this->controllerIndex == 0 && this->cameraActID != eACTID_NOTINDEXED) {
		g_lpActMan->SetGlobal(eGLOBAL_SAVEDCANCOUNT, this->cans);
		g_lpActMan->SetGlobal((eGLOBAL)(this->charID + 0x151), this->stamina);
	}
}

// Slots 12 and 15: not in this object's code; folded into the identical body
// at 0x000B3DE0 (a virtual call of slot 3)
inline void CPlayer::DrawListFreezeCam(unsigned phase) {
	this->DrawListDefault(phase);
}

inline void CPlayer::DrawListUncoveredPause(unsigned phase) {
	this->DrawListDefault(phase);
}

extern "C" int HostMouseSteer(int pad);   // host/input.cpp
extern UINT someControllerMapping[8];
extern UINT g_activeController_MAYBE;

// Port: mouse look set to Locked. The mouse's turn of this tick is the skater's heading's too, on the ground and in
// the air, while the player has the pad (not in an event, on a rail or a wall, hit, or skating by itself): the camera
// turns as much about the player (FreeLookTurn, src/JSRF/Event/PlayerCameraModes.cpp) and so stays behind, and the
// stick, which is read from the view, keeps pointing where it did of the skater. The whole turn, however fast (a
// flick is thousands of degrees a second: a fastest turn left the skater behind the view), and the body that is drawn
// turns with the heading at once (someAngleXZ follows it no faster than 600 degrees a second, which showed the view
// going round a skater that came after).
static void MouseSteer(CPlayer * player) {
	if (player->movementState > 2) return;   // standing and skating (0, 1), in the air (2)
	if (player->ramTimer > 0 || player->tiredTimer > 0) return;
	CPlayerInput * input = (CPlayerInput *)player->getParentAction();
	if (input == NULL || (input->state != 0 && input->state != 2) || input->cutsceneActive_MAYBE != 0) return;
	if (input->controller < 0 || input->controller >= 8) return;
	UINT pad = someControllerMapping[input->controller];
	if (pad == 4) pad = g_activeController_MAYBE;
	if (pad >= 4) return;
	int yaw = HostMouseSteer((int)pad);
	if (yaw == 0) return;
	player->angleY = (player->angleY + yaw) & 0xFFFF;
	player->someAngleXZ = (player->someAngleXZ + yaw) & 0xFFFF;
}

// Address: 0x00080340
// Status: matching
// Counts down the boost, follows portals (moving every stored position by the
// portal's offset), updates the region members, the histories stickMagnitudeHistory and
// stickAngleHistory, and the timers, and runs the exec function of the movement state.
// The getParentAction tests are the bodies of StickMagnitude, StickAngle and
// getInputMask_MAYBE, expanded here.
void CPlayer::Exec0Default() {
	CPlayerInput * state;
	PlayerCamera * cam;
	int i;
	UINT n;
	if (NetGhostIs(this)) {
		NetGhostMeet(this);
		return;
	}
	// The bookkeeping counts in 60 Hz frames: the boost, the portals and regions (over the frame's whole move), the
	// stick history and the timers. The state itself runs every tick, whatever the state.
	if (g_tick60) {
		PlayerTickFrame();
		if (this->movementStateInSomeRange()) {
			this->boostEnded = 0;
			if (this->boostTimer > 0) {
				if (--this->boostTimer == 0) {
					this->boostEnded = 1;
				}
				if (this->boostLoopSound < 0) {
					this->boostLoopSound = this->StartBoostLoop();
				} else if (IsSoundPlaying(this->boostLoopSound)) {
					SetSoundPosition3D(this->boostLoopSound, &this->position);
				} else {
					this->boostLoopSound = this->StartBoostLoop();
				}
			} else if (this->boostLoopSound >= 0) {
				StopSound(this->boostLoopSound);
				this->boostLoopSound = -1;
			}
		}

		if (this->getInputMask_MAYBE() & 0x400000) {
			this->cameraBehind_MAYBE = 1;
		}

		if (this->portalMember->crossed) {
			if (vNorm(&this->portalMember->destination) > 0.0f) {
				vAdd(&this->lastPosition, &this->portalMember->destination);
				vAdd(&this->position, &this->portalMember->destination);
				for (i = 0; i < 5; i++) {
					vAdd(&this->bodyPoints[i], &this->portalMember->destination);
				}
				vAdd(&this->bodyPoint5, &this->portalMember->destination);
				vAdd(&this->bodyPoint6, &this->portalMember->destination);
				for (i = 0; i < 21; i++) {
					vAdd(&this->attachPointsWorld[i], &this->portalMember->destination);
				}
				vAdd(&this->groundPlane.point, &this->portalMember->destination);
				vAdd(&this->surfacePlane.point, &this->portalMember->destination);
				vAdd(&this->wallPlane_MAYBE.point, &this->portalMember->destination);
				this->groundY += this->portalMember->destination.y;
				this->airTop += this->portalMember->destination.y;
				this->airStartY += this->portalMember->destination.y;
				this->railSearchY_MAYBE += this->portalMember->destination.y;
				this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x80000);
				this->m_vSomeTranslation[0] = -this->portalMember->destination.x;
				this->m_vSomeTranslation[1] = -this->portalMember->destination.y;
				this->m_vSomeTranslation[2] = -this->portalMember->destination.z;
				cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
				if (cam != NULL) {
					vAdd((D3DVECTOR *)cam->cameraPosition, &this->portalMember->destination);
					vAdd((D3DVECTOR *)cam->savedCameraPosition_MAYBE, &this->portalMember->destination);
					vAdd((D3DVECTOR *)cam->cameraTarget, &this->portalMember->destination);
					vAdd((D3DVECTOR *)cam->savedCameraTarget_MAYBE, &this->portalMember->destination);
					vAdd(&cam->pos, &this->portalMember->destination);
					vAdd(&cam->target, &this->portalMember->destination);
					vAdd(&cam->trackingCameraPos, &this->portalMember->destination);
					vAdd(&cam->fpCameraPos, &this->portalMember->destination);
					cam->m_ActFlag = (eACTFLAG)(cam->m_ActFlag | 0x100000);
					cam->m_vSomeTranslation[0] = this->portalMember->destination.x;
					cam->m_vSomeTranslation[1] = this->portalMember->destination.y;
					cam->m_vSomeTranslation[2] = this->portalMember->destination.z;
				}
			} else {
				this->m_ActFlag = (eACTFLAG)(this->m_ActFlag & ~0x80000);
				cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
				if (cam != NULL) {
					cam->m_ActFlag = (eACTFLAG)(cam->m_ActFlag & ~0x100000);
				}
			}
		}

		g_PortalManager.SetMemberLine(this->portalMember, &this->lastPosition, &this->position);
		if (this->teleported == 0) {
			g_TeleporterManager.SetMemberLine(this->teleporterMember, &this->lastPosition, &this->position);
		}
		if (this->deathWarpMember->crossed) {
			this->deathWarpId = this->deathWarpMember->id;
			this->deathWarpHit = this->deathWarpMember->hit;
			this->deathWarpPosition = this->deathWarpMember->position;
			this->deathWarpAngleX = this->deathWarpMember->angles[0];
			this->deathWarpAngleY = this->deathWarpMember->angles[1];
			this->deathWarpAngleZ = this->deathWarpMember->angles[2];
			this->deathWarpSection = this->deathWarpMember->section;
			switch (this->deathWarpId) {
			case 0:
				this->Drown();
				break;
			case 1:
				this->EnterPitRespawn();
				break;
			case 2:
				this->PitFall();
				break;
			}
		}
		g_DeathWarpManager.SetMemberLine(this->deathWarpMember, &this->lastPosition, &this->position);
		g_ChallengeRegionManager.SetMemberState(this->challengeRegionMember, &this->position, 0, 0);
		g_PlaneRegionManager.SetMemberSegment(this->planeRegionMember, &this->lastPosition, &this->position);
		g_BoxRegionManager.SetMemberPosition(this->boxRegionMember, &this->position);
		g_ExitNameRegionManager.SetMemberPosition(this->exitNameRegionMember, &this->position);
		g_RacePathManager.SetMemberSegment(this->racePathMember, &this->lastPosition, &this->position);
		g_CameraRegionManager.SetMemberPosition(this->cameraRegionMember, &this->position);
		g_routeSectionManager.MoveMember(this->routeSectionMember, &this->lastPosition, &this->position);
		g_pointRegistry.SetPointPosition(this->ownLockOnPoint, &this->attachPointsWorld[11]);
		if (this->movementStateInSomeRange()) {
			if (this->invisible) {
				g_pointRegistry.SetPointEnabled(this->ownLockOnPoint, FALSE);
			} else {
				g_pointRegistry.SetPointEnabled(this->ownLockOnPoint, TRUE);
			}
		} else {
			g_pointRegistry.SetPointEnabled(this->ownLockOnPoint, FALSE);
		}
		this->lastPosition = this->position;
		if (this->teleported != 0 && this->movementStateInSomeRange()) {
			this->cameraRegionMode = 0;
			this->cameraRegionPosition = this->teleportCameraPosition;
			this->cameraRegionActive = 1;
		}

		for (n = 17; n > 0; n--) {
			this->stickMagnitudeHistory[n] = this->stickMagnitudeHistory[n - 1];
			this->stickAngleHistory[n] = this->stickAngleHistory[n - 1];
		}
		this->stickMagnitudeHistory[0] = this->StickMagnitude();
		this->stickAngleHistory[0] = this->StickAngle();
		this->stickFlicked = 0;
		for (n = 0; n < 18; n++) {
			if (this->stickMagnitudeHistory[n] >= 0.8f) {
				break;
			}
		}
		for (; n < 18; n++) {
			if (this->stickMagnitudeHistory[n] < 0.5f) {
				this->stickFlicked = 1;
				break;
			}
		}

		if (this->autoBoostDelay > 0) {
			this->autoBoostDelay--;
		}
		if (this->onExcludedTag != 0 && ((CPlayerInput *)this->getParentAction())->state == 4
			&& (((CPlayerInput *)this->getParentAction())->nodeFlags & 4)) {
			this->sprayHoldFrames++;
			if (this->sprayHeldLong == 0 && this->sprayHoldFrames > 120) {
				this->sprayHeldLong = 1;
			}
		} else {
			this->sprayHoldFrames = 0;
			this->sprayHeldLong = 0;
		}
		if (this->tagOverlayShown != 0 && ((CPlayerInput *)this->getParentAction())->state == 4
			&& (((CPlayerInput *)this->getParentAction())->nodeFlags & 0x10)) {
			this->autoskateSpraying_MAYBE = 1;
		} else {
			this->autoskateSpraying_MAYBE = 0;
		}
		if (this->itemDelay > 0) {
			this->itemDelay--;
		}
	} else {
		// the stick as it is this tick
		this->stickMagnitudeHistory[0] = this->StickMagnitude();
		this->stickAngleHistory[0] = this->StickAngle();
	}
	PlayerTickBegin();
	PlayerTickOf(this)->tickFrom = this->position;
	// the heavy hit leaves the correction of its fall for the next tick's move; no other state's reaches this tick
	if (this->movementState != 10) {
		PlayerTickOf(this)->fallAdd = 0.0f;
	}

	this->drawOffset.x = 0.0f;
	this->drawOffset.y = 0.0f;
	this->drawOffset.z = 0.0f;
	this->standingIdle_MAYBE = 0;
	MouseSteer(this);
	if (g_movementStateFuncs1[this->movementState] != NULL) {
		(this->*g_movementStateFuncs1[this->movementState])();
	}
	if (this->standingIdle_MAYBE != 0) {
		// with free look the right stick turns the camera instead of looking from the player's eyes
		if (this->rightStickHeld_MAYBE == 0 && !HostFreeLook()) {
			state = (CPlayerInput *)this->getParentAction();
			float x = ABS(state->rightStickY);
			float y = ABS(state->rightStickX);
			if (x > y) {
				y = x;
			}
			if (y >= 1.0f) {
				cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
				if (cam != NULL && cam->mode == CAMMODE_DEFAULT) {
					this->rightStickHeld_MAYBE = 1;
				}
			}
		}
	} else if (this->rightStickHeld_MAYBE != 0) {
		this->rightStickHeld_MAYBE = 0;
	}
	if (g_playerFrame) {
		this->QueueLockOn();
	}
}

// Address: 0x00080BD0
// Status: matching
// Runs the second exec function of the movement state, then the per-frame
// bookkeeping: overlay flags, the three bone positions, region and race
// path state, the talk event with a talk character, the cop hold damage,
// the ball, the action counters, the timers and the ball and item effects.
void CPlayer::Exec1Default() {
	PlayerCamera * cam;
	CRibbonTrail * effect;
	if (NetGhostIs(this)) {
		NetGhostPose(this);
		return;
	}
	// The state, the pose and what follows the bones run every tick; the rest counts in 60 Hz frames
	PlayerTickBegin();
	this->grindBraking = 0;
	this->onGround = 0;
	if (g_movementStateFuncs2[this->movementState] != NULL) {
		(this->*g_movementStateFuncs2[this->movementState])();
	}
	float step = g_playerStep;
	if (PlayerTickOf(this)->skated != 0) {
		PlayerTickOf(this)->skated--;
	}
	{
		this->TakeLockOn();
		this->UpdatePose();
		this->Blink();
		for (UINT i = 0; i < 3; i++) {
			if (this->holdSlots[i] != 0) {
				D3DVECTOR zero;
				zero.x = 0.0f;
				zero.y = 0.0f;
				zero.z = 0.0f;
				PushMatrix();
				((Progress *)this->currentPlayerFiles[this->modelIndex])->LoadMeshMatrix(g_exec1BoneIndices[i]);
				TransformVertex((float *)&this->holdPositions[i], (float *)&zero);
				PopMatrix();
			}
		}
		if (this->lockedOn_MAYBE != 0) {
			this->distanceTravelledWhileLockedOn += vDist(&this->position, &PlayerTickOf(this)->tickFrom);
		}
	}
	if (!g_tick60) {
		goto opacity;
	}
	PlayerTickFrame();
	if (this->animationFlags & 0x1800) {
		if (this->animationLoopSound < 0) {
			this->animationLoopSound = this->StartAnimationLoop();
		} else if (IsSoundPlaying(this->animationLoopSound)) {
			SetSoundPosition3D(this->animationLoopSound, &this->position);
		} else {
			this->animationLoopSound = this->StartAnimationLoop();
		}
	} else if (this->animationLoopSound >= 0) {
		StopSound(this->animationLoopSound);
		this->animationLoopSound = -1;
	}

	if (this->talkPrompt != 0) {
		if (this->movementStateInSomeRange()) {
			if (this->talkTrigger.touched_MAYBE == 0) {
				this->talkPrompt = 0;
				cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
				if (cam != NULL) {
					SetWindowParts(cam->textOverlayID_MAYBE, 0x2000, FALSE);
				}
			}
		} else {
			this->talkPrompt = 0;
			cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
			if (cam != NULL) {
				SetWindowParts(cam->textOverlayID_MAYBE, 0x2000, FALSE);
			}
		}
	} else if (this->movementStateInSomeRange() && this->talkTrigger.touched_MAYBE != 0) {
		this->talkPrompt = 1;
		cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
		if (cam != NULL) {
			SetWindowParts(cam->textOverlayID_MAYBE, 0x2000, TRUE);
		}
	}

	if (this->exitNameRegionMember->active) {
		if (this->exitNameShown == 0) {
			this->exitNameShown = 1;
			cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
			if (cam != NULL) {
				SetWindowEffectState(cam->textOverlayID_MAYBE, this->exitNameRegionMember->name, &this->exitNameRegionMember->nameParams_MAYBE, TRUE);
			}
		}
	} else if (this->exitNameShown != 0) {
		this->exitNameShown = 0;
		cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
		if (cam != NULL) {
			SetWindowEffectState(cam->textOverlayID_MAYBE, 0, NULL, FALSE);
		}
	}

	if (this->racePathMember->crossed) {
		if (this->racePlaneCrossed == 0) {
			this->racePlaneCrossed = 1;
		}
		this->racePlaneNormal = this->racePathMember->normal;
		vNormalized(&this->racePlaneNormal, &this->racePlaneNormal);
	}
	if (this->racePlaneCrossed != 0) {
		D3DVECTOR back;
		D3DVECTOR dir;
		back.x = 0.0f;
		back.y = 0.0f;
		back.z = 1.0f;
		PushIdentityMatrix();
		RotateX(this->angleX);
		RotateZ(this->angleZ);
		RotateY(this->angleY + 0x8000);
		TransformNormal((float *)&dir, (float *)&back);
		PopMatrix();
		if (vDot(&dir, &this->racePlaneNormal) < -0.707f) {
			this->wrongWayFrames++;
		} else {
			this->wrongWayFrames = 0;
		}
	} else {
		this->wrongWayFrames = 0;
	}
	cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
	if (this->wrongWayFrames > 120) {
		if (this->wrongWayShown == 0) {
			this->wrongWayShown = 1;
			if (cam != NULL) {
				SetWindowParts(cam->textOverlayID_MAYBE, 0x20000, TRUE);
			}
		}
	} else if (this->wrongWayShown != 0) {
		this->wrongWayShown = 0;
		if (cam != NULL) {
			SetWindowParts(cam->textOverlayID_MAYBE, 0x20000, FALSE);
		}
	}

	if (this->teleported == 0) {
		CameraRegionMember * region = this->cameraRegionMember;
		if (region->active && this->movementStateInSomeRange()) {
			if (this->cameraRegionActive == 0) {
				this->cameraRegionMode = region->mode;
				this->cameraRegionPosition = region->cameraPosition;
				memcpy(this->cameraRegionSettings, &region->plane, sizeof(this->cameraRegionSettings));
				this->cameraRegionDuration = region->duration;
				this->cameraRegionActive = 1;
			}
		} else if (this->cameraRegionActive != 0) {
			this->cameraRegionActive = 0;
		}
	}

	if (this->tagQuery.found != 0 && this->controllerIndex == 0) {
		if (this->tagMenuShown == 0) {
			this->tagMenuShown = 1;
			SetMenuFlag(1, TRUE);
			cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
			if (cam != NULL) {
				SetWindowParts(cam->textOverlayID_MAYBE, 0x1000, TRUE);
			}
			CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->tagQuery.tagID);
			if (tag != NULL) {
				g_lpActMan->SetGlobal(eGLOBAL_SPAWNPOSINDEXALSO_MAYBE, tag->tagIndex);
			}
		}
	} else if (this->tagMenuShown != 0) {
		this->tagMenuShown = 0;
		SetMenuFlag(1, FALSE);
		cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
		if (cam != NULL) {
			SetWindowParts(cam->textOverlayID_MAYBE, 0x1000, FALSE);
		}
		g_lpActMan->SetGlobal(eGLOBAL_SPAWNPOSINDEXALSO_MAYBE, (DWORD)-1);
	}

	if (this->talking != 0) {
		if (this->talkCharacter != this->talkTrigger.character) {
			this->talking = 0;
			CActBase * view = g_lpActMan->GetAction(eACTID_TALKEVENT);
			if (view != NULL) {
				view->SetDelete(view);
				view->SetDeleteChild(view->m_lpChild);
			}
		}
		if (g_lpActMan->GetAction(eACTID_TALKEVENT) == NULL) {
			CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
			if (mission != NULL) {
				TalkCharacterNode * talk = g_talkRegistry.FindTalkCharacter(this->talkCharacter);
				if (talk != NULL) {
					TalkCharLive * live = (TalkCharLive *)g_lpActMan->GetAction(mission->talkCharactersAllocated[talk->index]);
					if (live != NULL) {
						live->SetTalking(&this->position, FALSE);
					}
				}
			}
		}
	} else if (this->talkTrigger.noEvent_MAYBE != 0) {
		TalkCharacterNode * talk = g_talkRegistry.FindTalkCharacter(this->talkTrigger.character);
		if (talk != NULL) {
			this->talking = 1;
			this->talkCharacter = this->talkTrigger.character;
			CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
			if (mission != NULL) {
				new CTalkEvent(this, eACTID_TALKEVENT, (eACTFLAG)0x10, talk->event, -1,
					(float *)((TalkCharacter *)mission->layout->talkCharacters.offset.p)[talk->index].matrix, NULL);
				TalkCharLive * live = (TalkCharLive *)g_lpActMan->GetAction(mission->talkCharactersAllocated[talk->index]);
				if (live != NULL) {
					live->SetTalking(&this->position, TRUE);
				}
			}
			g_lpActMan->SetGlobal((eGLOBAL)0x193, (DWORD)-1);
			g_lpActMan->SetGlobal((eGLOBAL)0x194, (DWORD)-1);
			g_lpActMan->SetGlobal((eGLOBAL)0x195, (DWORD)-1);
			g_lpActMan->SetGlobal((eGLOBAL)0x196, (DWORD)-1);
		}
	}

	if (this->invulnerableTimer > 0) {
		if (--this->invulnerableTimer == 0 && this->CountSetEntries() != 0) {
			this->copHoldTimer = this->params->copHoldTime;
		}
	} else if (this->CountSetEntries() != 0 && this->copHoldTimer > 0 && --this->copHoldTimer == 0) {
		this->dealDamage_MAYBE(this->stats->damageCopHold, 1, 1, 1);
	}

	if (this->heldItem == ITEM_BALL) {
		this->ballHoldFrames++;
		g_CarriedBall.MoveToSection(this->racePathMember->section);
	} else {
		this->ballHoldFrames = 0;
	}
	if (this->jumpCountDelay > 0 && --this->jumpCountDelay == 0) {
		this->jumpCount++;
	}
	if (this->boostTimer > 0) {
		this->boosted = 1;
	}
	if (this->boostTimer == 0 && this->boosted != 0) {
		this->boostDashCount_MAYBE = 1;
	}
	if (this->boostTimer == 0 && this->lockDashed != 0) {
		this->lockDashCount_MAYBE = 1;
	}
	if (this->grindBraked != 0 && this->grindBraking == 0) {
		this->grindBrakeCount_MAYBE = 1;
	}
	if (this->sliding != 0) {
		this->wasSliding_MAYBE = 1;
	}
	if (this->wasSliding_MAYBE != 0 && this->sliding == 0) {
		this->shuffleCount_MAYBE = 1;
	}
	if (this->hitRecoverFrames > 0) {
		this->hitRecoverFrames--;
	}
	if (this->ramTimer > 0) {
		this->ramTimer--;
	}
	if (this->tiredTimer > 0) {
		this->tiredTimer--;
	}

	if (this->vsItemPicture != 0) {
		cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
		if (cam != NULL) {
			if (this->getInputMask_MAYBE() & 0x20000) {
				FadeWindowPictures(cam->textOverlayID_MAYBE, TRUE);
				this->vsItemPicture = 0;
			}
			if (IsWindowPictureFadeDone(cam->textOverlayID_MAYBE) || this->vsItemPicture == 0) {
				this->vsItemPicture = 0;
			}
		}
	}
	if (this->powerupTimer > 0 && --this->powerupTimer <= 0) {
		this->invincible = FALSE;
		this->invisible = FALSE;
	}
	if (this->throwCooldown > 0) {
		this->throwCooldown--;
	}

	// The ball thrown or passed: released when its timer runs out
	if (this->throwPending != 0) {
		if (this->throwTimer > 0) {
			this->throwTimer--;
		}
		if (this->throwWaitsForAnimation != 0) {
			if (this->throwTimer == 0 || this->currentAnimation != this->throwAnimation) {
				this->throwPending = 0;
				if (this->throwsBall == 0) {
					ThrowProjectile(&this->attachPointsWorld[12], &this->throwDirection, this->projectileTarget, this->projectileType);
				} else {
					g_CarriedBall.ThrowBall(this->controllerIndex, this->ballTarget, &this->attachPointsWorld[12], &this->throwDirection, this->bodyPoints, this->ballMode);
				}
				this->PlayThrowVoice();
			}
		} else if (this->actionFramesLeft == 0 || this->throwTimer == 0) {
			this->throwPending = 0;
			if (this->throwsBall == 0) {
				ThrowProjectile(&this->attachPointsWorld[12], &this->throwDirection, this->projectileTarget, this->projectileType);
			} else {
				g_CarriedBall.ThrowBall(this->controllerIndex, this->ballTarget, &this->attachPointsWorld[12], &this->throwDirection, this->bodyPoints, this->ballMode);
			}
			this->PlayThrowVoice();
		}
	}

	if (this->heldItem == ITEM_BALL) {
		if (this->carryAnimation == 0) {
			this->carryAnimation = 0x10F;
			this->carryFrame = 0;
		}
	} else if (this->carryAnimation > 0) {
		this->carryAnimation = 0;
	}
	if (this->flashTimer > 0) {
		int v = (int)(Cos(this->flashTimer % 30 * 0x10000 / 30) * 127.0f + 128.0f);
		this->modelColour = (v | 0xFFFFFF00) << 8 | v;
		this->flashTimer--;
	} else {
		this->modelColour = -1;
	}
opacity:
	{
		if (this->invisible) {
			this->opacity -= (1.0f / 30.0f) * step;
			if (this->opacity < 0.25f) {
				this->opacity = 0.25f;
			}
		} else {
			this->opacity += (1.0f / 30.0f) * step;
			if (this->opacity > 1.0f) {
				this->opacity = 1.0f;
			}
		}
	}
	if (!g_tick60) {
		return;
	}

	if (this->heldItem == ITEM_BALL) {
		if (this->ballRibbonOn == 0) {
			this->ballRibbonOn = 1;
			effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ballRibbon);
			if (effect != NULL) {
				effect->SetEnabled(TRUE);
			}
		}
	} else if (this->ballRibbonOn != 0) {
		this->ballRibbonOn = 0;
		effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ballRibbon);
		if (effect != NULL) {
			effect->SetEnabled(FALSE);
		}
	}
	if (this->animationFlags & 0x2000) {
		if (this->ribbonsOn == 0) {
			effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonA);
			if (effect != NULL) {
				effect->SetEnabled(TRUE);
			}
			effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonB);
			if (effect != NULL) {
				effect->SetEnabled(TRUE);
			}
			this->ribbonsOn = 1;
		}
	} else if (this->ribbonsOn != 0) {
		effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonA);
		if (effect != NULL) {
			effect->SetEnabled(FALSE);
		}
		effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonB);
		if (effect != NULL) {
			effect->SetEnabled(FALSE);
		}
		this->ribbonsOn = 0;
	}
	this->frameCounter++;
}

// Address: 0x00081860
// Status: matching
// Draws the player for draw phase 5 (the model with its parts, the owned
// models, the ball and the shadow-like model of shadowModel), 13
// (the three effects at bones of the model) and 15 and 16. The effect scale
// in phase 5 interpolates three graphics settings by the camera distance, the
// depth and the camera angle, each in place. pts holds the screen position,
// its view space form and the camera points a (pts[2]) and b (pts[3]); b is
// transformed without being set (as in the original).
// The frame: screen, view, a and b are one array pts[4] and the two camera
// directions d[2] (separate locals are placed differently whatever their
// declaration order or scope). The view-space point of m_fZ is a block local
// and the one of the depth a phase-5 local declared after dist: they share
// one 16-byte slot below d (at function scope p cannot share it; one of them
// is 16 bytes, here v; D3DVECTOR4 p or float[4] give the same frame; both 12
// bytes leave the frame 4 short), and the later declaration puts v.z before
// dist in the scale product. The
// interpolations store each step into their variable (GS_LERP), so the
// depth steps live in v.z as in the original. The inverse-translation
// products are written parent[j] * t[i]: in the other order the operands of
// every fmul swap (source order breaks the tie).
// The first modelVisible block of phase 5 pops the matrix in both arms (VC7
// merges the two calls). Written once after the if, the 1.0f and 1.75f of
// that block are loaded at their first uses and 1.0f stays in esi through
// the whole case, which spills the first blend and adds a frame slot; the
// extra block before the merge gives the original's loads into esi and ebp
// before the test, used only in that block (docs/compiler.md:
// constant registers split by branch blocks). An if/else with the pop in
// both arms of the second effect of phase 13 does the same.
void CPlayer::DrawPlayer(unsigned phase) {
	if (this->invisible && (g_lpActMan->m_CurrentDrawActID != this->cameraActID
		|| ((CPlayerInput *)this->getParentAction())->state == 4)) {
		return;
	}
	float fade;
	float t[16];
	D3DVECTOR pts[4];
	float parent[16];
	TransformVertex((float *)&pts[0], (float *)&this->position);
	PushMatrix();
	memcpy(parent, g_lpActMan->m_mParentMatrix, sizeof(parent));
	LoadMatrix(g_lpActMan->m_mParentMatrix);
	TransposeMatrix();
	StoreMatrix(t);
	t[3] = 0.0f;
	t[7] = 0.0f;
	t[11] = 0.0f;
	t[15] = 1.0f;
	t[12] = -(parent[12] * t[0] + parent[13] * t[4] + parent[14] * t[8]);
	t[13] = -(parent[12] * t[1] + parent[13] * t[5] + parent[14] * t[9]);
	t[14] = -(parent[12] * t[2] + parent[13] * t[6] + parent[14] * t[10]);
	LoadMatrix(t);
	TransformVertex((float *)&pts[1], (float *)&pts[0]);
	PopMatrix();
	if (!g_stageRegions.IsRegionMarked(g_stageRegions.FindRegion(&pts[1], this->region))) {
		return;
	}
	if (this->movementState == MOVESTATE_TALK && g_lpActMan->GetGlobal((eGLOBAL)0x197)) {
		return;
	}
	PushMatrix();
	SetTranslateTransformedCoord((float *)&this->position);
	SetTranslateTransformedCoord((float *)&this->drawOffset);
	RotateX(this->someAngleYZ);
	RotateZ(this->someAngleXY);
	RotateY(this->someAngleXZ + 0x8000);
	this->model(this->modelIndex)->Animate(this->pose, 0.0f);
	{
		D3DVECTOR p;
		TransformVertex((float *)&p, NULL);
		this->m_fZ = p.z;
	}
	this->modelVisible = this->model(this->modelIndex)->IsVisible();
	PopMatrix();
	fade = 1.0f;
	PlayerCamera * cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
	if (cam != NULL && cam->m_ActID == g_lpActMan->m_CurrentDrawActID
		&& (this->movementState < MOVESTATE_VICTORY
			|| (this->movementState > MOVESTATE_LOSE && this->movementState != MOVESTATE_UNKNOWN))) {
		if (cam->eyeDistance < 3.0f) {
			fade = 0.0f;
		} else if (cam->eyeDistance < 15.0f) {
			fade = (cam->eyeDistance - 3.0f) * 0.083333336f;
		}
	}
	if (fade > this->opacity) {
		fade = this->opacity;
	}
	if (fade > 0.0f) {
		switch (phase) {
		case 5: {
			D3DVECTOR d[2];
			PushMatrix();
			SetTranslateTransformedCoord((float *)&this->position);
			SetTranslateTransformedCoord((float *)&this->drawOffset);
			RotateX(this->someAngleYZ);
			RotateZ(this->someAngleXY);
			RotateY(this->someAngleXZ + 0x8000);
			if (this->modelVisible) {
				this->model(this->modelIndex)->alphaOverride = fade;
				this->SetModelColour((ModelNode *)this->model(this->modelIndex)->secondMesh, this->modelColour);
				this->model(this->modelIndex)->shaderValues[0] = this->backTagFade_MAYBE;
				this->model(this->modelIndex)->shaderValues[1] = this->modelShaderB_MAYBE;
				this->model(this->modelIndex)->shaderValues[2] = this->backTagTeam_MAYBE;
				this->model(this->modelIndex)->shaderValues[3] = this->modelShaderD_MAYBE;
				this->model(this->modelIndex)->stage1AlphaOffset = this->regionValue;
				this->model(this->modelIndex)->Draw(this->pose, 0.0f);
				this->model(this->modelIndex)->alphaOverride = 1.0f;
				this->SetModelColour((ModelNode *)this->model(this->modelIndex)->secondMesh, (DWORD)-1);
				if (this->replacementModels[0] != NULL) {
					this->replacementModels[0]->alphaOverride = fade;
					this->replacementModels[0]->stage1AlphaOffset = this->regionValue;
					this->SetModelColour((ModelNode *)this->replacementModels[0]->secondMesh, this->modelColour);
					this->replacementModels[0]->DrawAt(this->model(0));
					this->replacementModels[0]->alphaOverride = 1.0f;
					this->SetModelColour((ModelNode *)this->replacementModels[0]->secondMesh, (DWORD)-1);
				} else {
					this->model(this->partModels[0])->alphaOverride = fade;
					this->SetModelColour((ModelNode *)this->model(this->partModels[0])->secondMesh, this->modelColour);
					this->model(this->partModels[0])->shaderValues[0] = 0.0f;
					this->model(this->partModels[0])->shaderValues[1] = 0.0f;
					this->model(this->partModels[0])->shaderValues[2] = 1.75f;
					this->model(this->partModels[0])->shaderValues[3] = 1.75f;
					this->model(this->partModels[0])->stage1AlphaOffset = this->regionValue;
					this->model(this->partModels[0])->DrawAt(this->model(0));
					this->model(this->partModels[0])->alphaOverride = 1.0f;
					this->SetModelColour((ModelNode *)this->model(this->partModels[0])->secondMesh, (DWORD)-1);
				}
				if (this->replacementModels[1] != NULL) {
					this->replacementModels[1]->alphaOverride = fade;
					this->replacementModels[1]->stage1AlphaOffset = this->regionValue;
					this->SetModelColour((ModelNode *)this->replacementModels[1]->secondMesh, this->modelColour);
					this->replacementModels[1]->DrawAt(this->model(0));
					this->replacementModels[1]->alphaOverride = 1.0f;
					this->SetModelColour((ModelNode *)this->replacementModels[1]->secondMesh, (DWORD)-1);
				} else {
					this->model(this->partModels[1])->alphaOverride = fade;
					this->SetModelColour((ModelNode *)this->model(this->partModels[1])->secondMesh, this->modelColour);
					this->model(this->partModels[1])->shaderValues[0] = 0.0f;
					this->model(this->partModels[1])->shaderValues[1] = 0.0f;
					this->model(this->partModels[1])->shaderValues[2] = 1.75f;
					this->model(this->partModels[1])->shaderValues[3] = 1.75f;
					this->model(this->partModels[1])->stage1AlphaOffset = this->regionValue;
					this->model(this->partModels[1])->DrawAt(this->model(0));
					this->model(this->partModels[1])->alphaOverride = 1.0f;
					this->SetModelColour((ModelNode *)this->model(this->partModels[1])->secondMesh, (DWORD)-1);
				}
				if (this->replacementModels[2] != NULL) {
					this->replacementModels[2]->alphaOverride = fade;
					this->replacementModels[2]->stage1AlphaOffset = this->regionValue;
					this->SetModelColour((ModelNode *)this->replacementModels[2]->secondMesh, this->modelColour);
					this->replacementModels[2]->DrawAt(this->model(0));
					this->replacementModels[2]->alphaOverride = 1.0f;
					this->SetModelColour((ModelNode *)this->replacementModels[2]->secondMesh, (DWORD)-1);
				} else {
					this->model(this->partModels[2])->alphaOverride = fade;
					this->SetModelColour((ModelNode *)this->model(this->partModels[2])->secondMesh, this->modelColour);
					this->model(this->partModels[2])->shaderValues[0] = 0.0f;
					this->model(this->partModels[2])->shaderValues[1] = 0.0f;
					this->model(this->partModels[2])->shaderValues[2] = 1.75f;
					this->model(this->partModels[2])->shaderValues[3] = 1.75f;
					this->model(this->partModels[2])->stage1AlphaOffset = this->regionValue;
					this->model(this->partModels[2])->DrawAt(this->model(0));
					this->model(this->partModels[2])->alphaOverride = 1.0f;
					this->SetModelColour((ModelNode *)this->model(this->partModels[2])->secondMesh, (DWORD)-1);
				}
				PopMatrix();
			} else {
				PopMatrix();
			}
			if (this->modelVisible) {
				BOOL blend = g_alphaBlendEnabled;
				if (g_alphaBlendEnabled != TRUE) {
					g_alphaBlendEnabled = TRUE;
					g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
				}
				for (UINT i = 0; i < 10; i++) {
					if (this->partObjects[i] != NULL && this->parts[i].shown) {
						PlayerModel * m = (PlayerModel *)this->partObjects[i]->model;
						m->alphaOverride = fade;
						this->SetModelColour((ModelNode *)m->secondMesh, this->modelColour);
						if (this->parts[i].lit) {
							m->shaderValues[0] = this->backTagFade_MAYBE;
							m->shaderValues[1] = this->modelShaderB_MAYBE;
							m->shaderValues[2] = this->backTagTeam_MAYBE;
							m->shaderValues[3] = this->modelShaderD_MAYBE;
						} else {
							m->shaderValues[0] = 0.0f;
							m->shaderValues[1] = 0.0f;
							m->shaderValues[2] = 1.75f;
							m->shaderValues[3] = 1.75f;
						}
						m->stage1AlphaOffset = this->regionValue;
						this->partObjects[i]->DrawModel();
						m->alphaOverride = 1.0f;
						this->SetModelColour((ModelNode *)this->partObjects[i]->model->secondMesh, (DWORD)-1);
					}
				}
				if (g_alphaBlendEnabled != blend) {
					g_alphaBlendEnabled = blend;
					g_pMGameGLInterface->setAlphaBlendEnabled(blend);
				}
			}
			if (this->throwPending == 0 && this->heldItem == ITEM_BALL) {
				PushMatrix();
				this->model(0)->LoadMeshMatrix(this->attachPoints[19].mesh);
				SetTranslateTransformedCoord((float *)&this->attachPoints[19].position);
				((Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0xF))->Draw(NULL, 0.0f);
				PopMatrix();
			}
			BOOL blend = g_alphaBlendEnabled;
			if (g_alphaBlendEnabled != TRUE) {
				g_alphaBlendEnabled = TRUE;
				g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
			}
			TransformVertex((float *)&pts[2], g_lpActMan->m_pCurrentDraw->savedCameraTarget_MAYBE);
			TransformVertex((float *)&pts[3], (float *)&pts[3]);
			float dist = vDist(&pts[2], (D3DVECTOR *)g_lpActMan->m_pCurrentDraw->cameraTarget);
			if (dist < GS(GST_GIZA_CAMTRT_ND)) {
				dist = GS(GST_GIZA_CAMTRT_NR);
			} else if (dist > GS(GST_GIZA_CAMTRT_XD)) {
				dist = GS(GST_GIZA_CAMTRT_XR);
			} else {
				GS_LERP(dist, GST_GIZA_CAMTRT_ND, GST_GIZA_CAMTRT_XD, GST_GIZA_CAMTRT_NR, GST_GIZA_CAMTRT_XR);
			}
			D3DVECTOR4 v;
			TransformVertex((float *)&v, (float *)&this->position);
			if (v.z < GS(GST_GIZA_CAMZ_ND)) {
				v.z = GS(GST_GIZA_CAMZ_NR);
			} else if (v.z > GS(GST_GIZA_CAMZ_XD)) {
				v.z = GS(GST_GIZA_CAMZ_XR);
			} else {
				GS_LERP(v.z, GST_GIZA_CAMZ_ND, GST_GIZA_CAMZ_XD, GST_GIZA_CAMZ_NR, GST_GIZA_CAMZ_XR);
			}
			vDiff(&d[0], (D3DVECTOR *)g_lpActMan->m_pCurrentDraw->savedCameraTarget_MAYBE, (D3DVECTOR *)g_lpActMan->m_pCurrentDraw->savedCameraPosition_MAYBE);
			vDiff(&d[1], (D3DVECTOR *)g_lpActMan->m_pCurrentDraw->cameraTarget, (D3DVECTOR *)g_lpActMan->m_pCurrentDraw->cameraPosition);
			vNormalized(&d[0], &d[0]);
			vNormalized(&d[1], &d[1]);
			float scale = vDot(&d[0], &d[1]);
			if (scale < GS(GST_GIZA_CAMANG_XA)) {
				scale = GS(GST_GIZA_CAMANG_XR);
			} else if (scale > GS(GST_GIZA_CAMANG_NR)) {
				scale = GS(GST_GIZA_MESH);
			} else {
				GS_LERP(scale, GST_GIZA_CAMANG_XA, GST_GIZA_CAMANG_NR, GST_GIZA_CAMANG_XR, GST_GIZA_MESH);
			}
			scale = scale * this->streakIntensity_MAYBE * v.z * dist;
			if (this->modelVisible && scale > 0.0f && (getMissionFlags5Inverted() & 0x200)) {
				TransformNormal((float *)&this->shadowModel->shadowDirection, (float *)&this->moveVector);
				this->shadowModel->shaderValues[2] = scale;
				this->shadowModel->alphaOverride = fade;
				this->shadowModel->stage1AlphaOffset = this->regionValue;
				this->SetModelColour((ModelNode *)this->shadowModel->secondMesh, this->modelColour);
				this->shadowModel->DrawAt(this->model(0));
				this->shadowModel->alphaOverride = 1.0f;
				this->SetModelColour((ModelNode *)this->shadowModel->secondMesh, (DWORD)-1);
			}
			if (g_alphaBlendEnabled != blend) {
				g_alphaBlendEnabled = blend;
				g_pMGameGLInterface->setAlphaBlendEnabled(blend);
			}
			break;
		}
		case 13:
			if (this->modelVisible) {
				CRibbonTrail * effect;
				if (this->ballRibbonOn) {
					PushMatrix();
					this->model(0)->LoadMeshMatrix(this->attachPoints[19].mesh);
					effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ballRibbon);
					if (effect != NULL) {
						effect->AddPoint();
					}
					PopMatrix();
				}
				if (this->ribbonsOn) {
					PushMatrix();
					this->model(0)->LoadMeshMatrix(this->attachPoints[15].mesh);
					effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonA);
					if (effect != NULL) {
						effect->AddPoint();
					}
					PopMatrix();
					PushMatrix();
					this->model(0)->LoadMeshMatrix(this->attachPoints[17].mesh);
					effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonB);
					if (effect != NULL) {
						effect->AddPoint();
					}
					PopMatrix();
				}
			} else {
				CRibbonTrail * effect;
				if (this->ballRibbonOn) {
					effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ballRibbon);
					if (effect != NULL) {
						effect->SetEnabled(FALSE);
					}
					this->ballRibbonOn = 0;
				}
				if (this->ribbonsOn) {
					effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonA);
					if (effect != NULL) {
						effect->SetEnabled(FALSE);
					}
					effect = (CRibbonTrail *)g_lpActMan->GetAction(this->ribbonB);
					if (effect != NULL) {
						effect->SetEnabled(FALSE);
					}
					this->ribbonsOn = 0;
				}
			}
			break;
		case 15:
		case 16:
			if (this->modelVisible && this->overlayModel_MAYBE != NULL) {
				this->overlayModel_MAYBE->DrawAt(this->model(0));
			}
			break;
		}
	}
}

// Address: 0x00082770
// Status: matching
void CPlayer::DrawListDefault(unsigned phase) {
	if (this->movementState != MOVESTATE_EVENT || NetGhostIs(this)) {
		this->DrawPlayer(phase);
		if (phase == 5 && NetGhostIs(this)) NetGhostNameplate(this);   // port: the other player's name over them
	}
	if (phase == 5) NetGhostPlainModels(this);   // port: the other players shown as plain models
}

// Address: 0x00082790
// Status: matching
void CPlayer::DrawListEvent(unsigned phase) {
	if (this->movementState == MOVESTATE_EVENT && !NetGhostIs(this)) {
		this->DrawPlayer(phase);
	}
}

// Address: 0x00084E80
// Status: matching
// The angles of w come from Pitch and Roll, expanded here:
// written out (any spelling or cast of the sum) w.z is squared first or the
// epilogue pops f before pop ebp.
// Places the player on a path: moves (index, t) by pathStep, aims at the
// point pathLookahead further on, sets the angles from that direction, and keeps
// the offset of the interpolated point from base in drawOffset.
void CPlayer::PlaceOnPath(D3DVECTOR * base, D3DVECTOR * dir, GrindPathNode * points, int count, int index, float t, BOOL backwards) {
	D3DVECTOR a;
	D3DVECTOR w;
	D3DVECTOR b;
	D3DVECTOR up;
	D3DVECTOR v;
	D3DVECTOR d;
	D3DVECTOR q;
	this->LoadStateValues();
	PushIdentityMatrix();
	BOOL flipped = this->FaceAlong(dir, &this->railPoint, FALSE, TRUE);
	TransposeMatrix();
	TransformNormal((float *)&v, (float *)&this->railPoint);
	int roll = ATan(-v.x, v.y);
	PopMatrix();
	this->MoveOnPath(&a, points, count, &index, &t, backwards, this->pathStep);
	this->PathPointAt(&b, &a, points, count, index, t, backwards, this->pathLookahead);
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;
	vDiff(&d, &a, &b);
	PushIdentityMatrix();
	this->FaceAlong(&d, &this->railPoint, flipped, FALSE);
	RotateZ(roll);
	TransformNormal((float *)&w, (float *)&up);
	this->angleX = this->Pitch(&w);
	this->angleZ = this->Roll(&w);
	PopMatrix();
	PushIdentityMatrix();
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	TransposeMatrix();
	TransformNormal((float *)&q, (float *)&d);
	this->angleY = ATan(q.x, q.z);
	PopMatrix();
	float f = this->pathStep / this->pathLookahead;
	this->someAngleYZ = this->angleX;
	this->someAngleXZ = this->angleY;
	this->someAngleXY = this->angleZ;
	this->drawOffset.x = (b.x - a.x) * f + a.x - base->x;
	this->drawOffset.y = (b.y - a.y) * f + a.y - base->y;
	this->drawOffset.z = (b.z - a.z) * f + a.z - base->z;
}

// Address: 0x000827B0
// Status: matching
// Turns the current matrix to face along dir: yaw and pitch of dir, or, when
// dir is nearly vertical and altWhenVertical is set (or always with flipped), the yaw
// of alt reversed. Returns whether alt was used.
BOOL CPlayer::FaceAlong(D3DVECTOR * dir, D3DVECTOR * alt, BOOL flipped, BOOL altWhenVertical) {
	D3DVECTOR n;
	D3DVECTOR up;
	int pitch;
	int yaw;
	BOOL result;
	n = *dir;
	vNormalized(&n, &n);
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;
	if ((ABS(vDot(&n, &up)) > 0.985 && altWhenVertical) || flipped) {
		pitch = -this->Elevation(dir);
		yaw = ATan(-alt->x, -alt->z);
		result = TRUE;
	} else {
		pitch = -this->Elevation(dir);
		yaw = this->Yaw(dir);
		result = FALSE;
	}
	RotateY(yaw);
	RotateX(pitch);
	return result;
}

// Address: 0x000828F0
// Status: matching
// Moves the position (*index, *t) on a path of count points by distance,
// forward or backwards, stepping over points as needed, and writes the point
// there to out.
void CPlayer::MoveOnPath(D3DVECTOR * out, GrindPathNode * points, int count, int * indexPtr, float * tPtr, BOOL backwards, float distance) {
	float t;
	D3DVECTOR a;
	D3DVECTOR b;
	int index = *indexPtr;
	t = *tPtr;
	float length;
	float pos;
	int prev;
	if (backwards) {
		this->PathPointIndex(&a, points, index - 1, count);
		this->PathPointIndex(&b, points, index, count);
		length = vDist(&a, &b);
		pos = (1.0f - t) * length + distance;
		prev = index - 1;
		do {
			if (pos > length) {
				pos -= length;
				index--;
				prev--;
				this->PathPointIndex(&a, points, prev, count);
				this->PathPointIndex(&b, points, index, count);
				length = vDist(&a, &b);
			} else if (pos < 0.0f) {
				index++;
				prev++;
				if (index < count) {
					this->PathPointIndex(&a, points, prev, count);
					this->PathPointIndex(&b, points, index, count);
					length = vDist(&a, &b);
					pos += length;
				} else {
					pos = -pos;
				}
			}
			if (length > 0.0f) {
				t = 1.0f - pos / length;
			} else {
				t = 1.0f;
			}
			this->PathPointIndex(&a, points, prev, count);
			this->PathPointIndex(&b, points, index, count);
			out->x = (b.x - a.x) * t + a.x;
			out->y = (b.y - a.y) * t + a.y;
			out->z = (b.z - a.z) * t + a.z;
		} while (pos > length || pos < 0.0f);
	} else {
		this->PathPointIndex(&a, points, index - 1, count);
		this->PathPointIndex(&b, points, index, count);
		length = vDist(&a, &b);
		pos = length * t + distance;
		prev = index - 1;
		do {
			if (pos > length) {
				pos -= length;
				index++;
				prev++;
				this->PathPointIndex(&a, points, prev, count);
				this->PathPointIndex(&b, points, index, count);
				length = vDist(&a, &b);
			} else if (pos < 0.0f) {
				index--;
				prev--;
				if (index > 0) {
					this->PathPointIndex(&a, points, prev, count);
					this->PathPointIndex(&b, points, index, count);
					length = vDist(&a, &b);
					pos += length;
				} else {
					pos = -pos;
				}
			}
			if (length > 0.0f) {
				t = pos / length;
			} else {
				t = 0.0f;
			}
			this->PathPointIndex(&a, points, prev, count);
			this->PathPointIndex(&b, points, index, count);
			out->x = (b.x - a.x) * t + a.x;
			out->y = (b.y - a.y) * t + a.y;
			out->z = (b.z - a.z) * t + a.z;
		} while (pos > length || pos < 0.0f);
	}
	*indexPtr = index;
	*tPtr = t;
}

// Address: 0x00082CA0
// Status: matching
// The scale is a float local: written inside VSCALE, the lea of vSum's
// argument is scheduled before the fsub.
// The point at distance from from along the path, searching from index
// forward or backwards; out is extended along the last segment when the
// search does not leave the first segment.
void CPlayer::PathPointAt(D3DVECTOR * out, D3DVECTOR * from, GrindPathNode * points, int count, int index, float t, BOOL backwards, float distance) {
	D3DVECTOR dir;
	D3DVECTOR a;
	D3DVECTOR b;
	int i;
	if (backwards) {
		i = index;
		this->PathPointIndex(&a, points, i, count);
		while (!(vDist(&a, from) > distance)) {
			i++;
			this->PathPointIndex(&a, points, i, count);
		}
		if (i == index) {
			do {
				i--;
				this->PathPointIndex(&b, points, i, count);
			} while (vDist(&b, &a) < 0.1f);
			vDiff(&dir, &a, &b);
			vNormalized(&dir, &dir);
			VSCALE(dir, distance);
			vSum(out, from, &dir);
		} else {
			do {
				i--;
				this->PathPointIndex(&b, points, i, count);
			} while (vDist(&b, &a) < 0.1f);
			vDiff(&dir, &a, &b);
			vNormalized(&dir, &dir);
			float da = vDist(&b, from);
			float db = vDist(&a, from);
			float length = vDist(&b, &a);
			float scale = (distance - da) * length / (db - da);
			VSCALE(dir, scale);
			vSum(out, &b, &dir);
		}
	} else {
		i = --index;
		this->PathPointIndex(&a, points, i, count);
		while (!(vDist(&a, from) > distance)) {
			i--;
			this->PathPointIndex(&a, points, i, count);
		}
		if (i == index) {
			do {
				i++;
				this->PathPointIndex(&b, points, i, count);
			} while (vDist(&b, &a) < 0.1f);
			vDiff(&dir, &a, &b);
			vNormalized(&dir, &dir);
			VSCALE(dir, distance);
			vSum(out, from, &dir);
		} else {
			do {
				i++;
				this->PathPointIndex(&b, points, i, count);
			} while (vDist(&b, &a) < 0.1f);
			vDiff(&dir, &a, &b);
			vNormalized(&dir, &dir);
			float da = vDist(&b, from);
			float db = vDist(&a, from);
			float length = vDist(&b, &a);
			float scale = (distance - da) * length / (db - da);
			VSCALE(dir, scale);
			vSum(out, &b, &dir);
		}
	}
}

// Address: 0x00082FB0
// Status: matching
// Push-out vector of three contacts. Contacts with nearly parallel normals
// (within 10 degrees) are reduced to two for PushOut2; if two contact
// planes intersect, they are merged into one plane in contacts[1]; with three
// planes nearly sharing a line (within 10 degrees) the pushes are summed; else
// the corner of the three planes moved by their depths is used.
// Every case is an early return with its own call. VC7 allocates registers
// with the separate blocks (the call of the 1-2 parallel case puts &line01 of
// the next test in eax) and only then merges identical tails: the 1-2
// parallel call, and the 0-1 and 1-2 merges with their contacts[1] stores,
// end in one copy of the last tail. An empty then-branch jumping to one final
// call gives the original's layout but edx for &line01; `if (!c)` around the
// rest also cross-jumps the first two early calls. vNorm is written in each
// depth branch (VC7 hoists lea ecx, &plane.normal above the depth test and
// merges the tails). The moved planes put their depth products in
// parentheses as in PushOut2 (schedule).
void CPlayer::PushOut3(D3DVECTOR * out, CollisionContact * contacts) {
	CollisionPlane plane;
	float depth;
	float d;
	if (vDot(&contacts[0].plane.normal, &contacts[1].plane.normal) > 0.9848) {
		contacts[1] = contacts[2];
		this->PushOut2(out, contacts);
		return;
	}
	if (vDot(&contacts[0].plane.normal, &contacts[2].plane.normal) > 0.9848) {
		this->PushOut2(out, contacts);
		return;
	}
	if (vDot(&contacts[1].plane.normal, &contacts[2].plane.normal) > 0.9848) {
		this->PushOut2(out, contacts);
		return;
	}
	PlaneLine line01;
	PlaneLine line;
	if (IntersectPlanes((float *)&line01, (float *)&contacts[0].plane, (float *)&contacts[1].plane) > 0.0f) {
		if (contacts[0].depth > contacts[1].depth) {
			d = contacts[0].depth - contacts[1].depth;
			plane.normal.x = d * contacts[0].plane.normal.x;
			plane.normal.y = d * contacts[0].plane.normal.y;
			plane.normal.z = d * contacts[0].plane.normal.z;
			plane.point.x = plane.normal.x + contacts[0].plane.point.x;
			plane.point.y = plane.normal.y + contacts[0].plane.point.y;
			plane.point.z = plane.normal.z + contacts[0].plane.point.z;
			depth = vNorm(&plane.normal);
			vNormalized(&plane.normal, &plane.normal);
			plane.distance = vDot(&plane.point, &plane.normal);
		} else {
			d = contacts[1].depth - contacts[0].depth;
			plane.normal.x = d * contacts[1].plane.normal.x;
			plane.normal.y = d * contacts[1].plane.normal.y;
			plane.normal.z = d * contacts[1].plane.normal.z;
			plane.point.x = plane.normal.x + contacts[1].plane.point.x;
			plane.point.y = plane.normal.y + contacts[1].plane.point.y;
			plane.point.z = plane.normal.z + contacts[1].plane.point.z;
			depth = vNorm(&plane.normal);
			vNormalized(&plane.normal, &plane.normal);
			plane.distance = vDot(&plane.point, &plane.normal);
		}
		contacts[1].plane = plane;
		contacts[1].depth = depth;
		this->PushOut2(out, contacts);
		return;
	}
	if (IntersectPlanes((float *)&line, (float *)&contacts[0].plane, (float *)&contacts[2].plane) > 0.0f) {
		if (contacts[0].depth > contacts[2].depth) {
			d = contacts[0].depth - contacts[2].depth;
			plane.normal.x = d * contacts[0].plane.normal.x;
			plane.normal.y = d * contacts[0].plane.normal.y;
			plane.normal.z = d * contacts[0].plane.normal.z;
			plane.point.x = plane.normal.x + contacts[0].plane.point.x;
			plane.point.y = plane.normal.y + contacts[0].plane.point.y;
			plane.point.z = plane.normal.z + contacts[0].plane.point.z;
			depth = vNorm(&plane.normal);
			vNormalized(&plane.normal, &plane.normal);
			plane.distance = vDot(&plane.point, &plane.normal);
		} else {
			d = contacts[2].depth - contacts[0].depth;
			plane.normal.x = d * contacts[2].plane.normal.x;
			plane.normal.y = d * contacts[2].plane.normal.y;
			plane.normal.z = d * contacts[2].plane.normal.z;
			plane.point.x = plane.normal.x + contacts[2].plane.point.x;
			plane.point.y = plane.normal.y + contacts[2].plane.point.y;
			plane.point.z = plane.normal.z + contacts[2].plane.point.z;
			depth = vNorm(&plane.normal);
			vNormalized(&plane.normal, &plane.normal);
			plane.distance = vDot(&plane.point, &plane.normal);
		}
		contacts[1].plane = plane;
		contacts[1].depth = depth;
		this->PushOut2(out, contacts);
		return;
	}
	if (IntersectPlanes((float *)&line, (float *)&contacts[1].plane, (float *)&contacts[2].plane) > 0.0f) {
		if (contacts[1].depth > contacts[2].depth) {
			d = contacts[1].depth - contacts[2].depth;
			plane.normal.x = d * contacts[1].plane.normal.x;
			plane.normal.y = d * contacts[1].plane.normal.y;
			plane.normal.z = d * contacts[1].plane.normal.z;
			plane.point.x = plane.normal.x + contacts[1].plane.point.x;
			plane.point.y = plane.normal.y + contacts[1].plane.point.y;
			plane.point.z = plane.normal.z + contacts[1].plane.point.z;
			depth = vNorm(&plane.normal);
			vNormalized(&plane.normal, &plane.normal);
			plane.distance = vDot(&plane.point, &plane.normal);
		} else {
			d = contacts[2].depth - contacts[1].depth;
			plane.normal.x = d * contacts[2].plane.normal.x;
			plane.normal.y = d * contacts[2].plane.normal.y;
			plane.normal.z = d * contacts[2].plane.normal.z;
			plane.point.x = plane.normal.x + contacts[2].plane.point.x;
			plane.point.y = plane.normal.y + contacts[2].plane.point.y;
			plane.point.z = plane.normal.z + contacts[2].plane.point.z;
			depth = vNorm(&plane.normal);
			vNormalized(&plane.normal, &plane.normal);
			plane.distance = vDot(&plane.point, &plane.normal);
		}
		contacts[1].plane = plane;
		contacts[1].depth = depth;
		this->PushOut2(out, contacts);
		return;
	}
	D3DVECTOR cross;
	CollisionPlane moved0;
	CollisionPlane moved1;
	CollisionPlane moved2;
	PlaneLine movedLine;
	D3DVECTOR p1;
	D3DVECTOR p2;
	vVecProd(&cross, &contacts[0].plane.normal, &contacts[1].plane.normal);
	if (FAbs(vDot(&cross, &contacts[2].plane.normal)) < 0.17365f) {
		this->SumPushes(out, contacts, 3);
		return;
	}
	vVecProd(&cross, &contacts[0].plane.normal, &contacts[2].plane.normal);
	if (FAbs(vDot(&cross, &contacts[1].plane.normal)) < 0.17365f) {
		this->SumPushes(out, contacts, 3);
		return;
	}
	vVecProd(&cross, &contacts[1].plane.normal, &contacts[2].plane.normal);
	if (FAbs(vDot(&cross, &contacts[0].plane.normal)) < 0.17365f) {
		this->SumPushes(out, contacts, 3);
		return;
	}
	moved0 = contacts[0].plane;
	moved0.point.x -= (moved0.normal.x * contacts[0].depth);
	moved0.point.y -= (moved0.normal.y * contacts[0].depth);
	moved0.point.z -= (moved0.normal.z * contacts[0].depth);
	moved0.distance = vDot(&moved0.point, &moved0.normal);
	moved1 = contacts[1].plane;
	moved1.point.x -= (moved1.normal.x * contacts[1].depth);
	moved1.point.y -= (moved1.normal.y * contacts[1].depth);
	moved1.point.z -= (moved1.normal.z * contacts[1].depth);
	moved1.distance = vDot(&moved1.point, &moved1.normal);
	IntersectPlanes((float *)&movedLine, (float *)&moved0, (float *)&moved1);
	moved2 = contacts[2].plane;
	moved2.point.x -= (moved2.normal.x * contacts[2].depth);
	moved2.point.y -= (moved2.normal.y * contacts[2].depth);
	moved2.point.z -= (moved2.normal.z * contacts[2].depth);
	moved2.distance = vDot(&moved2.point, &moved2.normal);
	// IntersectLinePlane reads the start and direction of the line and the
	// plane's first 0x20 bytes, which these types share.
	if (!IntersectLinePlane((float *)&p1, (float *)&line01, (float *)&contacts[2].plane)
		|| !IntersectLinePlane((float *)&p2, (float *)&movedLine, (float *)&moved2)) {
		DistanceBetweenLines((float *)&p1, (float *)&p2, (float *)&line01, (float *)&movedLine);
	}
	out->x = p1.x - p2.x;
	out->y = p1.y - p2.y;
	out->z = p1.z - p2.z;
}

// Address: 0x000836A0
// Status: matching
BOOL CPlayer::IsOnHalfpipe() {
	if (this->surfaceFlags & 0x80) {
		if (this->angleFromUp < 0x1555 && this->IsTurnOverLimit()) {
			return FALSE;
		}
		if (this->speedForwards > 1.1574074f || this->angleFromUp > 0x1555) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x000836F0
// Status: matching
// Quality: stand-in (the angles copied through pointer arithmetic across int members)
// Resets the player's state and places it at the start given by member.
// The angles are copied in a loop over the three ints (unrolled by the
// compiler): as six assignments, lea edi, [esi+0xCA4] is scheduled six
// instructions early.
void CPlayer::ResetAtStart(SomePerPlayerObjMember * member, BOOL victoryDance) {
	int i;
	this->ClearOverlayState();
	this->willPlayVictoryDance = victoryDance;
	for (i = 0; i < 18; i++) {
		this->stickMagnitudeHistory[i] = 0;
		this->stickAngleHistory[i] = 0;
	}
	this->animationLocked = 0;
	this->requestedAnimation = 0;
	this->currentAnimation = 0;
	this->eventAnimation = 0;
	this->invulnerableTimer = 0;
	this->flashTimer = 0;
	this->braking = 0;
	this->brakeAnimationActive_MAYBE = 0;
	this->turningAround_MAYBE = 0;
	this->deceleration = 0.0f;
	this->sliding = 0;
	this->skateLean = 0;
	this->stickReleased = 0;
	this->introStarted_MAYBE = 0;
	this->speedForwards = member->startSpeed;
	this->someSpeed = 0.0f;
	this->startFlags_MAYBE = member->startFlags_MAYBE;
	this->position.x = member->startPosMaybe.x;
	this->position.y = member->startPosMaybe.y;
	this->position.z = member->startPosMaybe.z;
	for (i = 0; i < 3; i++) {
		(&this->angleX)[i] = (&member->startAngleX)[i];
		(&this->someAngleYZ)[i] = (&member->startAngleX)[i];
	}
	this->movementState = member->movementState;
	this->triangleMove.x = 0.0f;
	this->triangleMove.y = 0.0f;
	this->triangleMove.z = 0.0f;
	this->triangleTurn = 0;
	this->triangleOffset.x = 0;
	this->triangleOffset.y = 0;
	this->triangleOffset.z = 0;
	this->stagePushX = 0;
	this->stagePushY = 0;
	this->stagePushZ = 0;
	this->lastPosition = this->position;
	this->moveVector.x = 0.0f;
	this->moveVector.y = 0.0f;
	this->moveVector.z = 0.0f;
	this->moveLength = 0.0f;
	this->groundY = this->position.y;
	this->wallOnNegativeX = 0;
	this->verticalGrind = 0;
	this->grindYaw = 0;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	TransformVertex(&this->bodyPoints[0].x, &this->somePlayerFile1[3].x);
	TransformVertex(&this->bodyPoints[1].x, &this->somePlayerFile1[4].x);
	TransformVertex(&this->bodyPoints[2].x, &this->somePlayerFile1[5].x);
	TransformVertex(&this->bodyPoints[3].x, &this->somePlayerFile1[6].x);
	TransformVertex(&this->bodyPoints[4].x, &this->somePlayerFile1[7].x);
	PopMatrix();
	this->hasSprayCan = 0;
	this->sprayCanFrames = 0;
	this->sprayTarget.x = 0;
	this->sprayTarget.y = 0;
	this->sprayTarget.z = 0;
	this->sprayDelay = 0;
	this->tagMenuShown = 0;
	this->graffitiCamPos.x = 0.0f;
	this->graffitiCamPos.y = 0.0f;
	this->graffitiCamPos.z = 0.0f;
	this->onExcludedTag = 0;
	this->comboScore = 0;
	this->comboCount = 0;
	this->bumped = 0;
	this->bumpAnimation = 0;
	this->copHoldTimer = 0;
	this->blendWeight = 1.0f;
	this->blendPhase = 0;
	this->blendFromFrame = 0;
	this->blendProgress = 0;
	this->fastSkateBlend = 0.0f;
	this->slopeBlend = 0.0f;
	this->animationDone = 0;
	this->boostPoseWeight = 0.0f;
	this->animationSpeed = 0.0f;
	this->poseAnimation = 0;
	this->animationProgress = 0;
	this->pathStep = 2.0f;
	this->pathLookahead = 4.0f;
	this->drawOffset.x = 0.0f;
	this->drawOffset.y = 0.0f;
	this->drawOffset.z = 0.0f;
	this->sprayPlaying = 0;
	this->sprayingBigTag_MAYBE = 0;
	this->sprayWeight = 0.0f;
	this->sprayFrame = 0.0f;
	this->sprayAnimation = 0;
	this->tagOutline = 0;
	this->layersDisabled = 0;
	this->layerAnimation = 0;
	this->layerFramesLeft = 0;
	this->layerFrame = 0.0f;
	this->layerWeight = 0.0f;
	this->holdLayerWeight = 0.0f;
	this->holdLayerFrame = 0.0f;
	this->actionAnimation = 0;
	this->actionFramesLeft = 0;
	this->sprayTagId = -1;
	this->markOverlayId = -1;
	this->outlineTagId = -1;
	this->actionFrame = 0.0f;
	this->actionWeight = 0.0f;
	this->carryAnimation = 0;
	this->carryFrame = 0;
	this->autoBoostDelay = 0;
	this->lockOnFrames = 0;
	this->sprayHoldFrames = 0;
	this->sprayHeldLong = 0;
	this->autoskateSpraying_MAYBE = 0;
	this->autoskateNoTag_MAYBE = 0;
	this->itemDelay = 0;
	this->autoskateSprayHeld_MAYBE = 0;
	this->comboList = 0;
	this->comboIndex = 0;
	this->modelColour = 0xFFFFFFFF;
	this->streakIntensity_MAYBE = 0.0f;
	this->cameraMode = CAMMODE_DEFAULT;
	this->cameraBehind_MAYBE = 1;
	this->boostTimer = 0;
	this->boostTargetPoint = -1;
	this->boostEnded = 0;
	this->mirrored = 0;
	this->modelVisible = 0;
	this->animationFrame = 0.0f;
	memset(&this->groundPlane, 0, sizeof(this->groundPlane));
	memset(&this->surfacePlane, 0, sizeof(this->surfacePlane));
	this->airTrickPlaying_MAYBE = 0;
	this->modelIndex = 0;
	this->partModels[0] = 1;
	this->partModels[1] = 5;
	this->partModels[2] = 9;
	this->stickLean = 0.0f;
	this->slopeAngle = NULL;
	this->dashTimer = 0;
	this->dashCooldown = 0;
	this->surfaceFlags = 0;
	this->slideSlopeAngle = 0;
	this->idleTimer = 0;
	this->angleFromUp = 0;
	this->stickFlicked = 0;
	this->groundObjectId = 0;
	this->groundObjectHeld_MAYBE = 0;
	this->hitRecoverFrames = 0;
	this->downHeading = 0;
	this->stageAttribute = 0;
	this->onGround = 0;
	this->groundAttribute = 0;
	this->groundPoint.x = 0.0f;
	this->groundPoint.y = 0.0f;
	this->groundPoint.z = 0.0f;
	this->airTop = 0.0f;
	this->jumpHeld = 0;
	this->airPhase = 0;
	this->airState = 0;
	this->airStartY = 0.0f;
	this->airFrames = 0;
	this->airAnim = 0;
	this->railSearchY_MAYBE = 0.0f;
	this->riseStep = 0.0f;
	this->fallStep = 0.0f;
	this->pitch = 0;
	this->airTrickFlag_MAYBE = 0;
	this->trickIndex = 0;
	this->airTrickCount_MAYBE = 0;
	this->airTrickQueued_MAYBE = 0;
	this->riseFrames = 0;
	this->phaseFrame = 0;
	this->consecutiveAirTricks_MAYBE = 0;
	this->airComboTimer = 0;
	this->minAirComboTime_MAYBE = 0;
	this->maxAirComboTime_MAYBE = 0;
	this->railFound = 0;
	this->railObjectId = 0;
	this->railSegment = 0;
	this->railT = 0.0f;
	this->railForward = 0;
	this->grindTrickFrames_MAYBE = 0;
	this->skipRailSearch_MAYBE = 0;
	this->railSearchFrames_MAYBE = 0;
	this->steerFactor = 0.0f;
	this->grindComboStep = 1;
	this->grindComboSide = 0;
	this->railMirrored_MAYBE = 0;
	this->railPoint.x = 0.0f;
	this->railPoint.y = 0.0f;
	this->railPoint.z = 0.0f;
	this->grindMaskFlag_MAYBE = 0;
	this->stageMaskFlag_MAYBE = 0;
	this->trickWindowOpen_MAYBE = 0;
	this->grindBraking = 0;
	this->grindComboTimer = 0;
	this->trickWindowStart = 0;
	this->trickWindowEnd = 0;
	this->trickWindowTimeout = 0;
	this->trickBoostFrames = 0;
	this->trickBoostStep = 0.0f;
	this->railPath = 0;
	this->railObjectPath = 0;
	this->railSide = 0;
	this->railFlags = 0;
	this->wallrideTimer = 0;
	this->savedPitch = 0;
	this->lastWallPlane = 0;
	memset(&this->wallPlane_MAYBE, 0, sizeof(this->wallPlane_MAYBE));
	this->surfaceAttribute = 0;
	this->contactRatio = 0;
	this->handplantHeld = 0;
	this->halfpipeSkating_MAYBE = 0;
	this->handplantPhase = 0;
	this->handplantFrames = 0;
	this->handplantAngleY = 0;
	this->railSpeed_MAYBE = 0;
	this->railBaseSpeed_MAYBE = 0;
	this->halfpipeFrame_MAYBE = 0;
	this->halfpipeMinSpeed_MAYBE = 0.0f;
	this->halfpipeTurn_MAYBE.x = 0.0f;
	this->halfpipeTurn_MAYBE.y = 0.0f;
	this->halfpipeTurn_MAYBE.z = 0.0f;
	this->wallHeading = 0;
	this->airTurnBlend = 0.0f;
	this->wallQueryOn = 0;
	this->wallFound = 0;
	this->wallObjectId = 0;
	this->wallSegment = 0;
	this->wallT = 0.0f;
	this->wallForward = 0;
	this->wallPoint.x = 0.0f;
	this->wallPoint.y = 0.0f;
	this->wallPoint.z = 0.0f;
	this->wallPath = 0;
	this->wallObjectPath = 0;
	this->vsItemPicture = 0;
	this->powerupTimer = 0;
	this->throwCooldown = 0;
	this->throwPending = 0;
	this->projectileType = 0;
	this->ballMode = 0;
	this->projectileTarget = -1;
	this->throwsBall = 0;
	this->throwDirection.x = 0.0f;
	this->throwDirection.y = 0.0f;
	this->throwDirection.z = 0.0f;
	this->throwWaitsForAnimation = 0;
	this->throwAnimation = 0;
	this->throwTimer = 0;
	this->opacity = 1.0f;
	this->ballHoldFrames = 0;
	this->invincible = FALSE;
	this->invisible = FALSE;
	this->contactAngle = 0;
	this->contactFlag_MAYBE = 0;
	this->contactTimer_MAYBE = 0;
	this->ramTimer = 0;
	this->tiredTimer = 0;
	this->ramSpeed = 0.0f;
	this->dropFrames = 0.0f;
	this->dropFade_MAYBE = 0.0f;
	this->lockOnTimer_MAYBE = 0;
	this->lockOnHoldFrames_MAYBE = 0;
	this->lockOnTurn_MAYBE = 0;
	this->lockOnTagValue_MAYBE = 0;
	this->lockedOn_MAYBE = 0;
	this->lockOnPointId = -1;
	this->lockonCamPos.x = 0.0f;
	this->lockonCamPos.y = 0.0f;
	this->lockonCamPos.z = 0.0f;
	this->targeted = 0;
	for (i = 0; i < 3; i++) {
		this->holdSlots[i] = 0;
		this->holdPositions[i].x = 0.0f;
		this->holdPositions[i].y = 0.0f;
		this->holdPositions[i].z = 0.0f;
	}
	this->animationFlags = 0;
	this->animationLocked = 0;
	this->stageQueryRadius = 20.0f;
	memset(&this->stageQuery, 0, sizeof(this->stageQuery));
	this->exitNameShown = 0;
	this->exitNameFrames_MAYBE = 0;
	this->wrongWayFrames = 0;
	this->racePlaneNormal.x = 0.0f;
	this->racePlaneNormal.y = 0.0f;
	this->racePlaneNormal.z = 0.0f;
	this->introRequested_MAYBE = 0;
	this->introStarted_MAYBE = 0;
	this->talking = 0;
	this->talkCharacter = 0;
	this->talkPrompt = 0;
	this->otherAngle = 0;
	this->resetActionCounters();
	this->eventAnimation = 0;
	this->eventPose = 0;
	this->eventFrame = 0;
	this->transitionSeconds = 0.0f;
	this->transitionWeight = 0.0f;
	this->replacementModels[0] = NULL;
	this->replacementModels[1] = NULL;
	this->replacementModels[2] = NULL;
	this->eventModel0 = -1;
	this->eventModel1 = -1;
	this->eventModel2 = -1;
	this->StopLoopSounds();
}

// Address: 0x00083F50
// Status: matching
// Quality: stand-in (the angles copied through pointer arithmetic across int members)
// The some* angles are copied in a loop over the three ints (unrolled by the
// compiler): written as three assignments, a struct copy or an inline helper,
// pop edi is scheduled before the stores instead of after them.
// Places the player at position with the rotation angles.
void CPlayer::PlaceAt(D3DVECTOR * position, int * angles, float speed, float stickLean) {
	this->speedForwards = speed;
	this->someSpeed = 0.0f;
	this->stickLean = stickLean;
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&position->x);
	RotateX(angles[0]);
	RotateY(angles[1]);
	RotateZ(angles[2]);
	TransformVertex(&this->position.x, NULL);
	MatrixAngles(&this->angleX);
	PopMatrix();
	for (int i = 0; i < 3; i++) {
		(&this->someAngleYZ)[i] = (&this->angleX)[i];
	}
	this->animationSpeed = 1.0f;
}

// Address: 0x0007EA00
// Status: matching
void CPlayer::Exec1Event() {
	// A cutscene's character is posed every tick by the step of the tick: the pose the scene gives (SetEventPose, at
	// the scene's own frame each time the scene runs) or the animation it asks for; the frame count is the 60 Hz frames'
	PlayerTickBegin();
	if (this->movementState == MOVESTATE_EVENT && !NetGhostIs(this)) {
		this->requestedAnimation = this->eventAnimation;
		// UpdatePose takes the move from where the tick started (Exec0Default does not run in a scene). The scene may
		// place the character once a 60 Hz frame or every tick: the move is taken over the whole frame, which is right
		// for both, and every tick of the frame is given its share of it
		PlayerTickState * tick = PlayerTickOf(this);
		if (g_playerStep == 1.0f) {
			tick->tickFrom = this->lastPosition;
		} else {
			if (g_playerFrame) {
				vDiff(&tick->eventMove, &this->position, &this->lastPosition);
			}
			tick->tickFrom.x = this->position.x - tick->eventMove.x * g_playerStep;
			tick->tickFrom.y = this->position.y - tick->eventMove.y * g_playerStep;
			tick->tickFrom.z = this->position.z - tick->eventMove.z * g_playerStep;
		}
		this->UpdatePose();
		if (g_playerFrame) {
			this->lastPosition = this->position;
		}
		if (this->eventModel0 != -1) {
			this->partModels[0] = this->eventModel0;
		}
		if (this->eventModel1 != -1) {
			this->partModels[1] = this->eventModel1;
		}
		if (this->eventModel2 != -1) {
			this->partModels[2] = this->eventModel2;
		}
		this->Blink();
		if (g_playerFrame) {
			this->frameCounter++;
		}
	}
}

// Address: 0x0007EA80
// Status: matching
// Sets the colour of every material of a model tree: the low 24 bits from
// colour, the top byte kept from each material. this is passed on but not
// used.
void CPlayer::SetModelColour(ModelNode * node, DWORD colour) {
	for (; node != NULL; node = node->sibling) {
		ModelMaterial * material = node->parts;
		for (UINT i = 0; i < node->partCount; i++, material++) {
			DWORD current;
			g_pMGameGLInterface->GetMaterialPart(material->texture, 1, &current);
			colour = ((current ^ colour) & 0xFFFFFF) ^ current;
			g_pMGameGLInterface->SetMaterialPart(material->texture, 1, colour);
		}
		this->SetModelColour(node->child, colour);
	}
}

// Address: 0x0007EB10
// Status: matching
// Hands the player's up direction and position to the mission manager child
// 0xE8.
void CPlayer::CreateUpEffect() {
	float up[3];
	D3DVECTOR dir;
	up[0] = 0.0f;
	up[1] = 1.0f;
	up[2] = 0.0f;
	PushIdentityMatrix();
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	TransformNormal((float *)&dir, up);
	PopMatrix();
	CEffectManager * child = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
	if (child != NULL) {
		child->CreateEffect(1, &this->position, &dir);
	}
}

// Address: 0x0007EB90
// Status: matching
void CPlayer::SetCameraFade_MAYBE(UINT colour, float step) {
	PlayerCamera * cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
	if (cam != NULL) {
		cam->SetFade_MAYBE(colour, step);
	}
}

// Address: 0x0007EBB0
// Status: matching
UINT CPlayer::ParentNodeFlags() {
	return ((CPlayerInput *)this->getParentAction())->nodeFlags;
}

// Address: 0x0007EBC0
// Status: matching
// Pitch of a direction.
inline int CPlayer::Pitch(D3DVECTOR * v) {
	return -ATan(-v->z, v->y);
}

// Address: 0x0007EBE0
// Status: matching
inline int CPlayer::Roll(D3DVECTOR * v) {
	return ATan(-v->x, FSqrt(v->z * v->z + v->y * v->y));
}

// Address: 0x0007EC20
// Status: matching
// Slope angle of the plane with the normal at angle: intersects the vertical
// line at (Sin(angle), 0, Cos(angle)) with the plane through the origin.
int CPlayer::SlopeAngle(int angle, D3DVECTOR * normal) {
	D3DVECTOR hit;
	CollisionPlane plane;
	SlopeLine line;
	line.start.x = Sin(angle);
	line.start.y = 0.0f;
	line.start.z = Cos(angle);
	line.direction.x = 0.0f;
	line.direction.y = 1.0f;
	line.direction.z = 0.0f;
	plane.point.x = 0.0f;
	plane.point.y = 0.0f;
	plane.point.z = 0.0f;
	plane.normal = *normal;
	plane.distance = 0.0f;
	if (IntersectLinePlane((float *)&hit, (float *)&line, (float *)&plane)) {
		float horizontal = FSqrt(hit.x * hit.x + hit.z * hit.z);
		return ATan(hit.y, horizontal);
	}
	return 0x4000;
}

// Address: 0x0007ECF0
// Status: matching
int CPlayer::AngleFromUp(D3DVECTOR * v) {
	return ATan(FSqrt(v->z * v->z + v->x * v->x), v->y);
}

// Address: 0x0007ED30
// Status: matching
// Heading of the down direction of a rotation (X then Z); the Y angle when
// that direction is vertical.
int CPlayer::DownHeading(int * angles) {
	float down[3];
	float dir[3];
	down[0] = 0.0f;
	down[1] = -1.0f;
	down[2] = 0.0f;
	PushIdentityMatrix();
	RotateX(angles[0]);
	RotateZ(angles[2]);
	TransposeMatrix();
	TransformNormal(dir, down);
	PopMatrix();
	if (dir[0] == 0.0f && dir[2] == 0.0f) {
		return angles[1];
	}
	return ATan(dir[0], dir[2]);
}

// Address: 0x0007EDC0
// Status: matching
// Point index of a path of count points; before the start and past the end
// the path is extended by 100 per step along its first or last segment of at
// least 0.1.
void CPlayer::PathPointIndex(D3DVECTOR * out, GrindPathNode * points, int index, int count) {
	D3DVECTOR d;
	if (index < 0) {
		GrindPathNode * next = points + 1;
		do {
			vDiff(&d, &points->pos, &next->pos);
			next++;
		} while (vNorm(&d) < 0.1f);
		vNormalized(&d, &d);
		VSCALE(d, (float)-index * 100.0f);
		vSum(out, &points->pos, &d);
		return;
	}
	if (index >= count) {
		GrindPathNode * last = &points[count - 1];
		GrindPathNode * prev = &points[count - 2];
		do {
			vDiff(&d, &last->pos, &prev->pos);
			prev--;
		} while (vNorm(&d) < 0.1f);
		vNormalized(&d, &d);
		VSCALE(d, (float)(index - count + 1) * 100.0f);
		vSum(out, &last->pos, &d);
		return;
	}
	*out = points[index].pos;
}

// Address: 0x0007EF10
// Status: matching
void CPlayer::PathNormalIndex(D3DVECTOR * out, GrindPathNode * points, int index, int count) {
	if (index < 0) {
		*out = points[0].normal;
	} else if (index >= count) {
		*out = points[count - 1].normal;
	} else {
		*out = points[index].normal;
	}
}

// Address: 0x0007EF60
// Status: matching
inline int CPlayer::Yaw(D3DVECTOR * v) {
	return ATan(v->x, v->z);
}

// Address: 0x0007EF80
// Status: matching
inline int CPlayer::Elevation(D3DVECTOR * v) {
	return ATan(v->y, FSqrt(v->z * v->z + v->x * v->x));
}

// Address: 0x0007EFC0
// Status: matching
// Heading from the point of the plane to its projection of the point one unit
// ahead of the origin along the player's heading.
int CPlayer::HeadingOnPlane(CollisionPlane * plane) {
	D3DVECTOR p;
	D3DVECTOR out;
	p.x = plane->point.x - Sin(this->angleY);
	p.y = plane->point.y;
	p.z = plane->point.z - Cos(this->angleY);
	DistanceToPlane((float *)&out, (float *)&p, (float *)plane);
	return ATan(plane->point.x - out.x, plane->point.z - out.z);
}

// Address: 0x0007F030
// Status: matching
// Whether two planes are nearly parallel and one of three points lies within
// 0.1 of the first.
BOOL CPlayer::IsSamePlane(CollisionPlane * a, CollisionPlane * b, D3DVECTOR * points) {
	if (vDot(&a->normal, &b->normal) < 0.985f) {
		return FALSE;
	}
	for (UINT i = 0; i < 3; i++) {
		if (DistanceToPlane(NULL, (float *)&points[i], (float *)a) < 0.1f) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x0007F0A0
// Status: matching
// Whether no point lies more than 0.01 in front of the plane.
BOOL CPlayer::AllBehindPlane(CollisionPlane * plane, D3DVECTOR * points, UINT count) {
	for (UINT i = 0; i < count; i++) {
		D3DVECTOR d;
		vDiff(&d, &points[i], &plane->point);
		if (vDot(&plane->normal, &d) > 0.01f) {
			return FALSE;
		}
	}
	return TRUE;
}

// Address: 0x0007F110
// Status: matching
void CPlayer::ContactPush(D3DVECTOR * out, CollisionContact * contact) {
	out->x = contact->plane.normal.x * contact->depth;
	out->y = contact->plane.normal.y * contact->depth;
	out->z = contact->plane.normal.z * contact->depth;
}

// Address: 0x0007F140
// Status: matching
// The depth products in parentheses give the original's schedule: push ebp
// and the vDot argument leas of each moved plane go into the x component.
// Without them VC7 issues the x component without filling and they land one
// component later (family 6, product casts). Same in PushOut3.
// Push-out vector of two contacts: half the sum of their pushes when the
// normals are within 30 degrees, else from the intersection of the two
// contact planes moved by their depths.
void CPlayer::PushOut2(D3DVECTOR * out, CollisionContact * contacts) {
	if (FAbs(vDot(&contacts[0].plane.normal, &contacts[1].plane.normal)) > 0.866f
		&& contacts[0].depth != 0.0f && contacts[1].depth != 0.0f) {
		out->x = (contacts[1].depth * contacts[1].plane.normal.x + contacts[0].depth * contacts[0].plane.normal.x) * 0.5f;
		out->y = (contacts[1].plane.normal.y * contacts[1].depth + contacts[0].plane.normal.y * contacts[0].depth) * 0.5f;
		out->z = (contacts[1].plane.normal.z * contacts[1].depth + contacts[0].plane.normal.z * contacts[0].depth) * 0.5f;
		return;
	}
	CollisionPlane moved1;
	CollisionPlane moved2;
	PlaneLine line1;
	PlaneLine line2;
	D3DVECTOR p1;
	D3DVECTOR p2;
	moved1 = contacts[0].plane;
	moved1.point.x -= (moved1.normal.x * contacts[0].depth);
	moved1.point.y -= (moved1.normal.y * contacts[0].depth);
	moved1.point.z -= (moved1.normal.z * contacts[0].depth);
	moved1.distance = vDot(&moved1.point, &moved1.normal);
	moved2 = contacts[1].plane;
	moved2.point.x -= (moved2.normal.x * contacts[1].depth);
	moved2.point.y -= (moved2.normal.y * contacts[1].depth);
	moved2.point.z -= (moved2.normal.z * contacts[1].depth);
	moved2.distance = vDot(&moved2.point, &moved2.normal);
	IntersectPlanes((float *)&line1, (float *)&contacts[0].plane, (float *)&contacts[1].plane);
	IntersectPlanes((float *)&line2, (float *)&moved1, (float *)&moved2);
	DistanceBetweenLines((float *)&p1, (float *)&p2, (float *)&line1, (float *)&line2);
	out->x = p1.x - p2.x;
	out->y = p1.y - p2.y;
	out->z = p1.z - p2.z;
}

// Address: 0x0007F340
// Status: matching
// The if/else with the zero case last gives the original's test (jbe) and
// frame. The sum is cleared with vZero (the original stores edx, the zero of
// the count test, and loads sum.y back onto the FPU; float zeros or memset
// give fld 0.0 or a second zero register), and copied to out per
// component (sum.x and sum.y stay on the FPU). The y product in parentheses
// makes the remainder loop load depth before normal.y as
// the original does: VC7 orders commutative operands by tree weight, not by
// source order (docs/compiler.md, commutative operand order).
// Sum of the pushes (normal times depth) of count contacts.
void CPlayer::SumPushes(D3DVECTOR * out, CollisionContact * contacts, UINT count) {
	if (count > 0) {
		D3DVECTOR sum;
		vZero(&sum);
		for (UINT i = 0; i < count; i++) {
			sum.x += contacts[i].plane.normal.x * contacts[i].depth;
			sum.y += (contacts[i].plane.normal.y * contacts[i].depth);
			sum.z += contacts[i].plane.normal.z * contacts[i].depth;
		}
		out->x = sum.x;
		out->y = sum.y;
		out->z = sum.z;
	} else {
		out->x = 0.0f;
		out->y = 0.0f;
		out->z = 0.0f;
	}
}

// Address: 0x0007F4E0
// Status: matching
BOOL CPlayer::MoveStateInSomeRange() {
	if (this->movementState >= 24 && this->movementState <= 25) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0007F500
// Status: matching
inline BOOL CPlayer::movementStateInSomeRange() {
	if (this->movementState >= MOVESTATE_VICTORY && this->movementState <= MOVESTATE_UNKNOWN) {
		return FALSE;
	}
	return TRUE;
}

// Address: 0x0007F520
// Status: matching
BOOL CPlayer::StateInSomeRange() {
	CPlayerInput * state = (CPlayerInput *)this->getParentAction();
	if (state->state >= 3 && state->state <= 5) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0007F540
// Status: matching
BOOL CPlayer::HasControllerInRange() {
	CPlayerInput * state = (CPlayerInput *)this->getParentAction();
	if (state->state >= 3 && state->state <= 5 && state->controller != -1) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0007F570
// Status: matching
BOOL CPlayer::parentStateIsFour() {
	return ((CPlayerInput *)this->getParentAction())->state == 4;
}

// Address: 0x0007F590
// Status: matching
BOOL CPlayer::ParentStateIsThree() {
	return ((CPlayerInput *)this->getParentAction())->state == 3;
}

// Address: 0x0007F5B0
// Status: matching
// Direction class of target as seen from the player at from: 3 or 7 (behind
// or ahead) when moving faster than 1.3888888, else 4 or 5 (side) or 6 or 2
// (front or back) by the larger component in the player's frame.
int CPlayer::DirectionClass(D3DVECTOR * from, D3DVECTOR * target) {
	D3DVECTOR local;
	float forward[3];
	D3DVECTOR d;
	D3DVECTOR dir;
	vDiff(&d, target, from);
	forward[0] = 0.0f;
	forward[1] = 0.0f;
	forward[2] = 1.0f;
	PushIdentityMatrix();
	RotateX(this->angleX);
	RotateZ(this->angleZ);
	RotateY(this->angleY);
	TransformNormal((float *)&dir, forward);
	InverseMatrix();
	TransformVertex((float *)&local, (float *)&d);
	PopMatrix();
	if (FAbs(this->speedForwards) > 1.3888888f) {
		if (vDot(&dir, &d) < 0.0f) {
			return 3;
		}
		return 7;
	}
	if (FAbs(local.x) > FAbs(local.z)) {
		if (local.x > 0.0f) {
			return 4;
		}
		return 5;
	}
	if (local.z > 0.0f) {
		return 6;
	}
	return 2;
}

// Address: 0x0007F6F0
// Status: matching
// DirectionClass with the player's heading and the pitch angleX.
int CPlayer::TargetDirectionClass(D3DVECTOR * from, D3DVECTOR * target, int angleX) {
	D3DVECTOR local;
	float forward[3];
	D3DVECTOR d;
	D3DVECTOR dir;
	vDiff(&d, target, from);
	forward[0] = 0.0f;
	forward[1] = 0.0f;
	forward[2] = 1.0f;
	PushIdentityMatrix();
	RotateY(this->angleY);
	RotateX(angleX);
	TransformNormal((float *)&dir, forward);
	InverseMatrix();
	TransformVertex((float *)&local, (float *)&d);
	PopMatrix();
	if (FAbs(this->speedForwards) > 1.3888888f) {
		if (vDot(&dir, &d) < 0.0f) {
			return 3;
		}
		return 7;
	}
	if (FAbs(local.x) > FAbs(local.z)) {
		if (local.x > 0.0f) {
			return 4;
		}
		return 5;
	}
	if (local.z > 0.0f) {
		return 6;
	}
	return 2;
}

// Address: 0x0007F820
// Status: matching
inline float CPlayer::StickMagnitude() {
	CPlayerInput * state = (CPlayerInput *)this->getParentAction();
	if (this->ramTimer <= 0 && this->tiredTimer <= 0) {
		return state->stickMagnitude;
	}
	return 1.0f;
}

// Address: 0x0007F850
// Status: matching
inline UINT CPlayer::StickAngle() {
	CPlayerInput * state = (CPlayerInput *)this->getParentAction();
	if (this->ramTimer <= 0 && this->tiredTimer <= 0) {
		return state->stickAngle;
	}
	return this->angleY;
}

// Address: 0x0007F880
// Status: matching
inline UINT CPlayer::getInputMask_MAYBE() {
	CPlayerInput * state = (CPlayerInput *)this->getParentAction();
	if (this->ramTimer <= 0 && this->tiredTimer <= 0) {
		return PlayerTickMask(this, state->someButtonOrStateMask);
	}
	return 0;
}

// Address: 0x0007F8B0
// Status: matching
// Moves stickLean by 0.10040161 per call toward the stick direction (limit
// at most 1), or back toward 0 when the stick is within 455 of the centre.
void CPlayer::SmoothStick(int stick, float limit) {
	if (limit > 1.0f) {
		limit = 1.0f;
	}
	if (stick > 455) {
		this->stickLean += 0.10040161f * g_playerStep;
		if (this->stickLean >= limit) {
			this->stickLean = limit;
		}
	} else if (stick < -455) {
		this->stickLean -= 0.10040161f * g_playerStep;
		limit = -limit;
		if (this->stickLean <= limit) {
			this->stickLean = limit;
		}
	} else if (this->stickLean > 0.0f) {
		this->stickLean -= 0.10040161f * g_playerStep;
		if (this->stickLean < 0.0f) {
			this->stickLean = 0.0f;
		}
	} else if (this->stickLean < 0.0f) {
		this->stickLean += 0.10040161f * g_playerStep;
		if (this->stickLean > 0.0f) {
			this->stickLean = 0.0f;
		}
	} else {
		this->stickLean = 0.0f;
	}
}

// Address: 0x0007F9B0
// Status: matching
// The seed is advanced by a factor of 0x103; the result also mixes in the
// bits of speedForwards and the frame counter.
UINT CPlayer::playerRNG(UINT maxNonInclusive) {
	UINT value = *(UINT *)&this->speedForwards + this->frameCounter + this->randomSeed;
	this->randomSeed *= 0x103;
	return value % maxNonInclusive;
}

// Address: 0x0007F9E0
// Status: matching
BOOL CPlayer::IsTurnOverLimit() {
	if (this->hitRecoverFrames == 0 && this->stickMagnitudeHistory[0] > 0.0f) {
		int d = ABS(AngleDiff(this->angleY, this->stickAngleHistory[0]));
		if (d > this->stats->move[this->invincible].angleLimit) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x0007FA70
// Status: matching
void CPlayer::setTwoArrayMembers() {
	for (int i = 1; i < 18; i++) {
		this->stickMagnitudeHistory[i] = this->stickMagnitudeHistory[0];
		this->stickAngleHistory[i] = this->stickAngleHistory[0];
	}
}

// Address: 0x0007FAA0
// Status: matching
BOOL CPlayer::IsActionButtonHeld_MAYBE() {
	CPlayerInput * state = (CPlayerInput *)this->getParentAction();
	UINT mask;
	if (this->ramTimer <= 0 && this->tiredTimer <= 0) {
		mask = PlayerTickMask(this, state->someButtonOrStateMask);
	} else {
		mask = 0;
	}
	if (mask & 0x200000) {
		state = (CPlayerInput *)this->getParentAction();
		if (state->state < 3 || state->state > 5) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x0007FAF0
// Status: matching
void CPlayer::UpdateStickReleased() {
	if (this->stickMagnitudeHistory[0] == 0.0f) {
		this->stickReleased = 1;
	}
}

// Address: 0x0007FB10
// Status: matching
BOOL CPlayer::IsStickRealigned_MAYBE() {
	if (ABS(AngleDiff(this->angleY, this->stickAngleHistory[0])) < 0x2AAA && this->stickReleased != 0) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0007FB80
// Status: matching
BOOL CPlayer::LeanToStick() {
	BOOL result = FALSE;
	int d = AngleDiff(this->angleY, this->stickAngleHistory[0]);
	if (d <= -0x2AAA && ABS(d) >= -this->stats->move[this->invincible].angleLimit) {
		this->skateLean += 0.1f * g_playerStep;
		if (this->skateLean > 1.0f) {
			this->skateLean = 1.0f;
		}
		result = TRUE;
	}
	if (d >= 0x2AAA && ABS(d) <= this->stats->move[this->invincible].angleLimit) {
		this->skateLean -= 0.1f * g_playerStep;
		if (this->skateLean < -1.0f) {
			this->skateLean = -1.0f;
		}
		return TRUE;
	}
	return result;
}

// Address: 0x0007FC60
// Status: matching
void CPlayer::subtractCans(UINT count) {
	this->cans -= count;
	if (this->cans < 0) {
		this->cans = 0;
	}
}

// Address: 0x0007FC90
// Status: matching
BOOL CPlayer::cansGreaterOrEqual(int n) {
	if (((CPlayerInput *)this->getParentAction())->state == 4) {
		return TRUE;
	}
	return this->cans >= n;
}

// Address: 0x0007FCC0
// Status: matching
// Number of set entries of holdSlots[3].
inline int CPlayer::CountSetEntries() {
	int n = 0;
	if (this->holdSlots[0] != 0) {
		n = 1;
	}
	if (this->holdSlots[1] != 0) {
		n++;
	}
	if (this->holdSlots[2] != 0) {
		n++;
	}
	return n;
}

// Address: 0x0007FCF0
// Status: matching
void CPlayer::restoreStats(BOOL defaultStats) {
	if (defaultStats) {
		this->stats = &defaultStats_MAYBE;
		return;
	}
	this->stats = this->statsBack_MAYBE;
}

// Address: 0x0007FD20
// Status: matching
void CPlayer::ClearOverlayState() {
	PlayerCamera * cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
	if (this->tagOverlayShown != 0) {
		if (cam != NULL) {
			SetWindowParts(cam->textOverlayID_MAYBE, 0x1000000, FALSE);
		}
		this->tagOverlayShown = 0;
	}
	if (this->markOverlayShown != 0) {
		this->markOverlayShown = 0;
		if (cam != NULL) {
			UpdateWindowSprite(cam->textOverlayID_MAYBE, this->markOverlayId, NULL, 3);
		}
	}
}

// Address: 0x0007FDA0
// Status: matching
void CPlayer::resetActionCounters() {
	this->jumpCountDelay = 0;
	this->jumpCount = 0;
	this->grindRun = 0;
	this->grindLongest = 0;
	this->framesGrinded = 0;
	this->boosted = 0;
	this->boostDashCount_MAYBE = 0;
	this->turnCount_MAYBE = 0;
	this->wallrideCount = 0;
	this->verticalGrindRun = 0;
	this->verticalGrindLongest = 0;
	this->framesVerticalGrinded = 0;
	this->distanceTravelledWhileLockedOn = 0;
	this->lockDashed = 0;
	this->lockDashCount_MAYBE = 0;
	this->wasSliding_MAYBE = 0;
	this->shuffleCount_MAYBE = 0;
	this->grindBraked = 0;
	this->grindBrakeCount_MAYBE = 0;
	this->consecutiveGrindXTricks = 0;
	this->consecutiveGrindYTricks = 0;
	this->halfpipeAirCount = 0;
	this->maxAirSpeed = 0.0f;
	this->handplantCount_MAYBE = 0;
	this->backflipCount_MAYBE = 0;
	this->airXTricks = 0;
	this->airComboXTrickCount = 0;
	this->airYTricks = 0;
	this->airComboYTrickCount = 0;
	this->passedBall = 0;
	this->grindComboCount = 0;
	this->airTricks = 0;
	this->airComboCount = 0;
}

// Address: 0x0007FE70
// Status: matching
// Sets the cans, the stamina in percent of the maximum and the held item
// (0 clears it); a negative value leaves a quantity unchanged. Full stamina
// also clears the saved stamina of all 32 players.
void CPlayer::setQuantities(int cans, int staminaPercent, int item) {
	if (cans >= 0) {
		this->cans = cans;
		if (cans > this->cansMax) {
			this->cans = this->cansMax;
		}
		PlayerCamera * cam = (PlayerCamera *)g_lpActMan->GetAction(this->cameraActID);
		if (cam != NULL) {
			PlayerCamera::SetOverlaySprayCans(cam->textOverlayID_MAYBE, this->cans);
		}
	}
	if (staminaPercent >= 0) {
		this->stamina = this->staminaMax * staminaPercent / 100;
	}
	if (item >= 0) {
		if (item == 0) {
			this->heldItem = ITEM_NONE;
		} else {
			this->heldItem = item;
		}
	}
	if (staminaPercent == 100) {
		for (UINT i = 0; i < 32; i++) {
			g_lpActMan->SetGlobal((eGLOBAL)(i + eGLOBAL_SOMESTAMINA_BASE), (DWORD)-1);
		}
	}
}

// Address: 0x0007FF30
// Status: matching
void CPlayer::SaveStart() {
	this->startPosition = this->position;
	this->startAngles[0] = this->angleX;
	this->startAngles[1] = this->angleY;
	this->startAngles[2] = this->angleZ;
	this->startSection = this->racePathMember->section;
}

// Address: 0x0007FF90
// Status: matching
void CPlayer::EnterEvent() {
	this->movementState = MOVESTATE_EVENT;
	this->currentAnimation = 0;
}

// Address: 0x0007FFB0
// Status: matching
void CPlayer::SetEventPose(Motion * pose, float blendSeconds, float frame) {
	this->eventFrame = frame;
	this->eventAnimation = 0xC3;
	this->transitionSeconds = blendSeconds;
	if (blendSeconds > 0.0f) {
		this->transitionWeight = 0.0f;
	} else {
		this->transitionWeight = 1.0f;
	}
	this->eventPose = pose;
}

// Address: 0x00080010
// Status: matching
int CPlayer::HasAnimationFinished() {
	return this->animationDone;
}

// Address: 0x00080020
// Status: matching
SprayTagTimer::SprayTagTimer(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, UINT tag, DWORD * values)
	: CActBase(lpParent, ActID, ActFlag) {
	this->tagId = tag;
	this->framesLeft = 60;
	this->backTagState2_MAYBE = values[0];
	this->tagValue_MAYBE = values[1];
}

// Address: 0x00083FF0
// Status: matching
// SprayTagTimer::`scalar deleting destructor', generated with the vtable.

// Address: 0x00080070
// Status: matching
SprayTagTimer::~SprayTagTimer() {
}

// Address: 0x00080080
// Status: matching
void SprayTagTimer::Exec0Default() {
	if (--this->framesLeft == 0) {
		CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->tagId);
		if (tag != NULL) {
			tag->backTagState2_MAYBE = this->backTagState2_MAYBE;
			tag->tagValue_MAYBE = this->tagValue_MAYBE;
		}
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
	}
}

// Address: 0x00084010
// Status: matching
CPlayerHolder::CPlayerHolder(UINT charId, D3DVECTOR * position, int * angles, int unused) {
	this->stateID = eACTID_NOTINDEXED;
	this->record = (TalkCharRecord *)operator new(sizeof(TalkCharRecord));
	this->record->state = 0xD;
	this->record->startFlags_MAYBE = 0;
	this->record->speedAtStart = 0;
	PushIdentityMatrix();
	SetTranslateTransformedCoord((float *)position);
	RotateX(angles[0]);
	RotateY(angles[1]);
	RotateZ(angles[2]);
	TransformVertex((float *)&this->record->position, NULL);
	MatrixAngles(this->record->startAngles);
	PopMatrix();
	this->record->movementState = 0x1B;
	this->record->flags_MAYBE = 0;
	this->record->link_MAYBE = 0;
	this->record->extra_MAYBE = 0;
	for (UINT i = 4; i < 32; i++) {
		if (g_lpActMan->ActionIDAvail((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN))
			&& g_lpActMan->GetGlobal((eGLOBAL)(i + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER)) == 0) {
			this->stateID = (eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN);
			g_lpActMan->SetGlobal((eGLOBAL)(i + eGLOBAL_CHARID_ALSO_MAYBE), charId);
			g_lpActMan->SetGlobalPointer((eGLOBAL)(i + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), this->record);
			g_lpActMan->SetGlobal((eGLOBAL)(i + eGLOBAL_CONTROLLER_BASE), (DWORD)-1);
			g_lpActMan->SetGlobal((eGLOBAL)(i + eGLOBAL_ENDPOS), 0);
			g_lpActMan->SetGlobal((eGLOBAL)(i + 0xCD), 1);
			return;
		}
	}
}

// The scalar deleting destructor below expands this one. It is the first function compiled that stores the class's vtable,
// which is why the vtable lies ahead of the constants of CPlayer::Exec1Default.
CPlayerHolder::~CPlayerHolder() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(this->stateID);
	if (state != NULL) {
		state->SetDelete(state);
		state->SetDeleteChild(state->m_lpChild);
	}
	operator delete(this->record);
}

// Address: 0x00084160
// Status: matching
// CPlayerHolder::`scalar deleting destructor'.

// Address: 0x000841C0
// Status: matching
void CPlayerHolder::PlacePlayerAt(D3DVECTOR * position, int * angles, float speed, float stickLean) {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(this->stateID);
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			player->PlaceAt(position, angles, speed, stickLean);
		}
	}
}

// Address: 0x000800D0
// Status: matching
void CPlayerHolder::PlayAnimation(int animation) {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(this->stateID);
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			player->animationDone = 0;
			player->eventAnimation = animation;
		}
	}
}

// Address: 0x00080110
// Status: matching
void CPlayerHolder::SetPose(Motion * pose, float blendSeconds, float frame) {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(this->stateID);
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			player->SetEventPose(pose, blendSeconds, frame);
		}
	}
}

// Address: 0x00080150
// Status: matching
void CPlayerHolder::SetPartModels(int model0, int model1, int model2) {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(this->stateID);
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			player->eventModel0 = model0;
			player->eventModel1 = model1;
			player->eventModel2 = model2;
		}
	}
}

// Address: 0x000801A0
// Status: matching
void CPlayerHolder::SetReplacementModels(PlayerModel * model0, PlayerModel * model1, PlayerModel * model2) {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(this->stateID);
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			player->replacementModels[0] = model0;
			player->replacementModels[1] = model1;
			player->replacementModels[2] = model2;
		}
	}
}

// Address: 0x000801F0
// Status: matching
int CPlayerHolder::IsAnimationDone() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(this->stateID);
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			return player->animationDone;
		}
	}
	return 0;
}

// Address: 0x00080230
// Status: matching
// Rotation angles (X, Y, Z) of the current matrix.
void MatrixAngles(int * angles) {
	float up[3];
	float ahead[3];
	D3DVECTOR y;
	D3DVECTOR z;
	D3DVECTOR t;
	up[0] = 0.0f;
	up[1] = 1.0f;
	up[2] = 0.0f;
	TransformNormal((float *)&y, up);
	ahead[0] = 0.0f;
	ahead[1] = 0.0f;
	ahead[2] = 1.0f;
	TransformNormal((float *)&z, ahead);
	angles[0] = -ATan(-y.z, y.y);
	angles[2] = ATan(-y.x, FSqrt(y.y * y.y + y.z * y.z));
	PushIdentityMatrix();
	RotateX(angles[0]);
	RotateZ(angles[2]);
	InverseMatrix();
	TransformNormal((float *)&t, (float *)&z);
	PopMatrix();
	angles[1] = ATan(t.x, t.z);
}

// Address: 0x0020D838
MovementStateFunc g_movementStateFuncs1[27] = {
	&CPlayer::UpdateSkateFrame,
	&CPlayer::UpdateSkateFrame,
	&CPlayer::UpdateAirFrame,
	&CPlayer::UpdateGrindFrame,
	&CPlayer::UpdateWallrideFrame,
	&CPlayer::UpdateHalfpipeSkateFrame,
	&CPlayer::UpdateHalfpipeAirFrame,
	&CPlayer::UpdateHandplantFrame,
	&CPlayer::ResetParentState_MAYBE,
	&CPlayer::UpdateHitFrame_MAYBE,
	&CPlayer::UpdateQueryFrame,
	&CPlayer::UpdateTagFrame,
	&CPlayer::UpdateTagFrame,
	&CPlayer::UpdateTagFrame,
	&CPlayer::UpdateTagFrame,
	&CPlayer::UpdateTagFrame,
	&CPlayer::UpdateTagFrame,
	&CPlayer::UpdateHitFrame_MAYBE,
	&CPlayer::UpdateHitFrame_MAYBE,
	&CPlayer::UpdateHitFrame_MAYBE,
	&CPlayer::Nop0Arg,
	&CPlayer::Nop0Arg,
	&CPlayer::Nop0Arg,
	&CPlayer::SetStateAnimation,
	&CPlayer::UpdateTalkWaitFrame_MAYBE,
	&CPlayer::UpdateTalkTurnFrame_MAYBE,
	&CPlayer::Nop0Arg
};

// Address: 0x0020D8A8
MovementStateFunc g_movementStateFuncs2[28] = {
	&CPlayer::UpdateSkateMove,
	&CPlayer::UpdateSkateMove,
	&CPlayer::UpdateAirborneState,
	&CPlayer::UpdateGrindState,
	&CPlayer::UpdateWallrideState,
	&CPlayer::UpdateHalfpipeSkateState,
	&CPlayer::UpdateHalfpipeAirState,
	&CPlayer::UpdateHandplant,
	&CPlayer::UpdateClearOverlay,
	&CPlayer::UpdateLightHit,
	&CPlayer::UpdateAirborne,
	&CPlayer::UpdateDrown,
	&CPlayer::WaitForNextState,
	&CPlayer::UpdatePitRespawn,
	&CPlayer::WaitForNextState,
	&CPlayer::UpdatePit,
	&CPlayer::WaitForNextState,
	&CPlayer::UpdateDrop,
	&CPlayer::SteerCrawl,
	&CPlayer::UpdateRise,
	&CPlayer::Nop0Arg,
	&CPlayer::NextStateIfVictoryDance,
	&CPlayer::Nop0Arg,
	&CPlayer::UpdateClearOverlay,
	&CPlayer::UpdateTalkWaitState_MAYBE,
	&CPlayer::UpdateTalkTurnState_MAYBE,
	&CPlayer::UpdateClearOverlay,
	0
};

// Address: 0x0020D918
UINT g_exec1BoneIndices[3] = { 0xc, 7, 0x10 };

extern PlayerParams g_playerParams;

extern PlayerStats defaultStats_MAYBE;

extern ColliderCylinderPart g_playerCylinderParts[1];
