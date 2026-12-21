/* Port: the other players of the online world (host/online.cpp), in this game's world.

Everyone plays their own game. A player who is in the same place as this one is shown here by a stand-in player, the
kind a cutscene makes for its characters (CPlayerHolder: a whole CPlayer no pad controls), put each tick where that
player's game says they are, in the pose it says they are in. Nothing else of the other games is here: their cans,
their rivals and their police are their own.

Two players meet as the two of a versus game do. Each game's own player is the only one it moves: the stand-in of
another gives the collisions the body a player gives them (CPlayer::SetupSphereQuery: its team and number, whether it
is down, invincible or boosting, and its move of the frame), and this game's player is pushed out of it, bumped and
knocked down by it with the code a versus game's player is (CPlayer::TakeStageContact and the handlers after it). The
stand-in is of this player's team, so a ram costs no health.

NetGhostsTick runs once a tick before the actions (CActMan::IdleSub). No number another game sends is used to look anything up here: the pose is copied bone by bone into a pose of the
stand-in's own, of its own size, and shown the way a cutscene shows its characters' (CPlayer::SetEventPose), so the
worst a hostile game can do is a character in a pose no skater could hold.

CPlayer asks NetGhostIs to leave a stand-in of
this file alone (Exec0Default, Exec1Default, Exec1Event and the draw lists, PlayerHelpers.cpp): NetGhostMeet and
NetGhostPose are its tick.
*/
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "PlayerHelpers.hpp"
#include "PlayerTick.hpp"
#include "../Files/Files.hpp"
#include "Motion.hpp"
#include "../Mission/CMission.hpp"
#include "../Core/FRNG.hpp"
#include "../Mission/RacePathManager.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include "PlayerStateTables.hpp"

Motion * NewAnimation(Motion * anim, UINT frames);
#include "../../MUSASHI/MMath.hpp"
#include "../../MUSASHI/CMGameGL.hpp"
#include "../Hud/CTextRenderer.hpp"

// What one game tells the others of its player (host/netwire.h's GhostState)
struct NetGhostState {
	int   place;       // chapter * 1000 + mission; -1: not in play
	int   character;
	float position[3];
	int   angles[3];
	float root[3];              // the pose: where the first bone is, and how each bone is turned (0x10000 a turn)
	int   bones;
	short rotation[48][3];
	float move[3];              // the body's move of a 60 Hz frame
	int   contact;              // 0: no body to meet; else 1 + the body's kind (1 down, 2 invincible, 3 boosting)
	unsigned stamp;             // (the host's: when it was made)
};
enum { GHOSTS = 28 };
extern "C" int HostInStory(void);   // host/start.cpp
extern "C" void HostNetGhostSend(const NetGhostState * mine);         // this game's player, each tick
extern "C" int  HostNetGhostGet(int index, NetGhostState * theirs);   // another's, as of now; 0: nobody is that one

extern void HostLog(const char * format, ...);
struct Ghost {
	CPlayerHolder * holder;
	CPlayer *       player;      // the stand-in's, once the game has made it
	CActBase *      input;       // its state, likewise
	int             character;
	int             changing;    // ticks the player has asked to be another character
	int             waiting;     // ticks before another try at a slot, after none was free
	Motion *        pose;        // the pose shown: one frame, as many bones as the stand-in's character has
	NetGhostState   state;
	BOOL            plain;       // drawn as a plain model (NetGhostPlainModels), the character's files being read
	Motion *        plainPose;   // the pose of the plain model, made once for its character
};
static Ghost s_ghosts[GHOSTS];

extern "C" int HostRaceState(void);   // host/online.cpp
extern "C" int HostNetEvent(int * mission, float * left, int * racers, int * me);   // host/online.cpp
extern "C" int HostNetEventKind(void);                                              // 0 a race, 1 a Tagger's Tag
// The mission the game is in is the stage of the event this player is in: a race's track, a Tagger's Tag's stage
static BOOL SessionStage() {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	int stage = -1, racers = 0, me = -1;
	float left = 0.0f;
	if (mission == NULL || mission->missionId >> 16 != 9 || HostNetEvent(&stage, &left, &racers, &me) == 0 || me < 0) return FALSE;
	return (int)((mission->missionId & 0xFFFF) % 100) == stage;
}
static CPlayer * PlayerOfState(eACTID stateID) {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(stateID);
	return state ? (CPlayer *)g_lpActMan->GetAction(state->childActID) : NULL;
}

extern "C" int HostNetGhostIsBot(int index);
// The other player in this place who is nearest a point and within a distance of it (bots: of the bots alone), or -1
static int s_place = -1;
static const float HIDDEN = 100000.0f;   // how far under where they stand a spectator is said to be
BOOL NetRaceWatching();                                // Mission/NetRace.cpp: this player is a spectator of an event
BOOL NetRaceWatchView(D3DVECTOR * at, int * angleY);   // and where the player they watch is
int NetGhostNear(const D3DVECTOR * at, float within, BOOL bots) {
	int found = -1;
	float least = within * within;
	for (int i = 0; i < 28 && s_place >= 0; i++) {
		NetGhostState other;
		if (!HostNetGhostGet(i, &other) || other.place != s_place || (bots && !HostNetGhostIsBot(i)) || other.position[1] < -HIDDEN / 2) continue;
		float dx = other.position[0] - at->x, dy = other.position[1] - at->y, dz = other.position[2] - at->z, d = dx * dx + dy * dy + dz * dz;
		if (d < least) least = d, found = i;
	}
	return found;
}

// Where another player of this place is, as their game last said: for the pause screen's map (Menu/PauseMapItems.cpp).
// FALSE: nobody is that one, or they are elsewhere
BOOL NetGhostWhere(int index, D3DVECTOR * at) {
	NetGhostState other;
	if (!HostInStory() || s_place < 0 || index < 0 || index >= GHOSTS || !HostNetGhostGet(index, &other) || other.place != s_place) return FALSE;
	if (other.position[1] < -HIDDEN / 2) return FALSE;   // (a spectator)
	if (HostNetGhostIsBot(index)) return FALSE;           // (the map has the players, not the bots)
	at->x = other.position[0], at->y = other.position[1], at->z = other.position[2];
	return TRUE;
}

// Where another player of this place is shown, and which way they face: for a spectator's camera (Mission/NetRace.cpp)
BOOL NetGhostPlace(int index, D3DVECTOR * at, int * angleY) {
	NetGhostState other;
	if (index < 0 || index >= GHOSTS || s_place < 0 || !HostNetGhostGet(index, &other) || other.place != s_place) return FALSE;
	at->x = other.position[0], at->y = other.position[1], at->z = other.position[2];
	if (s_ghosts[index].player != NULL) *at = s_ghosts[index].player->position;   // (as it is drawn)
	*angleY = other.angles[1];
	return TRUE;
}

BOOL NetGhostIs(const CPlayer * player) {
	for (int i = 0; i < GHOSTS; i++)
		if (s_ghosts[i].player == player) return TRUE;
	return FALSE;
}

extern UINT g_sphereColliderPartIds[12];   // PlayerMethodsTwo.cpp

// This game's player gave the collisions its body (CPlayer::SetupSphereQuery): what the others are told of it
static CPlayer * s_bodyPlayer;
static UINT      s_bodyFrame;
static int       s_bodyKind;
static D3DVECTOR s_bodyMove;

void NetGhostBody(CPlayer * player, int kind) {
	if (player->controllerIndex != 0 || player->colliderSphere1->partCnt == 0) return;
	s_bodyPlayer = player;
	s_bodyFrame = player->frameCounter;
	s_bodyKind = kind;
	s_bodyMove = player->colliderSphere1->parts[0].offset;
}

