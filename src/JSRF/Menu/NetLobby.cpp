/* JSRF PC port: Online, the title menu's fourth entry (CTitleScreen draws and reads it, as it does the settings).

Online connects to the world's server (host/online.cpp) and begins the online game: character select, then the stage
with the most players in it, or the Garage. The first time, the player's name is asked for (it is kept in jsrf.ini);
X changes it while the game connects. Once connected the player picks their gang, every time: the one they were in is
under the cursor, and this is where they change it. Every player is in the same game, which is no save's: the story is over, and
every stage and character is open (HostNetWorld). The players who are in the same place see each other there
(Player/NetGhost.cpp) and share the world's graffiti (Graffiti/NetGraffiti.cpp). */

#include <stdio.h>
#include <string.h>
#include "../Input/PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Menu/RoboyMenuFull.hpp"
#include "../Hud/CTextBox.hpp"
#include "../Event/CEventCamera.hpp"
#include "../Files/SaveData.hpp"

extern "C" {
int  HostNetOnlineAvailable(void);           // host/online.cpp: there is a server
void HostNetConnect(void);
void HostNetCancel(void);
int  HostNetLobby(char * text, int size);    // 0 closed, 2 connecting, 3 connected, 5 failed
int  HostNetState(void);                     // the same, without the work
int  HostNetFollow(int * mission);           // once connected: the mission to begin in (once)
int  HostNetHasName(void);
void HostNetNameEntry(int open);             // the name, typed
int  HostNetNameText(char * text, int size);
int  HostNetNameDone(void);
int  HostNetNameKey(void);                  // 1 Enter, 2 Esc pressed while the name is typed
int  HostNetGang(void);                      // the gang this player is in; 0: none yet
void HostNetJoinGang(int gang);
int  HostNetPersona(void);                   // this game's players of the world (host/netwire.h's PERSONAS)
int  HostNetPersonas(int index, int * which, int * gang, int * cash, int * reputation);
void HostNetPersonaPick(int which);
int  HostNetGangShare(int stage, float share[4]);
const char * HostGangName(int gang, int sentence);
unsigned HostGangColour(int gang);
void HostCrossMenu(void);                    // host/input.cpp: the keyboard's arrows and WASD are the D-pad
void HostStartOnline(int mission);           // host/start.cpp
void HostNetWorld(void);
int  HostNetWorldGraffiti(void);
unsigned long HostFrameNumber(void);
void HostScreen(const char * format, ...);   // host/script.cpp: a test's script steps on what is up here
}

static BOOL s_open;

enum { GANGS = 3 };
static BOOL s_joined;     // the gang is picked, and the game may begin
static int  s_cursor;     // the gang under the cursor; 0: not asked yet
static int  s_direction;  // up (-1) or down (1) held
// The characters: this game's players of the world (host/netwire.h's PERSONAS), each with its gang, cash and
// reputation. Once connected, one who has any picks which to play, or a new one while there is room; the game connects
// again as that one if it is another than it connected as. One who has none yet begins their first.
enum { PERSONAS = 3 };
static BOOL s_chosen;     // the character is picked
static int  s_want = -1;  // the one the game connects again as; -1: none
static int  s_row;        // the row under the cursor
struct LobbyCharacter { int which, gang, cash, reputation; };
static int Characters(LobbyCharacter list[PERSONAS]) {
	int count = 0;
	LobbyCharacter one;
	for (int i = 0; count < PERSONAS && HostNetPersonas(i, &one.which, &one.gang, &one.cash, &one.reputation); i++)
		if (one.gang != 0) list[count++] = one;
	return count;
}
static BOOL Choosing() {
	if (!s_open || s_chosen || HostNetState() != 3) return FALSE;
	LobbyCharacter list[PERSONAS];
	if (s_want >= 0 ? HostNetPersona() == s_want : Characters(list) == 0) s_chosen = TRUE;
	return !s_chosen && s_want < 0;
}
// (a gang is picked once: a character who has one in this world is in it for good)
static BOOL Picking() {
	if (s_open && s_chosen && !s_joined && HostNetState() == 3 && HostNetGang() != 0) s_joined = TRUE;
	return s_open && s_chosen && !s_joined && HostNetState() == 3;
}

