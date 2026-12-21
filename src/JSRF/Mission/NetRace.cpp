/* JSRF PC port: a race in the online world (host/netwire.h's events; the server runs it). Whoever joined is taken to the
track from wherever they are, as by an exit, is held on the line until all are there and the count is over, and is put
back where they were when it ends. The laps are the game's own: the track's path, which the mission made
(NetDoors.cpp), counts them for the player (CPlayer::racePathMember).

A Tagger's Tag (/tag) is the other event: played in a stage of the world, the one its starter is in. Whoever joined
comes there as to a race's track, nobody is held, and the tags are on the others' backs (Player/NetGhost.cpp) for as
long as it is played. The server keeps the score. */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "CMission.hpp"
#include "CMissionOverlay.hpp"
#include "RacePathManager.hpp"
#include "../Event/Action.hpp"
#include "../Event/CEventCamera.hpp"
#include "../Hud/CTextBox.hpp"
#include "../Player/CPlayer.hpp"
#include "../Input/PadHost.hpp"
#include "../Stage/CSysTagManager.hpp"

enum { NONE, GATHER, TRAVEL, COUNT, PLAY, RESULTS };   // netwire.h's EventPhase
extern "C" int  HostNetState(void);   // host/online.cpp, as the rest
extern "C" int  HostNetEvent(int * mission, float * left, int * racers, int * me);
extern "C" int  HostNetEventGrid(void);
extern "C" int  HostNetEventKind(void);        // 0 a race, 1 a Tagger's Tag
extern "C" int  HostNetTagMine(int * outs, int * left, int * out);
extern "C" int  HostNetTagRacer(int index, int * left, int * out);
extern "C" int  HostNetGraffitiId(void);
int  NetGhostNear(const D3DVECTOR * at, float within, BOOL bots);   // Player/NetGhost.cpp
void NetHudBar(float x, float y, float width, float height, float part, DWORD colour);   // Hud/GangWar.cpp
extern "C" int  HostNetEventBet(int * stake, int * bets, int * mine);
extern "C" int  HostNetEventLaps(void);
extern "C" int  HostNetTrack(int mission);
extern "C" void HostNetEventTitle(char * text, int size);
extern "C" int  HostNetEventRacer(int index, char * name, int size, int * lap, unsigned * time);
extern "C" void HostNetEventJoin(void);
extern "C" void HostNetEventRun(int lap, int section, unsigned time);
extern "C" int  HostNetEventClock(double * since);
extern "C" int  HostNetEventRank(int lap, int section, float gate);
extern "C" void HostNetEventLeave(void);
extern "C" int  HostInStory(void);             // host/start.cpp
double HostGameSeconds();                      // host/device.cpp
extern "C" int  HostPlayerPlace(const float * at, int angleY);   // Player/CPlayer.cpp
float HudWindowDx(int side);   // Hud/HudEdge.hpp: how far out the window's edge on that side is from the 4:3 picture's
float HudDx(int side);         // Hud/HudEdge.hpp: how far out the HUD's gauges on that side are
extern void HostLog(const char * format, ...);
float TextStringWidth(float scaleFactor, char * text);

static struct { BOOL away, placing, nearest; UINT mission; float at[3]; int angle; int to; BOOL there; } s_back;   // where this player was, and where they went

// A Tagger's Tag: how many this player put out and when the last, what their back had left, when it was last sprayed
// and when the player last said so, and whether they are out
static struct { int outs, left, out; double outAt, hitAt, voiceAt; } s_tag;
static unsigned s_time;    // this player's time in the race, once they are done

static BOOL s_quit;        // this player is out of the event that is on: they died in it
static BOOL s_apart;       // nobody meets another's body now (NetRaceApart)
static double s_apartAt;

// Whoever joins an event has what a game of their own begins with: all their health, no item and no power of one, and
// a back with all its paint to take (gStamina). cans: how many, or -1 for those they have
static void Fresh(CPlayer * me, int cans) {
	if (me->dead) return;
	if ((cans >= 0 && me->cans != cans) || me->stamina != me->staminaMax || me->heldItem != ITEM_NONE) me->setQuantities(cans, 100, 0);
	if (me->powerupTimer > 0) me->powerupTimer = 0, me->invincible = me->invisible = FALSE;
	CSysTagManagerChild * tag = me->hasBackTag ? g_lpTagManager.FindTag(me->backTagId) : NULL;
	if (tag != NULL && tag->stamina != tag->maxStamina) {
		if (tag->stamina <= 0.0f) tag->frontTagState = (DWORD)-1, tag->rivalOwners = (DWORD)-1;
		tag->stamina = tag->maxStamina;
		me->gStamina = tag->stamina;
		me->gStaminaMax_MAYBE = 1;
	}
}

// A race's line has the four places the game's own race has. The racers past the fourth begin in them too, one inside
// another: nobody meets another's body on the line, nor for the first five seconds of the race
// (CPlayer::SetupSphereQuery and the stand-ins' NetGhostMeet ask)
BOOL NetRaceApart() { return s_apart && HostNetState() == 3 && HostGameSeconds() - s_apartAt < 0.5; }

// The seconds since the event this player is in began to be played: the same moment on every machine, by the server's
// clock (HostNetEventClock), before which everyone is held. Less than 0 before it; -1000 while it is not known
static double Since() {
	double since;
	return HostNetEventClock(&since) ? since : -1000.0;
}

