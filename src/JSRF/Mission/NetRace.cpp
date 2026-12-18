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
#include "RacePathManager.hpp"
#include "../Event/Action.hpp"
#include "../Event/CEventCamera.hpp"
#include "../Hud/CTextBox.hpp"
#include "../Player/CPlayer.hpp"
#include "../Input/PadHost.hpp"

enum { NONE, GATHER, TRAVEL, COUNT, PLAY, RESULTS };   // netwire.h's EventPhase
extern "C" int  HostNetState(void);   // host/online.cpp, as the rest
extern "C" int  HostNetEvent(int * mission, float * left, int * racers, int * me);
extern "C" int  HostNetEventGrid(void);
extern "C" int  HostNetEventKind(void);        // 0 a race, 1 a Tagger's Tag
extern "C" int  HostNetTagMine(int * outs, int * left, int * out);
extern "C" int  HostNetTagRacer(int index, int * left, int * out);
void NetHudBar(float x, float y, float width, float height, float part, DWORD colour);   // Hud/GangWar.cpp
extern "C" int  HostNetEventBet(int * stake, int * bets, int * mine);
extern "C" int  HostNetEventLaps(void);
extern "C" int  HostNetTrack(int mission);
extern "C" void HostNetEventTitle(char * text, int size);
extern "C" int  HostNetEventRacer(int index, char * name, int size, int * lap, unsigned * time);
extern "C" void HostNetEventJoin(void);
extern "C" void HostNetEventRun(int lap, int section, unsigned time);
extern "C" int  HostInStory(void);             // host/start.cpp
double HostGameSeconds();                      // host/device.cpp
extern "C" int  HostPlayerPlace(const float * at, int angleY);   // Player/CPlayer.cpp
extern "C" void HostForceHudSide(int side);    // host/device.cpp
extern void HostLog(const char * format, ...);
float TextStringWidth(float scaleFactor, char * text);

static struct { BOOL away, placing; UINT mission; float at[3]; int angle; int to; BOOL there; } s_back;   // where this player was, and where they went
// A Tagger's Tag: how many this player put out and when the last, what their back had left, when it was last sprayed
// and when the player last said so, and whether they are out
static struct { int outs, left, out; double outAt, hitAt, voiceAt; } s_tag;
static double s_go;        // the clock at the start
static unsigned s_time;    // this player's, once done

static CPlayerInput * Input() { return (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN); }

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

// A Tagger's Tag, each tick of it in its stage: nobody is held; everyone has cans to begin with, and one who was tagged
// is told so by the count the server keeps (the game's own of a hit: the voice, the flash, and no harm)
static void TagTick(CPlayer * me, int phase, float left, UINT mission, int at) {
	int outs = 0, mine = 1000, out = 0;
	HostNetTagMine(&outs, &mine, &out);
	double now = HostGameSeconds();
	if (phase <= COUNT) {
		s_go = now + left;
		s_tag.outs = s_tag.out = 0;
		s_tag.left = 1000;
		s_tag.outAt = s_tag.hitAt = s_tag.voiceAt = 0.0;
		if (me->cans < 10) me->cans = 10;
		return;
	}
	if (phase != PLAY && phase != RESULTS) return;   // (the last one out is told so with the results)
	if (outs > s_tag.outs) s_tag.outAt = now;
	if (mine < s_tag.left) {   // being sprayed: the voice of it as each spray begins
		if (now - s_tag.hitAt > 1.0 && !out) me->PlayReactionVoice1();
		s_tag.hitAt = now;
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
			s_back.placing = FALSE;
			s_back.to = at;
			s_back.there = TRUE;
		}
	}
	s_tag.outs = outs, s_tag.left = mine, s_tag.out = out;
}

