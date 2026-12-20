/* Port: the other players of the online world (host/online.cpp), in this game's world.

Everyone plays their own game. A player who is in the same place as this one is shown here by a stand-in player, the
kind a cutscene makes for its characters (CPlayerHolder: a whole CPlayer no pad controls), put each tick where that
player's game says they are, in the pose it says they are in. Nothing else of the other games is here: their cans,
their rivals and their police are their own.

Two players meet as the two of a versus game do. Each game's own player is the only one it moves: the stand-in of
another gives the collisions the body a player gives them (CPlayer::SetupSphereQuery: its team and number, whether it
is down, invincible or boosting, and its move of the frame), and this game's player is pushed out of it, bumped and
knocked down by it with the code a versus game's player is (CPlayer::TakeStageContact and the handlers after it). The
stand-in is of this player's team, so a ram costs no health. Its point is one a boost locks on to.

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
	BOOL            tag;         // made with a tag on its back, for a Tagger's Tag (below)
	BOOL            tagSet;      // the tag is as that game has it
	float           tagSeen, tagOwed;   // what it had left a tick ago, and what this player sprayed off it and has yet to say
	int             tagSent, tagQuiet;  // ticks since that was last said, and since this player last sprayed it
};
static Ghost s_ghosts[GHOSTS];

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

static void RivalBody(CPlayer * player, int kind);   // below
void NetGhostBody(CPlayer * player, int kind) {
	RivalBody(player, kind);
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

extern "C" int HostNetInEvent(void);   // host/online.cpp
BOOL NetRaceApart();   // Mission/NetRace.cpp: on a race's line and just after, when nobody meets another's body

// The stand-in's first half of a tick, in place of CPlayer::Exec0Default: its body among the collisions and, in an
// event, its point among those a player locks on to, where it was last put. Out of an event nobody is locked on to
void NetGhostMeet(CPlayer * player) {
	for (int i = 0; i < GHOSTS; i++) {
		Ghost & g = s_ghosts[i];
		if (g.player != player) continue;
		CPlayer * me = PlayerOfState(eACTID_SOMEPLAYERSTATE_MIN);
		RegisteredPoint * point = g_pointRegistry.FindPoint(player->ownLockOnPoint);
		// (a bot has no body for a player to meet, in the world or in a race: it is not pushed, and pushes nobody)
		BOOL body = me != NULL && g.state.contact >= 1 && g.state.contact <= 4 && !NetRaceApart() && !HostNetGhostIsBot(i);
		if (point != NULL) {
			point->team = -1;   // of no team: a boost locks on to it, which it does not to a point of the player's own
			point->position = player->position;
			point->position.y += 12.0f;
			point->enabled = body && HostNetInEvent();
		}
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
	// their reputation over the name: the number alone (a bot and one of the game's own racers have none)
	int reputation = HostNetReputation(i);
	if (reputation < 0) return;
	char number[16];
	sprintf(number, "%d", reputation);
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

// The players of the online world who are in a stage, on the pause screen's map of the whole city (Menu/CPinPanel.cpp):
// their names in a column under the stage's own, which is drawn about `screen`, each in its colour, this game's player's
// first. The pieces are small, so a stage with more than CITY_ROWS has the rest as a number.
extern "C" int HostNetCityPlayer(int piece, int n, char * name, int size, unsigned * colour);   // host/online.cpp
static const int   CITY_ROWS = 3;
static const float CITY_SCALE = 0.45f, CITY_ROW = 10.0f, CITY_UNDER = 9.0f;

void NetGhostCityNames(int piece, const float * screen) {
	char name[32];
	unsigned colour;
	int count = 0;
	while (HostNetCityPlayer(piece, count, name, sizeof name, &colour)) count++;
	for (int row = 0; row < count && row < CITY_ROWS; row++) {
		if (row == CITY_ROWS - 1 && count > CITY_ROWS) {
			sprintf(name, "+%d", count - row);
			colour = 0xFFFFFF;
		} else {
			HostNetCityPlayer(piece, row, name, sizeof name, &colour);
		}
		float x = screen[0] - TextStringWidth(CITY_SCALE, name) * 0.5f, y = screen[1] + CITY_UNDER + row * CITY_ROW;
		drawText(x + 1.0f, y + 1.0f, 1.1f, 0xC0000000, CITY_SCALE, CITY_SCALE, name);
		drawText(x, y, 1.1f, 0xFF000000 | colour, CITY_SCALE, CITY_SCALE, name);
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
// ---- a Tagger's Tag (host/netwire.h) ----
// The players of one have a tag on their back, as the versus game's have: the stand-in of each who is in it with this
// player is made with one (CPlayerSlots hands a slot's global to its player, who registers the tag, CPlayer::Init), of
// another team than this player's, so that it is theirs to spray (CPlayer::UpdateSpray: a frame of paint for each frame
// the can is held in the box behind the back). It is put on the back each tick while that player can be tagged; sprayed
// full, the server is told, which counts it and says that the player is safe for a while: the tag is off until then, and
// new after. The one tagged is told by their own count (Mission/NetRace.cpp).
#include "../Stage/CSysTagManager.hpp"
#include "../Stage/CSysBoxRegionManager.hpp"
extern "C" int  HostNetTagTarget(int ghost);   // host/online.cpp
extern "C" void HostNetTagged(int ghost, float sprayed, float most);
extern "C" int  HostNetTagLeft(int ghost);
extern "C" int  HostPlayerPlace(const float * at, int angleY);   // Player/CPlayer.cpp

// The tag on a stand-in's back in a Tagger's Tag: the versus game's own, with as much paint to take as its character
// has there. What this player sprays off it is told to the server, a few times a second, and what the server says is
// left (everyone's spray) is what it has here. Off while it cannot be sprayed: before the start, and once either is out.
static void TagTick(int i, Ghost & g, int target) {
	if (!g.tag || g.player == NULL) return;
	UINT slot = (UINT)g.holder->stateID - eACTID_SOMEPLAYERSTATE_MIN;
	g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_CONTROLLER_BASE + 0x80 + slot), 0);   // (the slot's next player has none)
	CSysTagManagerChild * tag = g.player->hasBackTag ? g_lpTagManager.FindTag(g.player->backTagId) : NULL;
	if (tag == NULL) return;
	if (!g.tagSet) {
		g.tagSet = TRUE;
		tag->team = 7;   // (not this player's, whose team the stand-in is of)
		g.tagSeen = tag->stamina;
		g.tagOwed = 0.0f;
		g.tagQuiet = 0;
	}
	float theirs = HostNetTagLeft(i) * tag->maxStamina / 1000.0f;   // (the server's)
	if (target != 1) {
		if (g_lpTagManager.IsTagActive(g.player->backTagId)) g_lpTagManager.SetTagActive(g.player->backTagId, FALSE);
		if (theirs > 0.0f && tag->stamina <= 0.0f) tag->frontTagState = (DWORD)-1, tag->rivalOwners = (DWORD)-1;
		tag->stamina = g.tagSeen = theirs;
		g.tagOwed = 0.0f;
		return;
	}
	static const char * test = getenv("JSRF_TEST_TAG");   // (a test: a third of every back is sprayed each so many ticks)
	static int ticks;
	if (test && ++ticks >= atoi(test)) ticks = 0, tag->stamina = tag->stamina > tag->maxStamina / 3.0f ? tag->stamina - tag->maxStamina / 3.0f : 0.0f;
	static const char * spray = getenv("JSRF_TEST_TAGSPRAY");   // (a test: this player is put behind each back, to spray it)
	if (spray) {
		CPlayer * me = PlayerOfState(eACTID_SOMEPLAYERSTATE_MIN);
		float turn = g.state.angles[1] * 3.14159265f / 32768.0f, back = (float)atof(spray);
		float at[3] = { g.state.position[0] - sinf(turn) * back, g.state.position[1], g.state.position[2] - cosf(turn) * back };
		if (me != NULL) HostPlayerPlace(at, g.state.angles[1]);
	}
	g.player->PlaceBackTag();
	float sprayed = g.tagSeen - tag->stamina;
	if (sprayed > 0.0f) g.tagOwed += sprayed, g.tagQuiet = 0;
	else g.tagQuiet++;
	if (g.tagOwed > 0.0f && ++g.tagSent >= 6) {
		HostNetTagged(i, g.tagOwed, tag->maxStamina);
		static int said;
		if (said++ % 4 == 0) HostLog("tag: this player sprayed %.0f frames off a back of %.0f, which has %.0f left", g.tagOwed, tag->maxStamina, tag->stamina);
		g.tagOwed = 0.0f;
		g.tagSent = 0;
	}
	// the server's count: never more than it says, and just what it says once this player's own spray has reached it
	if (tag->stamina > theirs || g.tagQuiet > 45) {
		if (theirs > 0.0f && tag->stamina <= 0.0f) tag->frontTagState = (DWORD)-1, tag->rivalOwners = (DWORD)-1;
		tag->stamina = theirs;
	}
	g.tagSeen = tag->stamina;
}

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
	g.tag = g.tagSet = FALSE;
	g.tagSent = g.tagQuiet = 0;
	if (g.pose != NULL) operator delete(g.pose);
	g.pose = NULL;
}

void NetGhostsTick() {
	NetGhostState mine;
	memset(&mine, 0, sizeof mine);
	mine.place = -1;
	CActBase * mission = g_lpActMan->GetAction(eACTID_MISSIONMANAGER);
	// (a story's game only: the title plays a demo behind its menu, and a joiner is put where the host says it is)
	CMission * running = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	CPlayer * me = mission && running && HostInStory() ? PlayerOfState(eACTID_SOMEPLAYERSTATE_MIN) : NULL;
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
		if (me == s_bodyPlayer && me->frameCounter - s_bodyFrame <= 1) {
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
		BOOL bot = here && HostNetGhostIsBot(i);
		// another character at most every few seconds: each change reads files and makes a player
		if (g.holder && here && !bot && g.character != theirs.character && ++g.changing < 600) theirs.character = g.character;
		// (one who is in a Tagger's Tag with this player, or no more, is made again: with a tag on their back, or without)
		int target = here && !bot ? HostNetTagTarget(i) : 0;
		if (g.holder && (!here || g.character != theirs.character || g.tag != (target != 0))) Remove(g);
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
			g.tag = target != 0;
			g_lpActMan->SetGlobal((eGLOBAL)(eGLOBAL_CONTROLLER_BASE + 0x80 + ((UINT)g.holder->stateID - eACTID_SOMEPLAYERSTATE_MIN)), g.tag);
			HostLog("a player is shown here as character %d%s", theirs.character, g.tag ? ", with a tag on their back" : "");
		}
		g.player = g.input ? PlayerOfState(g.holder->stateID) : NULL;
		TagTick(i, g, target);
	}
}

// ---- the game's own racers (host/netwire.h) ----
// A race of the online world with too few players has the game's own racers beside them: players of the game's own, made
// as its missions make the one a versus race is run against (a record and the words of a free slot, of which
// CPlayerSlots makes a CPlayerInput in state 4 and its CPlayer), on the route the track has for them
// (NetDoorsRivalRoute). They are whole players: they skate, take the pickups, throw what they get and fall to a bomb
// as the game has it. One racer's game has them, the one the server names; it tells the server of each every tick as it
// tells of its own player, and to the other games they are players like any other.
enum { RIVALS = 28 };   // netwire.h's RIVALS_MOST: every place the game has for a player beside its own four
extern "C" int  HostNetGuests(void);
extern "C" int  HostNetGuestWas(int index, NetGhostState * state, int * lap, int * section);
extern "C" void HostNetGuestSend(int index, const NetGhostState * state, int lap, int section, unsigned time);
extern "C" int  HostNetEventLaps(void);
BOOL   NetDoorsOnTrack();               // Mission/NetDoors.cpp
void * NetDoorsRivalRoute(int index);
static const int s_rivalCharacters[8] = { 13, 16, 12, 14, 15, 9, 10, 11 };   // those the game's own races are run against first; few, since each is files to read
static struct Rival {
	eACTID state; CMission * mission; SomePerPlayerObjMember record; D3DVECTOR end;
	int lap, section; BOOL taken; unsigned time;
	Route route;                 // its own of the track's route, without the route's sections (below)
	UINT bodyFrame; int bodyKind; D3DVECTOR bodyMove; BOOL body;   // what it gave the collisions, as s_bodyPlayer and those
	D3DVECTOR stood; int still;  // where it was when it last went anywhere, and the ticks since
} s_rivals[RIVALS];

// One of them gave the collisions its body: the other games' players meet it, and their bombs hit it, as a player's
CPlayer * NetRivalPlayer(int index);
static void RivalBody(CPlayer * player, int kind) {
	if (player->controllerIndex == 0 || player->colliderSphere1->partCnt == 0) return;
	for (int i = 0; i < RIVALS; i++) {
		if (NetRivalPlayer(i) != player) continue;
		s_rivals[i].body = TRUE;
		s_rivals[i].bodyFrame = player->frameCounter;
		s_rivals[i].bodyKind = kind;
		s_rivals[i].bodyMove = player->colliderSphere1->parts[0].offset;
		return;
	}
}

static void RemoveRival(Rival & rival) {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (rival.state != eACTID_NOTINDEXED && rival.state != 0 && rival.mission == mission) {
		CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(rival.state);
		UINT slot = (UINT)rival.state - eACTID_SOMEPLAYERSTATE_MIN;
		if (state != NULL) {
			state->SetDelete(state);
			state->SetDeleteChild(state->m_lpChild);
		} else if (g_lpActMan->GetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER)) == &rival.record) {
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), 0);   // not yet taken
		}
	}
	rival.state = eACTID_NOTINDEXED;
}

CPlayer * NetRivalPlayer(int index) {
	if (index < 0 || index >= RIVALS || s_rivals[index].state == eACTID_NOTINDEXED || s_rivals[index].state == 0) return NULL;
	if (s_rivals[index].mission != (CMission *)g_lpActMan->GetAction(eACTID_MISSION)) return NULL;
	return PlayerOfState(s_rivals[index].state);
}

// held: before the start, when nobody moves. elapsed: the race's clock in milliseconds. grid: this player's place on the line
void NetRivalsTick(BOOL held, unsigned elapsed, int grid) {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	int want = mission != NULL && NetDoorsOnTrack() ? HostNetGuests() : 0;
	for (int i = 0; i < RIVALS; i++) {
		Rival & rival = s_rivals[i];
		if (rival.state == 0 || rival.mission != mission) rival.state = eACTID_NOTINDEXED;   // (the mission that had it is gone, and it with it)
		if (i >= want) {
			if (rival.state != eACTID_NOTINDEXED) RemoveRival(rival);
			continue;
		}
		int character = s_rivalCharacters[i % 8];
		if (rival.state == eACTID_NOTINDEXED) {
			Route * route = (Route *)NetDoorsRivalRoute(i);
			if (route == NULL || mission->layout->coordinates.count == 0) continue;
			if (!FileCheck(eFILETYPE_PLAYER, character)) {
				if (!IsReadPending()) FileQueue(eFILETYPE_PLAYER, character);
				continue;
			}
			UINT slot = 4;
			for (; slot < 0x20; slot++)
				if (g_lpActMan->ActionIDAvail((eACTID)(slot + eACTID_SOMEPLAYERSTATE_MIN))
				    && g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER)) == 0) break;
			if (slot == 0x20) continue;
			// on the line with the players, in the four places it has (more than four are one inside another, as the
			// players are: NetRaceApart); one that another game had before this one, where it was
			UINT places = mission->layout->coordinates.count < 4 ? mission->layout->coordinates.count : 4;
			const Coordinates & place = ((Coordinates *)mission->layout->coordinates.offset.p)[(UINT)(grid + 1 + i) % places];
			memset(&rival.record, 0, sizeof rival.record);
			rival.record.state = 4;
			rival.record.startPosMaybe = place.startPos;
			rival.record.startAngleX = (DWORD)place.startAngles[0];
			rival.record.startAngleMaybe = (DWORD)place.startAngles[1];
			rival.record.startAngleZ = (DWORD)place.startAngles[2];
			// The route has sections that one racer at a time may be in, made for the one racer the game's own race has:
			// of three on the same route, one stood at a section's edge for the rest of the race. Each has the route
			// without them
			rival.route = *route;
			rival.route.sections = 0;
			rival.route.sectionCount = 0;
			rival.record.path = &rival.route;
			rival.still = 0;
			rival.body = FALSE;
			rival.end = place.endPos;
			rival.time = 0;
			NetGhostState was;
			rival.taken = HostNetGuestWas(i, &was, &rival.lap, &rival.section);
			if (rival.taken) {
				rival.record.startPosMaybe.x = was.position[0];
				rival.record.startPosMaybe.y = was.position[1];
				rival.record.startPosMaybe.z = was.position[2];
				rival.record.startAngleMaybe = (DWORD)was.angles[1];
			}
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CHARID_ALSO_MAYBE), (DWORD)character);
			g_lpActMan->SetGlobalPointer((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER), &rival.record);
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_CONTROLLER_BASE), (DWORD)-1);
			g_lpActMan->SetGlobal((eGLOBAL)(slot + eGLOBAL_ENDPOS), 0);   // (no place to skate to: the route)
			g_lpActMan->SetGlobal((eGLOBAL)(slot + 0xCD), 0);
			g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x10D), (DWORD)(1 + i));   // a team of its own, as the one a versus race is run against
			g_lpActMan->SetGlobal((eGLOBAL)(slot + 0x12D), 0);
			rival.state = (eACTID)(slot + eACTID_SOMEPLAYERSTATE_MIN);
			rival.mission = mission;
			HostLog("rivals: one of the game's own racers is made, character %d%s", character, rival.taken ? ", where another game had it" : "");
			continue;
		}
		CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction(rival.state);
		CPlayer * player = input != NULL ? (CPlayer *)g_lpActMan->GetAction(input->childActID) : NULL;
		if (player == NULL || player->racePathMember == NULL) {
			static unsigned waited;
			if (getenv("JSRF_TEST_RIVALS") && ++waited % 300 == 0) HostLog("rivals: %d is not there yet (its state %p, its player %p)", i, (void *)input, (void *)player);
			continue;
		}
		if (held) input->setSomeFieldToOne();
		// The game's own racers boost without cans (CPlayer::cansGreaterOrEqual) once someone of another team has been
		// in front of them for five seconds (lockOnFrames). On the disc's line of four nobody is; here the line is
		// full through a long count, and they boosted as the race began. The count is not theirs.
		if (held) player->lockOnFrames = 0;
		if (rival.taken) {   // as far as it had come
			rival.taken = FALSE;
			player->racePathMember->lap = rival.lap;
			player->racePathMember->section = rival.section;
		}
		// One that has gone nowhere for five seconds of the race is stuck: on to the middle of the track's next gate
		float mx = player->position.x - rival.stood.x, my = player->position.y - rival.stood.y, mz = player->position.z - rival.stood.z;
		if (held || mx * mx + my * my + mz * mz > 10.0f * 10.0f) rival.stood = player->position, rival.still = 0;
		else if (g_tick60 && ++rival.still >= 300 && mission->layout->racePathLists.count > 0) {
			rival.still = 0;
			RacePathSource * source = (RacePathSource *)mission->layout->racePathLists.offset.p;
			const RaceSectionSource & gate = source->sections[(UINT)player->racePathMember->section % source->count];
			D3DVECTOR to = { (gate.p0.x + gate.p1.x + gate.p2.x + gate.p3.x) * 0.25f, (gate.p0.y + gate.p1.y + gate.p2.y + gate.p3.y) * 0.25f,
			                 (gate.p0.z + gate.p1.z + gate.p2.z + gate.p3.z) * 0.25f };
			HostLog("rivals: %d is stuck at %.0f %.0f %.0f: on to the next gate", i, player->position.x, player->position.y, player->position.z);
			for (int n = 0; n < 5; n++) {
				player->bodyPoints[n].x += to.x - player->position.x;
				player->bodyPoints[n].y += to.y - player->position.y;
				player->bodyPoints[n].z += to.z - player->position.z;
			}
			player->position = player->lastPosition = to;
			player->speedForwards = 0.0f;
		}
		int lap = player->racePathMember->lap;
		if (!held && rival.time == 0 && lap >= HostNetEventLaps()) {
			rival.time = elapsed ? elapsed : 1;
			HostLog("rivals: one of the game's own racers is done, in %u ms", rival.time);
		}
		NetGhostState state;
		memset(&state, 0, sizeof state);
		state.place = s_place;
		state.character = character;
		state.position[0] = player->position.x;
		state.position[1] = player->position.y;
		state.position[2] = player->position.z;
		for (int a = 0; a < 3; a++) state.angles[a] = (&player->angleX)[a];
		if (rival.body && player->frameCounter - rival.bodyFrame <= 1) {   // (without it nothing of the other games' touches it)
			state.contact = 1 + rival.bodyKind;
			state.move[0] = rival.bodyMove.x;
			state.move[1] = rival.bodyMove.y;
			state.move[2] = rival.bodyMove.z;
		}
		Motion * pose = player->pose;
		if (pose != NULL && pose->frames > 0) {
			state.bones = pose->bones < 48 ? pose->bones : 48;
			for (int b = 0; b < state.bones; b++) {
				AngleTriple * rotation = pose->keys[b].arrays.rotation;
				state.rotation[b][0] = rotation->x;
				state.rotation[b][1] = rotation->y;
				state.rotation[b][2] = rotation->z;
			}
			if (state.bones > 0) {
				D3DVECTOR * root = pose->keys[0].arrays.translation;
				state.root[0] = root->x;
				state.root[1] = root->y;
				state.root[2] = root->z;
			}
		}
		static const char * told = getenv("JSRF_TEST_RIVALS");   // (a test: where each is, every few seconds)
		static unsigned ticks[RIVALS];
		if (told && ++ticks[i] % 600 == 0)
			HostLog("rivals: %d at %.0f %.0f %.0f, lap %d section %d, input state %d, move %d", i, player->position.x, player->position.y, player->position.z,
			        lap, (int)player->racePathMember->section, (int)input->state, (int)player->movementState);
		HostNetGuestSend(i, &state, lap < 0 ? 0 : lap, player->racePathMember->section, rival.time);
	}
}
