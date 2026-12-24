// JSRF_START=title: past the logos and the warning at boot to the title screen.
// JSRF_START="chapter,mission,character": past the logos and the title straight into that mission, the way New Game
// goes into chapter 1, mission 1 with Yoyo. Missions are Media\Mission\mssnCCMM.bin (1,0 the Garage, 1,10 Dogenzaka
// Hill, 1,20 Shibuya Terminal); characters 0 Beat, 1 Corn, 2 Gum, 3 Combo, 4 Rhyth, 5 Soda, 6 Yoyo.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "video.h"
#include "net.h"

struct CActBase;
enum eGLOBAL {};
enum eACTID {};
// The game's DWORD: its long is 32 bits on every system, which the other systems' own long is not
#ifdef _WIN32
typedef unsigned long GameDword;
#else
typedef unsigned int GameDword;
#endif
struct CActMan {
	void SetGlobal(eGLOBAL id, GameDword value);
	GameDword GetGlobal(eGLOBAL id);
	CActBase * GetAction(eACTID id);
};
extern CActMan * g_lpActMan;
extern "C" int * HostSequenceMethod(CActBase * sequence);   // CActSequence::m_NextMethod (src/JSRF/Event/HostGlue.cpp)

enum {
	GLOBAL_CHAPTER = 2, GLOBAL_MISSION = 3, GLOBAL_MENUMISSION = 6, GLOBAL_CHARID_P1 = 13, GLOBAL_SPAWNPOS = 77, GLOBAL_TITLEMENUSELECTION = 460,
	SEQUENCE_LOADLOGOS = 6, SEQUENCE_WAITLOGOS = 8, SEQUENCE_PREPARETITLE = 10, SEQUENCE_HANDLETITLEMENU = 14,
	SEQUENCE_WAITENDLOADGAMEMENU = 16, SEQUENCE_LOADTAGS = 17, SEQUENCE_WAITLOADTAGS = 18, SEQUENCE_GARAGEMENU = 20,
	SEQUENCE_NOP = 24, SEQUENCE_STORYMISSION = 28, TITLE_LOADGAME = 1,
	TITLE_VSMENU = 2, ACT_SAVEMENU = 0x12AF,
};

// When the title's Load Game menu (the save menu, over step WaitEndLoadGameMenu) first came up, on the game's clock;
// -1 before. Scripted presses can be timed from it ("a@m1.5", host/input.cpp), as "p" times them from play.
double HostGameSeconds();   // host/device.cpp
extern "C" double HostLoadMenuSeconds(void) {
	static double up = -1;
	if (up < 0 && g_lpActMan && g_lpActMan->GetAction((eACTID)ACT_SAVEMENU)) {
		CActBase * sequence = g_lpActMan->GetAction((eACTID)0);
		if (sequence && *HostSequenceMethod(sequence) == SEQUENCE_WAITENDLOADGAMEMENU) {
			up = HostGameSeconds();
			HostLog("the Load Game menu is up at %.2f s", up);
		}
	}
	return up;
}

// A network session (host/net.cpp) is the versus mode and nothing else: the logos become the title's VS choice, and
// when the versus menu is left for the title the session is over. JSRF_NET_VS="mission,p1,p2,..." (a test): straight
// into a versus mission by its number in the menu's list, with those characters.
static void NetFlow() {
	static int step;
	if (!g_lpActMan) return;
	CActBase * sequence = g_lpActMan->GetAction((eACTID)0);
	if (!sequence) return;
	int & method = *HostSequenceMethod(sequence);
	if (step == 0 && method == SEQUENCE_LOADLOGOS) {
		g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_TITLEMENUSELECTION, TITLE_VSMENU);
		method = SEQUENCE_HANDLETITLEMENU;
		step = 1;
	} else if (step == 1 && method == SEQUENCE_PREPARETITLE) {
		step = 2;
		net::End(nullptr);
	}
}