// Whether another player's body does not lift this one (CPlayer::TakeStageContact). In a versus game a push is sideways
// or up, never down, and only the upper of two gets the upward one. Here each game pushes its own player alone, out of
// where the other was a moment ago: two of them one over the other were each lifted in turn, and climbed into the sky.
BOOL NetGhostNoLift(const CPlayer * player) {
	if (player->controllerIndex != 0) return FALSE;
	for (int i = 0; i < GHOSTS; i++)
		if (s_ghosts[i].player != NULL) return TRUE;
	return FALSE;
}

// This game's player rammed the other player of that controller number with a boost dash (CPlayer::TakeStageContact):
// their game is told, where they go down
extern "C" void HostNetItemAt(int kind, const float at[3], int ghost);
double HostGameSeconds();   // host/device.cpp
void NetGhostRammed(int controller) {
	for (int i = 0; i < GHOSTS; i++) {
		Ghost & g = s_ghosts[i];
		if (g.player == NULL || (int)(g.player->controllerIndex & 0xFF) != (controller & 0xFF)) continue;
		static double told[GHOSTS];
		if (HostGameSeconds() - told[i] < 1.0) return;
		told[i] = HostGameSeconds();
		HostNetItemAt(6, &g.player->position.x, i);
		HostLog("this player rammed the player of stand-in %d", i);
		return;
	}
}

BOOL NetRaceApart();   // Mission/NetRace.cpp: on a race's line and just after, when nobody meets another's body

// The stand-in's first half of a tick, in place of CPlayer::Exec0Default: its body among the collisions, where it was
// last put. Its point is none a player locks on to
void NetGhostMeet(CPlayer * player) {
	for (int i = 0; i < GHOSTS; i++) {
		Ghost & g = s_ghosts[i];
		if (g.player != player) continue;
		CPlayer * me = PlayerOfState(eACTID_SOMEPLAYERSTATE_MIN);
		RegisteredPoint * point = g_pointRegistry.FindPoint(player->ownLockOnPoint);
		// (a bot has no body for a player to meet, in the world or in a race: it is not pushed, and pushes nobody)
		BOOL body = me != NULL && g.state.contact >= 1 && g.state.contact <= 4 && !NetRaceApart() && !HostNetGhostIsBot(i);
		if (point != NULL) point->enabled = FALSE;
		if (!body) return;
		UINT id = ((me->team << 8 | (player->controllerIndex & 0xFF)) << 16) | (UINT)(g.state.contact - 1) << 8;
		player->sphereQuery.mask1 = 1;
		player->sphereQuery.mask2 = 1;
		for (UINT part = 0; part < player->colliderSphere1->partCnt; part++) {
			player->colliderSphere1->parts[part].type = 0;
			player->colliderSphere1->parts[part].subtype = g_sphereColliderPartIds[part % 12] | id;
		}
		PushMatrix();
		SetTranslateTransformedCoord(&player->position.x);
		RotateX(player->someAngleYZ);
		RotateZ(player->someAngleXY);
		RotateY(player->someAngleXZ);
		g_collisionManager.setupSphereCollider(player->colliderSphere1, player->colliderSphereTemplate);
		// the move its own game gave, not the stand-in's between two ticks here
		for (UINT part = 0; part < player->colliderSphere1->partCnt; part++) {
			player->colliderSphere1->parts[part].offset.x = g.state.move[0];
			player->colliderSphere1->parts[part].offset.y = g.state.move[1];
			player->colliderSphere1->parts[part].offset.z = g.state.move[2];
		}
		g_collisionManager.addColliderSphereQuery(&player->sphereQuery);
		PopMatrix();
		return;
	}
}

// The pose another game sent, bone by bone, into a pose of this game's own of the character's size
static void FillPose(Motion * pose, const NetGhostState & state) {
	int bones = state.bones < (int)pose->bones ? state.bones : (int)pose->bones;
	if (bones > 48) bones = 48;
	for (int b = 0; b < bones; b++) {
		AngleTriple * rotation = pose->keys[b].arrays.rotation;
		rotation->x = state.rotation[b][0];
		rotation->y = state.rotation[b][1];
		rotation->z = state.rotation[b][2];
	}
	if (bones > 0) {
		D3DVECTOR * root = pose->keys[0].arrays.translation;
		root->x = state.root[0];
		root->y = state.root[1];
		root->z = state.root[2];
	}
}

// The pose of one who sent none (a bot that stands, tools/netbots.cpp --crowd): the character's own dance, the one of a
// player who has stood a long time (state 3, animation 0xDA), round and round at its 30 frames a second, each from its
// own frame. FALSE if the character has none
static BOOL DancePose(ProgressMesh * meshes, Motion * pose, Motion * dance, int i) {
	if (dance == NULL || dance->frames < 2) return FALSE;
	PoseTreeAtTime(meshes, pose, 0, dance, (float)fmod(GetTickCount() * 0.03 + i * 37.0, (double)(dance->frames - 1)));
	return TRUE;
}

// The stand-in's tick, in place of CPlayer::Exec1Default
void NetGhostPose(CPlayer * player) {
	for (int i = 0; i < GHOSTS; i++) {
		Ghost & g = s_ghosts[i];
		if (g.player != player) continue;
		PlayerTickBegin();
		PlayerTickOf(player)->tickFrom = player->position;
		player->position.x = g.state.position[0];
		player->position.y = g.state.position[1];
		player->position.z = g.state.position[2];
		for (int a = 0; a < 3; a++) {
			(&player->angleX)[a] = g.state.angles[a];
			(&player->someAngleYZ)[a] = g.state.angles[a];
		}
		player->speedForwards = 0.0f;
		player->animationSpeed = 1.0f;
		if (g.pose == NULL && player->pose != NULL) {
			// the stand-in's own pose to start from: its bones' places and sizes stay as its character has them
			g.pose = NewAnimation(player->pose, 1);
			if (g.pose != NULL) PoseTreeAtTime(player->currentPlayerFiles[0]->meshes, g.pose, 0, player->pose, 0.0f);
		}
		if (g.pose != NULL) {
			if (g.state.bones > 0 || !DancePose(player->currentPlayerFiles[0]->meshes, g.pose, player->animationFiles[g_playerAnimEntries[0xDA].fileIndex], i))
				FillPose(g.pose, g.state);
			player->SetEventPose(g.pose, 0.0f, 0.0f);
			player->requestedAnimation = player->eventAnimation;
			player->UpdatePose();
		}
		player->Blink();
		if (g_tick60) {
			player->lastPosition = player->position;
			player->frameCounter++;
		}
		return;
	}
}

// The player's name over the stand-in, in their gang's colour, drawn from its draw list (CPlayer::DrawListDefault, pass 5) in the view of this
// game's player's camera: the matrix on the stack is the camera's then, so a point above the stand-in's head is put in
// the camera's space and projected to the 640x480 picture as the lens flare projects the sun (CLensFlare). The text is
// handed to the text renderer, which draws it with the HUD over the scene. It is seen through walls, which is how a
// player finds the others, and it fades out with the distance.
extern "C" int HostNetGhostName(int index, char * text, int size);   // host/online.cpp
extern "C" int HostNetGhostIsBot(int index);
extern "C" int HostNetGhostGang(int index);
extern "C" int HostNetReputation(int index);
extern "C" unsigned HostGangColour(int gang);
extern "C" unsigned HostNetGhostColour(int index);   // the colour of their name: their own, or their gang's
// A skater is about 17 units tall, and a jump moves the player's position itself (the pose's root stays at 0), so a
// height above the position follows them into the air.
static const float NAME_HEIGHT = 20.0f;                   // above the stand-in's feet: just over the head
static const float NAME_NEAR = 350.0f, NAME_FAR = 700.0f;  // full to NAME_NEAR away, gone at NAME_FAR
static const float NAME_SCALE = 0.5f;