// Each tick of play in a stage of the world (NetDoorsExit): the number of the mission to go to, or -1
void NetItemsTick(CPlayer * me);   // NetItems.cpp
void NetRivalsTick(BOOL held, unsigned elapsed, int grid);
int NetRaceGoes(UINT mission, CPlayer * me, int * place) {
	NetItemsTick(me);
	int track, racers, mine;
	float left;
	int phase = HostNetEvent(&track, &left, &racers, &mine);
	CPlayerInput * input = Input();
	// the game's own racers, where this game has them (Player/NetGhost.cpp): none when it is in no race
	NetRivalsTick(phase <= COUNT, phase >= PLAY ? (unsigned)((HostGameSeconds() - s_go) * 1000.0) : 0, HostNetEventGrid());
	static BOOL held;
	BOOL down = input != NULL && (g_inputs[0].heldButtonMask & 0x2000) != 0;
	if (down && !held && phase == GATHER) HostNetEventJoin();
	held = down;

	if (s_back.placing && mission == s_back.mission) {
		s_back.placing = FALSE;
		HostPlayerPlace(s_back.at, s_back.angle);
	}
	BOOL racing = mine >= 0 && phase >= TRAVEL;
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
			s_back.placing = FALSE;
			s_back.to = track;
			s_back.there = FALSE;
			*place = 0;
			HostLog("tag: to mission %d", track);
			return track;
		}
		if (racing && at == track) {
			TagTick(me, phase, left, mission, at);
			return -1;
		}
	}
	if (s_back.away && at == s_back.to) s_back.there = TRUE;
	if (s_back.away && s_back.there && !racing && !HostNetTrack((int)mission) && at != s_back.to) s_back.away = FALSE;   // (they left the stage of a Tagger's Tag on their own)
	if (tag && !(s_back.away && !racing)) return -1;
	if (!tag && ((int)mission != track || !s_back.away)) {
		if (racing && phase <= COUNT && (int)mission != track) {
			s_back.away = TRUE;
			s_back.placing = FALSE;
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
		*place = 0;
		HostLog("race: back to mission %u", s_back.mission);
		return (int)s_back.mission;
	}
	CSysRacePathManagerMember * path = me->racePathMember;
	if (phase <= COUNT) {
		s_go = HostGameSeconds() + left;
		s_time = 0;
		HostNetEventRun(0, 0, 0);
		me->cans = 0;   // every racer begins with none, whatever they had where they came from
		if (input != NULL) input->setSomeFieldToOne();   // held on the line: the pad is not read this tick
	} else if (phase == PLAY && s_time == 0) {
		static int lap = -1;
		TestRacer((CMission *)g_lpActMan->GetAction(eACTID_MISSION), input, me);
		TestRun(me);
		if (path->lap != lap) HostLog("race: lap %d, section %d", lap = path->lap, path->section);
		if (path->lap >= HostNetEventLaps()) s_time = (unsigned)((HostGameSeconds() - s_go) * 1000.0);
		HostNetEventRun(path->lap, path->section, s_time);
	}
	return -1;
}

// ---- what is shown ----
static void Centred(float y, float scale, DWORD colour, char * text) {
	float x = 320.0f - TextStringWidth(scale, text) * 0.5f;
	drawText(x + 1.5f, y + 1.5f, 1.1f, 0xC0000000, scale, scale, text);
	drawText(x, y, 1.1f, colour, scale, scale, text);
}

static void At(float x, float y, float scale, DWORD colour, char * text) {
	drawText(x + 1.0f, y + 1.0f, 1.1f, 0xC0000000, scale, scale, text);
	drawText(x, y, 1.1f, colour, scale, scale, text);
}

static void Clock(char * text, unsigned ms) { sprintf(text, "%u:%02u.%02u", ms / 60000, ms / 1000 % 60, ms / 10 % 100); }