// The player put at the stage's place to start that is nearest a point: where one who died comes back
static void NearestStart(const float from[3]) {
	CMission * running = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (running == NULL || running->layout == NULL) return;
	const Coordinates * places = (const Coordinates *)running->layout->coordinates.offset.p, * best = NULL;
	float least = 0.0f;
	for (UINT i = 0; i < running->layout->coordinates.count; i++) {
		if (places[i].type == COORDTYPE_DEST) continue;   // (somewhere to skate to, not to begin at)
		// (a place one skates in from begins outside the stage: where that ends)
		const D3DVECTOR & at = places[i].type == COORDTYPE_STARTDEST ? places[i].endPos : places[i].startPos;
		float dx = at.x - from[0], dy = at.y - from[1], dz = at.z - from[2], d = dx * dx + dy * dy + dz * dz;
		if (best == NULL || d < least) best = places + i, least = d;
	}
	if (best == NULL) return;
	const D3DVECTOR & at = best->type == COORDTYPE_STARTDEST ? best->endPos : best->startPos;
	float to[3] = { at.x, at.y + 0.5f, at.z };
	HostPlayerPlace(to, best->startAngles[1]);
	HostLog("this player comes back at the start nearest %.0f %.0f %.0f: %.0f %.0f %.0f", from[0], from[1], from[2], at.x, at.y, at.z);
}

// An admin's move of this player (NetItems.cpp): to a place in a stage of the world, this one or another
static struct { BOOL on; int stage; float at[3]; } s_moved;
void NetRaceMove(int stage, const float at[3]) {
	s_moved.on = TRUE;
	s_moved.stage = stage;
	memcpy(s_moved.at, at, sizeof s_moved.at);
}

// Where this player was sent, by their own /go (to where the game begins in a stage: host/online.cpp) or an admin's
// move: the mission to go to, or -1 (NetDoorsExit, each tick of play)
extern "C" int HostNetTeleport(void);
int NetRaceTeleport(UINT mission, int * place) {
	int to = HostNetTeleport();
	BOOL moved = s_moved.on;
	s_moved.on = FALSE;
	CPlayer * me = (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN);
	*place = 0;
	if (!moved || me == NULL) return to;
	UINT here = mission == 94 || mission == 95 || mission == 97 ? 0 : mission;   // (the Garage is one place)
	if ((UINT)s_moved.stage == here) {
		HostPlayerPlace(s_moved.at, (int)me->angleY);
		return -1;
	}
	if (s_back.away) return -1;
	s_back.placing = TRUE;
	s_back.nearest = FALSE;
	s_back.mission = (UINT)s_moved.stage;
	memcpy(s_back.at, s_moved.at, sizeof s_back.at);
	s_back.angle = (int)me->angleY;
	return s_moved.stage;
}

// A spectator of the event (/spectate: host/online.cpp's HostNetSpectating): this game is in the event's place, its
// player held where they came in, drawn nowhere and told to nobody, and the camera is on one of the event's players
// (Event/PlayerCameraModes.cpp's WatchCamera): the first of it, and at a click or the A button the next
extern "C" int HostNetSpectating(void);
extern "C" int HostNetWatch(int next);
extern "C" int HostMouseClicked(void);   // host/input.cpp
extern "C" int HostFreeCam(void);
extern "C" int HostNetGhostName(int index, char * text, int size);
BOOL NetGhostPlace(int index, D3DVECTOR * at, int * angleY);   // Player/NetGhost.cpp
static BOOL s_watching;
static double s_watchAt;
BOOL NetRaceWatching() { return s_watching && HostNetState() == 3 && HostGameSeconds() - s_watchAt < 0.5; }
BOOL NetRaceWatchView(D3DVECTOR * at, int * angleY) { return NetRaceWatching() && NetGhostPlace(HostNetWatch(0), at, angleY); }

static CPlayerInput * Input() { return (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN); }

// Once the first of a race is in, the others have what is left of a minute (the server's: EventTick). It is shown by the
// game's own countdown, the clock of its timed missions (CMissionClock's kind 2, which the overlay makes), which shows
// the frames of the mission's timer and is red for the last thirty seconds
static void LastMinute(BOOL on, float left) {
	static BOOL shown;
	static double end;
	CMission * running = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	CMissionOverlay * overlay = (CMissionOverlay *)g_lpActMan->GetAction(eACTID_MISSIONOVERLAY);
	if (!on && !shown) return;
	if (running == NULL || overlay == NULL) { if (!on) shown = FALSE; return; }
	if (on) {
		// (the earliest end the server's packets tell of: the late ones would have it go back and forth)
		double now = HostGameSeconds();
		if (!shown || now + left < end) end = now + left;
		running->m_dwOnscreenTimerFrames = end > now ? (DWORD)((end - now) * 60.0) : 0;
		overlay->SetObjects(0x80000000, 0, 1);   // (nothing where it is made already)
	} else {
		running->m_dwOnscreenTimerFrames = 0;
		overlay->SetObjects(0x80000000, 0, 0);
	}
	shown = on;
}