// Each frame: the logos become New Game from the title, and the mission it is about to create becomes the one asked for;
// or, without a mission, the logos are taken as shown (waiting for them to end hides the loading mark, then the title).
static int s_startOnline, s_startMission, s_startStraight;
extern "C" void HostNetConnect(void);
extern "C" int  HostNetLobby(char * text, int size);
extern "C" int  HostNetFollow(int * mission);
extern "C" int  HostNetGang(void);
extern "C" void HostNetJoinGang(int gang);

// The New Game the title is about to begin is an online game's (src/JSRF/Menu/NetLobby.cpp): every player of one is in
// the same game, the story over with everything open (HostNetWorld there), and begins it as a loaded game begins,
// choosing a character (mission 97), then at the first start point of this mission of chapter 9: 0 the Garage, or
// the stage the server says has the most players in it.
extern "C" void HostNetWorld(void);
extern "C" int HostNetWorldGraffiti(void);
extern "C" int HostNetGangCharacter(void);   // host/online.cpp
extern "C" void HostNetRemember(int character);
extern "C" int HostNetRemembered(int * persona, int * character);
extern "C" void HostNetPersonaFirst(int which);
extern "C" int HostNetPersona(void);
extern "C" int HostNetPersonas(int index, int * which, int * gang, int * cash, int * reputation);
extern "C" void HostNetPersonaPick(int which);
extern "C" int HostNetOwnsCharacter(int character);
extern "C" int HostNetHasName(void);
extern "C" int HostNetOnlineAvailable(void);
extern "C" void HostNetCancel(void);
extern "C" int HostNetState(void);
extern "C" int HostNetOneCharacter(void);
extern "C" void HostStartOnline(int mission) {
	s_startOnline = 1;
	s_startMission = mission;
	// JSRF_NET_MISSION (a test): the game begins in this mission, wherever the others are, so that a
	// test has its players in a stage without playing the way there
	if (const char * test = getenv("JSRF_NET_MISSION")) s_startMission = atoi(test);
}

extern "C" void HostNewGameSave(void);
extern "C" int HostDiscFileExists(const char * name);   // host/files.cpp
   // src/JSRF/Event/HostGlue.cpp: the save data of a new game

#ifdef PORT_DEV
// The test builds' menu (src/JSRF/Menu/DevMenu.cpp): the New Game the title is about to begin is this mission
static int s_devGo, s_devChapter, s_devMission, s_devCharacter;
extern "C" void HostDevGo(int chapter, int mission, int character) {
	s_devGo = 1;
	s_devChapter = chapter, s_devMission = mission, s_devCharacter = character;
}
extern "C" int HostDevGoing(void) { return s_devGo; }
static void DevGo() {
	CActBase * sequence = g_lpActMan ? g_lpActMan->GetAction((eACTID)0) : NULL;
	if (!sequence || *HostSequenceMethod(sequence) != SEQUENCE_STORYMISSION) return;
	s_devGo = 0;
	g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_CHAPTER, s_devChapter);
	g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_MISSION, s_devMission);
	g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_SPAWNPOS, 0);
	g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_CHARID_P1, s_devCharacter);
	HostLog("dev menu: starting chapter %d mission %d with character %d", s_devChapter, s_devMission, s_devCharacter);
}

