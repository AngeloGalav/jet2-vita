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
#include <string.h>
#include "PlayerHelpers.hpp"
#include "PlayerTick.hpp"
#include "../Files/Files.hpp"
#include "Motion.hpp"
#include "../Mission/CMission.hpp"
#include "../Core/KeyframeAnimation.hpp"

Motion * NewAnimation(Motion * anim, UINT frames);
#include "../../MUSASHI/MMath.hpp"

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
	Motion *        pose;        // the pose shown: one frame, as many bones as the stand-in's character has
	NetGhostState   state;
};
static Ghost s_ghosts[GHOSTS];

static CPlayer * PlayerOfState(eACTID stateID) {
	CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction(stateID);
	return state ? (CPlayer *)g_lpActMan->GetAction(state->childActID) : NULL;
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

// The stand-in's first half of a tick, in place of CPlayer::Exec0Default: its body among the collisions and its point
// among those a player locks on to, where it was last put
void NetGhostMeet(CPlayer * player) {
	for (int i = 0; i < GHOSTS; i++) {
		Ghost & g = s_ghosts[i];
		if (g.player != player) continue;
		CPlayer * me = PlayerOfState(eACTID_SOMEPLAYERSTATE_MIN);
		RegisteredPoint * point = g_pointRegistry.FindPoint(player->ownLockOnPoint);
		BOOL body = me != NULL && g.state.contact >= 1 && g.state.contact <= 4;
		if (point != NULL) {
			point->team = -1;   // of no team: a boost locks on to it, which it does not to a point of the player's own
			point->position = player->position;
			point->position.y += 12.0f;
			point->enabled = body;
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
			int bones = g.state.bones < (int)g.pose->bones ? g.state.bones : (int)g.pose->bones;
			if (bones > 48) bones = 48;
			for (int b = 0; b < bones; b++) {
				AngleTriple * rotation = g.pose->keys[b].arrays.rotation;
				rotation->x = g.state.rotation[b][0];
				rotation->y = g.state.rotation[b][1];
				rotation->z = g.state.rotation[b][2];
			}
			if (bones > 0) {
				D3DVECTOR * root = g.pose->keys[0].arrays.translation;
				root->x = g.state.root[0];
				root->y = g.state.root[1];
				root->z = g.state.root[2];
			}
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

// Whether the stand-in is still the game's. The game makes its state from the slot's record on its next frame and
// empties the slot; a mission that ends takes its players with it, and the next may make its own in their place.
static BOOL Alive(Ghost & g) {
	UINT slot = (UINT)g.holder->stateID - eACTID_SOMEPLAYERSTATE_MIN;
	CActBase * state = g_lpActMan->GetAction(g.holder->stateID);
	if (g.input == NULL) {
		if (state != NULL) {
			g.input = state;
			return TRUE;
		}
		return g_lpActMan->GetGlobal((eGLOBAL)(slot + eGLOBAL_SOMEPERPLAYERALLOCATEDMEMBER)) == (DWORD)(size_t)g.holder->record;
	}
	return state == g.input;
}

static void Remove(Ghost & g) {
	if (!Alive(g)) g.holder->stateID = eACTID_NOTINDEXED;   // nothing of the game's to delete
	delete g.holder;
	g.holder = NULL;
	g.player = NULL;
	g.input = NULL;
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
	HostNetGhostSend(&mine);

	for (int i = 0; i < GHOSTS; i++) {
		Ghost & g = s_ghosts[i];
		NetGhostState theirs;
		if (g.holder && !Alive(g)) Remove(g);
		BOOL here = me && HostNetGhostGet(i, &theirs) && theirs.place == mine.place;
		// another character at most every few seconds: each change reads files and makes a player
		if (g.holder && here && g.character != theirs.character && ++g.changing < 600) theirs.character = g.character;
		if (g.holder && (!here || g.character != theirs.character)) Remove(g);
		if (!here) continue;
		g.state = theirs;
		if (!g.holder) {
			// the character's files, read as a mission reads those of its own characters
			if (!FileCheck(eFILETYPE_PLAYER, theirs.character)) {
				if (!IsReadPending()) FileQueue(eFILETYPE_PLAYER, theirs.character);
				continue;
			}
			D3DVECTOR position;
			position.x = theirs.position[0];
			position.y = theirs.position[1];
			position.z = theirs.position[2];
			g.holder = new CPlayerHolder(theirs.character, &position, theirs.angles, 0);
			g.character = theirs.character;
			g.changing = 0;
			HostLog("a player is shown here as character %d", theirs.character);
			if (g.holder->stateID == eACTID_NOTINDEXED) {   // no slot free
				delete g.holder;
				g.holder = NULL;
				continue;
			}
		}
		g.player = g.input ? PlayerOfState(g.holder->stateID) : NULL;
	}
}