// JSRF_TEST_RACE=n (a test): the player is put past the next section of the track every n ticks, so that the laps go by
static void TestRun(CPlayer * me) {
	static const char * every = getenv("JSRF_TEST_RACE");
	static int tick;
	RacePath * path = g_RacePathManager.paths;
	if (every == NULL || path == NULL || ++tick % atoi(every) != 0) return;
	int count = (int)path->lapLength_MAYBE, next = me->racePathMember->section;
	// through the middle of the next section's gate (the four corners the mission's file has for it: a section's own
	// position is at the gate's foot, which may be far under the floor), from just before it to just past it on the way
	// to the gate after
	CMission * running = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
	if (running == NULL || running->layout->racePathLists.count == 0) return;
	RacePathSource * source = (RacePathSource *)running->layout->racePathLists.offset.p;
	if ((int)source->count != count) return;
	D3DVECTOR a, b;
	for (int i = 0; i < 2; i++) {
		const RaceSectionSource & gate = source->sections[(next + i) % count];
		D3DVECTOR & middle = i ? b : a;
		middle.x = (gate.p0.x + gate.p1.x + gate.p2.x + gate.p3.x) * 0.25f;
		middle.y = (gate.p0.y + gate.p1.y + gate.p2.y + gate.p3.y) * 0.25f;
		middle.z = (gate.p0.z + gate.p1.z + gate.p2.z + gate.p3.z) * 0.25f;
	}
	float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z, length = sqrtf(dx * dx + dy * dy + dz * dz);
	if (length < 1.0f) return;
	float step = 8.0f / length;
	float at[3] = { a.x + dx * step, a.y + dy * step, a.z + dz * step };
	D3DVECTOR was = { a.x - dx * step, a.y - dy * step, a.z - dz * step };
	HostLog("race: the test goes through section %d of %d (lap %d), from %.0f %.0f %.0f where the player was at %.0f %.0f %.0f", next, count,
	        me->racePathMember->lap, was.x, was.y, was.z, me->position.x, me->position.y, me->position.z);
	HostPlayerPlace(at, (int)me->angleY);
	me->lastPosition = was;
}

// JSRF_TEST_RACER=1 (a test): the player is the game's own racer, the one the versus race over this track puts beside too
// few players, on the route its mission has for it. With JSRF_NET_RACE=file (host/online.cpp) that makes the runs that the
// bots of the online world race (tools/races.py)
static void TestRacer(CMission * running, CPlayerInput * input, CPlayer * me) {
	static const char * on = getenv("JSRF_TEST_RACER");
	if (on == NULL || input == NULL || running->layout->playerPaths.count == 0) return;
	// One who has gone nowhere for two seconds is stuck (the racer of the Bottom point of Sewage Facility misses a jump
	// and skates at the stairs after it for ever): a hop up and towards the track's next gate
	static D3DVECTOR held;
	static int still;
	float mx = me->position.x - held.x, my = me->position.y - held.y, mz = me->position.z - held.z;
	if (mx * mx + my * my + mz * mz > 15.0f * 15.0f) held = me->position, still = 0;
	else if (++still >= 120 && running->layout->racePathLists.count > 0) {
		still = 0;
		RacePathSource * source = (RacePathSource *)running->layout->racePathLists.offset.p;
		const RaceSectionSource & gate = source->sections[me->racePathMember->section % source->count];
		float dx = (gate.p0.x + gate.p1.x + gate.p2.x + gate.p3.x) * 0.25f - me->position.x, dz = (gate.p0.z + gate.p1.z + gate.p2.z + gate.p3.z) * 0.25f - me->position.z;
		float length = sqrtf(dx * dx + dz * dz), step = length > 1.0f ? 12.0f / length : 0.0f;
		float at[3] = { me->position.x + dx * step, me->position.y + 14.0f, me->position.z + dz * step };
		HostLog("race: the racer is stuck at %.0f %.0f %.0f: a hop", me->position.x, me->position.y, me->position.z);
		HostPlayerPlace(at, (int)me->angleY);
	}
	if (input->state == 4) return;
	input->playerMember->path = running->layout->playerPaths.offset.p;
	input->state = 4;
	input->StartMemberState(input->playerMember);
	HostLog("race: the game's own racer skates");
}