#endif
void HostSkipToMission() {
#ifdef PORT_DEV
	if (s_devGo) DevGo();
#endif
	static const char * value = getenv("JSRF_START");
	static int step = 0, chapter = 1, mission = 0, character = 6;
	HostLoadMenuSeconds();   // marks when the Load Game menu comes up, whoever asks
	if (net::Session()) { NetFlow(); return; }
	if (s_startOnline && g_lpActMan) {
		CActBase * sequence = g_lpActMan->GetAction((eACTID)0);
		// The online game's save data is made before the game loads the player's graffiti (LoadTags, which for a New
		// Game reads the texture the disc has of chapter 1's): the texture is made from the graffiti the player has
		// online instead, as a loaded game's is from its save. Made at the mission, as it was, the player's own marks
		// were drawn in chapter 1's graffiti on their own screen, and in the right ones on everybody else's. The
		// sequence waits at a step that does nothing while the files are busy.
		int method = sequence ? *HostSequenceMethod(sequence) : -1;
		if (s_startOnline == 1 && method == SEQUENCE_LOADTAGS) {
			HostNetWorld();
			s_startOnline = 2;
		}
		if (s_startOnline == 2 && (method == SEQUENCE_LOADTAGS || method == SEQUENCE_NOP)) {
			if (HostNetWorldGraffiti()) s_startOnline = 3;
			*HostSequenceMethod(sequence) = s_startOnline == 3 ? SEQUENCE_WAITLOADTAGS : SEQUENCE_NOP;
		}
		if (sequence && *HostSequenceMethod(sequence) == SEQUENCE_STORYMISSION) {
			if (s_startOnline == 1) HostNetWorld();   // (the title did not load the graffiti on the way)
			g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_CHAPTER, 9);
			g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_MISSION, 97);
			g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_MENUMISSION, s_startMission);
			g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_SPAWNPOS, 0);
			// (the choice of a character begins on their gang's own, which every player has: host/netwire.h)
			g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_CHARID_P1, (unsigned)HostNetGangCharacter());
			// (JSRF_START=online: not by way of the choice of a character. Nor has one who has their gang's own alone any to choose)
			if (s_startStraight || HostNetOneCharacter()) {
				g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_MISSION, s_startMission);
				// (straight in: as the character last played there, if this player of the world has it)
				int persona = 0, last = -1;
				bool theirs = s_startStraight && HostNetRemembered(&persona, &last) && HostNetOwnsCharacter(last);
				g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_CHARID_P1, (unsigned)(theirs ? last : HostNetGangCharacter()));
			}
			HostLog("starting the online game in mission %d", s_startMission);
			s_startOnline = 0;
		}
	}
	// JSRF_TEST_GRAFFITI (a test): the pause screen's Return to Title leaves for the graffiti menu instead, as the
	// garage's menu does when Graffiti is chosen in it (CRoboyMenu's globals; CActSequence::LoadFullRoboyMenu)
	static const char * graffiti = getenv("JSRF_TEST_GRAFFITI");
	if (graffiti && g_lpActMan && g_lpActMan->GetGlobal((eGLOBAL)0x199) == SEQUENCE_PREPARETITLE) {
		g_lpActMan->SetGlobal((eGLOBAL)0x199, 20);
		g_lpActMan->SetGlobal((eGLOBAL)0x1A7, 1);
		HostLog("test: leaving for the graffiti menu");
	}
	// JSRF_TEST_ROBOY: the same, for the garage's menu itself (Roboy's, with its stage list: a stage chosen there goes to
	// character select, as in a game)
	static const char * roboy = getenv("JSRF_TEST_ROBOY");
	if (roboy && g_lpActMan && g_lpActMan->GetGlobal((eGLOBAL)0x199) == SEQUENCE_PREPARETITLE) {
		g_lpActMan->SetGlobal((eGLOBAL)0x199, 20);
		g_lpActMan->SetGlobal((eGLOBAL)0x1A7, 0);
		g_lpActMan->SetGlobal((eGLOBAL)0x1A9, 1);
		int page = 0, item = 0;
		if (sscanf(roboy, "%d,%d", &page, &item) == 2) {
			g_lpActMan->SetGlobal((eGLOBAL)0x1A3, page);
			g_lpActMan->SetGlobal((eGLOBAL)0x1A4, item);
		}
		HostLog("test: leaving for the garage's menu");
	}
	// JSRF_START=online (the launcher's Online, and a test): past the logos, the title and its menus straight into the
	// online world, as Online does: as the player of the world and the character last played there, in the gang that
	// player is in (or the first). One who has no name yet, or whom the server does not answer, is at the title instead
	if (value && !strcmp(value, "online")) {
		static int stage, joined, remembered;
		CActBase * to = g_lpActMan ? g_lpActMan->GetAction((eACTID)0) : NULL;
		if (!to) return;
		int & at = *HostSequenceMethod(to);
		if (stage == 0 && at == SEQUENCE_LOADLOGOS) {
			if (!HostNetHasName() || !HostNetOnlineAvailable()) {
				HostLog("straight into the online world: there is no name or no server, so the title");
				value = "title";
				at = SEQUENCE_WAITLOGOS;
				step = 2;
				return;
			}
			int persona = 0, character = 0;
			remembered = HostNetRemembered(&persona, &character);
			if (remembered) HostNetPersonaFirst(persona);
			HostNetConnect();
			at = SEQUENCE_NOP;
			stage = 1;
		} else if (stage == 1) {
			char text[160];
			int mission = 0;
			int lobby = HostNetLobby(text, sizeof text);
			if (lobby == 5 || lobby == 0) {
				HostLog("straight into the online world: the server did not answer (%s), so the title", text);
				HostNetCancel();
				value = "title";
				at = SEQUENCE_WAITLOGOS;
				step = 2;
				return;
			}
			if (lobby == 3 && !remembered) {   // (a device just linked: the one of theirs with the most cash)
				remembered = 1;
				int best = HostNetPersona(), most = -1, which, gang, cash, reputation;
				for (int i = 0; HostNetPersonas(i, &which, &gang, &cash, &reputation); i++)
					if (gang != 0 && (cash > most || (cash == most && which == HostNetPersona()))) best = which, most = cash;
				if (best != HostNetPersona()) {
					HostLog("straight into the online world: as player %d of theirs, who has the most cash", best);
					HostNetPersonaPick(best);
					return;
				}
			}
			if (lobby == 3 && !joined) {
				HostNetJoinGang(HostNetGang() ? HostNetGang() : 1);
				joined = 1;
			}
			if (joined && HostNetFollow(&mission)) {
				HostStartOnline(mission);
				s_startStraight = 1;
				g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_TITLEMENUSELECTION, 0);
				at = SEQUENCE_HANDLETITLEMENU;
				stage = 2;
				HostLog("test: straight into the online world");
			}
		}
		return;
	}
	if (!value || step == 2 || !g_lpActMan) return;
	CActBase * sequence = g_lpActMan->GetAction((eACTID)0);
	if (!sequence) return;
	int & method = *HostSequenceMethod(sequence);
	// JSRF_START=step:N (a test): the logos become step N of the main sequence (SEQUENCE_STEPS below), so a test
	// starts in the ending, the stinger, the tutorial or a menu the title leads to
	if (!strncmp(value, "step:", 5)) {
		if (method == SEQUENCE_LOADLOGOS) {
			HostNewGameSave();
			if (getenv("JSRF_WORLD")) HostNetWorld();   // (the online game's, as below)
			method = atoi(value + 5);
			HostLog("test: the main sequence sent to step %d", method);
			step = 2;
		}
		return;
	}
	if (!strcmp(value, "title") || !strcmp(value, "menu") || !strcmp(value, "load")) {
		if (method == SEQUENCE_LOADLOGOS) {
			method = SEQUENCE_WAITLOGOS;
			step = 2;
		}
		return;
	}
	if (step == 0 && method == SEQUENCE_LOADLOGOS) {
		sscanf(value, "%d,%d,%d", &chapter, &mission, &character);
		g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_TITLEMENUSELECTION, 0);
		method = SEQUENCE_HANDLETITLEMENU;
		step = 1;
	} else if (step == 1 && method == SEQUENCE_STORYMISSION) {
		// JSRF_WORLD (a test): the save data is the online game's, the story over with everything open, with no server
		if (getenv("JSRF_WORLD")) HostNetWorld();
		g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_CHAPTER, chapter);
		g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_MISSION, mission);
		g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_CHARID_P1, character);
		// a screen between stages (94 to 99: character select, the results...) goes on to the mission a game came from or
		// returns to (a loaded game's: ActSequence, Load Game). Started cold it had none, 0, and character select went to
		// mission c,0, which no chapter but 1 has: the disc's read of it failed until the game stopped. The chapter's first
		// mission on the disc stands for it.
		if (mission >= 94) {
			for (int m = 1; m < 94; m++) {
				char path[64];
				snprintf(path, sizeof path, "D:\\Media\\Mission\\mssn%02d%02d.bin", chapter, m);
				if (HostDiscFileExists(path)) {
					g_lpActMan->SetGlobal((eGLOBAL)GLOBAL_MENUMISSION, m);
					break;
				}
			}
		}
		HostLog("starting chapter %d mission %d with character %d", chapter, mission, character);
		step = 2;
	}
}

