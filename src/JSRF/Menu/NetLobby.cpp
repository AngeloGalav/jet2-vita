/* JSRF PC port: Multiplayer, the title menu's fourth entry (CTitleScreen draws and reads it, as it does the settings).

Host: the game's code is shown (three words, host/net.cpp), and the host begins to play from here, New Game or Load
Game; B stops hosting, so a game is hosted exactly when its host went into play from this menu. Join: the host's
code is typed or pasted, and the player begins a new game in the mission the host is in, as soon as the host is in
play (NetLobbyStart).
The players who are in the same place see each other there (Player/NetGhost.cpp). */

#include <stdio.h>
#include <string.h>
#include "../Input/PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Menu/RoboyMenuFull.hpp"
#include "../Hud/CTextBox.hpp"
#include "../Event/CEventCamera.hpp"

extern "C" {
int  HostNetAvailable(void);                 // host/net.cpp: not in Classic
void HostNetHost(void);
void HostNetJoin(void);
int  HostNetPaste(void);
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
int  HostNetFollow(int * chapter, int * mission);   // the joiner's: the host is in play there (once)
void HostStartAt(int chapter, int mission);  // host/start.cpp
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
static BOOL s_canLoad;           // there is a save: the host may load it
static int s_begin = -1;         // the title's entry the host chose here: 0 New Game, 1 Load Game

BOOL NetLobbyAvailable() { return HostNetAvailable() != 0; }
BOOL NetLobbyOpen() { return s_open; }

// A player who joined a game: the title waits here for the host to be in play (TRUE: it does not go to its demo)
BOOL NetLobbyWaiting() { return HostNetState() == 3; }

// The title's entry to begin now, or -1: the host's choice of New Game or Load Game, made here so that the game is
// hosted from this menu and nowhere else; or, for a player who joined, New Game where the host is, as soon as the
// host is in play (host/start.cpp makes the new game's mission the host's).
int NetLobbyStart() {
	int chapter, mission, begin = s_begin;
	s_begin = -1;
	if (begin >= 0 && HostNetState() == 1) {
		s_open = FALSE;
		return begin;
	}
	if (!HostNetFollow(&chapter, &mission)) return -1;
	HostStartAt(chapter, mission);
	s_open = FALSE;
	return 0;
}

void NetLobbyShow(BOOL canLoad) {
	s_open = TRUE;
	s_canLoad = canLoad;
	s_selected = 0;
	s_heldFor = 0;
	s_note[0] = 0;
	s_browse = FALSE;
	playSound(eSFXFILE_SYS, 0, NULL);
}

// The rows of each state, and what A does on them
enum { ROW_HOST, ROW_JOIN, ROW_PUBLIC, ROW_FIND, ROW_NEW, ROW_LOAD, ROW_COPY, ROW_PASTE, ROW_LEAVE, ROW_REFRESH,
       ROW_GAME, ROW_KICK = ROW_GAME + 10 };
static char s_kick[7][24];
static int Rows(int state, const char ** rows, int * what) {
	int count = 0;
	switch (state) {
	case 1:
		rows[count] = "New Game", what[count++] = ROW_NEW;
		if (s_canLoad) rows[count] = "Load Game", what[count++] = ROW_LOAD;
		rows[count] = "Copy the code", what[count++] = ROW_COPY;
		rows[count] = "Paste a reply code", what[count++] = ROW_PASTE;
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
	else if (what == ROW_NEW) s_begin = 0;
	else if (what == ROW_LOAD) s_begin = 1;
	else if (what == ROW_COPY) { HostNetCopy(); strcpy(s_note, "Copied."); }
	else if (what == ROW_PASTE) strcpy(s_note, HostNetPaste() ? "Reply code taken." : "No reply code on the clipboard.");
	else if (what == ROW_LEAVE) HostNetCancel();
	else if (what >= ROW_KICK) HostNetKick(HostNetMember(what - ROW_KICK));
	else if (what >= ROW_GAME) { HostNetJoinGame(what - ROW_GAME); s_browse = FALSE; }
	if (what != ROW_COPY && what != ROW_PASTE) s_selected = 0;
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