extern "C" int HostNamesHidden(void);   // host/input.cpp: H
BOOL NetSessionActive();                     // below
extern "C" int HostNetGhostCash(int index);       // host/online.cpp
static void Nameplate(int i, const D3DVECTOR & position) {
	if (HostNamesHidden()) return;
	char name[32];
	if (!HostNetGhostName(i, name, sizeof name)) return;
	D3DVECTOR head = position, view;
	head.y += NAME_HEIGHT;
	TransformVertex(&view.x, &head.x);
	if (view.z < 1.0f || view.z > NAME_FAR) return;
	float alpha = view.z <= NAME_NEAR ? 1.0f : (NAME_FAR - view.z) / (NAME_FAR - NAME_NEAR);
	float screen[2];
	g_pMGameGLInterface->projectHomogeneous(screen, &view);
	float x = screen[0] - TextStringWidth(NAME_SCALE, name) * 0.5f, y = screen[1] - 16.0f;
	DWORD a = (DWORD)(alpha * 255.0f);
	drawText(x + 1.0f, y + 1.0f, 1.1f, (a * 0xA0 / 255) << 24, NAME_SCALE, NAME_SCALE, name);   // its shadow
	drawText(x, y, 1.1f, a << 24 | HostNetGhostColour(i), NAME_SCALE, NAME_SCALE, name);
	// their reputation over the name, the number alone, and their cash beside it (a bot has neither): in the world,
	// not in an event, where the name is all
	if (NetSessionActive()) return;
	int reputation = HostNetReputation(i), cash = HostNetGhostCash(i);
	if (reputation < 0) return;
	char number[40];
	if (cash >= 0) sprintf(number, "%d   $$%d", reputation, cash);   // ("$$": a dollar sign, '$' beginning a code of the game's text)
	else sprintf(number, "%d", reputation);
	x = screen[0] - TextStringWidth(NAME_SCALE, number) * 0.5f, y -= 13.0f;
	drawText(x + 1.0f, y + 1.0f, 1.1f, (a * 0xA0 / 255) << 24, NAME_SCALE, NAME_SCALE, number);
	drawText(x, y, 1.1f, a << 24 | 0xFFFFFF, NAME_SCALE, NAME_SCALE, number);
}

// Another player's name over their dot on the pause screen's map (Menu/PauseMapItems.cpp), which is at the origin
// of the matrix that is set: in their gang's colour, as over their head
void NetGhostMapName(int i) {
	char name[32];
	if (!HostNetGhostName(i, name, sizeof name)) return;
	float zero[3] = { 0.0f, 0.0f, 0.0f }, screen[2];
	D3DVECTOR view;
	TransformVertex(&view.x, zero);
	g_pMGameGLInterface->projectHomogeneous(screen, &view);
	float x = screen[0] - TextStringWidth(NAME_SCALE, name) * 0.5f, y = screen[1] - 22.0f;
	drawText(x + 1.0f, y + 1.0f, 1.1f, 0xA0000000, NAME_SCALE, NAME_SCALE, name);
	drawText(x, y, 1.1f, 0xFF000000 | HostNetGhostColour(i), NAME_SCALE, NAME_SCALE, name);
}

// How many players of the online world are in a stage, on the pause screen's map of the whole city (Menu/CPinPanel.cpp):
// the number, on a disc inside the stage's own piece of the map. CITY_SPOTS has each piece's place for it on the 640x480
// picture, where the map always is: the roomiest one clear of the piece's border, its name and the lines between the
// stages, which are all further from it than the disc's CITY_DISC (9.5 at the least). The pieces are by the places they
// are drawn from (netwire.h's CityPiece): the first 14, and the Garage's, the 23rd.
extern "C" int HostNetCityPlayers(int piece);   // host/online.cpp
void FlatShapes();                              // Event/ActMan.cpp
void FlatArc(float x, float y, float inner, float outer, float from, float to, D3DCOLOR colour);
static const float CITY_DISC = 8.5f, CITY_SCALE = 0.5f;
static const float CITY_SPOTS[14][2] = {
	{ 239.0f, 163.5f }, { 333.0f, 140.5f }, { 418.0f, 153.0f }, { 151.5f, 135.0f }, { 190.0f, 181.0f },
	{ 120.0f, 277.0f }, { 122.5f, 310.5f }, { 117.5f, 381.5f }, { 118.0f, 210.0f }, { 442.0f, 258.0f },
	{ 423.0f, 371.5f }, { 469.5f, 207.0f }, { 296.5f, 361.5f }, { 468.0f, 280.0f } };
static const float CITY_GARAGE[2] = { 291.0f, 270.0f };

void NetGhostCityCounts() {
	for (int piece = 0; piece < 23; piece++) {
		const float * spot = piece < 14 ? CITY_SPOTS[piece] : piece == 22 ? CITY_GARAGE : NULL;
		int count = spot != NULL ? HostNetCityPlayers(piece) : 0;
		if (count == 0) continue;
		char number[16];
		sprintf(number, "%d", count);
		FlatShapes();
		DWORD depth = D3D__RenderState[D3DRS_ZWRITEENABLE];
		g_pMGameGLInterface->SetDepthWriteEnable(FALSE);   // (the number, which is drawn after it, is over it)
		FlatArc(spot[0], spot[1], 0.0f, CITY_DISC, 0.0f, 1.0f, 0xFF003038);
		g_pMGameGLInterface->SetDepthWriteEnable(depth);
		drawText(spot[0] - TextStringWidth(CITY_SCALE, number) * 0.5f, spot[1] - 6.0f, 1.1f, 0xFFFFFFFF, CITY_SCALE, CITY_SCALE, number);
	}
}

void NetGhostNameplate(CPlayer * player) {
	CPlayer * me = PlayerOfState(eACTID_SOMEPLAYERSTATE_MIN);
	if (me == NULL || g_lpActMan->m_CurrentDrawActID != me->cameraActID) return;
	for (int i = 0; i < GHOSTS; i++)
		if (s_ghosts[i].player == player) {
			Nameplate(i, player->position);
			return;
		}
}

