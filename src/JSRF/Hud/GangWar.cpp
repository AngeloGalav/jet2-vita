/* JSRF PC port: what the online game shows of the gangs' war over the world (host/netwire.h has the gangs, whose
graffiti is whose and how many marks there are; Graffiti/NetGraffiti.cpp is the war itself).

NetGangHud, in play: in the corner over the health gauge this player's reputation and cash (netwire.h) on one line; at the right, under the gauge and the cans, each gang by its colour, how much of the world it holds and how much of the stage this
player is in, this player's own gang lit. NetGangMenu, in the Garage's graffiti menu: on the board's 28 cells
those they have not bought are dark, and what the one under the cursor costs. NetGraffitiBuy and NetCharacterTake are
the buying: the confirm button on a graffiti or a character that is not theirs buys it, if they have the cash. */

#include <stdio.h>
#include "CTextBox.hpp"
#include "../Event/CEventCamera.hpp"
#include "../Event/Action.hpp"
#include "../Graffiti/GraffitiTagEdit.hpp"
#include "../Stage/CSysTagManager.hpp"
#include "../Files/SaveData.hpp"

enum { GANGS = 3 };
extern "C" int  HostInStory(void);              // host/start.cpp
extern "C" int  HostNetGraffitiId(void);        // host/online.cpp, as the rest
extern "C" int  HostNetGang(void);
extern "C" int  HostNetReputation(int index);
extern "C" int  HostNetCash(void);
extern "C" int  HostNetOwnsCharacter(int character);
extern "C" int  HostNetOwnsTag(int tag);
extern "C" int  HostNetCharacterPrice(int character);
extern "C" int  HostNetCharacterGang(int character);
extern "C" int  HostNetTagPrice(int tag);
extern "C" void HostNetBuy(int kind, int which);   // 0 a character, 1 a graffiti
extern "C" int  HostNetState(void);
extern "C" int  HostNetGangShare(int stage, float share[4]);
extern "C" int  HostGangOfTag(int tag);
extern "C" const char * HostGangName(int gang, int sentence);
extern "C" unsigned HostGangColour(int gang);
float HudWindowDx(int side);   // Hud/HudEdge.hpp: how far out the window's edge on that side is from the 4:3 picture's
float TextStringWidth(float scaleFactor, char * text);
int NetGraffitiKey(UINT stageID, UINT tagIndex);
BOOL NetGraffitiLocked(int tag);
BOOL NetDoorsOnTrack();   // Mission/NetDoors.cpp
double HostGameSeconds();   // host/device.cpp

// Under the health gauge and the cans, which have the corner itself (the gauge's foot is at 60, the cans' at 106)
static const float HUD_SCALE = 0.45f, HUD_TOP = 114.0f, HUD_ROW = 15.0f;
static const float HUD_STAGE = 630.0f, HUD_WORLD = 588.0f, HUD_NAME = 552.0f;   // the columns' right edges

// A text that ends at x, measured from the window's right edge as from the 4:3 picture's, with its shadow: the sky and
// the walls behind it are of any colour
static void TextEndingAt(float x, float y, DWORD colour, char * text) {
	x += HudWindowDx(1) - TextStringWidth(HUD_SCALE, text);
	drawText(x + 1.0f, y + 1.0f, 1.1f, 0xC0000000, HUD_SCALE, HUD_SCALE, text);
	drawText(x, y, 1.1f, colour, HUD_SCALE, HUD_SCALE, text);
}

extern "C" int HostNetInEvent(void);   // host/online.cpp