BOOL NetLobbyAvailable() { return HostNetOnlineAvailable() != 0; }
BOOL NetLobbyOpen() { return s_open; }
BOOL NetLobbyWaiting() { return FALSE; }

// The save data of the online game, the same for every player: the story over (chapter 9, where every stage is
// open), every character to play as, every graffiti to choose from (each soul found), and everything the story does
// once done: the characters' challenges met (globals 10 to 17), the first visits made (1, 21 to 28), the tutorials
// open and taken (specials 384 to 396 and 416 to 428), the stages on the map and what a stage says once (450 to 479,
// 499 to 502), every scene seen. The numbers are the flags the missions of Media\Mission write. The tapes, the
// challenges and the stages' tags are as a new game's; the tags are then the ones every player of the game sprays
// (Graffiti/NetGraffiti.cpp).
void NetGraffitiReset();
void HostNetWorld(void) {
	static const short global[][2] = { { 1, 1 }, { 10, 17 }, { 21, 28 } };
	static const short special[][2] = { { 384, 396 }, { 416, 428 }, { 450, 479 }, { 499, 502 } };
	g_SaveData.Reset();
	NetGraffitiReset();
	g_SaveData.m_SaveData.m_dwReturnChapterNo = 9;
	for (int c = ePLAYERCHARID_BEAT; c <= ePLAYERCHARID_ZEROBEAT; c++) g_SaveData.UnlockCharacter((ePLAYERCHARID)c);
	for (int r = 0; r < 3; r++)
		for (int f = global[r][0]; f <= global[r][1]; f++) g_SaveData.WriteStateFlagUnpacked(eFLAGLIST_GLOBAL, f, 1);
	for (int r = 0; r < 4; r++)
		for (int f = special[r][0]; f <= special[r][1]; f++) g_SaveData.WriteStateFlagUnpacked(eFLAGLIST_SPECIAL, f, 1);
	for (int e = 0; e < 16; e++) g_SaveData.m_SaveData.m_dwEventsSeen[e] = 0xFFFFFFFF;
	// every graffiti to choose from in the garage: each is had by its soul, which is then not in its stage to find
	for (DWORD soul = 0; soul < 0x100; soul++) {
		g_SaveData.SetSoulSpawned(soul);
		g_SaveData.SetSoulCollected(soul);
	}
}

// The player's graffiti texture made from what they have online (host/start.cpp, in place of the title's own load of
// chapter 1's): the read a loaded game makes, of each size's file. FALSE while the files are busy.
int HostNetWorldGraffiti(void) {
	return !IsReadPending() && FileQueue(eFILETYPE_MARKPRESSORTEX, 1);
}

// The title's entry to begin now (0, New Game: host/start.cpp makes it the online game), or -1: once connected
int NetLobbyStart() {
	int mission = 0;
	if (!s_open || !s_joined || !HostNetFollow(&mission)) return -1;
	HostStartOnline(mission);
	s_open = FALSE;
	return 0;
}

// Online chosen: the name first if there is none yet, else straight to the server
void NetLobbyShow() {
	s_open = TRUE;
	s_joined = FALSE;
	s_chosen = FALSE;
	s_want = -1;
	s_row = 0;
	s_cursor = 0;
	playSound(eSFXFILE_SYS, 0, NULL);
	if (HostNetHasName()) HostNetConnect();
	else HostNetNameEntry(1);
}