// The players shown as plain models: one, player or bot, for whom the game had no slot left. Each is the character's
// models (the files NetGhostsTick has read) in the pose its game sent, put where it is, and no more: no collision, no
// lock-on point, no hair or cloth. They are drawn from this game's own player's draw list (CPlayer::DrawListDefault,
// pass 5, which is always there in play), in the view of its camera, the way CPlayer::DrawPlayer draws a player's body
// and its three part models (the skates), without the fade by the camera's distance.
void NetGhostPlainModels(CPlayer * player) {
	if (player != PlayerOfState(eACTID_SOMEPLAYERSTATE_MIN) || g_lpActMan->m_CurrentDrawActID != player->cameraActID) return;
	for (int i = 0; i < GHOSTS; i++) {
		Ghost & g = s_ghosts[i];
		if (!g.plain || g.holder) continue;
		PlayerModel * body = (PlayerModel *)FileGet(eFILETYPE_PLAYER, g.character, 0, 0);
		if (body == NULL) continue;
		if (g.plainPose == NULL) {
			// a pose of the character's own size, from the animation the skating states start from
			Motion * base = (Motion *)FileGet(eFILETYPE_PLAYER, g.character, 4, g_playerAnimEntries[0xD8].fileIndex);
			if (base == NULL) base = (Motion *)FileGet(eFILETYPE_PLAYER, g.character, 4, g_playerAnimEntries[0xDA].fileIndex);
			if (base == NULL) continue;
			g.plainPose = NewAnimation(base, 1);
			if (g.plainPose == NULL) continue;
			PoseTreeAtTime(body->meshes, g.plainPose, 0, base, 0.0f);
		}
		if (g.state.bones > 0 || !DancePose(body->meshes, g.plainPose, (Motion *)FileGet(eFILETYPE_PLAYER, g.character, 4, g_playerAnimEntries[0xDA].fileIndex), i))
			FillPose(g.plainPose, g.state);
		PushMatrix();
		SetTranslateTransformedCoord(g.state.position);
		RotateX(g.state.angles[0]);
		RotateZ(g.state.angles[2]);
		RotateY(g.state.angles[1] + 0x8000);
		body->Animate(g.plainPose, 0.0f);
		if (body->IsVisible()) {
			body->alphaOverride = 1.0f;
			body->shaderValues[0] = 0.0f;
			body->shaderValues[1] = 0.0f;
			body->shaderValues[2] = 1.75f;
			body->shaderValues[3] = 1.75f;
			body->stage1AlphaOffset = player->regionValue;
			body->Draw(g.plainPose, 0.0f);
			static const UINT parts[3] = { 1, 5, 9 };   // (CPlayer::partModels)
			for (int k = 0; k < 3; k++) {
				PlayerModel * part = (PlayerModel *)FileGet(eFILETYPE_PLAYER, g.character, 0, parts[k]);
				if (part == NULL) continue;
				part->alphaOverride = 1.0f;
				part->shaderValues[0] = 0.0f;
				part->shaderValues[1] = 0.0f;
				part->shaderValues[2] = 1.75f;
				part->shaderValues[3] = 1.75f;
				part->stage1AlphaOffset = player->regionValue;
				part->DrawAt(body);
			}
		}
		PopMatrix();
		D3DVECTOR at;
		at.x = g.state.position[0];
		at.y = g.state.position[1];
		at.z = g.state.position[2];
		Nameplate(i, at);
	}
}

// Whether the stand-in is still the game's. The game makes its state from the slot's record on its next frame and
// empties the slot; a mission that ends takes its players with it, and the next may make its own in their place.
#include "../Stage/CSysTagManager.hpp"
#include "../Stage/CSysBoxRegionManager.hpp"
static BOOL Alive(Ghost & g) {
	UINT slot = (UINT)g.holder->stateID - eACTID_SOMEPLAYERSTATE_MIN;
	CActBase * state = g_lpActMan->GetAction(g.holder->stateID);
	if (g.input == NULL) {
		if (state != NULL) {
			g.input = state;
			return TRUE;
		}
		return g_lpActMan->GetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER)) == g.holder->record;
	}
	return state == g.input;
}

static void ClearPlain(Ghost & g) {
	g.plain = FALSE;
	if (g.plainPose != NULL) operator delete(g.plainPose);
	g.plainPose = NULL;
}

static void Remove(Ghost & g) {
	if (!Alive(g)) g.holder->stateID = eACTID_NOTINDEXED;   // nothing of the game's to delete
	else if (g.input == NULL) {
		// Not yet taken: the slot still holds the record, which is freed below. Left there, the slot was never free
		// again (until none was, and every player after was made and thrown away each tick), and the game took
		// its freed record later for a player of its own.
		UINT slot = (UINT)g.holder->stateID - eACTID_SOMEPLAYERSTATE_MIN;
		g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), 0);
		g.holder->stateID = eACTID_NOTINDEXED;
	}
	delete g.holder;
	g.holder = NULL;
	g.player = NULL;
	g.input = NULL;
	if (g.pose != NULL) operator delete(g.pose);
	g.pose = NULL;
}

// A player that a test puts somewhere (a flow's "place", a racer that went nowhere) is not left in the air there: they
// are put on the floor under the point, or where there is none under it on the nearest point of a rail. The stage is
// asked one tick and has answered two ticks on (the game's own queries: CSysColiManager), and the player is moved then.
#include "../Event/PlayerCamera.hpp"
static struct Settle { CPlayer * who; D3DVECTOR at; int age; BOOL camera; CollisionQuery query; } s_settle[12];
void NetSettle(CPlayer * player, const D3DVECTOR & at, BOOL camera) {
	Settle * to = NULL;
	for (Settle & one : s_settle)
		if (one.who == player || (to == NULL && one.who == NULL)) to = &one;
	if (to == NULL) return;
	memset(to, 0, sizeof *to);
	to->who = player, to->at = at, to->camera = camera;
}
// (as a tick begins, with the game's own queries: they are answered between its two halves, and read at its end)
void NetSettleAsk() {
	for (Settle & one : s_settle) {
		if (one.who == NULL) continue;
		one.query.bounds.min.x = one.at.x - 250.0f, one.query.bounds.min.y = one.at.y - 1500.0f, one.query.bounds.min.z = one.at.z - 250.0f;
		one.query.bounds.max.x = one.at.x + 250.0f, one.query.bounds.max.y = one.at.y + 10.0f, one.query.bounds.max.z = one.at.z + 250.0f;
		one.query.mask = 0x73F7;
		g_collisionManager.addQuery(&one.query, -1);
		one.age = 1;
	}
}
static void NetSettleTick() {
	for (Settle & one : s_settle) {
		if (one.who == NULL || one.age == 0) continue;
		BOOL there = FALSE;
		for (int i = 0; i < 16; i++) there |= g_lpActMan->GetAction((eACTID)(eACTID_PLAYER_MIN + i)) == one.who;
		if (!there) { one.who = NULL; continue; }
		D3DVECTOR from = { one.at.x, one.at.y + 3.0f, one.at.z }, down = { one.at.x, one.at.y - 1500.0f, one.at.z }, to = one.at;
		SegmentHits hits;
		const char * on = "nothing under it";
		if (g_collisionManager.TraceSegment(&one.query.results, &from, &down, &hits, 0x73F7, -1)) {
			void * hit;
			if (g_collisionManager.NearestContact(&hits, &hit)) to = ((SegmentObjectHit *)hit)->tri.point;
			else to = ((SegmentStageHit *)hit)->point;
			on = "the floor";
		} else {
			float best = 1e30f;
			for (UINT r = 0; r < one.query.results.stageGrindPathResultCnt; r++) {
				GrindPath * rail = one.query.results.stageGrindPathResults[r];
				for (UINT k = 0; rail != NULL && !(rail->flags & 2) && k < rail->nodeCnt; k++) {
					const D3DVECTOR & p = rail->nodes[k].pos;
					float dx = p.x - one.at.x, dy = p.y - one.at.y, dz = p.z - one.at.z, d = dx * dx + dy * dy + dz * dz;
					if (d < best) best = d, to = p, on = "a rail";
				}
			}
		}
		CPlayer * p = one.who;
		HostLog("settle: %.0f %.0f %.0f is %.0f %.0f %.0f, on %s (%u triangles, %u rails there)", one.at.x, one.at.y, one.at.z, to.x, to.y, to.z, on, one.query.results.stageResultCnt, one.query.results.stageGrindPathResultCnt);
		for (int n = 0; n < 5; n++) {
			p->bodyPoints[n].x += to.x - p->position.x;
			p->bodyPoints[n].y += to.y - p->position.y;
			p->bodyPoints[n].z += to.z - p->position.z;
		}
		p->position = p->lastPosition = to;
		p->speedForwards = 0.0f;
		if (one.camera)
			if (PlayerCamera * camera = (PlayerCamera *)g_lpActMan->GetAction(p->cameraActID)) {
				camera->PlaceBehindPlayer(&camera->pos, &camera->target);
				camera->hasKeptYaw = 0;
			}
		one.who = NULL;
	}
}
extern "C" void HostPlayerSettle(void * player, const float * at) {
	D3DVECTOR to = { at[0], at[1], at[2] };
	NetSettle((CPlayer *)player, to, TRUE);
}

