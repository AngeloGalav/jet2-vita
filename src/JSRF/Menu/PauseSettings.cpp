/* JSRF PC port: the settings on the pause screen. Y on the pause menu opens them over it (CPauseScreen draws them,
PauseScreenInput reads them); a change takes effect at once and is kept in the save data, as the garage's
Options page keeps it. */

#include <stdio.h>
#include "../Menu/RoboyMenuFull.hpp"
#include "../Input/PadHost.hpp"
#include "../Files/SaveData.hpp"
#include "../Files/Language.hpp"
#include "../Sound/TrtSoundXbox.hpp"
#include "../Hud/CTextBox.hpp"
#include "../Event/CEventCamera.hpp"
#include "../Event/ActSequence.hpp"

extern char ** g_optionsPageNames[5];
extern "C" int HostDisplayWidth();
extern "C" int HostDisplayHeight();
extern "C" int HostIsFullscreen();
extern "C" void HostCycleResolution(int direction);
extern "C" void HostToggleFullscreen();
extern "C" void HostGraphicsChange(int item, int direction);   // host/window.cpp
extern "C" void HostGraphicsText(int item, char * text, int size);
extern "C" int HostGraphicsLocked(int item);   // drawn faint: it can't be changed now
extern "C" int HostGraphicsHidden(int item);   // left out of the list (host/window.cpp)
extern "C" int HostSettingHidden(int item);    // the same of the rows before GRAPHICS
extern "C" void HostResolutionText(char * text, int size);
extern "C" int HostPadSymbols(void);           // the pad's buttons are the PlayStation's (MenuKeys.cpp)
extern "C" void HostGraphicsShowing(int item);   // the selected item, every frame the settings are drawn (host/device.cpp)
extern "C" unsigned long HostFrameNumber(void);   // host/device.cpp
void HostLog(const char * format, ...);   // host/log.cpp

// The settings by number: vibration, music volume, effect volume, music shuffle, resolution, fullscreen, then the
// launcher's graphics settings (GRAPHICS on, host/window.cpp's numbers after it): update rate, draw distance, object
// draw distance, visibility list, fog, anisotropic filtering, anti-aliasing, render scale, vsync, HDR and how bright its
// white is, freelook (with the recentring in one: 12, the old mouse mode, and 20 are not rows), the mouse's
// sensitivity, the sound's output (14: what the 3D sounds are placed for, host/sound.cpp) and the custom music, then
// HDR's peak and the HUD's white (18 and 19, the highlights
// and the colours, are the game's look and not rows), and the sticks' sensitivity and dead zone. ROWS of them are
// shown, in s_order, in four groups: the controls (freelook, the mouse's and the right stick's sensitivity, the
// sticks' dead zone, vibration), from AUDIO the sound (its output, the effects' and the music's volume, the music shuffle, the custom music), from
// DISPLAY the display (the launcher's Display page in its order) and from QUALITY the graphics (the page's second
// half). The display's and the graphics' rows show the game behind them, so that what they change can be seen. HDR's
// three detail rows (its white, peak and HUD white) are left out, drawn and moved through, while HDR is off
// (HostGraphicsHidden).
// The frame rate, the textures' detail, the cans' glow and how many people there are (23 to 26) are the Vita's, which has none of the rows about a window, a mouse or HDR.
static const int ITEMS = 33, ROWS = 28, GRAPHICS = 6, AUDIO = 5, DISPLAY = 10, QUALITY = 20, HDR_WHITE = GRAPHICS + 10, MOUSE_SENS = GRAPHICS + 13, STICK_SENS = GRAPHICS + 21, STICK_DEAD = GRAPHICS + 22;
static const int HDR_PEAK = GRAPHICS + 16;
static const int s_order[ROWS] = { GRAPHICS + 11, MOUSE_SENS, STICK_SENS, STICK_DEAD, 0,
                                    GRAPHICS + 14, 2, 1, 3, GRAPHICS + 15,
                                    5, 4, GRAPHICS + 23, GRAPHICS + 7, GRAPHICS + 0, GRAPHICS + 8, GRAPHICS + 9, HDR_WHITE, HDR_PEAK, GRAPHICS + 17,
                                    GRAPHICS + 24, GRAPHICS + 6, GRAPHICS + 5, GRAPHICS + 1, GRAPHICS + 2, GRAPHICS + 4, GRAPHICS + 26, GRAPHICS + 25 };
