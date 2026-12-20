/* JSRF Decompilation: JSRF/Mission/CMission.cpp
CMission and what it makes, one object (0x4A910-0x5BCDF): the mission and its
script commands, the resource manager, the mission manager and its steps, the
character select with its preview children, the mission effect children
CMissionChild1/2/3 with their draw children, and the command runners.
It is one object because the linker shares an exception handler block only
between functions of one object: the character select constructor (0x58240)
pushes the handler of eight functions from 0x4A910 on (0x1872E8), and
SpawnWhenLoaded and SpawnPlayer (0x56830, 0x568F0) that of seven from 0x4C200 on
(0x18744B). CResourceManager's vtable (0x1CAAF0) lies between CMission's and
CMissionManager's, and its constructor stores it among its members.
The constructors defined here emit the vtables and the scalar deleting
destructors at 0x55D50-0x56480 (in vtable order, 0x1CAC18-0x1CAE68). The
constructors of CMissionChild1Child2 and CMissionChild3Child2 are inline in
their classes and inlined into the Exec0Event that creates them.

Order. CMission is written from the top down: the constructor, the script
commands that call nothing, then the destructor, the setup, the Exec members
and the commands that use helpers, and behind those the helpers, the manager
and the children, the command runners last. The first block out is what calls
nothing; the destructor to setupMssnFromBin wait for the helpers, three of them
inline (nextMission, charInPlay, actionManager), and come out next with the
waiting members of the manager and the children behind them. The commands of
0x564C0-0x57F90 stand last among the commands, ahead of the helpers they call,
which are themselves compiled in that second pass behind them, so they come
out in the third, behind CMission's scalar deleting destructor: that stands
behind the constructor and waits for the destructor, compiled after it in the
second pass. CResourceManager's scalar deleting destructor stands behind its
constructor and waits for its destructor, which waits for FreeAllResources, so
it follows those commands. The character select constructor and Exec0Default
wait for RebuildSlotTables, and the command runners behind them for the
constructor.
*/

#include <stdio.h>   // sprintf (JSRF_BLOCKING's mission file name)
#include <string.h>
#include "../Stage/CSysTagManager.hpp"
#include "CMission.hpp"
#include "../Event/EventPlayerTypes.hpp"  // CopSpawnData
#include "../Core/TickRate.hpp"
#include "../Files/WideDemo.hpp"  // PlayerRecordDisc
#include "CProgress.hpp"
#include "../Player/CPlayer.hpp"  // CPlayerInput, CPlayer
#include "CTalkEvent.hpp"  // PlayerCamera
#include "../Stage/CSysTagManager.hpp"  // g_lpTagManager
#include "MissionObjectManager.hpp"  // CMissionObjectManager
#include "CMissionOverlay.hpp"  // JSRF_BLOCKING clears it
extern "C" int HostDiscFileExists(const char * name);   // host/files.cpp
#include "../Player/PlayerHelpers.hpp"  // the region managers
#include "../Stage/CStage.hpp"  // CStage
#include "../Effect/CSparks.hpp"  // StageObjectSpawn
#include "../Hud/CMessageWindowManager.hpp"  // CMessageWindowManager
#include "CMissionOverlay.hpp"  // eOVERLAY2
#include "../../MUSASHI/MMatrix.hpp"
#include "../Sound/CVoiceQueue.hpp"
#include "../Menu/CharacterGridMenu.hpp"  // MenuVertex
#include "CGizaProgress_MAYBE.hpp"

void __cdecl MissionCreate(UINT chapter, UINT idDigits34, BOOL alwaysFalse);

extern CQuadBatch * g_quadBatch;


// Defined behind the members that use them
void __cdecl ClearGameFlags();
void __cdecl createMission(UINT chapter, UINT mssnDigits34, BOOL alwaysFalse);
inline CMission * nextMission();
struct MissionManagerChildEB;
inline MissionManagerChildEB * actionManager();
UINT Random();

// The debug font
#include "../../MUSASHI/CMGameGLFont.hpp"
extern char * keyStrings[];

#include "../Sound/CSoundSources.hpp"

// Library and neighbour-unit functions the code below calls. Declared here
// (not through their units' headers, which disagree on some prototypes).
void  __fastcall vDiff(D3DVECTOR * out, D3DVECTOR * u, D3DVECTOR * v);
float __fastcall vDot(D3DVECTOR * u, D3DVECTOR * v);
void  __fastcall TransformVertex(float * out, float * v);
void  __fastcall TransformNormal(float * out, float * v);
void  __cdecl ShowWindowMenu(UINT ActID, int kind);
int   __cdecl MenuSelection_MAYBE(UINT textOverlayID_MAYBE);
void setMusic(int id, UINT mode);
void setGarageMusic(int id);   // port: the garage's music, which the custom music may take (Sound/CTrtADXStreamManagerXbox.cpp)
UINT GetMusicState();
UINT GetJingleState();
void  stopAdx1();
void  showReconnectNMessage(UINT controllerId);
BOOL  IsMessageBoxAbsent();
int   GetWindowState(int kind);
void  TurnPage(int kind);
void MakeChoiceBox(int * answer, int * choice);
void  setShowText(int kind, int iconCharacter, UINT charDelay, char * str, int canSkip);
DWORD uncoveredPauseClosed_MAYBE();
void  EndAllEffects();
extern CCarriedBall g_CarriedBall;
void SetManagerKinds(UINT kinds, int on);
void MakePauseWindow(int kind_MAYBE);
void __cdecl OpenBars(float frames);
void __cdecl CloseBars(float frames);
int  __cdecl IsWindowClearScreenGone(UINT ActID);
// The event that plays a cut scene
#include "../Event/Event.hpp"
#include "../Stage/CStageRegions.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
void SampleCameraAnimSmooth(const CameraBlock * in, CameraAnim * anim, float frame, CameraBlock * out);   // CEventCamera.cpp
#include "../Files/Language.hpp"
#include "../Input/PadHost.hpp"
void  freeCurrentFile();
void  ClearSoundSources();
BOOL  SpawnMenuFromFlags(CActBase * lpParent, DWORD missionId);
UINT  PlayerFlagCount(UINT playerIndex);
void  Clear(UINT ActID, UINT clearType);
void  SetFadeEndColour(DWORD packed, float fSpeed);
void  SetFadeStartColour(DWORD packed);
void __cdecl MakeWindowCounter(UINT ActID, int part, int count, int total, int extra_MAYBE);
int   getSomeUnknownAllocated_0x6Field();
void  CreateUncoveredPause(CActBase * lpParent);
BOOL  IsReadPending();
BOOL  FileCheck(enum eFILETYPE fileType, size_t id);
BOOL  FileQueue(enum eFILETYPE fileType, size_t id);
// port: the mission's file in use, so that its release while the mission runs is logged with who released it
// (host/watch.cpp), and the mission's end in the log
extern "C" void HostMissionFile(void * mission, void * file, unsigned id);
extern "C" void HostMissionEnded(void * mission);
// port: the online world's doors into the versus arenas (NetDoors.cpp)
void NetDoorsMission(MissionBin * bin, UINT missionId);
void NetDoorsStage(struct StageBin * stage, UINT missionId);
int  NetDoorsExit(UINT missionId, int * place);
BOOL NetDoorsRespawns(UINT missionId);
extern "C" int HostNetTagHolds(void);   // host/online.cpp
extern void HostLog(const char * format, ...);
extern void HostGameEvent(const char * format, ...);   // host/log.cpp: the flight recorder's ring of the game's flow

// The flight recorder (host/log.cpp HostFrameRecord): what a frame's line says of the game, the mission (its id, its
// state and the one it returns to, the spawn position's global) and the first player (where, how fast, which way,
// the movement state, the ground, the cans, the save point's prompt and the tag in reach, the random number).
extern "C" int HostFrameState(char * out, int size) {
	if (!g_lpActMan) return 0;
	int used = 0;
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL)
		used += snprintf(out + used, size - used, "mission %x state %x return %x spawn %lx", (unsigned)mission->missionId, mission->nextSwitcherFunction,
		                 mission->returnSwitcherFunction, (unsigned long)g_lpActMan->GetGlobal(eGLOBAL_SPAWNPOSINDEXALSO_MAYBE));
	CPlayer * p = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
	if (p != NULL && used < size)
		used += snprintf(out + used, size - used, "%splayer %.3f %.3f %.3f speed %.4f %.4f angles %d %d %d move %x ground %d cans %d tag %x/%d/%d rnd %08lX",
		                 used ? "; " : "", p->position.x, p->position.y, p->position.z, p->speedForwards, p->someSpeed, (int)p->angleX, (int)p->angleY,
		                 (int)p->angleZ, (unsigned)p->movementState, (int)p->onGround, (int)p->cans, (unsigned)p->tagQuery.tagID, (int)p->tagQuery.found,
		                 (int)p->tagMenuShown, (unsigned long)g_dwRandom);
	return used;
}
void  __cdecl SetPlayerOverlayFlag(CmdArg * args, int flag);
void  __cdecl ScriptFade(CmdArg * args, int flag);
void  EndWindow(int kind);
void  playVoiceLine(UINT voiceLineId);
void  playProfKClip(UINT clipID, UINT charID_MAYBE, UINT secondRow);
extern ePLAYERCHARID charIds[32];
// Writes the flags the command sets when its condition holds. An inline helper
// taking Cmd * gives the same bytes as this macro; plain inline, or a helper that copies
// the arguments into locals, moves the registers of other cases.
#define WriteListenerFlags(cmd) g_SaveData.WriteStateFlags((DWORD *)(cmd)->header.writes.offset.p, (cmd)->header.writes.count)
BOOL __cdecl getSomeController_MAYBE(UINT * out);
BOOL FindPressedController(UINT * out);
UINT __cdecl TeamFlagCount(UINT team);

BOOL someVecsDirectionCheck(D3DVECTOR * ref, D3DVECTOR * volume);
void TransformVolume(D3DVECTOR * out, D3DVECTOR * in);
int xyToAngle(float x, float y);
int AngleDiff(int a, int b);
int TurnAngle(int a, int b, int step);
float Approach(float a, float b, float step);

// Address: 0x0004A910
// Status: matching
// Starts a mission: stores the chapter and mission digits (and the id they
// make), clears the per-player globals and the allocation bookkeeping, and
// clears the mission's state flags.
CMission::CMission(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, UINT chapter, UINT idDigits34, BOOL alwaysFalse)
	: CActBase(lpParent, ActID, ActFlag) {
	someCtorArg = alwaysFalse;
	this->chapter = chapter & 0xFFFF;
	setupProgress = 0;
	this->idDigits34 = idDigits34 & 0xFFFF;
	missionId = (this->chapter << 16) | this->idDigits34;
	nextSwitcherFunction = 0;
	m_dwOnscreenTimerFrames = 0;
	g_lpActMan->SetGlobal(eGLOBAL_NEXTMISSIONDIGITS34, 0xFFFFFFFF);
	UINT i;
	for (i = 109; i <= 140; i++) {
		g_lpActMan->SetGlobal((eGLOBAL)i, 0);
	}
	for (i = 141; i <= 172; i++) {
		g_lpActMan->SetGlobal((eGLOBAL)i, 0);
	}
	for (i = 205; i <= 236; i++) {
		g_lpActMan->SetGlobal((eGLOBAL)i, 0);
	}
	for (UINT i = 0; i < 4; i++) {
		profKModeSettings[i] = 0;
		profKClipsPlayed[i] = 0;
	}
	actNodes = NULL;
	actNodesTail = &actNodes;
	portalsAllocated = NULL;
	planeRegionsAllocated = NULL;
	boxRegionListsAllocated = NULL;
	exitNameRegionsAllocated = NULL;
	racePathListsAllocated = NULL;
	cameraRegionsAllocated = NULL;
	deathWarpsAllocated = NULL;
	teleportersAllocated = NULL;
	challengeRegionListsAllocated = NULL;
	enemyGroupListsAllocated = NULL;
	objectListsAllocated = NULL;
	stationaryCarsListsAllocated = NULL;
	pickupListsAllocated = NULL;
	graffitiSoulsAllocated = NULL;
	tagListActIDs = NULL;
	talkCharactersAllocated = NULL;
	pedestrianListsAllocated = NULL;
	mysteryTapesAllocated = NULL;
	hasPendingLoaderCmd = FALSE;
	showText1Active = 0;
	showText1Ended = 0;
	showText1PageFrames = 0;
	showText1PageCountdown = 0;
	currentShowText1 = NULL;
	showText1Sequencing = 0;
	showText1Delay = 0;
	transmissionActive = 0;
	transmissionEnded = 0;
	transmissionPageFrames = 0;
	transmissionPageCountdown = 0;
	currentShowTransmission = NULL;
	transmissionSequencing = 0;
	transmissionDelay = 0;
	showTextActive = 0;
	showTextEnded = 0;
	showTextPageFrames = 0;
	showTextPageCountdown = 0;
	currentShowText = NULL;
	sequencingMode = 0;
	showTextSequencingDelay = 0;
	nextImmediateCmdIndex = 0;
	pendingWaitFrames = 0;
	pendingWaitCmd = 0;
	memset(&pauseOptions, 0, sizeof(pauseOptions));
	keepStage = 0;
	for (UINT i = 0; i < 32; i++) {
		g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_CHARID_ALSO_MAYBE + i), 0xFFFFFFFF);
	}
	lastFlagTeam = -1;
	lastBallTeam = -1;
	ballState_MAYBE = 0;
	seatedCount = 0;
	musicIs10 = FALSE;
	playerFieldsSet = 0;
	playerFieldsFrames = 0;
	g_SaveData.ClearStateFlags(0);
	activeController = 0;
}

// Address: 0x0004ABA0
// Status: matching
// Queues the mission bin read, then waits for the stage files (state 1).
void CMission::InitMssnBin() {
	if (!IsReadPending() && FileQueue(eFILETYPE_MISSIONBIN, missionId)) {
		nextSwitcherFunction = 1;
	}
}

// Address: 0x0004ABD0
// Status: matching
// Queues the mission data read (state 4).
void CMission::InitMssnDat() {
	if (!IsReadPending() && FileQueue(eFILETYPE_MISSIONDAT, missionId)) {
		nextSwitcherFunction = 4;
	}
}

// Address: 0x0004AC00
// Status: matching
// Queues the mark file of the mission bin, or goes on when it is loaded.
void CMission::InitMark() {
	if (FileCheck(eFILETYPE_MARKDEFAULT, layout->multipleControllers)) {
		nextSwitcherFunction = 7;
		return;
	}
	if (!IsReadPending() && FileQueue(eFILETYPE_MARKDEFAULT, layout->multipleControllers)) {
		nextSwitcherFunction = 6;
	}
}

// Address: 0x0004AC50
// Status: matching
void CMission::WaitMark() {
	if (FileCheck(eFILETYPE_MARKDEFAULT, layout->multipleControllers)) {
		nextSwitcherFunction = 7;
	}
}

// Address: 0x0004AC80
// Status: matching
void CMission::InitStage1() {
	if (!IsReadPending() && FileQueue(eFILETYPE_STAGE1, layout->stageId)) {
		nextSwitcherFunction = 0xA;
	}
}

// Address: 0x0004ACB0
// Status: matching
void CMission::InitStage2() {
	if (!IsReadPending() && FileQueue(eFILETYPE_STAGE2, layout->stageId)) {
		nextSwitcherFunction = 0xC;
	}
}

// Address: 0x0004ACE0
// Status: matching
void CMission::WaitStage2() {
	if (FileCheck(eFILETYPE_STAGE2, layout->stageId)) {
		setupProgress = 2;
		nextSwitcherFunction = 0xD;
	}
}

// Address: 0x0004AD10
// Status: matching
// Blocking command 0xE2, first part: the command's player shows the menu
// overlay of its camera and the game is paused uncovered.
void CMission::blockingCmd0xE2_1() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			ShowWindowMenu(camera->textOverlayID_MAYBE, 4);
		}
	}
	g_lpActMan->setUncoveredPauseNextFrame(TRUE);
	nextSwitcherFunction = 0x11;
}

// Address: 0x0004AD70
// Status: matching
// Blocking command 0xE2, second part: stores the player's menu choice in the
// command's response slot, writes the command's flags and resumes.
void CMission::blockingCmd0xE2_2() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			int choice = MenuSelection_MAYBE(camera->textOverlayID_MAYBE);
			if (choice >= 0) {
				yesNoResponses[currentBlockingCmd->args[0].i] = choice;
				nextSwitcherFunction = returnSwitcherFunction;
				Cmd * cmd = currentBlockingCmd;
				g_SaveData.WriteStateFlags((DWORD *)cmd->header.writes.offset.p, cmd->header.writes.count);
				g_lpActMan->setUncoveredPauseNextFrame(FALSE);
			}
		}
	}
}

// Address: 0x0004AE00
// Status: matching
// Game over when the player is dead or lost (movement state 0x15 or 0x16):
// starts the game over music.
void CMission::gameOverIfDeadOrLost_1() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			if (player->movementState == 0x15 || player->movementState == 0x16) {
				setMusic(currentBlockingCmd->args[3].i, 0x14);
				nextSwitcherFunction = 0x15;
			}
		}
	}
}

// Address: 0x0004AE70
// Status: matching
void CMission::gameOverIfDeadOrLost_2() {
	if (GetMusicState() == 2) {
		nextSwitcherFunction = 0x16;
	}
}

// Address: 0x0004AE90
// Status: matching
// Reads the game over menu choice: 0 retries (state 0x63), 1 leaves (0x6B).
void CMission::gameOverIfDeadOrLost_4() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			int choice = MenuSelection_MAYBE(camera->textOverlayID_MAYBE);
			if (choice >= 0) {
				stopAdx1();
				g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p,
					currentBlockingCmd->header.writes.count);
				switch (choice) {
				case 1:
					nextSwitcherFunction = 0x6B;
					break;
				case 0:
					g_lpActMan->SetGlobal((eGLOBAL)0x199, 10);
					nextSwitcherFunction = 0x63;
					break;
				}
			}
		}
	}
}

// Address: 0x0004AF30
// Status: matching
// The range test goes through a BOOL local: tested directly, the compiler sinks the load
// of the player index (args[0]) into the branch, while the original loads it next to
// args[1] before the test. The vector is a
// struct copy (`*dst = ...`): that reproduces the tail's ebx/edx copy.
// Victory dance, part 1: sends the player to the command's end position (when
// the coordinates entry has one) and tells it to play the dance.
void CMission::victoryDance_1() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		Cmd * cmd = currentBlockingCmd;
		int player = cmd->args[0].i;
		int index = cmd->args[1].i;
		if (index >= 0) {
			Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[index];
			UINT type = coord->type;
			BOOL hasEnd = type > COORDTYPE_START && type <= COORDTYPE_STARTDEST;
			if (hasEnd) {
				D3DVECTOR * dst = &endPositions[player];
				*dst = coord->endPos;
				state->setAutoskate(dst);
				state->setWillPlayVictoryDance(TRUE);
			}
		}
		state->setSomethingTo1();
	}
	nextSwitcherFunction = 0x19;
}

// Address: 0x0004AFC0
// Status: matching
void CMission::victoryDance_2() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		if ((state->state == 0 || state->state == 6) && state->cutsceneActive_MAYBE == 0) {
			nextSwitcherFunction = 0x1A;
		}
	}
}

// Address: 0x0004B010
// Status: matching
// Starts the victory music; musicIs10 records whether it is the stream with
// id 10 (read back from the second ADX stream manager field).
void CMission::victoryDance_3() {
	Cmd * cmd = currentBlockingCmd;
	musicIs10 = (cmd->args[4].i == 10);
	setMusic(cmd->args[4].i, 0);
	nextSwitcherFunction = 0x1B;
}

// Address: 0x0004B050
// Status: matching
void CMission::victoryDance_4() {
	int playing;
	if (musicIs10) {
		playing = GetJingleState();
	} else {
		playing = GetMusicState();
	}
	if (playing == 2) {
		nextSwitcherFunction = 0x1C;
	}
}

// Address: 0x0004B080
// Status: matching
void CMission::PauseForReconnect() {
	g_lpActMan->setUncoveredPauseNextFrame(TRUE);
	showReconnectNMessage(g_activeController_MAYBE);
	nextSwitcherFunction = 0x21;
}

// Address: 0x0004B0B0
// Status: matching
void CMission::EndReconnectPause() {
	if (IsMessageBoxAbsent()) {
		g_lpActMan->setUncoveredPauseNextFrame(FALSE);
		nextSwitcherFunction = 0x1F;
	}
}

// Address: 0x0004B0E0
// Status: matching
// Shows the command's text in the current language (text slot 1).
void CMission::ShowCommandText() {
	Cmd * cmd = currentBlockingCmd;
	setShowText(1, cmd->args[7].i, cmd->args[8].i, cmd->args[g_Language.Get()].s, 0);
	showText1PageCountdown = showText1PageFrames = 60;
	g_lpActMan->setUncoveredPauseNextFrame(TRUE);
	nextSwitcherFunction = 0x23;
}

// Address: 0x0004B140
// Status: matching
void CMission::UpdateCommandText() {
	switch (GetWindowState(1)) {
	case 3:
		if (showText1PageFrames > 0) {
			showText1PageFrames--;
			return;
		}
	case 0:
		nextSwitcherFunction = 0x24;
		break;
	case 1:
		if (showText1PageCountdown > 0) {
			showText1PageCountdown--;
			return;
		}
		TurnPage(1);
		showText1PageCountdown = showText1PageFrames;
		break;
	}
}

// Address: 0x0004B1B0
// Status: matching
void CMission::StartYesNoChoice1() {
	choiceMade = 0;
	yesNoResponses[0] = -1;
	MakeChoiceBox(&choiceMade, &yesNoResponses[0]);
	nextSwitcherFunction = 0x25;
}

// Address: 0x0004B1E0
// Status: matching
void CMission::FinishYesNoChoice1() {
	if (choiceMade != 0) {
		TurnPage(1);
		g_lpActMan->setUncoveredPauseNextFrame(FALSE);
		nextSwitcherFunction = returnSwitcherFunction;
		Cmd * cmd = currentBlockingCmd;
		g_SaveData.WriteStateFlags((DWORD *)cmd->header.writes.offset.p, cmd->header.writes.count);
	}
}

// Address: 0x0004B230
// Status: matching
void CMission::ShowTextWindow0() {
	Cmd * cmd = currentBlockingCmd;
	yesNoResponses[0] = -1;
	setShowText(0, cmd->args[7].i, cmd->args[8].i, cmd->args[g_Language.Get()].s, 0);
	transmissionPageCountdown = transmissionPageFrames = 60;
	g_lpActMan->setUncoveredPauseNextFrame(TRUE);
	nextSwitcherFunction = 0x27;
}

// Address: 0x0004B290
// Status: matching
void CMission::WaitTextWindow0() {
	switch (GetWindowState(0)) {
	case 3:
		if (transmissionPageFrames > 0) {
			transmissionPageFrames--;
			return;
		}
	case 0:
		nextSwitcherFunction = 0x28;
		break;
	case 1:
		if (transmissionPageCountdown > 0) {
			transmissionPageCountdown--;
			return;
		}
		TurnPage(0);
		transmissionPageCountdown = transmissionPageFrames;
		break;
	}
}

// Address: 0x0004B300
// Status: matching
void CMission::StartYesNoChoice0() {
	choiceMade = 0;
	yesNoResponses[0] = -1;
	MakeChoiceBox(&choiceMade, &yesNoResponses[0]);
	nextSwitcherFunction = 0x29;
}

// Address: 0x0004B330
// Status: matching
void CMission::FinishYesNoChoice0() {
	if (choiceMade != 0) {
		TurnPage(0);
		g_lpActMan->setUncoveredPauseNextFrame(FALSE);
		nextSwitcherFunction = returnSwitcherFunction;
		Cmd * cmd = currentBlockingCmd;
		g_SaveData.WriteStateFlags((DWORD *)cmd->header.writes.offset.p, cmd->header.writes.count);
	}
}

// Address: 0x0004B380
// Status: matching
void CMission::ShowTextWindow2() {
	Cmd * cmd = currentBlockingCmd;
	yesNoResponses[0] = -1;
	setShowText(2, 0, cmd->args[7].i, cmd->args[g_Language.Get()].s, 0);
	showTextPageCountdown = showTextPageFrames = 60;
	g_lpActMan->setUncoveredPauseNextFrame(TRUE);
	nextSwitcherFunction = 0x2B;
}

// Address: 0x0004B3E0
// Status: matching
void CMission::WaitTextWindow2() {
	switch (GetWindowState(2)) {
	case 3:
		if (showTextPageFrames > 0) {
			showTextPageFrames--;
			return;
		}
	case 0:
		nextSwitcherFunction = 0x2C;
		break;
	case 1:
		if (showTextPageCountdown > 0) {
			showTextPageCountdown--;
			return;
		}
		TurnPage(2);
		showTextPageCountdown = showTextPageFrames;
		break;
	}
}

// Address: 0x0004B450
// Status: matching
void CMission::StartYesNoChoice2() {
	choiceMade = 0;
	yesNoResponses[0] = -1;
	MakeChoiceBox(&choiceMade, &yesNoResponses[0]);
	nextSwitcherFunction = 0x2D;
}

// Address: 0x0004B480
// Status: matching
void CMission::FinishYesNoChoice2() {
	if (choiceMade != 0) {
		TurnPage(2);
		g_lpActMan->setUncoveredPauseNextFrame(FALSE);
		nextSwitcherFunction = returnSwitcherFunction;
		Cmd * cmd = currentBlockingCmd;
		g_SaveData.WriteStateFlags((DWORD *)cmd->header.writes.offset.p, cmd->header.writes.count);
	}
}

// Address: 0x0004B4D0
// Status: matching
void CMission::GoToState2F() {
	nextSwitcherFunction = 0x2F;
}

// Address: 0x0004B4E0
// Status: matching
void CMission::GoToState30() {
	nextSwitcherFunction = 0x30;
}

// Address: 0x0004B4F0
// Status: matching
void CMission::EndEffects() {
	EndAllEffects();
	nextSwitcherFunction = 0x31;
}

// Address: 0x0004B510
// Status: matching
void CMission::StartCountdown() {
	frameCountdown = 180;
	nextSwitcherFunction = 0x33;
}

// Address: 0x0004B530
// Status: matching
void CMission::WaitCountdown() {
	if (--frameCountdown == 0) {
		nextSwitcherFunction = 0x34;
	}
}

// Address: 0x0004B540
// Status: matching
void CMission::StartMusic() {
	Cmd * cmd = currentBlockingCmd;
	musicIs10 = (cmd->args[3].i == 10);
	setMusic(cmd->args[3].i, 0x14);
	nextSwitcherFunction = 0x35;
}

// Address: 0x0004B580
// Status: matching
void CMission::WaitForMusic() {
	int playing;
	if (musicIs10) {
		playing = GetJingleState();
	} else {
		playing = GetMusicState();
	}
	if (playing == 2) {
		nextSwitcherFunction = 0x36;
	}
}

// Address: 0x0004B5B0
// Status: matching
// Creates the cop spawn view for the command's entry of the bin's cop spawn
// cameras (0x40 bytes each).
void CMission::MakeCopSpawnView() {
	copSpawnViewActID = createCopSpawnView(this,
		&((CopSpawnData *)layout->copSpawnCameras.offset.p)[currentBlockingCmd->args[0].i]);
	nextSwitcherFunction = 0x39;
}

// Address: 0x0004B5F0
// Status: matching
void CMission::FadeToBlack() {
	SetFadeEndColour(0xFF000000, 1.0f / 60.0f);
	nextSwitcherFunction = 0x3B;
}

// Address: 0x0004B610
// Status: matching
void CMission::setPauseOpts_2() {
	if (uncoveredPauseClosed_MAYBE()) {
		nextSwitcherFunction = returnSwitcherFunction;
		Cmd * cmd = currentBlockingCmd;
		g_SaveData.WriteStateFlags((DWORD *)cmd->header.writes.offset.p, cmd->header.writes.count);
		g_lpActMan->setUncoveredPauseNextFrame(FALSE);
	}
}

// Address: 0x0004B650
// Status: matching
void CMission::ShowRoboyMenu() {
	g_SaveData.SetReturnMissionNo(0);
	g_SaveData.SetSpawnPosIndex(0);
	g_lpTagManager.updateSaveDataTagState();
	CmdArg overlay;
	overlay.i = eOVERLAY2_ROBOYMENU;
	showOverlay2(&overlay);
	nextSwitcherFunction = 0x41;
}

// Address: 0x0004B6A0
// Status: matching
// Ranks the players of the mission by a score from PlayerFlagCount per team
// (twin of RankByTags, which ranks by tag count): when every present player
// is on a different team, the best score gets rank 1 and the following ones
// the next ranks (+0xFC4 of the player's object). Then the players in state
// 0 get the command's player path and the first camera shows overlay 0x11.
// The scores are cleared by a loop (VC7 unrolls it into ascending stores and
// keeps no zero register; the chained `a[0] = a[1] = ... = 0` stores descending
// and holds 0 in a register through the first loop). The first loop stores the
// index j, not the team, into the list it searches: the original's defect.
// The path goes through a local before the member's constant stores.
void CMission::RankByFlags() {
	UINT scores[4];
	UINT playerCount = 0;
	UINT teamCount = 0;
	UINT i, j;
	for (i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(eACTID_SOMEPLAYERSTATE_MIN + i));
		if (state) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player) {
				playerCount++;
				for (j = 0; j < teamCount; j++) {
					if (scores[j] == (UINT)player->team) {
						break;
					}
				}
				if (j >= teamCount) {
					scores[teamCount] = j;
					teamCount++;
				}
			}
		}
	}
	for (i = 0; i < 4; i++) {
		scores[i] = 0;
	}
	for (i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(eACTID_SOMEPLAYERSTATE_MIN + i));
		if (state) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player && player->movementState != 0x15) {
				scores[player->team] += PlayerFlagCount(player->controllerIndex);
			}
		}
	}
	if (teamCount == playerCount) {
		UINT rank = 1;
		int best;
		UINT used = 0;
		UINT ranked[4];
		for (i = 0; i < 4; i++) {
			UINT firstRank = rank;
			best = -1;
			for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
				CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
				if (state) {
					CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
					if (player && player->movementState != 0x15) {
						int score = scores[player->team];
						if (best < score) {
							for (j = 0; j < used; j++) {
								if (ranked[j] == (UINT)score) {
									break;
								}
							}
							if (j >= used) {
								best = score;
							}
						}
					}
				}
			}
			if (best >= 0) {
				ranked[used] = best;
				used++;
			}
			for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
				CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
				if (state) {
					CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
					if (player && player->movementState != 0x15) {
						if (firstRank == 1 && best <= 0) {
							continue;
						}
						if ((int)scores[player->team] == best) {
							player->rank = firstRank;
							rank++;
						}
					}
				}
			}
		}
	}
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state && state->state == 0) {
			if (g_lpActMan->GetAction(state->childActID)) {
				UINT index = state->controllerIndex;
				CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
				SomePerPlayerObjMember * member = &perPlayer[index];
				*member = child->perPlayer[index];
				void * path = &((BinPlayerPath *)layout->playerPaths.offset.p)[currentBlockingCmd->args[2].i];
				member->state = 4;
				member->inputRecord = NULL;
				member->path = path;
				child->perPlayer[index] = *member;
				g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + index), member);
				g_lpActMan->SetGlobal((eGLOBAL)(205 + index), 1);
			}
		}
	}
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state) {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
			if (camera) {
				Clear(camera->textOverlayID_MAYBE, 0x11);
				break;
			}
		}
	}
	frameCountdown = 180;
	nextSwitcherFunction = 0x43;
}

// Address: 0x0004B9D0
// Status: matching
void CMission::WaitCountdown2() {
	if (--frameCountdown == 0) {
		nextSwitcherFunction = 0x44;
	}
}

// Address: 0x0004B9E0
// Status: matching
void CMission::StartMusic2() {
	Cmd * cmd = currentBlockingCmd;
	musicIs10 = (cmd->args[3].i == 10);
	setMusic(cmd->args[3].i, 0x14);
	nextSwitcherFunction = 0x45;
}

// Address: 0x0004BA20
// Status: matching
void CMission::WaitForMusic2() {
	int playing;
	if (musicIs10) {
		playing = GetJingleState();
	} else {
		playing = GetMusicState();
	}
	if (playing == 2) {
		nextSwitcherFunction = 0x46;
	}
}

// Address: 0x0004BA50
// Status: matching
void CMission::WaitCountdown3() {
	if (--frameCountdown == 0) {
		nextSwitcherFunction = 0x4A;
	}
}

// Address: 0x0004BA60
// Status: matching
void CMission::StartMusic3() {
	Cmd * cmd = currentBlockingCmd;
	musicIs10 = (cmd->args[3].i == 10);
	setMusic(cmd->args[3].i, 0x14);
	nextSwitcherFunction = 0x4B;
}

// Address: 0x0004BAA0
// Status: matching
void CMission::WaitForMusic3() {
	int playing;
	if (musicIs10) {
		playing = GetJingleState();
	} else {
		playing = GetMusicState();
	}
	if (playing == 2) {
		nextSwitcherFunction = 0x4C;
	}
}

// Address: 0x0004BAD0
// Status: matching
void CMission::StartMusic4() {
	Cmd * cmd = currentBlockingCmd;
	musicIs10 = (cmd->args[2].i == 10);
	setMusic(cmd->args[2].i, 0x14);
	nextSwitcherFunction = 0x4F;
}

// Address: 0x0004BB10
// Status: matching
void CMission::WaitForMusic4() {
	int playing;
	if (musicIs10) {
		playing = GetJingleState();
	} else {
		playing = GetMusicState();
	}
	if (playing == 2) {
		nextSwitcherFunction = 0x50;
	}
}

// Address: 0x0004BB40
// Status: matching
// Ranks the players of the mission by their tag count per team (twin of
// RankByFlags, which ranks by a score from PlayerFlagCount): when every present player
// is on a different team, the best score gets rank 1 and the following ones
// the next ranks (+0xFC4 of the player's object). Then the players in state
// 0 get the command's player path and, unless the onscreen timer runs, the
// first camera shows overlay 0x10.
// Clears the scores by a loop, as in RankByFlags.
void CMission::RankByTags() {
	UINT scores[4];
	UINT playerCount = 0;
	UINT teamCount = 0;
	UINT i, j;
	for (i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(eACTID_SOMEPLAYERSTATE_MIN + i));
		if (state) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player) {
				playerCount++;
				for (j = 0; j < teamCount; j++) {
					if (scores[j] == (UINT)player->team) {
						break;
					}
				}
				if (j >= teamCount) {
					scores[teamCount] = j;
					teamCount++;
				}
			}
		}
	}
	for (i = 0; i < 4; i++) {
		scores[i] = 0;
	}
	for (i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(eACTID_SOMEPLAYERSTATE_MIN + i));
		if (state) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player && player->movementState != 0x15) {
				scores[player->team] += g_lpTagManager.countTagsByPlayer(player->controllerIndex, 0);
			}
		}
	}
	if (teamCount == playerCount) {
		UINT rank = 1;
		int best;
		UINT used = 0;
		UINT ranked[4];
		for (i = 0; i < 4; i++) {
			UINT firstRank = rank;
			best = -1;
			for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
				CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
				if (state) {
					CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
					if (player && player->movementState != 0x15) {
						int score = scores[player->team];
						if (best < score) {
							for (j = 0; j < used; j++) {
								if (ranked[j] == (UINT)score) {
									break;
								}
							}
							if (j >= used) {
								best = score;
							}
						}
					}
				}
			}
			if (best >= 0) {
				ranked[used] = best;
				used++;
			}
			for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
				CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
				if (state) {
					CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
					if (player && player->movementState != 0x15) {
						if (firstRank == 1 && best <= 0) {
							continue;
						}
						if ((int)scores[player->team] == best) {
							player->rank = firstRank;
							rank++;
						}
					}
				}
			}
		}
	}
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state && state->state == 0) {
			if (g_lpActMan->GetAction(state->childActID)) {
				UINT index = state->controllerIndex;
				CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
				SomePerPlayerObjMember * member = &perPlayer[index];
				*member = child->perPlayer[index];
				void * path = &((BinPlayerPath *)layout->playerPaths.offset.p)[currentBlockingCmd->args[2].i];
				member->state = 4;
				member->inputRecord = NULL;
				member->path = path;
				child->perPlayer[index] = *member;
				g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + index), member);
				g_lpActMan->SetGlobal((eGLOBAL)(205 + index), 1);
			}
		}
	}
	if (m_dwOnscreenTimerFrames == 0) {
		for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
			if (state) {
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera) {
					Clear(camera->textOverlayID_MAYBE, 0x10);
					break;
				}
			}
		}
	}
	frameCountdown = 180;
	nextSwitcherFunction = 0x53;
}

// Address: 0x0004BE80
// Status: matching
void CMission::WaitCountdown4() {
	if (--frameCountdown == 0) {
		nextSwitcherFunction = 0x54;
	}
}

// Address: 0x0004BE90
// Status: matching
void CMission::StartMusic5() {
	Cmd * cmd = currentBlockingCmd;
	musicIs10 = (cmd->args[3].i == 10);
	setMusic(cmd->args[3].i, 0x14);
	nextSwitcherFunction = 0x55;
}

// Address: 0x0004BED0
// Status: matching
void CMission::WaitForMusic5() {
	int playing;
	if (musicIs10) {
		playing = GetJingleState();
	} else {
		playing = GetMusicState();
	}
	if (playing == 2) {
		nextSwitcherFunction = 0x56;
	}
}

// Address: 0x0004BF00
// Status: matching
void CMission::endTestRun_1() {
	Cmd * cmd = currentBlockingCmd;
	musicIs10 = (cmd->args[2].i == 10);
	setMusic(cmd->args[2].i, 0x14);
	nextSwitcherFunction = 0x59;
}

// Address: 0x0004BF40
// Status: matching
void CMission::endTestRun_2() {
	int playing;
	if (musicIs10) {
		playing = GetJingleState();
	} else {
		playing = GetMusicState();
	}
	if (playing == 2) {
		nextSwitcherFunction = 0x5A;
	}
}

// Address: 0x0004BF70
// Status: matching
// The state is stored through the block pointer (`member->state = 0xA`, after the entry
// address): a store that may alias the bin keeps the base load next to the add,
// which VC7 then folds (`add ebx,[ecx+0x3c]`); `includesPosAndAngles.state = 0xA`
// lets the load move above the store and stay unfolded.
// End of a test run: copies the child 0xB block of player 0 (the one the
// command's index belongs to) into includesPosAndAngles, marks it as state
// 0xA with the end position of the command's coordinates entry, publishes it
// as global 0x6D and hands the onscreen timer to player 0's object.
void CMission::endTestRun_3() {
	int coordIndex = currentBlockingCmd->args[0].i;
	CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
	includesPosAndAngles = child->perPlayer[0];
	if (coordIndex >= 0) {
		Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
		SomePerPlayerObjMember * member = &includesPosAndAngles;
		member->state = 0xA;
		vCopy(&member->startPosMaybe, &coord->startPos);
		vCopy(&member->startAngleX, coord->startAngles);
	}
	g_lpActMan->SetGlobalPointer(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER, &includesPosAndAngles);
	g_lpActMan->SetGlobal(eGLOBAL_ENDPOS, 0);
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			player->m_dwSomeOnscreenTimerTimestamp_MAYBE = m_dwOnscreenTimerFrames;
		}
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			Clear(camera->textOverlayID_MAYBE, currentBlockingCmd->args[1].i);
		}
	}
	EndAllEffects();
	nextSwitcherFunction = 0x5B;
}

// Address: 0x0004C070
// Status: matching
void CMission::waitForSomePlayerState() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		if ((state->state == 0 || state->state == 6) && state->cutsceneActive_MAYBE == 0) {
			nextSwitcherFunction = returnSwitcherFunction;
		}
	}
}

// Address: 0x0004C0C0
// Status: matching
void CMission::exitNextChapter_chap9() {
	if (getSomeUnknownAllocated_0x6Field() && this != NULL) {
		SetDelete(this);
		SetDeleteChild(m_lpChild);
	}
}

// Address: 0x0004C0F0
// Status: matching
void CMission::OpenUncoveredPause() {
	SetFadeEndColour(0xFF000000, 1.0f / 60.0f);
	CreateUncoveredPause(this);
	nextSwitcherFunction = 0x6A;
}

// Address: 0x0004C120
// Status: matching
void CMission::WaitUncoveredPauseClosed() {
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1A1) != 0) {
		if (g_lpActMan->GetGlobal((eGLOBAL)0x19C) != 0) {
			g_lpActMan->SetGlobal((eGLOBAL)0x199, 0x38);
			nextSwitcherFunction = 0x63;
		} else if (g_lpActMan->GetGlobal((eGLOBAL)0x19D) != 0) {
			g_lpActMan->SetGlobal((eGLOBAL)0x199, 10);
			nextSwitcherFunction = 0x63;
		} else {
			g_lpActMan->setCoveredPauseNextFrame(FALSE);
			nextSwitcherFunction = 0x6B;
		}
	}
}

// Address: 0x00051630
// Status: matching
// Tears the mission down: frees the pending load, the mission's own state and
// the objects that hang off it, then frees the stage and mission resources
// unless the next mission (when there is one) needs them.
CMission::~CMission() {
	HostLog("mission %x ends; the next %x", missionId, nextMission() ? nextMission()->missionId : 0xFFFFFFFF);
	HostMissionEnded(this);   // port: its own file may go from here on; another running mission's may not
	if (hasPendingLoaderCmd != 0) {
		freeCurrentFile();
	}
	FreeBinData();
	g_stageRegions.setFirstMember(NULL);
	CMissionObjectManager * child = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
	if (child != NULL) {
		child->FreeSingletons();
	}
	EndAllEffects();
	ClearSoundSources();
	if (g_lpActMan->GetGlobal((eGLOBAL)0xB) == 0) {
		CMission * next = nextMission();
		if (next != NULL) {
			if (next->stageId != stageId) {
				g_ResourceManager.FreeResource((eRESTYPE)3, stageId);
			}
			if (next->missionId != missionId) {
				g_ResourceManager.FreeResource((eRESTYPE)0, missionId);
				g_ResourceManager.FreeResource((eRESTYPE)0x1D, missionId);
			}
			if (next->setupProgress == 1) {
				next->nextSwitcherFunction = 3;
			}
		} else {
			if (keepStage == 0) {
				g_ResourceManager.FreeResource((eRESTYPE)3, stageId);
			}
			g_ResourceManager.FreeResource((eRESTYPE)0, missionId);
			g_ResourceManager.FreeResource((eRESTYPE)0x1D, missionId);
		}
	}
}

// Address: 0x00051780
// Status: matching
// The resource record and the portal are indexed through the bin at each use,
// `((Resource *)layout->resources.offset.p)[i].resType`: VC7 forms the record
// address once (lea) for both reads, where a pointer or type local folds the
// address into the first load and adds it afterwards.
// Finishes the mission's setup from its bin. With loadBin set it first loads
// the bin and the stage file and lists the resources the bin needs (those whose
// conditions hold and whose character is unlocked; the character wildcard -1
// expands to every character in play). Then, in setup step 2, it allocates the
// per-list tables of live actions and makes the stage objects manager.
UINT CMission::setupFromBin(BOOL loadBin) {
	// Address: 0x001FA0E0
	// Symbol: ?g_profKModeSettings@?1??setupFromBin@CMission@@QAEIH@Z@4PAY03IA
	static UINT g_profKModeSettings[13][4] = { { 0, 0, 0, 0 }, { 0x200, 0x3ff, 0, 0 }, { 0, 0xe0, 0, 0 }, { 0xa9, 0xe0, 0, 0 }, { 0x148, 0xe0, 0, 0 }, { 0xe, 0xe0, 0, 0 }, { 0x10, 0xe0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0x3908 }, { 0, 0, 0, 0x489 }, { 0, 0, 0, 0x268 }, { 0, 0, 0, 0x18 }, { 0, 0, 0, 0xe } };
	if (loadBin != 0) {
		layout = (MissionBin *)FileGet(eFILETYPE_MISSIONBIN, missionId, 0, 0);
		HostMissionFile(this, layout, missionId);
		NetDoorsMission(layout, missionId);
		stageId = layout->stageId;
		stageFile = FileGet(eFILETYPE_STAGE1, layout->stageId, 0, 0);
		NetDoorsStage((StageBin *)stageFile, missionId);
		resources = (Resource *)operator new((layout->resources.count + 9) * sizeof(Resource));
		resourceCnt = 0;
		for (UINT i = 0; i < layout->resources.count; i++) {
			Resource * res = (Resource *)layout->resources.offset.p + i;
			if (g_SaveData.CheckFlagConditions((DWORD *)res->conditions.offset.p, ((Resource *)layout->resources.offset.p)[i].conditions.count)) {
				res = (Resource *)layout->resources.offset.p + i;
				BOOL unlocked = TRUE;
				if (res->resType == 2 && (res->dwResId & 0x80000000) != 0 && res->dwResId != 0xFFFFFFFF) {
					unlocked = g_SaveData.IsCharacterUnlocked((ePLAYERCHARID)(res->dwResId & 0xFF));
				}
				if (unlocked) {
					if (((Resource *)layout->resources.offset.p)[i].resType == 2 && ((Resource *)layout->resources.offset.p)[i].dwResId == 0xFFFFFFFF) {
						ePLAYERCHARID chars[9];
						UINT n = populateSomeCharIdArray(chars);
						for (UINT k = 0; k < n; k++) {
							resources[resourceCnt].resType = (eRESTYPE)2;
							resources[resourceCnt].dwResId = chars[k];
							resourceCnt++;
						}
					} else {
						resources[resourceCnt].resType = ((Resource *)layout->resources.offset.p)[i].resType;
						resources[resourceCnt].dwResId = ((Resource *)layout->resources.offset.p + i)->dwResId & 0xFFFF;
						resourceCnt++;
					}
					Resource * done = (Resource *)layout->resources.offset.p + i;
					g_SaveData.WriteStateFlags((DWORD *)done->writes.offset.p, done->writes.count);
				}
			}
		}
		setupProgress = 2;
	}
	if (setupProgress == 2) {
		setupProgress = 3;
		nextSwitcherFunction = 0xE;
		SetGameFlags();
		SetManagerKinds(~layout->missionFlags[1], 0);
		SetManagerKinds(layout->missionFlags[1], 1);
		void * table;
		if (layout->portals_MAYBE.count > 0) {
			table = operator new(layout->portals_MAYBE.count * sizeof(*portalsAllocated));
			portalsAllocated = (Portal * __ptr32 *)table;
			memset(table, 0, layout->portals_MAYBE.count * sizeof(*portalsAllocated));
			for (UINT i = 0; i < layout->portals_MAYBE.count; i++) {
				portalsAllocated[i] = g_PortalManager.AddPortal(&((RaceSectionSource *)layout->portals_MAYBE.offset.p)[i],
					&((RaceSectionSource *)layout->portals_MAYBE.offset.p)[i].position);
			}
		}
		if (layout->planeRegions.count > 0) {
			table = operator new(layout->planeRegions.count * sizeof(*planeRegionsAllocated));
			planeRegionsAllocated = (PlaneRegion * __ptr32 *)table;
			memset(table, 0, layout->planeRegions.count * sizeof(*planeRegionsAllocated));
		}
		if (layout->boxRegionLists.count > 0) {
			table = operator new(layout->boxRegionLists.count * sizeof(*boxRegionListsAllocated));
			boxRegionListsAllocated = (BoxArea * __ptr32 *)table;
			memset(table, 0, layout->boxRegionLists.count * sizeof(*boxRegionListsAllocated));
		}
		if (layout->exitNameRegions.count > 0) {
			table = operator new(layout->exitNameRegions.count * sizeof(*exitNameRegionsAllocated));
			exitNameRegionsAllocated = (void * __ptr32 *)table;
			memset(table, 0, layout->exitNameRegions.count * sizeof(*exitNameRegionsAllocated));
		}
		if (layout->racePathLists.count > 0) {
			table = operator new(layout->racePathLists.count * sizeof(*racePathListsAllocated));
			racePathListsAllocated = (RacePath * __ptr32 *)table;
			memset(table, 0, layout->racePathLists.count * sizeof(*racePathListsAllocated));
		}
		if (layout->cameraRegions.count > 0) {
			table = operator new(layout->cameraRegions.count * sizeof(*cameraRegionsAllocated));
			cameraRegionsAllocated = (CameraRegion * __ptr32 *)table;
			memset(table, 0, layout->cameraRegions.count * sizeof(*cameraRegionsAllocated));
		}
		if (layout->deathWarps.count > 0) {
			table = operator new(layout->deathWarps.count * sizeof(*deathWarpsAllocated));
			deathWarpsAllocated = (DeathWarp * __ptr32 *)table;
			memset(table, 0, layout->deathWarps.count * sizeof(*deathWarpsAllocated));
		}
		if (layout->teleporters.count > 0) {
			table = operator new(layout->teleporters.count * sizeof(*teleportersAllocated));
			teleportersAllocated = (Teleporter * __ptr32 *)table;
			memset(table, 0, layout->teleporters.count * sizeof(*teleportersAllocated));
		}
		if (layout->challengeRegionLists.count != 0) {
			table = operator new(layout->challengeRegionLists.count * sizeof(*challengeRegionListsAllocated));
			challengeRegionListsAllocated = (ChallengeRegion * __ptr32 *)table;
			memset(table, 0, layout->challengeRegionLists.count * sizeof(*challengeRegionListsAllocated));
		}
		if (layout->enemyGroupLists_MAYBE.count != 0) {
			table = operator new(layout->enemyGroupLists_MAYBE.count * sizeof(ActIdList));
			enemyGroupListsAllocated = (ActIdList *)table;
			memset(table, 0, layout->enemyGroupLists_MAYBE.count * sizeof(ActIdList));
		}
		if (layout->objectLists.count != 0) {
			table = operator new(layout->objectLists.count * sizeof(ActIdList));
			objectListsAllocated = (ActIdList *)table;
			memset(table, 0, layout->objectLists.count * sizeof(ActIdList));
		}
		if (layout->stationaryCarsLists.count != 0) {
			table = operator new(layout->stationaryCarsLists.count * sizeof(ActIdList));
			stationaryCarsListsAllocated = (ActIdList *)table;
			memset(table, 0, layout->stationaryCarsLists.count * sizeof(ActIdList));
		}
		if (layout->pickupLists.count != 0) {
			table = operator new(layout->pickupLists.count * sizeof(DWORD));
			pickupListsAllocated = (DWORD *)table;
			memset(table, 0, layout->pickupLists.count * sizeof(DWORD));
		}
		if (layout->graffitiSouls.count != 0) {
			table = operator new(layout->graffitiSouls.count * sizeof(DWORD));
			graffitiSoulsAllocated = (DWORD *)table;
			memset(table, 0, layout->graffitiSouls.count * sizeof(DWORD));
		}
		if (layout->tagLists.count != 0) {
			table = operator new(layout->tagLists.count * sizeof(eACTID));
			tagListActIDs = (eACTID *)table;
			memset(table, 0, layout->tagLists.count * sizeof(eACTID));
		}
		if (layout->talkCharacters.count != 0) {
			table = operator new(layout->talkCharacters.count * sizeof(eACTID));
			talkCharactersAllocated = (eACTID *)table;
			memset(table, 0, layout->talkCharacters.count * sizeof(eACTID));
		}
		if (layout->pedestrianLists.count != 0) {
			table = operator new(layout->pedestrianLists.count * sizeof(DWORD));
			pedestrianListsAllocated = (DWORD *)table;
			memset(table, 0, layout->pedestrianLists.count * sizeof(DWORD));
		}
		if (layout->mysteryTapes.count != 0) {
			table = operator new(layout->mysteryTapes.count * sizeof(DWORD));
			mysteryTapesAllocated = (DWORD *)table;
			memset(table, 0, layout->mysteryTapes.count * sizeof(DWORD));
		}
		g_lpActMan->SetGlobal((eGLOBAL)0x19F, layout->global19FValue_MAYBE);
		g_lpActMan->SetGlobal(eGLOBAL_EXITMISSION_MAYBE, 0);
		((StageBin *)stageFile)->SetExtraTextures();
		g_CarriedBall.Reset();
		new CStageObjectManager(this, eACTID_STAGEOBJECTMANAGER, (eACTFLAG)0, -1);
		UINT * dst = profKModeSettings;
		dst[0] = g_profKModeSettings[layout->professorKMode][0];
		dst[1] = g_profKModeSettings[layout->professorKMode][1];
		dst[2] = g_profKModeSettings[layout->professorKMode][2];
		dst[3] = g_profKModeSettings[layout->professorKMode][3];
		charIdsInPlayCnt = 0;
		TearDown();
		SetFadeEndColour(0, (1.0f / 60.0f));
		g_lpActMan->SetGlobal((eGLOBAL)10, 0);
	}
	return setupProgress;
}

// Address: 0x00051FC0
// Status: matching
// The default mode of the state machine: runs the state's member, then
// draws the texts.
void CMission::Exec0Default() {
	playerFieldsSet = 0;
	if (playerFieldsFrames > 0) {
		setManyPlayerStateFieldsToOne();
		playerFieldsFrames--;
	}
	if (nextSwitcherFunction < 0x77) {
		SwitcherMethod method = fMissionDefaultMethods[nextSwitcherFunction];
		if (method != NULL) {
			(this->*method)();
		}
		DrawTextForFrame();
	}
}

// Address: 0x00052010
// Status: matching
// The event mode: runs the state's member (no text drawing).
void CMission::Exec0Event() {
	playerFieldsSet = 0;
	if (playerFieldsFrames > 0) {
		setManyPlayerStateFieldsToOne();
		playerFieldsFrames--;
	}
	if (nextSwitcherFunction < 0x77) {
		SwitcherMethod method = fMissionEventMethods[nextSwitcherFunction];
		if (method != NULL) {
			(this->*method)();
		}
	}
}

// Address: 0x00052050
// Status: matching
// The covered pause mode: runs the state's member.
void CMission::Exec0CoveredPause() {
	playerFieldsSet = 0;
	if (playerFieldsFrames > 0) {
		setManyPlayerStateFieldsToOne();
		playerFieldsFrames--;
	}
	if (nextSwitcherFunction < 0x77) {
		SwitcherMethod method = fMissionCoveredPauseMethods[nextSwitcherFunction];
		if (method != NULL) {
			(this->*method)();
		}
	}
}

// Address: 0x00052090
// Status: matching
// The uncovered pause mode: runs the state's member.
void CMission::Exec0UncoveredPause() {
	playerFieldsSet = 0;
	if (playerFieldsFrames > 0) {
		setManyPlayerStateFieldsToOne();
		playerFieldsFrames--;
	}
	if (nextSwitcherFunction < 0x77) {
		SwitcherMethod method = fMissionUncoveredPauseMethods[nextSwitcherFunction];
		if (method != NULL) {
			(this->*method)();
		}
	}
}

// Address: 0x000520D0
// Status: matching
// State 1: when the mission bin is loaded, registers it as a resource and
// takes it (state 3, or 2 when the constructor argument is set).
void CMission::WaitMssnBin() {
	if (FileCheck(eFILETYPE_MISSIONBIN, missionId)) {
		g_ResourceManager.CreateResource((eRESTYPE)0, missionId);
		layout = (MissionBin *)FileGet(eFILETYPE_MISSIONBIN, missionId, 0, 0);
		HostMissionFile(this, layout, missionId);
		NetDoorsMission(layout, missionId);
		stageId = layout->stageId;
		setupProgress = 1;
		nextSwitcherFunction = (someCtorArg != 0) ? 2 : 3;
	}
}

// Address: 0x00052150
// Status: matching
// State 4: when the mission data is loaded, registers it as a resource.
void CMission::WaitMssnDat() {
	if (FileCheck(eFILETYPE_MISSIONDAT, missionId)) {
		g_ResourceManager.CreateResource((eRESTYPE)0x1D, missionId);
		nextSwitcherFunction = 5;
	}
}

// Address: 0x000521B0
// Status: matching
// State 7: lists the resources of the bin, as setupFromBin does, and hands
// the list to the resource manager.
// The character test is an if that sets `unlocked` (TRUE by default): written
// as one condition, the result is tested with test eax,eax instead of the
// original's cmp eax,ebx against the zero register.
void CMission::ReadResourceList() {
	resources = (Resource *)operator new((layout->resources.count + 9) * sizeof(Resource));
	resourceCnt = 0;
	for (UINT i = 0; i < layout->resources.count; i++) {
		Resource * res = (Resource *)layout->resources.offset.p + i;
		if (g_SaveData.CheckFlagConditions((DWORD *)res->conditions.offset.p, ((Resource *)layout->resources.offset.p)[i].conditions.count)) {
			res = (Resource *)layout->resources.offset.p + i;
			BOOL unlocked = TRUE;
			if (res->resType == 2 && (res->dwResId & 0x80000000) != 0 && res->dwResId != 0xFFFFFFFF) {
				unlocked = g_SaveData.IsCharacterUnlocked((ePLAYERCHARID)(res->dwResId & 0xFF));
			}
			if (unlocked) {
				if (((Resource *)layout->resources.offset.p)[i].resType == 2 && ((Resource *)layout->resources.offset.p)[i].dwResId == 0xFFFFFFFF) {
					ePLAYERCHARID chars[9];
					UINT n = populateSomeCharIdArray(chars);
					for (UINT k = 0; k < n; k++) {
						resources[resourceCnt].resType = (eRESTYPE)2;
						resources[resourceCnt].dwResId = chars[k];
						resourceCnt++;
					}
				} else {
					resources[resourceCnt].resType = ((Resource *)layout->resources.offset.p)[i].resType;
					resources[resourceCnt].dwResId = ((Resource *)layout->resources.offset.p + i)->dwResId & 0xFFFF;
					resourceCnt++;
				}
				Resource * done = (Resource *)layout->resources.offset.p + i;
				g_SaveData.WriteStateFlags((DWORD *)done->writes.offset.p, done->writes.count);
			}
		}
	}
	g_ResourceManager.FreeUnusedResources(resources, resourceCnt);
	resourcePendingIndex = 0;
	resourceLoading = 0;
	nextSwitcherFunction = 8;
}

// Address: 0x00052350
// Status: matching
// A while loop over the index (its guard keeps resourceCnt in ebx for the test
// after the loop, the loop test reloads it) around a for loop over the list that
// indexes the wanted record at each use: a pointer local for it gives the loop
// test a copy of the index (`mov eax,edx; cmp eax,ecx`). A do-while or a break
// test on the count shares ebx with the loop test instead (lea eax,[edx+1]); a
// `while (head)` outer loop is rotated and hoists the resources pointer.
// State 8: loads the listed resources one at a time. A resource already in
// the manager's list is skipped; the first missing one is queued (resourceLoading
// is set while it loads) and registered when it has arrived.
void CMission::LoadResources() {
	if (resourceLoading != 0) {
		if (FileCheck((eFILETYPE)resources[resourcePendingIndex].resType, resources[resourcePendingIndex].dwResId)) {
			DWORD id = resources[resourcePendingIndex].dwResId;
			eRESTYPE type = resources[resourcePendingIndex].resType;
			g_ResourceManager.CreateResource(type, id);
			resourcePendingIndex++;
			resourceLoading = 0;
		}
		if (resourceLoading != 0) {
			return;
		}
	}
	while (resourcePendingIndex < resourceCnt) {
		ResourceNode * node;
		for (node = g_ResourceManager.m_lpFront; node != NULL; node = node->lpNext) {
			if (node->resType == resources[resourcePendingIndex].resType && node->dwResId == resources[resourcePendingIndex].dwResId) {
				break;
			}
		}
		if (node == NULL) {
			break;
		}
		resourcePendingIndex++;
	}
	if (resourcePendingIndex < resourceCnt) {
		if (IsReadPending()) {
			return;
		}
		if (!FileQueue((eFILETYPE)resources[resourcePendingIndex].resType, resources[resourcePendingIndex].dwResId)) {
			return;
		}
		resourceLoading = 1;
		return;
	}
	nextSwitcherFunction = 9;
}

// Address: 0x00052460
// Status: matching
// State 10: when the stage file is loaded, registers it as a resource and takes it.
void CMission::WaitStage1() {
	if (FileCheck(eFILETYPE_STAGE1, layout->stageId)) {
		g_ResourceManager.CreateResource((eRESTYPE)3, layout->stageId);
		stageFile = FileGet(eFILETYPE_STAGE1, layout->stageId, 0, 0);
		NetDoorsStage((StageBin *)stageFile, missionId);
		nextSwitcherFunction = 0xB;
	}
}

// Address: 0x000524E0
// Status: matching
// Plays the event of the blocking command (id 0x1DDB) and waits for it (state 0x13).
void CMission::playEvent_1() {
	new Event(this, eACTID_EVENT, (eACTFLAG)0x20, currentBlockingCmd->args[0].i);
	setManyPlayerStateFieldsToOne();
	nextSwitcherFunction = 0x13;
}

// Address: 0x00052560
// Status: matching
// The event is over: writes the command's flags, frees the event file and
// returns to the state saved by the command.
void CMission::playEvent_2() {
	g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p, currentBlockingCmd->header.writes.count);
	g_ResourceManager.FreeResource((eRESTYPE)9, currentBlockingCmd->args[0].i);
	setManyPlayerStateFieldsToOne();
	nextSwitcherFunction = returnSwitcherFunction;
}

// Address: 0x000525B0
// Status: matching
// Game over screen, first step: hands the timer to the player, shows the
// camera's overlay and drops the mission's actions (state 0x17).
void CMission::gameOverIfDeadOrLost_3() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			player->m_dwSomeOnscreenTimerTimestamp_MAYBE = m_dwOnscreenTimerFrames;
		}
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			ShowWindowMenu(camera->textOverlayID_MAYBE, currentBlockingCmd->args[1].i);
		}
	}
	FreeBinData();
	EndAllEffects();
	setDeleteSomePlayerStates();
	nextSwitcherFunction = 0x17;
}

// Address: 0x00052640
// Status: matching
// Victory dance, last step: gives the command's player the destination of the
// coordinates entry in argument 1 as its block, hands it the onscreen timer
// and shows the camera's overlay.
void CMission::victoryDance_5() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		int coordIndex = currentBlockingCmd->args[1].i;
		int slot = currentBlockingCmd->args[0].i;
		CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &includesPosAndAngles + slot;
		*member = child->perPlayer[slot];
		if (coordIndex >= 0) {
			Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
			member->state = 0xA;
			vCopy(&member->startPosMaybe, &coord->startPos);
			vCopy(&member->startAngleX, coord->startAngles);
		}
		g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
		g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_ENDPOS + slot), 0);
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			player->m_dwSomeOnscreenTimerTimestamp_MAYBE = m_dwOnscreenTimerFrames;
		}
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			Clear(camera->textOverlayID_MAYBE, currentBlockingCmd->args[2].i);
		}
	}
	EndAllEffects();
	setDeleteSomePlayerStates();
	nextSwitcherFunction = 0x1d;
}

// Address: 0x00052780
// Status: matching
// Talk event, first step: clears the talk globals 0x193-0x197, stands the
// first player at the talk character (the character's live action learns the
// player's position, the player faces the character's matrix) and starts the
// talk event object (id 0x1DDE); waits in state 0x1F.
void CMission::playTalkEvent_1() {
	ClearGameFlags();
	SetManagerKinds(0xFFFFFFFF, 0);
	g_lpActMan->SetGlobal((eGLOBAL)0x193, 0xFFFFFFFF);
	g_lpActMan->SetGlobal((eGLOBAL)0x194, 0xFFFFFFFF);
	g_lpActMan->SetGlobal((eGLOBAL)0x195, 0xFFFFFFFF);
	g_lpActMan->SetGlobal((eGLOBAL)0x196, 0xFFFFFFFF);
	g_lpActMan->SetGlobal((eGLOBAL)0x197, 0);
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
	if (state != NULL) {
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player != NULL) {
			TalkCharLive * talk = (TalkCharLive *)g_lpActMan->GetAction(
				talkCharactersAllocated[currentBlockingCmd->args[1].i]);
			if (talk != NULL) {
				talk->StartTalk(&player->position);
			}
		}
		D3DVECTOR translation;
		PushMatrix();
		LoadMatrix((float *)((TalkCharacter *)layout->talkCharacters.offset.p)[currentBlockingCmd->args[1].i].matrix);
		TransformVertex(&translation.x, NULL);
		PopMatrix();
		state->TurnTowards(&translation, 7, 0);
	}
	new CTalkEvent(this, eACTID_TALKEVENT, (eACTFLAG)0x10, currentBlockingCmd->args[0].i,
		((TalkCharacter *)layout->talkCharacters.offset.p)[currentBlockingCmd->args[1].i].event,
		(float *)((TalkCharacter *)layout->talkCharacters.offset.p)[currentBlockingCmd->args[1].i].matrix,
		yesNoResponses);
	OpenBars(0);
	setManyPlayerStateFieldsToOne();
	playerFieldsFrames = 2;
	nextSwitcherFunction = 0x1F;
}

// Address: 0x00052950
// Status: matching
// Talk event, second step: a player whose pad is gone sends the mission to
// state 0x20; otherwise, once the talk event object is gone, ends the talk.
void CMission::playTalkEvent_2() {
	UINT controller;
	if (getSomeController_MAYBE(&controller) && playerFieldsSet == 0) {
		g_activeController_MAYBE = controller;
		nextSwitcherFunction = 0x20;
		return;
	}
	if (g_lpActMan->GetAction(eACTID_TALKEVENT) == NULL) {
		g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p, currentBlockingCmd->header.writes.count);
		nextSwitcherFunction = returnSwitcherFunction;
		TalkCharLive * talk = (TalkCharLive *)g_lpActMan->GetAction(
			talkCharactersAllocated[currentBlockingCmd->args[1].i]);
		if (talk != NULL) {
			talk->StopTalk();
		}
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
		if (state != NULL) {
			state->ResetState();
		}
		SetGameFlags();
		SetManagerKinds(~layout->missionFlags[1], 0);
		SetManagerKinds(layout->missionFlags[1], 1);
		setManyPlayerStateFieldsToOne();
		playerFieldsFrames = 1;
		CloseBars(0);
	}
}

// Address: 0x00052A50
// Status: matching
// Results, step 1: a player whose character is among the ones in play gets
// the destination of the coordinates entry in argument 0 and the win overlay;
// the others are put in state 0xC and have their overlay answered.
void CMission::ResultsStep1() {
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		if (state->state == 0xB) {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
			if (camera != NULL && MenuSelection_MAYBE(camera->textOverlayID_MAYBE) >= 0) {
				ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
			}
		} else {
			if (charInPlay((UINT)player->team)) {
				int coordIndex = currentBlockingCmd->args[0].i;
				int slot = state->controllerIndex;
				CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
				SomePerPlayerObjMember * member = &includesPosAndAngles + slot;
				*member = child->perPlayer[slot];
				if (coordIndex >= 0) {
					Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
					member->state = 0xA;
					vCopy(&member->startPosMaybe, &coord->startPos);
					vCopy(&member->startAngleX, coord->startAngles);
				}
				g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
				g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_ENDPOS + slot), 0);
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					Clear(camera->textOverlayID_MAYBE, 0xE);
				}
			} else {
				state->state = 0xC;
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					ShowWindowMenu(camera->textOverlayID_MAYBE, 9);
				}
			}
		}
	}
	EndAllEffects();
	nextSwitcherFunction = 0x37;
}

// Address: 0x00052C50
// Status: matching
// Waits for the action in copSpawnViewActID to be gone, then ends the command.
void CMission::WaitForAction() {
	if (g_lpActMan->GetAction((eACTID)copSpawnViewActID) == NULL) {
		setManyPlayerStateFieldsToOne();
		g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p, currentBlockingCmd->header.writes.count);
		nextSwitcherFunction = returnSwitcherFunction;
	}
}

// Address: 0x00052CA0
// Status: matching
// Pause options, first step: the command's pause type (argument 8) selects the
// window colour; types other than 0 to 0xC leave the mission as it is.
void CMission::setPauseOpts_1() {
	switch (currentBlockingCmd->args[8].i) {
	case 0:
	case 2:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
		MakePauseWindow(0);
		g_lpActMan->setUncoveredPauseNextFrame(1);
		nextSwitcherFunction = 0x3D;
		break;
	case 1:
		MakePauseWindow(0x80000000);
		g_lpActMan->setUncoveredPauseNextFrame(1);
		nextSwitcherFunction = 0x3D;
		break;
	}
	setManyPlayerStateFieldsToOne();
}

// Address: 0x00052D10
// Status: matching
// Results, step 2: counts the players with a character and the distinct
// characters among them (the list stores the position, not the character:
// an original defect), then as ResultsStep1, except that the coordinates entry
// is the next one of argument 1 for each player and the overlay depends on
// whether every player has one.
void CMission::ResultsStep2() {
	UINT withChild = 0;
	UINT distinct = 0;
	UINT list[4];
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		withChild++;
		UINT k;
		for (k = 0; k < distinct; k++) {
			if (list[k] == (UINT)player->team) {
				break;
			}
		}
		if (k < distinct) {
			continue;
		}
		list[distinct] = k;
		distinct++;
	}
	int next = 0;
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		if (state->state == 0xB) {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
			if (camera != NULL && MenuSelection_MAYBE(camera->textOverlayID_MAYBE) >= 0) {
				ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
			}
		} else {
			if (charInPlay((UINT)player->team)) {
				int slot = state->controllerIndex;
				int coordIndex = currentBlockingCmd->args[1].i + next;
				next++;
				CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
				SomePerPlayerObjMember * member = &includesPosAndAngles + slot;
				*member = child->perPlayer[slot];
				if (coordIndex >= 0) {
					Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
					member->state = 0xA;
					vCopy(&member->startPosMaybe, &coord->startPos);
					vCopy(&member->startAngleX, coord->startAngles);
				}
				g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
				g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_ENDPOS + slot), 0);
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					if (withChild == distinct) {
						Clear(camera->textOverlayID_MAYBE, 0xE);
					} else {
						Clear(camera->textOverlayID_MAYBE, 0x14);
					}
				}
			} else {
				state->state = 0xC;
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					if (withChild == distinct) {
						ShowWindowMenu(camera->textOverlayID_MAYBE, 9);
					} else {
						ShowWindowMenu(camera->textOverlayID_MAYBE, 0xB);
					}
				}
			}
		}
	}
	EndAllEffects();
	nextSwitcherFunction = 0x47;
}

// Address: 0x00052FC0
// Status: matching
// The flag write and the state change are written in both branches (VC7 merges
// them); written once after the if/else, `mov ecx, g_SaveData` comes after both
// argument pushes instead of between them.
// Results, wait: when a player's overlay has been answered (a menu choice for
// the characters not in play, IsWindowClearScreenGone for the others) writes the
// command's flags and goes on to state 0x69.
void CMission::WaitForOverlayAnswer() {
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera == NULL) {
			continue;
		}
		if (charInPlay((UINT)player->team)) {
			if (IsWindowClearScreenGone(camera->textOverlayID_MAYBE)) {
				Cmd * cmd = currentBlockingCmd;
				g_SaveData.WriteStateFlags((DWORD *)cmd->header.writes.offset.p, cmd->header.writes.count);
				nextSwitcherFunction = 0x69;
				return;
			}
		} else {
			if (MenuSelection_MAYBE(camera->textOverlayID_MAYBE) >= 0) {
				Cmd * cmd = currentBlockingCmd;
				g_SaveData.WriteStateFlags((DWORD *)cmd->header.writes.offset.p, cmd->header.writes.count);
				nextSwitcherFunction = 0x69;
				return;
			}
		}
	}
}

// Address: 0x000530A0
// Status: matching
// Sends each player in state 0 along the command's path (argument 2) and,
// for the characters in play, shows the overlay (the same one whatever the
// number of players: both branches of the original read the same field).
void CMission::SendPlayersAlongPath() {
	UINT playerCount = 0;
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			if (g_lpActMan->GetAction(state->childActID) != NULL) {
				playerCount++;
			}
		}
	}
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL || state->state != 0) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		UINT slot = state->controllerIndex;
		CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &perPlayer[slot];
		*member = child->perPlayer[slot];
		void * path = &((BinPlayerPath *)layout->playerPaths.offset.p)[currentBlockingCmd->args[2].i];
		member->state = 4;
		member->inputRecord = NULL;
		member->path = path;
		child->perPlayer[slot] = *member;
		g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
		g_lpActMan->SetGlobal((eGLOBAL)(205 + slot), 1);
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			if (charInPlay((UINT)player->team)) {
				if (playerCount > 2) {
					Clear(camera->textOverlayID_MAYBE, 0x15);
				} else {
					Clear(camera->textOverlayID_MAYBE, 0x15);
				}
			}
		}
	}
	frameCountdown = 180;
	nextSwitcherFunction = 0x49;
}

// Address: 0x00053270
// Status: matching
// As ResultsStep2 without the counts: the overlay of a player in play is 0x14,
// of the others it is answered with 0xB.
void CMission::PlaceResultPlayers() {
	int next = 0;
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		if (state->state == 0xB) {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
			if (camera != NULL && MenuSelection_MAYBE(camera->textOverlayID_MAYBE) >= 0) {
				ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
			}
		} else {
			if (charInPlay((UINT)player->team)) {
				int slot = state->controllerIndex;
				int coordIndex = currentBlockingCmd->args[1].i + next;
				next++;
				CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
				SomePerPlayerObjMember * member = &includesPosAndAngles + slot;
				*member = child->perPlayer[slot];
				if (coordIndex >= 0) {
					Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
					member->state = 0xA;
					vCopy(&member->startPosMaybe, &coord->startPos);
					vCopy(&member->startAngleX, coord->startAngles);
				}
				g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
				g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_ENDPOS + slot), 0);
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					Clear(camera->textOverlayID_MAYBE, 0x14);
				}
			} else {
				state->state = 0xC;
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					ShowWindowMenu(camera->textOverlayID_MAYBE, 0xB);
				}
			}
		}
	}
	EndAllEffects();
	nextSwitcherFunction = 0x4D;
}

// Address: 0x00053480
// Status: matching
// Results, step 3: as PlaceResultPlayers after a first pass that looks up each
// player's character and discards it.
void CMission::ResultsStep3() {
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			g_lpActMan->GetAction(state->childActID);
		}
	}
	int next = 0;
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		if (state->state == 0xB) {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
			CSysTagManagerChild * tag;
			if (camera != NULL && MenuSelection_MAYBE(camera->textOverlayID_MAYBE) >= 0
				&& (tag = g_lpTagManager.FindTag(player->backTagId)) != NULL) {
				if (tag->stamina > 0.0f) {
					ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
				} else {
					ShowWindowMenu(camera->textOverlayID_MAYBE, 0xB);
				}
			}
		} else {
			if (charInPlay((UINT)player->team)) {
				int slot = state->controllerIndex;
				int coordIndex = currentBlockingCmd->args[1].i + next;
				next++;
				CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
				SomePerPlayerObjMember * member = &includesPosAndAngles + slot;
				*member = child->perPlayer[slot];
				if (coordIndex >= 0) {
					Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
					member->state = 0xA;
					vCopy(&member->startPosMaybe, &coord->startPos);
					vCopy(&member->startAngleX, coord->startAngles);
				}
				g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
				g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_ENDPOS + slot), 0);
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					Clear(camera->textOverlayID_MAYBE, 0x14);
				}
			} else {
				state->state = 0xC;
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					ShowWindowMenu(camera->textOverlayID_MAYBE, 0xB);
				}
			}
		}
	}
	EndAllEffects();
	nextSwitcherFunction = 0x51;
}

// Address: 0x00053700
// Status: matching
// Results, step 4: as ResultsStep2 (the counts decide the overlay), then state 0x57.
void CMission::ResultsStep4() {
	UINT withChild = 0;
	UINT distinct = 0;
	UINT list[4];
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		withChild++;
		UINT k;
		for (k = 0; k < distinct; k++) {
			if (list[k] == (UINT)player->team) {
				break;
			}
		}
		if (k < distinct) {
			continue;
		}
		list[distinct] = k;
		distinct++;
	}
	int next = 0;
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state == NULL) {
			continue;
		}
		CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
		if (player == NULL) {
			continue;
		}
		if (state->state == 0xB) {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
			if (camera != NULL && MenuSelection_MAYBE(camera->textOverlayID_MAYBE) >= 0) {
				ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
			}
		} else {
			if (charInPlay((UINT)player->team)) {
				int slot = state->controllerIndex;
				int coordIndex = currentBlockingCmd->args[1].i + next;
				next++;
				CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
				SomePerPlayerObjMember * member = &includesPosAndAngles + slot;
				*member = child->perPlayer[slot];
				if (coordIndex >= 0) {
					Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
					member->state = 0xA;
					vCopy(&member->startPosMaybe, &coord->startPos);
					vCopy(&member->startAngleX, coord->startAngles);
				}
				g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
				g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_ENDPOS + slot), 0);
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					if (withChild == distinct) {
						Clear(camera->textOverlayID_MAYBE, 0xE);
					} else {
						Clear(camera->textOverlayID_MAYBE, 0x14);
					}
				}
			} else {
				state->state = 0xC;
				PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
				if (camera != NULL) {
					if (withChild == distinct) {
						ShowWindowMenu(camera->textOverlayID_MAYBE, 9);
					} else {
						ShowWindowMenu(camera->textOverlayID_MAYBE, 0xB);
					}
				}
			}
		}
	}
	EndAllEffects();
	nextSwitcherFunction = 0x57;
}

// Address: 0x000539B0
// Status: matching
// Exit, instant, step 1: starts the next mission and fades from black.
void CMission::exitInstant_1() {
	createMission(chapter, nextIdDigits34, TRUE);
	SetFadeStartColour(0xFF000000);
	nextSwitcherFunction = 0x5E;
}

// Address: 0x000539E0
// Status: matching
// Exit, instant, step 2: when the next mission has begun loading, tells the
// manager and ends this mission.
void CMission::exitInstant_2() {
	setManyPlayerStateFieldsToOne();
	CMission * next = nextMission();
	if (next != NULL && next->setupProgress >= 1) {
		g_lpActMan->SetGlobal((eGLOBAL)10, 1);
		if (this != NULL) {
			SetDelete(this);
			SetDeleteChild(m_lpChild);
		}
	}
}

// Address: 0x00053A30
// Status: matching
// Exit, fade to load, step 1: starts the fade to black and the next mission.
void CMission::exitFadeToLoad_1() {
	SetFadeEndColour(0xFF000000, 1.0f / 60.0f);
	createMission(chapter, nextIdDigits34, TRUE);
	nextSwitcherFunction = 0x60;
}

// Address: 0x00053A60
// Status: matching
// Exit, cut to load, step 1: covers the screen with the pause and starts the
// next mission.
void CMission::exitCutToLoad_1() {
	g_lpActMan->setCoveredPauseNextFrame(TRUE);
	createMission(chapter, nextIdDigits34, TRUE);
	setManyPlayerStateFieldsToOne();
	nextSwitcherFunction = 0x62;
}

// Address: 0x00053AA0
// Status: matching
// Exit, cut to load, step 2: when the next mission has begun loading, ends
// this mission.
void CMission::exitCutToLoad_2() {
	CMission * next = nextMission();
	if (next != NULL && next->setupProgress >= 1) {
		g_lpActMan->SetGlobal((eGLOBAL)10, 0);
		g_lpActMan->setCoveredPauseNextFrame(FALSE);
		if (this != NULL) {
			SetDelete(this);
			SetDeleteChild(m_lpChild);
		}
	}
}

// Address: 0x00053AF0
// Status: matching
// Exit, no new mission, step 1.
void CMission::exitNoNewMission_1() {
	setManyPlayerStateFieldsToOne();
	nextSwitcherFunction = 100;
}

// Address: 0x00053B10
// Status: matching
// Exit, no new mission, step 2: no next mission, and this one ends.
void CMission::exitNoNewMission_2() {
	setManyPlayerStateFieldsToOne();
	g_lpActMan->SetGlobal(eGLOBAL_NEXTMISSIONDIGITS34, 0xFFFFFFFF);
	if (this != NULL) {
		SetDelete(this);
		SetDeleteChild(m_lpChild);
	}
}

// Address: 0x00053B40
// Status: matching
// Exit, next chapter: advances the chapter and clears the mission's state
// flags and the clutch timer. After chapter 9 it fades out and hands over to
// director function 0x34 (state 0x66); otherwise the next mission is the
// first of the new chapter (0x60) and this one ends.
void CMission::exitNextChapter() {
	g_SaveData.IncreaseChapter();
	g_SaveData.ClearStateFlags(1);
	g_SaveData.ResetTimer(eTIMER_CLUTCH);
	if (g_SaveData.GetReturnChapterNo() == 9) {
		SetFadeEndColour(0xFF000000, 1.0f / 60.0f);
		g_lpActMan->SetGlobal(eGLOBAL_NEXTMISSIONDIGITS34, 0xFFFFFFFF);
		g_lpActMan->SetGlobal((eGLOBAL)0x199, 0x34);
		nextSwitcherFunction = 0x66;
		return;
	}
	g_lpActMan->SetGlobal(eGLOBAL_CHAPTER, g_SaveData.GetReturnChapterNo());
	g_lpActMan->SetGlobal(eGLOBAL_NEXTMISSIONDIGITS34, 0x60);
	if (this != NULL) {
		SetDelete(this);
		SetDeleteChild(m_lpChild);
	}
	setManyPlayerStateFieldsToOne();
}

// Address: 0x00053C00
// Status: matching
// Exit to the menu's selected mission: fades out and starts the mission the
// menu chose.
void CMission::exitToMenuSelectedMission_1() {
	SetFadeEndColour(0xFF000000, 1.0f / 60.0f);
	createMission(chapter, g_lpActMan->GetGlobal(eGLOBAL_MENUSELECTEDMISSIONDIGITS34), TRUE);
	nextSwitcherFunction = 0x68;
}

// Address: 0x00053C40
// Status: matching
// Exit, fade to load, step 2: ends this mission when the unknown allocated
// object exists and the next mission has begun loading.
void CMission::exitFadeToLoad_2() {
	if (getSomeUnknownAllocated_0x6Field()) {
		CMission * next = nextMission();
		if (next != NULL && next->setupProgress >= 1) {
			g_lpActMan->SetGlobal((eGLOBAL)10, 0);
			if (this != NULL) {
				SetDelete(this);
				SetDeleteChild(m_lpChild);
			}
		}
	}
}

// Address: 0x00053C90
// Status: matching
// Covers the screen and starts the mission of this one's own chapter named
// by idDigits34.
void CMission::CreateNextMission() {
	g_lpActMan->setCoveredPauseNextFrame(TRUE);
	createMission(chapter, idDigits34, FALSE);
	setManyPlayerStateFieldsToOne();
	nextSwitcherFunction = 0x6C;
}

// Address: 0x00053CD0
// Status: matching
// Waits until the next mission has finished loading (setupProgress 2), lets
// the manager reset the globals and ends this mission.
void CMission::WaitNextMission() {
	CMission * next = nextMission();
	if (next != NULL && next->setupProgress >= 2) {
		g_lpActMan->SetGlobal((eGLOBAL)10, 1);
		CMissionManager * mgr = (CMissionManager *)g_lpActMan->GetAction(eACTID_MISSIONMANAGER);
		mgr->needsToResetSomeGlobals = 1;
		g_lpActMan->setCoveredPauseNextFrame(FALSE);
		if (this != NULL) {
			SetDelete(this);
			SetDeleteChild(m_lpChild);
		}
	}
}

// port: the spawn position a character change stands the player at. The game reads the global the player keeps while
// in a save point's volume, and the player sets it to -1 on leaving: with -1 here the position is the entry before the
// table on the Xbox and 4 GB past it on x64 (a crash in CPlayerHolder). So the index is the one the menu opened with
// (RunCmdsNoBlocking), and the mission's first position when that is no entry either.
static DWORD s_menuSpawn = (DWORD)-1;
static DWORD MenuSpawn(DWORD count) {
	DWORD spawn = s_menuSpawn;
	if (spawn >= count) spawn = g_lpActMan->GetGlobal(eGLOBAL_SPAWNPOSINDEXALSO_MAYBE);
	if (spawn >= count) spawn = 0;
	return spawn;
}

// Address: 0x00053D40
// Status: matching
// Makes the child that stands the player at the spawn position (the coordinates
// entry of the spawn position index) and goes on to state 0x70.
void CMission::MakeSpawnChild() {
	g_lpActMan->setCoveredPauseNextFrame(FALSE);
	g_lpActMan->setEventNextFrame(TRUE);
	childActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONCHILD_MIN, eACTID_MISSIONCHILD_MAX);
	DWORD spawn = MenuSpawn(layout->coordinates.count);
	new CMissionChild1(this, childActID, eFLAGLIST_MISSION, &((Coordinates *)layout->coordinates.offset.p)[spawn].startPos, ((Coordinates *)layout->coordinates.offset.p)[spawn].startAngles);
	g_lpActMan->SetGlobal(eGLOBAL_SPAWNPOSINDEX_BASE, spawn);
	nextSwitcherFunction = 0x70;
}

// Address: 0x00053E20
// Status: matching
// Waits for the child to be gone; a button press (bits 1 or 4) ends it. When
// it is gone, frees the player resource and gives player 1 the character the
// global names.
void CMission::WaitDestructChild1() {
	BOOL pressed = FALSE;
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 5) {
		pressed = TRUE;
	}
	CActBase * child = g_lpActMan->GetAction(childActID);
	if (child != NULL) {
		if (pressed) {
			child->SetDelete(child);
			child->SetDeleteChild(child->m_lpChild);
		}
	} else {
		g_ResourceManager.FreeResource((eRESTYPE)1, 0);
		g_lpActMan->SetGlobal(eGLOBAL_CHARID_P1, g_lpActMan->GetGlobal(eGLOBAL_SOMECHARID));
		nextSwitcherFunction = 0x71;
	}
}

// Address: 0x00053EA0
// Status: matching
// When the current player file is loaded, registers it as a resource, ends
// the child and goes on to state 0x73.
void CMission::RegisterPlayerFile() {
	if (FileCheck((eFILETYPE)1, 0)) {
		g_ResourceManager.CreateResource((eRESTYPE)1, 0);
		CActBase * child = g_lpActMan->GetAction(childActID);
		if (child != NULL) {
			child->SetDelete(child);
			child->SetDeleteChild(child->m_lpChild);
		}
		nextSwitcherFunction = 0x73;
	}
}

// Address: 0x00053F20
// Status: matching
// Covers the screen with the pause, leaves the event state and starts the
// mission of this one's chapter named by idDigits34.
void CMission::CreateEventCoveredPause() {
	g_lpActMan->setCoveredPauseNextFrame(TRUE);
	g_lpActMan->setEventNextFrame(FALSE);
	createMission(chapter, idDigits34, FALSE);
	nextSwitcherFunction = 0x76;
}

// Address: 0x00053F60
// Status: matching
// Waits until the next mission has finished loading (setupProgress 2), then
// uncovers the pause and ends this mission.
void CMission::DeleteWhenNextMssnReady() {
	CMission * next = nextMission();
	if (next != NULL && next->setupProgress >= 2) {
		g_lpActMan->setCoveredPauseNextFrame(FALSE);
		g_lpActMan->SetGlobal((eGLOBAL)10, 1);
		if (this != NULL) {
			SetDelete(this);
			SetDeleteChild(m_lpChild);
		}
	}
}

// Address: 0x000564C0
// Status: matching
// Victory dance, exit: once the player's camera has finished its overlay,
// writes the command's flags and leaves through exit 3.
void CMission::victoryDance_6() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(
		(eACTID)(currentBlockingCmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
	if (state != NULL) {
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			if (IsWindowClearScreenGone(camera->textOverlayID_MAYBE)) {
				g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p,
					currentBlockingCmd->header.writes.count);
				handleMssnExit(currentBlockingCmd->args[3].i);
			}
		}
	}
}

// Address: 0x00056540
// Status: matching
// Leaves through exit 0 once the unknown allocated object says the fade is over.
void CMission::LeaveAfterFade() {
	if (getSomeUnknownAllocated_0x6Field()) {
		g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p,
			currentBlockingCmd->header.writes.count);
		handleMssnExit(currentBlockingCmd->args[0].i);
	}
}

// Address: 0x00056580
// Status: matching
// Ends the character select: deletes the two preview children (0x12AD, 0x12AE),
// tells the selection (0x12AC) which character the command names and resumes.
void CMission::EndCharacterSelect() {
	CActBase * child = g_lpActMan->GetAction(eACTID_CHARPREVIEWTEXTURE);
	if (child != NULL) {
		child->SetDelete(child);
		child->SetDeleteChild(child->m_lpChild);
	}
	child = g_lpActMan->GetAction(eACTID_CHARPREVIEWVIEW);
	if (child != NULL) {
		child->SetDelete(child);
		child->SetDeleteChild(child->m_lpChild);
	}
	CCharacterSelect * select = (CCharacterSelect *)g_lpActMan->GetAction(eACTID_CHARACTERSELECT);
	if (select != NULL) {
		select->PlaceSelectedPlayer(currentBlockingCmd->args[0].i);
	}
	setManyPlayerStateFieldsToOne();
	selectButtonPressed = 0;
	selectFadeStarted = 0;
	nextSwitcherFunction = 0x3F;
}

// Address: 0x00056620
// Status: matching
// Waits in the character select: a button press (bits 1 or 4) or a finished
// selection starts the fade out (selectFadeStarted), and when the fade is over the
// mission leaves through exit 1.
void CMission::WaitCharacterSelect() {
	if (selectButtonPressed == 0 && (g_activeControllerInput_MAYBE.pressedButtonMask & 5)) {
		selectButtonPressed = 1;
	}
	CCharacterSelect * select = (CCharacterSelect *)g_lpActMan->GetAction(eACTID_CHARACTERSELECT);
	if (select != NULL) {
		if (selectFadeStarted != 0) {
			if (getSomeUnknownAllocated_0x6Field()) {
				g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p,
					currentBlockingCmd->header.writes.count);
				handleMssnExit(currentBlockingCmd->args[1].i);
			}
		} else if (select->IsSelectedAnimationDone() || selectButtonPressed != 0) {
			SetFadeEndColour(0xFF000000, 1.0f / 60.0f);
			selectFadeStarted = 1;
		}
	}
}

// Address: 0x000566D0
// Status: matching
// Leaves the mission as the Roboy menu's exit type says (global 0x1AA): 1
// leaves through exit 0, 2 through exit 1, 3 (tutorial) through exit 2; any
// other type writes the command's flags and goes to state 0xF.
void CMission::LeaveByRoboyExit() {
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1A2) != 0) {
		switch (g_lpActMan->GetGlobal(eGLOBAL_ROBOYEXITTYPE)) {
		default:
			g_lpActMan->setCoveredPauseNextFrame(FALSE);
			g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p,
				currentBlockingCmd->header.writes.count);
			nextSwitcherFunction = 0xF;
			break;
		case 3:
			g_lpActMan->setCoveredPauseNextFrame(FALSE);
			keepStage = 1;
			g_lpActMan->SetGlobal(eGLOBAL_FREEMARK, 0);
			g_lpActMan->SetGlobal(eGLOBAL_NEXTDIRECTORSWITCHERFUNC2, 0x20);
			handleMssnExit(currentBlockingCmd->args[2].i);
			break;
		case 2:
			g_lpActMan->setCoveredPauseNextFrame(FALSE);
			handleMssnExit(currentBlockingCmd->args[1].i);
			break;
		case 1:
			g_lpActMan->setCoveredPauseNextFrame(FALSE);
			g_lpActMan->SetGlobal(eGLOBAL_NEXTDIRECTORSWITCHERFUNC2, 0x14);
			handleMssnExit(currentBlockingCmd->args[0].i);
			break;
		}
	}
}

// Address: 0x000567C0
// Status: matching
// End of the test run: as victoryDance_6, for player 0.
void CMission::endTestRun_4() {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
	if (state != NULL) {
		PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
		if (camera != NULL) {
			if (IsWindowClearScreenGone(camera->textOverlayID_MAYBE)) {
				g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p,
					currentBlockingCmd->header.writes.count);
				handleMssnExit(currentBlockingCmd->args[3].i);
			}
		}
	}
}

// Address: 0x00056830
// Status: matching
// When no read is pending and the current player file is queued, makes the
// child that stands the player at the spawn position (CMissionChild2) and
// goes on to state 0x72.
void CMission::SpawnWhenLoaded() {
	if (!IsReadPending() && FileQueue(eFILETYPE_CURRENT_PLAYER, 0)) {
		childActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONCHILD_MIN, eACTID_MISSIONCHILD_MAX);
		DWORD spawn = MenuSpawn(layout->coordinates.count);
		new CMissionChild2(this, childActID, eFLAGLIST_MISSION,
			&((Coordinates *)layout->coordinates.offset.p)[spawn].startPos,
			((Coordinates *)layout->coordinates.offset.p)[spawn].startAngles);
		nextSwitcherFunction = 0x72;
	}
}

// Address: 0x000568F0
// Status: matching
// Makes the child that stands the player at the spawn position (CMissionChild3)
// and goes on to state 0x74.
void CMission::SpawnPlayer() {
	childActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONCHILD_MIN, eACTID_MISSIONCHILD_MAX);
	DWORD spawn = MenuSpawn(layout->coordinates.count);
	new CMissionChild3(this, childActID, eACTFLAG_NONE,
		&((Coordinates *)layout->coordinates.offset.p)[spawn].startPos,
		((Coordinates *)layout->coordinates.offset.p)[spawn].startAngles);
	nextSwitcherFunction = 0x74;
}

BOOL AllFlagsTaken();

// Address: 0x00056990
// Status: matching
// Runs the listener commands of the mission bin: each one whose flag conditions
// hold is tested against the game (a timer, a player's score, the enemies, the
// tags, the regions, the players' actions...) and writes its flags when the
// test passes. Opcode 0x2A (sub-kinds 0 to 4) decides which characters have won
// a points, tag, ball or race game (charIdsInPlay) and opcode 0x2B ranks the
// players of a race. Compares with a command argument are unsigned.
// RankRace, CountCharacters, PlayVictoryDances and the four IsTagged_MAYBE to
// IsKnockedOverOrGone_MAYBE are called with ecx set but ignore it.
// The source shape here decides the bytes of cases far away, so these are not style:
// - Case 32 stays in numeric order. Its label lands on case 0's write copy only because
//   the compiler merged it there, and its own block still takes a step of the register
//   rotation that cases 34 to 41 follow.
// - Each sub-case of case 34 has its own test, with no shared `have >= needed` compare and
//   no locals. The original's `mov ecx,[ebx+X]; jmp` into one `cmp ecx,eax` is those tests
//   merged before the load folds into the compare. The locals version gives the same code
//   in case 34 but swaps ebx and ebp in case 11.
// - Sub-case 4 of case 42 is if/else, with nested ifs in the else. Written as
//   `if (...) { ...; break; }` followed by the rest, the other cases' write blocks merge
//   into sub-case 0's copy instead of this one.
// - `totals` is zeroed by a loop: VC7 unrolls it into the original's 3, 0, 1, 2 store order.
// - The player-slot lookups are written out: SlotPlayer, as plain inline, leaves the
//   function 16 bytes short.
// - Case 0's `&listeners[i]` renumbers temporaries, which fixes case 24's `[edx+eax]`; any
//   write before case 24 does the same. It is the one spelling here with no other reason.
// Compares with a command argument are unsigned.
void CMission::runListenerCmds(Cmd * listeners, UINT count) {
	for (UINT i = 0; i < count; i++) {
		Cmd * cmd = listeners + i;
		if (!g_SaveData.CheckFlagConditions((DWORD *)cmd->header.conditions.offset.p, cmd->header.conditions.count)) {
			continue;
		}
		switch (cmd->header.opcode) {
		case CMD_LISTENOFFSCREENTIMER: {
			UINT seconds = g_SaveData.GetTimer((eTIMER)cmd->args[3].i) / 60;
			if (seconds >= (UINT)cmd->args[1].i && seconds <= (UINT)cmd->args[2].i) {
				WriteListenerFlags(&listeners[i]);
			}
			break;
		}
		case CMD_LISTENPLAYERPASSEDPLANE: {
			PlaneRegion * region = planeRegionsAllocated[cmd->args[2].i];
			if (region != NULL && region->hitCount != 0) {
				for (UINT j = 0; j < region->hitCount; j++) {
					if (region->hits[j].controllerIndex == (UINT)cmd->args[0].i) {
						// port: nobody leaves the stage of a Tagger's Tag of the online world they are in. One who skates
						// out through an exit is turned back as the game turns a player back at a way that is shut (its
						// teleporters: CPlayerInput::Exec0Default): set down facing in again and skated there, the camera
						// held where it was.
						if (HostNetTagHolds()) {
							CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
							CPlayer * player = input != NULL ? (CPlayer *)P64(g_lpActMan->GetAction(input->childActID)) : NULL;
							if (player != NULL && player->teleported == 0 && input->state == 0) {
								float x = player->position.x - player->lastPosition.x, z = player->position.z - player->lastPosition.z;
								float length = sqrtf(x * x + z * z);
								if (length > 0.001f) {
									x /= length, z /= length;
									input->autoskateTarget.x = player->position.x - x * 30.0f;
									input->autoskateTarget.y = player->position.y;
									input->autoskateTarget.z = player->position.z - z * 30.0f;
									input->playerMember->startPosMaybe.x = player->position.x - x * 3.0f;
									input->playerMember->startPosMaybe.y = player->position.y;
									input->playerMember->startPosMaybe.z = player->position.z - z * 3.0f;
									input->playerMember->startAngleX = 0;
									input->playerMember->startAngleMaybe = xyToAngle(-x, -z);
									input->playerMember->startAngleZ = 0;
									PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(input->cameraActID);
									player->ResetAtStart(input->playerMember, input->willPlayVictoryDance);
									player->teleported = 1;
									if (camera != NULL) memcpy(&player->teleportCameraPosition, &camera->cameraPosition, sizeof(D3DVECTOR));
									input->state = 5;
									HostLog("tag: turned back at an exit");
								}
							}
							break;
						}
						WriteListenerFlags(cmd);
						break;
					}
				}
			}
			break;
		}
		case CMD_LISTENPLAYERTAGGED: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state == NULL) {
				break;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && player->hasBackTag != 0) {
				CSysTagManagerChild * tag = g_lpTagManager.FindTag(player->backTagId);
				if (tag != NULL && (UINT)(int)((1.0f - tag->stamina / tag->maxStamina) * 100.0f) >= (UINT)cmd->args[1].i) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case CMD_LISTENCOMBOSCORE: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state == NULL) {
				break;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && player->comboScore >= (UINT)cmd->args[1].i) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case 4:
			if (g_talkRegistry.IsTriggerEntered(cmd->args[0].i, cmd->args[1].i)) {
				WriteListenerFlags(cmd);
			}
			break;
		case 5:
			if (g_SaveData.GetSoulHeld(cmd->args[1].i)) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENCOMBOLENGTH: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state == NULL) {
				break;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && player->comboCount >= (UINT)cmd->args[1].i) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case CMD_LISTENNTAGSFINISHED:
			if (g_lpTagManager.getFinishedTagCount(TRUE) >= (UINT)cmd->args[1].i) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENTAGCLEAR:
			if (g_lpTagManager.allTagsFinished(TRUE)) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENENEMIESTAGGED_MAYBE: {
			CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
			if (manager != NULL && enemyGroupListsAllocated[cmd->args[1].i].items != NULL) {
				UINT j = 0;
				while (j < enemyGroupListsAllocated[cmd->args[1].i].count) {
					if (!manager->IsTagged_MAYBE(enemyGroupListsAllocated[cmd->args[1].i].items[j])) {
						break;
					}
					j++;
				}
				if (j >= enemyGroupListsAllocated[cmd->args[1].i].count) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case 11: {
			CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
			if (manager != NULL) {
				UINT group;
				for (group = 0; group < layout->enemyGroupLists_MAYBE.count; group++) {
					if (enemyGroupListsAllocated[group].items != NULL) {
						UINT j = 0;
						while (j < enemyGroupListsAllocated[group].count) {
							if (!manager->IsTagged_MAYBE(enemyGroupListsAllocated[group].items[j])) {
								break;
							}
							j++;
						}
						if (j < enemyGroupListsAllocated[group].count) {
							break;
						}
					}
				}
				if (group >= layout->enemyGroupLists_MAYBE.count) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case 12: {
			CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
			if (manager != NULL) {
				int first;
				int second;
				manager->GetCounts(&first, &second);
				if ((UINT)first >= (UINT)cmd->args[2].i) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case CMD_LISTENENEMIESDEFEATED: {
			CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
			if (manager != NULL && enemyGroupListsAllocated[cmd->args[1].i].items != NULL) {
				UINT j = 0;
				while (j < enemyGroupListsAllocated[cmd->args[1].i].count) {
					if (!manager->IsDefeated(enemyGroupListsAllocated[cmd->args[1].i].items[j])) {
						break;
					}
					j++;
				}
				if (j >= enemyGroupListsAllocated[cmd->args[1].i].count) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case CMD_LISTENSPECIALCHALLENGE: {
			CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
			if (manager != NULL) {
				UINT group;
				for (group = 0; group < layout->enemyGroupLists_MAYBE.count; group++) {
					if (enemyGroupListsAllocated[group].items != NULL) {
						UINT j = 0;
						while (j < enemyGroupListsAllocated[group].count) {
							if (!manager->IsDefeated(enemyGroupListsAllocated[group].items[j])) {
								break;
							}
							j++;
						}
						if (j < enemyGroupListsAllocated[group].count) {
							break;
						}
					}
				}
				if (group >= layout->enemyGroupLists_MAYBE.count) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case 15: {
			CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
			if (manager != NULL && enemyGroupListsAllocated[cmd->args[1].i].items != NULL) {
				UINT j = 0;
				while (j < enemyGroupListsAllocated[cmd->args[1].i].count) {
					if (manager->IsKnockedOverOrGone_MAYBE(enemyGroupListsAllocated[cmd->args[1].i].items[j])) {
						break;
					}
					j++;
				}
				if (j < enemyGroupListsAllocated[cmd->args[1].i].count) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case 16: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state == NULL) {
				break;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && (float)player->stamina * 100.0f / player->staminaMax <= (float)cmd->args[1].i) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case 17:
			if (g_ChallengeRegionManager.IsRegionDone(challengeRegionListsAllocated[cmd->args[1].i], cmd->args[0].i)) {
				WriteListenerFlags(cmd);
				g_ChallengeRegionManager.ClearRegionDone(challengeRegionListsAllocated[cmd->args[1].i], cmd->args[0].i);
			}
			break;
		case 18:
			if (g_ChallengeRegionManager.IsRegionFailed(challengeRegionListsAllocated[cmd->args[1].i], cmd->args[0].i)) {
				WriteListenerFlags(cmd);
				g_ChallengeRegionManager.ClearRegionFailed(challengeRegionListsAllocated[cmd->args[1].i], cmd->args[0].i);
			}
			break;
		case 19: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state == NULL) {
				break;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && player->racePathMember->lap >= cmd->args[1].i) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case 20:
			if (EveryoneLostOrDead_MAYBE()) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENONSCREENTIMERZERO:
			if (m_dwOnscreenTimerFrames == 0) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENYES:
			if (yesNoResponses[cmd->args[0].i] == 1) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENNO:
			if (yesNoResponses[cmd->args[0].i] == 0) {
				WriteListenerFlags(cmd);
			}
			break;
		case 24:
			if (boxRegionListsAllocated[cmd->args[1].i] != 0) {
				for (UINT j = 0; j < (boxRegionListsAllocated[cmd->args[1].i])->hitCount; j++) {
					AreaHit * entry = &(boxRegionListsAllocated[cmd->args[1].i])->hits[j];
					if (entry->kind == 0 && entry->id == cmd->args[0].i) {
						WriteListenerFlags(cmd);
					}
				}
			}
			break;
		case 25: {
			BoxArea * box = boxRegionListsAllocated[cmd->args[1].i];
			if (box != NULL) {
				UINT j;
				for (j = 0; j < (boxRegionListsAllocated[cmd->args[1].i])->hitCount; j++) {
					if (box->hits[j].kind == 0 && box->hits[j].id == cmd->args[0].i) {
						break;
					}
				}
				if (j >= (boxRegionListsAllocated[cmd->args[1].i])->hitCount) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case 26: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state != NULL) {
				if ((state->state != 0 && state->state != 6) || state->cutsceneActive_MAYBE != 0) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case 27: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state != NULL && (state->state == 0 || state->state == 6) && state->cutsceneActive_MAYBE == 0) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case CMD_LISTENLAPSCOMPLETE: {
			int lapCount = cmd->args[0].i;
			if (lapCount == 0) {
				lapCount = g_lpActMan->GetGlobal((eGLOBAL)0x1A0);
			}
			if (CheckLapsComplete(lapCount, cmd->args[1].i)) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case CMD_LISTENSOULCOUNT:
			if (g_SaveData.GetSoulCount() >= (UINT)cmd->args[0].i) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENENEMIESKNOCKEDOVER_MAYBE: {
			CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
			if (manager != NULL && enemyGroupListsAllocated[cmd->args[1].i].items != NULL) {
				UINT j = 0;
				while (j < enemyGroupListsAllocated[cmd->args[1].i].count) {
					if (manager->IsKnockedOver_MAYBE(enemyGroupListsAllocated[cmd->args[1].i].items[j])) {
						break;
					}
					j++;
				}
				if (j < enemyGroupListsAllocated[cmd->args[1].i].count) {
					WriteListenerFlags(cmd);
				}
			}
			break;
		}
		case 31:
			if (g_SaveData.CountMiscObjectives() >= (UINT)cmd->args[0].i) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENMISSIONFLAGS:
			WriteListenerFlags(cmd);
			break;
		case 33:
			if (m_dwOnscreenTimerFrames / 60 >= (UINT)cmd->args[0].i) {
				WriteListenerFlags(cmd);
			}
			break;
		case CMD_LISTENPLAYERACTION: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state == NULL) {
				break;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player == NULL) {
				break;
			}
			switch (cmd->args[1].i) {
			case 0: // Jump
				if (player->jumpCount < (int)cmd->args[2].f) {
					continue;
				}
				break;
			case 1: // Grind (vertical rails like phone poles don't count)
				if (player->framesGrinded < (int)(cmd->args[2].f * 60.0f)) {
					continue;
				}
				break;
			case 2: // Cans
				if (player->cans < (int)cmd->args[2].f) {
					continue;
				}
				break;
			case 3: // Boost dash
				if (player->boostDashCount_MAYBE == 0) {
					continue;
				}
				break;
			case 4: // Turn
				if ((UINT)player->turnCount_MAYBE < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 5: // Wallride
				if ((UINT)player->wallrideCount < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 6: // Vertical grind (e.g. phone poles)
				if (player->framesVerticalGrinded < (int)(cmd->args[2].f * 60.0f)) {
					continue;
				}
				break;
			case 7: // Movement while locked on
				if (!(cmd->args[2].f * 10.0f <= player->distanceTravelledWhileLockedOn)) {
					continue;
				}
				break;
			case 8: // Lock dash
				if (player->lockDashCount_MAYBE == 0) {
					continue;
				}
				break;
			case 9: // Shuffle
				if (player->shuffleCount_MAYBE == 0) {
					continue;
				}
				break;
			case 10: // Braking while grinding
				if (player->grindBrakeCount_MAYBE == 0) {
					continue;
				}
				break;
			case 11: // Consecutive Y tricks while grinding
				if ((UINT)player->consecutiveGrindYTricks < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 12: // Consecutive X tricks while grinding
				if ((UINT)player->consecutiveGrindXTricks < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 13: // Halfpipe air, and a measure of it scaled by 0.0462833 in the fifth argument
				if ((UINT)player->halfpipeAirCount < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				if (!(cmd->args[4].f * 0.04628333f <= player->maxAirSpeed)) {
					continue;
				}
				break;
			case 14: // Handplant
				if ((UINT)player->handplantCount_MAYBE < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 15: // Backflip off pole (only when facing forwards)
				if ((UINT)player->backflipCount_MAYBE < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 16: // X tricks in air combo
				if ((UINT)player->airComboXTrickCount < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 17: // Y tricks in air combo
				if ((UINT)player->airComboYTrickCount < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 18: // Passing ball
				if (player->passedBall == 0) {
					continue;
				}
				break;
			case 19: // Grind combo
				if ((UINT)player->grindComboCount < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			case 20: // Air combo
				if ((UINT)player->airComboCount < (UINT)(int)cmd->args[2].f) {
					continue;
				}
				break;
			default:
				continue;
			}
			WriteListenerFlags(cmd);
			if (cmd->args[3].i != 0) {
				player->resetActionCounters();
			}
			break;
		}
		case CMD_LISTENNCANSORFEWER: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state == NULL) {
				break;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && player->cans <= cmd->args[1].i) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case 36: {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state == NULL) {
				break;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && player->cans >= cmd->args[1].i) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case 37: {
			UINT j;
			for (j = 0; j < 4; j++) {
				CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(j + eACTID_SOMEPLAYERSTATE_MIN));
				CPlayer * player = state != NULL ? (CPlayer *)g_lpActMan->GetAction(state->childActID) : NULL;
				if (player != NULL && player->team == cmd->args[0].i && player->hasBackTag != 0) {
					CSysTagManagerChild * tag = g_lpTagManager.FindTag(player->backTagId);
					if (tag != NULL && tag->stamina > 0.0f) {
						break;
					}
				}
			}
			if (j >= 4) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case 38: {
			float sumCC = 0.0f;
			float sumC8 = 0.0f;
			for (UINT j = 0; j < 4; j++) {
				CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(j + eACTID_SOMEPLAYERSTATE_MIN));
				CPlayer * player = state != NULL ? (CPlayer *)g_lpActMan->GetAction(state->childActID) : NULL;
				if (player != NULL && player->team == cmd->args[0].i && player->hasBackTag != 0) {
					CSysTagManagerChild * tag = g_lpTagManager.FindTag(player->backTagId);
					if (tag != NULL) {
						sumCC += tag->maxStamina;
						sumC8 += tag->stamina;
					}
				}
			}
			if ((UINT)(int)((1.0 - sumC8 / sumCC) * 100.0) >= (UINT)cmd->args[1].i) {
				WriteListenerFlags(cmd);
			}
			break;
		}
		case 39:
			g_SaveData.SetUnusedPerStageBitmask(stageId, cmd->args[0].i);
			break;
		case CMD_LISTENFLAGSCLEARED:
			switch (cmd->args[0].i) {
			case 0:
				if (AllFlagsTaken()) {
					UINT counts[4];
					UINT best = 0;
					for (UINT j = 0; j < 4; j++) {
						counts[j] = TeamFlagCount(j);
						if (best < counts[j]) {
							best = counts[j];
						}
					}
					if (counts[cmd->args[1].i] == best) {
						WriteListenerFlags(cmd);
					}
				}
				break;
			case 1: {
				int controller;
				int team;
				if (g_CarriedBall.GetCarrierAfterLap(&controller, &team) && team == cmd->args[1].i) {
					WriteListenerFlags(cmd);
				}
				break;
			}
			}
			break;
		case 42:
			switch (cmd->args[0].i) {
			case 0:
				if (AllFlagsTaken()) {
					UINT totals[4];
					for (UINT n = 0; n < 4; n++) {
						totals[n] = 0;
					}
					for (UINT j = 0; j < 4; j++) {
						CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(j + eACTID_SOMEPLAYERSTATE_MIN));
						CPlayer * player = state != NULL ? (CPlayer *)g_lpActMan->GetAction(state->childActID) : NULL;
						if (player != NULL && player->movementState != MOVESTATE_DEAD) {
							totals[player->team] += PlayerFlagCount(player->controllerIndex);
						}
					}
					UINT best = 0;
					if (best < totals[0]) {
						best = totals[0];
					}
					if (best < totals[1]) {
						best = totals[1];
					}
					if (best < totals[2]) {
						best = totals[2];
					}
					if (best < totals[3]) {
						best = totals[3];
					}
					charIdsInPlayCnt = 0;
					if (totals[0] == best) {
						charIdsInPlay[charIdsInPlayCnt] = 0;
						charIdsInPlayCnt++;
					}
					if (totals[1] == best) {
						charIdsInPlay[charIdsInPlayCnt] = 1;
						charIdsInPlayCnt++;
					}
					if (totals[2] == best) {
						charIdsInPlay[charIdsInPlayCnt] = 2;
						charIdsInPlayCnt++;
					}
					if (totals[3] == best) {
						charIdsInPlay[charIdsInPlayCnt] = 3;
						charIdsInPlayCnt++;
					}
					PlayVictoryDances();
					WriteListenerFlags(cmd);
				} else if (CountCharacters() <= 1) {
					CollectCharacters();
					PlayVictoryDances();
					WriteListenerFlags(cmd);
				}
				break;
			case 1: {
				int controller;
				int team;
				if (g_CarriedBall.GetCarrierAfterLap(&controller, &team)) {
					charIdsInPlayCnt = 0;
					charIdsInPlay[charIdsInPlayCnt] = team;
					charIdsInPlayCnt++;
					PlayVictoryDances();
					WriteListenerFlags(cmd);
				} else if (CountCharacters() <= 1) {
					CollectCharacters();
					PlayVictoryDances();
					WriteListenerFlags(cmd);
				}
				break;
			}
			case 2:
				if (m_dwOnscreenTimerFrames == 0) {
					UINT totals[4];
					for (UINT n = 0; n < 4; n++) {
						totals[n] = 0;
					}
					for (UINT j = 0; j < 4; j++) {
						CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(j + eACTID_SOMEPLAYERSTATE_MIN));
						CPlayer * player = state != NULL ? (CPlayer *)g_lpActMan->GetAction(state->childActID) : NULL;
						if (player != NULL && player->movementState != MOVESTATE_DEAD) {
							totals[player->team] += g_lpTagManager.countTagsByPlayer(player->controllerIndex, 0);
						}
					}
					UINT best = 0;
					if (best < totals[0]) {
						best = totals[0];
					}
					if (best < totals[1]) {
						best = totals[1];
					}
					if (best < totals[2]) {
						best = totals[2];
					}
					if (best < totals[3]) {
						best = totals[3];
					}
					charIdsInPlayCnt = 0;
					if (totals[0] == best) {
						charIdsInPlay[charIdsInPlayCnt] = 0;
						charIdsInPlayCnt++;
					}
					if (totals[1] == best) {
						charIdsInPlay[charIdsInPlayCnt] = 1;
						charIdsInPlayCnt++;
					}
					if (totals[2] == best) {
						charIdsInPlay[charIdsInPlayCnt] = 2;
						charIdsInPlayCnt++;
					}
					if (totals[3] == best) {
						charIdsInPlay[charIdsInPlayCnt] = 3;
						charIdsInPlayCnt++;
					}
					PlayVictoryDances();
					WriteListenerFlags(cmd);
				} else if (CountCharacters() <= 1) {
					CollectCharacters();
					PlayVictoryDances();
					WriteListenerFlags(cmd);
				}
				break;
			case 3: {
				UINT distinct[4];
				UINT distinctCount = 0;
				for (UINT j = 0; j < 4; j++) {
					CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(j + eACTID_SOMEPLAYERSTATE_MIN));
					CPlayer * player = state != NULL ? (CPlayer *)g_lpActMan->GetAction(state->childActID) : NULL;
					if (player != NULL && player->movementState != MOVESTATE_DEAD) {
						UINT k;
						for (k = 0; k < distinctCount; k++) {
							if (distinct[k] == player->team) {
								break;
							}
						}
						if (k >= distinctCount) {
							distinct[distinctCount] = player->team;
							distinctCount++;
						}
					}
				}
				if (distinctCount <= 1) {
					charIdsInPlayCnt = 0;
					for (UINT k = 0; k < distinctCount; k++) {
						charIdsInPlay[charIdsInPlayCnt] = distinct[k];
						charIdsInPlayCnt++;
					}
					PlayVictoryDances();
					WriteListenerFlags(cmd);
				}
				for (UINT j = 0; j < 4; j++) {
					CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(j + eACTID_SOMEPLAYERSTATE_MIN));
					if (state == NULL) {
						continue;
					}
					CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
					if (player != NULL && player->movementState == MOVESTATE_DEAD && player->rank >= 0) {
						PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
						if (camera != NULL) {
							CSysTagManagerChild * tag = g_lpTagManager.FindTag(player->backTagId);
							if (tag != NULL) {
								if (tag->stamina > 0.0f) {
									ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
								} else {
									ShowWindowMenu(camera->textOverlayID_MAYBE, 0xB);
								}
							}
						}
						player->rank = -1;
					}
				}
				break;
			}
			case 4: {
				int controller;
				int team;
				if (g_CarriedBall.GetCarrierAfterLap(&controller, &team)) {
					charIdsInPlayCnt = 0;
					charIdsInPlay[charIdsInPlayCnt] = team;
					charIdsInPlayCnt++;
					PlayVictoryDances();
					WriteListenerFlags(cmd);
				} else {
					CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
					if (state != NULL) {
						CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
						if (player != NULL && player->movementState == MOVESTATE_DEAD) {
							if (player->rank >= 0) {
								PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
								if (camera != NULL) {
									ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
								}
								player->rank = -1;
							}
							charIdsInPlayCnt = 0;
							PlayVictoryDances();
							WriteListenerFlags(cmd);
							break;
						}
					}
					if (CountCharacters() <= 1) {
						CollectCharacters();
						PlayVictoryDances();
						WriteListenerFlags(cmd);
					}
				}
				break;
			}
			}
			break;
		case 43:
			RankRace();
			break;
		}
	}
}

// Address: 0x00057DE0
// Status: matching
// The state store of the answer-2 path is written in both arms of the 0x61
// test (VC7 merges the copies): written once after the if, it gives `this`
// one use fewer and VC7 swaps the registers of `this` (edi) and the index (ebp).
// Finds the first blocking command whose conditions hold and makes it the
// current one: returns its opcode (-1 when there is none). Two commands are
// resolved here instead of run by the state machine: opcode 0xF6 waits for the
// answer in global 0x1AF (2 leaves for state 0x63 through global 0x199) and
// opcode 0xF9 ends the mission when the event has been seen and a button is pressed.
// Opcodes 0xEF to 0xF1 are not blocking.
int CMission::startBlockingCall() {
	int place, next = NetDoorsExit(missionId, &place);
	if (next >= 0) {   // as an exit that fades (handleMssnExit's 252)
		nextIdDigits34 = next;
		g_lpActMan->SetGlobal(eGLOBAL_SPAWNPOSINDEX_BASE, place);
		nextSwitcherFunction = 0x5F;
		return -1;
	}
	Cmd * calls = (Cmd *)layout->blockingCmds.offset.p;
	for (UINT i = 0; i < layout->blockingCmds.count; i++) {
		// port: nobody of the online world has a game over: one with no health left is put back at the nearest place
		// to start (NetRace.cpp)
		if (calls[i].header.opcode == CMD_GAMEOVERIFDEADORLOST && NetDoorsRespawns(missionId)) continue;
		if (g_SaveData.CheckFlagConditions((DWORD *)calls[i].header.conditions.offset.p, calls[i].header.conditions.count)) {
			switch (calls[i].header.opcode) {
			case 0xE2: case 0xE3: case 0xE4: case 0xE5: case 0xE6: case 0xE7: case 0xE8:
			case 0xE9: case 0xEA: case 0xEB: case 0xEC: case 0xED: case 0xEE:
			case 0xF2: case 0xF3: case 0xF4: case 0xF5: case 0xF7: case 0xF8:
				currentBlockingCmd = calls + i;
				return calls[i].header.opcode;
			case 0xF6: {
				DWORD answer = g_lpActMan->GetGlobal((eGLOBAL)0x1AF);
				if (answer != 0) {
					if (answer == 2) {
						if (idDigits34 == 0x61) {
							g_lpActMan->setCoveredPauseNextFrame(FALSE);
							g_lpActMan->SetGlobal((eGLOBAL)0x199, 0xE);
							nextSwitcherFunction = 0x63;
						} else {
							g_lpActMan->setCoveredPauseNextFrame(FALSE);
							g_lpActMan->SetGlobal((eGLOBAL)0x199, 0x14);
							nextSwitcherFunction = 0x63;
						}
						return -1;
					}
					currentBlockingCmd = calls + i;
					return calls[i].header.opcode;
				}
				break;
			}
			case 0xF9:
				// HostSkipEvent: a test, or start held, skips it (host/start.cpp)
				if (HostSkipEvent(g_activeControllerInput_MAYBE.heldButtonMask & 1) || g_SaveData.GetEventSeen(calls[i].args[0].i) && (g_activeControllerInput_MAYBE.pressedButtonMask & 5)) {
					CmdArg args[16];
					args[0].i = 0;
					args[1].i = 1;
					args[2].i = 0;
					ScriptFade(args, 0);
					g_SaveData.WriteStateFlags((DWORD *)calls[i].header.writes.offset.p, calls[i].header.writes.count);
					handleMssnExit(calls[i].args[1].i);
				}
				break;
			}
		}
	}
	return -1;
}

// Address: 0x00057F90
// Status: matching
// Sets the state that runs a blocking command, by its opcode. Some commands
// first mark the players (setManyPlayerStateFieldsToOne), the victory dance
// tells player 0's character to dance and picks its state by the music (10),
// and opcode 0xE6 ends the mission at once through exit 0.
void CMission::setNextSwitchFuncFromCmdID(int opcode) {
	switch (opcode) {
	case 0xE2:
		nextSwitcherFunction = 0x10;
		break;
	case 0xE3:
		setManyPlayerStateFieldsToOne();
		nextSwitcherFunction = 0x12;
		break;
	case 0xE4:
		nextSwitcherFunction = 0x14;
		break;
	case 0xE5: {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				player->willPlayVictoryDance = TRUE;
			}
		}
		nextSwitcherFunction = (currentBlockingCmd->args[2].i != 10) ? 0x1A : 0x18;
		break;
	}
	case 0xE6:
		g_SaveData.WriteStateFlags((DWORD *)currentBlockingCmd->header.writes.offset.p,
			currentBlockingCmd->header.writes.count);
		handleMssnExit(currentBlockingCmd->args[0].i);
		break;
	case 0xE7:
		setManyPlayerStateFieldsToOne();
		nextSwitcherFunction = 0x1E;
		break;
	case 0xE8:
		nextSwitcherFunction = 0x22;
		break;
	case 0xE9:
		nextSwitcherFunction = 0x26;
		break;
	case 0xEA:
		nextSwitcherFunction = 0x2A;
		break;
	case 0xEB:
		nextSwitcherFunction = 0x2E;
		break;
	case 0xEC:
		nextSwitcherFunction = 0x32;
		break;
	case 0xED:
		setManyPlayerStateFieldsToOne();
		nextSwitcherFunction = 0x38;
		break;
	case 0xEE:
		nextSwitcherFunction = 0x3A;
		break;
	case 0xEF:
		setManyPlayerStateFieldsToOne();
		nextSwitcherFunction = 0x3C;
		break;
	case 0xF2:
		nextSwitcherFunction = 0x42;
		break;
	case 0xF3:
		nextSwitcherFunction = 0x48;
		break;
	case 0xF4:
		nextSwitcherFunction = 0x4E;
		break;
	case 0xF5:
		nextSwitcherFunction = 0x52;
		break;
	case 0xF6:
		nextSwitcherFunction = 0x3E;
		break;
	case 0xF7:
		nextSwitcherFunction = 0x58;
		break;
	case 0xF8:
		setManyPlayerStateFieldsToOne();
		nextSwitcherFunction = 0x40;
		break;
	case 0x7E:
		nextSwitcherFunction = 0x5C;
		break;
	}
}

// Address: 0x00053FB0
// Status: matching
// Carries out the bin's exit with the given index: instant (0x5D), fade to
// load (0x5F), cut to load (0x61), no new mission (0x63), next chapter (0x65)
// or menu selection (0x67, exit type 257: 256 has no case). The first three
// also take the next mission and the spawn position from the exit.
void CMission::handleMssnExit(UINT exitIndex) {
	if (HostNetTagHolds()) return;   // port: nobody leaves the stage of a Tagger's Tag of the online world they are in
	MissionExit * exit = &((MissionExit *)layout->missionExits.offset.p)[exitIndex];
	switch (exit->opcode) {
	case 251:
		setManyPlayerStateFieldsToOne();
		nextIdDigits34 = exit->args[0].i;
		g_lpActMan->SetGlobal(eGLOBAL_SPAWNPOSINDEX_BASE, exit->args[1].i);
		nextSwitcherFunction = 0x5D;
		return;
	case 252:
		nextIdDigits34 = exit->args[0].i;
		g_lpActMan->SetGlobal(eGLOBAL_SPAWNPOSINDEX_BASE, exit->args[1].i);
		nextSwitcherFunction = 0x5F;
		return;
	case 253:
		setManyPlayerStateFieldsToOne();
		nextIdDigits34 = exit->args[0].i;
		g_lpActMan->SetGlobal(eGLOBAL_SPAWNPOSINDEX_BASE, exit->args[1].i);
		nextSwitcherFunction = 0x61;
		return;
	case 254:
		setManyPlayerStateFieldsToOne();
		nextSwitcherFunction = 0x63;
		return;
	case 255:
		setManyPlayerStateFieldsToOne();
		nextSwitcherFunction = 0x65;
		return;
	case 257:
		nextSwitcherFunction = 0x67;
	}
}

// Address: 0x000540B0
// Status: matching
// Finds (or makes, with the manager's action 0xEB) the entry of the list of
// actions with the given key and passes the four values on to the manager.
void CMission::SetListEntry(int key, DWORD carCount, DWORD carKind, DWORD spacingX_MAYBE, DWORD spacingZ_MAYBE) {
	MissionManagerChildEB * manager = actionManager();
	if (manager != NULL) {
		MissionActNode * node = actNodes;
		while (node != NULL && node->key != key) {
			node = node->next;
		}
		if (node == NULL) {
			node = (MissionActNode *)operator new(sizeof(MissionActNode));
			node->actID = (eACTID)((CStageObjectManager *)manager)->AddCarSet(key, 0);
			node->key = key;
			node->next = NULL;
			*actNodesTail = node;
			node->ptrToNextOfPrev = actNodesTail;
			actNodesTail = &node->next;
		}
#if defined(_M_IX86)
		manager->AddCarToGroup(node->actID, carCount, carKind, spacingX_MAYBE, spacingZ_MAYBE);
#else
		// MissionManagerChildEB::AddCarToGroup is JSRF/aliases.asm's name for CStageObjectManager::AddCarToGroup, whose
		// last two are floats (the car's start distance and speed) the mission's words hold the bits of. On x86 and in
		// Win64's fifth and sixth places an int and a float are passed alike; in ARM64's (and System V's) registers they
		// are not, and the cars were made with what the float registers held: a bus at thousands of units a frame
		// went from the start of its track to the end and back every tick, and the others stopped for it.
		float startDistance, speed;
		memcpy(&startDistance, &spacingX_MAYBE, 4);
		memcpy(&speed, &spacingZ_MAYBE, 4);
		((CStageObjectManager *)manager)->AddCarToGroup(node->actID, carCount, carKind, startDistance, speed);
#endif
	}
}

// Address: 0x00054150
// Status: matching
// Race laps: counts each player's laps (clamped to lapCount; the lap before
// the last shows overlay 2), puts the finishing order into the players' place
// numbers, and when a player has done all its laps stores the finish time,
// sends it along the path dwPathIndex and shows the finish overlay. Returns 0
// while the race goes on and 1 when it is decided. The first
// argument is compared and stored as an integer.
// The first leader update stores the fraction last: VC7 merges the identical
// tails of the three updates, and only this order leaves the first with its
// own copy (as the original does). The path goes through a local before the
// member's constant stores, as in the matching spawn commands. Both identical
// Clear calls are the original's.
BOOL CMission::CheckLapsComplete(int lapCount, DWORD dwPathIndex) {
	UINT playerCount = 0;
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				int laps = player->racePathMember->lap;
				if (player->lap < laps) {
					player->lap = laps;
					if (laps >= lapCount) {
						player->lap = lapCount;
					}
					if (player->lap == lapCount - 1) {
						PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
						if (camera != NULL) {
							MakeWindowCounter(camera->textOverlayID_MAYBE, 2, 0, 0, 0);
						}
					}
				}
				playerCount++;
			}
		}
	}
	UINT finished = 0;
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		if (finished >= playerCount) {
			break;
		}
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				if (player->finished != 0) {
					finished++;
				} else if (state->state != 0xB) {
					player->rank = 0;
				}
			}
		}
	}
	for (; finished < playerCount; finished++) {
		int bestLaps = -1000;
		int bestSub = -1000;
		float bestFrac = 10000.0f;
		int bestId = -1;
		for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL) {
					if (state->state == 0xB) {
						if (player->rank >= 0) {
							PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
							if (camera != NULL) {
								ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
							}
							player->rank = -1;
						}
					} else if (player->finished == 0 && player->rank == 0) {
						CSysRacePathManagerMember * progress = player->racePathMember;
						if (progress->lap > bestLaps) {
							bestLaps = progress->lap;
							bestSub = progress->section;
							bestFrac = progress->distance;
							bestId = id;
						} else if (progress->lap == bestLaps) {
							if (progress->section > bestSub) {
								bestFrac = progress->distance;
								bestLaps = progress->lap;
								bestSub = progress->section;
								bestId = id;
							} else if (progress->section == bestSub && progress->distance < bestFrac) {
								bestFrac = progress->distance;
								bestLaps = progress->lap;
								bestSub = progress->section;
								bestId = id;
							}
						}
					}
				}
			}
		}
		if (bestId >= 0) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)bestId);
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL) {
					player->rank = finished + 1;
				}
			}
		}
	}
	UINT done = 0;
	for (UINT i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(eACTID_SOMEPLAYERSTATE_MIN + i));
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				if (player->finished == 0 && state->state != 0xB) {
					if (player->racePathMember->lap >= lapCount) {
						done++;
						if (player->rank == 1) {
							charIdsInPlay[0] = player->team;
							charIdsInPlayCnt = 1;
						}
						player->finished = 1;
						CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
						SomePerPlayerObjMember * member = &perPlayer[i];
						*member = child->perPlayer[i];
						void * path = &((BinPlayerPath *)layout->playerPaths.offset.p)[dwPathIndex];
						member->state = 4;
						member->inputRecord = NULL;
						member->path = path;
						child->perPlayer[i] = *member;
						g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + i), member);
						g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + 0x60 + i), 1);
						player->m_dwSomeOnscreenTimerTimestamp_MAYBE = m_dwOnscreenTimerFrames;
						PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
						if (camera != NULL) {
							if (playerCount > 2) {
								Clear(camera->textOverlayID_MAYBE, 0xD);
							} else {
								Clear(camera->textOverlayID_MAYBE, 0xD);
							}
						}
					}
				} else {
					done++;
				}
			}
		}
	}
	if (done >= playerCount - 1) {
		for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
			if (state != NULL && state->state == 0) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL && player->finished == 0) {
					UINT slot = state->controllerIndex;
					CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
					SomePerPlayerObjMember * member = &perPlayer[slot];
					*member = child->perPlayer[slot];
					void * path = &((BinPlayerPath *)layout->playerPaths.offset.p)[dwPathIndex];
					member->state = 4;
					member->inputRecord = NULL;
					member->path = path;
					child->perPlayer[slot] = *member;
					g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
					g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + 0x60 + slot), 1);
					player->m_dwSomeOnscreenTimerTimestamp_MAYBE = 0;
					player->finished = 1;
					if (g_lpActMan->GetAction(state->cameraActID) != NULL && player->rank == 1) {
						charIdsInPlay[0] = player->team;
						charIdsInPlayCnt = 1;
					}
				}
			}
		}
		return TRUE;
	}
	if (CountCharacters() <= 1) {
		CollectCharacters();
		return TRUE;
	}
	return FALSE;
}

int FlagsLeft();
int  FlagsTaken();
int FlagTaker(UINT index);

// The player of slot 0-3: the state in the actor slot 0xC + slot and the
// player it controls (NULL when either is missing).
static __inline CPlayer * SlotPlayer(UINT slot) {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(slot + eACTID_SOMEPLAYERSTATE_MIN));
	if (state == NULL) {
		return NULL;
	}
	return (CPlayer *)g_lpActMan->GetAction(state->childActID);
}

// Race position of a player: laps times the lap length plus the section.
static __inline int RaceProgress(CPlayer * player) {
	CSysRacePathManagerMember * progress = player->racePathMember;
	return g_RacePathManager.getLapLength_MAYBE() * progress->lap + progress->section;
}

// Address: 0x00054750
// Status: matching
// Professor K's commentary during a mission, one pass per frame: the team
// changing, the controller's team for the ball, new players taking a seat
// (seatedCount of them, listed in seatedPlayers), and the milestones of the
// tag, race and graffiti games. The two settings words profKModeSettings[0]
// and [3] say which clips are on for the two commentary tracks; the bits of
// profKClipsPlayed[0] and [3] remember which were played. Original defect: the
// least-tags test (bit 0x200) compares the team read at the start instead of
// the score it just fetched.
// Each milestone block of the second track picks its player in a local of
// its own (bestPlayer, lowestPlayer), and the least-tags-by-count test (bit
// 0x400) stands behind the nested graffiti and tag tests, not inside them.
// The ball's player is its own address-taken local in the ball block.
// The bit-7 tests are `mov al,[m]; test al,al; jns/js` in the original: a
// BOOL local for the setting bit gives that. Each setting test is written
// out whole, transmissionActive == 0 with its track's bit, also where two are
// joined by ||: the compiler keeps the second transmissionActive test.
void CMission::UpdateProfKCommentary() {
	int ballTeam;
	UINT team = FlagsLeft();
	UINT i1;
	UINT seated;
	int previousTeam = lastFlagTeam;
	if (previousTeam != team) {
		lastFlagTeam = team;
		if (previousTeam != -1) {
			UINT clipPlayer = FlagTaker(FlagsTaken() - 1);
			if ((transmissionActive == 0 && (profKModeSettings[0] & 1)) || (transmissionActive == 0 && (profKModeSettings[3] & 1))) {
				switch (team) {
				case 1:
					playProfKClipForPlayer_MAYBE(0xA6, clipPlayer, 1);
					break;
				case 2:
					playProfKClipForPlayer_MAYBE(0xA6, clipPlayer, 2);
					break;
				default:
					playProfKClipForPlayer_MAYBE(0xA6, clipPlayer, team);
				}
			}
		}
	}
	if (g_CarriedBall.GetFirstDWORDMember() != 0) {
		int ballPlayer;
		int newTeam = -1;
		if (g_CarriedBall.GetCarrier(&ballPlayer, &ballTeam)) {
			newTeam = ballTeam;
		}
		if (lastBallTeam != newTeam) {
			if (newTeam == -1) {
				if (g_CarriedBall.GetSecondDWORDMember() == 0
					&& (IsPlayerSettingOn(0, 4) || IsPlayerSettingOn(3, 4))) {
					playProfKClipForPlayer_MAYBE(0xAC, 0, 0);
				}
			} else {
				if (transmissionActive == 0 && (profKModeSettings[0] & 2) && ballTeam == 0) {
					playProfKClipForPlayer_MAYBE(4, ballPlayer, 0);
				}
				if (transmissionActive == 0 && (profKModeSettings[3] & 2)) {
					playProfKClipForPlayer_MAYBE(0xA7, ballPlayer, 0);
				}
			}
		}
		ballState_MAYBE = g_CarriedBall.GetSecondDWORDMember();
		if (ballState_MAYBE != 1) {
			lastBallTeam = newTeam;
		}
	}

	// Players that have taken a seat since the last pass
	i1 = 0;
	seated = seatedCount;
	for (UINT i = 0; i < 4; i++) {
		CPlayer * player = SlotPlayer(i);
		if (player != NULL) {
			if (player->movementState == 0x15) {
				UINT j;
				for (j = 0; j < seated; j++) {
					if (seatedPlayers[j] == i) {
						break;
					}
				}
				if (j >= seated) {
					seatedPlayers[seated] = i;
					seated++;
				}
			} else {
				i1++;
			}
		}
	}
	if (seatedCount != seated) {
		if (i1 > 2) {
			if (transmissionActive == 0) {
				if ((profKModeSettings[0] & 8) && seatedPlayers[seatedCount] > 0) {
					playProfKClipForPlayer_MAYBE(0xD, seatedPlayers[seatedCount], 0);
				}
				if (transmissionActive == 0 && (profKModeSettings[3] & 8) && seatedPlayers[seatedCount] != -1) {
					CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(seatedPlayers[seatedCount] + eACTID_SOMEPLAYERSTATE_MIN));
					if (state != NULL) {
						CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
						if (player != NULL) {
							playProfKClip(0xD, player->charID, 0);
						}
					}
				}
			}
		} else if (i1 == 2) {
			if (transmissionActive == 0 && (profKModeSettings[0] & 0x10)) {
				CPlayer * player = SlotPlayer(0);
				if (player != NULL) {
					playProfKClip(0x18, player->charID, 0);
				}
			} else if (transmissionActive == 0 && (profKModeSettings[0] & 8) && seatedPlayers[seatedCount] > 0) {
				playProfKClipForPlayer_MAYBE(0xD, seatedPlayers[seatedCount], 0);
			}
			if (transmissionActive == 0 && (profKModeSettings[3] & 0x10)) {
				CPlayer * player = SlotPlayer(0);
				if (player != NULL) {
					playProfKClip(0x18, player->charID, 0);
				}
			} else if (transmissionActive == 0 && (profKModeSettings[3] & 8)) {
				playProfKClipForPlayer_MAYBE(0xD, seatedPlayers[seatedCount], 0);
			}
		}
		seatedCount = seated;
	}

	// Tag counts (TeamFlagCount) of the first track
	if (transmissionActive == 0) {
		if ((profKModeSettings[0] & 0x20) && !(profKClipsPlayed[0] & 0x20)) {
			UINT first = TeamFlagCount(0);
			UINT best = 0;
			for (UINT i = 1; i < 4; i++) {
				UINT count = TeamFlagCount(i);
				if (best < count) {
					best = count;
				}
			}
			if (best >= first + 2) {
				CPlayer * player = SlotPlayer(0);
				if (player != NULL) {
					playProfKClip(0x10, player->charID, 0);
				}
				profKClipsPlayed[0] |= 0xA0;
			}
		}
		if (transmissionActive == 0) {
			BOOL enabled = profKModeSettings[0] & 0x80;
			if (enabled && !(profKClipsPlayed[0] & 0x80)) {
				UINT first = TeamFlagCount(0);
				UINT best = 5;
				for (UINT i = 1; i < 4; i++) {
					UINT count = TeamFlagCount(i);
					if (best < count) {
						best = count;
					}
				}
				if (first >= best + 2) {
					CPlayer * player = SlotPlayer(0);
					if (player != NULL) {
						playProfKClip(0xF, player->charID, 0);
					}
					profKClipsPlayed[0] |= 0xA0;
				}
			}
			if (transmissionActive == 0 && (profKModeSettings[0] & 0x40) && !(profKClipsPlayed[0] & 0x40)) {
				int first = -10000;
				CPlayer * player = SlotPlayer(0);
				if (player != NULL) {
					first = RaceProgress(player);
				}
				int best = -10000;
				i1 = 1;
				do {
					player = SlotPlayer(i1);
					if (player != NULL) {
						int progress = RaceProgress(player);
						if (best < progress) {
							best = progress;
						}
					}
					i1++;
				} while (i1 < 4);
				if (best >= first + 20) {
					player = SlotPlayer(0);
					if (player != NULL) {
						playProfKClip(0x10, player->charID, 0);
					}
					profKClipsPlayed[0] |= 0x140;
				}
			}
		}
	}
	if (transmissionActive == 0 && (profKModeSettings[0] & 0x100) && !(profKClipsPlayed[0] & 0x100)) {
		int first = 10000;
		CPlayer * player = SlotPlayer(0);
		if (player != NULL) {
			first = RaceProgress(player);
		}
		int best = 10000;
		i1 = 1;
		do {
			player = SlotPlayer(i1);
			if (player != NULL) {
				int progress = RaceProgress(player);
				if (best < progress) {
					best = progress;
				}
			}
			i1++;
		} while (i1 < 4);
		if (first >= best + 20) {
			player = SlotPlayer(0);
			if (player != NULL) {
				playProfKClip(0xF, player->charID, 0);
			}
			profKClipsPlayed[0] |= 0x140;
		}
	}

	// The second track: graffiti wars scores, tag counts and race positions
	if (transmissionActive == 0) {
		if ((profKModeSettings[3] & 0x40) && !(profKClipsPlayed[3] & 0x40)) {
			UINT best = 0;
			int bestPlayer = -1;
			for (UINT i = 0; i < 4; i++) {
				UINT score = g_lpTagManager.getGraffitiWarsScore(i);
				if (best < score) {
					best = score;
					bestPlayer = i;
				}
			}
			UINT second = 0;
			for (UINT i = 0; i < 4; i++) {
				UINT score = g_lpTagManager.getGraffitiWarsScore(i);
				if (second < score && bestPlayer != i) {
					second = score;
				}
			}
			if (best >= second + 10) {
				playProfKClipForMatchingPlayer(0xF, bestPlayer, 0);
				profKClipsPlayed[3] |= 0x240;
			}
		}
		if (transmissionActive == 0) {
			if ((profKModeSettings[3] & 0x200) && !(profKClipsPlayed[3] & 0x200)) {
				UINT lowest = 1000;
				int lowestPlayer = -1;
				for (UINT i = 0; i < 4; i++) {
					g_lpTagManager.getGraffitiWarsScore(i);
					if (lowest > team) {
						lowest = team;
						lowestPlayer = i;
					}
				}
				UINT second = 1000;
				for (UINT i = 0; i < 4; i++) {
					UINT score = g_lpTagManager.getGraffitiWarsScore(i);
					if (second > score && lowestPlayer != i) {
						second = score;
					}
				}
				if (second >= lowest + 5) {
					playProfKClipForMatchingPlayer(0x10, lowestPlayer, 0);
					profKClipsPlayed[3] |= 0x240;
				}
			}
			if (transmissionActive == 0) {
				BOOL enabled = profKModeSettings[3] & 0x80;
				if (enabled && !(profKClipsPlayed[3] & 0x80)) {
					UINT best = 0;
					int bestPlayer = -1;
					for (UINT i = 0; i < 4; i++) {
						UINT count = TeamFlagCount(i);
						if (best < count) {
							best = count;
							bestPlayer = i;
						}
					}
					UINT second = 0;
					for (UINT i = 0; i < 4; i++) {
						UINT count = TeamFlagCount(i);
						if (second < count && bestPlayer != i) {
							second = count;
						}
					}
					if (best >= second + 2) {
						playProfKClipForMatchingPlayer(0xF, bestPlayer, 0);
						profKClipsPlayed[3] |= 0x480;
					}
				}
			}
		}
	}
	if (transmissionActive == 0 && (profKModeSettings[3] & 0x400) && !(profKClipsPlayed[3] & 0x400)) {
		int lowestPlayer = -1;
		UINT lowest = 5;
		for (UINT i = 0; i < 4; i++) {
			UINT count = TeamFlagCount(i);
			if (lowest > count) {
				lowest = count;
				lowestPlayer = i;
			}
		}
		UINT second = 5;
		for (UINT i = 0; i < 4; i++) {
			UINT count = TeamFlagCount(i);
			if (second > count && lowestPlayer != i) {
				second = count;
			}
		}
		if (second >= lowest + 2) {
			playProfKClipForMatchingPlayer(0x10, lowestPlayer, 0);
			profKClipsPlayed[3] |= 0x480;
		}
	}
	if (transmissionActive == 0 && (profKModeSettings[3] & 0x100) && !(profKClipsPlayed[3] & 0x100)) {
		int best = -10000;
		int bestPlayer = -1;
		for (UINT i = 0; i < 4; i++) {
			CPlayer * player = SlotPlayer(i);
			if (player != NULL) {
				int progress = RaceProgress(player);
				if (best < progress) {
					best = progress;
					bestPlayer = i;
				}
			}
		}
		int second = -10000;
		for (UINT i = 0; i < 4; i++) {
			CPlayer * player = SlotPlayer(i);
			if (player != NULL) {
				int progress = RaceProgress(player);
				if (second < progress && bestPlayer != i) {
					second = progress;
				}
			}
		}
		if (best >= second + 20) {
			if (bestPlayer != -1) {
				CPlayer * player = SlotPlayer(bestPlayer);
				if (player != NULL) {
					playProfKClip(0xF, player->charID, 0);
				}
			}
			profKClipsPlayed[3] |= 0x900;
		}
	}
	if (transmissionActive == 0 && (profKModeSettings[3] & 0x800) && !(profKClipsPlayed[3] & 0x800)) {
		int lowest = 10000;
		int lowestPlayer = -1;
		for (UINT i = 0; i < 4; i++) {
			CPlayer * player = SlotPlayer(i);
			if (player != NULL) {
				int progress = RaceProgress(player);
				if (lowest > progress) {
					lowest = progress;
					lowestPlayer = i;
				}
			}
		}
		int second = 10000;
		for (UINT i = 0; i < 4; i++) {
			CPlayer * player = SlotPlayer(i);
			if (player != NULL) {
				int progress = RaceProgress(player);
				if (second > progress && lowestPlayer != i) {
					second = progress;
				}
			}
		}
		if (second >= lowest + 20) {
			if (lowestPlayer != -1) {
				CPlayer * player = SlotPlayer(lowestPlayer);
				if (player != NULL) {
					playProfKClip(0x10, player->charID, 0);
				}
			}
			profKClipsPlayed[3] |= 0x900;
		}
	}
	if (transmissionActive == 0) {
		if ((profKModeSettings[3] & 0x20) && !(profKClipsPlayed[3] & 0x20) && m_dwOnscreenTimerFrames < 0xE10) {
			UINT best = 0;
			int bestPlayer = -1;
			for (UINT i = 0; i < 4; i++) {
				UINT score = g_lpTagManager.getGraffitiWarsScore(i);
				if (best < score) {
					best = score;
					bestPlayer = i;
				}
			}
			if (bestPlayer != -1) {
				playProfKClipForMatchingPlayer(0xE, bestPlayer, 0);
			}
			profKClipsPlayed[3] |= 0x20;
		}
		if (transmissionActive == 0) {
			if ((profKModeSettings[3] & 0x1000) && !(profKClipsPlayed[3] & 0x1000)) {
				int lapper = -1;
				for (UINT i = 0; i < 4; i++) {
					CPlayer * player = SlotPlayer(i);
					if (player != NULL && player->lap >= 1) {
						lapper = i;
					}
				}
				if (lapper != -1) {
					CPlayer * player = SlotPlayer(lapper);
					if (player != NULL) {
						playProfKClip(0x12, player->charID, 0);
					}
					profKClipsPlayed[3] |= 0x1000;
				}
			}
			if (transmissionActive == 0 && (profKModeSettings[3] & 0x2000) && !(profKClipsPlayed[3] & 0x2000)) {
				int lapper = -1;
				for (UINT i = 0; i < 4; i++) {
					CPlayer * player = SlotPlayer(i);
					if (player != NULL && player->lap >= 2) {
						lapper = i;
					}
				}
				if (lapper != -1) {
					CPlayer * player = SlotPlayer(lapper);
					if (player != NULL) {
						playProfKClip(0x14, player->charID, 0);
					}
					profKClipsPlayed[3] |= 0x2000;
				}
			}
		}
	}
}

// Address: 0x00055530
// Status: matching
// Finishes the setup of the running mission from its bin (the demo
// initializer calls it with FALSE and TRUE); with FALSE only once the mission
// has loaded its bin (setupProgress 2). Returns whether there was a mission
// to set up.
BOOL setupMssnFromBin(BOOL loadBin) {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL) {
		if (loadBin != 0) {
			mission->setupFromBin(1);
			return TRUE;
		}
		if (mission->setupProgress >= 2) {
			mission->setupFromBin(0);
			return TRUE;
		}
	}
	return FALSE;
}

// The mission that is being loaded behind this one.
inline CMission * nextMission() {
	return (CMission *)g_lpActMan->GetAction(eACTID_NEXTMISSION);
}

// Whether a character is among the ones CollectCharacters collected.
inline BOOL CMission::charInPlay(UINT charId) {
	UINT n = charIdsInPlayCnt;
	UINT k;
	for (k = 0; k < charIdsInPlayCnt; k++) {
		if (charIdsInPlay[k] == charId) {
			break;
		}
	}
	return k < n;
}

// The manager of the actions that missions make by key.
inline MissionManagerChildEB * actionManager() {
	return (MissionManagerChildEB *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
}

// Address: 0x0004C1A0
// Status: matching
// Waits for a button press (bits 1 or 4 of the pressed buttons), then deletes
// the child action; goes on when the child is gone.
void CMission::WaitDestructChild3() {
	BOOL pressed = FALSE;
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 5) {
		pressed = TRUE;
	}
	CActBase * child = g_lpActMan->GetAction(childActID);
	if (child != NULL) {
		if (pressed) {
			child->SetDelete(child);
			child->SetDeleteChild(child->m_lpChild);
		}
	} else {
		nextSwitcherFunction = 0x75;
	}
}

// Address: 0x0004C200
// Status: matching
// Tears the mission down: cleans up child 0x12B1 of the mission manager, makes
// the stage object of the stage file and frees the resource list.
void CMission::TearDown() {
	CMissionObjectManager * child = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
	if (child != NULL) {
		child->InitSingletons();
	}
	CStage * stage = new CStage(this, (eACTID)-1, (eACTFLAG)0, (StageBin *)stageFile);
	g_SaveData.ResetTimer((eTIMER)0);
	if (resources != NULL) {
		delete resources;
		resources = NULL;
	}
}

// Address: 0x0004C2A0
// Status: matching
// Removes the entry with the given key from the list of actions: asks the
// stage object manager to drop its cars, deletes the action and unlinks the node.
void CMission::RemoveListEntry(eACTID key) {
	CActBase * manager = g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	if (manager != NULL) {
		for (MissionActNode * node = actNodes; node != NULL; node = node->next) {
			if (node->key == (int)key) {
				((CStageObjectManager *)manager)->DeleteCarGroupCars(node->actID);
				CActBase * act = g_lpActMan->GetAction(node->actID);
				if (act != NULL) {
					act->SetDelete(act);
					act->SetDeleteChild(act->m_lpChild);
				}
				*node->ptrToNextOfPrev = node->next;
				if (node->next != NULL) {
					node->next->ptrToNextOfPrev = node->ptrToNextOfPrev;
				} else {
					actNodesTail = node->ptrToNextOfPrev;
				}
				delete node;
				return;
			}
		}
	}
}

// Address: 0x0004C350
// Status: matching
// Drops every entry of the list of actions: asks the manager action 0xEB to
// drop it, deletes the action and frees the node. 0x4CEB0 ends with a tail jump
// to this.
void CMission::ClearList() {
	CActBase * manager = g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
	MissionActNode * node = actNodes;
	if (node != NULL) {
		do {
			MissionActNode * next = node->next;
			if (manager != NULL) {
				((CStageObjectManager *)manager)->DeleteCarGroupCars(node->actID);
			}
			CActBase * act = g_lpActMan->GetAction(node->actID);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			delete node;
			node = next;
		} while (node != NULL);
		actNodes = node;
		actNodesTail = &actNodes;
	} else {
		actNodesTail = &actNodes;
		actNodes = NULL;
	}
}

// Address: 0x0004C400
// Status: matching
// The end of a list (a type-4 command reached in mode 1) writes the new
// command's flags itself and jumps to the stop of mode 0, rather than falling
// into the mode 3 write: VC7 then merges the two writes after register
// allocation, so the type-4 path enters the mode 3 copy past its reload of the
// command and `mov ecx, g_SaveData` is scheduled between the two argument
// pushes, as in the original.
// Per-frame upkeep of the three text slots of the script (slot 1: the blocking
// command's text, slot 0: transmissions, slot 2: the show text list). Each
// slot counts down the text being shown and, when it ended, steps to the next
// command of its list by the sequencing mode of the command: 0 stops, 1
// continues, 2 continues after writing the command's flags, 3 stops after
// writing them; a following command of type 4 ends the list.
void CMission::DrawTextForFrame() {
	if (showText1Ended != 0) {
		if (showText1Delay > 0) {
			showText1Delay--;
		} else {
			switch (showText1Sequencing) {
			case 2:
				g_SaveData.WriteStateFlags((DWORD *)currentShowText1->header.writes.offset.p,
				                           currentShowText1->header.writes.count);
			case 1:
				currentShowText1 = currentShowText1 + 1;
				if (currentShowText1->args[11].i != 4) {
					if (g_Language.Get() == eLANGUAGE_JA) {
						setShowText(1, currentShowText1->args[7].i, currentShowText1->args[8].i, currentShowText1->args[g_Language.Get()].s, 0);
					} else {
						setShowText(1, currentShowText1->args[7].i, currentShowText1->args[10].i, currentShowText1->args[g_Language.Get()].s, 0);
					}
					Cmd * cmd = currentShowText1;
					showText1Active = 1;
					showText1PageCountdown = showText1PageFrames = cmd->args[9].i;
					showText1Sequencing = cmd->args[11].i;
					showText1Delay = cmd->args[12].i;
					showText1Ended = 0;
					break;
				}
				g_SaveData.WriteStateFlags((DWORD *)currentShowText1->header.writes.offset.p, currentShowText1->header.writes.count);
				goto stop1;
			case 3:
				g_SaveData.WriteStateFlags((DWORD *)currentShowText1->header.writes.offset.p, currentShowText1->header.writes.count);
			case 0:
			stop1:
				showText1Active = 0;
			default:
				showText1Ended = 0;
			}
		}
	} else if (showText1Active != 0) {
		switch (GetWindowState(1)) {
		case 3:
			if (showText1PageFrames > 0) {
				showText1PageFrames--;
			} else {
				TurnPage(1);
				showText1Ended = 1;
			}
			break;
		case 1:
			if (showText1PageCountdown > 0) {
				showText1PageCountdown--;
			} else {
				TurnPage(1);
				showText1PageCountdown = showText1PageFrames;
			}
			break;
		case 0:
			showText1Active = 0;
			break;
		}
	}

	if (transmissionEnded != 0) {
		if (transmissionDelay > 0) {
			transmissionDelay--;
		} else {
			switch (transmissionSequencing) {
			case 2:
				g_SaveData.WriteStateFlags((DWORD *)currentShowTransmission->header.writes.offset.p,
				                           currentShowTransmission->header.writes.count);
			case 1:
				currentShowTransmission = currentShowTransmission + 1;
				if (currentShowTransmission->args[11].i != 4) {
					if (g_Language.Get() == eLANGUAGE_JA) {
						setShowText(0, currentShowTransmission->args[7].i, currentShowTransmission->args[8].i, currentShowTransmission->args[g_Language.Get()].s, 0);
					} else {
						setShowText(0, currentShowTransmission->args[7].i, currentShowTransmission->args[10].i, currentShowTransmission->args[g_Language.Get()].s, 0);
					}
					Cmd * cmd = currentShowTransmission;
					transmissionActive = 1;
					transmissionPageCountdown = transmissionPageFrames = cmd->args[9].i;
					transmissionSequencing = cmd->args[11].i;
					transmissionDelay = cmd->args[12].i;
					if (cmd->args[13].i > 0) {
						playVoiceLine(cmd->args[13].i);
						transmissionEnded = 0;
						break;
					}
					goto stopped;
				}
				g_SaveData.WriteStateFlags((DWORD *)currentShowTransmission->header.writes.offset.p, currentShowTransmission->header.writes.count);
				goto stop0;
			case 3:
				g_SaveData.WriteStateFlags((DWORD *)currentShowTransmission->header.writes.offset.p, currentShowTransmission->header.writes.count);
			case 0:
			stop0:
				transmissionActive = 0;
			default:
			stopped:
				transmissionEnded = 0;
			}
		}
	} else if (transmissionActive != 0) {
		switch (GetWindowState(0)) {
		case 3:
			if (transmissionPageFrames > 0) {
				transmissionPageFrames--;
			} else {
				TurnPage(0);
				transmissionEnded = 1;
			}
			break;
		case 1:
			if (transmissionPageCountdown > 0) {
				transmissionPageCountdown--;
			} else {
				TurnPage(0);
				transmissionPageCountdown = transmissionPageFrames;
			}
			break;
		case 0:
			transmissionActive = 0;
			break;
		}
	}

	if (showTextEnded != 0) {
		if (showTextSequencingDelay > 0) {
			showTextSequencingDelay--;
			return;
		}
		switch (sequencingMode) {
		case 2:
			g_SaveData.WriteStateFlags((DWORD *)currentShowText->header.writes.offset.p,
			                           currentShowText->header.writes.count);
		case 1:
			currentShowText = currentShowText + 1;
			if (currentShowText->args[10].i != 4) {
				if (g_Language.Get() == eLANGUAGE_JA) {
					setShowText(2, 0, currentShowText->args[7].i, currentShowText->args[g_Language.Get()].s, 0);
				} else {
					setShowText(2, 0, currentShowText->args[9].i, currentShowText->args[g_Language.Get()].s, 0);
				}
				Cmd * cmd = currentShowText;
				showTextActive = 1;
				showTextPageCountdown = showTextPageFrames = cmd->args[8].i;
				sequencingMode = cmd->args[10].i;
				showTextSequencingDelay = cmd->args[11].i;
				showTextEnded = 0;
				return;
			}
			g_SaveData.WriteStateFlags((DWORD *)currentShowText->header.writes.offset.p, currentShowText->header.writes.count);
			goto stop2;
		case 3:
			g_SaveData.WriteStateFlags((DWORD *)currentShowText->header.writes.offset.p, currentShowText->header.writes.count);
		case 0:
		stop2:
			showTextActive = 0;
		default:
			showTextEnded = 0;
		}
	} else if (showTextActive != 0) {
		switch (GetWindowState(2)) {
		case 3:
			if (showTextPageFrames > 0) {
				showTextPageFrames--;
			} else {
				TurnPage(2);
				showTextEnded = 1;
			}
			break;
		case 1:
			if (showTextPageCountdown > 0) {
				showTextPageCountdown--;
			} else {
				TurnPage(2);
				showTextPageCountdown = showTextPageFrames;
			}
			break;
		case 0:
			showTextActive = 0;
			break;
		}
	}
}

// Address: 0x0004C8E0
// Status: matching
void CMission::SetOverlay0Flag(Cmd * cmd) {
	SetPlayerOverlayFlag(cmd->args, 1);
}

// Address: 0x0004C900
// Status: matching
void CMission::ClearOverlay0Flag(Cmd * cmd) {
	SetPlayerOverlayFlag(cmd->args, 0);
}

// Address: 0x0004C920
// Status: matching
void CMission::ScriptFadeOn(Cmd * cmd) {
	ScriptFade(cmd->args, 1);
}

// Address: 0x0004C940
// Status: matching
void CMission::ScriptFadeOff(Cmd * cmd) {
	ScriptFade(cmd->args, 0);
}

// Address: 0x0004C960
// Status: matching
// Sets the mission's flags on the game and has every player camera refresh.
void CMission::SetGameFlags() {
	g_lpActMan->SetGlobal(eGLOBAL_MISSIONFLAGS1, layout->missionFlags[0]);
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
			if (camera != NULL) {
				camera->ShowFlagOverlays();
			}
		}
	}
}

// Address: 0x0004C9C0
// Status: matching
// Same as SetGameFlags with the mission flags cleared.
void __cdecl ClearGameFlags() {
	g_lpActMan->SetGlobal(eGLOBAL_MISSIONFLAGS1, 0);
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
			if (camera != NULL) {
				camera->ShowFlagOverlays();
			}
		}
	}
}

// Address: 0x0004CA20
// Status: matching
// Takes the pause screen options (intro flag, marquee text in the current
// language, game type) from the command, and the map objects from the bin.
void CMission::setPauseOptions(Cmd * args) {
	pauseOptions.showPauseIntro = args->args[8].i;
	pauseOptions.pauseMarquee = args->args[g_Language.Get()].s;
	pauseOptions.pauseGameType = args->args[9].i;
	pauseOptions.pauseOption6_MAYBE = args->args[10].i;
	pauseOptions.pauseOption7_MAYBE = args->args[11].i;
	if (layout->mapObjects.offset.p != NULL) {
		pauseOptions.mapObjects = (MapObject *)layout->mapObjects.offset.p;
		pauseOptions.mapObjectCnt = layout->mapObjects.count;
	}
}

// Address: 0x0004CA90
// Status: matching
// Ranks the players of a race: every living player gets its place in
// CPlayer::+0xFC4 (1 for the first), ordered by laps, then section
// (higher first) then distance (lower first) of its progress record; a dead
// player gets -1.
void CMission::RankRace() {
	UINT count = 0;
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				if (state->state != 0xB) {
					int progress = player->racePathMember->lap;
					if (player->lap < progress) {
						player->lap = progress;
					}
					count++;
					player->rank = 0;
				} else {
					player->rank = -1;
				}
			}
		}
	}
	for (UINT placed = 0; placed < count; placed++) {
		int best4C = -100;
		int best44 = -100;
		float best48 = 10000.0f;
		int bestId = -1;
		for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL && player->rank == 0) {
					CSysRacePathManagerMember * progress = player->racePathMember;
					if (progress->lap > best4C) {
						best44 = progress->section;
						best4C = progress->lap;
						best48 = progress->distance;
						bestId = id;
					} else if (progress->lap == best4C) {
						if (progress->section > best44) {
							best4C = progress->lap;
							best48 = progress->distance;
							best44 = progress->section;
							bestId = id;
						} else if (progress->section == best44 && progress->distance < best48) {
							best4C = progress->lap;
							best48 = progress->distance;
							best44 = progress->section;
							bestId = id;
						}
					}
				}
			}
		}
		if (bestId >= 0) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)bestId);
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL) {
					player->rank = placed + 1;
				}
			}
		}
	}
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && player->rank < 0) {
				player->rank = count;
			}
		}
	}
}

// Address: 0x0004CC80
// Status: matching
// TRUE when every player present has lost or is dead (the check also stamps
// the living-time reading into each player on the way).
UINT CMission::EveryoneLostOrDead_MAYBE() {
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			if (state->controller != -1 && state->state != 0xB && state->state != 0xC) {
				return 0;
			}
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				player->m_dwSomeOnscreenTimerTimestamp_MAYBE = m_dwOnscreenTimerFrames;
			}
		}
	}
	return 1;
}

// Address: 0x0004CCF0
// Status: matching
// Counts the distinct characters among the living players of the four
// controllers; a dead player that had a place loses it and its camera shows
// the menu overlay.
UINT CMission::CountCharacters() {
	int seen[4];
	UINT count = 0;
	for (UINT i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				if (state->state == 0xB) {
					if (player->rank >= 0) {
						PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(state->cameraActID);
						if (camera != NULL) {
							ShowWindowMenu(camera->textOverlayID_MAYBE, 8);
						}
						player->rank = -1;
					}
				} else {
					UINT k;
					for (k = 0; k < count; k++) {
						if (seen[k] == player->team) {
							break;
						}
					}
					if (k >= count) {
						seen[count] = player->team;
						count++;
					}
				}
			}
		}
	}
	return count;
}

// Address: 0x0004CDC0
// Status: matching
// Collects the distinct characters among the living players of the four
// controllers into charIdsInPlay.
void CMission::CollectCharacters() {
	charIdsInPlayCnt = 0;
	for (UINT i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && state->state != 0xB) {
				UINT n = charIdsInPlayCnt;
				UINT k;
				for (k = 0; k < charIdsInPlayCnt; k++) {
					if (charIdsInPlay[k] == player->team) {
						break;
					}
				}
				if (k >= n) {
					charIdsInPlay[n] = player->team;
					charIdsInPlayCnt++;
				}
			}
		}
	}
}

// Address: 0x0004CE60
// Status: matching
// Has every living player of the four controllers play its victory dance.
void CMission::PlayVictoryDances() {
	for (UINT i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && state->state != 0xB) {
				player->willPlayVictoryDance = TRUE;
			}
		}
	}
}

// Address: 0x0004CEB0
// Status: matching
// Frees everything the mission allocated from its bin: the portals, regions,
// warps and teleporters it registered with their managers, the actions of its
// object and stationary car lists, the show text slots, and the list of
// actions.
void CMission::FreeBinData() {
	if (portalsAllocated != NULL) {
		for (UINT i = 0; i < layout->portals_MAYBE.count; i++) {
			if (portalsAllocated[i] != 0) {
				g_PortalManager.freePortal(portalsAllocated[i]);
			}
		}
		delete portalsAllocated;
		portalsAllocated = NULL;
	}
	if (planeRegionsAllocated != NULL) {
		for (UINT i = 0; i < layout->planeRegions.count; i++) {
			if (planeRegionsAllocated[i] != 0) {
				g_PlaneRegionManager.freePlaneRegion(planeRegionsAllocated[i]);
			}
		}
		delete planeRegionsAllocated;
		planeRegionsAllocated = NULL;
	}
	if (boxRegionListsAllocated != NULL) {
		for (UINT i = 0; i < layout->boxRegionLists.count; i++) {
			if (boxRegionListsAllocated[i] != 0) {
				g_BoxRegionManager.freeBoxRegion((unsigned *)boxRegionListsAllocated[i]);
			}
		}
		delete boxRegionListsAllocated;
		boxRegionListsAllocated = NULL;
	}
	if (exitNameRegionsAllocated != NULL) {
		for (UINT i = 0; i < layout->exitNameRegions.count; i++) {
			if (exitNameRegionsAllocated[i] != 0) {
				g_ExitNameRegionManager.freeExitNameRegion(exitNameRegionsAllocated[i]);
			}
		}
		delete exitNameRegionsAllocated;
		exitNameRegionsAllocated = NULL;
	}
	if (racePathListsAllocated != NULL) {
		for (UINT i = 0; i < layout->racePathLists.count; i++) {
			if (racePathListsAllocated[i] != 0) {
				g_RacePathManager.freeRacePath(racePathListsAllocated[i]);
			}
		}
		delete racePathListsAllocated;
		racePathListsAllocated = NULL;
	}
	if (cameraRegionsAllocated != NULL) {
		for (UINT i = 0; i < layout->cameraRegions.count; i++) {
			if (cameraRegionsAllocated[i] != 0) {
				g_CameraRegionManager.freeCameraRegion(cameraRegionsAllocated[i]);
			}
		}
		delete cameraRegionsAllocated;
		cameraRegionsAllocated = NULL;
	}
	if (deathWarpsAllocated != NULL) {
		for (UINT i = 0; i < layout->deathWarps.count; i++) {
			if (deathWarpsAllocated[i] != 0) {
				g_DeathWarpManager.freeDeathWarp(deathWarpsAllocated[i]);
			}
		}
		delete deathWarpsAllocated;
		deathWarpsAllocated = NULL;
	}
	if (teleportersAllocated != NULL) {
		for (UINT i = 0; i < layout->teleporters.count; i++) {
			if (teleportersAllocated[i] != 0) {
				g_TeleporterManager.freeTeleporter(teleportersAllocated[i]);
			}
		}
		delete teleportersAllocated;
		teleportersAllocated = NULL;
	}
	if (challengeRegionListsAllocated != NULL) {
		for (UINT i = 0; i < layout->challengeRegionLists.count; i++) {
			if (challengeRegionListsAllocated[i] != 0) {
				g_ChallengeRegionManager.freeChallengeRegion(challengeRegionListsAllocated[i]);
			}
		}
		delete challengeRegionListsAllocated;
		challengeRegionListsAllocated = NULL;
	}
	if (enemyGroupListsAllocated != NULL) {
		for (UINT i = 0; i < layout->enemyGroupLists_MAYBE.count; i++) {
			if (enemyGroupListsAllocated[i].items != NULL) {
				delete enemyGroupListsAllocated[i].items;
			}
		}
		delete enemyGroupListsAllocated;
		enemyGroupListsAllocated = NULL;
	}
	if (objectListsAllocated != NULL) {
		for (UINT i = 0; i < layout->objectLists.count; i++) {
			UINT k = 0;
			if (objectListsAllocated[i].items != NULL) {
				for (; k < objectListsAllocated[i].count; k++) {
					CActBase * act = g_lpActMan->GetAction(objectListsAllocated[i].items[k]);
					if (act != NULL) {
						act->SetDelete(act);
						act->SetDeleteChild(act->m_lpChild);
					}
				}
				delete objectListsAllocated[i].items;
			}
		}
		delete objectListsAllocated;
		objectListsAllocated = NULL;
	}
	if (stationaryCarsListsAllocated != NULL) {
		for (UINT i = 0; i < layout->stationaryCarsLists.count; i++) {
			UINT k = 0;
			if (stationaryCarsListsAllocated[i].items != NULL) {
				for (; k < stationaryCarsListsAllocated[i].count; k++) {
					CActBase * act = g_lpActMan->GetAction(stationaryCarsListsAllocated[i].items[k]);
					if (act != NULL) {
						act->SetDelete(act);
						act->SetDeleteChild(act->m_lpChild);
					}
				}
				delete stationaryCarsListsAllocated[i].items;
			}
		}
		delete stationaryCarsListsAllocated;
		stationaryCarsListsAllocated = NULL;
	}
	if (pickupListsAllocated != NULL) {
		delete pickupListsAllocated;
		pickupListsAllocated = NULL;
	}
	if (graffitiSoulsAllocated != NULL) {
		delete graffitiSoulsAllocated;
		graffitiSoulsAllocated = NULL;
	}
	if (tagListActIDs != NULL) {
		delete tagListActIDs;
		tagListActIDs = NULL;
	}
	if (talkCharactersAllocated != NULL) {
		delete talkCharactersAllocated;
		talkCharactersAllocated = NULL;
	}
	if (pedestrianListsAllocated != NULL) {
		delete pedestrianListsAllocated;
		pedestrianListsAllocated = NULL;
	}
	if (mysteryTapesAllocated != NULL) {
		delete mysteryTapesAllocated;
		mysteryTapesAllocated = NULL;
	}
	if (showText1Active != 0) {
		EndWindow(1);
	}
	if (transmissionActive != 0) {
		EndWindow(0);
	}
	if (showTextActive != 0) {
		EndWindow(2);
	}
	ClearList();
}

// Address: 0x0004D460
// Status: matching
// Fills the summary the pause screen shows: tag counts, the player item
// weights of the bin (as words) and the pause intro flag.
void CMission::FillMissionStats(MissionStats * out) {
	if (out != NULL) {
		out->totalTags = g_lpTagManager.getTotalTagCount();
		out->finishedTags = g_lpTagManager.getFinishedTagCount(FALSE);
		CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
		if (manager != NULL) {
			manager->GetCounts(&out->objectsDefeated, &out->objectsTotal);
			out->extraCount_MAYBE = 0;
		}
		for (UINT i = 0; i < 4; i++) {
			for (UINT j = 0; j < 8; j++) {
				out->itemWeightsWithCamera[i][j] = layout->playerItemWeights[i * 8 + j];
				out->itemWeightsWithoutCamera[i][j] = layout->playerItemWeights[0x20 + i * 8 + j];
			}
		}
		out->pauseOptions = &pauseOptions;
	}
}

// Address: 0x0004D5F0
// Status: matching
// Fills buf with the characters unlocked, in the order of the character table
// charIds: the five after the first player's character going up, then the four
// before it going down. Returns how many distinct characters were written.
UINT CMission::populateSomeCharIdArray(ePLAYERCHARID * buf) {
	UINT count = 0;
	ePLAYERCHARID current = (ePLAYERCHARID)g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1);
	UINT start;
	for (start = 0; start < 32; start++) {
		if (charIds[start] == current) {
			break;
		}
	}
	UINT up = start - 1;
	for (UINT n = 0; n < 5; n++) {
		do {
			up = (up + 1) & 0x1F;
		} while (!g_SaveData.IsCharacterUnlocked(charIds[up]));
		UINT k;
		for (k = 0; k < count; k++) {
			if (buf[k] == charIds[up]) {
				break;
			}
		}
		if (k == count) {
			buf[count] = charIds[up];
			count++;
		}
	}
	UINT down = start;
	for (UINT n = 0; n < 4; n++) {
		do {
			down = (down - 1) & 0x1F;
		} while (!g_SaveData.IsCharacterUnlocked(charIds[down]));
		UINT k;
		for (k = 0; k < count; k++) {
			if (buf[k] == charIds[down]) {
				break;
			}
		}
		if (k == count) {
			buf[count] = charIds[down];
			count++;
		}
	}
	return count;
}

// Address: 0x0004D740
// Status: matching
// Deletes the player states of controllers 2 to 4 (and their children).
void CMission::setDeleteSomePlayerStates() {
	for (UINT i = 1; i < 4; i++) {
		CActBase * state = g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			state->SetDelete(state);
			state->SetDeleteChild(state->m_lpChild);
		}
	}
}

// Address: 0x0004D790
// Status: matching
// Whether the game is not in the transmission state and the mask hits the
// player's setting.
int CMission::IsPlayerSettingOn(int index, UINT mask) {
	if (transmissionActive == 0 && (profKModeSettings[index] & mask) != 0) {
		return 1;
	}
	return 0;
}

// Address: 0x0004D7C0
// Status: matching
// Plays a ProfK clip as the character of the controller's player.
void CMission::playProfKClipForPlayer_MAYBE(UINT clipID, UINT playerID, UINT flags_MAYBE) {
	if (playerID != 0xFFFFFFFF) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(playerID + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				playProfKClip(clipID, player->charID, flags_MAYBE);
			}
		}
	}
}

// Address: 0x0004D810
// Status: matching
// Plays a ProfK clip as the character of the first player whose +0xCA0
// equals matchOn.
void CMission::playProfKClipForMatchingPlayer(UINT clipID, int matchOn, UINT flags_MAYBE) {
	for (UINT i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL && player->team == matchOn) {
				playProfKClip(clipID, player->charID, flags_MAYBE);
				return;
			}
		}
	}
}

// Address: 0x0004D880
// Status: matching
void CMission::setManyPlayerStateFieldsToOne() {
	g_lpActMan->DrawSkip();
	for (int id = eACTID_SOMEPLAYERSTATE_MIN; id <= 0x2B; id++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)id);
		if (state != NULL) {
			state->setSomeFieldToOne();
		}
	}
	playerFieldsSet = 1;
}

inline CResourceManager::CResourceManager() {
	m_lpFront = 0;
	m_lpBack = &m_lpFront;
}

inline CResourceManager::~CResourceManager() {
	FreeAllResources();
}

// Address: 0x00058210
// Status: matching
// CResourceManager::`scalar_deleting_destructor'. It stands behind the constructor
// and waits for the destructor, which waits for FreeAllResources.

// Address: 0x0004D8C0
// Status: matching
// Appends a node for the resource to the list.
inline void CResourceManager::CreateResource(eRESTYPE resType, DWORD dwResId) {
	ResourceNode * node = new ResourceNode;
	node->resType = resType;
	node->dwResId = dwResId;
	// m_lpBack and lpPrevious hold the address of the link to patch
	*m_lpBack = node;
	node->lpPrevious = m_lpBack;
	m_lpBack = &node->lpNext;
	node->lpNext = NULL;
}

// Address: 0x0004D900
// Status: matching
// Frees a resource and unlinks its node.
void CResourceManager::FreeResource(eRESTYPE resType, DWORD dwResId) {
	ResourceNode * node = m_lpFront;
	if (node != NULL) {
		while (node->resType != resType || node->dwResId != dwResId) {
			node = node->lpNext;
			if (node == NULL) {
				return;
			}
		}
		FileFree((eFILETYPE)node->resType, node->dwResId);
		*node->lpPrevious = node->lpNext;
		ResourceNode * next = node->lpNext;
		if (next != NULL) {
			next->lpPrevious = node->lpPrevious;
		} else {
			m_lpBack = node->lpPrevious;
		}
		delete node;
	}
}

// Address: 0x0004D970
// Status: matching
// Frees the loaded resources that the given list does not ask for. Types 0, 3,
// 4 and 0x1D are always kept; a character is kept when listed or when the
// list asks for the current players and it is one of the four players'.
void CResourceManager::FreeUnusedResources(Resource * lpResources, UINT count) {
	ResourceNode * node = m_lpFront;
	while (node != NULL) {
		eRESTYPE type = node->resType;
		ResourceNode * next = node->lpNext;
		switch ((UINT)type) {
		case 0:
		case 3:
		case 4:
		case 0x1D:
			break;
		case 2: {
			UINT k;
			for (k = 0; k < count; k++) {
				if (lpResources[k].resType == 2 && lpResources[k].dwResId == node->dwResId) {
					break;
				}
			}
			if (k < count) {
				break;
			}
			for (k = 0; k < count; k++) {
				if (lpResources[k].resType == 1) {
					break;
				}
			}
			if (k < count) {
				UINT player;
				for (player = 0; player < 4; player++) {
					if (node->dwResId == g_lpActMan->GetGlobal((eGLOBAL)(player + eGLOBAL_CHARID_P1))) {
						break;
					}
				}
				if (player < 4) {
					break;
				}
				FreeResource(node->resType, node->dwResId);
			} else {
				FreeResource(eRESTYPE_CHARACTER, node->dwResId);
			}
			break;
		}
		default: {
			UINT k;
			for (k = 0; k < count; k++) {
				if (type == lpResources[k].resType && node->dwResId == lpResources[k].dwResId) {
					break;
				}
			}
			if (k < count) {
				break;
			}
			FreeResource(type, node->dwResId);
			break;
		}
		}
		node = next;
	}
}

// Address: 0x0004DAA0
// Status: matching
// Frees every resource and empties the list. The reset is written through the
// members (`&m_lpFront`), as in the constructor; a `head` pointer local moved the
// first store above `pop esi`.
void CResourceManager::FreeAllResources() {
	ResourceNode * node = m_lpFront;
	while (node != NULL) {
		ResourceNode * next = node->lpNext;
		FileFree((eFILETYPE)node->resType, node->dwResId);
		delete node;
		node = next;
	}
	m_lpBack = &m_lpFront;
	m_lpFront = NULL;
}

// Address: 0x0004DAE0
// Status: matching
// Frees the loaded characters that are not among the idCount ids at keepIds.
void CResourceManager::FreeCharacter_MAYBE(UINT * keepIds, UINT idCount) {
	ResourceNode * node = m_lpFront;
	while (node != NULL) {
		ResourceNode * next = node->lpNext;
		if (node->resType == eRESTYPE_CHARACTER) {
			UINT k;
			for (k = 0; k < idCount; k++) {
				if (node->dwResId == keepIds[k]) {
					break;
				}
			}
			if (k >= idCount) {
				FreeResource(eRESTYPE_CHARACTER, node->dwResId);
			}
		}
		node = next;
	}
}

#if defined(_WIN32) && !defined(_WIN64)   // the old relocation: the 64-bit build builds the file with WideLoadMission
// Mission bin offsets to pointers. The bin stores every pointer as an offset
// from its start; a zero offset stays zero.
static inline void RebasePtr(MissionBin * bin, BinTagEntry * __ptr32 & field) {   // port: the bin's fields are 32-bit pointers (x64)
	field = (BinTagEntry *)((BYTE *)bin + (UINT)field);
}

static inline void RebasePtr(MissionBin * bin, BinPedestrian * __ptr32 & field) {   // port: the bin's fields are 32-bit pointers (x64)
	field = (BinPedestrian *)((BYTE *)bin + (UINT)field);
}

static inline void RebasePtr(MissionBin * bin, BinChallenge * __ptr32 & field) {   // port: the bin's fields are 32-bit pointers (x64)
	field = (BinChallenge *)((BYTE *)bin + (UINT)field);
}

static inline void RebasePtr(MissionBin * bin, void * __ptr32 & field) {   // port: the bin's fields are 32-bit pointers (x64)
	field = (void *)((BYTE *)bin + (UINT)field);
}

static inline void RebasePtr(MissionBin * bin, char * __ptr32 & field) {   // port: the bin's fields are 32-bit pointers (x64)
	field = (char *)((BYTE *)bin + (UINT)field);
}

static inline void RebaseOff(MissionBin * bin, OffPtr & field) {
	field.p = (BYTE *)bin + field.o;
}

// Rebases a field that holds an offset when it is not zero. A macro, not a
// function: a reference to the field makes the compiler form its address once
// instead of using the field's displacement in each access.
#define RebaseIfSet(bin, field) 	do { 		UINT off_ = *(UINT *)&(field); 		if (off_ > 0) { 			*(UINT *)&(field) = (UINT)(bin) + off_; 		} 	} while (0)

// The same for a field that the original tests and adds to in memory
static inline void RebaseIfSetDirect(MissionBin * bin, void * __ptr32 & field) {   // port: a 32-bit field (x64)
	if ((UINT)field > 0) {
		RebasePtr(bin, field);
	}
}

static inline void RebaseIfSetDirect(MissionBin * bin, char * __ptr32 & field) {   // port: a 32-bit field (x64)
	if ((UINT)field > 0) {
		RebasePtr(bin, field);
	}
}

// The seven arguments of the opcodes 0xBE-0xC0, 0xE8-0xEA and 0xEF are offsets
// Quality: stand-in (a static __forceinline helper; plain inline does not give the bytes, and a macro takes the helper's copy out of the fold)
static __forceinline void ResolveCmdArgs(MissionBin * bin, int opcode, CmdArg * args) {
	switch (opcode) {
	case 0xBE: case 0xBF: case 0xC0:
	case 0xE8: case 0xE9: case 0xEA:
	case 0xEF:
		RebaseIfSetDirect(bin, args[0].s);
		RebaseIfSetDirect(bin, args[1].s);
		RebaseIfSetDirect(bin, args[2].s);
		RebaseIfSetDirect(bin, args[3].s);
		RebaseIfSetDirect(bin, args[4].s);
		RebaseIfSetDirect(bin, args[5].s);
		RebaseIfSetDirect(bin, args[6].s);
	}
}

// Quality: stand-in (a static __forceinline helper; plain inline does not give the bytes, and a macro whose test and rebase read the list's offset takes the helper's copy out of the fold)
static __forceinline void ResolveCmdList(MissionBin * bin, OffCnt & header) {
	if (header.offset.p != NULL) {
		RebaseOff(bin, header.offset);
		for (UINT i = 0; i < header.count; i++) {
			Cmd * cmd = &((Cmd *)header.offset.p)[i];
			RebaseIfSet(bin, cmd->header.conditions.offset.p);
			RebaseIfSetDirect(bin, cmd->header.writes.offset.p);
			ResolveCmdArgs(bin, cmd->header.opcode, cmd->args);
		}
	}
}

// Points of a player path segment: the offsets are cleared when the count is zero
// Quality: stand-in (a static __forceinline helper; plain inline does not give the bytes, and a macro with the segment in a block local takes the helper's copy out of the fold)
static __forceinline void ResolvePathSegment(MissionBin * bin, BinPathSegment * seg) {
	if (seg->points.count > 0) {
		seg->points.offset.p = (BYTE *)bin + seg->points.offset.o;
		for (UINT k = 0; k < seg->points.count; k++) {
			BinPathPoint * point = &((BinPathPoint *)seg->points.offset.p)[k];
			if (point->linksA_MAYBE.count > 0) {
				RebaseOff(bin, point->linksA_MAYBE.offset);
			} else {
				point->linksA_MAYBE.offset.o = 0;
			}
			if (point->linksB_MAYBE.count > 0) {
				RebaseOff(bin, point->linksB_MAYBE.offset);
			} else {
				point->linksB_MAYBE.offset.o = 0;
			}
		}
	} else {
		seg->points.offset.o = 0;
	}
	if (seg->extras_MAYBE.count > 0) {
		RebaseOff(bin, seg->extras_MAYBE.offset);
	} else {
		seg->extras_MAYBE.offset.o = 0;
	}
}

// Entries of BinPlayerPath::entries (8 bytes)
struct BinPathEntry {
	DWORD  unused_0x00;
	void * data;
};

// Player paths are indexed through the bin at each use, as the original reloads them
#define PLAYER_PATH(i) (((BinPlayerPath *)bin->playerPaths.offset.p)[i])
#define PATH_PART(i, j) (((BinPathPart *)PLAYER_PATH(i).parts.offset.p)[j])

// A list whose entries are an offset and a count; the offset is rebased when set
static inline void ResolvePtrCountList(MissionBin * bin, OffCnt & header, UINT & i) {
	void * off = header.offset.p;
	if ((UINT)off > 0) {
		header.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < header.count; i++) {
			BinPtrCount * list = &((BinPtrCount *)header.offset.p)[i];
			RebaseIfSet(bin, list->items);
		}
	}
}

// Address: 0x0004DB30
// Status: matching
// Quality: stand-in (offsets rebased through a macro that writes through a UINT cast, and the paths indexed through the bin at each use, to steer the registers)
// Turns the offsets of a freshly read mission bin into pointers: each list
// header's offset, then the offsets inside the lists that hold further lists.
// A count of zero clears the offset where the original does.
// The resources loop uses the RebaseIfSet macro; spelled as a test of the
// member and RebaseOff it changes VC7's register and zero-constant choices
// for the whole function (the resources loop registers rotate and the enemies
// step keeps its loop offset as a zero register).
// The first three lists and the list headers after the tags read the offset
// into a local before testing it; the tag data, path points and the
// pedestrian offset are kept in locals; offsets are tested as unsigned `> 0`;
// the enemy kind and the path part kind are switches (case 1 laid out first).
// Lists that clear their offset for a zero count test the count first, rebase
// in the then-branch and clear in the else; the top-level ones (challenge
// regions, player paths, segment lists, character previews) rebase through a
// local copy of the offset. The player paths are indexed through the bin at
// each use (PLAYER_PATH/PATH_PART): the original reloads the chain after every
// store and keeps no path or part pointer, which also gives its spill slots.
// Segment points rebase through a direct expression so that the count stays in
// a register for the loop test.
void resolveMissionBinPtrs(MissionBin * mssn) {
	MissionBin * bin = mssn;
	UINT i, j, k;
	void * off;

	UINT resourcesOff = bin->resources.offset.o;
	if (resourcesOff > 0) {
		bin->resources.offset.p = (BYTE *)bin + resourcesOff;
		for (i = 0; i < bin->resources.count; i++) {
			Resource * res = &((Resource *)bin->resources.offset.p)[i];
			RebaseIfSet(bin, res->conditions.offset);
			RebaseIfSet(bin, res->writes.offset);
		}
	}
	UINT coordinatesOff = bin->coordinates.offset.o;
	if (coordinatesOff > 0) {
		bin->coordinates.offset.p = (BYTE *)bin + coordinatesOff;
	}
	UINT tagListsOff = bin->tagLists.offset.o;
	if (tagListsOff > 0) {
		bin->tagLists.offset.p = (BYTE *)bin + tagListsOff;
		for (i = 0; i < bin->tagLists.count; i++) {
			BinTagList * list = &((BinTagList *)bin->tagLists.offset.p)[i];
			if ((UINT)list->entries > 0) {
				RebasePtr(bin, list->entries);
				for (j = 0; j < list->count; j++) {
					BinTagEntry * entry = &list->entries[j];
					BinTagData * data = entry->data;
					if ((UINT)data > 0) {
						data = (BinTagData *)((BYTE *)bin + (UINT)data);
						entry->data = data;
						if (entry->kind == 0) {
							RebaseIfSet(bin, data->marksOffset);
							RebaseIfSet(bin, data->verticesOffset);
							RebaseIfSet(bin, data->volumeOffset);
							RebaseIfSet(bin, data->matrixOffset);
						}
					}
				}
			}
		}
	}
	off = bin->enemies.offset.p;
	if ((UINT)off > 0) {
		bin->enemies.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < bin->enemies.count; i++) {
			BinEnemy * enemy = &((BinEnemy *)bin->enemies.offset.p)[i];
			RebaseIfSet(bin, enemy->extraOffset_MAYBE);
			RebaseIfSet(bin, enemy->data);
			switch (enemy->kind) {
			case 10:
				for (j = 0; j < enemy->dataCount; j++) {
					BinEnemyData10 * data = &((BinEnemyData10 *)enemy->data)[j];
					RebaseIfSet(bin, data->itemOffset_MAYBE);
				}
				break;
			case 0x10:
				for (j = 0; j < enemy->dataCount; j++) {
					BinEnemyData16 * data = &((BinEnemyData16 *)enemy->data)[j];
					RebaseIfSet(bin, data->itemOffset_MAYBE);
				}
				break;
			}
		}
	}
	off = bin->enemyPaths_MAYBE.offset.p;
	if ((UINT)off > 0) {
		bin->enemyPaths_MAYBE.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < bin->enemyPaths_MAYBE.count; i++) {
			BinEnemyPath * path = &((BinEnemyPath *)bin->enemyPaths_MAYBE.offset.p)[i];
			BinEnemyPathPoint * points = path->points;
			if ((UINT)points > 0) {
				points = (BinEnemyPathPoint *)((BYTE *)bin + (UINT)points);
				path->points = points;
				for (j = 0; j < path->count; j++) {
					RebaseIfSetDirect(bin, points[j].linkOffset_MAYBE);
				}
			}
			RebaseIfSet(bin, path->extraOffset_MAYBE);
		}
	}
	ResolvePtrCountList(bin, bin->enemyGroupLists_MAYBE, i);
	off = bin->planeRegions.offset.p;
	if ((UINT)off > 0) {
		bin->planeRegions.offset.p = (BYTE *)bin + (UINT)off;
	}
	off = bin->portals_MAYBE.offset.p;
	if ((UINT)off > 0) {
		bin->portals_MAYBE.offset.p = (BYTE *)bin + (UINT)off;
	}
	off = bin->teleporters.offset.p;
	if ((UINT)off > 0) {
		bin->teleporters.offset.p = (BYTE *)bin + (UINT)off;
	}
	ResolvePtrCountList(bin, bin->boxRegionLists, i);
	ResolvePtrCountList(bin, bin->pickupLists, i);
	ResolvePtrCountList(bin, bin->objectLists, i);
	ResolvePtrCountList(bin, bin->stationaryCarsLists, i);
	off = bin->pedestrianLists.offset.p;
	if ((UINT)off > 0) {
		bin->pedestrianLists.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < bin->pedestrianLists.count; i++) {
			BinPedestrianList * list = &((BinPedestrianList *)bin->pedestrianLists.offset.p)[i];
			if ((UINT)list->items > 0) {
				RebasePtr(bin, list->items);
				for (j = 0; j < list->count; j++) {
					BinPedestrian * ped = &list->items[j];
					UINT pedOff = (UINT)ped->dataOffset_MAYBE;
					if (pedOff > 0 && ped->kind != -1) {
						ped->dataOffset_MAYBE = (void *)((UINT)bin + pedOff);
					}
				}
			}
		}
	}
	off = bin->talkCharacters.offset.p;
	if ((UINT)off > 0) {
		bin->talkCharacters.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < bin->talkCharacters.count; i++) {
			BinTalkCharacter * talk = &((BinTalkCharacter *)bin->talkCharacters.offset.p)[i];
			RebaseIfSet(bin, talk->talkOffset_MAYBE);
		}
	}
	off = bin->graffitiSouls.offset.p;
	if ((UINT)off > 0) {
		bin->graffitiSouls.offset.p = (BYTE *)bin + (UINT)off;
	}
	if (bin->challengeRegionLists.count > 0) {
		UINT listOff = bin->challengeRegionLists.offset.o;
		bin->challengeRegionLists.offset.p = (BYTE *)bin + listOff;
		for (i = 0; i < bin->challengeRegionLists.count; i++) {
			BinChallengeList * list = &((BinChallengeList *)bin->challengeRegionLists.offset.p)[i];
			if (list->count > 0) {
				RebasePtr(bin, list->items);
				for (j = 0; j < list->count; j++) {
					BinChallenge * item = &list->items[j];
					if (item->steps.count > 0) {
						RebaseOff(bin, item->steps.offset);
					} else {
						item->steps.offset.o = 0;
					}
					if (item->conditions_MAYBE.count > 0) {
						RebaseOff(bin, item->conditions_MAYBE.offset);
					} else {
						item->conditions_MAYBE.offset.o = 0;
					}
				}
			} else {
				list->items = NULL;
			}
		}
	} else {
		bin->challengeRegionLists.offset.o = 0;
	}
	off = bin->unused2.offset.p;
	if ((UINT)off > 0) {
		bin->unused2.offset.p = (BYTE *)bin + (UINT)off;
	}
	off = bin->exitNameRegions.offset.p;
	if ((UINT)off > 0) {
		bin->exitNameRegions.offset.p = (BYTE *)bin + (UINT)off;
	}
	ResolvePtrCountList(bin, bin->racePathLists, i);
	off = bin->cameraRegions.offset.p;
	if ((UINT)off > 0) {
		bin->cameraRegions.offset.p = (BYTE *)bin + (UINT)off;
	}
	if (bin->playerPaths.count > 0) {
		UINT listOff = bin->playerPaths.offset.o;
		bin->playerPaths.offset.p = (BYTE *)bin + listOff;
		for (i = 0; i < bin->playerPaths.count; i++) {
			if (PLAYER_PATH(i).parts.count != 0) {
				RebaseOff(bin, PLAYER_PATH(i).parts.offset);
				for (j = 0; j < PLAYER_PATH(i).parts.count; j++) {
					switch (PATH_PART(i, j).kind) {
					case 1: {
						RebasePtr(bin, PATH_PART(i, j).data);
						BinPathSegmentList * segs = (BinPathSegmentList *)PATH_PART(i, j).data;
						if (segs->segments.count > 0) {
							UINT segsOff = segs->segments.offset.o;
							segs->segments.offset.p = (BYTE *)bin + segsOff;
							for (k = 0; k < segs->segments.count; k++) {
								ResolvePathSegment(bin, &((BinPathSegment *)segs->segments.offset.p)[k]);
							}
						} else {
							segs->segments.offset.o = 0;
						}
						break;
					}
					case 0:
						RebasePtr(bin, PATH_PART(i, j).data);
						ResolvePathSegment(bin, (BinPathSegment *)PATH_PART(i, j).data);
						break;
					}
				}
			} else {
				PLAYER_PATH(i).parts.offset.o = 0;
			}
			if (PLAYER_PATH(i).entries.count > 0) {
				RebaseOff(bin, PLAYER_PATH(i).entries.offset);
				for (j = 0; j < PLAYER_PATH(i).entries.count; j++) {
					RebasePtr(bin, ((BinPathEntry *)PLAYER_PATH(i).entries.offset.p)[j].data);
				}
			} else {
				PLAYER_PATH(i).entries.offset.o = 0;
			}
		}
	} else {
		bin->playerPaths.offset.o = 0;
	}
	off = bin->recordings.offset.p;
	if ((UINT)off > 0) {
		bin->recordings.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < bin->recordings.count; i++) {
			((BinRecording **)bin->recordings.offset.p)[i] = (BinRecording *)((BYTE *)bin + (UINT)((BinRecording **)bin->recordings.offset.p)[i]);
			BinRecording * rec = ((BinRecording **)bin->recordings.offset.p)[i];
			rec->inputRecord = rec + 1;
		}
	}
	off = bin->mapObjects.offset.p;
	if ((UINT)off > 0) {
		bin->mapObjects.offset.p = (BYTE *)bin + (UINT)off;
	}
	off = bin->deathWarps.offset.p;
	if ((UINT)off > 0) {
		bin->deathWarps.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < bin->deathWarps.count; i++) {
			RebasePtr(bin, ((BinDeathWarp *)bin->deathWarps.offset.p)[i].dataPtr_MAYBE);
		}
	}
	off = bin->copSpawnCameras.offset.p;
	if ((UINT)off > 0) {
		bin->copSpawnCameras.offset.p = (BYTE *)bin + (UINT)off;
	}
	off = bin->flagLists.offset.p;
	if ((UINT)off > 0) {
		bin->flagLists.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < bin->flagLists.count; i++) {
			RebasePtr(bin, ((BinPtrCount *)bin->flagLists.offset.p)[i].items);
		}
	}
	off = bin->mysteryTapes.offset.p;
	if ((UINT)off > 0) {
		bin->mysteryTapes.offset.p = (BYTE *)bin + (UINT)off;
	}
	off = bin->deathBalls.offset.p;
	if ((UINT)off > 0) {
		bin->deathBalls.offset.p = (BYTE *)bin + (UINT)off;
	}
	if (bin->characterPreviewLists.count > 0) {
		UINT listOff = bin->characterPreviewLists.offset.o;
		bin->characterPreviewLists.offset.p = (BYTE *)bin + listOff;
		for (i = 0; i < bin->characterPreviewLists.count; i++) {
			RebasePtr(bin, ((BinPtrCount *)bin->characterPreviewLists.offset.p)[i].items);
		}
	}
	ResolveCmdList(bin, bin->immediateCmds);
	ResolveCmdList(bin, bin->listenerCmds);
	ResolveCmdList(bin, bin->nonblockingCmds);
	ResolveCmdList(bin, bin->blockingCmds);
	off = bin->missionExits.offset.p;
	if ((UINT)off > 0) {
		bin->missionExits.offset.p = (BYTE *)bin + (UINT)off;
		for (i = 0; i < bin->missionExits.count; i++) {
			MissionExit * exit = &((MissionExit *)bin->missionExits.offset.p)[i];
			ResolveCmdArgs(bin, exit->opcode, exit->args);
		}
	}
}
#endif

// Address: 0x0004E930
// Status: matching
// Creates the mission (action 9) under the mission manager and records the id
// in the manager's field 0x50.
void __cdecl MissionCreate(UINT chapter, UINT idDigits34, BOOL alwaysFalse) {
	CMissionManager * mgr = (CMissionManager *)g_lpActMan->GetAction(eACTID_MISSIONMANAGER);
	if (mgr != NULL) {
		new CMission(mgr, eACTID_MISSION, (eACTFLAG)0, chapter, idDigits34, alwaysFalse);
		mgr->missionActID = eACTID_MISSION;
	}
}

// Address: 0x0004E9B0
// Status: matching
// MissionCreate for the next mission (action 0xA).
void __cdecl createMission(UINT chapter, UINT mssnDigits34, BOOL alwaysFalse) {
	CMissionManager * mgr = (CMissionManager *)g_lpActMan->GetAction(eACTID_MISSIONMANAGER);
	if (mgr != NULL) {
		new CMission(mgr, eACTID_NEXTMISSION, (eACTFLAG)0, chapter, mssnDigits34, alwaysFalse);
		mgr->missionActID = eACTID_NEXTMISSION;
	}
}

// Address: 0x0004EA30
// Status: matching
// Whether the mission has finished the first two steps of its setup.
BOOL IsMissionSetUp() {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL && mission->setupProgress >= 2) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0004EA50
// Status: matching
// Fills the pause screen summary from the mission.
void FillPauseSummary(MissionStats * out) {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL) {
		mission->FillMissionStats(out);
	}
}

// Address: 0x0004EA70
// Status: matching
// The mission's fifth flag word, inverted; all ones without a mission.
UINT getMissionFlags5Inverted() {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	UINT flags = 0xFFFFFFFF;
	if (mission != NULL) {
		flags = ~mission->layout->missionFlags[4];
	}
	return flags;
}

// Address: 0x0004EAA0
// Status: matching
// Texture stage key for a draw kind: 0x100 for 0, 0x101 for 1, else -1.
int TextureKeyForKind(int kind) {
	switch (kind) {
	case 0:
		return 0x100;
	case 1:
		return 0x101;
	}
	return -1;
}

// Address: 0x0004EAC0
// Status: matching
void getSmthFromInactiveMssnStg(int animGroup) {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL && mission->stageFile != NULL) {
		((StageBin *)mission->stageFile)->SetAnimGroup(animGroup);
	}
}

// Address: 0x0004EAF0
// Status: matching
// Clears the per-controller and per-player globals: spawn index, controller
// and the two other per-player globals of the 32 slots, then the stamina
// globals and the saved can count.
void __cdecl resetSomeGlobals() {
	for (UINT i = 0; i < 0x20; i++) {
		g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_SPAWNPOSINDEX_BASE + i), i);
		g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_CONTROLLER_BASE + i), (DWORD)-1);
		g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_CONTROLLER_BASE + 0x40 + i), (DWORD)-1);
		g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_CONTROLLER_BASE + 0x60 + i), 0);
	}
	for (UINT i = 0; i < 0x20; i++) {
		g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_SOMESTAMINA_BASE + i), (DWORD)-1);
	}
	g_lpActMan->SetGlobal(eGLOBAL_SAVEDCANCOUNT, 0);
}

// Address: 0x0004EB80
// Status: matching
// Tests a bit mask of the Professor K mode settings (byteIndex is a dword
// index into CMission::profKModeSettings); false while a text is showing.
// The function returns with a plain ret.
BOOL testProfKMode(UINT byteIndex, UINT mask) {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL && mission->transmissionActive == 0 && (mission->profKModeSettings[byteIndex] & mask)) {
		return TRUE;
	}
	return FALSE;
}

// Address: 0x0004EBC0
// Status: matching
// Finds the first of the four players that has a controller, is in the
// default state and has pressed button 1 on a connected pad, and stores its
// controller index.
BOOL FindPressedController(UINT * out) {
	for (UINT i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL && state->controller != -1 && state->state == 0
			&& (g_inputs[state->controller].pressedButtonMask & 1) && g_inputs[state->controller].connected != 0) {
			*out = state->controller;
			if (*out == 4) {
				*out = g_activeController_MAYBE;
			}
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x0004EC30
// Status: matching
// Finds the first of the four players whose pad is not connected and who is
// in a state the mission can wait in (default, 7, or 0xB when the bin allows
// several controllers) and stores its controller index.
BOOL __cdecl getSomeController_MAYBE(UINT * out) {
	for (UINT i = 0; i < 4; i++) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL && state->controller != -1) {
			CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
			if (mission != NULL
				&& (state->state == 0 || state->state == 7 || (state->state == 0xB && mission->layout->multipleControllers != 0))
				&& g_inputs[state->controller].connected == 0) {
				*out = state->controller;
				if (*out == 4) {
					*out = g_activeController_MAYBE;
				}
				return TRUE;
			}
		}
	}
	return FALSE;
}

// Non-base fields of the key editor, at offset 0x44 in the manager. Accessing
// this subobject separately preserves the action-pointer null test in step 0x11.
// Layout: stand-in (a second view of the manager's fields, used to keep a null test)
struct MissionKeyEditorFields {
	UINT   execSwitchValue;       // 0x44
	BOOL   titleFileLoaded;       // 0x48, the title file FileFree'd by the destructor
	BOOL   needsToResetSomeGlobals; // 0x4C
	DWORD  missionActID;
	UINT   highlightedPlayer;     // 0x54
	UINT   decrementHeldFrames;   // 0x58, frames the left/right key has been held
	UINT   incrementHeldFrames;   // 0x5C
	UINT   keyStringIndices[4];   // 0x60
	UINT   keyIntIndices[4];      // 0x70 (the code compares them unsigned)
	DWORD  keyEditable[4];
	void * playerBlocks[4];           // per-player allocations
	UINT   keyDataEnd_MAYBE[4];
};

// The key editor's pad handling, shared by steps 0xB and 0x11 (the compiler
// inlined it into both): left and right on the pad (buttons 0x1000, 0x2000)
// pick the player, and the button pair 0x4000 and 0x8000 steps that player's
// key number down and up (0..99): once on the press, then on every frame after
// 15 frames of holding.
static inline void MoveKeyHighlight(CMissionManager * mgr) {
	if ((g_activeControllerInput_MAYBE.pressedButtonMask & 0x1000) != 0 && mgr->highlightedPlayer > 0) {
		mgr->decrementHeldFrames = 0;
		mgr->incrementHeldFrames = 0;
		mgr->highlightedPlayer = mgr->highlightedPlayer - 1;
	}
	if ((g_activeControllerInput_MAYBE.pressedButtonMask & 0x2000) != 0 && mgr->highlightedPlayer < 3) {
		mgr->decrementHeldFrames = 0;
		mgr->incrementHeldFrames = 0;
		mgr->highlightedPlayer = mgr->highlightedPlayer + 1;
	}
}

static inline void MoveKeyHighlight(MissionKeyEditorFields * mgr) {
	if ((g_activeControllerInput_MAYBE.pressedButtonMask & 0x1000) != 0 && mgr->highlightedPlayer > 0) {
		mgr->decrementHeldFrames = 0;
		mgr->incrementHeldFrames = 0;
		mgr->highlightedPlayer = mgr->highlightedPlayer - 1;
	}
	if ((g_activeControllerInput_MAYBE.pressedButtonMask & 0x2000) != 0 && mgr->highlightedPlayer < 3) {
		mgr->decrementHeldFrames = 0;
		mgr->incrementHeldFrames = 0;
		mgr->highlightedPlayer = mgr->highlightedPlayer + 1;
	}
}

// Quality: stand-in (a static __forceinline helper; plain inline does not give the bytes, and one macro for both views, the player in a block local, takes the helpers' copies out of the fold)
static __forceinline void EditKeyNumber(CMissionManager * mgr, UINT player, BOOL active) {
	if (active && mgr->highlightedPlayer == player) {
		if ((g_activeControllerInput_MAYBE.heldButtonMask & 0x4000) != 0) {
			if ((mgr->decrementHeldFrames > 0xF || (g_activeControllerInput_MAYBE.pressedButtonMask & 0x4000) != 0)
				&& mgr->keyIntIndices[player] > 0) {
				mgr->keyIntIndices[player] = mgr->keyIntIndices[player] - 1;
			}
			mgr->decrementHeldFrames = mgr->decrementHeldFrames + 1;
		} else {
			mgr->decrementHeldFrames = 0;
		}
		if ((g_activeControllerInput_MAYBE.heldButtonMask & 0x8000) != 0) {
			if ((mgr->incrementHeldFrames > 0xF || (g_activeControllerInput_MAYBE.pressedButtonMask & 0x8000) != 0)
				&& mgr->keyIntIndices[player] < 99) {
				mgr->keyIntIndices[player] = mgr->keyIntIndices[player] + 1;
			}
			mgr->incrementHeldFrames = mgr->incrementHeldFrames + 1;
		} else {
			mgr->incrementHeldFrames = 0;
		}
	}
}

// Quality: stand-in (a static __forceinline helper; plain inline does not give the bytes, and one macro for both views, the player in a block local, takes the helpers' copies out of the fold)
static __forceinline void EditKeyNumber(MissionKeyEditorFields * mgr, UINT player, BOOL active) {
	if (active && mgr->highlightedPlayer == player) {
		if ((g_activeControllerInput_MAYBE.heldButtonMask & 0x4000) != 0) {
			if ((mgr->decrementHeldFrames > 0xF || (g_activeControllerInput_MAYBE.pressedButtonMask & 0x4000) != 0)
				&& mgr->keyIntIndices[player] > 0) {
				mgr->keyIntIndices[player] = mgr->keyIntIndices[player] - 1;
			}
			mgr->decrementHeldFrames = mgr->decrementHeldFrames + 1;
		} else {
			mgr->decrementHeldFrames = 0;
		}
		if ((g_activeControllerInput_MAYBE.heldButtonMask & 0x8000) != 0) {
			if ((mgr->incrementHeldFrames > 0xF || (g_activeControllerInput_MAYBE.pressedButtonMask & 0x8000) != 0)
				&& mgr->keyIntIndices[player] < 99) {
				mgr->keyIntIndices[player] = mgr->keyIntIndices[player] + 1;
			}
			mgr->incrementHeldFrames = mgr->incrementHeldFrames + 1;
		} else {
			mgr->incrementHeldFrames = 0;
		}
	}
}

// Ends the mission manager together with its children (a null manager is left alone).
static inline void DeleteManager(CMissionManager * self) {
	if (self != NULL) {
		self->SetDelete(self);
		self->SetDeleteChild(self->m_lpChild);
	}
}

// Address: 0x0004ECD0
// Status: matching
// Makes the manager's eight children (the per-player state block, lighting,
// effects, the two drawing children, the mission record and two more), then
// picks the first step from global 0xB (0 loading, 1 title demo, 2 debug
// key editor) and clears the per-player allocations and their globals.
CMissionManager::CMissionManager(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag)
	: CActBase(lpParent, ActID, ActFlag) {
	this->m_ActFlag = (eACTFLAG)(this->m_ActFlag | 0x20000);
	this->needsToResetSomeGlobals = 0;
	new CPlayerSlots(this, eACTID_MISSIONMANAGERCHILD_0xB, eFLAGLIST_MISSION);
	new CLightingAction(this, eACTID_MISSIONMANAGERCHILD_0xE7, (eACTFLAG)0);
	new CEffectManager(this, eACTID_EFFECTMANAGER, (eACTFLAG)0x20, 1);
	new CMessageWindowManager(this, eACTID_MISSIONMANAGERCHILD_0x1165,
		(eACTFLAG)(eACTFLAG_NODRAWPHASE2 | eACTFLAG_SKIPDRAWINGSOMETHING | eACTFLAG_CAMERA));
	new CMissionOverlay(this, eACTID_MISSIONOVERLAY,
		(eACTFLAG)(eACTFLAG_NODRAWPHASE2 | eACTFLAG_SKIPDRAWINGSOMETHING | eACTFLAG_CAMERA));
	new CMissionObjectManager(this, eACTID_MISSIONOBJECTMANAGER, (eACTFLAG)0);
	new CVoiceQueue(this, eACTID_MISSIONMANAGERCHILD_0xE9, (eACTFLAG)0);
	new CSoundSources(this, eACTID_MISSIONMANAGERCHILD_0xEA, (eACTFLAG)0);
	this->missionActID = 9;
	switch (g_lpActMan->GetGlobal((eGLOBAL)0xB)) {
	case 0:
		this->execSwitchValue = 0;
		break;
	case 1:
		this->execSwitchValue = 0x12;
		break;
	case 2:
		this->execSwitchValue = 10;
		break;
	}
	this->titleFileLoaded = 0;
	for (UINT i = 0; i < 4; i++) {
		this->playerBlocks[i] = NULL;
		g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_SETBYMSSNMGR_BASE + i), 0);
	}
}

// Address: 0x0004EF00
// Status: matching
// Frees the per-player allocations and the title file.
CMissionManager::~CMissionManager() {
	for (UINT i = 0; i < 4; i++) {
		if (this->playerBlocks[i] != NULL) {
			VirtualFree(this->playerBlocks[i], 0, 0x8000);
		}
	}
	if (this->titleFileLoaded != 0) {
		FileFree(eFILETYPE_TITLE, 0);
	}
}

// The 21 steps of the manager's state machine (execSwitchValue), defined behind the steps
extern void (__fastcall * stepTable[21])(CMissionManager *);

// Address: 0x0004EF90
// Status: matching
// Runs the step the manager is in: a jump table of 21 steps. The linker
// folded the identical steps 1 and 3 (and the table holds the one body twice).
void CMissionManager::Exec0Default() {
	UINT step = execSwitchValue;
	if (step < 0x15) {
		stepTable[step](this);
	}
}

// Address: 0x0004EFA0
// Status: matching
// Step 0: starts loading the first mission.
void __fastcall missionSteps::loadFirstMission(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	MissionCreate(g_lpActMan->GetGlobal(eGLOBAL_CHAPTER), g_lpActMan->GetGlobal(eGLOBAL_MISSIONDIGITS34), FALSE);
	if (g_lpActMan->GetGlobal(eGLOBAL_ISENDING) != 0) {
		g_lpProgress->Show(1, 0);
		mgr->execSwitchValue = 1;
		return;
	}
	g_lpProgress->Show(0, 1);
	mgr->execSwitchValue = 1;
}

// Address: 0x00055590
// Status: matching
// Mission manager switch case 1: waits until the mission has finished its
// loading phase, finishes setup and retires the loading screen.
void __fastcall missionSteps::finishMissionLoad(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL && mission->setupProgress >= 2) {
		if (mgr->needsToResetSomeGlobals != 0) {
			resetSomeGlobals();
			mgr->needsToResetSomeGlobals = 0;
		}
		mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
		if (mission != NULL && mission->setupProgress >= 2) {
			mission->setupFromBin(0);
			mgr->missionActID = 9;
			mgr->execSwitchValue = 7;
			g_lpProgress->Hide();
			return;
		}
	}
}

// Address: 0x0004F010
// Status: matching
// Step 2: loads the next mission (the existing one has been destroyed).
void __fastcall missionSteps::loadNextMission(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	MissionCreate(g_lpActMan->GetGlobal(eGLOBAL_CHAPTER), g_lpActMan->GetGlobal(eGLOBAL_NEXTMISSIONDIGITS34), FALSE);
	g_lpProgress->Show(0, 1);
	mgr->execSwitchValue = 3;
}

// Address: 0x0004F060
// Status: matching
// Step 4: once the old mission is gone, shows the loading screen.
void __fastcall missionSteps::waitOldMissionGone(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	if (g_lpActMan->GetAction(eACTID_MISSION) == NULL) {
		if (g_lpActMan->GetGlobal((eGLOBAL)10) != 0) {
			g_lpProgress->Show(1, 0);
			mgr->execSwitchValue = 5;
			return;
		}
		g_lpProgress->Show(0, 1);
		mgr->execSwitchValue = 5;
	}
}

// Address: 0x0004F0B0
// Status: matching
// Step 5: waits for the new mission to finish loading.
void __fastcall missionSteps::waitNextMissionLoad(CMissionManager * manager) {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_NEXTMISSION);
	if (mission != NULL && mission->setupProgress >= 2) {
		manager->execSwitchValue = 6;
	}
}

// Address: 0x00055600
// Status: matching
// Mission manager switch case 6: replaces the old mission with the next one.
void __fastcall missionSteps::swapInNextMission(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	g_lpActMan->SwapActID(eACTID_MISSION, eACTID_NEXTMISSION);
	if (mgr->needsToResetSomeGlobals != 0) {
		resetSomeGlobals();
		mgr->needsToResetSomeGlobals = 0;
	}
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL && mission->setupProgress >= 2) {
		mission->setupFromBin(0);
		mgr->missionActID = 9;
		mgr->execSwitchValue = 7;
		g_lpProgress->Hide();
		return;
	}
}

// Address: 0x0004F0E0
// Status: matching
// Step 7: the mission runs. Once it is gone, either ends the manager (no
// next mission), reloads the shared textures first (next mission 0x60, the
// chapter intro) or goes on to load the next mission; while a replacement
// exists, waits for the old one to go.
void __fastcall missionSteps::runMission(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	CMission * next = (CMission *)g_lpActMan->GetAction(eACTID_NEXTMISSION);
	if (mission != NULL) {
		if (next != NULL) {
			mgr->execSwitchValue = 4;
		}
		return;
	}
	DWORD digits = g_lpActMan->GetGlobal(eGLOBAL_NEXTMISSIONDIGITS34);
	if (digits == 0xFFFFFFFF) {
		if (manager != NULL) {
			manager->SetDelete(manager);
			manager->SetDeleteChild(manager->m_lpChild);
		}
		return;
	}
	if (digits == 0x60) {
		FileFree(eFILETYPE_MARKPRESSORTEX, 0);
		FileFree(eFILETYPE_MARKDEFAULT, 0);
		g_ResourceManager.FreeAllResources();
		mgr->execSwitchValue = 8;
		return;
	}
	mgr->execSwitchValue = 2;
}

// Address: 0x0004F180
// Status: matching
// Step 8: queues the pressor texture file once the file reads are idle.
void __fastcall missionSteps::queuePressorTexture(CMissionManager * manager) {
	if (!IsReadPending()) {
		if (FileQueue(eFILETYPE_MARKPRESSORTEX, 2)) {
			manager->execSwitchValue = 9;
			g_lpProgress->Show(0, 1);
		}
	}
}

// Address: 0x0004F1C0
// Status: matching
// Step 9: waits for the pressor texture file.
void __fastcall missionSteps::waitPressorTexture(CMissionManager * manager) {
	if (FileCheck(eFILETYPE_MARKPRESSORTEX, 2)) {
		manager->execSwitchValue = 2;
	}
}

// Address: 0x0004F1E0
// Status: matching
// Step 0xA (debug key editor, apparently unused): starts the editor on the
// four players' characters.
void __fastcall missionSteps::startDebugKeyEditor_MAYBE(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	mgr->keyStringIndices[0] = g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1) + 1;
	mgr->keyStringIndices[1] = g_lpActMan->GetGlobal(eGLOBAL_CHARID_P2) + 1;
	mgr->keyStringIndices[2] = g_lpActMan->GetGlobal(eGLOBAL_CHARID_P3) + 1;
	mgr->keyStringIndices[3] = g_lpActMan->GetGlobal(eGLOBAL_CHARID_P4) + 1;
	mgr->keyIntIndices[0] = 0;
	mgr->keyIntIndices[1] = 0;
	mgr->keyIntIndices[2] = 0;
	mgr->keyIntIndices[3] = 0;
	mgr->highlightedPlayer = 0;
	mgr->decrementHeldFrames = 0;
	mgr->incrementHeldFrames = 0;
	mgr->execSwitchValue = 0xB;
}

// Address: 0x0004F250
// Status: matching
// Step 0xB (debug key editor, apparently unused): the pad picks one of the four
// players and steps the number of the key file (D:\KeyNN.dat) up and down;
// pressing the third button reads the four key files into allocations and
// hands them to the globals, then goes on to create the mission (step 0xC). A
// missing file frees everything again and stays in the editor.
void __fastcall missionSteps::runDebugKeyEditor_MAYBE(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	MoveKeyHighlight(mgr);
	EditKeyNumber(mgr, 0, mgr->keyStringIndices[0] > 0);
	EditKeyNumber(mgr, 1, mgr->keyStringIndices[1] > 0);
	EditKeyNumber(mgr, 2, mgr->keyStringIndices[2] > 0);
	EditKeyNumber(mgr, 3, mgr->keyStringIndices[3] > 0);
	if ((g_activeControllerInput_MAYBE.pressedButtonMask & 4) != 0) {
		BOOL failed = FALSE;
		for (UINT i = 0; i < 4; i++) {
			if (mgr->keyStringIndices[i] > 0) {
				if (mgr->keyIntIndices[i] > 0) {
					char path[260];
					wsprintf(path, "D:\\Key%02d.dat", mgr->keyIntIndices[i]);
					HANDLE file = CreateFile(path, 0x80000000, 0, NULL, 3, 0x80, NULL);
					if (file != (HANDLE)0xFFFFFFFF) {
						DWORD sizeHigh;
						DWORD size = GetFileSize(file, &sizeHigh);
						// the file is a record (PlayerRecordDisc) and its input stream; the game's record is made from the first and
						// has the stream after it
						UINT streamSize = size > sizeof(PlayerRecordDisc) ? size - sizeof(PlayerRecordDisc) : 0;
						SomePerPlayerObjMember * block = (SomePerPlayerObjMember *)VirtualAlloc(NULL, sizeof(SomePerPlayerObjMember) + streamSize, 0x3000, 4);
						mgr->playerBlocks[i] = block;
						PlayerRecordDisc disc;
						memset(&disc, 0, sizeof(disc));
						DWORD bytesRead = 0;
						ReadFile(file, &disc, sizeof(disc), &bytesRead, NULL);
						ReadFile(file, PlayerRecordStream(block), streamSize, &bytesRead, NULL);
						FlushFileBuffers(file);
						CloseHandle(file);
						WidePlayerRecord(block, &disc, PlayerRecordStream(block));
					} else {
						failed = TRUE;
					}
					g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SETBYMSSNMGR_BASE + i), mgr->playerBlocks[i]);
				} else {
					g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_SETBYMSSNMGR_BASE + i), 0);
				}
			}
		}
		if (failed) {
			for (UINT i = 0; i < 4; i++) {
				if (mgr->playerBlocks[i] != NULL) {
					VirtualFree(mgr->playerBlocks[i], 0, 0x8000);
					mgr->playerBlocks[i] = NULL;
				}
			}
			return;
		}
		mgr->execSwitchValue = 0xC;
	}
}

// Address: 0x0004F570
// Status: matching
// Step 0xC: creates the mission once the key files are in.
void __fastcall missionSteps::createKeyEditorMission_MAYBE(CMissionManager * manager) {
	MissionCreate(g_lpActMan->GetGlobal(eGLOBAL_CHAPTER), g_lpActMan->GetGlobal(eGLOBAL_MISSIONDIGITS34), FALSE);
	manager->execSwitchValue = 0xD;
}

// Address: 0x00055670
// Status: matching
// Mission manager switch case 0xD.
void __fastcall missionSteps::finishKeyEditorMission_MAYBE(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission != NULL && mission->setupProgress >= 2) {
		if (mgr->needsToResetSomeGlobals != 0) {
			resetSomeGlobals();
			mgr->needsToResetSomeGlobals = 0;
		}
		mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
		if (mission != NULL && mission->setupProgress >= 2) {
			mission->setupFromBin(0);
			mgr->missionActID = 9;
			mgr->execSwitchValue = 0xE;
		}
	}
}

// Address: 0x000556D0
// Status: matching
// Mission manager switch case 0xE: when no mission exists, hands each active
// player's block to a fresh allocation, stores them as globals and creates the
// mission from the chapter and mission digits.
void __fastcall missionSteps::startKeyEditorMission_MAYBE(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	if (g_lpActMan->GetAction(eACTID_MISSION) == NULL) {
		for (UINT i = 0; i < 4; i++) {
			g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_SPAWNPOSINDEX_BASE + i), 0xFFFFFFFF);
		}
		CPlayerSlots * child =
			(CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		for (UINT i = 0; i < 4; i++) {
			if (mgr->keyStringIndices[i] > 0) {
				if (mgr->keyIntIndices[i] == 0) {
					SomePerPlayerObjMember * block =
						(SomePerPlayerObjMember *)VirtualAlloc(NULL, sizeof(SomePerPlayerObjMember) + 0x20000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
					mgr->playerBlocks[i] = block;
					*block = child->perPlayer[i];
					block->state = 2;
					block->recordOffset = 0;
					block->inputRecord = PlayerRecordStream(block);
					block->path = NULL;
				}
				g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SETBYMSSNMGR_BASE + i), mgr->playerBlocks[i]);
			}
		}
		g_lpActMan->SetGlobal((eGLOBAL)11, 3);
		// Arguments are evaluated right to left: alwaysFalse, digits 3 and 4, chapter.
		MissionCreate(g_lpActMan->GetGlobal(eGLOBAL_CHAPTER), g_lpActMan->GetGlobal(eGLOBAL_MISSIONDIGITS34), FALSE);
		CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
		if (mission != NULL) {
			mission->setupFromBin(1);
		}
		mgr->execSwitchValue = 0xF;
	}
}

// Address: 0x0004F5B0
// Status: matching
// Step 0xF: waits for the mission to end.
void __fastcall missionSteps::waitKeyEditorMissionEnd_MAYBE(CMissionManager * manager) {
	if (g_lpActMan->GetAction(eACTID_MISSION) == NULL) {
		manager->execSwitchValue = 0x10;
	}
}

// Address: 0x0004F5D0
// Status: matching
// Step 0x10: once the mission is gone, marks which players the editor can
// save (a character set and no key file loaded for it), points each marked
// player's saved range at the block of the mission manager's child 0xB,
// restarts the block (state 1, offset 0x34) and removes the manager's first
// child.
void __fastcall missionSteps::prepareKeySave_MAYBE(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	for (UINT i = 0; i < 4; i++) {
		if (mgr->keyStringIndices[i] <= 0 || mgr->keyIntIndices[i] != 0) {
			mgr->keyEditable[i] = 0;
		} else {
			mgr->keyEditable[i] = 1;
		}
	}
	CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
	for (UINT i = 0; i < 4; i++) {
		if (mgr->keyEditable[i] != 0) {
			mgr->keyDataEnd_MAYBE[i] = child->perPlayer[i].recordOffset + 0x10;
			SomePerPlayerObjMember * block = (SomePerPlayerObjMember *)mgr->playerBlocks[i];
			block->state = 1;
			block->recordOffset = 0;
			block->inputRecord = NULL;
		} else {
			mgr->keyDataEnd_MAYBE[i] = 0;
		}
	}
	CActBase * first = mgr->m_lpChild;
	first->SetDeleteChild(first);
	mgr->highlightedPlayer = 0;
	mgr->decrementHeldFrames = 0;
	mgr->incrementHeldFrames = 0;
	mgr->execSwitchValue = 0x11;
}

// Address: 0x0004F670
// Status: matching
// Step 0x11: the same key editor after the mission, for the players marked by
// step 0x10; the third button writes each marked player's allocation (up to
// the saved range) to D:\KeyNN.dat and ends the manager. The separate field
// subobject view keeps the original null check before deleting the action:
// accesses through a full manager view make VC7 remove that check.
void __fastcall missionSteps::runKeySave_MAYBE(CMissionManager * manager) {
	MissionKeyEditorFields * mgr = (MissionKeyEditorFields *)((BYTE *)manager + sizeof(CActBase));
	MoveKeyHighlight(mgr);
	EditKeyNumber(mgr, 0, mgr->keyEditable[0] != 0);
	EditKeyNumber(mgr, 1, mgr->keyEditable[1] != 0);
	EditKeyNumber(mgr, 2, mgr->keyEditable[2] != 0);
	EditKeyNumber(mgr, 3, mgr->keyEditable[3] != 0);
	if ((g_activeControllerInput_MAYBE.pressedButtonMask & 4) != 0) {
		for (UINT i = 0; i < 4; i++) {
			if (mgr->keyEditable[i] != 0 && mgr->keyIntIndices[i] > 0) {
				char path[260];
				wsprintf(path, "D:\\Key%02d.dat", mgr->keyIntIndices[i]);
				HANDLE file = CreateFile(path, 0x40000000, 0, NULL, 2, 0x80, NULL);
				if (file != (HANDLE)0xFFFFFFFF) {
					DWORD bytesWritten;
					// the file is the record as PlayerRecordDisc has it, then the stream
					PlayerRecordDisc disc;
					WidePlayerRecordDisc(&disc, (SomePerPlayerObjMember *)mgr->playerBlocks[i]);
					WriteFile(file, &disc, sizeof(disc), &bytesWritten, NULL);
					WriteFile(file, PlayerRecordStream((SomePerPlayerObjMember *)mgr->playerBlocks[i]), mgr->keyDataEnd_MAYBE[i], &bytesWritten, NULL);
					CloseHandle(file);
				}
			}
		}
		DeleteManager(manager);
	}
}

// Address: 0x0004F8E0
// Status: matching
// Step 0x12 (title demo): queues the title file once the file reads are idle.
void __fastcall missionSteps::queueTitleFile(CMissionManager * manager) {
	if (!IsReadPending()) {
		FileQueue(eFILETYPE_TITLE, 0);
		manager->execSwitchValue = 0x13;
	}
}

// Address: 0x0004F900
// Status: matching
// Step 0x13: when the title file has loaded, starts the demo.
void __fastcall missionSteps::startTitleDemo(CMissionManager * manager) {
	CMissionManager * mgr = manager;
	if (FileCheck(eFILETYPE_TITLE, 0)) {
		mgr->titleFileLoaded = 1;
		new DemoInitializer(manager, eACTID_DEMOINITIALIZER, (eACTFLAG)0, 0);
		mgr->execSwitchValue = 0x14;
	}
}

// Address: 0x0004F970
// Status: matching
// Step 0x14: ends the manager when the demo is over.
void __fastcall missionSteps::endTitleDemo(CMissionManager * manager) {
	if (g_lpActMan->GetAction(eACTID_DEMOINITIALIZER) == NULL && manager != NULL) {
		manager->SetDelete(manager);
		manager->SetDeleteChild(manager->m_lpChild);
	}
}

// Address: 0x0004F9A0
// Status: matching
// Debug display of the key editor (steps 0xB and 0x11): one line per player
// with the character's key data and the key number being picked.
void CMissionManager::DrawListDefault(unsigned phase) {
	CMissionManager * mgr = this;
	char buf[1024];
	switch (mgr->execSwitchValue) {
	case 0x11: {
		UINT player = 0;
		UINT y = 0x78;
		do {
			g_lpTimesNewRoman->setSomeThings(0x14, 0xFFFFFFFF);
			wsprintf(buf, "Player %d", player);
			g_lpTimesNewRoman->drawFormat(0xA0, y, buf);
			if (mgr->highlightedPlayer == player) {
				g_lpTimesNewRoman->setSomeThings(0x14, 0xFFFFFF00);
			} else {
				g_lpTimesNewRoman->setSomeThings(0x14, 0xFFFFFFFF);
			}
			if (mgr->keyEditable[player] != 0) {
				if (mgr->keyIntIndices[player] != 0) {
					wsprintf(buf, "Key%02d", mgr->keyIntIndices[player]);
				} else {
					wsprintf(buf, "Cancel");
				}
			} else {
				wsprintf(buf, "Disable");
			}
			g_lpTimesNewRoman->drawFormat(400, y, buf);
			y += 0x14;
			player++;
		} while (y < 200);
		g_lpTimesNewRoman->setSomeThings(0x14, 0xFFFFFFFF);
		break;
	}
	case 0xB: {
		UINT player = 0;
		UINT y = 0x78;
		do {
			g_lpTimesNewRoman->setSomeThings(0x14, 0xFFFFFFFF);
			wsprintf(buf, "Player %d", player);
			g_lpTimesNewRoman->drawFormat(0xA0, y, buf);
			if (mgr->highlightedPlayer == player) {
				g_lpTimesNewRoman->setSomeThings(0x14, 0xFFFFFF00);
			} else {
				g_lpTimesNewRoman->setSomeThings(0x14, 0xFFFFFFFF);
			}
			if (mgr->keyStringIndices[player] > 0) {
				if (mgr->keyIntIndices[player] != 0) {
					wsprintf(buf, "Key Data(%s) %d", keyStrings[mgr->keyStringIndices[player]], mgr->keyIntIndices[player]);
				} else {
					wsprintf(buf, "Get Key Data(%s)", keyStrings[mgr->keyStringIndices[player]]);
				}
			} else {
				wsprintf(buf, "Nothing");
			}
			g_lpTimesNewRoman->drawFormat(400, y, buf);
			y += 0x14;
			player++;
		} while (y < 200);
		g_lpTimesNewRoman->setSomeThings(0x14, 0xFFFFFFFF);
		break;
	}
	}
}

// Address: 0x00058240
// Status: matching
// Counts the unlocked characters of the list, makes the tables for them
// (the character index of each, and three that start at -1), and selects the
// slot of the character in global 0xD (player 1's), or slot 0. Inline: it is
// compiled when runNonblockingCmd needs it, and the scalar deleting destructor
// behind it waits for the destructor.
inline CCharacterSelect::CCharacterSelect(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, OffCnt * charPreviewList, Coordinates * coords, void * playerPaths1, void * playerPaths2, void * playerPaths3)
	: CActBase(lpParent, ActID, ActFlag) {
	charPreviews = charPreviewList;
	this->coords = coords;
	playerPaths[0] = playerPaths1;
	playerPaths[1] = playerPaths2;
	playerPaths[2] = playerPaths3;
	charCount = 0;
	UINT i;
	for (i = 0; i < charPreviews->count; i++) {
		if (g_SaveData.IsCharacterUnlocked((ePLAYERCHARID)((CharPreview *)charPreviews->offset.p)[i].charId)) {
			charCount++;
		}
	}
	someIndices = (UINT *)operator new(charCount * sizeof(UINT));
	UINT n = 0;
	for (i = 0; i < charPreviews->count; i++) {
		if (g_SaveData.IsCharacterUnlocked((ePLAYERCHARID)((CharPreview *)charPreviews->offset.p)[i].charId)) {
			someIndices[n++] = i;
		}
	}
	initializedToAllNegOne1 = (int *)operator new(charCount * sizeof(int));
	for (i = 0; i < charCount; i++) {
		initializedToAllNegOne1[i] = -1;
	}
	initializedToAllNegOne2 = (int *)operator new(charCount * sizeof(int));
	initializedToAllNegOne3 = (int *)operator new(charCount * sizeof(int));
	for (i = 0; i < charCount; i++) {
		initializedToAllNegOne2[i] = -1;
		initializedToAllNegOne3[i] = -1;
	}
	DWORD charId = g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1);
	for (someCounter = 0; someCounter < charCount; someCounter++) {
		if (((CharPreview *)charPreviews->offset.p)[someIndices[someCounter]].charId == charId) {
			break;
		}
	}
	if (someCounter >= charCount) {
		someCounter = 0;
	}
	RebuildSlotTables(someCounter);
	g_lpActMan->SetGlobal((eGLOBAL)0x1AD, 0);
	loadStep = 0;
}

// Address: 0x0004FBC0
// Status: matching
// Frees the selection tables.
CCharacterSelect::~CCharacterSelect() {
	delete someIndices;
	delete initializedToAllNegOne2;
	delete initializedToAllNegOne3;
	delete initializedToAllNegOne1;
}

// Address: 0x00058480
// Status: matching
// Steps 0 to 3: follows the highlighted character (global 0x1AD is 1 while
// the previews of the new one are loading), lists the character files not yet
// loaded and queues and creates them one at a time.
void CCharacterSelect::Exec0Default() {
	switch (loadStep) {
	case 0: {
		UINT selected = FindSelectedSlot();
		if (someCounter != selected) {
			someCounter = selected;
			RebuildSlotTables(selected);
			if (!IsCharResourcesLoaded(someCounter)) {
				loadStep = 1;
				g_lpActMan->SetGlobal((eGLOBAL)0x1AD, 1);
			}
		}
		break;
	}
	case 1:
		FreeCharsOutsideWindow(someCounter);
		pendingCount = CollectPendingChars(someCounter);
		pendingIndex = 0;
		loadStep = 2;
		break;
	case 2:
		if (pendingIndex < pendingCount) {
			if (!IsReadPending() && FileQueue(eFILETYPE_PLAYER, pendingChars[pendingIndex])) {
				loadStep = 3;
			}
		} else {
			g_lpActMan->SetGlobal((eGLOBAL)0x1AD, 0);
			loadStep = 0;
		}
		break;
	case 3:
		if (FileCheck(eFILETYPE_PLAYER, pendingChars[pendingIndex])) {
			g_ResourceManager.CreateResource(eRESTYPE_CHARACTER, pendingChars[pendingIndex]);
			pendingIndex++;
			loadStep = 2;
		}
		break;
	}
}

// Address: 0x00055820
// Status: matching
// Each neighbour test is written out in both branches; VC7 merges the identical
// tails into one block through a pointer register (a single pointer chosen by
// the branch instead hoists the array base and gives different registers).
// Rebuilds the per-slot selection tables around one slot: gives the slot and
// its two neighbours (wrapping) an entry in initializedToAllNegOne1/3, then
// drops the entries of slots that lost their object.
void CCharacterSelect::RebuildSlotTables(int slot) {
	UINT i;
	int value;
	for (i = 0; i < charCount; i++) {
		initializedToAllNegOne3[i] = -1;
	}
	value = initializedToAllNegOne1[slot];
	if (value < 0) {
		value = 0;
		initializedToAllNegOne1[slot] = 0;
	}
	if (slot == (int)charCount - 1) {
		if (initializedToAllNegOne1[0] < 0) {
			initializedToAllNegOne1[0] = (value + 4) % 3;
		}
	} else if (initializedToAllNegOne1[slot + 1] < 0) {
		initializedToAllNegOne1[slot + 1] = (value + 4) % 3;
	}
	if (slot == 0) {
		if (initializedToAllNegOne1[charCount - 1] < 0) {
			initializedToAllNegOne1[charCount - 1] = (value + 2) % 3;
		}
	} else if (initializedToAllNegOne1[slot - 1] < 0) {
		initializedToAllNegOne1[slot - 1] = (value + 2) % 3;
	}
	if (initializedToAllNegOne2[slot] < 0) {
		value = AssignFreeSlot(slot);
		initializedToAllNegOne3[slot] = value;
	} else {
		initializedToAllNegOne3[slot] = initializedToAllNegOne2[slot];
	}
	if (slot == (int)charCount - 1) {
		if (initializedToAllNegOne2[0] < 0 && initializedToAllNegOne3[0] < 0) {
			value = AssignFreeSlot(0);
			initializedToAllNegOne3[0] = value;
		} else {
			initializedToAllNegOne3[0] = initializedToAllNegOne2[0];
		}
	} else if (initializedToAllNegOne2[slot + 1] < 0 && initializedToAllNegOne3[slot + 1] < 0) {
		value = AssignFreeSlot(slot + 1);
		initializedToAllNegOne3[slot + 1] = value;
	} else {
		initializedToAllNegOne3[slot + 1] = initializedToAllNegOne2[slot + 1];
	}
	if (slot == 0) {
		i = charCount;
		if (initializedToAllNegOne2[i - 1] < 0 && initializedToAllNegOne3[i - 1] < 0) {
			value = AssignFreeSlot(i - 1);
			initializedToAllNegOne3[charCount - 1] = value;
		} else {
			initializedToAllNegOne3[i - 1] = initializedToAllNegOne2[i - 1];
		}
	} else if (initializedToAllNegOne2[slot - 1] < 0 && initializedToAllNegOne3[slot - 1] < 0) {
		value = AssignFreeSlot(slot - 1);
		initializedToAllNegOne3[slot - 1] = value;
	} else {
		initializedToAllNegOne3[slot - 1] = initializedToAllNegOne2[slot - 1];
	}
	for (i = 0; i < charCount; i++) {
		if (initializedToAllNegOne2[i] >= 0 && initializedToAllNegOne3[i] < 0) {
			CActBase * player = g_lpActMan->GetAction((eACTID)(initializedToAllNegOne2[i] + eACTID_SOMEPLAYERSTATE_MIN));
			if (player != NULL) {
				player->SetDelete(player);
				player->SetDeleteChild(player->m_lpChild);
			}
			initializedToAllNegOne2[i] = -1;
			initializedToAllNegOne1[i] = -1;
		}
		initializedToAllNegOne2[i] = initializedToAllNegOne3[i];
	}
}

// Address: 0x00055A80
// Status: matching
// The draw child's constructor is inlined (/Ob1), as is FindSelectedSlot.
// Finds the slot of the selected character, deletes the player objects of the
// other slots, copies the selected slot's start and end positions from the
// coordinates of the mission bin entry entry into the per-player block and
// the globals, then creates the selection screen's draw child.
void CCharacterSelect::PlaceSelectedPlayer(int entry) {
	UINT i;
	UINT selected = FindSelectedSlot();
	for (i = 0; i < charCount; i++) {
		if (initializedToAllNegOne2[i] < 0) {
			continue;
		}
		CActBase * player = g_lpActMan->GetAction((eACTID)(initializedToAllNegOne2[i] + eACTID_SOMEPLAYERSTATE_MIN));
		if (player == NULL) {
			continue;
		}
		if (i == selected) {
			int slot = initializedToAllNegOne2[i];
			CPlayerSlots * child =
				(CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
			SomePerPlayerObjMember * member = &perPlayer[slot];
			*member = child->perPlayer[slot];
			member->state = 0xA;
			member->startFlags_MAYBE = 0;
			member->startSpeed = 0;
			Coordinates * coord = &coords[entry];
			D3DVECTOR * endPos = NULL;
			switch (coord->type) {
			case COORDTYPE_START:
			case COORDTYPE_STARTDEST: {
				vCopy(&member->startPosMaybe, &coord->startPos);
				vCopy(&member->startAngleX, coord->startAngles);
				break;
			}
			}
			UINT type = coord->type;
			if (type > COORDTYPE_START && type <= COORDTYPE_STARTDEST) {
				endPos = &this->endPos[slot];
				*endPos = coord->endPos;
			}
			member->inputRecord = NULL;
			member->path = NULL;
			g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER + slot), member);
			g_lpActMan->SetGlobalPointer((eGLOBAL)(eGLOBAL_ENDPOS + slot), endPos);
			CActBase * linked = g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
			if (linked != NULL) {
				((CPlayer *)linked)->PlaySelectVoice();
			}
		} else {
			player->SetDelete(player);
			player->SetDeleteChild(player->m_lpChild);
		}
	}
	new CCharacterSelect_child(this, eACTID_NOTINDEXED, eACTFLAG_CAMERA);
}

// Address: 0x0004FC40
// Status: matching
// Index of the character in the selection list that matches the global
// SOMECHARID, or 0 when it is not in the list. Inline: PlaceSelectedPlayer and
// IsSelectedAnimationDone take its body.
inline UINT CCharacterSelect::FindSelectedSlot() {
	DWORD charId = g_lpActMan->GetGlobal(eGLOBAL_SOMECHARID);
	for (UINT i = 0; i < charCount; i++) {
		if (someIndices[i] == charId) {
			return i;
		}
	}
	return 0;
}

// Address: 0x0004FC80
// Status: matching
// Gives the first free player slot (4 to 31) the preview `preview` of the
// selection: copies the child 0xB's block for the slot into the character
// select's own, fills in the start (and end) coordinates of the preview's mission
// bin entry and its path, publishes the block back to the child and sets the
// slot's globals. Returns the slot, or 0 when none is free.
int CCharacterSelect::AssignFreeSlot(int preview) {
	for (int slot = 4; slot < 0x20; slot++) {
		if (!g_lpActMan->ActionIDAvail((eACTID)(slot + eACTID_SOMEPLAYERSTATE_MIN))) {
			continue;
		}
		if (g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER)) != 0) {
			continue;
		}
		UINT index = someIndices[preview];
		g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), ((CharPreview *)charPreviews->offset.p)[index].charId);
		CPlayerSlots * child =
			(CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &perPlayer[slot];
		*member = child->perPlayer[slot];
		int coordIndex = ((CharPreview *)charPreviews->offset.p)[index].coordIndex;
		D3DVECTOR * endPosition = NULL;
		member->state = 4;
		member->startFlags_MAYBE = 0;
		member->startSpeed = 0;
		if (coordIndex >= 0) {
			Coordinates * coord = &coords[coordIndex];
			switch (coord->type) {
			case COORDTYPE_START:
			case COORDTYPE_STARTDEST: {
				vCopy(&member->startPosMaybe, &coord->startPos);
				vCopy(&member->startAngleX, coord->startAngles);
				break;
			}
			}
			UINT type = coord->type;
			if (type > COORDTYPE_START && type <= COORDTYPE_STARTDEST) {
				endPosition = &endPos[slot];
				*endPosition = coord->endPos;
			}
		}
		void * path = playerPaths[initializedToAllNegOne1[preview]];
		member->movementState = 0;
		member->inputRecord = NULL;
		member->path = path;
		child->perPlayer[slot] = *member;
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), member);
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_ENDPOS), endPosition);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), 0xFFFFFFFF);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xED), 0xFFFFFFFF);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), 0);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xCD), 1);
		return slot;
	}
	return 0;
}

// Address: 0x0004FE50
// Status: matching
// TRUE when the character resources of the selection slot slot and the four
// slots after it and the four before it (all wrapping) are loaded.
// Written like its siblings CollectPendingChars and FreeCharsOutsideWindow (members read at
// each use, a for loop over the list); locals for the list, the indices and
// the count change the register choice.
BOOL CCharacterSelect::IsCharResourcesLoaded(int slot) {
	UINT i;
	for (i = 0; i < 5; i++) {
		DWORD resId = ((CharPreview *)charPreviews->offset.p)[someIndices[(slot + i) % charCount]].charId;
		ResourceNode * node;
		for (node = g_ResourceManager.m_lpFront; node != NULL; node = node->lpNext) {
			if (node->resType == eRESTYPE_CHARACTER && node->dwResId == resId) {
				break;
			}
		}
		if (node == NULL) {
			return FALSE;
		}
	}
	for (i = 1; i < 5; i++) {
		DWORD resId = ((CharPreview *)charPreviews->offset.p)[someIndices[(charCount * 9 - i + slot) % charCount]].charId;
		ResourceNode * node;
		for (node = g_ResourceManager.m_lpFront; node != NULL; node = node->lpNext) {
			if (node->resType == eRESTYPE_CHARACTER && node->dwResId == resId) {
				break;
			}
		}
		if (node == NULL) {
			return FALSE;
		}
	}
	return TRUE;
}

// Address: 0x0004FF00
// Status: matching
// Collects, without duplicates, the character resources of the selection slot
// slot, the four slots after it and the four before it (all wrapping) that
// are not loaded yet into pendingChars. Returns how many there are.
UINT CCharacterSelect::CollectPendingChars(int slot) {
	UINT n = 0;
	UINT i = 0;
	UINT * out = pendingChars;
	for (; i < 5; i++) {
		DWORD resId = ((CharPreview *)charPreviews->offset.p)[someIndices[(slot + i) % charCount]].charId;
		UINT k;
		for (k = 0; k < n; k++) {
			if (pendingChars[k] == resId) {
				break;
			}
		}
		if (k < n) {
			continue;
		}
		ResourceNode * node;
		for (node = g_ResourceManager.m_lpFront; node != NULL; node = node->lpNext) {
			if (node->resType == eRESTYPE_CHARACTER && node->dwResId == resId) {
				break;
			}
		}
		if (node != NULL) {
			continue;
		}
		*out = resId;
		n++;
		out++;
	}
	for (i = 1, out = &pendingChars[n]; i < 5; i++) {
		DWORD resId = ((CharPreview *)charPreviews->offset.p)[someIndices[(charCount * 9 - i + slot) % charCount]].charId;
		UINT k;
		for (k = 0; k < n; k++) {
			if (pendingChars[k] == resId) {
				break;
			}
		}
		if (k < n) {
			continue;
		}
		ResourceNode * node;
		for (node = g_ResourceManager.m_lpFront; node != NULL; node = node->lpNext) {
			if (node->resType == eRESTYPE_CHARACTER && node->dwResId == resId) {
				break;
			}
		}
		if (node != NULL) {
			continue;
		}
		*out = resId;
		n++;
		out++;
	}
	return n;
}

// Address: 0x00050010
// Status: matching
// Lists, without duplicates, the character resources of the selection slot
// slot, the four slots after it and the four before it (all wrapping) in
// pendingChars and frees the loaded characters that are not among them.
void CCharacterSelect::FreeCharsOutsideWindow(int slot) {
	UINT n = 0;
	UINT i = 0;
	UINT * out = pendingChars;
	for (; i < 5; i++) {
		DWORD resId = ((CharPreview *)charPreviews->offset.p)[someIndices[(slot + i) % charCount]].charId;
		UINT k;
		for (k = 0; k < n; k++) {
			if (pendingChars[k] == resId) {
				break;
			}
		}
		if (k < n) {
			continue;
		}
		*out = resId;
		n++;
		out++;
	}
	for (i = 1, out = &pendingChars[n]; i < 5; i++) {
		DWORD resId = ((CharPreview *)charPreviews->offset.p)[someIndices[(charCount * 9 - i + slot) % charCount]].charId;
		UINT k;
		for (k = 0; k < n; k++) {
			if (pendingChars[k] == resId) {
				break;
			}
		}
		if (k < n) {
			continue;
		}
		*out = resId;
		n++;
		out++;
	}
	g_ResourceManager.FreeCharacter_MAYBE(pendingChars, n);
}

// Address: 0x000500F0
// Status: matching
// Whether the player that the selected character's player action links to (through its
// +0x8D4 action id) has finished its animation (CPlayer::HasAnimationFinished returns
// animationDone); 0 when there is none.
int CCharacterSelect::IsSelectedAnimationDone() {
	UINT selected = FindSelectedSlot();
	if (initializedToAllNegOne2[selected] >= 0) {
		CActBase * player = g_lpActMan->GetAction((eACTID)(initializedToAllNegOne2[selected] + eACTID_SOMEPLAYERSTATE_MIN));
		if (player != NULL) {
			CPlayer * linked = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
			if (linked != NULL) {
				return linked->HasAnimationFinished();
			}
		}
	}
	return 0;
}

// Address: 0x00055CA0
// Status: matching
CharPreviewTexture::CharPreviewTexture(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CDrawBase(lpParent, ActID, Flags) {
	fromActMan = g_lpActMan->m_depthBufferKey0_MAYBE;
	lpMiscFile = FileGet(eFILETYPE_MISC, 0, 5, 3);
	cameraFrame = 0;
	cameraActive = 0;
	m_Viewport.x1 = 0;
	m_Viewport.y1 = 0;
	m_Viewport.x2 = 0x100;
	m_Viewport.y2 = 0x100;
	// follows the selected character, which moves every tick: so does this
	TickRateConvert(*(const void * const *)this);
}

// Address: 0x00050170
// Status: matching
CharPreviewTexture::~CharPreviewTexture() {
}

// Address: 0x00050180
// Status: matching
// Pass 0x13 of the shown preview: selects the render target of the texture
// fromActMan names, clears it and draws the children from the camera.
void CharPreviewTexture::DrawListDefault(unsigned phase) {
	if (cameraActive != 0 && phase == 0x13) {
		if (g_texIndex != g_textureSlots.getTexIndex(fromActMan)) {
			g_texIndex = g_textureSlots.getTexIndex(fromActMan);
			g_pMGameGLInterface->setRenderTargetFromArray(g_textureSlots.getTexIndex(fromActMan));
		}
		g_lpActMan->ClearScreen();
		g_pMGameGLInterface->setViewport(&m_Viewport);
		g_pMGameGLInterface->SetProjection(cameraFov, 1.0f, 5000.0f);
		LookAt(cameraPosition, cameraTarget, cameraRoll);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
	}
}

// Address: 0x00050270
// Status: matching
CharPreviewView::CharPreviewView(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CDrawBase(lpParent, ActID, Flags) {
	lpMiscFile = FileGet(eFILETYPE_MISC, 0, 5, 2);
	cameraFrame = 0;
	cameraActive = 1;
	m_Viewport.x1 = 0x34;
	m_Viewport.y1 = 0x28;
	m_Viewport.x2 = 0x15E;
	m_Viewport.y2 = 0x15C;
	TickRateConvert(*(const void * const *)this);
}

// Address: 0x00050320
// Status: matching
CharPreviewView::~CharPreviewView() {
}

// Address: 0x00050330
// Status: matching
// Finds the selected character's player in the character select, and if it has
// a linked object places the preview camera relative to it: the camera path
// from the misc file when there is one (advanced by 1.0 each frame), otherwise
// the default view down +Z with the 0x3555 value.
void CharPreviewTexture::Exec0Default() {
	CCharacterSelect * select = (CCharacterSelect *)g_lpActMan->GetAction(eACTID_CHARACTERSELECT);
	DWORD charId = g_lpActMan->GetGlobal(eGLOBAL_SOMECHARID);
	cameraActive = 0;
	if (select == NULL) {
		return;
	}
	for (UINT i = 0; i < select->charCount; i++) {
		if (select->someIndices[i] != charId) {
			continue;
		}
		int playerIndex = select->initializedToAllNegOne2[i];
		CActBase * player = g_lpActMan->GetAction((eACTID)(playerIndex + eACTID_SOMEPLAYERSTATE_MIN));
		if (player == NULL) {
			continue;
		}
		CPlayer * subject = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
		if (subject == NULL) {
			continue;
		}
		cameraActive = 1;
		CameraBlock in;
		CameraBlock out;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&subject->position.x);
		in.position.x  = 0.0f;
		in.position.y  = 0.0f;
		in.position.z  = 0.0f;
		in.direction.x = 0.0f;
		in.direction.y = 0.0f;
		in.direction.z = 1.0f;
		in.roll    = 0x3555;
		in.fov    = 0;
		if (lpMiscFile != NULL) {
			SampleCameraAnim(&in, (CameraAnim *)lpMiscFile, cameraFrame, &out);
			AdvanceFrame((CameraAnim *)lpMiscFile, &cameraFrame, g_tickStep, 0);
		} else {
			out = in;
		}
		PopMatrix();
		cameraPosition[0] = out.position.x;
		cameraPosition[1] = out.position.y;
		cameraPosition[2] = out.position.z;
		cameraTarget[0] = out.direction.x;
		cameraTarget[1] = out.direction.y;
		cameraTarget[2] = out.direction.z;
		cameraFov    = out.fov;
		cameraRoll    = out.roll;
	}
}

// Unclaimed: slot 1 of CharPreviewView's vtable points at the same code as
// CharPreviewTexture::Exec0Default (the linker folded the two identical bodies
// into 0x50330), so this copy is verified through the vtable by content.
void CharPreviewView::Exec0Default() {
	CCharacterSelect * select = (CCharacterSelect *)g_lpActMan->GetAction(eACTID_CHARACTERSELECT);
	DWORD charId = g_lpActMan->GetGlobal(eGLOBAL_SOMECHARID);
	cameraActive = 0;
	if (select == NULL) {
		return;
	}
	for (UINT i = 0; i < select->charCount; i++) {
		if (select->someIndices[i] != charId) {
			continue;
		}
		int playerIndex = select->initializedToAllNegOne2[i];
		CActBase * player = g_lpActMan->GetAction((eACTID)(playerIndex + eACTID_SOMEPLAYERSTATE_MIN));
		if (player == NULL) {
			continue;
		}
		CPlayer * subject = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
		if (subject == NULL) {
			continue;
		}
		cameraActive = 1;
		CameraBlock in;
		CameraBlock out;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&subject->position.x);
		in.position.x  = 0.0f;
		in.position.y  = 0.0f;
		in.position.z  = 0.0f;
		in.direction.x = 0.0f;
		in.direction.y = 0.0f;
		in.direction.z = 1.0f;
		in.roll    = 0x3555;
		in.fov    = 0;
		if (lpMiscFile != NULL) {
			SampleCameraAnim(&in, (CameraAnim *)lpMiscFile, cameraFrame, &out);
			AdvanceFrame((CameraAnim *)lpMiscFile, &cameraFrame, g_tickStep, 0);
		} else {
			out = in;
		}
		PopMatrix();
		cameraPosition[0] = out.position.x;
		cameraPosition[1] = out.position.y;
		cameraPosition[2] = out.position.z;
		cameraTarget[0] = out.direction.x;
		cameraTarget[1] = out.direction.y;
		cameraTarget[2] = out.direction.z;
		cameraFov    = out.fov;
		cameraRoll    = out.roll;
	}
}

// The camera of the character preview, posed by the object's pose: the target
// is 14.0 above the object, the position its pose plus an offset (kind 2), its
// offset (0) or the foot of the target on a plane (1). Original defect: the
// position is left uninitialized when the kind is none of 0, 1 or 2, and is then
// copied out.
// An inline helper in the original: the object reaches it as a parameter, and
// VC7 knows that a parameter cannot point to the helper's own locals, so the
// copies into them are scheduled past the loads from the object (the target's
// y is stored after the kind is read); written in the caller (a pointer from
// GetAction, the locals passed to the plane and vAdd calls) every copy is
// serialized. Out pointers to the caller's locals do not do it either.
// Quality: stand-in (forced inline; plain inline does not give the bytes)
// port: character select reads the player as a CPlayer (its position, angles, camera region and first file), not
// through Jet2's CMissionChild1Subject, whose padding has the Xbox's offsets: a 64-bit CPlayer's members are elsewhere.
__forceinline void PosePreviewCamera(CPlayer * subject, float * eyeOut, float * targetOut) {
	D3DVECTOR * subjectPos = &subject->position;
	D3DVECTOR target = *subjectPos;
	D3DVECTOR eye;
	switch (subject->cameraRegionMode) {
	case 0:
		eye = subject->cameraRegionPosition;
		target.y += 14.0f;
		break;
	case 1:
		target.y += 14.0f;
		DistanceToPlane((float *)&eye, (float *)&target, (float *)subject->cameraRegionSettings);
		break;
	case 2:
		eye = *subjectPos;
		target.y += 14.0f;
		vAdd(&eye, &subject->cameraRegionPosition);
		break;
	}
	eyeOut[0] = eye.x;
	eyeOut[1] = eye.y;
	eyeOut[2] = eye.z;
	targetOut[0] = target.x;
	targetOut[1] = target.y;
	targetOut[2] = target.z;
}

// Address: 0x000504E0
// Status: matching
// Finds the selected character's player in the character select and, if the
// linked object has a pose, places the preview camera relative to it.
void CharPreviewView::Exec1Default() {
	CCharacterSelect * select = (CCharacterSelect *)g_lpActMan->GetAction(eACTID_CHARACTERSELECT);
	DWORD charId = g_lpActMan->GetGlobal(eGLOBAL_SOMECHARID);
	if (select == NULL) {
		return;
	}
	for (UINT i = 0; i < select->charCount; i++) {
		if (select->someIndices[i] != charId) {
			continue;
		}
		int playerIndex = select->initializedToAllNegOne2[i];
		CActBase * player = g_lpActMan->GetAction((eACTID)(playerIndex + eACTID_SOMEPLAYERSTATE_MIN));
		if (player == NULL) {
			continue;
		}
		CPlayer * subject = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
		if (subject == NULL || subject->cameraRegionActive == 0) {
			continue;
		}
		PosePreviewCamera(subject, cameraPosition, cameraTarget);
		cameraFov    = 0x3555;
		cameraRoll    = 0;
	}
}

// Address: 0x00050690
// Status: matching
// Pass 0x14 draws the preview texture of CharPreviewTexture as a full screen
// rectangle; pass 0x13 draws the children from the camera.
void CharPreviewView::DrawListDefault(unsigned phase) {
	// Address: 0x001FA080
	// Symbol: ?previewQuad@?1??DrawListDefault@CharPreviewView@@UAEXI@Z@4PAUMenuVertex@@A
	// A screen quad, aligned to a cache line (32 bytes, as its address shows); the alignment
	// also gives the function a frame pointer.
	static __declspec(align(32)) MenuVertex previewQuad[4] = {
		{ 350.0f, 40.0f, 0xFFFFFFFF, 0, 0.0f, 0.0f },
		{ 585.0f, 40.0f, 0xFFFFFFFF, 0, 256.0f, 0.0f },
		{ 330.0f, 216.0f, 0xFFFFFFFF, 0, 20.992f, 256.0f },
		{ 585.0f, 196.0f, 0xFFFFFFFF, 0, 256.0f, 226.816f }
	};
	if (cameraActive == 0) {
		return;
	}
	switch (phase) {
	case 0x14: {
		g_pMGameGLInterface->setViewport(NULL);
		CharPreviewTexture * preview = (CharPreviewTexture *)g_lpActMan->GetAction(eACTID_CHARPREVIEWTEXTURE);
		if (preview != NULL) {
			g_pMGameGLInterface->SetAddressMode(0, FALSE);
			if (g_texIndexPerStage[0] != g_textureSlots.getTexIndex(preview->fromActMan)) {
				g_texIndexPerStage[0] = g_textureSlots.getTexIndex(preview->fromActMan);
				g_pMGameGLInterface->setTextureByIndex(0, g_textureSlots.getTexIndex(preview->fromActMan));
			}
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}
			g_quadBatch->DrawQuad(previewQuad, 0);
			if (g_texIndexPerStage[0] != -1) {
				g_texIndexPerStage[0] = -1;
				g_pMGameGLInterface->setTextureByIndex(0, -1);
			}
			g_pMGameGLInterface->SetAddressMode(0, TRUE);
		}
		break;
	}
	case 0x13:
		if (g_texIndex != -1) {
			g_texIndex = -1;
			g_pMGameGLInterface->setRenderTargetFromArray(-1);
		}
		g_lpActMan->ClearScreen();
		g_pMGameGLInterface->setViewport(&m_Viewport);
		g_pMGameGLInterface->SetProjection(cameraFov, 1.0f, 5000.0f);
		LookAt(cameraPosition, cameraTarget, cameraRoll);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
		break;
	}
}

inline CCharacterSelect_child::CCharacterSelect_child(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CDrawBase(lpParent, ActID, Flags) {
	cameraFrame = 0;
	cameraActive = 0;
}

// Address: 0x00050850
// Status: matching
CCharacterSelect_child::~CCharacterSelect_child() {
}

// Address: 0x00050860
// Status: matching
// The preview camera of the character select's own child: as
// CharPreviewTexture::Exec0Default, but the camera path is the one of the
// linked object (+0xE28) and is advanced by 1.0 with the clamp set.
// Every tick: the camera's path runs a frame's keys in a 60 Hz frame.
void CCharacterSelect_child::Exec0Default() {
	TICK_EVERY(this);
	CCharacterSelect * select = (CCharacterSelect *)g_lpActMan->GetAction(eACTID_CHARACTERSELECT);
	DWORD charId = g_lpActMan->GetGlobal(eGLOBAL_SOMECHARID);
	cameraActive = 0;
	if (select == NULL) {
		return;
	}
	for (UINT i = 0; i < select->charCount; i++) {
		if (select->someIndices[i] != charId) {
			continue;
		}
		int playerIndex = select->initializedToAllNegOne2[i];
		CActBase * player = g_lpActMan->GetAction((eACTID)(playerIndex + eACTID_SOMEPLAYERSTATE_MIN));
		if (player == NULL) {
			continue;
		}
		CPlayer * subject = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
		if (subject == NULL) {
			continue;
		}
		cameraActive = 1;
		CameraBlock in;
		CameraBlock out;
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&subject->position.x);
		RotateX(subject->someAngleYZ);
		RotateZ(subject->someAngleXY);
		RotateY(subject->someAngleXZ + 0x8000);
		void * path = subject->alsoCurrentPlayerFiles[0];
		in.position.x  = 0.0f;
		in.position.y  = 0.0f;
		in.position.z  = 0.0f;
		in.direction.x = 0.0f;
		in.direction.y = 0.0f;
		in.direction.z = 1.0f;
		in.roll    = 0x3555;
		in.fov    = 0;
		if (path != NULL) {
			SampleCameraAnimSmooth(&in, (CameraAnim *)path, cameraFrame, &out);
			AdvanceFrame((CameraAnim *)path, &cameraFrame, 1.0f * g_step, 1);
		} else {
			out = in;
		}
		PopMatrix();
		cameraPosition[0] = out.position.x;
		cameraPosition[1] = out.position.y;
		cameraPosition[2] = out.position.z;
		cameraTarget[0] = out.direction.x;
		cameraTarget[1] = out.direction.y;
		cameraTarget[2] = out.direction.z;
		cameraFov    = out.fov;
		cameraRoll    = out.roll;
	}
}

// Address: 0x00050A30
// Status: matching
void CCharacterSelect_child::DrawListDefault(unsigned phase) {
	if (cameraActive != 0 && phase == 0x13) {
		g_pMGameGLInterface->SetProjection(cameraFov, 1.0f, 5000.0f);
		LookAt(cameraPosition, cameraTarget, cameraRoll);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
	}
}

// Address: 0x00050AB0
// Status: matching
CMissionChild1::CMissionChild1(CActBase * lpParent, eACTID ActID, eFLAGLIST Flags, D3DVECTOR * pos, int * rotation)
	: CActBase(lpParent, ActID, (eACTFLAG)Flags) {
	state = 0;
	this->pos = pos;
	this->rotation = rotation;
	childActID = (eACTID)-1;
	standIn = new CPlayerHolder(g_lpActMan->GetGlobal((eGLOBAL)0xD), this->pos, this->rotation, 0);
}

// Address: 0x00050B70
// Status: matching
CMissionChild1::~CMissionChild1() {
	delete standIn;
}

// Address: 0x00055DD0
// Status: matching
// The first copy of pos into the local position is a struct copy into the
// float array (`*(D3DVECTOR *)position = *pos`: pointer in ecx, the last load
// reusing it); member-wise stores load through eax/ecx/edx, and a D3DVECTOR
// local moves the slot above the other two arrays. The constructor of
// CMissionChild1Child2 is inlined (it is defined in the class).
// Drives the mission child's three states: 0 starts the effect and creates the
// draw child, 1 waits for the owner and spawns CMissionChild1Child1 at the
// subject's position, 2 waits and deletes itself.
void CMissionChild1::Exec0Event() {
	switch (state) {
	case 0:
		standIn->PlayAnimation(0xBF);
		standIn->SetPartModels(1, 5, 0xC);
		new CMissionChild1Child2(this, eACTID_NOTINDEXED, eACTFLAG_CAMERA);
		break;
	case 1:
		if (standIn->IsAnimationDone()) {
			childActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONCHILD_MIN, eACTID_MISSIONCHILD_MAX);
			float position[3];
			*(D3DVECTOR *)position = *pos;
			float direction[3] = { 0.0f, 1.0f, 1.0f };
			float forward[3]   = { 0.0f, 1.3888888f, 0.0f };
			CActBase * owner = g_lpActMan->GetAction(standIn->stateID);
			if (owner != NULL) {
				CPlayer * subject = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)owner)->childActID);
				if (subject != NULL) {
					position[0] = subject->attachPointsWorld[3].x;
					position[1] = subject->attachPointsWorld[3].y;
					position[2] = subject->attachPointsWorld[3].z;
					PushIdentityMatrix();
					SetTranslateTransformedCoord(&subject->position.x);
					RotateX(subject->someAngleYZ);
					RotateZ(subject->someAngleXY);
					RotateY(subject->someAngleXZ + 0x8000);
					TransformNormal(direction, forward);
					PopMatrix();
					new CMissionChild1Child1(this, childActID, eACTFLAG_NONE, (D3DVECTOR *)position, direction, &subject->someAngleYZ);   // (the three angles, YZ XZ XY)
				}
			}
			standIn->PlayAnimation(0xC0);
			standIn->SetPartModels(1, 5, 9);
			break;
		}
		standIn->PlayAnimation(0xBF);
		return;
	case 2:
		if (standIn->IsAnimationDone()) {
			SetDelete(this);
			SetDeleteChild(m_lpChild);
		}
		standIn->PlayAnimation(0xC0);
		return;
	default:
		return;
	}
	state++;
}

// Address: 0x00050BD0
// Status: matching
CMissionChild1Child1::CMissionChild1Child1(CActBase * lpParent, eACTID ActID, eACTFLAG Flags,
                                           D3DVECTOR * startPos, float * startDir, int * startAngles)
	: CActBase(lpParent, ActID, Flags) {
	m_ActFlag = (eACTFLAG)(m_ActFlag | 4);
	position = *startPos;
	*(D3DVECTOR *)direction = *(D3DVECTOR *)startDir;
	spin[0] = 0;
	spin[1] = 0;
	spin[2] = 0;
	angles[0] = startAngles[0];
	angles[1] = startAngles[1];
	angles[2] = startAngles[2];
	effect = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0);
}

// Address: 0x00050C90
// Status: matching
CMissionChild1Child1::~CMissionChild1Child1() {
}

// Address: 0x00050CA0
// Status: matching
// Every tick, by the tick's share of a frame's move and spin (the spin's parts of a unit are carried over).
void CMissionChild1Child1::Exec0Event() {
	TICK_EVERY(this);
	position.x += direction[0] * g_step;
	position.y += direction[1] * g_step;
	position.z += direction[2] * g_step;
	spin[0] += TickWhole(TickRest(this, 0), 0xE38);
}

// Address: 0x00050CC0
// Status: matching
void CMissionChild1Child1::DrawListEvent(unsigned phase) {
	if (phase == 0) {
		PushMatrix();
		SetTranslateTransformedCoord((float *)&position);
		RotateX(angles[0]);
		RotateZ(angles[2]);
		RotateY(angles[1]);
		RotateCoord(spin, 0);
		TranslateY(-3.0f);
		effect->Draw(NULL, 0.0f);
		PopMatrix();
	}
}

inline CMissionChild1Child2::CMissionChild1Child2(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CDrawBase(lpParent, ActID, Flags) {
	cameraActive = 0;
}

// Address: 0x00050D20
// Status: matching
CMissionChild1Child2::~CMissionChild1Child2() {
}

// Address: 0x00050D30
// Status: matching
// The camera of the effect: placed 18.0 above and 40.0 in front of the
// linked object, looking at the projectile when one exists, else at the object.
void CMissionChild1Child2::DrawListEvent(unsigned phase) {
	cameraActive = 0;
	CMissionChild1 * parent = (CMissionChild1 *)getParentAction();
	CActBase * player = g_lpActMan->GetAction(parent->standIn->stateID);
	if (player != NULL) {
		CPlayer * subject = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
		if (subject != NULL) {
			PushIdentityMatrix();
			SetTranslateTransformedCoord(&subject->position.x);
			RotateX(subject->someAngleYZ);
			RotateZ(subject->someAngleXY);
			RotateY(subject->someAngleXZ + 0x8000);
			float offset[3] = { 0.0f, 18.0f, 40.0f };
			TransformVertex(cameraPosition, offset);
			cameraTarget[0] = subject->attachPointsWorld[3].x;
			cameraTarget[1] = subject->attachPointsWorld[3].y;
			cameraTarget[2] = subject->attachPointsWorld[3].z;
			cameraFov = 0x2000;
			cameraRoll = 0xAAA;
			PopMatrix();
			CMissionChild1Child1 * projectile = (CMissionChild1Child1 *)g_lpActMan->GetAction(parent->childActID);
			if (projectile != NULL) {
				cameraTarget[0] = projectile->position.x;
				cameraTarget[1] = projectile->position.y;
				cameraTarget[2] = projectile->position.z;
			}
			cameraActive = 1;
		}
	}
	if (cameraActive != 0 && phase == 0x13) {
		g_pMGameGLInterface->setViewport(NULL);
		g_pMGameGLInterface->SetProjection(cameraFov, 1.0f, 5000.0f);
		LookAt(cameraPosition, cameraTarget, cameraRoll);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
	}
}

// Address: 0x00056080
// Status: matching
// Places the effect 50.0 above the object at pos, rotated by angles, and
// starts its camera (CMissionChild2Child).
CMissionChild2::CMissionChild2(CActBase * lpParent, eACTID ActID, eFLAGLIST Flags, D3DVECTOR * pos, int * angles)
	: CActBase(lpParent, ActID, (eACTFLAG)Flags) {
	m_ActFlag = (eACTFLAG)(m_ActFlag | 4);
	PushIdentityMatrix();
	SetTranslateTransformedCoord((float *)pos);
	RotateX(angles[0]);
	RotateY(angles[1]);
	RotateZ(angles[2]);
	TranslateY(50.0f);
	TransformVertex((float *)&position, NULL);
	PopMatrix();
	height = 0.0f;
	speed = 0.23148148f;
	this->angles[0] = angles[0];
	this->angles[1] = angles[1];
	this->angles[2] = angles[2];
	spin[0] = 0;
	spin[1] = 0;
	spin[2] = 0;
	effect = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0);
	new CMissionChild2Child(this, eACTID_NOTINDEXED, eACTFLAG_CAMERA);
}

// Address: 0x00050EC0
// Status: matching
CMissionChild2::~CMissionChild2() {
}

// Address: 0x00050ED0
// Status: matching
// The effect rises by height, which grows by the vertical speed; the speed
// falls by a constant each frame and the effect spins.
// Every tick, by the tick's share of each.
void CMissionChild2::Exec0Event() {
	TICK_EVERY(this);
	spin[0] += TickWhole(TickRest(this, 0), 0xE38);
	height += speed * g_step;
	speed -= 0.0038580247f * g_step;
}

// Address: 0x00050F00
// Status: matching
void CMissionChild2::DrawListEvent(unsigned phase) {
	if (phase == 0) {
		PushMatrix();
		SetTranslateTransformedCoord((float *)&position);
		RotateCoord(angles, 0);
		TranslateY(height);
		RotateCoord(spin, 0);
		TranslateY(-3.0f);
		effect->Draw(NULL, 0.0f);
		PopMatrix();
	}
}

// Address: 0x00050F60
// Status: matching
CMissionChild2Child::CMissionChild2Child(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CDrawBase(lpParent, ActID, Flags) {
	miscFile = FileGet(eFILETYPE_MISC, 0, 5, 4);
	frame = 0;
}

// Address: 0x00050FE0
// Status: matching
CMissionChild2Child::~CMissionChild2Child() {
}

// Address: 0x00050FF0
// Status: matching
// The camera follows the effect of the parent: the camera path of the misc
// file at the current frame, looking at where the parent's transform puts the
// origin (the camera is left at the path's own direction when there is no file).
// Every tick, as the effect it looks at moves; its path runs a frame's keys in a 60 Hz frame.
void CMissionChild2Child::Exec1Event() {
	TICK_EVERY(this);
	CMissionChild2 * parent = (CMissionChild2 *)getParentAction();
	PushIdentityMatrix();
	SetTranslateTransformedCoord((float *)&parent->position);
	RotateCoord(parent->angles, 0);
	TranslateY(parent->height);
	RotateCoord(parent->spin, 0);
	float lookAt[3];
	TransformVertex(lookAt, NULL);
	IdentityRotate();
	CameraBlock in;
	CameraBlock out;
	in.position.x  = 0.0f;
	in.position.y  = 0.0f;
	in.position.z  = 0.0f;
	in.direction.x = 0.0f;
	in.direction.y = 0.0f;
	in.direction.z = 1.0f;
	in.roll    = 0x3555;
	in.fov    = 0;
	if (miscFile != NULL) {
		SampleCameraAnimSmooth(&in, (CameraAnim *)miscFile, frame, &out);
		AdvanceFrame((CameraAnim *)miscFile, &frame, 1.0f * g_step, 0);
		out.direction.x = lookAt[0];
		out.direction.y = lookAt[1];
		out.direction.z = lookAt[2];
	} else {
		out = in;
	}
	PopMatrix();
	cameraPosition[0] = out.position.x;
	cameraPosition[1] = out.position.y;
	cameraPosition[2] = out.position.z;
	cameraTarget[0] = out.direction.x;
	cameraTarget[1] = out.direction.y;
	cameraTarget[2] = out.direction.z;
	cameraFov    = out.fov;
	cameraRoll    = out.roll;
}

// Address: 0x00051130
// Status: matching
void CMissionChild2Child::DrawListEvent(unsigned phase) {
	if (phase == 0x13) {
		g_pMGameGLInterface->setViewport(NULL);
		g_pMGameGLInterface->SetProjection(cameraFov, 1.0f, 5000.0f);
		LookAt(cameraPosition, cameraTarget, cameraRoll);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
	}
}

// Address: 0x000561C0
// Status: matching
// Creates the stand-in player and the effect (CMissionChild3Child1) that
// flies from 52.7778 above pos, in the frame of pos and rotation, to the object.
CMissionChild3::CMissionChild3(CActBase * lpParent, eACTID ActID, eACTFLAG Flags, D3DVECTOR * pos, int * rotation)
	: CActBase(lpParent, ActID, Flags) {
	state = 0;
	this->pos = pos;
	this->rotation = rotation;
	childActID = (eACTID)-1;
	standIn = new CPlayerHolder(g_lpActMan->GetGlobal((eGLOBAL)0xD), this->pos, this->rotation, 0);
	childActID = (eACTID)g_lpActMan->GetFreeActionID(eACTID_MISSIONCHILD_MIN, eACTID_MISSIONCHILD_MAX);
	float flightStart[3] = { 0.0f, 52.77778f, 0.0f };
	D3DVECTOR world;
	PushIdentityMatrix();
	SetTranslateTransformedCoord((float *)this->pos);
	RotateX(rotation[0]);
	RotateY(rotation[1]);
	RotateZ(rotation[2]);
	TransformVertex((float *)&world, flightStart);
	PopMatrix();
	new CMissionChild3Child1(this, childActID, eACTFLAG_NONE, &world, this->pos, rotation);
}

// Address: 0x000511B0
// Status: matching
CMissionChild3::~CMissionChild3() {
	delete standIn;
}

// Address: 0x00056340
// Status: matching
// Drives the three states: 0 starts the effect and creates the draw child
// (CMissionChild3Child2, whose constructor is inlined), 1 waits for the
// effect (CMissionChild3Child1) to end, 2 waits for the stand-in and deletes itself.
void CMissionChild3::Exec0Event() {
	switch (state) {
	case 0:
		standIn->PlayAnimation(0xC1);
		standIn->SetPartModels(1, 5, 9);
		new CMissionChild3Child2(this, eACTID_NOTINDEXED, eACTFLAG_CAMERA);
		state++;
		break;
	case 1:
		if (g_lpActMan->GetAction(childActID) == NULL) {
			standIn->PlayAnimation(0xC2);
			standIn->SetPartModels(1, 5, 0xC);
			state++;
		} else {
			standIn->PlayAnimation(0xC1);
		}
		break;
	case 2:
		if (standIn->IsAnimationDone()) {
			SetDelete(this);
			SetDeleteChild(m_lpChild);
		}
		standIn->PlayAnimation(0xC2);
		break;
	}
}

// Address: 0x00051210
// Status: matching
CMissionChild3Child1::CMissionChild3Child1(CActBase * lpParent, eACTID ActID, eACTFLAG Flags,
                                           D3DVECTOR * startPos, D3DVECTOR * parentPos, int * rotation)
	: CActBase(lpParent, ActID, Flags) {
	m_ActFlag = (eACTFLAG)(m_ActFlag | 4);
	start = *startPos;
	target = *parentPos;
	t = 0.0f;
	duration = 76.0f;
	spin[0] = 0;
	spin[1] = 0;
	spin[2] = 0;
	angles[0] = rotation[0];
	angles[1] = rotation[1];
	angles[2] = rotation[2];
	effect = (Progress *)FileGet(eFILETYPE_MISC, 0, 1, 0);
}

// Address: 0x000512E0
// Status: matching
CMissionChild3Child1::~CMissionChild3Child1() {
}

// Address: 0x000512F0
// Status: matching
// Moves the effect from its start towards the goal, which is the place 0.5
// to the side of and 17.0 above the linked object (the stored goal until the
// object is found), reaching it after duration frames; deletes itself then.
// The position terms are spelled t * (...) because VC7 multiplies the memory
// operand first for (...) * inverse * t, the opposite of the original.
// Every tick the effect is placed and t goes on by the tick's share of a frame; it ends on the 60 Hz frame it ended
// on (the frame that takes t to the duration), so the mission's wait for it is as long at every rate.
void CMissionChild3Child1::Exec0Event() {
	TICK_EVERY(this);
	CMissionChild3 * parent = (CMissionChild3 *)getParentAction();
	D3DVECTOR goal = target;
	CActBase * player = g_lpActMan->GetAction(parent->standIn->stateID);
	if (player != NULL) {
		CPlayer * subject = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
		if (subject != NULL) {
			SetTranslateTransformedCoord(&subject->position.x);
			RotateX(subject->someAngleYZ);
			RotateZ(subject->someAngleXY);
			RotateY(subject->someAngleXZ + 0x8000);
			float offset[3] = { 0.5f, 17.0f, 0.0f };
			TransformVertex((float *)&goal, offset);
		}
	}
	float inverse = 1.0f / duration;
	spin[0] += TickWhole(TickRest(this, 0), 0xE38);
	position.x = t * ((goal.x - start.x) * inverse) + start.x;
	position.y = t * ((goal.y - start.y) * inverse) + start.y;
	position.z = t * ((goal.z - start.z) * inverse) + start.z;
	float frameEnd = t + 1.0f;
	t += g_step;
	if (g_frame && frameEnd >= duration) {
		SetDelete(this);
		SetDeleteChild(m_lpChild);
	}
}

// Address: 0x00051420
// Status: matching
void CMissionChild3Child1::DrawListEvent(unsigned phase) {
	if (phase == 0) {
		PushMatrix();
		SetTranslateTransformedCoord((float *)&position);
		RotateCoord(angles, 0);
		RotateCoord(spin, 0);
		TranslateY(-3.0f);
		effect->Draw(NULL, 0.0f);
		PopMatrix();
	}
}

inline CMissionChild3Child2::CMissionChild3Child2(CActBase * lpParent, eACTID ActID, eACTFLAG Flags)
	: CDrawBase(lpParent, ActID, Flags) {
	cameraActive = 0;
}

// Address: 0x00051480
// Status: matching
CMissionChild3Child2::~CMissionChild3Child2() {
}

// Address: 0x00051490
// Status: matching
// As CMissionChild1Child2::DrawListEvent, but the camera is placed in the
// execute pass and looks at the child 1 effect's current position.
// Every tick, as the effect it looks at moves.
void CMissionChild3Child2::Exec1Event() {
	TICK_EVERY(this);
	cameraActive = 0;
	CMissionChild3 * parent = (CMissionChild3 *)getParentAction();
	CActBase * player = g_lpActMan->GetAction(parent->standIn->stateID);
	if (player != NULL) {
		CPlayer * subject = (CPlayer *)g_lpActMan->GetAction(((CPlayerInput *)player)->childActID);
		if (subject != NULL) {
			cameraActive = 1;
			PushIdentityMatrix();
			SetTranslateTransformedCoord(&subject->position.x);
			RotateX(subject->someAngleYZ);
			RotateZ(subject->someAngleXY);
			RotateY(subject->someAngleXZ + 0x8000);
			float offset[3] = { 0.0f, 18.0f, 40.0f };
			TransformVertex(cameraPosition, offset);
			cameraTarget[0] = subject->attachPointsWorld[3].x;
			cameraTarget[1] = subject->attachPointsWorld[3].y;
			cameraTarget[2] = subject->attachPointsWorld[3].z;
			cameraFov = 0x2000;
			cameraRoll = 0xAAA;
			PopMatrix();
			CMissionChild3Child1 * projectile = (CMissionChild3Child1 *)g_lpActMan->GetAction(parent->childActID);
			if (projectile != NULL) {
				cameraTarget[0] = projectile->position.x;
				cameraTarget[1] = projectile->position.y;
				cameraTarget[2] = projectile->position.z;
			}
		}
	}
}

// Address: 0x000515B0
// Status: matching
void CMissionChild3Child2::DrawListEvent(unsigned phase) {
	if (cameraActive != 0 && phase == 0x13) {
		g_pMGameGLInterface->setViewport(NULL);
		g_pMGameGLInterface->SetProjection(cameraFov, 1.0f, 5000.0f);
		LookAt(cameraPosition, cameraTarget, cameraRoll);
		g_stageRegions.UpdateVisibleRegions((D3DVECTOR *)cameraPosition);
		g_lightStack.LoadLightSettings((D3DVECTOR *)cameraPosition);
		g_lightStack.ApplyPartLights(FALSE);
		g_lpActMan->DrawChildren();
	}
}

// Address: 0x00055570
// Status: matching
// CMissionManager::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00055800
// Status: matching
// CCharacterSelect::`scalar_deleting_destructor', generated with the vtable
// (the constructor is at 0x58240).

// Address: 0x00055D50
// Status: matching
// CharPreviewTexture::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00055D70
// Status: matching
// CharPreviewView::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00055D90
// Status: matching
// CCharacterSelect_child::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00055DB0
// Status: matching
// CMissionChild1::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00056040
// Status: matching
// CMissionChild1Child1::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00056060
// Status: matching
// CMissionChild1Child2::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00056180
// Status: matching
// CMissionChild2::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x000561A0
// Status: matching
// CMissionChild2Child::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00056320
// Status: matching
// CMissionChild3::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00056460
// Status: matching
// CMissionChild3Child1::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x00056480
// Status: matching
// CMissionChild3Child2::`scalar_deleting_destructor', generated with the
// vtable.

// Address: 0x000564A0
// Status: matching
// CMission::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x0018AE10
// Status: matching
// Symbol: _$E1
// Address: 0x0018CA10
// Status: matching
// Symbol: _$E2
CResourceManager g_ResourceManager;

// Address: 0x001F9808
ePLAYERCHARID charIds[32] = {
	(ePLAYERCHARID)6,
	(ePLAYERCHARID)2,
	(ePLAYERCHARID)1,
	(ePLAYERCHARID)0,
	(ePLAYERCHARID)3,
	(ePLAYERCHARID)8,
	(ePLAYERCHARID)5,
	(ePLAYERCHARID)9,
	(ePLAYERCHARID)4,
	(ePLAYERCHARID)0xa,
	(ePLAYERCHARID)0x14,
	(ePLAYERCHARID)0x15,
	(ePLAYERCHARID)0xc,
	(ePLAYERCHARID)0x10,
	(ePLAYERCHARID)0xe,
	(ePLAYERCHARID)0xd,
	(ePLAYERCHARID)0xf,
	(ePLAYERCHARID)0xb,
	(ePLAYERCHARID)0x11,
	(ePLAYERCHARID)0x13,
	(ePLAYERCHARID)7,
	(ePLAYERCHARID)0x17,
	(ePLAYERCHARID)0x12,
	(ePLAYERCHARID)0x16,
	(ePLAYERCHARID)0x18,
	(ePLAYERCHARID)0x18,
	(ePLAYERCHARID)0x18,
	(ePLAYERCHARID)0x18,
	(ePLAYERCHARID)0x18,
	(ePLAYERCHARID)0x18,
	(ePLAYERCHARID)0x18,
	(ePLAYERCHARID)0x18
};

// Address: 0x001F9888
CMission::SwitcherMethod CMission::fMissionDefaultMethods[119] = {
	&CMission::InitMssnBin, &CMission::WaitMssnBin, &CMission::Nop0Arg,
	&CMission::InitMssnDat, &CMission::WaitMssnDat, &CMission::InitMark,
	&CMission::WaitMark, &CMission::ReadResourceList, &CMission::LoadResources,
	&CMission::InitStage1, &CMission::WaitStage1, &CMission::InitStage2,
	&CMission::WaitStage2, &CMission::Nop0Arg, &CMission::RunImmediateCmds,
	&CMission::RunCmds, &CMission::blockingCmd0xE2_1, &CMission::blockingCmd0xE2_2,
	&CMission::playEvent_1, &CMission::playEvent_2, &CMission::gameOverIfDeadOrLost_1,
	&CMission::gameOverIfDeadOrLost_2, &CMission::gameOverIfDeadOrLost_3, &CMission::gameOverIfDeadOrLost_4,
	&CMission::victoryDance_1, &CMission::victoryDance_2, &CMission::victoryDance_3,
	&CMission::victoryDance_4, &CMission::victoryDance_5, &CMission::victoryDance_6,
	&CMission::playTalkEvent_1, &CMission::playTalkEvent_2, &CMission::PauseForReconnect,
	&CMission::EndReconnectPause, &CMission::ShowCommandText, &CMission::UpdateCommandText,
	&CMission::StartYesNoChoice1, &CMission::FinishYesNoChoice1, &CMission::ShowTextWindow0,
	&CMission::WaitTextWindow0, &CMission::StartYesNoChoice0, &CMission::FinishYesNoChoice0,
	&CMission::ShowTextWindow2, &CMission::WaitTextWindow2, &CMission::StartYesNoChoice2,
	&CMission::FinishYesNoChoice2, &CMission::GoToState2F, &CMission::GoToState30,
	&CMission::EndEffects, &CMission::Nop0Arg, &CMission::StartCountdown,
	&CMission::WaitCountdown, &CMission::StartMusic, &CMission::WaitForMusic,
	&CMission::ResultsStep1, &CMission::WaitForOverlayAnswer, &CMission::MakeCopSpawnView,
	&CMission::WaitForAction, &CMission::FadeToBlack, &CMission::LeaveAfterFade,
	&CMission::setPauseOpts_1, &CMission::setPauseOpts_2, &CMission::EndCharacterSelect,
	&CMission::WaitCharacterSelect, &CMission::ShowRoboyMenu, &CMission::LeaveByRoboyExit,
	&CMission::RankByFlags, &CMission::WaitCountdown2, &CMission::StartMusic2,
	&CMission::WaitForMusic2, &CMission::ResultsStep2, &CMission::WaitForOverlayAnswer,
	&CMission::SendPlayersAlongPath, &CMission::WaitCountdown3, &CMission::StartMusic3,
	&CMission::WaitForMusic3, &CMission::PlaceResultPlayers, &CMission::WaitForOverlayAnswer,
	&CMission::StartMusic4, &CMission::WaitForMusic4, &CMission::ResultsStep3,
	&CMission::WaitForOverlayAnswer, &CMission::RankByTags, &CMission::WaitCountdown4,
	&CMission::StartMusic5, &CMission::WaitForMusic5, &CMission::ResultsStep4,
	&CMission::WaitForOverlayAnswer, &CMission::endTestRun_1, &CMission::endTestRun_2,
	&CMission::endTestRun_3, &CMission::endTestRun_4, &CMission::waitForSomePlayerState,
	&CMission::exitInstant_1, &CMission::exitInstant_2, &CMission::exitFadeToLoad_1,
	&CMission::exitFadeToLoad_2, &CMission::exitCutToLoad_1, &CMission::exitCutToLoad_2,
	&CMission::exitNoNewMission_1, &CMission::exitNoNewMission_2, &CMission::exitNextChapter,
	&CMission::exitNextChapter_chap9, &CMission::exitToMenuSelectedMission_1, &CMission::exitFadeToLoad_2,
	&CMission::OpenUncoveredPause, &CMission::WaitUncoveredPauseClosed, &CMission::CreateNextMission,
	&CMission::WaitNextMission, &CMission::RunCmdsNoBlocking, &CMission::RunTransition,
	&CMission::MakeSpawnChild, &CMission::WaitDestructChild1, &CMission::SpawnWhenLoaded,
	&CMission::RegisterPlayerFile, &CMission::SpawnPlayer, &CMission::WaitDestructChild3,
	&CMission::CreateEventCoveredPause, &CMission::DeleteWhenNextMssnReady,
};

// Address: 0x001F9A68
CMission::SwitcherMethod CMission::fMissionUncoveredPauseMethods[119] = {
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, &CMission::blockingCmd0xE2_1, &CMission::blockingCmd0xE2_2,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, &CMission::PauseForReconnect,
	&CMission::EndReconnectPause, &CMission::ShowCommandText, &CMission::UpdateCommandText,
	&CMission::StartYesNoChoice1, &CMission::FinishYesNoChoice1, &CMission::ShowTextWindow0,
	&CMission::WaitTextWindow0, &CMission::StartYesNoChoice0, &CMission::FinishYesNoChoice0,
	&CMission::ShowTextWindow2, &CMission::WaitTextWindow2, &CMission::StartYesNoChoice2,
	&CMission::FinishYesNoChoice2, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, &CMission::MakeCopSpawnView,
	&CMission::WaitForAction, &CMission::FadeToBlack, &CMission::LeaveAfterFade,
	&CMission::setPauseOpts_1, &CMission::setPauseOpts_2, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL,
};

// Address: 0x001F9C48
CMission::SwitcherMethod CMission::fMissionCoveredPauseMethods[119] = {
	&CMission::InitMssnBin, &CMission::WaitMssnBin, &CMission::Nop0Arg,
	&CMission::InitMssnDat, &CMission::WaitMssnDat, &CMission::InitMark,
	&CMission::WaitMark, &CMission::ReadResourceList, &CMission::LoadResources,
	&CMission::InitStage1, &CMission::WaitStage1, &CMission::InitStage2,
	&CMission::WaitStage2, &CMission::Nop0Arg, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, &CMission::ShowRoboyMenu, &CMission::LeaveByRoboyExit,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, &CMission::exitCutToLoad_1, &CMission::exitCutToLoad_2,
	&CMission::exitNoNewMission_1, &CMission::exitNoNewMission_2, &CMission::exitNextChapter,
	&CMission::exitNextChapter_chap9, NULL, NULL,
	&CMission::OpenUncoveredPause, &CMission::WaitUncoveredPauseClosed, &CMission::CreateNextMission,
	&CMission::WaitNextMission, NULL, NULL,
	&CMission::MakeSpawnChild, &CMission::WaitDestructChild1, &CMission::SpawnWhenLoaded,
	&CMission::RegisterPlayerFile, &CMission::SpawnPlayer, &CMission::WaitDestructChild3,
	&CMission::CreateEventCoveredPause, &CMission::DeleteWhenNextMssnReady,
};

// Address: 0x001F9E28
CMission::SwitcherMethod CMission::fMissionEventMethods[119] = {
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	NULL, NULL, NULL,
	&CMission::MakeSpawnChild, &CMission::WaitDestructChild1, &CMission::SpawnWhenLoaded,
	&CMission::RegisterPlayerFile, &CMission::SpawnPlayer, &CMission::WaitDestructChild3,
	&CMission::CreateEventCoveredPause, &CMission::DeleteWhenNextMssnReady,
};

// Address: 0x001FA008
// The 21 steps of the mission manager's state machine (execSwitchValue); step 3 is
// step 1 (the linker folded the identical bodies).
void (__fastcall * stepTable[21])(CMissionManager *) = {
	missionSteps::loadFirstMission, missionSteps::finishMissionLoad, missionSteps::loadNextMission, missionSteps::finishMissionLoad,
	missionSteps::waitOldMissionGone, missionSteps::waitNextMissionLoad, missionSteps::swapInNextMission, missionSteps::runMission,
	missionSteps::queuePressorTexture, missionSteps::waitPressorTexture, missionSteps::startDebugKeyEditor_MAYBE, missionSteps::runDebugKeyEditor_MAYBE,
	missionSteps::createKeyEditorMission_MAYBE, missionSteps::finishKeyEditorMission_MAYBE, missionSteps::startKeyEditorMission_MAYBE, missionSteps::waitKeyEditorMissionEnd_MAYBE,
	missionSteps::prepareKeySave_MAYBE, missionSteps::runKeySave_MAYBE, missionSteps::queueTitleFile, missionSteps::startTitleDemo,
	missionSteps::endTitleDemo
};

// Functions of neighbouring objects that runNonblockingCmd calls.
eACTID spawnPickupList(CActBase * parent, OffCnt * pickupList);
int  newTalkCharLive(CMission * mssn, TalkCharacter * talkChar, UINT talkCharIndex, UINT talkEvent);
int  SpawnMysteryTape(CActBase * parent, MysteryTapePlacement * param);
int  SpawnSoul(CActBase * mssn, GraffitiSoul * soul);
void SpawnGraffitiSoulView(CActBase * mssn, GraffitiSoul * soul);
void SpawnFlags(CActBase * mssn, struct OffCnt * lpFlagList);
void DeleteFlagList();
void showOverlay1(CmdArg * args);
void showOverlay2(CmdArg * args);

// Address: 0x000585E0
// Status: matching
// Runs one nonblocking command (the immediate commands that do not block use it
// too) when its flag conditions hold. First the loader commands (opcodes 0x2C to
// 0x39) queue their file when nothing is being read and remember themselves as the
// pending loader command; runNonblockingCmds creates the resource once the file
// is in. Then the command itself, by opcode: the Free commands (0x3A to 0x47),
// the player spawns and moves, the timers and waits, the regions, warps, teleporters
// and object lists the mission makes and frees (each keeps what it made in a
// list indexed by the first argument, and frees a previous one first), the tags,
// the souls, the enemy groups, the show text and overlay commands, the music and
// the character locks. Almost every command then writes its state flags; those
// that return early (a character slot in use, a soul already spawned, an unusable
// opcode) write none, and opcode 0x4D writes them twice.
// A spawn sets the globals of the player slot (0x2D character, 0x4D start
// coordinates, 0x6D block, 0x8D end position, 0xAD controller, 0xCD, 0xED, 0x10D and
// 0x12D the command's extras), copying the child 0xB's block into the mission's own
// and back. Args 5 of the player spawns holds two 16-bit values.
// The case order is the original's block order, not the opcode order (0x4F lies
// before 0x49 and 0x5A before 0x4A, 0xAA before 0xA4), and the two-way switches
// and ifs keep the original's order as well (SPAWNPLAYER tests mode 1 first, a
// list is deleted before the else-branch allocates it).
// SPAWNPLAYER and SPAWNPOVPLAYER share one function-scope slot and child; every other
// case has its own. Sharing is what makes the bytes come out: slot then counts the
// references of both cases, outranks member and takes the dead home of calls, leaving
// the home of index to member (docs/compiler.md). The other five
// copies keep `[child + slot * 0x34]` only with a slot of their own, and the object
// lists' base/index order needs child shared by these two cases (why is not understood;
// sharing it with any other case breaks that case's copy). slot must be int: UINT here
// gives about 700 differences across the function, with different shared tails.
// The show text cases store their duration pairs as one chained assignment (`a2 = a1 = x`, one load); with that the
// register rotation of later cases lines up and the write copies are shared as in
// the original (the Free cases match too). SPAWNPLAYER points member at the preset
// when there is one, so the block copied back into child 0xB is the preset's. The
// object, stationary car and enemy group lists are indexed at each use (`list[i].f`,
// no pointer local), which gives the original's `shl 3` element offsets; the enemy
// group spawn passes 1 or 0 in two calls (VC7 shares them, `push 1 / push 0`), and
// SETPLAYERSTATE has separate cases 1 and 2 (the sub/dec chain and the 0xC constant
// register).
// Like the flag test at the top (`cmd->...offset.p` but `calls[index]...count`), the
// original reads the arguments of some cases through `calls[index]` instead of cmd:
// SETPLAYERPATH, SETPLAYERRECORDING, SPAWNFLAGS, 122 and 160 here. The code is the
// same (both are ebx), but the expression trees number the compiler temporaries
// differently, which decides the index/layout registers and load order of those
// cases, the write copies 160/161 keep, and the [base+idx] operand order of the
// object and stationary car lists (; with `cmd` there, or with
// `calls[index]` everywhere, one of these groups is always wrong).
// The six copies of the coordinate block (start position and angles copied as six
// dwords, end position as a vector) are the original's inline code, as in
// CCharacterSelect::AssignFreeSlot.
void CMission::runNonblockingCmd(Cmd * calls, UINT index) {
	Cmd * cmd = calls + index;
	int slot;
	CPlayerSlots * child;
	if (!g_SaveData.CheckFlagConditions((DWORD *)cmd->header.conditions.offset.p, calls[index].header.conditions.count)) {
		return;
	}
	if (hasPendingLoaderCmd == 0) {
		switch (cmd->header.opcode) {
		case CMD_LOADCURRENTPLAYER:
			if (!IsReadPending() && FileQueue(eFILETYPE_CURRENT_PLAYER, 0)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADCHARACTER:
			if (!IsReadPending() && FileQueue(eFILETYPE_PLAYER, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADENEMY:
			if (!IsReadPending() && FileQueue(eFILETYPE_ENEMY, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADSTAGEOBJ:
			if (!IsReadPending() && FileQueue(eFILETYPE_STAGEOBJ, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADCAROBJ:
			if (!IsReadPending() && FileQueue(eFILETYPE_CAROBJ, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADTALKEVENT:
			if (!IsReadPending() && FileQueue(eFILETYPE_TALKEVENT, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADEVENT:
			if (!IsReadPending() && FileQueue(eFILETYPE_EVENT, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADSPRNORM:
			if (!IsReadPending() && FileQueue(eFILETYPE_SPRNORM, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADMISC:
			if (!IsReadPending() && FileQueue(eFILETYPE_MISC, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADPEOPLE:
			if (!IsReadPending() && FileQueue(eFILETYPE_PEOPLE, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADCHARICON:
			if (!IsReadPending() && FileQueue(eFILETYPE_CHARICON, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADEFFECT:
			if (!IsReadPending() && FileQueue(eFILETYPE_EFFECT, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADMAP:
			if (!IsReadPending() && FileQueue(eFILETYPE_MAP, cmd->args[0].i)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		case CMD_LOADCURRENTCHARICON_MAYBE:
			if (!IsReadPending() && FileQueue(eFILETYPE_CURRENT_CHARICON_MAYBE, 0)) {
				hasPendingLoaderCmd = 1;
				pendingNonblockingCmdIndex = index;
			}
			break;
		}
	}
	switch (cmd->header.opcode) {
	case CMD_FREECURRENTPLAYER:
		g_ResourceManager.FreeResource(eRESTYPE_CURRENTPLAYER, 0);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREECHARACTER:
		g_ResourceManager.FreeResource(eRESTYPE_CHARACTER, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREEENEMY:
		g_ResourceManager.FreeResource(eRESTYPE_ENEMY_MAYBE, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREESTAGEOBJ:
		g_ResourceManager.FreeResource(eRESTYPE_STAGEOBJECT, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREECAROBJ:
		g_ResourceManager.FreeResource((eRESTYPE)7, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREETALKEVENT:
		g_ResourceManager.FreeResource(eRESTYPE_TALKEVENT, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREEEVENT:
		g_ResourceManager.FreeResource(eRESTYPE_EVENT, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREESPRNORM:
		g_ResourceManager.FreeResource(eRESTYPE_DISPSPRNORM1, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREEMISC:
		g_ResourceManager.FreeResource(eRESTYPE_MISC, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREEPEOPLE:
		g_ResourceManager.FreeResource(eRESTYPE_PEOPLE, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREECHARICON:
		g_ResourceManager.FreeResource(eRESTYPE_CHARICON, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREEEFFECT:
		g_ResourceManager.FreeResource(eRESTYPE_PARTICLEANDSOUNDFX, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREEMAP:
		g_ResourceManager.FreeResource(eRESTYPE_MAP, cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_FREECURRENTCHARICON_MAYBE:
		g_ResourceManager.FreeResource((eRESTYPE)0x10, 0);
		WriteListenerFlags(cmd);
		break;
	case CMD_SPAWNPLAYER: {
		UINT mode = g_lpActMan->GetGlobal((eGLOBAL)0xB);
		slot = cmd->args[0].i;
		int charId;
		SomePerPlayerObjMember * preset = (SomePerPlayerObjMember *)g_lpActMan->GetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SETBYMSSNMGR_BASE));
		child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &perPlayer[slot];
		*member = child->perPlayer[slot];
		charId = g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_P1));
		if (charId == -1) {
			return;
		}
		switch (mode) {
		case 1:
			g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_SPAWNPOSINDEX_BASE));
			member->startFlags_MAYBE = 0;
			if (preset != NULL) {
				member = preset;
				g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), charId);
				g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), preset);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_ENDPOS), 0);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), 0xFFFFFFFF);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xCD), (UINT)cmd->args[5].i >> 16);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), cmd->args[3].i);
			}
			break;
		case 0:
		case 2:
		case 3: {
			int spawnIndex = g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_SPAWNPOSINDEX_BASE));
			D3DVECTOR * endPosition = NULL;
			member->startFlags_MAYBE = 0;
			if (preset != NULL) {
				member = preset;
				preset->path = NULL;
				g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), preset);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_ENDPOS), 0);
				if (preset->state == 2) {
					if (layout->multipleControllers != 0) {
						g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[1].i);
					} else if (cmd->args[1].i < 0) {
						g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[1].i);
					} else {
						g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[1].i + 4);
					}
				} else {
					g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), 0xFFFFFFFF);
				}
				g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), charId);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), cmd->args[3].i);
			} else {
				member->state = 0;
				member->startSpeed = 0;
				if (spawnIndex >= 0) {
					Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[spawnIndex];
					switch (coord->type) {
					case COORDTYPE_START:
					case COORDTYPE_STARTDEST: {
						vCopy(&member->startPosMaybe, &coord->startPos);
						vCopy(&member->startAngleX, coord->startAngles);
						break;
					}
					}
					UINT type = coord->type;
					if (type > COORDTYPE_START && type <= COORDTYPE_STARTDEST) {
						endPosition = &endPositions[slot];
						*endPosition = coord->endPos;
					}
				}
				member->movementState = 0;
				member->inputRecord = NULL;
				member->path = NULL;
				g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), member);
				g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_ENDPOS), endPosition);
				if (layout->multipleControllers != 0) {
					g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[1].i);
				} else if (cmd->args[1].i < 0) {
					g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[1].i);
				} else {
					g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[1].i + 4);
				}
				g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), charId);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xED), cmd->args[2].i - 1);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), cmd->args[3].i);
				g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x12D), (UINT)cmd->args[5].i & 0xFFFF);
			}
			g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xCD), (UINT)cmd->args[5].i >> 16);
			break;
		}
		}
		child->perPlayer[slot] = *member;
		if ((UINT)cmd->args[4].i > 0) {
			OffCnt * list = &((OffCnt *)layout->characterPreviewLists.offset.p)[cmd->args[4].i - 1];
			for (UINT i = 0; i < list->count; i++) {
				CharPreview * preview = &((CharPreview *)list->offset.p)[i];
				if (!g_SaveData.IsCharacterUnlocked((ePLAYERCHARID)preview->charId)) {
					continue;
				}
				if (g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1) == preview->charId) {
					continue;
				}
				switch (preview->kind) {
				case 1:
					for (UINT freeSlot = 4; freeSlot < 0x20; freeSlot++) {
						if (!g_lpActMan->ActionIDAvail((eACTID)(freeSlot + eACTID_SOMEPLAYERSTATE_MIN))) {
							continue;
						}
						if (g_lpActMan->GetGlobal((eGLOBAL)(freeSlot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER)) != 0) {
							continue;
						}
						g_lpActMan->SetGlobal((eGLOBAL)(freeSlot + eGLOBAL_CHARID_ALSO_MAYBE), preview->charId);
						CPlayerSlots * freeChild = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
						SomePerPlayerObjMember * freeMember = &perPlayer[freeSlot];
						*freeMember = freeChild->perPlayer[freeSlot];
						int coordIndex = preview->coordIndex;
						D3DVECTOR * freeEndPosition = NULL;
						freeMember->state = 4;
						freeMember->startFlags_MAYBE = 0;
						freeMember->startSpeed = 0;
						if (coordIndex >= 0) {
							Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
							switch (coord->type) {
							case COORDTYPE_START:
							case COORDTYPE_STARTDEST: {
								vCopy(&freeMember->startPosMaybe, &coord->startPos);
								vCopy(&freeMember->startAngleX, coord->startAngles);
								break;
							}
							}
							UINT type = coord->type;
							if (type > COORDTYPE_START && type <= COORDTYPE_STARTDEST) {
								freeEndPosition = &endPositions[freeSlot];
								*freeEndPosition = coord->endPos;
							}
						}
						freeMember->movementState = 0;
						freeMember->inputRecord = NULL;
						freeMember->path = &((BinPlayerPath *)layout->playerPaths.offset.p)[preview->pathIndex];
						freeChild->perPlayer[freeSlot] = *freeMember;
						g_lpActMan->SetGlobalPointer((eGLOBAL)(freeSlot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), freeMember);
						g_lpActMan->SetGlobalPointer((eGLOBAL)(freeSlot + eGLOBAL_ENDPOS), freeEndPosition);
						g_lpActMan->SetGlobal((eGLOBAL)(freeSlot + eGLOBAL_CONTROLLER_BASE), 0xFFFFFFFF);
						g_lpActMan->SetGlobal((eGLOBAL)(freeSlot + 0xCD), 1);
						g_lpActMan->SetGlobal((eGLOBAL)(freeSlot + 0x10D), 0);
						break;
					}
					break;
				case 0: {
					if (talkCharactersAllocated[preview->talkCharIndex] > 0) {
						CActBase * talk = g_lpActMan->GetAction(talkCharactersAllocated[preview->talkCharIndex]);
						if (talk != NULL) {
							talk->SetDelete(talk);
							talk->SetDeleteChild(talk->m_lpChild);
						}
						talkCharactersAllocated[preview->talkCharIndex] = (eACTID)0;
					}
					talkCharactersAllocated[preview->talkCharIndex] = (eACTID)newTalkCharLive(this,
						&((TalkCharacter *)layout->talkCharacters.offset.p)[preview->talkCharIndex], preview->talkCharIndex, preview->talkEvent);
					break;
				}
				}
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SPAWNPOVPLAYER: {
		slot = cmd->args[0].i;
		g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), cmd->args[1].i);
		child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &perPlayer[slot];
		*member = child->perPlayer[slot];
		int coordIndex = cmd->args[2].i;
		D3DVECTOR * endPosition = NULL;
		member->state = 0;
		member->startFlags_MAYBE = 0;
		member->startSpeed = 0;
		if (coordIndex >= 0) {
			Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
			switch (coord->type) {
			case COORDTYPE_START:
			case COORDTYPE_STARTDEST: {
				vCopy(&member->startPosMaybe, &coord->startPos);
				vCopy(&member->startAngleX, coord->startAngles);
				break;
			}
			}
			UINT type = coord->type;
			if (type > COORDTYPE_START && type <= COORDTYPE_STARTDEST) {
				endPosition = &endPositions[slot];
				*endPosition = coord->endPos;
			}
		}
		member->movementState = 0;
		member->inputRecord = NULL;
		member->path = NULL;
		child->perPlayer[slot] = *member;
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), member);
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_ENDPOS), endPosition);
		if (layout->multipleControllers != 0) {
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[3].i);
		} else if (cmd->args[3].i < 0) {
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[3].i);
		} else {
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), cmd->args[3].i + 4);
		}
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xED), cmd->args[4].i - 1);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), (UINT)cmd->args[5].i & 0xFFFF);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x12D), 0);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xCD), (UINT)cmd->args[5].i >> 16);
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SPAWNCHARACTER: {
		UINT slot = cmd->args[0].i;
		g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), cmd->args[1].i);
		CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &perPlayer[slot];
		*member = child->perPlayer[slot];
		int coordIndex = cmd->args[2].i;
		D3DVECTOR * endPosition = NULL;
		member->state = 0;
		member->startFlags_MAYBE = 0;
		member->startSpeed = 0;
		if (coordIndex >= 0) {
			Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
			switch (coord->type) {
			case COORDTYPE_START:
			case COORDTYPE_STARTDEST: {
				vCopy(&member->startPosMaybe, &coord->startPos);
				vCopy(&member->startAngleX, coord->startAngles);
				break;
			}
			}
			UINT type = coord->type;
			if (type > COORDTYPE_START && type <= COORDTYPE_STARTDEST) {
				endPosition = &endPositions[slot];
				*endPosition = coord->endPos;
			}
		}
		member->movementState = 0;
		member->inputRecord = NULL;
		member->path = NULL;
		child->perPlayer[slot] = *member;
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), member);
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_ENDPOS), endPosition);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), 0xFFFFFFFF);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), cmd->args[3].i);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x12D), cmd->args[4].i);
		g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xCD), cmd->args[5].i);
		WriteListenerFlags(cmd);
		break;
	}
	case 90: {
		UINT slot = cmd->args[0].i;
		DWORD charId = g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_P1));
		if (charId != 0xFFFFFFFF) {
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), charId);
			CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
			SomePerPlayerObjMember * member = &perPlayer[slot];
			*member = child->perPlayer[slot];
			int coordIndex = cmd->args[1].i;
			D3DVECTOR * endPosition = NULL;
			member->state = 0;
			member->startFlags_MAYBE = 0;
			member->startSpeed = 0;
			if (coordIndex >= 0) {
				Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
				switch (coord->type) {
				case COORDTYPE_START:
				case COORDTYPE_STARTDEST: {
					vCopy(&member->startPosMaybe, &coord->startPos);
					vCopy(&member->startAngleX, coord->startAngles);
					break;
				}
				}
				UINT type = coord->type;
				if (type > COORDTYPE_START && type <= COORDTYPE_STARTDEST) {
					endPosition = &endPositions[slot];
					*endPosition = coord->endPos;
				}
			}
			member->movementState = 0;
			member->inputRecord = NULL;
			member->path = NULL;
			child->perPlayer[slot] = *member;
			g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), member);
			g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_ENDPOS), endPosition);
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), 0xFFFFFFFF);
			g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xED), 0xFFFFFFFF);
			g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), cmd->args[2].i);
			g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x12D), cmd->args[3].i);
			g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xCD), cmd->args[4].i);
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_MOVEPLAYER: {
		UINT slot = cmd->args[0].i;
		CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &perPlayer[slot];
		*member = child->perPlayer[slot];
		g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_SPAWNPOSINDEX_BASE), cmd->args[1].i);
		int coordIndex = g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_SPAWNPOSINDEX_BASE));
		D3DVECTOR * endPosition = NULL;
		member->state = 0;
		member->startFlags_MAYBE = 0;
		member->startSpeed = 0;
		if (coordIndex >= 0) {
			Coordinates * coord = &((Coordinates *)layout->coordinates.offset.p)[coordIndex];
			switch (coord->type) {
			case COORDTYPE_START:
			case COORDTYPE_STARTDEST: {
				vCopy(&member->startPosMaybe, &coord->startPos);
				vCopy(&member->startAngleX, coord->startAngles);
				break;
			}
			}
			UINT type = coord->type;
			if (type > COORDTYPE_START && type <= COORDTYPE_STARTDEST) {
				endPosition = &endPositions[slot];
				*endPosition = coord->endPos;
			}
		}
		member->movementState = 0;
		member->inputRecord = NULL;
		member->path = NULL;
		child->perPlayer[slot] = *member;
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), member);
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_ENDPOS), endPosition);
		if (cmd->args[2].i != 0 && IsPlayerSettingOn(1, 0x200) != 0) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL) {
					if ((Random() & 0x10) != 0) {
						playProfKClip(0x31, player->charID, 0);
					} else {
						playProfKClip(0x32, player->charID, 0);
					}
				}
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SETPLAYERPATH: {
		UINT slot = calls[index].args[0].i;
		CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &perPlayer[slot];
		*member = child->perPlayer[slot];
		void * path = &((BinPlayerPath *)layout->playerPaths.offset.p)[calls[index].args[1].i];
		member->state = 4;
		member->inputRecord = NULL;
		member->path = path;
		child->perPlayer[slot] = *member;
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), member);
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SETPLAYERRECORDING: {
		UINT slot = calls[index].args[0].i;
		CPlayerSlots * child = (CPlayerSlots *)g_lpActMan->GetAction(eACTID_MISSIONMANAGERCHILD_0xB);
		SomePerPlayerObjMember * member = &perPlayer[slot];
		*member = child->perPlayer[slot];
		SomePerPlayerObjMember * recording = ((SomePerPlayerObjMember * *)layout->recordings.offset.p)[calls[index].args[1].i];
		*member = *recording;
		child->perPlayer[slot] = *recording;
		g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), member);
		WriteListenerFlags(cmd);
		break;
	}
	case 77: {
		// Removes the state action of a player; the original writes the flags twice
		CActBase * stateAct = g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
		if (stateAct != NULL) {
			stateAct->SetDelete(stateAct);
			stateAct->SetDeleteChild(stateAct->m_lpChild);
		}
		WriteListenerFlags(cmd);
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_GAMEOVER: {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			switch (cmd->args[1].i) {
			case 1:
				state->state = 0xC;
				break;
			case 2:
				state->state = 0xC;
				break;
			case 0:
				state->state = 0xB;
				break;
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_RESETACTIONCOUNTERS: {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				player->resetActionCounters();
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SETPLAYERQUANTITIES: {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(cmd->args[0].i + eACTID_SOMEPLAYERSTATE_MIN));
		if (state != NULL) {
			CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
			if (player != NULL) {
				player->setQuantities(cmd->args[1].i, cmd->args[2].i, cmd->args[3].i);
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SHOWCHARSELECT_MAYBE: {
		new CCharacterSelect(this, eACTID_CHARACTERSELECT, (eACTFLAG)0,
			&((OffCnt *)layout->characterPreviewLists.offset.p)[cmd->args[0].i],
			(Coordinates *)layout->coordinates.offset.p,
			&((BinPlayerPath *)layout->playerPaths.offset.p)[cmd->args[1].i], &((BinPlayerPath *)layout->playerPaths.offset.p)[cmd->args[2].i], &((BinPlayerPath *)layout->playerPaths.offset.p)[cmd->args[3].i]);
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SETONSCREENTIMER:
		m_dwOnscreenTimerFrames = cmd->args[0].i * 60;
		WriteListenerFlags(cmd);
		break;
	case CMD_DECREASEONSCREENTIMER:
		if (m_dwOnscreenTimerFrames > 0) {
			m_dwOnscreenTimerFrames--;
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_INCREASEOFFSCREENTIMER:
		g_SaveData.IncreaseTimer((eTIMER)cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_INCREASEONSCREENTIMER:
		m_dwOnscreenTimerFrames++;
		WriteListenerFlags(cmd);
		break;
	case CMD_WAIT:
		// Starts the wait; its flags are written when pendingWaitFrames has run out
		if (pendingWaitCmd == NULL) {
			pendingWaitCmd = cmd;
			pendingWaitFrames = cmd->args[0].i * 60;
		}
		return;
	case CMD_SETOFFSCREENTIMER:
		g_SaveData.SetTimer((eTIMER)cmd->args[0].i, cmd->args[1].i * 60);
		WriteListenerFlags(cmd);
		break;
	case CMD_CREATEPLANEREGION:
		if (planeRegionsAllocated[cmd->args[0].i] != 0) {
			g_PlaneRegionManager.freePlaneRegion(planeRegionsAllocated[cmd->args[0].i]);
		}
		planeRegionsAllocated[cmd->args[0].i] = g_PlaneRegionManager.AddPlaneRegion(
			&((PlaneRegionSource *)layout->planeRegions.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 93:
		if (planeRegionsAllocated[cmd->args[0].i] != 0) {
			g_PlaneRegionManager.freePlaneRegion(planeRegionsAllocated[cmd->args[0].i]);
			planeRegionsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_SPAWNPICKUPS: {
		if ((int)pickupListsAllocated[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction((eACTID)pickupListsAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
		}
		pickupListsAllocated[cmd->args[0].i] = spawnPickupList(this, &((OffCnt *)layout->pickupLists.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	}
	case 95: {
		if ((int)pickupListsAllocated[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction((eACTID)pickupListsAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			pickupListsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 96: {
		CStageObjectManager * manager = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
		if (manager != NULL) {
			if (stationaryCarsListsAllocated[cmd->args[0].i].items != NULL) {
				for (UINT i = 0; i < stationaryCarsListsAllocated[cmd->args[0].i].count; i++) {
					CActBase * act = g_lpActMan->GetAction(stationaryCarsListsAllocated[cmd->args[0].i].items[i]);
					if (act != NULL) {
						act->SetDelete(act);
						act->SetDeleteChild(act->m_lpChild);
					}
				}
			} else {
				stationaryCarsListsAllocated[cmd->args[0].i].count = ((ActIdList *)layout->stationaryCarsLists.offset.p)[cmd->args[0].i].count;
				stationaryCarsListsAllocated[cmd->args[0].i].items = (eACTID *)operator new(stationaryCarsListsAllocated[cmd->args[0].i].count * sizeof(eACTID));
			}
			StageObjectSpawn * records = (StageObjectSpawn *)((OffCnt *)layout->stationaryCarsLists.offset.p)[cmd->args[0].i].offset.p;
			for (UINT i = 0; i < stationaryCarsListsAllocated[cmd->args[0].i].count; i++, records++) {
				stationaryCarsListsAllocated[cmd->args[0].i].items[i] = manager->SpawnFromRecord(records, 0, 0xFFFFFFFF, -1);
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 97: {
		CStageObjectManager * manager = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
		if (manager != NULL) {
			if (stationaryCarsListsAllocated[cmd->args[0].i].items != NULL) {
				for (UINT i = 0; i < stationaryCarsListsAllocated[cmd->args[0].i].count; i++) {
					CActBase * act = g_lpActMan->GetAction(stationaryCarsListsAllocated[cmd->args[0].i].items[i]);
					if (act != NULL) {
						act->SetDelete(act);
						act->SetDeleteChild(act->m_lpChild);
					}
				}
				delete stationaryCarsListsAllocated[cmd->args[0].i].items;
				stationaryCarsListsAllocated[cmd->args[0].i].items = NULL;
				stationaryCarsListsAllocated[cmd->args[0].i].count = 0;
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SPAWNOBJECTS: {
		CStageObjectManager * manager = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
		if (manager != NULL) {
			ActIdList * list = &objectListsAllocated[cmd->args[0].i];
			if (list->items != NULL) {
				for (UINT i = 0; i < objectListsAllocated[cmd->args[0].i].count; i++) {
					CActBase * act = g_lpActMan->GetAction(objectListsAllocated[cmd->args[0].i].items[i]);
					if (act != NULL) {
						act->SetDelete(act);
						act->SetDeleteChild(act->m_lpChild);
					}
				}
			} else {
				list->count = 1;
				objectListsAllocated[cmd->args[0].i].items = (eACTID *)operator new(objectListsAllocated[cmd->args[0].i].count * sizeof(eACTID));
			}
			StageObjectSpawn * spawns = (StageObjectSpawn *)((OffCnt *)layout->objectLists.offset.p)[cmd->args[0].i].offset.p;
			for (UINT i = 0; i < objectListsAllocated[cmd->args[0].i].count; i++) {
				objectListsAllocated[cmd->args[0].i].items[i] = manager->MakeSpawnAction(spawns, ((OffCnt *)layout->objectLists.offset.p)[cmd->args[0].i].count);
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 99: {
		CStageObjectManager * manager = (CStageObjectManager *)g_lpActMan->GetAction(eACTID_STAGEOBJECTMANAGER);
		if (manager != NULL) {
			if (objectListsAllocated[cmd->args[0].i].items != NULL) {
				for (UINT i = 0; i < objectListsAllocated[cmd->args[0].i].count; i++) {
					CActBase * act = g_lpActMan->GetAction(objectListsAllocated[cmd->args[0].i].items[i]);
					if (act != NULL) {
						act->SetDelete(act);
						act->SetDeleteChild(act->m_lpChild);
					}
				}
				delete objectListsAllocated[cmd->args[0].i].items;
				objectListsAllocated[cmd->args[0].i].items = NULL;
				objectListsAllocated[cmd->args[0].i].count = 0;
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_PLACETALKCHARACTER:
		if (talkCharactersAllocated[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction(talkCharactersAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			talkCharactersAllocated[cmd->args[0].i] = (eACTID)0;
		}
		talkCharactersAllocated[cmd->args[0].i] = (eACTID)newTalkCharLive(this,
			&((TalkCharacter *)layout->talkCharacters.offset.p)[cmd->args[0].i], cmd->args[0].i, cmd->args[1].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_REMOVETALKCHARACTER:
		if (talkCharactersAllocated[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction(talkCharactersAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			talkCharactersAllocated[cmd->args[0].i] = (eACTID)0;
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_SPAWNPEDESTRIANS: {
		CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
		if (manager != NULL) {
			if (pedestrianListsAllocated[cmd->args[0].i] != 0) {
				CActBase * act = g_lpActMan->GetAction((eACTID)pedestrianListsAllocated[cmd->args[0].i]);
				if (act != NULL) {
					act->SetDelete(act);
					act->SetDeleteChild(act->m_lpChild);
				}
			}
			pedestrianListsAllocated[cmd->args[0].i] = manager->CreateEffectList(this, (BYTE *)((OffCnt *)layout->pedestrianLists.offset.p)[cmd->args[0].i].offset.p);
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 103:
		if (pedestrianListsAllocated[cmd->args[0].i] != 0) {
			CActBase * act = g_lpActMan->GetAction((eACTID)pedestrianListsAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			pedestrianListsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_CREATECAMERAREGION:
		if (cameraRegionsAllocated[cmd->args[0].i] != 0) {
			g_CameraRegionManager.freeCameraRegion(cameraRegionsAllocated[cmd->args[0].i]);
		}
		cameraRegionsAllocated[cmd->args[0].i] = g_CameraRegionManager.AddCameraRegion(
			&((CameraRegionSource *)layout->cameraRegions.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 105:
		if (cameraRegionsAllocated[cmd->args[0].i] != 0) {
			g_CameraRegionManager.freeCameraRegion(cameraRegionsAllocated[cmd->args[0].i]);
			cameraRegionsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case 106:
		if (challengeRegionListsAllocated[cmd->args[0].i] != 0) {
			g_ChallengeRegionManager.freeChallengeRegion(challengeRegionListsAllocated[cmd->args[0].i]);
		}
		challengeRegionListsAllocated[cmd->args[0].i] = g_ChallengeRegionManager.AddRegion(
			&((ChallengeSteps *)layout->challengeRegionLists.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 107:
		if (challengeRegionListsAllocated[cmd->args[0].i] != 0) {
			g_ChallengeRegionManager.freeChallengeRegion(challengeRegionListsAllocated[cmd->args[0].i]);
			challengeRegionListsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_CREATEDEATHWARP:
		if (deathWarpsAllocated[cmd->args[0].i] != 0) {
			g_DeathWarpManager.freeDeathWarp(deathWarpsAllocated[cmd->args[0].i]);
		}
		deathWarpsAllocated[cmd->args[0].i] = g_DeathWarpManager.AddDeathWarp(
			&((DeathWarpSource *)layout->deathWarps.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 109:
		if (deathWarpsAllocated[cmd->args[0].i] != 0) {
			g_DeathWarpManager.freeDeathWarp(deathWarpsAllocated[cmd->args[0].i]);
			deathWarpsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case 110:
		if ((int)graffitiSoulsAllocated[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction((eACTID)graffitiSoulsAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
		}
		graffitiSoulsAllocated[cmd->args[0].i] = SpawnSoul(this, &((GraffitiSoul *)layout->graffitiSouls.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 111:
		if ((int)graffitiSoulsAllocated[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction((eACTID)graffitiSoulsAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			graffitiSoulsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case 112:
		if (boxRegionListsAllocated[cmd->args[0].i] != 0) {
			g_BoxRegionManager.freeBoxRegion((unsigned *)boxRegionListsAllocated[cmd->args[0].i]);
		}
		boxRegionListsAllocated[cmd->args[0].i] = g_BoxRegionManager.AddBoxRegion(
			&((AreaSource *)layout->boxRegionLists.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 113:
		if (boxRegionListsAllocated[cmd->args[0].i] != 0) {
			g_BoxRegionManager.freeBoxRegion((unsigned *)boxRegionListsAllocated[cmd->args[0].i]);
			boxRegionListsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_CREATEEXITNAMEREGION:
		if (exitNameRegionsAllocated[cmd->args[0].i] != 0) {
			g_ExitNameRegionManager.freeExitNameRegion(exitNameRegionsAllocated[cmd->args[0].i]);
		}
		exitNameRegionsAllocated[cmd->args[0].i] = g_ExitNameRegionManager.AddRegion(
			&((ExitNameRegionSource *)layout->exitNameRegions.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 115:
		if (exitNameRegionsAllocated[cmd->args[0].i] != 0) {
			g_ExitNameRegionManager.freeExitNameRegion(exitNameRegionsAllocated[cmd->args[0].i]);
			exitNameRegionsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case 116:
		if (racePathListsAllocated[cmd->args[0].i] != 0) {
			g_RacePathManager.freeRacePath(racePathListsAllocated[cmd->args[0].i]);
		}
		racePathListsAllocated[cmd->args[0].i] = g_RacePathManager.AddRacePath(
			&((RacePathSource *)layout->racePathLists.offset.p)[cmd->args[0].i], cmd->args[1].i);
		WriteListenerFlags(cmd);
		break;
	case 117:
		if (racePathListsAllocated[cmd->args[0].i] != 0) {
			g_RacePathManager.freeRacePath(racePathListsAllocated[cmd->args[0].i]);
			racePathListsAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case 118:
		if ((int)mysteryTapesAllocated[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction((eACTID)mysteryTapesAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
		}
		mysteryTapesAllocated[cmd->args[0].i] = SpawnMysteryTape(this, &((MysteryTapePlacement *)layout->mysteryTapes.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 119:
		if ((int)mysteryTapesAllocated[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction((eACTID)mysteryTapesAllocated[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			mysteryTapesAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_SPAWNFLAGS:
		SpawnFlags(this, &((OffCnt *)layout->flagLists.offset.p)[calls[index].args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 121:
		DeleteFlagList();
		WriteListenerFlags(cmd);
		break;
	case 122:
		g_CarriedBall.Activate();
		g_CarriedBall.SetPosition(&((BinDeathBall *)layout->deathBalls.offset.p)[calls[index].args[0].i].position);
		WriteListenerFlags(cmd);
		break;
	case 124:
		if (teleportersAllocated[cmd->args[0].i] != 0) {
			g_TeleporterManager.freeTeleporter(teleportersAllocated[cmd->args[0].i]);
		}
		teleportersAllocated[cmd->args[0].i] = g_TeleporterManager.AddTeleporter(
			&((TeleporterSource *)layout->teleporters.offset.p)[cmd->args[0].i]);
		WriteListenerFlags(cmd);
		break;
	case 125:
		if (teleportersAllocated[cmd->args[0].i] != 0) {
			g_TeleporterManager.freeTeleporter(teleportersAllocated[cmd->args[0].i]);
			teleportersAllocated[cmd->args[0].i] = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_SPAWNTAGS:
		if (tagListActIDs[cmd->args[0].i] <= 0 || g_lpActMan->GetAction(tagListActIDs[cmd->args[0].i]) == NULL) {
			tagListActIDs[cmd->args[0].i] = spawnTags(this, missionId, stageId,
				&((OffCnt *)layout->tagLists.offset.p)[cmd->args[0].i]);
		}
		setFieldForAllTagsInList(tagListActIDs[cmd->args[0].i], 1);
		WriteListenerFlags(cmd);
		break;
	case 133:
		if (tagListActIDs[cmd->args[0].i] <= 0 || g_lpActMan->GetAction(tagListActIDs[cmd->args[0].i]) == NULL) {
			tagListActIDs[cmd->args[0].i] = spawnTags(this, missionId, stageId,
				&((OffCnt *)layout->tagLists.offset.p)[cmd->args[0].i]);
		}
		setFieldForAllTagsInList(tagListActIDs[cmd->args[0].i], 0);
		WriteListenerFlags(cmd);
		break;
	case 134:
		if (tagListActIDs[cmd->args[0].i] <= 0 || g_lpActMan->GetAction(tagListActIDs[cmd->args[0].i]) == NULL) {
			tagListActIDs[cmd->args[0].i] = spawnTags(this, missionId, stageId,
				&((OffCnt *)layout->tagLists.offset.p)[cmd->args[0].i]);
		}
		setFieldForAllTagsInList(tagListActIDs[cmd->args[0].i], 2);
		WriteListenerFlags(cmd);
		break;
	case 135:
		if (tagListActIDs[cmd->args[0].i] > 0) {
			CActBase * act = g_lpActMan->GetAction(tagListActIDs[cmd->args[0].i]);
			if (act != NULL) {
				act->SetDelete(act);
				act->SetDeleteChild(act->m_lpChild);
			}
			tagListActIDs[cmd->args[0].i] = (eACTID)0;
		}
		WriteListenerFlags(cmd);
		break;
	case 136: {
		for (UINT i = 0; i < ((BinTagList *)layout->tagLists.offset.p)[cmd->args[0].i].count; i++) {
			g_SaveData.SetTagCovered(stageId, ((BinTagList *)layout->tagLists.offset.p)[cmd->args[0].i].entries[i].tagID_MAYBE, cmd->args[1].i, 7);
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 137: {
		for (UINT i = 0; i < ((BinTagList *)layout->tagLists.offset.p)[cmd->args[0].i].count; i++) {
			g_SaveData.SetTagCovered(stageId, ((BinTagList *)layout->tagLists.offset.p)[cmd->args[0].i].entries[i].tagID_MAYBE, cmd->args[1].i, cmd->args[2].i);
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 138:
		g_SaveData.ClearHeldSouls();
		WriteListenerFlags(cmd);
		break;
	case 139:
		g_SaveData.RestoreHeldSouls();
		WriteListenerFlags(cmd);
		break;
	case CMD_SPAWNGRAFFITISOUL:
		// Spawns the soul once; writes its flags before the spawn and none otherwise
		if (!g_SaveData.GetSoulSpawned(((GraffitiSoul *)layout->graffitiSouls.offset.p)[cmd->args[0].i].soulId_MAYBE)) {
			g_SaveData.SetSoulSpawned(((GraffitiSoul *)layout->graffitiSouls.offset.p)[cmd->args[0].i].soulId_MAYBE);
			WriteListenerFlags(cmd);
			SpawnGraffitiSoulView(this, &((GraffitiSoul *)layout->graffitiSouls.offset.p)[cmd->args[0].i]);
		}
		return;
	case 160: {
		CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
		if (manager != NULL) {
			manager->SetGraph(&((BoxGraph *)layout->enemyPaths_MAYBE.offset.p)[calls[index].args[0].i]);
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 161: {
		CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
		if (manager != NULL) {
			manager->SetGraph(NULL);
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_SPAWNENEMYGROUP: {
		CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
		if (manager != NULL) {
			ActIdList * list = &enemyGroupListsAllocated[cmd->args[0].i];
			if (list->items != NULL) {
				for (UINT i = 0; i < enemyGroupListsAllocated[cmd->args[0].i].count; i++) {
					CActBase * act = g_lpActMan->GetAction(enemyGroupListsAllocated[cmd->args[0].i].items[i]);
					if (act != NULL) {
						act->SetDelete(act);
						act->SetDeleteChild(act->m_lpChild);
					}
				}
			} else {
				list->count = ((ActIdList *)layout->enemyGroupLists_MAYBE.offset.p)[cmd->args[0].i].count;
				enemyGroupListsAllocated[cmd->args[0].i].items = (eACTID *)operator new(enemyGroupListsAllocated[cmd->args[0].i].count * sizeof(eACTID));
			}
			OffCnt * group = &((OffCnt *)layout->enemyGroupLists_MAYBE.offset.p)[cmd->args[0].i];
			for (UINT i = 0; i < enemyGroupListsAllocated[cmd->args[0].i].count; i++) {
				if (cmd->args[1].i != 0) {
					enemyGroupListsAllocated[cmd->args[0].i].items[i] = (eACTID)manager->SpawnMissionObject(this,
						&((MissionRecord *)layout->enemies.offset.p)[((int *)group->offset.p)[i]], 1);
				} else {
					enemyGroupListsAllocated[cmd->args[0].i].items[i] = (eACTID)manager->SpawnMissionObject(this,
						&((MissionRecord *)layout->enemies.offset.p)[((int *)group->offset.p)[i]], 0);
				}
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 163: {
		CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
		if (manager != NULL) {
			if (enemyGroupListsAllocated[cmd->args[0].i].items != NULL) {
				for (UINT i = 0; i < enemyGroupListsAllocated[cmd->args[0].i].count; i++) {
					manager->ForcePlayerInRegion(enemyGroupListsAllocated[cmd->args[0].i].items[i]);
				}
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case 170: {
		CMissionObjectManager * manager = (CMissionObjectManager *)g_lpActMan->GetAction(eACTID_MISSIONOBJECTMANAGER);
		if (manager != NULL) {
			if (enemyGroupListsAllocated[cmd->args[0].i].items != NULL) {
				for (UINT i = 0; i < enemyGroupListsAllocated[cmd->args[0].i].count; i++) {
					manager->StopRoute_MAYBE(enemyGroupListsAllocated[cmd->args[0].i].items[i]);
				}
			}
		}
		WriteListenerFlags(cmd);
		break;
	}
	case CMD_DESPAWNENEMYGROUP:
		if (enemyGroupListsAllocated[cmd->args[0].i].items != NULL) {
			for (UINT i = 0; i < enemyGroupListsAllocated[cmd->args[0].i].count; i++) {
				CActBase * act = g_lpActMan->GetAction(enemyGroupListsAllocated[cmd->args[0].i].items[i]);
				if (act != NULL) {
					act->SetDelete(act);
					act->SetDeleteChild(act->m_lpChild);
				}
			}
			delete enemyGroupListsAllocated[cmd->args[0].i].items;
			enemyGroupListsAllocated[cmd->args[0].i].items = NULL;
			enemyGroupListsAllocated[cmd->args[0].i].count = 0;
		}
		WriteListenerFlags(cmd);
		break;
	case 165:
		for (UINT group = 0; group < layout->enemyGroupLists_MAYBE.count; group++) {
			if (enemyGroupListsAllocated[group].items != NULL) {
				for (UINT i = 0; i < enemyGroupListsAllocated[group].count; i++) {
					CActBase * act = g_lpActMan->GetAction(enemyGroupListsAllocated[group].items[i]);
					if (act != NULL) {
						act->SetDelete(act);
						act->SetDeleteChild(act->m_lpChild);
					}
				}
				delete enemyGroupListsAllocated[group].items;
				enemyGroupListsAllocated[group].items = NULL;
				enemyGroupListsAllocated[group].count = 0;
			}
		}
		WriteListenerFlags(cmd);
		break;
	case 166:
		SetListEntry(cmd->args[0].i, 0, cmd->args[3].i, cmd->args[2].i, cmd->args[1].i);
		WriteListenerFlags(cmd);
		break;
	case 167:
		RemoveListEntry((eACTID)cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case 190:
		if ((UINT)cmd->args[11].i > 1) {
			return;
		}
		if (g_Language.Get() == eLANGUAGE_JA) {
			setShowText(1, cmd->args[7].i, cmd->args[8].i, calls[index].args[g_Language.Get()].s, 0);
		} else {
			setShowText(1, cmd->args[7].i, cmd->args[10].i, calls[index].args[g_Language.Get()].s, 0);
		}
		showText1Active = 1;
		showText1Ended = 0;
		showText1PageCountdown = showText1PageFrames = cmd->args[9].i;
		showText1Sequencing = cmd->args[11].i;
		currentShowText1 = cmd;
		showText1Delay = cmd->args[12].i;
		WriteListenerFlags(cmd);
		break;
	case CMD_SHOWTRANSMISSION:
		if ((UINT)cmd->args[11].i > 1) {
			return;
		}
		if (g_Language.Get() == eLANGUAGE_JA) {
			setShowText(0, cmd->args[7].i, cmd->args[8].i, calls[index].args[g_Language.Get()].s, 0);
		} else {
			setShowText(0, cmd->args[7].i, cmd->args[10].i, calls[index].args[g_Language.Get()].s, 0);
		}
		transmissionActive = 1;
		transmissionPageCountdown = transmissionPageFrames = cmd->args[9].i;
		currentShowTransmission = cmd;
		transmissionSequencing = cmd->args[11].i;
		transmissionDelay = cmd->args[12].i;
		if (cmd->args[13].i > 0) {
			playVoiceLine(cmd->args[13].i);
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_SHOWTEXT:
		if ((UINT)cmd->args[10].i > 1) {
			return;
		}
		if (g_Language.Get() == eLANGUAGE_JA) {
			setShowText(2, 0, cmd->args[7].i, calls[index].args[g_Language.Get()].s, 0);
		} else {
			setShowText(2, 0, cmd->args[9].i, calls[index].args[g_Language.Get()].s, 0);
		}
		showTextActive = 1;
		showTextPageCountdown = showTextPageFrames = cmd->args[8].i;
		currentShowText = cmd;
		sequencingMode = cmd->args[10].i;
		showTextSequencingDelay = cmd->args[11].i;
		WriteListenerFlags(cmd);
		break;
	case 193:
		setShowText(1, cmd->args[7].i, cmd->args[8].i, calls[index].args[g_Language.Get()].s, 0);
		showText1Active = 1;
		showText1Ended = 0;
		showText1PageCountdown = showText1PageFrames = cmd->args[9].i;
		showText1Sequencing = 0;
		showText1Delay = 0;
		WriteListenerFlags(cmd);
		break;
	case 194:
		setShowText(0, cmd->args[7].i, cmd->args[8].i, calls[index].args[g_Language.Get()].s, 0);
		transmissionActive = 1;
		transmissionEnded = 0;
		transmissionPageCountdown = transmissionPageFrames = cmd->args[9].i;
		transmissionSequencing = 0;
		transmissionDelay = 0;
		WriteListenerFlags(cmd);
		break;
	case 195:
		setShowText(2, 0, cmd->args[7].i, calls[index].args[g_Language.Get()].s, 0);
		showTextActive = 1;
		showTextEnded = 0;
		showTextPageCountdown = showTextPageFrames = cmd->args[8].i;
		sequencingMode = 0;
		showTextSequencingDelay = 0;
		WriteListenerFlags(cmd);
		break;
	case CMD_PLAYVOICELINE:
		playVoiceLine(cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_PLAYMUSIC:
		setMusic(cmd->args[0].i, 0);
		WriteListenerFlags(cmd);
		break;
	case CMD_PLAYGARAGEMUSIC:
		setGarageMusic((int)g_SaveData.GetGarageMusic());
		WriteListenerFlags(cmd);
		break;
	case 200:
		g_SaveData.SetUnusedBitfield(cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_SHOWOVERLAY1:
		showOverlay1(cmd->args);
		WriteListenerFlags(cmd);
		break;
	case CMD_SHOWOVERLAY2:
		showOverlay2(cmd->args);
		WriteListenerFlags(cmd);
		break;
	case 204:
		SetOverlay0Flag(cmd);
		WriteListenerFlags(cmd);
		break;
	case 205:
		ClearOverlay0Flag(cmd);
		WriteListenerFlags(cmd);
		break;
	case 206:
		ScriptFadeOn(cmd);
		WriteListenerFlags(cmd);
		break;
	case 207:
		ScriptFadeOff(cmd);
		WriteListenerFlags(cmd);
		break;
	case 208:
		setPauseOptions(cmd);
		WriteListenerFlags(cmd);
		break;
	case 209:
		new CharPreviewTexture(this, eACTID_CHARPREVIEWTEXTURE, eACTFLAG_CAMERA);
		new CharPreviewView(this, eACTID_CHARPREVIEWVIEW, eACTFLAG_CAMERA);
		WriteListenerFlags(cmd);
		break;
	case 210:
		g_SaveData.SetEventSeen(cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case 211:
		if (IsPlayerSettingOn(0, 0x200) != 0) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL) {
					if ((Random() & 0x10) != 0) {
						playProfKClip(0x33, player->charID, 0);
					} else {
						playProfKClip(0x34, player->charID, 0);
					}
				}
			}
		}
		WriteListenerFlags(cmd);
		break;
	case CMD_UNLOCKCHARACTER:
		g_SaveData.UnlockCharacter((ePLAYERCHARID)cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	case CMD_LOCKCHARACTER:
		g_SaveData.LockCharacter((ePLAYERCHARID)cmd->args[0].i);
		WriteListenerFlags(cmd);
		break;
	}
}

// Address: 0x0005B3F0
// Status: matching
// Walks the immediate commands from nextImmediateCmdIndex whose conditions
// hold. A command that blocks (opcodes 0x7E, 0x7F, 0xE2, 0xE3, 0xE8, 0xE9, 0xEA
// and 0xED, and the pause options, 0xEF, when argument 7 is set) becomes the
// current one and its opcode is returned with the index moved past it; all
// others run at once. Returns -1 when the list is done.
int CMission::RunImmediateCmdsSub() {
	Cmd * calls = (Cmd *)layout->immediateCmds.offset.p;
	while (nextImmediateCmdIndex < layout->immediateCmds.count) {
		if (g_SaveData.CheckFlagConditions((DWORD *)calls[nextImmediateCmdIndex].header.conditions.offset.p,
				calls[nextImmediateCmdIndex].header.conditions.count)) {
			UINT index = nextImmediateCmdIndex;
			int opcode = calls[index].header.opcode;
			switch (opcode) {
			case 0x7E: case 0x7F: case 0xE2: case 0xE3: case 0xE8: case 0xE9: case 0xEA: case 0xED:
				currentBlockingCmd = calls + nextImmediateCmdIndex++;
				return opcode;
			case 0xEF:
				setPauseOptions(&calls[index]);
				if (calls[nextImmediateCmdIndex].args[7].i != 0) {
					currentBlockingCmd = calls + nextImmediateCmdIndex++;
					return opcode;
				}
				break;
			default:
				runNonblockingCmd(calls, index);
				break;
			}
		}
		nextImmediateCmdIndex++;
	}
	return -1;
}

// Address: 0x0005B570
// Status: matching
// First finishes the loader command a nonblocking command left pending
// (hasPendingLoaderCmd): once the file of the pending command (opcodes 0x2C
// to 0x39, the file type is the opcode's index) has been read, writes its
// flags and creates its resource. Then runs the first count commands.
// CResourceManager::CreateResource is defined in CMission, out of line
// here. Each case has its own call in the source: the compiler merges the common
// tail.
void CMission::runNonblockingCmds(Cmd * calls, UINT count) {
	if (hasPendingLoaderCmd != 0) {
		switch (calls[pendingNonblockingCmdIndex].header.opcode) {
		case 0x2C:
			if (FileCheck(eFILETYPE_CURRENT_PLAYER, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_CURRENTPLAYER, 0);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x2D:
			if (FileCheck(eFILETYPE_PLAYER, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_CHARACTER, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x2E:
			if (FileCheck(eFILETYPE_ENEMY, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_ENEMY_MAYBE, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x2F:
			if (FileCheck(eFILETYPE_STAGEOBJ, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_STAGEOBJECT, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x30:
			if (FileCheck(eFILETYPE_CAROBJ, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource((eRESTYPE)7, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x31:
			if (FileCheck(eFILETYPE_TALKEVENT, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_TALKEVENT, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x32:
			if (FileCheck(eFILETYPE_EVENT, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_EVENT, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x33:
			if (FileCheck(eFILETYPE_SPRNORM, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_DISPSPRNORM1, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x34:
			if (FileCheck(eFILETYPE_MISC, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_MISC, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x35:
			if (FileCheck(eFILETYPE_PEOPLE, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_PEOPLE, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x36:
			if (FileCheck(eFILETYPE_CHARICON, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_CHARICON, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x37:
			if (FileCheck(eFILETYPE_EFFECT, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_PARTICLEANDSOUNDFX, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x38:
			if (FileCheck(eFILETYPE_MAP, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource(eRESTYPE_MAP, calls[pendingNonblockingCmdIndex].args[0].i);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		case 0x39:
			if (FileCheck(eFILETYPE_CURRENT_CHARICON_MAYBE, calls[pendingNonblockingCmdIndex].args[0].i)) {
				g_SaveData.WriteStateFlags((DWORD *)calls[pendingNonblockingCmdIndex].header.writes.offset.p, calls[pendingNonblockingCmdIndex].header.writes.count);
				g_ResourceManager.CreateResource((eRESTYPE)0x10, 0);
				hasPendingLoaderCmd = 0;
				pendingNonblockingCmdIndex = 0;
			}
			break;
		}
	}
	for (UINT i = 0; i < count; i++) {
		runNonblockingCmd(calls, i);
	}
}

// Address: 0x0005BA00
// Status: matching
// Runs the immediate commands: a blocking one starts its state with the
// return state 0xE; when the list is done the state goes on to 0xF, after
// marking the players if the last command was 0xE3.
void CMission::RunImmediateCmds() {
	UINT index = nextImmediateCmdIndex;
	int opcode = RunImmediateCmdsSub();
	if (opcode >= 0) {
		returnSwitcherFunction = 0xE;
		setNextSwitchFuncFromCmdID(opcode);
		return;
	}
	if (index > 0 && ((Cmd *)layout->immediateCmds.offset.p)[index - 1].header.opcode == 0xE3) {
		setManyPlayerStateFieldsToOne();
	}
	nextSwitcherFunction = 0xF;
}

// Address: 0x0005BA60
// Status: matching
// Counts down the wait of a pending command (pendingWaitCmd) and writes its
// flags when it is over, then runs the nonblocking commands.
void CMission::runNonblockingCmdsWithWait() {
	Cmd * wait = pendingWaitCmd;
	if (wait != NULL) {
		if (pendingWaitFrames > 0) {
			pendingWaitFrames--;
		}
		if (pendingWaitFrames <= 0) {
			g_SaveData.WriteStateFlags((DWORD *)wait->header.writes.offset.p, wait->header.writes.count);
			pendingWaitCmd = NULL;
		}
	}
	runNonblockingCmds((Cmd *)layout->nonblockingCmds.offset.p, layout->nonblockingCmds.count);
}

// Address: 0x0005BAD0
// Status: matching
// The default state: leaves when global 0x19B (exit) is set; otherwise runs
// the listener and nonblocking commands, starts the next blocking command
// (return state 0xF), and while a pad is missing (and the bin asks for the
// pause-on-disconnect flags) goes to state 0x6D.
void CMission::RunCmds() {
	if (g_lpActMan->GetGlobal(eGLOBAL_EXITMISSION_MAYBE) != 0) {
		nextSwitcherFunction = 0x6B;
		return;
	}
	runListenerCmds((Cmd *)layout->listenerCmds.offset.p, layout->listenerCmds.count);
	runNonblockingCmdsWithWait();
	// port: a test's JSRF_BLOCKING=N starts the mission's blocking command N the first time the mission is free to,
	// whatever its conditions: a mission's ending or its scenes without playing to them (tools/test.py --env). The
	// mission's blocking commands are logged then, to choose from.
	static int s_forcedBlocking = getenv("JSRF_BLOCKING") ? atoi(getenv("JSRF_BLOCKING")) : -1;
	static bool s_listed;
	if (s_forcedBlocking >= 0) {
		Cmd * calls = (Cmd *)layout->blockingCmds.offset.p;
		if (!s_listed)
			for (UINT i = 0; i < layout->blockingCmds.count; i++)
				HostLog("blocking command %u: opcode %x, args %d %d %d", i, calls[i].header.opcode, calls[i].args[0].i,
				        calls[i].args[1].i, calls[i].args[2].i);
		s_listed = true;
		UINT forced = (UINT)s_forcedBlocking;
		s_forcedBlocking = -1;
		// a talk (E7) reads its event's file, which the mission's own commands have read first (CMD_LOADTALKEVENT); and
		// the mission goes on from the command forced to the ones after it, talks among them. So every talk event the
		// mission's blocking commands name is read first, one at a time, or a talk waits for a file never asked for
		// (FileManager::checkTalkEvent finds no entry for it, and reads through the null). A file's entry is made when
		// its read begins, not when it is queued: the next is queued once the last is there and read.
		static UINT s_talkNext;
		static bool s_talkQueued;
		bool ready = true;
		while (s_talkNext < layout->blockingCmds.count && calls[s_talkNext].header.opcode != 0xE7) s_talkNext++;
		if (s_talkNext < layout->blockingCmds.count) {
			int id = calls[s_talkNext].args[0].i;
			ready = false;
			if (!s_talkQueued) {
				s_talkQueued = !IsReadPending() && FileQueue(eFILETYPE_TALKEVENT, id);
			} else if (!IsReadPending() && FileGet(eFILETYPE_TALKEVENT, id, 0, 0) != NULL) {
				s_talkQueued = false;
				s_talkNext++;
			}
		}
		// and the mission's own loads that are due (their conditions met: a load's writes turn them off once it is done)
		// are done first, as playing to the command would have: a scene (E3) began before its event file was read (5,13).
		// At most for 600 frames, if a load never turns its conditions off.
		static int s_loadWait;
		if (ready && s_loadWait < 600) {
			bool loading = hasPendingLoaderCmd != 0 || IsReadPending();
			Cmd * nb = (Cmd *)layout->nonblockingCmds.offset.p;
			for (UINT i = 0; i < layout->nonblockingCmds.count && !loading; i++)
				loading = nb[i].header.opcode >= CMD_LOADCURRENTPLAYER && nb[i].header.opcode <= CMD_LOADCURRENTCHARICON_MAYBE &&
				          g_SaveData.CheckFlagConditions((DWORD *)nb[i].header.conditions.offset.p, nb[i].header.conditions.count);
			if (loading) {
				s_loadWait++;
				ready = false;
			}
		}
		// a mission's ending (E6) that goes to a mission the disc does not have (2,10's to 2,25, 6,35's to 6,50: endings the
		// game never takes) is not forced: the read of the next mission failed until the game stopped
		if (ready && forced < layout->blockingCmds.count && calls[forced].header.opcode == 0xE6) {
			MissionExit * exit = &((MissionExit *)layout->missionExits.offset.p)[calls[forced].args[0].i];
			if (exit->opcode >= 251 && exit->opcode <= 253) {
					char path[64];
				// (the name as FileManager's readMissionBin makes it, a digit each: 925 is mission 25)
				UINT c = g_lpActMan->GetGlobal(eGLOBAL_CHAPTER), m = (UINT)exit->args[0].i;
				sprintf(path, "D:\\Media\\Mission\\mssn%u%u%u%u.bin", c / 10 % 10, c % 10, m / 10 % 10, m % 10);
				if (!HostDiscFileExists(path)) {
					HostLog("blocking command %u not forced: its ending goes to %s, which the disc does not have", forced, path);
					forced = (UINT)-1;
				}
			}
		}
		if (!ready) s_forcedBlocking = (int)forced;
		else if (forced < layout->blockingCmds.count && calls[forced].header.opcode != 0xF6 && calls[forced].header.opcode != 0xF9) {
			HostLog("blocking command %u forced (JSRF_BLOCKING)", forced);
			// the play's overlay (a race's markers, the clocks, the badges) goes, as it does when a scene's window opens
			// (CMissionWindow, case 16): a scene's resources are what it lists (FreeUnusedResources), and a race's
			// markers left up drew the icons of the opponents it freed (5,13's scene 67, forced in the middle of the race)
			if (CMissionOverlay * overlay = (CMissionOverlay *)g_lpActMan->GetAction(eACTID_MISSIONOVERLAY))
				overlay->SetObjects(0xFFF80001, 0, 0);
			currentBlockingCmd = calls + forced;
			returnSwitcherFunction = 0xF;
			setNextSwitchFuncFromCmdID(calls[forced].header.opcode);
			return;
		}
	}
	int opcode = startBlockingCall();
	if (opcode >= 0) {
		returnSwitcherFunction = 0xF;
		setNextSwitchFuncFromCmdID(opcode);
		return;
	}
	if (getSomeController_MAYBE(&activeController) || FindPressedController(&activeController)) {
		if ((layout->missionFlags[1] & 0x38000000) && playerFieldsSet == 0) {
			if (g_lpActMan->GetAction(eACTID_PAUSESCREEN) == NULL) {
				nextSwitcherFunction = 0x6D;
			}
		}
	}
	UpdateProfKCommentary();
}

// Address: 0x0005BB90
// Status: matching
// Runs the listener and nonblocking commands without blocking ones: when
// the spawn action (SpawnMenuFromFlags) is made, saves the return mission and spawn
// position and goes to state 0x6E; otherwise to 0xF.
void CMission::RunCmdsNoBlocking() {
	runListenerCmds((Cmd *)layout->listenerCmds.offset.p, layout->listenerCmds.count);
	runNonblockingCmdsWithWait();
	if (SpawnMenuFromFlags(this, missionId)) {
		g_SaveData.SetReturnMissionNo(idDigits34);
		s_menuSpawn = g_lpActMan->GetGlobal(eGLOBAL_SPAWNPOSINDEXALSO_MAYBE);   // port: MenuSpawn
		g_SaveData.SetSpawnPosIndex(s_menuSpawn);
		g_lpTagManager.updateSaveDataTagState();
		g_activeController_MAYBE = activeController;
		nextSwitcherFunction = 0x6E;
		return;
	}
	nextSwitcherFunction = 0xF;
}

// Address: 0x0005BC20
// Status: matching
// Runs the listener and nonblocking commands while a transition is on
// (global 0x1A1): 0x1AE set goes to state 0x6F; 0x19C set starts the
// next director function 0x38 through state 0x63; otherwise the transition
// ends in state 0x6B when global 0x19B (exit) is set, or 0xF.
void CMission::RunTransition() {
	runListenerCmds((Cmd *)layout->listenerCmds.offset.p, layout->listenerCmds.count);
	runNonblockingCmdsWithWait();
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1A1) != 0) {
		if (g_lpActMan->GetGlobal((eGLOBAL)0x1AE) != 0) {
			nextSwitcherFunction = 0x6F;
			return;
		}
		// port: the pause screen's Return to Title (X, Input/PauseScreenInput.cpp) leaves as the versus menu's entry
		// of that name does (WaitUncoveredPauseClosed): the mission ends with no next one, and the sequence goes on
		// to its step 10, PrepareTitle
		if (g_lpActMan->GetGlobal((eGLOBAL)0x19D) != 0) {
			g_lpActMan->setCoveredPauseNextFrame(FALSE);
			g_lpActMan->SetGlobal((eGLOBAL)0x199, 10);
			nextSwitcherFunction = 0x63;
			return;
		}
		if (g_lpActMan->GetGlobal((eGLOBAL)0x19C) != 0) {
			g_lpActMan->SetGlobal((eGLOBAL)0x199, 0x38);
			nextSwitcherFunction = 0x63;
			return;
		}
		if (g_lpActMan->GetGlobal(eGLOBAL_EXITMISSION_MAYBE) != 0) {
			g_lpActMan->setCoveredPauseNextFrame(FALSE);
			nextSwitcherFunction = 0x6B;
			return;
		}
		g_lpActMan->setCoveredPauseNextFrame(FALSE);
		nextSwitcherFunction = 0xF;
	}
}

extern UINT g_activeController_MAYBE;

extern CProgress * g_lpProgress;
