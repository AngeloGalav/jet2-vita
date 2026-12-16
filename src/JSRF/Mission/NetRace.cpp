/* JSRF PC port: a race in the online world (host/netwire.h's events; the server runs it). Whoever joined is taken to the
track from wherever they are, as by an exit, is held on the line until all are there and the count is over, and is put
back where they were when it ends. The laps are the game's own: the track's path, which the mission made
(NetDoors.cpp), counts them for the player (CPlayer::racePathMember). */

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
extern "C" int  HostNetEventLaps(void);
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

static struct { BOOL away, placing; UINT mission; float at[3]; int angle; } s_back;   // where this player was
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
	const D3DVECTOR & a = path->sections[next % count].position, & b = path->sections[(next + 1) % count].position;
	float at[3] = { (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f };
	D3DVECTOR was = me->position;
	HostPlayerPlace(at, (int)me->angleY);
	me->lastPosition = was;
}

// JSRF_TEST_RACER=1 (a test): the player is the game's own racer, the one the versus race over this track puts beside too
// few players, on the route its mission has for it. With JSRF_NET_RACE=file (host/online.cpp) that makes the runs that the
// bots of the online world race (tools/races.py)
static void TestRacer(CMission * running, CPlayerInput * input) {
	static const char * on = getenv("JSRF_TEST_RACER");
	if (on == NULL || input == NULL || input->state == 4 || running->layout->playerPaths.count == 0) return;
	input->playerMember->path = running->layout->playerPaths.offset.p;
	input->state = 4;
	input->StartMemberState(input->playerMember);
	HostLog("race: the game's own racer skates");
}

// Each tick of play in a stage of the world (NetDoorsExit): the number of the mission to go to, or -1
int NetRaceGoes(UINT mission, CPlayer * me, int * place) {
	int track, racers, mine;
	float left;
	int phase = HostNetEvent(&track, &left, &racers, &mine);
	CPlayerInput * input = Input();
	static BOOL held;
	BOOL down = input != NULL && (g_inputs[0].heldButtonMask & 0x2000) != 0;
	if (down && !held && phase == GATHER) HostNetEventJoin();
	held = down;

	if (s_back.placing && mission == s_back.mission) {
		s_back.placing = FALSE;
		HostPlayerPlace(s_back.at, s_back.angle);
	}
	BOOL racing = mine >= 0 && phase >= TRAVEL;
	if ((int)mission != track || !s_back.away) {
		if (racing && phase <= COUNT && (int)mission != track) {
			s_back.away = TRUE;
			s_back.placing = FALSE;
			s_back.mission = mission;
			s_back.at[0] = me->position.x, s_back.at[1] = me->position.y, s_back.at[2] = me->position.z;
			s_back.angle = (int)me->angleY;
			static const char * grid = getenv("JSRF_TEST_GRID");   // (a test: the place on the line)
			*place = (grid ? atoi(grid) : HostNetEventGrid()) % 4;
			HostLog("race: to the track, place %d", *place);
			return track;
		}
		if (s_back.away && !racing && (mission == 82 || mission == 83)) {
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
		if (input != NULL) input->setSomeFieldToOne();   // held on the line: the pad is not read this tick
	} else if (phase == PLAY && s_time == 0) {
		static int lap = -1;
		TestRacer((CMission *)g_lpActMan->GetAction(eACTID_MISSION), input);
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
	if (phase == GATHER) {
		int seconds = (int)left + 1;
		HostNetEventTitle(text, sizeof text);
		Centred(132.0f, 0.55f, WHITE, text);
		if (mine < 0) sprintf(text, "Press J or D-pad down to join   %d:%02d", seconds / 60, seconds % 60);
		else sprintf(text, "You're in! %d racer%s   %d:%02d", racers, racers == 1 ? "" : "s", seconds / 60, seconds % 60);
		Centred(150.0f, 0.65f, YELLOW, text);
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
	HostForceHudSide(-1);
	float y = 70.0f;
	if (phase == PLAY) {
		int lap = 0;
		unsigned time = 0;
		HostNetEventRacer(mine, name, sizeof name, &lap, &time);
		Clock(clock, s_time ? s_time : run > 0.0 ? (unsigned)(run * 1000.0) : 0);
		if (s_time) sprintf(text, "FINISHED  %s", clock);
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
	HostForceHudSide(0);
}
