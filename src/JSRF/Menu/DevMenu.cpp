/* JSRF PC port: the test builds' menu, on BACK (the Vita's SELECT) wherever the game is: any mission of any stage, and any
cutscene, begun at once. It is there to go everywhere the game draws something, so that the shaders of all of it are
recorded (vita/shaderlist.py). The game runs on under it, without the pad and without its texts. What is chosen ends the
mission in play as the pause screen's Return to Title does (CMission.cpp DevMenuLeave), but the sequence goes on to New
Game's step and not to the title, with a new game's save data (host/start.cpp). A cutscene is played by the mission that
plays it on the disc (CMission::RunCmds), whatever its conditions, and then the menu is up again over that mission. No
release has it: vita/build.py defines PORT_DEV for its test builds alone. */
#ifdef PORT_DEV

#include <stdio.h>
#include "../Menu/RoboyMenuFull.hpp"
#include "../Input/PadHost.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Hud/CTextBox.hpp"
#include "../Event/CEventCamera.hpp"
#include "DevMenuList.hpp"

extern "C" void HostDevGo(int chapter, int mission, int character);     // host/start.cpp: the next New Game is this mission
extern "C" int HostDevGoing(void);                                      // which has not begun yet
extern "C" unsigned long HostFrameNumber(void);
void DevMenuLeave();                                                    // Mission/CMission.cpp
void PauseSettingsReset();
void HostLog(const char * format, ...);
float TextStringWidth(float scaleFactor, char * text);

enum { TOP, STAGES, SCENES };
static const int STAGE_COUNT = sizeof s_stages / sizeof *s_stages, SCENE_COUNT = sizeof s_scenes / sizeof *s_scenes, LINES = 20;
static const char * s_characters[7] = { "Beat", "Corn", "Gum", "Combo", "Rhyth", "Soda", "Yoyo" };
static BOOL s_open, s_all, s_texts;
static int s_page = TOP, s_row[3], s_mission[STAGE_COUNT], s_character = 6, s_held, s_wait;
static int s_event = -1;     // the cutscene the mission is begun for
static int s_playing = -1;   // and the same once it plays

static const char * StageName(unsigned stage) {
	switch (stage) {
	case 0x00000: return "Garage";
	case 0x10000: return "Shibuya Terminal";
	case 0x10001: return "Chuo Street";
	case 0x10002: return "Dogenzaka Hill";
	case 0x10003: return "Hikage Street";
	case 0x20000: return "Rokkaku-dai Heights";
	case 0x20001: return "Sewage Facility";
	case 0x20002: return "Kibogaoka Hill";
	case 0x20003: return "Sewage bottom point";
	case 0x20004: return "Fortified Residential Zone";
	case 0x30000: return "99th Street";
	case 0x30001: return "Sky Dinosaurian Square";
	case 0x30002: return "Rokkaku Expo Stadium";
	case 0x30003: return "Highway Zero";
	case 0x30004: return "Skyscraper District";
	default: return NULL;
	}
}

static void StageText(char * text, unsigned stage) {
	const char * name = StageName(stage);
	if (name) sprintf(text, "%s", name);
	else sprintf(text, "Stage %u-%u%s", stage >> 16, stage & 0xFFFF, stage >> 16 == 4 ? " (story)" : stage >> 16 == 5 ? " (versus)" : " (chapter's scenes)");
}

static void Text(float x, float y, DWORD colour, float scale, const char * text) {
	drawText(x, y, 1.05f, colour, scale, scale, (char *)text);
}

// Whether the game's own texts are kept off the screen: the text renderer's buffers are small, and the menu is in front
BOOL DevMenuHidesText() { return s_open && !s_texts; }

// Whether something was chosen here and the game is on its way there: scenes end, the title's menu begins New Game
BOOL DevMenuGoing() { return HostDevGoing(); }

static void Begin(int mission, int event) {
	s_event = event;
	s_playing = -1;
	s_open = FALSE;
	HostLog("dev menu: mission %d, cutscene %d", mission, event);
	HostDevGo(mission / 100, mission % 100, s_character);
}

static int Rows() { return s_page == TOP ? 3 : s_page == STAGES ? STAGE_COUNT : SCENE_COUNT; }