BOOL NetSessionActive();             // below
CPlayer * NetSessionMinePlayer();
void NetGhostsTick() {
	NetSettleTick();
	NetGhostState mine;
	memset(&mine, 0, sizeof mine);
	mine.place = -1;
	CActBase * mission = g_lpActMan->GetAction(eACTID_MISSIONMANAGER);
	// (a story's game only: the title plays a demo behind its menu, and a joiner is put where the host says it is)
	CMission * running = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	CPlayer * me = mission && running && HostInStory() ? PlayerOfState(eACTID_SOMEPLAYERSTATE_MIN) : NULL;
	if (me != NULL && NetSessionActive() && NetSessionMinePlayer() != NULL) me = NetSessionMinePlayer();   // (a session's: this machine's racer)
	if (me) {
		// The mission that is running, not the game's globals of it: a game that began by choosing a character
		// (mission 97) keeps that number there whatever stage it went on to. A chapter's Garage is one place:
		// mission 0, and 94, 95 and 97 for a game that began or came back there. Its last two digits are the
		// mission: a stage entered from another has the chapter's digit above them (920 for mission 20 of chapter 9),
		// which the game drops where it names the mission's file (FileManager's mssn%1d%1d%1d%1d).
		DWORD number = running->idDigits34 % 100;
		if (number == 94 || number == 95 || number == 97) number = 0;
		mine.place = (int)(running->chapter * 1000 + number);
		mine.character = (int)g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1);
		mine.position[0] = me->position.x;
		mine.position[1] = me->position.y;
		mine.position[2] = me->position.z;
		for (int a = 0; a < 3; a++) mine.angles[a] = (&me->angleX)[a];
		// (a body put somewhere, as a new one is on its first frame, "moved" from nowhere: that is no move, and the
		// server would take none of the state with it)
		BOOL moved = fabsf(s_bodyMove.x) < 100.0f && fabsf(s_bodyMove.y) < 100.0f && fabsf(s_bodyMove.z) < 100.0f;
		if (me == s_bodyPlayer && me->frameCounter - s_bodyFrame <= 1 && moved) {
			mine.contact = 1 + s_bodyKind;
			mine.move[0] = s_bodyMove.x;
			mine.move[1] = s_bodyMove.y;
			mine.move[2] = s_bodyMove.z;
		}
		Motion * pose = me->pose;
		if (pose != NULL && pose->frames > 0) {
			mine.bones = pose->bones < 48 ? pose->bones : 48;
			for (int b = 0; b < mine.bones; b++) {
				AngleTriple * rotation = pose->keys[b].arrays.rotation;
				mine.rotation[b][0] = rotation->x;
				mine.rotation[b][1] = rotation->y;
				mine.rotation[b][2] = rotation->z;
			}
			if (mine.bones > 0) {
				D3DVECTOR * root = pose->keys[0].arrays.translation;
				mine.root[0] = root->x;
				mine.root[1] = root->y;
				mine.root[2] = root->z;
			}
		}
	}
	// (a spectator is in the event's place, to be told of it, and nowhere anyone sees: far under the stage. And the
	// players nearest the one they watch are the ones shown whole)
	if (NetRaceWatching()) {
		NetGhostState hidden = mine;
		hidden.position[1] -= HIDDEN;
		hidden.contact = 0;
		HostNetGhostSend(&hidden);
		D3DVECTOR at;
		int angle;
		if (NetRaceWatchView(&at, &angle)) mine.position[0] = at.x, mine.position[1] = at.y, mine.position[2] = at.z;
	} else HostNetGhostSend(&mine);
	static const char * heights = getenv("JSRF_TEST_HEIGHT");   // (a test: how high this player is, each second)
	if (heights && me && me->frameCounter % 17 == 0 && g_tick60) HostLog("test: height %.1f", me->position.y);

	// The players who may take a slot of the game's are taken nearest first, so that when slots are short it is the
	// far ones who are drawn as plain models
	s_place = me ? mine.place : -1;
	int order[GHOSTS];
	float distance[GHOSTS];
	for (int i = 0; i < GHOSTS; i++) {
		NetGhostState other;
		distance[i] = 1e30f;
		if (me && HostNetGhostGet(i, &other)) {
			float dx = other.position[0] - mine.position[0], dy = other.position[1] - mine.position[1], dz = other.position[2] - mine.position[2];
			distance[i] = dx * dx + dy * dy + dz * dz;
		}
		int at = i;
		for (; at > 0 && distance[order[at - 1]] > distance[i]; at--) order[at] = order[at - 1];
		order[at] = i;
	}
	for (int n = 0; n < GHOSTS; n++) {
		int i = order[n];
		Ghost & g = s_ghosts[i];
		NetGhostState theirs;
		if (g.holder && !Alive(g)) Remove(g);
		BOOL here = me && HostNetGhostGet(i, &theirs) && theirs.place == mine.place && theirs.position[1] > -HIDDEN / 2;   // (not a spectator)
		if (HostRaceState() == 2 && SessionStage()) here = FALSE;   // (a race session: the racers are players of this game's own, and no stand-in has a place of theirs)
		BOOL bot = here && HostNetGhostIsBot(i);
		// another character at most every few seconds: each change reads files and makes a player
		if (g.holder && here && !bot && g.character != theirs.character && ++g.changing < 600) theirs.character = g.character;
		if (g.holder && (!here || g.character != theirs.character)) Remove(g);
		if (g.plain && (!here || g.character != theirs.character)) ClearPlain(g);
		if (!here) continue;
		g.state = theirs;
		if (!g.holder) {
			// the character's files, read as a mission reads those of its own characters
			if (!FileCheck(eFILETYPE_PLAYER, theirs.character)) {
				if (!IsReadPending()) FileQueue(eFILETYPE_PLAYER, theirs.character);
				continue;
			}
			// not before the roster says who they are, and so whether they are a bot
			char name[32];
			if (!HostNetGhostName(i, name, sizeof name)) continue;
			if (g.waiting > 0) {   // no slot was free: a plain model, and another try a little later
				g.waiting--;
				if (!g.plain) {
					g.plain = TRUE;
					g.character = theirs.character;
				}
				continue;
			}
			D3DVECTOR position;
			position.x = theirs.position[0];
			position.y = theirs.position[1];
			position.z = theirs.position[2];
			g.holder = new CPlayerHolder(theirs.character, &position, theirs.angles, 0);
			g.character = theirs.character;
			g.changing = 0;
			if (g.holder->stateID == eACTID_NOTINDEXED) {   // no slot free
				delete g.holder;
				g.holder = NULL;
				g.waiting = 240;
				g.plain = TRUE;
				continue;
			}
			ClearPlain(g);
			g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_CONTROLLER_BASE + 0x80 + ((UINT)g.holder->stateID - eACTID_SOMEPLAYERSTATE_MIN)), 0);   // (no tag on its back)
			HostLog("a player is shown here as character %d", theirs.character);
		}
		g.player = g.input ? PlayerOfState(g.holder->stateID) : NULL;
	}
}

// ---- the racers of a race session (below) ----
// Players of the game's own, made as its missions make the one a versus race is run against: a record and the words of
// a free place, of which CPlayerSlots makes a CPlayerInput and its CPlayer
enum { RIVALS = 28 };   // every place the game has for a player beside its own four
extern "C" int  HostNetEventLaps(void);
static struct Rival {
	eACTID state; CMission * mission; SomePerPlayerObjMember record;
} s_rivals[RIVALS];


