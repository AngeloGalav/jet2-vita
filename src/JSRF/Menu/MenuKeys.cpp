/* JSRF PC port: the keys of a menu, for a player on the keyboard.

The disc's menus say nothing of what is pressed in them: a pad's A and B are known. A keyboard's are whatever the
player set, so while the keyboard is what they last pressed (host/input.cpp's HostKeyHint, which says nothing of a
player on a pad), every menu has a line along its bottom edge with the keys that choose, go back and move, and what
else the menu has: "Space  Select    Shift  Back    WASD  Move". The pause screen's and the title's own hints
(PauseSettings.cpp: the settings, the title screen) stand over it, and the settings have their own line while open.
*/

#include "../Event/Action.hpp"
#include <string.h>
#include <stdio.h>

extern "C" const char * HostKeyHint(int control);   // host/input.cpp: a control's key (host/pads.h's order), or null on a pad
void drawText(float x, float y, float z, D3DCOLOR colour, float scaleX, float scaleY, char * str);
BOOL PauseSettingsOpen();   // PauseSettings.cpp
BOOL NetLobbyOpen();        // NetLobby.cpp: Online, which has its own line

enum { KEY_A = 0, KEY_B = 1, KEY_START = 9, KEY_UP = 16, KEY_DOWN = 17, KEY_LEFT = 18, KEY_RIGHT = 19 };

static BOOL Up(int id) { return g_lpActMan->GetAction((eACTID)id) != NULL; }

// "Space  Select    " after what the line has so far, if the control has a key
static void Add(char * line, int control, const char * does) {
	const char * key = HostKeyHint(control);
	if (key == NULL || strlen(line) > 150) return;
	sprintf(line + strlen(line), "%s%s  %s", line[0] ? "    " : "", key, does);
}

// The four keys that move: "WASD" of four letters, else "Up/Down/Left/Right"
static void AddMove(char * line) {
	const char * up = HostKeyHint(KEY_UP), * down = HostKeyHint(KEY_DOWN), * left = HostKeyHint(KEY_LEFT), * right = HostKeyHint(KEY_RIGHT);
	if (up == NULL || down == NULL || left == NULL || right == NULL || strlen(line) > 120) return;
	const char * gap = line[0] ? "    " : "";
	if (!up[1] && !down[1] && !left[1] && !right[1]) sprintf(line + strlen(line), "%s%s%s%s%s  Move", gap, up, left, down, right);
	else sprintf(line + strlen(line), "%s%s/%s/%s/%s  Move", gap, up, down, left, right);
}

// Each frame (CActMan's draw): the line of the menu that is up, if one is and the player is on the keyboard
void MenuKeyHints() {
	if (g_lpActMan == NULL || HostKeyHint(KEY_A) == NULL || PauseSettingsOpen() || NetLobbyOpen()) return;
	BOOL title = Up(eACTID_TITLESCREEN), pause = Up(eACTID_PAUSESCREEN);
	BOOL menu = title || pause || Up(eACTID_ROBOYMENUFULL) || Up(eACTID_CHARACTERSELECT) || Up(eACTID_SAVEMENU) ||
	            Up(eACTID_MESSAGEBOX) || Up(eACTID_GRAFFITIMENU) || Up(eACTID_GRAFFITIEDITOR) || Up(eACTID_GRAFFITITAGSELECT) ||
	            Up(eACTID_VERSUSTAGSELECT) || Up(eACTID_VERSUSMODESELECT) || Up(eACTID_VSMENU_MAYBE);
	for (int id = eACTID_MENUCHILD_MAYBE_MIN; id <= eACTID_MENUCHILD_MAYBE_MAX && !menu; id++) menu = Up(id);
	if (!menu) return;
	char line[200];
	line[0] = 0;
	Add(line, KEY_A, "Select");
	Add(line, KEY_B, "Back");
	AddMove(line);
	if (pause) Add(line, KEY_START, "Resume");
	else if (title) Add(line, KEY_START, "Start");
	drawText(41.0f, 463.0f, 1.05f, 0xC0000000, 0.5f, 0.5f, line);
	drawText(40.0f, 462.0f, 1.05f, 0xFFFFFFFF, 0.5f, 0.5f, line);
}