static void Input(UINT pressed, const Inputs & in) {
	int & row = s_row[s_page];
	if (s_all) {   // one cutscene after another, until a button is pressed
		if (pressed) s_all = FALSE;
		else if (--s_wait <= 0) {
			if (++s_row[SCENES] < SCENE_COUNT) Begin(s_scenes[s_row[SCENES]].mission, s_scenes[s_row[SCENES]].event);
			else s_row[SCENES] = 0, s_all = FALSE;
		}
		return;
	}
	if (pressed & 8) {   // B
		if (s_page == TOP) s_open = FALSE;
		s_page = TOP;
		playSound(eSFXFILE_SYS, 2, NULL);
		return;
	}
	if (pressed & 5) {   // A or start
		playSound(eSFXFILE_SYS, 0, NULL);
		if (s_page == TOP) {
			if (row < 2) s_page = row == 0 ? STAGES : SCENES;
			else s_character = (s_character + 1) % 7;
		} else if (s_page == STAGES) Begin(s_stages[row].missions[s_mission[row]], -1);
		else Begin(s_scenes[row].mission, s_scenes[row].event);
		return;
	}
	if (s_page == SCENES && pressed & 0x40) {   // Y
		s_all = TRUE;
		Begin(s_scenes[row].mission, s_scenes[row].event);
		return;
	}
	int vertical = 0, horizontal = 0;
	if (in.downButtonMask & 0x1000 || in.lStickY <= -0.5f) vertical = -1;
	if (in.downButtonMask & 0x2000 || in.lStickY >= 0.5f) vertical = 1;
	if (in.downButtonMask & 0x4000 || in.lStickX <= -0.5f) horizontal = -1;
	if (in.downButtonMask & 0x8000 || in.lStickX >= 0.5f) horizontal = 1;
	if (!vertical && !horizontal) {
		s_held = 0;
		return;
	}
	BOOL take = s_held == 0 || (s_held >= 20 && (s_held - 20) % 6 == 0);
	s_held++;
	if (!take) return;
	if (vertical) row = (row + vertical + Rows()) % Rows();
	else if (s_page == TOP && row == 2) s_character = (s_character + horizontal + 7) % 7;
	else if (s_page == STAGES) s_mission[row] = (s_mission[row] + horizontal + s_stages[row].count) % s_stages[row].count;
	else if (s_page == SCENES) {
		row += horizontal * 10;
		if (row < 0) row = 0;
		if (row >= SCENE_COUNT) row = SCENE_COUNT - 1;
	}
	playSound(eSFXFILE_SYS, 1, NULL);
}

// Each tick, once the pads are read: BACK opens and closes the menu, and the game gets nothing of the pads while it is
// open, nor of what is still held from it after
void DevMenuTick() {
	static UINT s_last;
	static BOOL s_swallow;
	if (HostDevGoing()) DevMenuLeave();
	const Inputs in = g_inputs[g_activeController_MAYBE];
	UINT down = in.downButtonMask, pressed = down & ~s_last;
	s_last = down;
	if (pressed & 2 && g_lpActMan->GetAction(eACTID_TEXTRENDERER) != NULL) {
		s_open = !s_open;
		s_all = FALSE;
		s_held = 0;
		s_swallow = TRUE;
	} else if (s_open) Input(pressed, in);
	if (s_open) s_swallow = TRUE;
	else if (!down) s_swallow = FALSE;
	if (!s_swallow) return;
	for (UINT i = 0; i < 4; i++) {
		Inputs & pad = g_inputs[i];
		pad.pressedButtonMask = pad.releasedButtonMask = pad.heldButtonMask = pad.downButtonMask = 0;
		pad.lStickX = pad.lStickY = pad.rStickX1 = pad.rStickX2 = pad.rStickY1 = pad.rStickY2 = 0;
		pad.lTrigger = pad.rTrigger = pad.lStickMagnitude = 0;
	}
	g_activeControllerInput_MAYBE = g_inputs[g_activeController_MAYBE];
}

// The hint in the title's menu, over the settings'
void DevMenuHint() {
	Text(40.0f, 426.0f, 0xFFFFA000, 0.6f, "SELECT  Dev Menu");
}