// ---- a race session (host/netwire.h, host/online.cpp) ----
// A race of the world as one game in every racer's machine. The racers are the game's players of its first four
// places, as a versus game's are, racer N in place N on every machine, each given the same input in the same tick
// (Input/CPlayerInput.cpp's state 14). This machine's racer alone has a pad, and so the screen, whole, and the HUD.
//
// The racers are known as the count begins, when the game is in the track already. It reads their characters'
// files, then goes to the track anew (the travel over again, with everything read): the mission as it begins is the
// same on every machine, with the racers in it from its spawn of its player (NetSessionSpawn), and the session's tick 0
// is the tick after its first.
extern "C" unsigned HostStateHash(unsigned * parts);   // Player/CPlayer.cpp
extern "C" int  HostRaceState(void);
extern "C" int  HostRaceRacers(void);
extern "C" int  HostRaceMine(void);
extern "C" int  HostRaceCharacter(int racer);
extern "C" void HostRaceArm(void);
extern "C" int  HostRaceTick(void);
extern "C" int  HostRaceRate(void);   // the session's ticks a second
extern "C" int  HostRaceGo(void);
extern "C" int  HostRaceId(void);
extern "C" void HostRaceTagged(int racer, float sprayed, float most);   // this machine's racer sprayed that one's back
extern "C" void HostRaceSafe(int safe);
extern "C" int  HostRaceReplaying(void);
extern "C" int  HostRaceLogs(void);
extern "C" void HostRaceLog(const char * line);
extern "C" void HostNetEventRun(int lap, int section, unsigned time);
BOOL NetSessionActive();
static struct { int id; CMission * asked, * made; unsigned time; int done[RIVALS]; } s_session = { -1 };   // (done: the tick each racer finished at, 0 not yet)

// The mission is the one the game came to for the session: its players are the racers (NetSessionSpawn)
static struct { CMission * mission; int id; } s_spawned;
static BOOL SessionMission() {
	return HostRaceState() == 2 && SessionStage() && s_spawned.mission == (CMission *)g_lpActMan->GetAction(eACTID_MISSION)
	    && s_spawned.id == HostRaceId();
}
BOOL NetSessionShown() { return HostRaceState() == 2 && SessionStage() && s_session.id == HostRaceId() && s_session.made == (CMission *)g_lpActMan->GetAction(eACTID_MISSION); }
// This machine's racer's time once it is done, in milliseconds: 0 until then
unsigned NetSessionTime() { return s_session.time; }
BOOL NetSessionActive() {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	return mission != NULL && s_session.made == mission && s_session.id == HostRaceId() && SessionMission();
}
// The player is one of the session's racers: the same in every machine's game, whichever has its camera
BOOL NetSessionPlayer(const CPlayer * player) {
	if (!NetSessionActive()) return FALSE;
	for (int i = 0; i < RIVALS; i++) {
		if (s_rivals[i].state == eACTID_NOTINDEXED || s_rivals[i].state == 0 || s_rivals[i].record.state != 14) continue;
		CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction(s_rivals[i].state);
		if (input != NULL && g_lpActMan->GetAction(input->childActID) == (CActBase *)player) return TRUE;
	}
	return FALSE;
}
// (while the session is on: its racers' records stay after it, and the world's player is made in the slot of the one who
// was racer 0, whose input then took the pads of a session that was no more, nothing pressed, every tick)
int NetSessionRacer(const CPlayerInput * input) {
	if (!NetSessionActive()) return -1;
	for (int i = 0; i < RIVALS; i++)
		if (s_rivals[i].state != eACTID_NOTINDEXED && s_rivals[i].state != 0 && s_rivals[i].record.state == 14
		    && g_lpActMan->GetAction(s_rivals[i].state) == (CActBase *)input) return i;
	return -1;
}
int NetSessionMine() { return NetSessionActive() ? HostRaceMine() : -1; }
// This machine's racer of the session, or NULL
CPlayer * NetSessionMinePlayer() {
	int i = NetSessionMine();
	if (i < 0 || i >= RIVALS || s_rivals[i].state == eACTID_NOTINDEXED || s_rivals[i].state == 0) return NULL;
	CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction(s_rivals[i].state);
	return input != NULL ? (CPlayer *)g_lpActMan->GetAction(input->childActID) : NULL;
}
// A Tagger's Tag: what this machine's racer's back still takes, as the game has it (what the others see on that back),
// from 1 to 0, 0 once it is out. FALSE: this machine has no racer with a back. (The server's count, which says who is
// out, comes after the time the spray takes to be settled, told and passed on: the bar of it lagged, and a player went
// out with half of it left)
BOOL NetSessionMineBack(float * part) {
	CPlayer * me = NetSessionMinePlayer();
	int mine = NetSessionMine();
	if (me == NULL || mine < 0 || !me->hasBackTag) return FALSE;
	CSysTagManagerChild * tag = g_lpTagManager.FindTag(me->backTagId);
	if (tag == NULL || !(tag->maxStamina > 0.0f)) return FALSE;
	float left = s_session.done[mine] != 0 ? 0.0f : tag->stamina / tag->maxStamina;
	*part = left < 0.0f ? 0.0f : left > 1.0f ? 1.0f : left;
	return TRUE;
}
extern "C" int HostRaceGhost(int racer);   // host/online.cpp
// Another racer's name over them, in the view of this machine's racer's camera (CPlayer::DrawListDefault)
void NetSessionNameplate(CPlayer * player) {
	CPlayer * me = NetSessionMinePlayer();
	if (me == NULL || player == me || g_lpActMan->m_CurrentDrawActID != me->cameraActID) return;
	for (int i = 0; i < HostRaceRacers() && i < RIVALS; i++)
		if (s_rivals[i].state != eACTID_NOTINDEXED && s_rivals[i].state != 0 && PlayerOfState(s_rivals[i].state) == player) {
			int ghost = HostRaceGhost(i);
			if (ghost >= 0) Nameplate(ghost, player->position);
			return;
		}
}
// Racer i's place in the session: as it begins, on the track's places to start (four of them), or in a Tagger's Tag on a
// ring about the stage's first place, facing out; and the game's globals of its place, which is i. The same in every
// machine's game, but the pad, which this machine's racer alone has
static void RacerPlace(int i, int n, const Coordinates * coords, UINT count) {
	Rival & rival = s_rivals[i];
	UINT places = count < 4 ? count : 4;
	const Coordinates & place = coords[(UINT)i % places];
	memset(&rival.record, 0, sizeof rival.record);
	rival.record.state = 14;
	rival.record.startPosMaybe = place.startPos;
	rival.record.startAngleX = (DWORD)place.startAngles[0];
	rival.record.startAngleMaybe = (DWORD)place.startAngles[1];
	rival.record.startAngleZ = (DWORD)place.startAngles[2];
	if (HostNetEventKind() == 1) {   // (with the versus game's tag on their back)
		const Coordinates & first = coords[0];
		int turn = i * 65536 / (n > 2 ? n : 2);
		float radius = 5.0f + 1.5f * (float)n, angle = (float)turn * 3.14159265f / 32768.0f;
		rival.record.startPosMaybe = first.startPos;
		rival.record.startPosMaybe.x += sinf(angle) * radius;
		rival.record.startPosMaybe.z += cosf(angle) * radius;
		rival.record.startAngleMaybe = (DWORD)turn;
		// JSRF_TEST_TAG_LINE=d (a test, in every game of it alike): in a line, each d behind the next one's back
		static const char * line = getenv("JSRF_TEST_TAG_LINE");
		if (line != NULL) {
			rival.record.startPosMaybe = first.startPos;
			rival.record.startPosMaybe.z += (float)atof(line) * (float)i;
			rival.record.startAngleMaybe = 0;
		}
	}
	UINT slot = (UINT)i;
	g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), (DWORD)HostRaceCharacter(i));
	g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), &rival.record);
	g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), i == HostRaceMine() ? (DWORD)4 : (DWORD)-1);   // (the one with a pad of the first four places has the screen: CPlayerSlots)
	g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE + 0x80), HostNetEventKind() == 1);
	g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_ENDPOS), 0);
	g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xCD), 0);
	g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), (DWORD)(1 + i));   // each a team of its own
	rival.state = (eACTID)(slot + eACTID_SOMEPLAYERSTATE_MIN);
}

