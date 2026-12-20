/* JSRF PC port: the things of a race in the online world, which each game has for itself: the pickups (the cans, the
items of a City Rush) and what a player throws or lays (bombs, mines). A game's own are real only to its own player;
the others in the place are stand-ins (Player/NetGhost.cpp) who take nothing and whom nothing hurts. So each game
tells the server what became of its own (host/netwire.h's Item), and does to its own what the others tell:

- a pickup this player took is gone in the others' games for as long as in this one;
- a mine this player laid is laid in the others' games too, where it goes off under their own player as any mine;
- a bomb or a mine of this player's that went off at another player goes off at that player in their game, wherever
  they are by then, and the game's own rules say what it does to them (nothing to one who is down or invincible). A
  bot (tools/netbots.cpp) has no body to hit: a bomb goes off when it is close one, and the bot is told.

And what an admin of the world does to the players of a stage, any stage (netwire.h's ITEM_ADMIN, the server's own to
send): pickups thrown out from a place as an enemy's are, a bomb at a player, a mine, a knock down, the versus items'
powers, cans and health, a move to a place (Admin, below). */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "CMission.hpp"
#include "../Actor/CProjectile.hpp"
#include "../Actor/ThrownPickup.hpp"
#include "../Player/PlayerEffects.hpp"
#include "../Event/Action.hpp"
#include "../Player/CPlayer.hpp"

enum { TAKEN = 1, BLAST, MINE, RAM = 6, ADMIN };   // netwire.h's
enum { ADMIN_DROP = 0, ADMIN_BOMB = 8, ADMIN_MINE, ADMIN_SLAP, ADMIN_POWER, ADMIN_FILL, ADMIN_MOVE, DROP_MOST = 20, DROP_ROUND = 0x80 };
extern "C" int HostPlayerPlace(const float * at, int angleY);   // Player/CPlayer.cpp
void NetRaceMove(int stage, const float at[3]);   // NetRace.cpp
BOOL NetRaceWatching();
extern "C" void HostNetItemTaken(int list, int item);   // host/online.cpp, as the rest
extern "C" void HostNetItemAt(int kind, const float at[3], int ghost);
extern "C" int  HostNetItemNext(int * a, int * b, float at[3], int * mine);
extern void HostLog(const char * format, ...);
BOOL NetDoorsOnTrack();                                                // NetDoors.cpp
BOOL NetDoorsInWorld();
int  NetGhostNear(const D3DVECTOR * at, float within, BOOL bots);      // Player/NetGhost.cpp
CPlayer * NetRivalPlayer(int index);

// The projectiles that are another game's, made here on its word: what becomes of them is not told again
static CProjectile * s_theirs[32];
static BOOL s_making;   // one of them is being made

static BOOL Theirs(const CProjectile * projectile) {
	for (CProjectile * one : s_theirs)
		if (one == projectile) return TRUE;
	return FALSE;
}

static void Keep(CProjectile * projectile) {
	for (CProjectile *& one : s_theirs)
		if (one == NULL) { one = projectile; return; }
}

// A pickup of this game's was taken (PickupList::Exec1Default): only this game's player takes any
void NetItemTaken(PickupList * list, UINT item) {
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (mission == NULL || mission->pickupListsAllocated == NULL || !NetDoorsInWorld()) return;   // (the cans of any stage)
	if (NetRaceWatching()) return;   // (a spectator takes nothing from anyone)
	for (UINT i = 0; i < mission->layout->pickupLists.count; i++)
		if ((int)mission->pickupListsAllocated[i] > 0 && g_lpActMan->GetAction((eACTID)mission->pickupListsAllocated[i]) == list) {
			HostNetItemTaken((int)i, (int)item);
			HostLog("items: this player took pickup %u of list %u", item, i);
			return;
		}
}

// A mine was laid by this game's player (ThrowProjectile)
void NetItemMine(const D3DVECTOR * at) {
	if (s_making || !NetDoorsOnTrack()) return;
	HostNetItemAt(MINE, &at->x, -1);
}

// A projectile in flight, each tick (CProjectile::Exec0Default): one of this game's goes off close a bot
void NetItemFlies(CProjectile * projectile) {
	if (!NetDoorsOnTrack() || Theirs(projectile) || projectile->aliveFrames < 20) return;
	if (NetGhostNear(&projectile->position, 12.0f, TRUE) >= 0) projectile->state = 1;
}

// A projectile goes off (CProjectile::Exec0Default): one of this game's is told, with the player it went off at
void NetItemBlast(CProjectile * projectile) {
	if (!NetDoorsOnTrack() || Theirs(projectile)) return;
	int ghost = NetGhostNear(&projectile->prevPosition, 24.0f, FALSE);
	HostLog("items: a bomb of this player's goes off, at %s", ghost < 0 ? "nobody" : "another player");
	HostNetItemAt(BLAST, &projectile->prevPosition.x, ghost);
}

