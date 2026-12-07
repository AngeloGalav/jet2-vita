/* JSRF PC port: Online, the title menu's fourth entry (CTitleScreen draws and reads it, as it does the settings).

Every player of an online game is in the same game, which is no save's: the story is over, and every stage and
character is open (HostNetWorld). Host: the game's code is shown (three words, host/net.cpp), and the host begins to
play from here with Start; B stops hosting, so a game is hosted exactly when its host went into play from this menu.
Join: the host's code is typed or pasted, and the player begins in the stage the host is in, at its first start
point (NetLobbyStart).
The players who are in the same place see each other there (Player/NetGhost.cpp). */

#include <stdio.h>
#include <string.h>
#include "../Input/PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Menu/RoboyMenuFull.hpp"
#include "../Hud/CTextBox.hpp"
#include "../Event/CEventCamera.hpp"
#include "../Files/SaveData.hpp"

extern "C" {
int  HostNetAvailable(void);                 // host/net.cpp: not in Classic
void HostNetHost(void);
void HostNetJoin(void);
void HostNetCopy(void);
void HostNetCancel(void);
int  HostNetListed(void);                    // whether there is a list of public games (jsrf.ini lobby=)
void HostNetHostPublic(void);
void HostNetBrowse(void);
int  HostNetBrowsing(void);                  // the list is on its way
int  HostNetGame(int n, char * text, int size);
void HostNetJoinGame(int n);
int  HostNetMember(int n);                   // the id of the host's nth player, or -1
int  HostNetKick(int id);
int  HostNetLobby(char * text, int size);    // 0 closed, 1 hosting, 2 joining, 3 joined, 4 starting, 5 failed
int  HostNetState(void);                     // the same, without the lobby's work
int  HostNetFollow(int * mission);           // the joiner's: the mission the host is in (once)
void HostStartOnline(int mission);           // host/start.cpp
void HostNetWorld(void);
int  HostNetCode(char * text, int size);     // the code of the game hosted, in words
void HostNetEntry(int open);                 // the host's code, typed
int  HostNetEntryText(char * text, int size);
void HostNetEntryJoin(void);
unsigned long HostFrameNumber(void);
}

static BOOL s_open;
static int s_selected, s_heldFor;
static char s_note[64];
static BOOL s_browse;            // the list of public games is shown
static char s_games[10][48];
static BOOL s_begin;             // the host chose Start here

BOOL NetLobbyAvailable() { return HostNetAvailable() != 0; }
BOOL NetLobbyOpen() { return s_open; }

// A player who joined a game: the title waits here to hear where the host is (TRUE: it does not go to its demo)
BOOL NetLobbyWaiting() { return HostNetState() == 3; }

// The save data of the online game, the same for every player: the story over (chapter 9, where every stage is
// open), every character to play as, and everything the story does once done: the characters' challenges met
// (globals 10 to 17), the first visits made (1, 21 to 28), the tutorials open and taken (specials 384 to 396 and 416
// to 428), the stages on the map and what a stage says once (450 to 479, 499 to 502), every scene seen. The numbers
// are the flags the missions of Media\Mission write. The tapes, challenges, souls and graffiti are as a new game's.
void HostNetWorld(void) {
	static const short global[][2] = { { 1, 1 }, { 10, 17 }, { 21, 28 } };
	static const short special[][2] = { { 384, 396 }, { 416, 428 }, { 450, 479 }, { 499, 502 } };
	g_SaveData.Reset();
	g_SaveData.m_SaveData.m_dwReturnChapterNo = 9;
	for (int c = ePLAYERCHARID_BEAT; c <= ePLAYERCHARID_ZEROBEAT; c++) g_SaveData.UnlockCharacter((ePLAYERCHARID)c);
	for (int r = 0; r < 3; r++)
		for (int f = global[r][0]; f <= global[r][1]; f++) g_SaveData.WriteStateFlagUnpacked(eFLAGLIST_GLOBAL, f, 1);
	for (int r = 0; r < 4; r++)
		for (int f = special[r][0]; f <= special[r][1]; f++) g_SaveData.WriteStateFlagUnpacked(eFLAGLIST_SPECIAL, f, 1);
	for (int e = 0; e < 16; e++) g_SaveData.m_SaveData.m_dwEventsSeen[e] = 0xFFFFFFFF;
}