// Reads the pad while Online is open; FALSE when it is not, and the title reads it. Typing the name, A or Enter takes
// it and connects, B or Esc goes back; connecting, X changes the name and B goes back; a failure, A tries again.
BOOL NetLobbyInput() {
	if (!s_open) return FALSE;
	char text[256];
	int state = HostNetLobby(text, sizeof text);
	const Inputs & in = g_activeControllerInput_MAYBE;
	BOOL back = (in.pressedButtonMask & (8 | 2)) != 0, choose = (in.pressedButtonMask & (4 | 1)) != 0;
	BOOL rename = (in.pressedButtonMask & 0x20) != 0;   // X
	if (HostNetNameText(text, sizeof text)) {
		HostScreen("online:name");
		int key = HostNetNameKey();   // (the keyboard is the name's while it is typed: Enter and Esc come from there)
		if (key == 1) choose = TRUE;
		if (key == 2) back = TRUE;
		if (back) {
			HostNetNameEntry(0);
			if (!HostNetHasName() || state == 0 || state == 5) s_open = FALSE;
			else HostNetConnect();
			playSound(eSFXFILE_SYS, 2, NULL);
		} else if (choose) {
			if (HostNetNameDone()) {
				HostNetCancel();
				HostNetConnect();
				playSound(eSFXFILE_SYS, 0, NULL);
			} else {
				playSound(eSFXFILE_SYS, 2, NULL);
			}
		}
		return TRUE;
	}
	if (Choosing()) {
		HostCrossMenu();
		LobbyCharacter list[PERSONAS];
		int count = Characters(list), rows = count < PERSONAS ? count + 1 : count;
		if (s_row >= rows) s_row = 0;
		HostScreen("online:character row=%d rows=%d", s_row, rows);
		int direction = (in.heldButtonMask & 0x1000) || in.lStickY <= -0.5f ? -1 : (in.heldButtonMask & 0x2000) || in.lStickY >= 0.5f ? 1 : 0;
		if (direction != 0 && direction != s_direction) {
			s_row = (s_row + direction + rows) % rows;
			playSound(eSFXFILE_SYS, 3, NULL);
		}
		s_direction = direction;
		if (choose) {
			int want = 0;
			if (s_row < count) want = list[s_row].which;
			else   // a new one: the first that is none of theirs yet
				for (BOOL taken = TRUE; taken && want < PERSONAS; want += taken) {
					taken = FALSE;
					for (int i = 0; i < count; i++) taken |= list[i].which == want;
				}
			if (want == HostNetPersona()) s_chosen = TRUE;
			else s_want = want, HostNetPersonaPick(want);
			s_cursor = 0;
			playSound(eSFXFILE_SYS, 0, NULL);
			return TRUE;
		}
	} else if (Picking()) {
		HostCrossMenu();
		if (s_cursor == 0) s_cursor = HostNetGang() != 0 ? HostNetGang() : 1;
		HostScreen("online:gang cursor=%d", s_cursor);
		int direction = (in.heldButtonMask & 0x1000) || in.lStickY <= -0.5f ? -1 : (in.heldButtonMask & 0x2000) || in.lStickY >= 0.5f ? 1 : 0;
		if (direction != 0 && direction != s_direction) {
			s_cursor = (s_cursor - 1 + direction + GANGS) % GANGS + 1;
			playSound(eSFXFILE_SYS, 3, NULL);
		}
		s_direction = direction;
		if (choose) {
			HostNetJoinGang(s_cursor);
			s_joined = TRUE;
			playSound(eSFXFILE_SYS, 0, NULL);
			return TRUE;
		}
	}
	if (!Choosing() && !Picking()) HostScreen("online:wait state=%d", state);
	if (back) {
		HostNetCancel();
		s_open = FALSE;
		playSound(eSFXFILE_SYS, 2, NULL);
	} else if (rename) {
		HostNetCancel();
		HostNetNameEntry(1);
		playSound(eSFXFILE_SYS, 1, NULL);
	} else if (choose && state == 5) {
		HostNetConnect();
		playSound(eSFXFILE_SYS, 0, NULL);
	}
	return TRUE;
}

static void Text(float x, float y, DWORD colour, float scale, const char * text) {
	drawText(x, y, 1.05f, colour, scale, scale, (char *)text);
}

// Drawn by the title in place of its logo and menu while open
extern "C" const char * HostKeyHint(int control);   // host/input.cpp: a control's key, or null on a pad

// The line of what is pressed here: "A Play    X Change name    B Back" on a pad, the keys the player has for
// them on the keyboard, "Space  Play    E  Change name    Shift  Back". does: one for A, X and B, null for none.
static void Hint(const char * a, const char * x, const char * b) {
	static const char * const pad[3] = { "A", "X", "B" };
	static const int control[3] = { 0, 2, 1 };
	const char * does[3] = { a, x, b };
	char line[200];
	line[0] = 0;
	for (int i = 0; i < 3; i++) {
		if (does[i] == NULL) continue;
		const char * key = HostKeyHint(control[i]);
		sprintf(line + strlen(line), key ? "%s%s  %s" : "%s%s %s", line[0] ? "    " : "", key ? key : pad[i], does[i]);
	}
	Text(70.0f, 312.0f, 0xFFFFFFFF, 0.5f, line);
}