// JSRF_START=menu: past the logos, the title's animation and PRESS START to its menu (New Game, Load Game...), as if
// start had been pressed; the rest is played by hand or by JSRF_INPUT. JSRF_START=load: the same, and Load Game is
// chosen there at once, so the save menu is up a few seconds after boot; what follows is the game's own (a save chosen
// goes on to character select, backing out goes to the title). Both go through the title itself, which sets up what
// its menus draw with. Asked by CTitleScreen (src/JSRF/Menu/CTitleScreen.cpp), each once.
static const char * TitleStart() {
	const char * value = getenv("JSRF_START");
	return value && (!strcmp(value, "menu") || !strcmp(value, "load")) ? value : nullptr;
}

extern "C" int HostTitleSkipPress(void) {
	static bool done;
	if (done || !TitleStart()) return 0;
	done = true;
	HostLog("test: at the title's menu");
	return 1;
}

extern "C" int HostTitleChoice(void) {
	static bool done;
	const char * value = TitleStart();
	if (done || !value || strcmp(value, "load")) return -1;
	done = true;
	HostLog("test: Load Game chosen");
	return TITLE_LOADGAME;
}

// JSRF_GLOBALDUMP=tick: the game's globals after that tick, in globals.txt (to find what differs between two runs)
void HostDumpGlobals(unsigned long tick) {
	static const char * at = getenv("JSRF_GLOBALDUMP");
	if (!at || !g_lpActMan || tick != strtoul(at, nullptr, 10)) return;
	if (FILE * file = fopen("globals.txt", "w")) {
		for (int g = 0; g < 461; g++) fprintf(file, "%d %08lX\n", g, g_lpActMan->GetGlobal((eGLOBAL)g));
		fclose(file);
	}
}