void NetGangHud() {
	if (HostNetGraffitiId() == 0 || !HostInStory()) return;
	if (g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN) == NULL) return;   // a player in play
	if (g_lpActMan->GetAction((eACTID)0x1167) != NULL) return;               // the pause screen
	if (HostNetInEvent()) return;                                            // an event has its own to show
	// the reputation and the cash: one line in the very corner, over the health gauge (whose top is at 40)
	char line[64];
	int reputation = HostNetReputation(-1), cash = HostNetCash();
	if (reputation >= 0 && cash >= 0) {
		sprintf(line, "Reputation: %d   $$%d", reputation, cash);
		TextEndingAt(HUD_STAGE, 22.0f, 0xFFFFFFFF, line);
	}
	if (NetDoorsOnTrack()) return;                                           // a race has its own to show
	// the stage is the one its tags are of; a stage with none (the Garage) has nothing to hold
	int stage = -1;
	for (CSysTagManagerChild * tag = g_lpTagManager.getTagList(); tag != NULL && stage < 0; tag = tag->next) {
		int key = tag->excludeFromTagProgress ? -1 : NetGraffitiKey(tag->stageID, tag->tagIndex);
		if (key >= 0) stage = key / 80;
	}
	float world[4], here[4];
	char text[64];
	HostNetGangShare(-1, world);
	BOOL held = stage >= 0 && HostNetGangShare(stage, here);
	int mine = HostNetGang();
	float top = HUD_TOP;
	TextEndingAt(HUD_WORLD, top, 0xFFFFFFFF, "WORLD");
	TextEndingAt(HUD_STAGE, top, 0xFFFFFFFF, "STAGE");
	for (int gang = 1; gang <= GANGS; gang++) {
		float y = top + HUD_ROW * gang;
		DWORD colour = (gang == mine || mine == 0 ? 0xFF000000 : 0xB0000000) | HostGangColour(gang);
		if (gang == mine) TextEndingAt(HUD_NAME, y, colour, ">");   // (no names: the colours say whose)
		sprintf(text, "%.1f%%", world[gang] * 100.0f);
		TextEndingAt(HUD_WORLD, y, colour, text);
		if (held) sprintf(text, "%.1f%%", here[gang] * 100.0f);
		else strcpy(text, "-");
		TextEndingAt(HUD_STAGE, y, colour, text);
	}
}

// The board of a size's 28 graffiti (DrawCellDigits' page): the first cell's corner, its size and the cells' distance, on
// the 640 by 480 picture
static const float CELL_X = 435.0f, CELL_Y = 355.0f, CELL_SIZE = 19.0f, CELL_STEP = 23.0f;

// board: the menu is at the board, or past it with a graffiti of it chosen
void NetGangMenu(CGraffitiMenu * menu, BOOL board) {
	if (HostNetGraffitiId() == 0 || menu->tagType < 0 || menu->tagType >= 5) return;
	char text[64];
	int mine = HostNetGang();
	(void)mine;
	if (!board) return;
	for (int stage = 0; stage < 2; stage++) {
		if (g_texIndexPerStage[stage] != -1) {
			g_texIndexPerStage[stage] = -1;
			g_pMGameGLInterface->setTextureByIndex(stage, -1);
		}
	}
	g_quadBatch->SetScale(1.51f, 0);
	for (int cell = 0; cell < 28; cell++) {
		int tag = menu->tagType * 28 + cell;
		if (!NetGraffitiLocked(tag)) continue;
		float x = CELL_X + CELL_STEP * (cell % 7), y = CELL_Y + CELL_STEP * (cell / 7);
		DWORD colour = 0xD0101010;
		ScreenVertex box[2] = { { x, y, colour, 0.0f, 0.0f, 0.0f }, { x + CELL_SIZE, y + CELL_SIZE, colour, 0.0f, 1.0f, 1.0f } };
		g_quadBatch->DrawQuad(box, 1);
	}
	g_quadBatch->SetScale(5.0f, 0);
	int under = (menu->tagType * 4 + menu->row) * 7 + menu->column, cash = HostNetCash();
	if (menu->row < 0 || menu->row > 3 || menu->column < 0 || menu->column > 6) return;
	if (!NetGraffitiLocked(under)) return;   // (theirs: nothing to say)
	if (cash >= HostNetTagPrice(under)) sprintf(text, "$$%d: confirm to buy   (you have $$%d)", HostNetTagPrice(under), cash);
	else sprintf(text, "$$%d   (you have $$%d)", HostNetTagPrice(under), cash);
	drawTextEx(48.0f, 400.0f, 1.0f, NetGraffitiLocked(under) ? 0xFFFFE040 : 0xFFFFFFFF, 0.7f, 0.7f, text);
}