void NetRaceHud() {
	static const DWORD WHITE = 0xFFFFFFFF, YELLOW = 0xFFFFE040;
	int track, racers, mine;
	float left;
	if (HostNetState() != 3 || !HostInStory()) return;
	int phase = HostNetEvent(&track, &left, &racers, &mine);
	if (phase == NONE || (mine < 0 && phase != GATHER)) return;
	if (Input() == NULL || g_lpActMan->GetAction((eACTID)0x1167) != NULL) return;   // not in play; the pause screen
	char text[160], clock[32], name[40];
	BOOL tag = HostNetEventKind() == 1;
	if (phase == GATHER) {
		int seconds = (int)left + 1;
		HostNetEventTitle(text, sizeof text);
		Centred(132.0f, 0.55f, WHITE, text);
		if (mine < 0) sprintf(text, "Press J or D-pad down to join   %d:%02d", seconds / 60, seconds % 60);
		else sprintf(text, tag ? "You're in! %d player%s   %d:%02d" : "You're in! %d racer%s   %d:%02d", racers, racers == 1 ? "" : "s", seconds / 60, seconds % 60);
		Centred(150.0f, 0.65f, YELLOW, text);
		// the bet on it (host/netwire.h's cash): typed in the chat
		int stake = 0, bets = 0, in = 0;
		if (!HostNetEventBet(&stake, &bets, &in)) strcpy(text, "Type /bet 100 to bet on yourself");
		else if (in) sprintf(text, "You bet $$%d. The pot is $$%d", stake, stake * bets);
		else sprintf(text, "The bet is $$%d, the pot $$%d. Type /bet to match it", stake, stake * bets);
		Centred(172.0f, 0.5f, WHITE, text);
		return;
	}
	if (phase == TRAVEL) {
		strcpy(text, "Waiting for the others...");
		Centred(110.0f, 0.65f, YELLOW, text);
		return;
	}
	if (phase == COUNT) {
		int seconds = (int)left + 1;
		sprintf(text, seconds > 3 ? "GET READY" : "%d", seconds);
		Centred(150.0f, seconds > 3 ? 1.6f : 3.0f, YELLOW, text);
		return;
	}
	double run = HostGameSeconds() - s_go;
	if (phase == PLAY && run >= 0.0 && run < 1.2) {
		strcpy(text, "GO!");
		Centred(150.0f, 3.0f, YELLOW, text);
	}
	if (tag) {
		// the time left, and what everyone's back has left, the best first; and what just happened to this player
		double now = HostGameSeconds();
		if (s_tag.out) {
			strcpy(text, "TAGGED OUT!");
			Centred(190.0f, 1.6f, 0xFFFF5040, text);
		} else if (phase == PLAY && s_tag.outAt != 0.0 && now - s_tag.outAt < 2.0) {
			strcpy(text, "TAGGED THEM OUT!");
			Centred(190.0f, 1.4f, YELLOW, text);
		}
		HostForceHudSide(-1);
		float y = 70.0f;
		int seconds = (int)left + 1;
		if (phase == PLAY) sprintf(text, "TAGGER'S TAG  %d:%02d", seconds / 60, seconds % 60);
		else strcpy(text, "TAGGER'S TAG RESULTS");
		At(24.0f, y, 0.7f, YELLOW, text);
		y += 24.0f;
		for (int i = 0; i < racers; i++) {
			int tags = 0;
			unsigned time = 0;
			if (i >= 8 && i != mine) continue;   // (the first eight, and this player wherever they stand)
			if (!HostNetEventRacer(i, name, sizeof name, &tags, &time)) break;
			int part = 1000, out = 0;
			HostNetTagRacer(i, &part, &out);
			if (out) sprintf(text, "%d  %s  OUT", i + 1, name);
			else sprintf(text, "%d  %s", i + 1, name);
			At(24.0f, y, 0.55f, i == mine ? YELLOW : out ? 0xFF909090 : WHITE, text);
			y += 17.0f;
			if (!out) {
				NetHudBar(40.0f, y, 150.0f, 7.0f, part / 1000.0f, part <= 300 ? 0xFFFF5040 : i == mine ? 0xFFFFD020 : 0xFFE0E0E0);
				y += 13.0f;
			}
		}
		HostForceHudSide(0);
		return;
	}
	HostForceHudSide(-1);
	float y = 70.0f;
	if (phase == PLAY) {
		int lap = 0;
		unsigned time = 0;
		HostNetEventRacer(mine, name, sizeof name, &lap, &time);
		Clock(clock, s_time ? s_time : run > 0.0 ? (unsigned)(run * 1000.0) : 0);
		if (s_time) sprintf(text, "FINISHED  %s", clock);
		else if (HostNetEventLaps() < 2) strcpy(text, clock);   // (a race of one lap has no laps to count)
		else sprintf(text, "LAP %d/%d  %s", lap + 1 > HostNetEventLaps() ? HostNetEventLaps() : lap + 1, HostNetEventLaps(), clock);
		At(24.0f, y, 0.7f, YELLOW, text);
		y += 24.0f;
	} else {
		strcpy(text, "CITY RUSH RESULTS");
		At(24.0f, y, 0.7f, YELLOW, text);
		y += 24.0f;
	}
	for (int i = 0; i < racers && i < 8; i++) {
		int lap = 0;
		unsigned time = 0;
		if (!HostNetEventRacer(i, name, sizeof name, &lap, &time)) break;
		if (time) Clock(clock, time);
		else if (phase == RESULTS) strcpy(clock, "did not finish");
		else clock[0] = 0;
		sprintf(text, "%d  %s  %s", i + 1, name, clock);
		At(24.0f, y, 0.55f, i == mine ? YELLOW : WHITE, text);
		y += 17.0f;
	}
	if (mine >= 8) {   // (the first eight, and this player wherever they stand)
		int lap = 0;
		unsigned time = 0;
		if (HostNetEventRacer(mine, name, sizeof name, &lap, &time)) {
			if (time) Clock(clock, time);
			else clock[0] = 0;
			sprintf(text, "%d  %s  %s", mine + 1, name, clock);
			At(24.0f, y, 0.55f, YELLOW, text);
		}
	}
	HostForceHudSide(0);
}