// A Tagger's Tag, each tick of it in its stage: nobody is held; everyone begins with no cans, and one who was tagged
// is told so by the count the server keeps (the game's own of a hit: the voice, the flash, and no harm)
static BOOL s_tagHere;   // this player is in the stage of the Tagger's Tag they are in
static void TagTick(CPlayer * me, int phase, float left, UINT mission, int at, int index, int racers) {
	int outs = 0, mine = 1000, out = 0;
	HostNetTagMine(&outs, &mine, &out);
	double now = HostGameSeconds();
	(void)left;
	if (phase <= COUNT) {
		s_tag.outs = s_tag.out = 0;
		s_tag.left = 1000;
		s_tag.outAt = s_tag.hitAt = s_tag.voiceAt = 0.0;
		Fresh(me, 0);   // everyone begins with no cans, as in a race, and finds them in the stage
		// and all of the stage's are there to find: those taken before it began (a can of the world is gone for two
		// minutes, in everyone's game) are back as the count ends
		CMission * running = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
		for (UINT i = 0; running != NULL && running->pickupListsAllocated != NULL && i < running->layout->pickupLists.count; i++) {
			PickupList * list = (int)running->pickupListsAllocated[i] > 0 ? (PickupList *)g_lpActMan->GetAction((eACTID)running->pickupListsAllocated[i]) : NULL;
			for (UINT n = 0; list != NULL && n < list->count; n++)
				if (!list->allocatedPickups[n].visible && list->allocatedPickups[n].hideFrames > 60) list->allocatedPickups[n].hideFrames = 60;
		}
		// everyone who came to the stage for it comes in at its door: each goes to their own place on a ring about it
		// as they arrive, so that nobody stands in another. And so does one who stands in another as the countdown begins.
		static BOOL spread;
		BOOL arrived = !s_tagHere && s_back.away;
		s_tagHere = TRUE;
		if (phase < COUNT) spread = FALSE;
		if (arrived || (phase == COUNT && !spread)) {
			if (phase == COUNT) spread = TRUE;
			// JSRF_TEST_TAG_LINE=d (a test, to every game of it alike): in a line from the door, each d behind the next one's back
			static const char * line = getenv("JSRF_TEST_TAG_LINE");
			if (arrived && line != NULL) {
				float to[3] = { me->position.x, me->position.y + 2.0f, me->position.z + (float)atof(line) * (float)index };
				HostPlayerPlace(to, 0);
				HostLog("tag: this player stands %d in the line", index);
			} else if (arrived || NetGhostNear(&me->position, 6.0f, FALSE) >= 0) {
				int turn = index * 65536 / (racers > 2 ? racers : 2);
				float radius = 5.0f + 1.5f * (float)racers, angle = (float)turn * 3.14159265f / 32768.0f;
				float to[3] = { me->position.x + sinf(angle) * radius, me->position.y + 2.0f, me->position.z + cosf(angle) * radius };
				HostPlayerPlace(to, turn);
				HostLog("tag: this player steps %0.f apart from the others", radius);
			}
		}
		return;
	}
	if (phase != PLAY && phase != RESULTS) return;   // (the last one out is told so with the results)
	if (outs > s_tag.outs) s_tag.outAt = now;
	if (mine < s_tag.left) {   // being sprayed: the voice of it as each spray begins
		if (now - s_tag.hitAt > 1.0 && !out) me->PlayReactionVoice1();
		s_tag.hitAt = now;
	}
	// and the paint on this player's own back is what the server counts, as the others see it there
	CSysTagManagerChild * back = me->hasBackTag ? g_lpTagManager.FindTag(me->backTagId) : NULL;
	if (back != NULL && back->maxStamina > 0.0f) {
		float theirs = (float)mine * back->maxStamina / 1000.0f;
		if (back->stamina > theirs) back->stamina = theirs, me->gStamina = theirs;
	}
	if (out) {
		// out, as the versus game has it: down until the game is over, and then the stage is come into again
		CPlayerInput * input = Input();
		if (!s_tag.out) HostLog("tag: this player is out");
		if (input != NULL && me->movementState != MOVESTATE_DEAD) input->state = 11;
		if (!s_back.away) {
			s_back.mission = mission;
			s_back.at[0] = me->position.x, s_back.at[1] = me->position.y, s_back.at[2] = me->position.z;
			s_back.angle = (int)me->angleY;
			s_back.away = TRUE;
			s_back.placing = s_back.nearest = FALSE;
			s_back.to = at;
			s_back.there = TRUE;
		}
	}
	s_tag.outs = outs, s_tag.left = mine, s_tag.out = out;
}