// The mission is a race session's track, as it begins: the racers are known
static BOOL SessionTrack(int missionId) {
	int stage = -1, racers = 0, me = -1;
	float left = 0.0f;
	return HostNetEvent(&stage, &left, &racers, &me) != 0 && me >= 0 && missionId >> 16 == 9 && (missionId & 0xFFFF) % 100 == stage
	       && HostRaceState() == 2;
}

// The characters a mission has besides those of its list (CMission::ReadResourceList), at most four: a race session's
// track's racers'
int NetSessionCharacters(int missionId, int * characters) {
	if (!SessionTrack(missionId)) return 0;
	int n = 0;
	for (int i = 0; i < HostRaceRacers() && n < 4; i++)
		if (HostRaceCharacter(i) >= 0) characters[n++] = HostRaceCharacter(i);
	return n;
}

// The mission spawns a player of one of its places (CMission's CMD_SPAWNPLAYER), whose globals it has set. In a race
// session's track the players are the racers instead, all of them as it spawns its own (the first place's); a place
// of its own past the racers' is spawned by nobody
void NetSessionSpawn(CMission * mission, int missionId, int slot, const void * coords, unsigned count) {
	BOOL session = SessionTrack(missionId) && count > 0;
	if (!session) {
		if (slot == 0) s_spawned.mission = NULL;
		return;
	}
	int n = HostRaceRacers();
	if (slot == 0) {
		for (int i = 0; i < RIVALS; i++) s_rivals[i].state = eACTID_NOTINDEXED;
		for (int i = 0; i < n && i < 4; i++) RacerPlace(i, n, (const Coordinates *)coords, count);
		s_spawned.mission = mission, s_spawned.id = HostRaceId();
		HostLog("session: the mission spawns %d racers, this machine's is %d", n, HostRaceMine());
	} else if (slot < n && slot < 4) RacerPlace(slot, n, (const Coordinates *)coords, count);
	else g_lpActMan->SetGlobal((eGLOBAL)((UINT)slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), 0);
}

// Before the game goes to the track of a race it is in (Mission/NetRace.cpp): whether it may. It waits
// until it knows the racers and has read their characters' files, so that it comes to the track once, with all of them
// in it; not more than five seconds (then it goes, and comes to the track anew when it knows them: NetSessionTick)
BOOL NetSessionReady() {
	static int id = -1, waited;
	if (id != HostRaceId() || HostRaceState() != 2) {
		if (HostRaceState() == 2) id = HostRaceId(), waited = 0;
		else return ++waited > 5 * HostRaceRate();
	}
	if (++waited > 5 * HostRaceRate()) return TRUE;
	BOOL read = TRUE;
	for (int i = 0; i < HostRaceRacers(); i++) {
		int character = HostRaceCharacter(i);
		if (character < 0) return FALSE;   // (not seen yet)
		if (!FileCheck(eFILETYPE_PLAYER, character)) {
			if (!IsReadPending()) FileQueue(eFILETYPE_PLAYER, character);
			read = FALSE;
		}
	}
	return read;
}