// The title's entry to begin now (0, New Game: host/start.cpp makes it the online game), or -1: the host chose Start
// here, so that the game is hosted from this menu and nowhere else, and begins in the Garage; or a player who joined
// has heard where the host is, and begins in that stage.
int NetLobbyStart() {
	int mission = 0;
	BOOL begin = s_begin;
	s_begin = FALSE;
	if (!(begin && HostNetState() == 1) && !HostNetFollow(&mission)) return -1;
	HostStartOnline(mission);
	s_open = FALSE;
	return 0;
}

void NetLobbyShow() {
	s_open = TRUE;
	s_selected = 0;
	s_heldFor = 0;
	s_note[0] = 0;
	s_browse = FALSE;
	playSound(eSFXFILE_SYS, 0, NULL);
}

// The rows of each state, and what A does on them
enum { ROW_HOST, ROW_JOIN, ROW_PUBLIC, ROW_FIND, ROW_START, ROW_COPY, ROW_LEAVE, ROW_REFRESH,
       ROW_GAME, ROW_KICK = ROW_GAME + 10 };
static char s_kick[7][24];
static int Rows(int state, const char ** rows, int * what) {
	int count = 0;
	switch (state) {
	case 1:
		rows[count] = "Start", what[count++] = ROW_START;
		rows[count] = "Copy the code", what[count++] = ROW_COPY;
		for (int n = 0; n < 7 && HostNetMember(n) >= 0; n++) {
			sprintf(s_kick[n], "Remove Player %d", HostNetMember(n) + 1);
			rows[count] = s_kick[n], what[count++] = ROW_KICK + n;
		}
		return count;
	case 2:
	case 3:
		rows[count] = "Leave", what[count++] = ROW_LEAVE;
		return count;
	default:
		if (s_browse) {
			while (count < 10 && HostNetGame(count, s_games[count], sizeof s_games[0])) {
				rows[count] = s_games[count], what[count] = ROW_GAME + count;
				count++;
			}
			rows[count] = "Refresh", what[count++] = ROW_REFRESH;
			return count;
		}
		rows[count] = "Host", what[count++] = ROW_HOST;
		rows[count] = "Join", what[count++] = ROW_JOIN;
		if (HostNetListed()) {
			rows[count] = "Host a public game", what[count++] = ROW_PUBLIC;
			rows[count] = "Find a public game", what[count++] = ROW_FIND;
		}
		return count;
	}
}

static void Choose(int what) {
	s_note[0] = 0;
	if (what == ROW_HOST) HostNetHost();
	else if (what == ROW_JOIN) HostNetEntry(1);
	else if (what == ROW_PUBLIC) HostNetHostPublic();
	else if (what == ROW_FIND || what == ROW_REFRESH) { s_browse = TRUE; HostNetBrowse(); }
	else if (what == ROW_START) s_begin = TRUE;
	else if (what == ROW_COPY) { HostNetCopy(); strcpy(s_note, "Copied."); }
	else if (what == ROW_LEAVE) HostNetCancel();
	else if (what >= ROW_KICK) HostNetKick(HostNetMember(what - ROW_KICK));
	else if (what >= ROW_GAME) { HostNetJoinGame(what - ROW_GAME); s_browse = FALSE; }
	if (what != ROW_COPY) s_selected = 0;
	playSound(eSFXFILE_SYS, 0, NULL);
}

