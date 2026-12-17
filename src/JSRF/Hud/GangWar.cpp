/* JSRF PC port: what the online game shows of the gangs' war over the world (host/netwire.h has the gangs, whose
graffiti is whose and how many marks there are; Graffiti/NetGraffiti.cpp is the war itself).

NetGangHud, in play: at the right, under the health gauge and the cans, this player's reputation (netwire.h) and under it each gang by its colour, how much of the world it holds and how much of the stage this
player is in, this player's own gang lit. NetGangMenu, in the Garage's graffiti menu: on the board's 28 cells their
gang's are in its colour and the other gangs' dark, which are not theirs to pick, and whose the one under the cursor is. */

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
extern "C" int  HostNetGangShare(int stage, float share[4]);
extern "C" int  HostGangOfTag(int tag);
extern "C" const char * HostGangName(int gang, int sentence);
extern "C" unsigned HostGangColour(int gang);
extern "C" void HostForceHudSide(int side);     // host/device.cpp
float TextStringWidth(float scaleFactor, char * text);
int NetGraffitiKey(UINT stageID, UINT tagIndex);
BOOL NetGraffitiLocked(int tag);
BOOL NetDoorsOnTrack();   // Mission/NetDoors.cpp

// Under the health gauge and the cans, which have the corner itself (the gauge's foot is at 60, the cans' at 106)
static const float HUD_SCALE = 0.45f, HUD_TOP = 114.0f, HUD_ROW = 15.0f;
static const float HUD_STAGE = 630.0f, HUD_WORLD = 588.0f, HUD_NAME = 552.0f;   // the columns' right edges

// A text that ends at x, with its shadow: the sky and the walls behind it are of any colour
static void TextEndingAt(float x, float y, DWORD colour, char * text) {
	x -= TextStringWidth(HUD_SCALE, text);
	drawText(x + 1.0f, y + 1.0f, 1.1f, 0xC0000000, HUD_SCALE, HUD_SCALE, text);
	drawText(x, y, 1.1f, colour, HUD_SCALE, HUD_SCALE, text);
}

void NetGangHud() {
	if (HostNetGraffitiId() == 0 || !HostInStory()) return;
	if (g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN) == NULL) return;   // a player in play
	if (g_lpActMan->GetAction((eACTID)0x1167) != NULL) return;               // the pause screen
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
	HostForceHudSide(1);
	float top = HUD_TOP;
	int reputation = HostNetReputation(-1);
	if (reputation >= 0) {   // over the gangs' rows
		sprintf(text, "Reputation: %d", reputation);
		TextEndingAt(HUD_STAGE, top, 0xFFFFFFFF, text);
		top += HUD_ROW;
	}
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
	HostForceHudSide(0);
}

// The board of a size's 28 graffiti (DrawCellDigits' page): the first cell's corner, its size and the cells' distance, on
// the 640 by 480 picture
static const float CELL_X = 435.0f, CELL_Y = 355.0f, CELL_SIZE = 19.0f, CELL_STEP = 23.0f;

// board: the menu is at the board, or past it with a graffiti of it chosen
void NetGangMenu(CGraffitiMenu * menu, BOOL board) {
	if (HostNetGraffitiId() == 0 || menu->tagType < 0 || menu->tagType >= 5) return;
	char text[64];
	int mine = HostNetGang();
	if (!board) {
		if (mine == 0) return;
		sprintf(text, "You are with %s.", HostGangName(mine, TRUE));
		drawTextEx(48.0f, 352.0f, 1.0f, 0xFF000000 | HostGangColour(mine), 0.8f, 0.8f, text);
		return;
	}
	for (int stage = 0; stage < 2; stage++) {
		if (g_texIndexPerStage[stage] != -1) {
			g_texIndexPerStage[stage] = -1;
			g_pMGameGLInterface->setTextureByIndex(stage, -1);
		}
	}
	g_quadBatch->SetScale(1.51f, 0);
	for (int cell = 0; cell < 28; cell++) {
		int tag = menu->tagType * 28 + cell, gang = HostGangOfTag(tag);
		if (gang == 0) continue;
		float x = CELL_X + CELL_STEP * (cell % 7), y = CELL_Y + CELL_STEP * (cell / 7);
		DWORD colour = NetGraffitiLocked(tag) ? 0xD0101010 : 0xA0000000 | HostGangColour(gang);
		ScreenVertex box[2] = { { x, y, colour, 0.0f, 0.0f, 0.0f }, { x + CELL_SIZE, y + CELL_SIZE, colour, 0.0f, 1.0f, 1.0f } };
		g_quadBatch->DrawQuad(box, 1);
	}
	g_quadBatch->SetScale(5.0f, 0);
	int under = (menu->tagType * 4 + menu->row) * 7 + menu->column, gang = HostGangOfTag(under);
	if (gang == 0) strcpy(text, "Anyone's");
	else sprintf(text, NetGraffitiLocked(under) ? "Locked: %s" : "%s", HostGangName(gang, FALSE));
	drawTextEx(48.0f, 400.0f, 1.0f, 0xFF000000 | HostGangColour(gang), 0.7f, 0.7f, text);
}