static const char * s_graphicsNames[ITEMS - GRAPHICS] = {
	"Update Rate", "Draw Distance", "Object Draw Distance", "" /* 3: unused */, "Fog", "Anisotropic Filtering",
	"Anti-aliasing", "Render Scale", "VSync", "HDR", "HDR Brightness", "Freelook", "Camera Mode", "Mouse Sensitivity", "Sound Output", "Custom Music",
	"HDR Peak", "HDR HUD Brightness", "HDR Highlights", "HDR Colour", "Camera Recentering", "Stick Sensitivity", "Stick Dead Zone", "Frame Rate", "Texture Quality", "Can Glow", "Pedestrians"
};

// Whether a row of s_order is left out now
static BOOL Hidden(int row) {
	int item = s_order[row];
	return item >= GRAPHICS ? HostGraphicsHidden(item - GRAPHICS) : HostSettingHidden(item);
}
static BOOL s_open;
static int s_selected;   // a row of s_order
static int s_heldFor, s_repeatAt;      // ticks the held direction has been held, and the tick it repeats next
static float s_stickY, s_stickX;       // the stick as last read, for its edges
static char * s_shuffleNames[3] = { "Normal", "Shuffle Chapter Music", "Shuffle All Music" };

BOOL PauseSettingsOpen() { return s_open; }

// While a display or graphics setting is selected the game is drawn behind the settings (src/JSRF/Event/ActMan.cpp), so
// that what it changes can be seen.
BOOL PauseSettingsSeeThrough() { return s_open && s_selected >= DISPLAY; }

extern "C" int HostNetSession(void);   // host/net.cpp

void PauseSettingsShow() {
	// not in a network session: the settings would open on every machine, and change each one's
	if (HostNetSession()) return;
	s_open = TRUE;
	s_selected = 0;
	s_heldFor = 0;
	s_stickX = s_stickY = 0.0f;
	playSound(eSFXFILE_SYS, 0, NULL);
}

static void Change(int direction) {
	float music, effects;
	g_SaveData.GetVolumeSettings(&music, &effects);
	int item = s_order[s_selected];
	switch (item) {
	case 0:
		g_SaveData.SetRumbleEnabled(!g_SaveData.GetRumbleEnabled());
		if (g_SaveData.GetRumbleEnabled()) g_rumble.Start(g_activeController_MAYBE, 1, NULL);
		break;
	case 1:
	case 2: {
		float & volume = item == 1 ? music : effects;
		volume += direction * 0.05f;
		if (volume < 0.0f) volume = 0.0f;
		if (volume > 1.0f) volume = 1.0f;
		g_SaveData.SetVolumeSettings(music, effects);
		break;
	}
	case 3: {
		int mode = (int)g_SaveData.GetMusicShuffle() + direction;
		g_SaveData.SetMusicShuffle(mode < 0 ? 2 : mode > 2 ? 0 : mode);
		break;
	}
	case 4:
		HostCycleResolution(direction);
		break;
	case 5:
		HostToggleFullscreen();
		break;
	default:
		HostGraphicsChange(item - GRAPHICS, direction);
		break;
	}
	playSound(eSFXFILE_SYS, 1, NULL);
	// the change, in the log: the setting and what it is now
	char value[64];
	g_SaveData.GetVolumeSettings(&music, &effects);
	switch (item) {
	case 0: sprintf(value, "%s", g_SaveData.GetRumbleEnabled() ? "On" : "Off"); break;
	case 1: sprintf(value, "%d%%", (int)(music * 100.0f + 0.5f)); break;
	case 2: sprintf(value, "%d%%", (int)(effects * 100.0f + 0.5f)); break;
	case 3: sprintf(value, "%s", s_shuffleNames[g_SaveData.GetMusicShuffle() <= 2 ? g_SaveData.GetMusicShuffle() : 0]); break;
	case 4: HostResolutionText(value, sizeof value); break;
	case 5: sprintf(value, "%s", HostIsFullscreen() ? "On" : "Off"); break;
	default: HostGraphicsText(item - GRAPHICS, value, sizeof value); break;
	}
	HostLog("setting: %s = %s", item < GRAPHICS ? g_optionsPageNames[1][item]   /* English */ : s_graphicsNames[item - GRAPHICS], value);
}