// Each tick of play in a stage of the world (NetDoorsExit): the number of the mission to go to, or -1
void NetItemsTick(CPlayer * me);   // NetItems.cpp
int NetRaceGoes(UINT mission, CPlayer * me, int * place) {
	NetItemsTick(me);
	int track, racers, mine;
	float left;
	int phase = HostNetEvent(&track, &left, &racers, &mine);
	CPlayerInput * input = Input();
	{
		char first[40];
		int lap = 0;
		unsigned time = 0;
		BOOL in = phase == PLAY && mine >= 0 && (int)mission == track && HostNetEventKind() == 0 && HostNetEventRacer(0, first, sizeof first, &lap, &time) && time != 0;
		LastMinute(in, left);
	}
	static BOOL held;
	BOOL down = input != NULL && (g_inputs[0].heldButtonMask & 0x2000) != 0;
	if (down && !held && phase == GATHER) HostNetEventJoin();
	// JSRF_TEST_JOIN=1 (a test): this player joins every event as it gathers
	static const char * joins = getenv("JSRF_TEST_JOIN");
	static double joined;
	if (joins != NULL && phase == GATHER && mine < 0 && HostGameSeconds() - joined > 1.0) joined = HostGameSeconds(), HostNetEventJoin();
	held = down;

	if (s_back.placing && mission == s_back.mission) {
		s_back.placing = FALSE;
		if (s_back.nearest) NearestStart(s_back.at);
		else HostPlayerPlace(s_back.at, s_back.angle);
		s_back.nearest = FALSE;
	}
	// Whoever joins an event has all their health, no item and a fresh back, whatever became of them in the world
	{
		static BOOL was;
		BOOL in = phase != NONE && mine >= 0;
		if (in && !was) Fresh(me, -1);
		was = in;
	}
	if (mine < 0 || phase == NONE) s_quit = FALSE;
	// Nobody of the world has a game over (CMission::startBlockingCall). One with no health left lies there a moment,
	// and comes into the stage again at its place to start that is nearest where they fell. In an event they are out
	// of it: from a race's track they go back to the stage they came from, and its start nearest where they were
	{
		static double since, went;
		double now = HostGameSeconds();
		if (!me->dead) since = 0.0;
		else if (since == 0.0) since = now;
		if (since != 0.0 && now - went > 5.0 && ((me->movementState == MOVESTATE_DEAD && now - since > 2.5) || now - since > 6.0)) {
			UINT to = mission;
			float at[3] = { me->position.x, me->position.y, me->position.z };
			if (mine >= 0 && phase >= TRAVEL && !s_quit) {
				s_quit = TRUE;
				HostNetEventLeave();
				HostLog("this player died in the event, and is out of it");
			}
			if (s_back.away && HostNetTrack((int)mission)) to = s_back.mission, memcpy(at, s_back.at, sizeof at);
			s_back.away = FALSE;
			s_back.placing = s_back.nearest = TRUE;
			s_back.mission = to;
			memcpy(s_back.at, at, sizeof at);
			s_back.angle = (int)me->angleY;
			me->setQuantities(-1, 100, -1);   // (and the health the next stage's player is made with: all of it)
			since = 0.0, went = now;
			s_apart = FALSE;
			*place = 0;
			HostLog("this player has no health left: into mission %u again", to);
			return (int)to;
		}
	}
	// Nobody comes into a stage inside another player: one who finds someone where they came in, in the first
	// seconds there and before they skated off, goes to the nearest free place on a ring about it (each begins
	// looking at their own side of it, so that two who come in at once part). A track has its start line.
	{
		static UINT in = (UINT)-1;
		static double since;
		static D3DVECTOR from;
		static int moves;
		if (mission != in) in = mission, since = HostGameSeconds(), from = me->position, moves = 0;
		float dx = me->position.x - from.x, dz = me->position.z - from.z;
		if (!HostNetTrack((int)mission) && moves < 3 && HostGameSeconds() - since < 3.0 && dx * dx + dz * dz < 36.0f &&
		    NetGhostNear(&me->position, 6.0f, FALSE) >= 0) {
			for (int n = 0; n < 24; n++) {
				int turn = ((HostNetGraffitiId() * 3 + n) % 8) * 8192;
				float radius = 9.0f + 7.0f * (float)(n / 8), angle = (float)turn * 3.14159265f / 32768.0f;
				D3DVECTOR to = { from.x + sinf(angle) * radius, from.y + 2.0f, from.z + cosf(angle) * radius };
				if (NetGhostNear(&to, 6.0f, FALSE) >= 0) continue;
				HostPlayerPlace(&to.x, (int)me->angleY);
				from = to;
				moves++;
				HostLog("this player came in where another stands, and goes %.0f aside", radius);
				break;
			}
		}
	}
	{
		BOOL watch = HostNetSpectating() && mine < 0;
		int here = mission == 94 || mission == 95 || mission == 97 ? 0 : (int)mission;   // (the Garage is one place)
		double now = HostGameSeconds();
		if (watch && here != track) {
			if (!s_back.away) {
				s_back.mission = mission;
				s_back.at[0] = me->position.x, s_back.at[1] = me->position.y, s_back.at[2] = me->position.z;
				s_back.angle = (int)me->angleY;
			}
			s_back.away = TRUE;
			s_back.placing = s_back.nearest = FALSE;
			s_back.to = track;
			s_back.there = FALSE;
			*place = 0;
			HostLog("spectate: to mission %d", track);
			return track;
		}
		if (watch) {
			if (!s_watching) HostLog("spectate: this player watches the event");
			s_watching = TRUE;
			s_watchAt = now;
			s_apart = TRUE, s_apartAt = now;   // (and meets nobody's body)
			if (input != NULL) input->setSomeFieldToOne();   // held: the pad is not the player's
			static double clicked;
			BOOL click = HostMouseClicked() || (g_inputs[0].pressedButtonMask & 4) != 0;
			if (click && !HostFreeCam() && now - clicked > 0.2) clicked = now, HostNetWatch(1);
			return -1;
		}
		if (s_watching) {   // over, or they asked to leave: back to where they were
			s_watching = FALSE;
			HostLog("spectate: over");
			if (s_back.away) {
				s_back.away = FALSE;
				s_back.placing = TRUE;
				s_back.nearest = FALSE;
				*place = 0;
				return (int)s_back.mission;
			}
		}
	}
	BOOL racing = mine >= 0 && phase >= TRAVEL && !s_quit;
	if (!racing) s_tagHere = FALSE;
	s_apart = racing && HostNetEventKind() == 0 && (int)mission == track && (phase <= COUNT || (phase == PLAY && Since() < 5.0));
	s_apartAt = HostGameSeconds();
	// The mode the game is in is its mission's first flag word (the HUD's parts and the markers: CMission::SetGameFlags).
	// An event is played in the versus game's mode of its kind, with the word of that game's own missions (City Rush
	// 20xx, Tagger's Tag 28xx); the world in its stage's, with the markers of what a player locks on to (0x40000),
	// which the Garage's has and the streets' have not: the other players are there to boost at.
	{
		CMission * running = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
		static UINT of = (UINT)-1, own;
		if (running != NULL && running->layout != NULL) {
			if (running->missionId != of) of = running->missionId, own = running->layout->missionFlags[0];
			BOOL here = (int)mission == track || (track == 0 && (mission == 94 || mission == 95 || mission == 97));
			BOOL playing = racing && phase >= COUNT && here;
			UINT want = !playing ? own | 0x40000 : HostNetEventKind() == 1 ? 0x8D640200 : 0x8DE70600;
			// A can taken is back in two minutes in a stage of the world, as in the versus game's Tagger's Tag, where
			// two to four play. Here any number do, each of whose games loses the can another took: in a Tagger's Tag
			// of the world one is back in fifteen seconds (PickupList::Exec1Default, NetItems.cpp)
			DWORD back = playing && HostNetEventKind() == 1 ? 15 : running->layout->global19FValue_MAYBE;
			if (g_lpActMan->GetGlobal((eGLOBAL)0x19F) != back) g_lpActMan->SetGlobal((eGLOBAL)0x19F, back);
			if (running->layout->missionFlags[0] != want) {
				running->layout->missionFlags[0] = want;
				if (g_lpActMan->GetGlobal(eGLOBAL_MISSIONFLAGS1) != 0) running->SetGameFlags();
				HostLog("mode: the mission's flags are %08x", want);
			}
		}
	}
	BOOL tag = phase != NONE && HostNetEventKind() == 1;
	// (the Garage is one place, whichever of its missions the game is in: Player/NetGhost.cpp)
	int at = (tag || (s_back.away && s_back.to == 0)) && (mission == 94 || mission == 95 || mission == 97) ? 0 : (int)mission;
	if (tag) {
		if (racing && phase <= COUNT && at != track) {
			if (!s_back.away) {
				s_back.mission = mission;
				s_back.at[0] = me->position.x, s_back.at[1] = me->position.y, s_back.at[2] = me->position.z;
				s_back.angle = (int)me->angleY;
			}
			s_back.away = TRUE;
			s_back.placing = s_back.nearest = FALSE;
			s_back.to = track;
			s_back.there = FALSE;
			*place = 0;
			HostLog("tag: to mission %d", track);
			return track;
		}
		if (racing && at == track) {
			TagTick(me, phase, left, mission, at, mine, racers);
			return -1;
		}
	}
	if (s_back.away && at == s_back.to) s_back.there = TRUE;
	if (s_back.away && s_back.there && !racing && !HostNetTrack((int)mission) && at != s_back.to) s_back.away = FALSE;   // (they left the stage of a Tagger's Tag on their own)
	if (tag && !(s_back.away && !racing)) return -1;
	if (!tag && ((int)mission != track || !s_back.away)) {
		if (racing && phase <= COUNT && (int)mission != track) {
			s_back.away = TRUE;
			s_back.placing = s_back.nearest = FALSE;
			s_back.mission = mission;
			s_back.to = track;
			s_back.there = FALSE;
			s_back.at[0] = me->position.x, s_back.at[1] = me->position.y, s_back.at[2] = me->position.z;
			s_back.angle = (int)me->angleY;
			*place = HostNetEventGrid();
			HostLog("race: to the track, place %d", *place);
			return track;
		}
		if (s_back.away && !racing && (HostNetTrack((int)mission) || at == s_back.to)) {
			// (another event has begun already)
		} else {
			return -1;
		}
	}
	if (!racing) {   // over, or out of it
		s_back.away = FALSE;
		s_back.placing = TRUE;
		s_back.nearest = FALSE;
		*place = 0;
		HostLog("race: back to mission %u", s_back.mission);
		return (int)s_back.mission;
	}
	// On the track: held on the line until the moment the race is played, the same on every machine (Since); then each
	// tick how far this player has come, their time once they are done (by that clock), and their place among the
	// racers by how far each has come (HostNetEventRank: the others' states have it, sixty times a second)
	CSysRacePathManagerMember * path = me->racePathMember;
	double since = Since();
	if (phase <= COUNT || since < 0.0) {
		s_time = 0;
		HostNetEventRun(0, 0, 0);
		Fresh(me, 0);   // every racer begins with no cans, whatever they had where they came from
		if (input != NULL) input->setSomeFieldToOne();   // held on the line: the pad is not read this tick
	} else if (phase == PLAY && s_time == 0 && path != NULL) {
		static int lap = -1;
		TestRacer((CMission *)g_lpActMan->GetAction(eACTID_MISSION), input, me);
		TestRun(me);
		if (path->lap != lap) HostLog("race: lap %d, section %d, %.3f s in", lap = path->lap, path->section, since);
		if (path->lap >= HostNetEventLaps()) s_time = (unsigned)(since * 1000.0) + 1;
		HostNetEventRun(path->lap, path->section, s_time);
	}
	if (phase >= COUNT && path != NULL) {   // what the versus game's HUD shows: the place, the lap, and of how many
		CMission * running = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
		if (running != NULL) running->pauseOptions.pauseGameType = HostNetEventLaps();
		float gate = 0.0f;
		if (running != NULL && running->layout->racePathLists.count > 0) {
			RacePathSource * source = (RacePathSource *)running->layout->racePathLists.offset.p;
			if (source->count > 0) {
				const RaceSectionSource & g = source->sections[(UINT)path->section % source->count];
				float dx = (g.p0.x + g.p1.x + g.p2.x + g.p3.x) * 0.25f - me->position.x, dy = (g.p0.y + g.p1.y + g.p2.y + g.p3.y) * 0.25f - me->position.y;
				float dz = (g.p0.z + g.p1.z + g.p2.z + g.p3.z) * 0.25f - me->position.z;
				gate = sqrtf(dx * dx + dy * dy + dz * dz);
			}
		}
		me->rank = HostNetEventRank(path->lap, path->section, gate);
		// JSRF_TEST_PLACE=n (a test): the place the HUD shows
		static const char * place = getenv("JSRF_TEST_PLACE");
		if (place != NULL) me->rank = atoi(place);
		me->lap = path->lap < HostNetEventLaps() ? (path->lap < 0 ? 0 : path->lap) : HostNetEventLaps() - 1;
	}
	return -1;
}