void NetItemGone(CProjectile * projectile) {
	for (CProjectile *& one : s_theirs)
		if (one == projectile) one = NULL;
}

// JSRF_TEST_ITEMS=n (a test): the player joins any race, and in it lays a mine and throws a bomb ahead by turns, every n ticks
extern "C" int  HostNetEvent(int * mission, float * left, int * racers, int * me);
extern "C" void HostNetEventJoin(void);
void ThrowProjectile(D3DVECTOR * position, D3DVECTOR * direction, int target, int kind);
static void Test(CPlayer * me) {
	static const char * every = getenv("JSRF_TEST_ITEMS");
	static int tick, turn;
	if (every == NULL) return;
	int mission, racers, in;
	float left;
	int phase = HostNetEvent(&mission, &left, &racers, &in);
	if (phase == 1 && in < 0) HostNetEventJoin();
	if (phase != 4 || !NetDoorsOnTrack() || ++tick % atoi(every) != 0) return;
	float angle = me->angleY * 3.14159265f / 32768.0f;
	D3DVECTOR from = { me->position.x, me->position.y + 8.0f, me->position.z }, ahead = { sinf(angle), 0.0f, cosf(angle) };
	HostLog("items: the test %s at %.0f %.0f %.0f", turn & 1 ? "throws a bomb" : "lays a mine", from.x, from.y, from.z);
	ThrowProjectile(&from, &ahead, -1, turn++ & 1 ? 2 : 0);
}

// Another player's game said its boost dash hit this game's player. The player's own search for what touched them
// (CPlayer::FindPriorityContact) is told so once, and answers as it does for a boosting player met in a versus game:
// whatever state the player is in then does with it what it does there (down on the ground, off a rail, out of the air).
static BOOL s_rammed;
static CPlayer * s_rammedRival;   // or one of the game's own racers that this game has
BOOL NetItemRammed(CPlayer * player) {
	if (s_rammedRival != NULL && player == s_rammedRival) {
		s_rammedRival = NULL;
		return TRUE;
	}
	if (!s_rammed || player != (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN)) return FALSE;
	s_rammed = FALSE;
	return TRUE;
}

// What an admin of the world did (netwire.h's ADMIN_): what, how much, where, and whether it is for this game's player
static void Admin(CMission * mission, CPlayer * me, int what, int b, const float at[3], BOOL mine) {
	D3DVECTOR place = { at[0], at[1], at[2] }, none = { 0.0f, 0.0f, 0.0f };
	if (what < ADMIN_BOMB) {
		// pickups of the kind, thrown up and out to every side of the place (as SpawnPickupPair's two are), or of where
		// this player is: they bounce twice and lie there until this game's player takes them
		if (what != 0 && what != 1 && what != 2 && what != 5) return;
		int n = b & 0x7F;
		if (b & DROP_ROUND) place = me->position;
		static UINT turn;
		for (int i = 0; i < n && i < DROP_MOST; i++) {
			float angle = (float)(turn++ % 16) * 0.3926991f + (float)i * 6.2831853f / (float)n, out = 0.25f + 0.1f * (float)(i % 4);
			D3DVECTOR velocity = { sinf(angle) * out, 1.0f, cosf(angle) * out };
			D3DVECTOR from = { place.x + velocity.x * 10.0f, place.y + 10.0f, place.z + velocity.z * 10.0f };
			new CThrownPickup(mission, eACTID_NOTINDEXED, eACTFLAG_NONE, &from, &velocity, (DWORD)what);
		}
		HostLog("items: an admin drops %d pickups of kind %d at %.0f %.0f %.0f", n, what, place.x, place.y, place.z);
		return;
	}
	switch (what) {
	case ADMIN_BOMB: {   // the blast alone, at this player if it is theirs, where the other was if not
		if (mine) place = me->position;
		s_making = TRUE;
		CProjectile * blast = new CFallingProjectile(mission, eACTID_NOTINDEXED, eACTFLAG_NONE, &place, &none);
		s_making = FALSE;
		blast->state = 1;
		Keep(blast);
		HostLog("items: an admin's bomb goes off%s", mine ? " at this player" : "");
		break;
	}
	case ADMIN_MINE:
		s_making = TRUE;
		Keep(new CMine(mission, eACTID_NOTINDEXED, eACTFLAG_NONE, &place, &none));
		s_making = FALSE;
		HostLog("items: an admin's mine is laid at %.0f %.0f %.0f", at[0], at[1], at[2]);
		break;
	case ADMIN_SLAP:
		if (!mine) break;
		s_rammed = TRUE;
		HostLog("items: an admin slapped this player");
		break;
	case ADMIN_POWER:   // as the versus item of it, used (CPlayer::useItem)
		if (!mine) break;
		me->powerupTimer = 600;
		me->invincible = b == 0, me->invisible = b != 0;
		if (b == 0) {
			new CPickupEffect(me, eACTID_NOTINDEXED, eACTFLAG_NONE, 0x15, 0xB);
			me->PlayInvincibleEnable();
		} else me->PlayInvisibleEnable();
		HostLog("items: an admin made this player %s", b == 0 ? "invincible" : "invisible");
		break;
	case ADMIN_FILL:
		if (!mine) break;
		me->setQuantities(me->cansMax, -1, -1);
		me->stamina = me->staminaMax;
		me->PlayCanPickup();
		new CPickupEffect(me, eACTID_NOTINDEXED, eACTFLAG_NONE, 0x13, 0xB);
		HostLog("items: an admin filled this player's cans and health");
		break;
	case ADMIN_MOVE:
		if (!mine || me != (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN)) break;
		if (b != 0) NetRaceMove(b - 1, at);   // in another stage of the world: the game goes there first (NetRace.cpp)
		else HostPlayerPlace(at, (int)me->angleY);
		HostLog("items: an admin moved this player to %.0f %.0f %.0f%s", at[0], at[1], at[2], b != 0 ? " of another stage" : "");
		break;
	}
}