// The confirm button on a graffiti of the board that is not this player's (CGraffitiEditor): bought, if they can pay.
// The server takes the cash and says so; the cell is theirs to pick once it has.
// A bar of the HUD, so much of it full: a Tagger's Tag's (Mission/NetRace.cpp), what a back has left
void NetHudBar(float x, float y, float width, float height, float part, DWORD colour) {
	for (int stage = 0; stage < 2; stage++) {
		if (g_texIndexPerStage[stage] != -1) {
			g_texIndexPerStage[stage] = -1;
			g_pMGameGLInterface->setTextureByIndex(stage, -1);
		}
	}
	part = part < 0.0f ? 0.0f : part > 1.0f ? 1.0f : part;
	g_quadBatch->SetScale(1.51f, 0);
	ScreenVertex back[2] = { { x - 1.0f, y - 1.0f, 0xC0000000, 0.0f, 0.0f, 0.0f }, { x + width + 1.0f, y + height + 1.0f, 0xC0000000, 0.0f, 1.0f, 1.0f } };
	g_quadBatch->DrawQuad(back, 1);
	if (part > 0.0f) {
		ScreenVertex bar[2] = { { x, y, colour, 0.0f, 0.0f, 0.0f }, { x + width * part, y + height, colour, 0.0f, 1.0f, 1.0f } };
		g_quadBatch->DrawQuad(bar, 1);
	}
	g_quadBatch->SetScale(5.0f, 0);
}

void NetGraffitiBuy(int tag) {
	if (HostNetGraffitiId() == 0 || HostNetOwnsTag(tag) || HostNetCash() < HostNetTagPrice(tag)) return;
	static double asked;   // (once for a press: the answer takes a moment)
	if (HostGameSeconds() - asked < 1.0) return;
	asked = HostGameSeconds();
	HostNetBuy(1, tag);
}

// The character select online (CCharacterSelectOverlay): every character is shown, and one that is not this player's is
// bought by the confirm button, if they can pay, and taken by the next press. FALSE: not theirs to take yet.
BOOL NetCharacterTake(int character) {
	if (HostNetState() != 3 || HostNetOwnsCharacter(character)) return TRUE;
	static double asked;
	if (HostNetCharacterGang(character) != 0) return FALSE;   // (another gang's own: not sold)
	if (HostNetCash() >= HostNetCharacterPrice(character) && HostGameSeconds() - asked >= 1.0) {
		asked = HostGameSeconds();
		HostNetBuy(0, character);
	}
	return FALSE;
}

// The character the select begins on online, when the one it would begin on is not this player's: their gang's own.
// -1: not online
extern "C" int HostNetGangCharacter(void);
int NetCharacterStart(void) { return HostNetState() == 3 ? HostNetGangCharacter() : -1; }

BOOL NetCharacterMine(int character) { return HostNetState() != 3 || HostNetOwnsCharacter(character); }

// Under the name of the character in the middle: what they cost
void NetCharacterPrice(int character) {
	if (HostNetState() != 3 || HostNetCash() < 0) return;
	char text[96];
	int cash = HostNetCash(), price = HostNetCharacterPrice(character);
	if (HostNetOwnsCharacter(character)) sprintf(text, "You have $$%d", cash);
	else if (HostNetCharacterGang(character) != 0) sprintf(text, "Only for %s", HostGangName(HostNetCharacterGang(character), 1));
	else if (cash >= price) sprintf(text, "$$%d: confirm to buy   (you have $$%d)", price, cash);
	else sprintf(text, "Locked: $$%d   (you have $$%d)", price, cash);
	drawText(320.0f - TextStringWidth(0.6f, text) * 0.5f, 444.0f, 1.1f, HostNetOwnsCharacter(character) ? 0xFFFFFFFF : 0xFFFFE040, 0.6f, 0.6f, text);
}