// The chapter, mission and first player's character of the game's globals (input logging, host/inputlog.cpp)
void HostWhere(int * chapter, int * mission, int * character) {
	if (!g_lpActMan) return;
	*chapter = (int)g_lpActMan->GetGlobal((eGLOBAL)GLOBAL_CHAPTER);
	*mission = (int)g_lpActMan->GetGlobal((eGLOBAL)GLOBAL_MISSION);
	*character = (int)g_lpActMan->GetGlobal((eGLOBAL)GLOBAL_CHARID_P1);
}

// Whether the game is a story's (New Game, Load Game), not the title and the demo it plays behind its menu: only then
// is this player somewhere another can be (src/JSRF/Player/NetGhost.cpp)
extern "C" int HostInStory(void) {
	CActBase * sequence = g_lpActMan ? g_lpActMan->GetAction((eACTID)0) : nullptr;
	return sequence && *HostSequenceMethod(sequence) >= SEQUENCE_STORYMISSION;   // (the title's steps are below it)
}

// Whether the game is at the title or on the way to it or from it: the steps below the garage's menus (character
// select, the graffiti menu's way in), which a story's game goes to and comes back from
extern "C" int HostAtTitle(void) {
	CActBase * sequence = g_lpActMan ? g_lpActMan->GetAction((eACTID)0) : nullptr;
	return !sequence || *HostSequenceMethod(sequence) < SEQUENCE_GARAGEMENU;
}

// The state of the game's flow input logging times presses from (host/inputlog.cpp): the main sequence's step, and
// whether play is up (HostPlaying, below), -1 before there is any
bool HostPlaying();
int HostFlowState() {
	if (!g_lpActMan) return -1;
	CActBase * sequence = g_lpActMan->GetAction((eACTID)0);
	int method = sequence ? *HostSequenceMethod(sequence) : -1;
	return method * 2 + (HostPlaying() ? 1 : 0);
}