// What the others did, done here: each tick of a race (NetRaceGoes)
void NetItemsTick(CPlayer * me) {
	Test(me);
	int a, b, mine, kind;
	float at[3];
	CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	while ((kind = HostNetItemNext(&a, &b, at, &mine)) != 0) {
		if (kind == RAM) {   // another player's boost dash hit this one: NetItemRammed, below
			if (mine == 1) {
				s_rammed = TRUE;
				HostLog("items: this player was rammed");
			} else if (mine >= 2) {
				s_rammedRival = NetRivalPlayer(mine - 2);
				HostLog("items: the game's own racer %d was rammed", mine - 2);
			}
			continue;
		}
		if (kind == ADMIN) {
			if (mission != NULL && NetDoorsInWorld()) Admin(mission, me, a, b, at, mine == 1);
			continue;
		}
		if (mission == NULL || !NetDoorsInWorld() || (kind != TAKEN && !NetDoorsOnTrack())) continue;
		D3DVECTOR place = { at[0], at[1], at[2] }, none = { 0.0f, 0.0f, 0.0f };
		switch (kind) {
		case TAKEN: {
			if (mission->pickupListsAllocated == NULL || (UINT)a >= mission->layout->pickupLists.count || (int)mission->pickupListsAllocated[a] <= 0) break;
			PickupList * list = (PickupList *)g_lpActMan->GetAction((eACTID)mission->pickupListsAllocated[a]);
			if (list == NULL || (UINT)b >= list->count || !list->allocatedPickups[b].visible) break;
			Pickup & pickup = list->allocatedPickups[b];
			pickup.visible = FALSE;
			// (for as long as the game's own: PickupList::Exec1Default)
			pickup.hideFrames = pickup.type == 5 ? 120 : pickup.type <= 1 && g_lpActMan->GetGlobal((eGLOBAL)0x19F) ? g_lpActMan->GetGlobal((eGLOBAL)0x19F) * 60 : 7200;
			HostLog("items: another player took pickup %d of list %d", b, a);
			break;
		}
		case MINE:
			s_making = TRUE;
			Keep(new CMine(mission, eACTID_NOTINDEXED, eACTFLAG_NONE, &place, &none));
			HostLog("items: a mine of another player's is laid at %.0f %.0f %.0f", at[0], at[1], at[2]);
			s_making = FALSE;
			break;
		case BLAST: {
			if (mine == 1) place = me->position;
			else if (mine >= 2) {   // at one of the game's own racers that this game has
				CPlayer * rival = NetRivalPlayer(mine - 2);
				if (rival == NULL) break;
				place = rival->position;
			}
			// a mine of theirs that is here goes off, if it has not; else the blast alone
			CProjectile * close = NULL;
			for (CProjectile * one : s_theirs) {
				if (one == NULL) continue;
				float dx = one->position.x - at[0], dy = one->position.y - at[1], dz = one->position.z - at[2];
				if (dx * dx + dy * dy + dz * dz < 30.0f * 30.0f) close = one;
			}
			if (close != NULL && close->state != 0 && !mine) break;
			if (close != NULL && close->state == 0) {
				if (mine) close->position = close->prevPosition = place;
				close->state = 1;
				break;
			}
			s_making = TRUE;
			CProjectile * blast = new CFallingProjectile(mission, eACTID_NOTINDEXED, eACTFLAG_NONE, &place, &none);
			s_making = FALSE;
			blast->state = 1;
			Keep(blast);
			HostLog("items: a bomb of another player's goes off%s", mine ? " at this player" : "");
			break;
		}
		}
	}
}
