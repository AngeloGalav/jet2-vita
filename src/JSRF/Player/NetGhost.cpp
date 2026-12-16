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
#include <stdlib.h>
#include "PlayerHelpers.hpp"
#include "PlayerTick.hpp"
#include "../Files/Files.hpp"
#include "Motion.hpp"
#include "../Mission/CMission.hpp"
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
	BOOL            apart;       // it has been clear of this game's player since it came: until then neither meets the other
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

// Whether another player's body does not lift this one (CPlayer::TakeStageContact). In a versus game a push is sideways
// or up, never down, and only the upper of two gets the upward one. Here each game pushes its own player alone, out of
// where the other was a moment ago: two of them one over the other were each lifted in turn, and climbed into the sky.
BOOL NetGhostNoLift(const CPlayer * player) {
	if (player->controllerIndex != 0) return FALSE;
	for (int i = 0; i < GHOSTS; i++)
		if (s_ghosts[i].player != NULL) return TRUE;
	return FALSE;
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
		if (me != NULL && !g.apart) {
			// two who came in at the same spot skate out of each other first
			float dx = me->position.x - player->position.x, dy = me->position.y - player->position.y, dz = me->position.z - player->position.z;
			if (dx * dx + dz * dz > 12.0f * 12.0f || dy > 20.0f || dy < -20.0f) g.apart = TRUE;
			else body = FALSE;
		}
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
extern "C" unsigned HostGangColour(int gang);
// A skater is about 17 units tall, and a jump moves the player's position itself (the pose's root stays at 0), so a
// height above the position follows them into the air.
static const float NAME_HEIGHT = 20.0f;                   // above the stand-in's feet: just over the head
static const float NAME_NEAR = 350.0f, NAME_FAR = 700.0f;  // full to NAME_NEAR away, gone at NAME_FAR
static const float NAME_SCALE = 0.5f;

static void Nameplate(int i, const D3DVECTOR & position) {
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
	drawText(x, y, 1.1f, a << 24 | HostGangColour(HostNetGhostGang(i)), NAME_SCALE, NAME_SCALE, name);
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

// The players shown as plain models: a bot, or a player for whom the game had no slot left. Each is the character's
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
	static const char * heights = getenv("JSRF_TEST_HEIGHT");   // (a test: how high this player is, each second)
	if (heights && me && me->frameCounter % 17 == 0 && g_tick60) HostLog("test: height %.1f", me->position.y);

	// The players who may take a slot of the game's are taken nearest first, so that when slots are short it is the
	// far ones who are drawn as plain models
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
		BOOL here = me && HostNetGhostGet(i, &theirs) && theirs.place == mine.place;
		BOOL bot = here && HostNetGhostIsBot(i);
		// another character at most every few seconds: each change reads files and makes a player
		if (g.holder && here && !bot && g.character != theirs.character && ++g.changing < 600) theirs.character = g.character;
		if (g.holder && (!here || bot || g.character != theirs.character)) Remove(g);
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
			if (bot || g.waiting > 0) {   // a bot, or no slot was free: a plain model, and another try a little later
				if (!bot) g.waiting--;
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
			g.apart = FALSE;
			if (g.holder->stateID == eACTID_NOTINDEXED) {   // no slot free
				delete g.holder;
				g.holder = NULL;
				g.waiting = 240;
				g.plain = TRUE;
				continue;
			}
			ClearPlain(g);
			HostLog("a player is shown here as character %d", theirs.character);
		}
		g.player = g.input ? PlayerOfState(g.holder->stateID) : NULL;
	}
}