// Reads the pad while Multiplayer is open; FALSE when it is not, and the title reads it. B goes back one step, and
// ends what the step began: a game hosted here is over unless its host began to play from here.
BOOL NetLobbyInput() {
	if (!s_open) return FALSE;
	char text[512];
	int state = HostNetLobby(text, sizeof text);
	const Inputs & in = g_activeControllerInput_MAYBE;
	BOOL back = (in.pressedButtonMask & (8 | 2)) != 0, choose = (in.pressedButtonMask & (4 | 1)) != 0;
	if (HostNetEntryText(text, sizeof text)) {   // the host's code is being typed: Enter or A joins, Esc or B leaves it
		if (back) {
			HostNetEntry(0);
			playSound(eSFXFILE_SYS, 2, NULL);
		} else if (choose) {
			HostNetEntryJoin();
			playSound(eSFXFILE_SYS, 0, NULL);
		}
		return TRUE;
	}
	const char * rows[20];
	int what[20];
	int count = Rows(state, rows, what);
	if (s_selected >= count) s_selected = 0;
	if (back) {
		if (state == 1 || state == 2 || state == 3) HostNetCancel();
		else if (s_browse) s_browse = FALSE;
		else s_open = FALSE;
		s_selected = 0;
		s_note[0] = 0;
		playSound(eSFXFILE_SYS, 2, NULL);
		return TRUE;
	}
	if (choose) {
		Choose(what[s_selected]);
		return TRUE;
	}
	int vertical = 0;
	if (in.downButtonMask & 0x1000 || in.lStickY <= -0.5f) vertical = -1;
	if (in.downButtonMask & 0x2000 || in.lStickY >= 0.5f) vertical = 1;
	if (!vertical) {
		s_heldFor = 0;
		return TRUE;
	}
	if (s_heldFor++ == 0) {
		s_selected = (s_selected + vertical + count) % count;
		playSound(eSFXFILE_SYS, 1, NULL);
	}
	return TRUE;
}

static void Text(float x, float y, DWORD colour, float scale, const char * text) {
	drawText(x, y, 1.05f, colour, scale, scale, (char *)text);
}

// Drawn by the title in place of its logo and menu while open
void NetLobbyOverlay() {
	static unsigned long drawn = (unsigned long)-1;
	unsigned long frame = HostFrameNumber();
	if (!s_open || frame == drawn) return;
	drawn = frame;
	// a dark sheet under the text: the title's city goes on behind it
	ScreenVertex box[2] = {
		{ 30.0f, 60.0f, 0xB0000000, 0.0f, 0.0f, 0.0f },
		{ 610.0f, 460.0f, 0xB0000000, 0.0f, 1.0f, 1.0f },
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
	char text[512], code[80];
	int state = HostNetLobby(text, sizeof text);
	static const char * const titles[] = { "Online", "Hosting", "Joining", "Joined", "Online", "Online" };
	Text(70.0f, 80.0f, 0xFFFFFFFF, 0.9f, titles[state < 6 ? state : 0]);
	float y = 126.0f;
	if (HostNetEntryText(code, sizeof code)) {
		Text(70.0f, y, 0xFFFFFFFF, 0.5f, "LOBBY CODE:");
		Text(70.0f, y + 26.0f, 0xFFFFA000, 0.8f, code);
		Text(70.0f, 432.0f, 0xFFFFFFFF, 0.5f, "ENTER / A Join    ESC / B Back");
		return;
	}
	if (HostNetCode(code, sizeof code)) {
		Text(70.0f, y, 0xFFFFFFFF, 0.5f, "LOBBY CODE:");
		Text(70.0f, y + 26.0f, 0xFFFFA000, 0.8f, code);
		y += 70.0f;
	}
	if (s_browse && (state == 0 || state == 5)) {
		char row[48];
		Text(70.0f, y, 0xFFFFFFFF, 0.5f, HostNetBrowsing() ? "Asking for the public games..." :
		     HostNetGame(0, row, sizeof row) ? "Public games:" : "No public games right now.");
		y += 28.0f;
	}
	// the status, a line at a time
	for (char * line = text; *line;) {
		char * end = strchr(line, '\n');
		if (end) *end = 0;
		if (*line) Text(70.0f, y, 0xFFFFFFFF, 0.5f, line);
		y += 18.0f;
		if (!end) break;
		line = end + 1;
	}
	y += 14.0f;
	const char * rows[20];
	int what[20];
	int count = Rows(state, rows, what);
	if (s_selected >= count) s_selected = 0;
	for (int i = 0; i < count; i++, y += 22.0f) {
		DWORD colour = i == s_selected ? 0xFFFFA000 : 0xFFFFFFFF;
		if (i == s_selected) Text(50.0f, y, colour, 0.6f, ">");
		Text(70.0f, y, colour, 0.6f, rows[i]);
	}
	if (s_note[0]) Text(70.0f, y + 10.0f, 0xFFFFA000, 0.5f, s_note);
	Text(70.0f, 432.0f, 0xFFFFFFFF, 0.5f, state == 1 ? "A Choose    B Stop hosting" : state == 2 || state == 3 ? "A Choose    B Leave" :
	     "A Choose    B Back");
}