// The main sequence's steps by number, eSEQUENCE's names (Jet2Decomp/src/JSRF/Event/ActSequence.hpp), for the log
static const char * const SEQUENCE_STEPS[] = {
	"Init", "LoadSprNorm", "WaitLoadSprNorm", "StartBuildCache", "WaitDestructAct0x1", "SwitchOnGlobal0x5", "LoadLogos",
	"StartLogos", "WaitDestructLogos", "FreeLogos", "PrepareTitle", "SetNextMethod", "WaitEndTitle",
	"SwitchOnGlobal0xd", "PrepareHandleTitleMenuSelection", "PrepareLoadGameMenu", "WaitEndLoadGameMenu",
	"LoadTags_MAYBE", "WaitLoadTags_MAYBE", "StartHandleTitleMenuSelection", "LoadFullRoboyMenu", "StartFullRoboyMenu",
	"WaitEndFullRoboyMenu", "ReturnFromFullRoboyMenu", "nop0x18", "nop0x19", "nop0x1a", "nop0x1b",
	"PrepareStoryOrVsMission", "NopStoryOrVsMission", "WaitEndStoryOrVsMission", "ReturnFromStoryOrVsMission",
	"PrepareTutorial", "NopTutorial", "WaitEndTutorial", "ReturnFromTutorial", "PrepareTestRun", "NopTestRun",
	"WaitEndTestRun", "ReturnFromTestRun", "PrepareUnused", "NopUnused", "WaitEndUnused", "ReturnFromUnused",
	"PrepareGraffitiMenu", "WaitLoadGraffitiMenu", "WaitEndGraffitiMenu", "ReturnFromGraffitiMenu", "NopStinger",
	"PrepareStinger", "WaitEndStinger", "ReturnFromStinger", "PrepareEnding", "WaitLoadEnding", "WaitEndEnding",
	"ReturnFromEnding", "PrepareVsMenu", "WaitLoadVsMenu", "WaitEndVsMenu", "ReturnFromVsMenu", "PrepareEndingSaveMenu",
	"StartEndingSaveMenu", "WaitEndEndingSaveMenu", "ReturnFromEndingSaveMenu"
};

const char * HostStepName(int step) {
	return step >= 0 && step < (int)(sizeof SEQUENCE_STEPS / sizeof *SEQUENCE_STEPS) ? SEQUENCE_STEPS[step] : "?";
}

bool HostPlaying();
// Once a frame (host/device.cpp): a line in the log each time the game's flow changes (the main sequence's step, play
// up or a menu over it) or the stage, mission or character does, so that a log says where the player was all along
void HostLogWhere() {
	static int lastFlow = -2, lastChapter = -1, lastMission = -1, lastCharacter = -1;
	int flow = HostFlowState();
	int chapter = 0, mission = 0, character = 0;
	HostWhere(&chapter, &mission, &character);
	if (flow == lastFlow && chapter == lastChapter && mission == lastMission && character == lastCharacter) return;
	lastFlow = flow, lastChapter = chapter, lastMission = mission, lastCharacter = character;
	int step = flow < 0 ? -1 : flow / 2;
	const char * name = step >= 0 && step < (int)(sizeof SEQUENCE_STEPS / sizeof *SEQUENCE_STEPS) ? SEQUENCE_STEPS[step] : "?";
	HostLog("where: %s (step %d), %s; chapter %d mission %d character %d", name, step, flow >= 0 && flow % 2 ? "playing" : "no play",
	        chapter, mission, character);
	if (flow >= 0 && flow % 2 && chapter == 9 && HostNetState() == 3) HostNetRemember(character);   // (for the launcher's Online)
}

// Whether a menu of the game is up: the garage menu, character select, the save menu, the graffiti and VS menus, the
// pause screen or the title.
static bool MenuShowing() {
	static const unsigned menus[] = { 0x128A, 0x12AC, 0x12AF, 0x1DE2, 0x1DEB, 0x1167, 0x1DD8, 0x1DD9 };
	if (!g_lpActMan) return true;
	for (unsigned id : menus)
		if (g_lpActMan->GetAction((eACTID)id)) return true;
	return false;
}