// Reads the pad while the settings are open; FALSE when they are not, and the pause menu reads it.
BOOL PauseSettingsInput() {
	if (!s_open) return FALSE;
	HostScreen("settings row=%d item=%d", s_selected, s_order[s_selected]);   // port: a test's script steps on it (host/script.cpp)
	const Inputs & in = g_activeControllerInput_MAYBE;
	if (in.pressedButtonMask & (0x40 | 8 | 2 | 4 | 1)) {   // Y, B, back, A or start: closed
		s_open = FALSE;
		playSound(eSFXFILE_SYS, 2, NULL);
		return TRUE;
	}
	// a direction is taken when pressed, then again every 6 ticks after 20 held (volumes step by 5%)
	int vertical = 0, horizontal = 0;
	if (in.downButtonMask & 0x1000 || in.lStickY <= -0.5f) vertical = -1;
	if (in.downButtonMask & 0x2000 || in.lStickY >= 0.5f) vertical = 1;
	if (in.downButtonMask & 0x4000 || in.lStickX <= -0.5f) horizontal = -1;
	if (in.downButtonMask & 0x8000 || in.lStickX >= 0.5f) horizontal = 1;
	if (!vertical && !horizontal) {
		s_heldFor = 0;
		return TRUE;
	}
	BOOL take = s_heldFor == 0 || (s_heldFor >= 20 && (s_heldFor - 20) % 6 == 0);
	s_heldFor++;
	if (!take) return TRUE;
	if (vertical) {
		do s_selected = (s_selected + vertical + ROWS) % ROWS;
		while (Hidden(s_selected));
		playSound(eSFXFILE_SYS, 1, NULL);
	} else if (horizontal && (s_heldFor == 1 || s_order[s_selected] == 1 || s_order[s_selected] == 2 || s_order[s_selected] == HDR_WHITE || s_order[s_selected] == HDR_PEAK || s_order[s_selected] == MOUSE_SENS || s_order[s_selected] == STICK_SENS || s_order[s_selected] == STICK_DEAD)) {
		Change(horizontal);   // only the volumes, HDR's brightness and peak, the mouse's sensitivity and the sticks' repeat
	}
	return TRUE;
}

// Where the settings are drawn on the 640x480 picture: the title, the first row and the furthest the last goes down
static const float TITLE_Y = 22.0f, FIRST_Y = 50.0f, LAST_Y = 436.0f, MOST_STEP = 17.0f;

static void Text(float x, float y, DWORD colour, float scale, char * text) {
	drawText(x, y, 1.05f, colour, scale, scale, text);
}

void PauseSettingsReset() { s_open = FALSE; }

// The pause screen's teal over the whole window behind the settings where nothing else is behind them (the garage's
// menu, its page hidden); none while a display or graphics setting is selected, which shows the game instead.
void PauseSettingsBackdrop() {
	if (!s_open || PauseSettingsSeeThrough()) return;
	static unsigned long drawn = (unsigned long)-1;
	unsigned long frame = HostFrameNumber();
	if (frame == drawn) return;
	drawn = frame;
	ScreenVertex box[2] = {
		{ 0.0f, 0.0f, 0xFF469696, 0.0f, 0.0f, 0.0f },
		{ 640.0f, 480.0f, 0xFF469696, 0.0f, 1.0f, 1.0f },
	};
	if (g_texIndexPerStage[0] != -1) {
		g_texIndexPerStage[0] = -1;
		g_pMGameGLInterface->setTextureByIndex(0, -1);
	}
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
	g_quadBatch->SetScale(1.51f, 0);
	g_quadBatch->DrawQuad(box, 1);
	g_quadBatch->SetScale(5.0f, 0);
}

// host/input.cpp: the key of a control (3 Y, 1 B, 16 to 19 the left stick up, down, left, right) while the player is on
// the keyboard, else null
extern "C" const char * HostKeyHint(int control);

// "Y  Settings" in the bottom left corner: the pause screen's and the title menu's hint; the key that is Y for a
// player on the keyboard
void DrawSettingsHint() {
	const char * key = HostKeyHint(3);
	char text[48];
	sprintf(text, "%s  Settings", key ? key : HostPadSymbols() ? "\4" : "Y");
	Text(40.0f, 444.0f, 0xFFFFFFFF, 0.6f, text);
}

// Return to Title, on the pause screen's X: offered in a story's mission, where the sequence waits for the mission to
// end and then goes to the step the mission names (CActSequence::ReturnFromStoryOrVsMission). A tutorial or a test run
// from the garage ends in the garage's menu whatever is named, so it is not offered there.
BOOL PauseTitleOffered() {
	CActSequence * sequence = (CActSequence *)g_lpActMan->GetAction((eACTID)0);
	return sequence != NULL && sequence->m_NextMethod == eSEQUENCE_WaitEndStoryOrVsMission;
}

// The port's version in the bottom right corner of the title's menu, where it has one (host/window.cpp)
extern "C" const char * HostPortVersion(void);
float TextStringWidth(float scaleFactor, char * text);
void DrawPortVersion() {
	const char * version = HostPortVersion();
	if (version) Text(600.0f - TextStringWidth(0.6f, (char *)version), 444.0f, 0xFFFFFFFF, 0.6f, (char *)version);
}