void NetLobbyOverlay() {
	static unsigned long drawn = (unsigned long)-1;
	unsigned long frame = HostFrameNumber();
	if (!s_open || frame == drawn) return;
	drawn = frame;
	// a dark sheet under the text: the title's city goes on behind it
	ScreenVertex box[2] = {
		{ 30.0f, 140.0f, 0xB0000000, 0.0f, 0.0f, 0.0f },
		{ 610.0f, 340.0f, 0xB0000000, 0.0f, 1.0f, 1.0f },
	};
	for (int stage = 0; stage < 2; stage++) {
		if (g_texIndexPerStage[stage] != -1) {
			g_texIndexPerStage[stage] = -1;
			g_pMGameGLInterface->setTextureByIndex(stage, -1);
		}
	}
	g_quadBatch->SetScale(1.51f, 0);
	g_quadBatch->DrawQuad(box, 1);
	g_quadBatch->SetScale(5.0f, 0);
	char text[256], name[64];
	int state = HostNetLobby(text, sizeof text);
	Text(70.0f, 160.0f, 0xFFFFFFFF, 0.9f, "Online");
	if (HostNetNameText(name, sizeof name)) {
		Text(70.0f, 210.0f, 0xFFFFFFFF, 0.5f, "YOUR NAME:");
		Text(70.0f, 236.0f, 0xFFFFA000, 0.8f, name);
		Text(70.0f, 312.0f, 0xFFFFFFFF, 0.5f, HostKeyHint(0) ? "Enter  OK    Esc  Back" : "A OK    B Back");
		return;
	}
	if (Choosing()) {
		LobbyCharacter list[PERSONAS];
		int count = Characters(list);
		Text(210.0f, 170.0f, 0xFFFFFFFF, 0.6f, "Your characters");
		for (int row = 0; row <= count && row < PERSONAS + (count == PERSONAS ? 0 : 1); row++) {
			float y = 200.0f + 26.0f * row;
			if (row == count && count == PERSONAS) break;
			DWORD colour = (row == s_row ? 0xFF000000 : 0x70000000) | (row < count ? HostGangColour(list[row].gang) : 0xFFFFFF);
			if (row == s_row) Text(70.0f, y, colour, 0.7f, ">");
			if (row == count) { Text(96.0f, y, colour, 0.7f, "+ New character"); break; }
			Text(96.0f, y, colour, 0.7f, HostGangName(list[row].gang, FALSE));
			sprintf(text, "$$%d   Reputation: %d", list[row].cash, list[row].reputation);
			Text(340.0f, y + 3.0f, colour, 0.55f, text);
		}
		Hint("Play", "Change name", "Back");
		return;
	}
	if (Picking() && s_cursor != 0) {
		float world[4];
		HostNetGangShare(-1, world);
		// (what its own skater, whom its players begin as, is good at: the numbers of Media/Player's files)
		static const char * const best[GANGS + 1] = { "",
			"Hardest to tag out. Tough, good uphill, slow to turn.",
			"Best cornering and acceleration. Fragile, easy to tag out.",
			"Most health, best uphill, quick off the line. Wide turns, 20 cans.",
		};
		Text(210.0f, 170.0f, 0xFFFFFFFF, 0.6f, "Join a Gang (permanent)");
		Text(70.0f, 288.0f, 0xFF000000 | HostGangColour(s_cursor), 0.5f, best[s_cursor]);
		for (int gang = 1; gang <= GANGS; gang++) {
			float y = 198.0f + 28.0f * (gang - 1);
			DWORD colour = (gang == s_cursor ? 0xFF000000 : 0x70000000) | HostGangColour(gang);
			if (gang == s_cursor) Text(70.0f, y, colour, 0.8f, ">");
			Text(96.0f, y, colour, 0.8f, HostGangName(gang, FALSE));
			sprintf(text, "%.1f%% of the world", world[gang] * 100.0f);
			Text(340.0f, y + 4.0f, colour, 0.6f, text);
		}
		Hint("Join", "Change name", "Back");
		return;
	}
	Text(70.0f, 214.0f, 0xFFFFFFFF, 0.55f, text);
	Hint(state == 5 ? "Try again" : NULL, "Change name", "Back");
}