// The dark over the game behind the menu, drawn by the text renderer before its texts
void DevMenuBackdrop() {
	static unsigned long drawn = (unsigned long)-1;
	unsigned long frame = HostFrameNumber();
	if (!s_open || frame == drawn) return;
	drawn = frame;
	ScreenVertex box[2] = {
		{ -200.0f, 0.0f, 0xC8000000, 0.0f, 0.0f, 0.0f },
		{ 840.0f, 480.0f, 0xC8000000, 0.0f, 1.0f, 1.0f },
	};
	for (UINT stage = 0; stage < 2; stage++) {
		if (g_texIndexPerStage[stage] == -1) continue;
		g_texIndexPerStage[stage] = -1;
		g_pMGameGLInterface->setTextureByIndex(stage, -1);
	}
	g_quadBatch->SetScale(1.06f, 0);
	g_quadBatch->DrawQuad(box, 1);
	g_quadBatch->SetScale(5.0f, 0);
}

static void Draw() {
	char line[96], name[48];
	int selected = s_row[s_page], rows = Rows();
	Text(90.0f, 22.0f, 0xFFFFFFFF, 0.9f, s_page == TOP ? "Dev Menu" : s_page == STAGES ? "Areas" : "Cutscenes");
	int first = selected - LINES / 2;
	if (first > rows - LINES) first = rows - LINES;
	if (first < 0) first = 0;
	for (int i = first; i < rows && i < first + LINES; i++) {
		float y = 56.0f + (i - first) * 18.5f;
		DWORD colour = i == selected ? 0xFFFFA000 : 0xFFFFFFFF;
		if (i == selected) Text(68.0f, y, colour, 0.55f, ">");
		if (s_page == TOP) {
			if (i == 2) sprintf(line, "Character: %s", s_characters[s_character]);
			else sprintf(line, "%s", i == 0 ? "Areas" : "Cutscenes");
			Text(90.0f, y, colour, 0.55f, line);
		} else if (s_page == STAGES) {
			StageText(name, s_stages[i].stage);
			Text(90.0f, y, colour, 0.55f, name);
			int mission = s_stages[i].missions[s_mission[i]];
			sprintf(line, "< %d-%02d >  %d of %d", mission / 100, mission % 100, s_mission[i] + 1, s_stages[i].count);
			Text(380.0f, y, colour, 0.55f, line);
		} else {
			StageText(name, s_scenes[i].stage);
			sprintf(line, "%03d", s_scenes[i].event);
			Text(90.0f, y, colour, 0.55f, line);
			Text(150.0f, y, colour, 0.55f, name);
			sprintf(line, "%d-%02d", s_scenes[i].mission / 100, s_scenes[i].mission % 100);
			Text(470.0f, y, colour, 0.55f, line);
		}
	}
	Text(90.0f, 446.0f, 0xFFFFFFFF, 0.5f, s_all ? "Playing them all: press a button to stop" :
	     s_page == TOP ? "\1 Choose    \2 Close" : s_page == STAGES ? "\1 Go    LEFT/RIGHT Mission    \2 Back" :
	     "\1 Play    \4 Play all from here    LEFT/RIGHT Ten    \2 Back");
}

// The menu's texts, before the frame is drawn (ActMan.cpp)
void DevMenuOverlay() {
	if (!s_open) return;
	s_texts = TRUE;
	Draw();
	s_texts = FALSE;
}

// CMission's: the cutscene its mission was begun for (-1: none, or it plays already), its beginning and its end
int DevMenuEvent() { return HostDevGoing() ? -1 : s_event; }
void DevMenuEventBegins(int event) {
	if (event == s_event && !HostDevGoing()) s_playing = event, s_event = -1;
}
static void Over() {
	s_open = TRUE;
	s_page = SCENES;
	s_held = 0;
	s_wait = 60;
}
void DevMenuEventFails() {
	HostLog("dev menu: cutscene %d cannot be played", s_event);
	s_event = -1;
	Over();
}
void DevMenuEventEnds(int event) {
	if (event != s_playing) return;
	s_playing = -1;
	Over();
}
#endif
