/* JSRF PC port: Online, the title menu's fourth entry (CTitleScreen draws and reads it, as it does the settings).

Online connects to the world's server (host/online.cpp) and begins the online game: character select, then the stage
with the most players in it, or the Garage. The first time, the player's name is asked for (it is kept in jsrf.ini);
X changes it while the game connects. Every player is in the same game, which is no save's: the story is over, and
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
int  HostNetOnlineAvailable(void);           // host/online.cpp: not in Classic, and there is a server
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
void HostStartOnline(int mission);           // host/start.cpp
void HostNetWorld(void);
unsigned long HostFrameNumber(void);
}

static BOOL s_open;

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

// The title's entry to begin now (0, New Game: host/start.cpp makes it the online game), or -1: once connected
int NetLobbyStart() {
	int mission = 0;
	if (!s_open || !HostNetFollow(&mission)) return -1;
	HostStartOnline(mission);
	s_open = FALSE;
	return 0;
}

// Online chosen: the name first if there is none yet, else straight to the server
void NetLobbyShow() {
	s_open = TRUE;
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
		Text(70.0f, 312.0f, 0xFFFFFFFF, 0.5f, "ENTER / A OK    ESC / B Back");
		return;
	}
	Text(70.0f, 214.0f, 0xFFFFFFFF, 0.55f, text);
	Text(70.0f, 312.0f, 0xFFFFFFFF, 0.5f, state == 5 ? "A Try again    X Change name    B Back" : "X Change name    B Back");
}
