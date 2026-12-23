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

// A text of the game that names a pad's button, for a player on the keyboard: "Press the B Button to go back." is
// "Press Shift to go back." with the key they have for B. Every line the game draws and measures comes through here
// (drawText, drawTextEx and TextStringWidth, x64/edits.py), so a line set by its width stays where it belongs. The
// text itself on a pad, where no button is named, or where the button has no key. A box's text broken across lines
// ("press the B $nbutton") is not one of these and stays.
static BOOL Same(const char * text, const char * word) {   // text begins with word, whatever the case
	for (; *word; text++, word++) {
		char a = *text, b = *word;
		if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
		if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
		if (a != b) return FALSE;
	}
	return TRUE;
}

static BOOL Letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c & 0x80); }

// On a pad with the PlayStation's buttons (HostPadSymbols: the Vita's) the letter of a button that a text names is the
// button's symbol, one of the codes 1 to 4 (cross, circle, square, triangle: A, B, X, Y), which the font has a glyph of:
// "Press the B Button" keeps its words. One character for one, so a line's codes stay where they are.
extern "C" int HostPadSymbols(void);   // host/window.cpp

// What can stand between a button's letter and its words: spaces, a new line's code, a colour's, a quote (0x8167)
static const char * SkipCodes(const char * p) {
	for (;;) {
		if (*p == ' ') p++;
		else if (p[0] == '$' && (p[1] == 'n' || p[1] == 'r' || p[1] == 'a')) p += 2;
		else if (p[0] == '$' && p[1] == 'c' && p[2]) p += 3;
		else if ((BYTE)p[0] == 0x81 && ((BYTE)p[1] == 0x67 || (BYTE)p[1] == 0x68)) p += 2;
		else return p;
	}
}

// The symbol of the letter at p, if it names a button there; 0 if not
static char SymbolAt(const char * text, const char * p) {
	static const char letters[] = "ABXY";
	const char * at = strchr(letters, *p);
	if (*p == 0 || at == NULL) return 0;
	const char * q = p;
	BOOL apart = q == text || !Letter(q[-1]);
	for (;;) {   // back over the codes before it
		if (q - text >= 3 && q[-3] == '$' && q[-2] == 'c') q -= 3;
		else if (q - text >= 2 && q[-2] == '$' && (q[-1] == 'n' || q[-1] == 'r')) q -= 2;
		else if (q - text >= 2 && (BYTE)q[-2] == 0x81 && (BYTE)q[-1] == 0x67) q -= 2;
		else break;
		apart = TRUE;
	}
	if (!apart || Letter(p[1])) return 0;
	if (Same(SkipCodes(p + 1), "button") || Same(p + 1, "-Taste")) return (char)(1 + (at - letters));
	static const char * const before[] = { "press ", "bouton ", "touche ", "bot\xF3n ", "pulsante ", "tasto ", "sur ", "presione ", "premere ", "premi " };
	for (size_t i = 0; i < sizeof before / sizeof before[0]; i++) {
		size_t length = strlen(before[i]);
		if ((size_t)(q - text) >= length && Same(q - length, before[i])) return (char)(1 + (at - letters));
	}
	return 0;
}

void MenuKeySymbols(char * text) {
	if (text == NULL || !HostPadSymbols()) return;
	for (char * p = text; *p; p++)
		if (char symbol = SymbolAt(text, p)) *p = symbol;
}

static char * SymbolText(char * text) {
	static char made[8][512];
	static int next;
	const char * p = text;
	while (*p && !SymbolAt(text, p)) p++;
	size_t length = strlen(text);
	if (!*p || length >= sizeof made[0]) return text;
	char * out = made[next++ & 7];
	memcpy(out, text, length + 1);
	MenuKeySymbols(out);
	return out;
}

char * MenuKeyText(char * text) {
	if (text != NULL && HostPadSymbols()) return SymbolText(text);
	// what is before the button's letter and what is behind it: English, then the European discs' languages
	static const struct { const char * before, * behind; } forms[] = {
		{ "the ", " button" }, { "", " button" }, { "le bouton ", "" }, { "bouton ", "" }, { "die ", "-Taste" }, { "", "-Taste" },
		{ "el bot\xF3n ", "" }, { "bot\xF3n ", "" }, { "il pulsante ", "" }, { "pulsante ", "" }, { "il tasto ", "" }, { "tasto ", "" } };
	static const char letters[] = "ABXY";   // the controls 0 to 3 (host/pads.h)
	static char made[8][256];               // (a line is measured, then drawn, and several are up at once)
	static int next;
	if (text == NULL || g_lpActMan == NULL || HostKeyHint(KEY_A) == NULL) return text;
	char * out = NULL;
	size_t used = 0;
	for (const char * p = text; *p; ) {
		const char * key = NULL;
		size_t length = 0;
		if (p == text || !Letter(p[-1])) {
			for (size_t f = 0; f < sizeof forms / sizeof forms[0] && key == NULL; f++) {
				size_t before = strlen(forms[f].before), behind = strlen(forms[f].behind);
				if (!Same(p, forms[f].before)) continue;
				const char * at = strchr(letters, p[before]);
				if (p[before] == 0 || at == NULL || !Same(p + before + 1, forms[f].behind) || Letter(p[before + 1 + behind])) continue;
				if (before == 0 && behind == 0) continue;
				key = HostKeyHint((int)(at - letters));
				length = before + 1 + behind;
			}
		}
		if (key != NULL && out == NULL) {   // the first button named: the text so far, into a buffer of its own
			out = made[next++ & 7];
			used = (size_t)(p - text);
			if (used >= sizeof made[0] - 32) return text;
			memcpy(out, text, used);
		}
		if (out == NULL) { p++; continue; }
		if (used + (key ? strlen(key) : 1) >= sizeof made[0] - 1) return text;   // (too long a line: as it was)
		if (key != NULL) {
			memcpy(out + used, key, strlen(key));
			used += strlen(key);
			p += length;
		} else {
			out[used++] = *p++;
		}
	}
	if (out == NULL) return text;
	out[used] = 0;
	return out;
}