// ---- what is shown ----
static void Centred(float y, float scale, DWORD colour, char * text) {
	float x = 320.0f - TextStringWidth(scale, text) * 0.5f;
	drawText(x + 1.5f, y + 1.5f, 1.1f, 0xC0000000, scale, scale, text);
	drawText(x, y, 1.1f, colour, scale, scale, text);
}

// A text at x from the window's left edge, with its shadow
static void At(float x, float y, float scale, DWORD colour, char * text) {
	x += HudWindowDx(-1);
	drawText(x + 1.0f, y + 1.0f, 1.1f, 0xC0000000, scale, scale, text);
	drawText(x, y, 1.1f, colour, scale, scale, text);
}

// A row of a list: what comes before a racer's name, the name in that racer's own colour (HostNetEventRacerColour;
// the row's where they have none) and what comes after it
extern "C" unsigned HostNetEventRacerColour(int index);
static void Row(float x, float y, float scale, DWORD colour, int racer, char * before, char * name, char * after) {
	unsigned own = HostNetEventRacerColour(racer);
	At(x, y, scale, colour, before);
	x += TextStringWidth(scale, before);
	At(x, y, scale, own ? (colour & 0xFF000000) | own : colour, name);
	x += TextStringWidth(scale, name);
	At(x, y, scale, colour, after);
}

