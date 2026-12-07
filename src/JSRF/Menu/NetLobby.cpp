/* JSRF PC port: Multiplayer, the title menu's fourth entry (CTitleScreen draws and reads it, as it does the settings).

Host a game or join one with the host's code (host/net.cpp); then close this and play: New Game or Load Game, each
player their own. The players who are in the same place see each other there (Player/NetGhost.cpp). */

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
unsigned long HostFrameNumber(void);
}

static BOOL s_open;
static int s_selected, s_heldFor;
static char s_note[64];
static BOOL s_browse;            // the list of public games is shown
static char s_games[10][48];

BOOL NetLobbyAvailable() { return HostNetAvailable() != 0; }
BOOL NetLobbyOpen() { return s_open; }

void NetLobbyShow() {
	s_open = TRUE;
	s_selected = 0;
	s_heldFor = 0;
	s_note[0] = 0;
	s_browse = FALSE;
	playSound(eSFXFILE_SYS, 0, NULL);
}

// The rows of each state, and what A does on them
static char s_kick[7][24];
static int Rows(int state, const char ** rows) {
	switch (state) {
	case 1: {
		rows[0] = "Copy the code again";
		rows[1] = "Paste a friend's reply code";
		rows[2] = "Stop hosting";
		int count = 3;
		for (int n = 0; n < 7 && HostNetMember(n) >= 0; n++) {
			sprintf(s_kick[n], "Remove Player %d", HostNetMember(n) + 1);
			rows[count++] = s_kick[n];
		}
		return count;
	}
	case 2:
	case 3:
		rows[0] = "Leave the game";
		return 1;
	default: {
		if (s_browse) {
			int count = 0;
			while (count < 10 && HostNetGame(count, s_games[count], sizeof s_games[0])) {
				rows[count] = s_games[count];
				count++;
			}
			rows[count++] = "Refresh the list";
			return count;
		}
		rows[0] = "Host a private game (friends join with your code)";
		rows[1] = "Join with a code (copy the host's code first)";
		if (!HostNetListed()) return 2;
		rows[2] = "Host a public game (anyone can find it)";
		rows[3] = "Find a public game";
		return 4;
	}
	}
}

static void Choose(int state) {
	s_note[0] = 0;
	switch (state) {
	case 1:
		if (s_selected == 0) {
			HostNetCopy();
			strcpy(s_note, "Copied.");
		} else if (s_selected == 1) {
			strcpy(s_note, HostNetPaste() ? "Reply code taken." : "No reply code on the clipboard.");
		} else if (s_selected == 2) {
			HostNetCancel();
			s_selected = 0;
		} else {
			HostNetKick(HostNetMember(s_selected - 3));
			s_selected = 0;
		}
		break;
	case 2:
	case 3:
		HostNetCancel();
		s_selected = 0;
		break;
	default:
		if (s_browse) {
			char row[48];
			if (HostNetGame(s_selected, row, sizeof row)) {
				HostNetJoinGame(s_selected);
				s_browse = FALSE;
			} else {
				HostNetBrowse();
			}
		} else if (s_selected == 0) HostNetHost();
		else if (s_selected == 1) HostNetJoin();
		else if (s_selected == 2) HostNetHostPublic();
		else {
			s_browse = TRUE;
			HostNetBrowse();
		}
		s_selected = 0;
		break;
	}
	playSound(eSFXFILE_SYS, 0, NULL);
}

// Reads the pad while Multiplayer is open; FALSE when it is not, and the title reads it.
BOOL NetLobbyInput() {
	if (!s_open) return FALSE;
	char text[512];
	int state = HostNetLobby(text, sizeof text);
	const char * rows[16];
	int count = Rows(state, rows);
	if (s_selected >= count) s_selected = 0;
	const Inputs & in = g_activeControllerInput_MAYBE;
	if ((in.pressedButtonMask & (8 | 2)) && s_browse && state != 1 && state != 2 && state != 3) {   // back from the list
		s_browse = FALSE;
		s_selected = 0;
		playSound(eSFXFILE_SYS, 2, NULL);
		return TRUE;
	}
	if (in.pressedButtonMask & (8 | 2)) {   // B or back: closed (a game hosted or joined goes on)
		s_open = FALSE;
		playSound(eSFXFILE_SYS, 2, NULL);
		return TRUE;
	}
	if (in.pressedButtonMask & (4 | 1)) {   // A or start
		Choose(state);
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
	char text[512];
	int state = HostNetLobby(text, sizeof text);
	Text(70.0f, 80.0f, 0xFFFFFFFF, 0.9f, "Multiplayer");
	float y = 122.0f;
	if (state == 0 && !s_browse) {
		Text(70.0f, y, 0xFFFFFFFF, 0.5f, "Skate the streets with other players: everyone plays their own");
		Text(70.0f, y + 18.0f, 0xFFFFFFFF, 0.5f, "game, and sees the others who are in the same place.");
		y += 54.0f;
	} else if (state == 0 || state == 5) {
		if (s_browse) {
			char row[48];
			Text(70.0f, y, 0xFFFFFFFF, 0.5f, HostNetBrowsing() ? "Asking for the public games..." :
			     HostNetGame(0, row, sizeof row) ? "Public games:" : "No public games right now.");
			y += 28.0f;
		}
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
	const char * rows[16];
	int count = Rows(state, rows);
	if (s_selected >= count) s_selected = 0;
	for (int i = 0; i < count; i++, y += 22.0f) {
		DWORD colour = i == s_selected ? 0xFFFFA000 : 0xFFFFFFFF;
		if (i == s_selected) Text(50.0f, y, colour, 0.6f, ">");
		Text(70.0f, y, colour, 0.6f, rows[i]);
	}
	if (s_note[0]) Text(70.0f, y + 10.0f, 0xFFFFA000, 0.5f, s_note);
	if (state == 1 || state == 3)
		Text(70.0f, 412.0f, 0xFFFFFFFF, 0.5f, "Press B, then start or load your game: you stay connected.");
	Text(70.0f, 432.0f, 0xFFFFFFFF, 0.5f, "UP/DOWN Select    A Choose    B Back");
}