// Each tick of a race this player is in, in its track (Mission/NetRace.cpp). TRUE: the game goes to the track anew
BOOL NetSessionTick() {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (HostRaceState() != 2 || mission == NULL || !SessionStage() || mission->layout->coordinates.count == 0) return FALSE;
	int n = HostRaceRacers(), id = HostRaceId();
	if (s_session.id != id) memset(&s_session, 0, sizeof s_session), s_session.id = id;
	BOOL read = TRUE;
	for (int i = 0; i < n; i++) {
		int character = HostRaceCharacter(i);
		if (character < 0) return FALSE;   // (not seen yet)
		if (!FileCheck(eFILETYPE_PLAYER, character)) {
			if (!IsReadPending()) FileQueue(eFILETYPE_PLAYER, character);
			read = FALSE;
		}
	}
	if (!read) return FALSE;
	if (!SessionMission()) {
		if (s_session.asked == mission) return FALSE;
		s_session.asked = mission;
		HostLog("session: every racer's files are read: to the track anew");
		return TRUE;
	}
	static CMission * counted;
	static int age;   // the ticks this was asked in this mission: the same on every machine when the racers are made
	if (counted != mission) counted = mission, age = 0;
	age++;
	if (s_session.made != mission) {
		// the racers the mission spawned (NetSessionSpawn), each its own place's player
		for (int i = 0; i < n; i++)
			if (i >= 4 || PlayerOfState((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN)) == NULL) {
				HostLog("session: racer %d is not there", i);
				return FALSE;
			}
		for (int i = 0; i < n; i++) s_rivals[i].mission = mission;
		s_session.made = mission;
		HostLog("session: %d racers are there, this machine's is %d, at tick %d of the mission", n, HostRaceMine(), age);
		HostRaceSafe(FALSE);
		return FALSE;
	}
	// armed the tick after: this game's player has been told to the server as there, its racer (NetGhostsTick), which
	// the server waits for, and while the session waits for its tick 0 the game is told as it was then
	static CMission * armed;
	if (armed != mission) {
		armed = mission;
		HostRaceArm();
		return FALSE;
	}
	// in the session: held on the line until the race's tick, and each racer's place among them
	int tick = HostRaceTick(), go = HostRaceGo();
	// the game's random numbers begin the same on every machine
	static CMission * seeded;
	if (tick >= 0 && seeded != mission) {   // (the first tick of the session this is run in: the same one on every machine)
		seeded = mission;
		g_dwRandom = (unsigned)HostRaceId() * 2654435761u + 1;
		g_fRng.state = ((unsigned)HostRaceId() * 7 + 1) & 0x7FFF;
	}
	// JSRF_RACELOG=file (a test): the game's state before each tick of the session, to compare between the machines
	if (HostRaceLogs()) {
		unsigned parts[6] = {};
		unsigned hash = HostStateHash(parts);
		char line[1600];
		int at = snprintf(line, sizeof line, "%08X random %08X globals %08X players %08X actions %u dw %08X f %04X", hash, parts[0], parts[1], parts[2], parts[3], g_dwRandom, g_fRng.state);
		for (int i = 0; i < n && at < (int)sizeof line - 140; i++) {
			CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction(s_rivals[i].state);
			CPlayer * p = input != NULL ? (CPlayer *)g_lpActMan->GetAction(input->childActID) : NULL;
			CSysTagManagerChild * back = p != NULL && p->hasBackTag ? g_lpTagManager.FindTag(p->backTagId) : NULL;
			if (p != NULL) at += snprintf(line + at, sizeof line - at, "\n  %d at %08X %08X %08X speed %08X %08X angles %d %d %d state %d cans %d back %.0f", i, *(unsigned *)&p->position.x, *(unsigned *)&p->position.y,
				*(unsigned *)&p->position.z, *(unsigned *)&p->speedForwards, *(unsigned *)&p->someSpeed, (int)p->angleX, (int)p->angleY, (int)p->angleZ, (int)p->movementState, (int)p->cans,
				back != NULL ? back->stamina : -1.0f);
			if (p != NULL && getenv("JSRF_RACELOG_LOCK")) at += snprintf(line + at, sizeof line - at, " lock %d query %d mask %d boost %d targeted %d", p->lockOnPointId, p->lockOnQuery.result, (int)p->lockOnQuery.typeMask,
				(int)p->stats->cansToBoost, (int)p->targeted);
		}
		HostRaceLog(line);
		// JSRF_RACEDUMP=file (a test): every racer's player whole, each tick, for what a log's line does not say
		static const char * dump = getenv("JSRF_RACEDUMP");
		static FILE * file = dump != NULL ? fopen(dump, "wb") : NULL;
		static int dumped = -1;
		if (file != NULL && tick > dumped) {
			dumped = tick;
			for (int i = 0; i < n; i++) {
				CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction(s_rivals[i].state);
				CPlayer * p = input != NULL ? (CPlayer *)g_lpActMan->GetAction(input->childActID) : NULL;
				if (p == NULL) continue;
				unsigned head[3] = { (unsigned)tick, (unsigned)i, (unsigned)sizeof(CPlayer) };
				fwrite(head, sizeof head, 1, file);
				fwrite((void *)p, sizeof(CPlayer), 1, file);
				unsigned also[3] = { (unsigned)tick, (unsigned)i + 100, (unsigned)sizeof(CPlayerInput) };   // (and its input: racer + 100)
				fwrite(also, sizeof also, 1, file);
				fwrite((void *)input, sizeof(CPlayerInput), 1, file);
				ColliderResult touched[64];   // (and what it touched: racer + 200)
				UINT count = 0;
				for (ColliderResult * c = p->sphereQuery.results; c != NULL && count < 64; c = c->next) {
					touched[count] = *c;
					touched[count++].next = NULL;
				}
				unsigned hit[3] = { (unsigned)tick, (unsigned)i + 200, (unsigned)(count * sizeof(ColliderResult)) };
				fwrite(hit, sizeof hit, 1, file);
				fwrite(touched, sizeof(ColliderResult), count, file);
			}
		}
	}
	CPlayer * players[RIVALS] = {};
	for (int i = 0; i < n; i++) {
		CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction(s_rivals[i].state);
		CPlayer * player = input != NULL ? (CPlayer *)g_lpActMan->GetAction(input->childActID) : NULL;
		if (player == NULL) continue;
		players[i] = player;
		if (tick < go) {
			input->setSomeFieldToOne();
			player->lockOnFrames = 0;
			if (player->cans != 0 || player->stamina != player->staminaMax) player->setQuantities(0, 100, 0);
		}
	}
	{   // JSRF_CANS=n (a test, in every game of it alike): each racer has so many cans as the event begins
		static const char * cans = getenv("JSRF_CANS");
		for (int i = 0; cans != NULL && tick >= go && tick < go + 60 && i < n; i++)
			if (players[i] != NULL) players[i]->cans = atoi(cans);
	}
	{   // while a racer is not there yet or a file is read, no tick is run on a guess (host/online.cpp)
		BOOL all = !IsReadPending();
		for (int i = 0; i < n; i++) all = all && players[i] != NULL;
		HostRaceSafe(all);
	}
	for (int i = 0; i < n; i++)
		if (tick >= go && s_session.done[i] == 0 && players[i] != NULL && players[i]->racePathMember != NULL && players[i]->racePathMember->lap >= HostNetEventLaps()) s_session.done[i] = tick;
	for (int i = 0; i < n; i++) {
		if (players[i] == NULL || players[i]->racePathMember == NULL) continue;
		int lap = players[i]->racePathMember->lap, section = players[i]->racePathMember->section, ahead = 0;
		for (int j = 0; j < n; j++) {
			if (j == i || players[j] == NULL || players[j]->racePathMember == NULL) continue;
			int theirs = players[j]->racePathMember->lap, at = players[j]->racePathMember->section;
			// those that are done by when they were, before the rest by how far they have come
			if (s_session.done[i] != 0 || s_session.done[j] != 0) {
				if (s_session.done[j] != 0 && (s_session.done[i] == 0 || s_session.done[j] < s_session.done[i] || (s_session.done[j] == s_session.done[i] && j < i))) ahead++;
				continue;
			}
			if (theirs > lap || (theirs == lap && (at > section || (at == section && j < i)))) ahead++;
		}
		players[i]->rank = ahead + 1;
		players[i]->lap = lap < HostNetEventLaps() ? (lap < 0 ? 0 : lap) : HostNetEventLaps() - 1;
	}
	// A Tagger's Tag: the tag on each racer's back is the game's own, and loses its paint in every machine alike. A
	// back with none left is out (done: the tick), down until the game is over. The server is told of the paint a back
	// lost by the game of the racer nearest it, who sprayed it (once every racer's pad of the tick is known: the host
	// holds it till then, HostRaceTagged).
	if (HostNetEventKind() == 1 && tick >= go) {
		static float told[RIVALS];
		static CMission * of;
		if (of != mission) of = mission, memset(told, 0, sizeof told);
		for (int i = 0; i < n; i++) {
			CPlayer * player = players[i];
			CSysTagManagerChild * tag = player != NULL && player->hasBackTag ? g_lpTagManager.FindTag(player->backTagId) : NULL;
			if (tag == NULL) continue;
			if (told[i] == 0.0f) told[i] = tag->maxStamina;
			if (s_session.done[i] == 0 && tag->stamina < 1.0f) {
				s_session.done[i] = tick;
				if (g_lpTagManager.IsTagActive(player->backTagId)) g_lpTagManager.SetTagActive(player->backTagId, FALSE);
			}
			if (s_session.done[i] != 0) {
				CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction(s_rivals[i].state);
				if (input != NULL && player->movementState != MOVESTATE_DEAD) input->state = 11;
			}
			float left = s_session.done[i] != 0 ? 0.0f : tag->stamina;
			if (left >= told[i]) continue;
			int by = -1;
			float best = 1e30f;
			for (int j = 0; j < n; j++) {
				if (j == i || players[j] == NULL || (s_session.done[j] != 0 && s_session.done[j] < tick)) continue;
				float dx = players[j]->position.x - player->position.x, dy = players[j]->position.y - player->position.y, dz = players[j]->position.z - player->position.z;
				float d = dx * dx + dy * dy + dz * dz;
				if (d < best) best = d, by = j;
			}
			if (by == HostRaceMine()) HostRaceTagged(i, told[i] - left, tag->maxStamina);
			told[i] = left;
		}
		// each second, every back as the game has it and as it was told (the server's JET2_TAG_LOG has what it counted)
		if ((tick - go) % 60 == 0 && !HostRaceReplaying())
			for (int i = 0; i < n; i++) {
				CPlayer * player = players[i];
				CSysTagManagerChild * tag = player != NULL && player->hasBackTag ? g_lpTagManager.FindTag(player->backTagId) : NULL;
				if (tag != NULL) HostLog("tag: tick %d, racer %d's back %.1f of %.1f (told %.1f, team %d, character %d)%s", tick, i, tag->stamina, tag->maxStamina, told[i], (int)player->team, HostRaceCharacter(i), s_session.done[i] ? ", out" : "");
			}
	}
	// what the versus game's HUD shows besides each racer's place and lap: of how many laps
	mission->pauseOptions.pauseGameType = HostNetEventLaps();
	// what the server is told of this machine's racer: how far it has come, and its time by the session's ticks
	CPlayer * mine = HostRaceMine() >= 0 ? players[HostRaceMine()] : NULL;
	if (mine != NULL && mine->racePathMember != NULL && tick >= 0) {
		int lap = mine->racePathMember->lap;
		if (s_session.time == 0 && s_session.done[HostRaceMine()] != 0)
			s_session.time = (unsigned)((double)(s_session.done[HostRaceMine()] - go) * 1000.0 / HostRaceRate()) + 1;
		HostNetEventRun(tick < go || lap < 0 ? 0 : lap, tick < go ? 0 : mine->racePathMember->section, s_session.time);   // (the host tells it once the tick is known in every machine)
	}
	return FALSE;
}