// "X  Title Screen" above the settings' hint, with the key that is X for a player on the keyboard
void DrawTitleHint() {
	const char * key = HostKeyHint(2);
	char text[48];
	sprintf(text, "%s  Title Screen", key ? key : HostPadSymbols() ? "\3" : "X");
	Text(40.0f, 426.0f, 0xFFFFFFFF, 0.6f, text);
}

// Drawn by the pause screen, the title and the garage's menu, on the 640x480 picture: the settings in place of its
// children while open, else the hint over them. Once a frame: the garage's menu is drawn twice in one, and its second
// copy of the text overflowed the text renderer's buffers into stray letters.
void PauseSettingsOverlay() {
	static unsigned long drawn = (unsigned long)-1;
	unsigned long frame = HostFrameNumber();
	if (frame == drawn) return;
	drawn = frame;
	if (!s_open) {
		DrawSettingsHint();
		return;
	}
	float music, effects;
	g_SaveData.GetVolumeSettings(&music, &effects);
	char resolution[32], musicText[16], effectText[16];
	HostResolutionText(resolution, sizeof resolution);
	sprintf(musicText, "%d%%", (int)(music * 100.0f + 0.5f));
	sprintf(effectText, "%d%%", (int)(effects * 100.0f + 0.5f));
	DWORD shuffle = g_SaveData.GetMusicShuffle();
	char * values[GRAPHICS] = {
		g_SaveData.GetRumbleEnabled() ? (char *)"On" : (char *)"Off", musicText, effectText,
		s_shuffleNames[shuffle <= 2 ? shuffle : 0], resolution, HostIsFullscreen() ? (char *)"On" : (char *)"Off"
	};
	char graphics[ITEMS - GRAPHICS][48];
	Text(90.0f, TITLE_Y, 0xFFFFFFFF, 0.9f, "Settings");
	// the display's HDR peak is set by a pattern drawn over the picture while its row is selected (host/device.cpp)
	HostGraphicsShowing(s_order[s_selected] >= GRAPHICS ? s_order[s_selected] - GRAPHICS : -1);
	// the rows shown, from FIRST_Y with a gap between the groups, spread down to LAST_Y (above the keys' hint) and no
	// further apart than MOST_STEP
	int shown = 0;
	for (int row = 0; row < ROWS; row++) if (!Hidden(row)) shown++;
	float gap = 10.0f;
	float step = shown > 1 ? (LAST_Y - FIRST_Y - 3 * gap) / (shown - 1) : MOST_STEP;
	if (step > MOST_STEP) step = MOST_STEP;
	int line = 0;
	for (int row = 0; row < ROWS; row++) {
		if (Hidden(row)) continue;
		int i = s_order[row];
		float y = FIRST_Y + line * step + (row >= AUDIO ? gap : 0.0f) + (row >= DISPLAY ? gap : 0.0f) + (row >= QUALITY ? gap : 0.0f);
		line++;
		DWORD colour = row == s_selected ? 0xFFFFA000 : 0xFFFFFFFF;
		if (i >= GRAPHICS && HostGraphicsLocked(i - GRAPHICS)) colour = (colour & 0x00FFFFFF) | 0x60000000;
		const char * name = i < GRAPHICS ? g_optionsPageNames[g_Language.Get()][i] : s_graphicsNames[i - GRAPHICS];
		char * value = i < GRAPHICS ? values[i] : nullptr;
		if (i >= GRAPHICS) {
			HostGraphicsText(i - GRAPHICS, graphics[i - GRAPHICS], sizeof graphics[0]);
			value = graphics[i - GRAPHICS];
		}
		if (row == s_selected) Text(68.0f, y, colour, 0.52f, ">");
		Text(90.0f, y, colour, 0.52f, (char *)name);
		Text(340.0f, y, colour, 0.52f, value);
	}
	const char * up = HostKeyHint(16), * down = HostKeyHint(17), * left = HostKeyHint(18), * right = HostKeyHint(19);
	const char * y = HostKeyHint(3), * b = HostKeyHint(1);
	char keys[160];
	if (up && down && left && right && y && b) {
		sprintf(keys, "%s/%s Select    %s/%s Change    %s/%s Close", up, down, left, right, y, b);
		Text(90.0f, 456.0f, 0xFFFFFFFF, 0.5f, keys);
	} else {
		Text(90.0f, 456.0f, 0xFFFFFFFF, 0.5f, (char *)(HostPadSymbols() ? "UP/DOWN Select    LEFT/RIGHT Change    \2 Close" : "UP/DOWN Select    LEFT/RIGHT Change    Y/B Close"));
	}
}