static void Clock(char * text, unsigned ms) { sprintf(text, "%u:%02u.%02u", ms / 60000, ms / 1000 % 60, ms / 10 % 100); }

void NetRaceHud() {
	static const DWORD WHITE = 0xFFFFFFFF, YELLOW = 0xFFFFE040;
	int track, racers, mine;
	float left;
	if (HostNetState() != 3 || !HostInStory()) return;
	int phase = HostNetEvent(&track, &left, &racers, &mine);
	if (phase == NONE || (mine < 0 && phase != GATHER && !NetRaceWatching())) return;
	if (Input() == NULL || g_lpActMan->GetAction((eACTID)0x1167) != NULL) return;   // not in play; the pause screen
	char text[160], clock[32], name[40];
	if (NetRaceWatching()) {   // a spectator: whom they watch, and how to watch another
		if (HostNetGhostName(HostNetWatch(0), name, sizeof name)) sprintf(text, "SPECTATING %s", name);
		else strcpy(text, "SPECTATING");
		Centred(392.0f, 0.7f, 0xFFFFE040, text);
		strcpy(text, "Click or A: next player    /spectate: leave");
		Centred(414.0f, 0.45f, 0xFFFFFFFF, text);
		if (phase == RESULTS) {
			strcpy(text, HostNetEventKind() == 1 ? "TAGGER'S TAG RESULTS" : "CITY RUSH RESULTS");
			At(24.0f, 70.0f, 0.7f, 0xFFFFE040, text);
			for (int i = 0; i < racers && i < 16; i++) {
				int lap = 0;
				unsigned time = 0;
				if (!HostNetEventRacer(i, name, sizeof name, &lap, &time)) break;
				if (time) Clock(clock, time);
				else clock[0] = 0;
				char after[40];
				sprintf(text, "%d  ", i + 1);
				sprintf(after, "  %s", clock);
				Row(24.0f, 94.0f + 17.0f * (float)i, 0.55f, 0xFFFFFFFF, i, text, name, after);
			}
		}
		return;
	}
	BOOL tag = HostNetEventKind() == 1;
	if (phase == GATHER) {
		int seconds = (int)left + 1;
		HostNetEventTitle(text, sizeof text);
		Centred(132.0f, 0.55f, WHITE, text);
		if (mine < 0) sprintf(text, "Press J or D-pad down to join   %d:%02d", seconds / 60, seconds % 60);
		else sprintf(text, tag ? "You're in! %d player%s   %d:%02d" : "You're in! %d racer%s   %d:%02d", racers, racers == 1 ? "" : "s", seconds / 60, seconds % 60);
		Centred(150.0f, 0.65f, YELLOW, text);
		// the bet on it (host/netwire.h's cash), typed in the chat: the stake large, from green at $10 through yellow at
		// $100 to red at $1000 as it grows (by its tens, smoothly), swelling and flashing a moment when it is raised
		int stake = 0, bets = 0, in = 0;
		static int seen;
		static double raisedAt = -10.0;
		if (!HostNetEventBet(&stake, &bets, &in)) {
			seen = 0;
			strcpy(text, "Type /bet AMOUNT to bet on yourself");
			Centred(172.0f, 0.5f, WHITE, text);
			return;
		}
		if (stake > seen) raisedAt = HostGameSeconds();
		seen = stake;
		float u = (log10f((float)(stake > 1 ? stake : 1)) - 1.0f) / 2.0f;
		u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
		static const float green[3] = { 64, 224, 96 }, yellow[3] = { 255, 224, 64 }, red[3] = { 255, 64, 64 };
		const float * from = u < 0.5f ? green : yellow, * to = u < 0.5f ? yellow : red;
		float f = u < 0.5f ? u * 2.0f : (u - 0.5f) * 2.0f;
		DWORD colour = 0xFF000000;
		for (int c = 0; c < 3; c++) colour |= (DWORD)(from[c] + (to[c] - from[c]) * f) << (16 - 8 * c);
		float since = (float)(HostGameSeconds() - raisedAt), scale = 0.9f;
		if (since >= 0.0f && since < 1.0f) {
			float k = 1.0f - since;
			scale *= 1.0f + 0.5f * k * k;
			if ((int)(since * 12.0f) % 2 == 0) colour = WHITE;
		}
		sprintf(text, "$$%d", stake);
		Centred(176.0f - 9.0f * scale, scale, colour, text);
		if (in) sprintf(text, "You're in the bet. The pot is $$%d. /bet MORE raises it", stake * bets);
		else sprintf(text, "The pot is $$%d. Type /bet to match it, /bet MORE to raise it", stake * bets);
		Centred(196.0f, 0.5f, WHITE, text);
		return;
	}
	if (phase == TRAVEL) {
		strcpy(text, "Waiting for the others...");
		Centred(110.0f, 0.65f, YELLOW, text);
		return;
	}
	// (the countdown is to the moment the event is played, the same on every machine, not to when the server's word of
	// it comes, which is later by what the way here takes: Since)
	double run = Since();
	if (phase == COUNT && run > -100.0) left = run < 0.0 ? (float)-run : 0.0f;
	if (phase == COUNT) {
		int seconds = (int)left + 1;
		sprintf(text, seconds > 3 ? "GET READY" : "%d", seconds);
		Centred(150.0f, seconds > 3 ? 1.6f : 3.0f, YELLOW, text);
		return;
	}
	unsigned done = s_time;
	if (phase == PLAY && run >= 0.0 && run < 1.2) {
		strcpy(text, "GO!");
		Centred(150.0f, 3.0f, YELLOW, text);
	}
	if (tag) {
		// what this player's own back has left and whether they are out (the server's count: the others' are on their
		// backs), and with the results everyone's standing, the best first
		int outs = 0, back = 1000, out = 0;
		HostNetTagMine(&outs, &back, &out);
		if (out) {
			strcpy(text, "TAGGED OUT!");
			Centred(190.0f, 1.6f, 0xFFFF5040, text);
		}
		float y = 70.0f;
		if (phase < RESULTS && !out) {
			// above the health bar (the game's gauge 0, at 395, 42 of the picture, 190.5 wide), from the window's right
			// edge as it is
			float part = (float)back / 1000.0f;
			float x = 395.0f + HudDx(1);
			strcpy(text, "YOUR TAG");
			drawText(x + 1.0f, 17.0f, 1.1f, 0xC0000000, 0.45f, 0.45f, text);
			drawText(x, 16.0f, 1.1f, WHITE, 0.45f, 0.45f, text);
			NetHudBar(x, 31.0f, 190.5f, 7.0f, part, part > 0.34f ? 0xFF40E060 : 0xFFFF5040);
		}
		int seconds = (int)left + 1;
		(void)seconds;   // (the versus game shows no clock: the game is over when one is left, or after TAG_MINUTES)
		if (phase == RESULTS) {
			strcpy(text, "TAGGER'S TAG RESULTS");
			At(24.0f, y, 0.7f, YELLOW, text);
		}
		y += 24.0f;
		for (int i = 0; i < racers && phase == RESULTS; i++) {
			int tags = 0;
			unsigned time = 0;
			if (i >= 16 && i != mine) continue;   // (the first sixteen, and this player wherever they stand)
			if (!HostNetEventRacer(i, name, sizeof name, &tags, &time)) break;
			int part = 1000, out = 0;
			HostNetTagRacer(i, &part, &out);
			char after[8];
			sprintf(text, "%d  ", i + 1);
			strcpy(after, out ? "  OUT" : "");
			Row(24.0f, y, 0.55f, i == mine ? YELLOW : out ? 0xFF909090 : WHITE, i, text, name, after);
			y += 17.0f;
		}
		return;
	}
	float y = 70.0f;
	if (phase == PLAY) {
		int lap = 0;
		unsigned time = 0;
		HostNetEventRacer(mine, name, sizeof name, &lap, &time);
		Clock(clock, done ? done : run > 0.0 ? (unsigned)(run * 1000.0) : 0);
		if (done) sprintf(text, "FINISHED  %s", clock);
		else strcpy(text, clock);
		At(24.0f, y, 0.7f, YELLOW, text);
		y += 24.0f;
	} else {
		strcpy(text, "CITY RUSH RESULTS");
		At(24.0f, y, 0.7f, YELLOW, text);
		y += 24.0f;
	}
	for (int i = 0; i < racers && i < 16 && phase == RESULTS; i++) {
		int lap = 0;
		unsigned time = 0;
		if (!HostNetEventRacer(i, name, sizeof name, &lap, &time)) break;
		if (time) Clock(clock, time);
		else if (phase == RESULTS) strcpy(clock, "did not finish");
		else clock[0] = 0;
		char after[40];
		sprintf(text, "%d  ", i + 1);
		sprintf(after, "  %s", clock);
		Row(24.0f, y, 0.55f, i == mine ? YELLOW : WHITE, i, text, name, after);
		y += 17.0f;
	}
	if (mine >= 16 && phase == RESULTS) {   // (the first sixteen, and this player wherever they stand)
		int lap = 0;
		unsigned time = 0;
		if (HostNetEventRacer(mine, name, sizeof name, &lap, &time)) {
			if (time) Clock(clock, time);
			else clock[0] = 0;
			char after[40];
			sprintf(text, "%d  ", mine + 1);
			sprintf(after, "  %s", clock);
			Row(24.0f, y, 0.55f, YELLOW, mine, text, name, after);
		}
	}
}