// Whether a player's camera is up (eACTID_PLAYERCAMERA_MIN to _MAX), a menu over it or not: a stage is drawn, behind
// the pause screen and its settings too
bool HostStageUp() {
	if (!g_lpActMan) return false;
	for (unsigned id = 0x4C; id <= 0x4F; id++)
		if (g_lpActMan->GetAction((eACTID)id)) return true;
	return false;
}

bool HostActionUp(unsigned id) { return g_lpActMan && g_lpActMan->GetAction((eACTID)id); }

// Whether the HUD of play is up: a player's camera and no menu over it. Only then does widescreen move the HUD to the
// window's edges; everywhere else the 2D stays where the 4:3 picture has it and only what covers the whole width
// stretches, so a screen nobody has looked at in widescreen is not pulled apart.
bool HostPlaying() { return g_lpActMan && !MenuShowing() && HostStageUp(); }

// Hold start to skip: a scene the game would let a press skip only once seen (CEventPlayer, the mission's event command
// 0xF9) is skipped by holding start for HOLD seconds of the game's clock, seen or not; src/JSRF/Event/ActMan.cpp draws
// the prompt (HostSkipPrompt). The scenes ask every frame they play, with whether start is held; every ask in the frame
// the hold completes is told to skip, and a new hold needs start let go first.
double HostGameSeconds();   // host/device.cpp
extern "C" int HostAutoSkip(void);
extern "C" int HostNetState(void);   // host/online.cpp: 3 online
static const double HOLD = 1.0;
static double s_skipAsked = -1, s_holdFrom = -1, s_skipAt = -1, s_letGo = -1, s_fill;
static bool s_waitRelease;

static bool AutoScenes() {   // JSRF_AUTO=2: the scenes are played through, only the text boxes move on by themselves
	static const bool play = getenv("JSRF_AUTO") && atoi(getenv("JSRF_AUTO")) == 2;
	return play;
}

extern "C" void HostScreen(const char * format, ...);   // host/script.cpp
extern "C" int HostSkipEvent(int startHeld) {
	HostScreen("scene");   // (a scene that start, held, skips)
	if (HostAutoSkip() && !AutoScenes()) return 1;
	if (HostNetState() == 3) return 1;   // an online game has no scenes: nobody waits for one
	double now = HostGameSeconds();
	s_skipAsked = now;
	if (now == s_skipAt) return 1;
	if (!startHeld) {
		if (s_holdFrom >= 0) s_letGo = now;
		s_holdFrom = -1;
		s_waitRelease = false;
		return 0;
	}
	if (s_waitRelease) return 0;
	if (s_holdFrom < 0) s_holdFrom = now;
	s_fill = (now - s_holdFrom) / HOLD;
	if (s_fill < 1.0) return 0;
	s_skipAt = now;
	s_holdFrom = -1;
	s_letGo = now;
	s_waitRelease = true;
	return 1;
}

// The prompt: its opacity (0 when no scene asks or start is not held; fading for a fifth of a second after it is let
// go or the scene is skipped), and in *fill how far round the circle has got
extern "C" float HostSkipPrompt(float * fill) {
	double now = HostGameSeconds();
	if (s_skipAsked < 0 || now - s_skipAsked > 0.1) return 0.0f;
	if (s_holdFrom >= 0) {
		*fill = (float)(s_fill < 1.0 ? s_fill : 1.0);
		return 1.0f;
	}
	double fade = s_letGo < 0 ? 1.0 : (now - s_letGo) / 0.2;
	*fill = s_letGo == s_skipAt ? 1.0f : (float)s_fill;
	return fade < 1.0 ? (float)(1.0 - fade) : 0.0f;
}

// JSRF_AUTO=1, for tests: the event scenes end as they begin and the text boxes move on by themselves, where the game
// waits for a press (the hooks are x64/edits.py's and src/JSRF/Mission/CMission.cpp's). JSRF_AUTO=2: the text boxes
// the same, the scenes played to their end (for a test of the scenes' own code).
extern "C" int HostAutoSkip(void) {
	static const bool on = getenv("JSRF_AUTO") && atoi(getenv("JSRF_AUTO"));
	return on;
}
