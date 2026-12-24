/* The port's own unit: what the host reads of the game's objects, with the offsets the compiler gives them (the
host does not see the game's headers, and on x64 their layout is not the Xbox's: a vtable pointer is eight bytes). */
#include "ActSequence.hpp"
#include "../Files/SaveData.hpp"
#include "../Mission/CProgress.hpp"

// Whether the loading screen is up (host/device.cpp HostSkipDraw)
extern "C" int HostLoadingShown(void) { return g_lpProgress != 0 && g_lpProgress->active != 0; }

// The m_NextMethod of the sequence action (host/start.cpp)
extern "C" int * HostSequenceMethod(CActBase * sequence) {
	return (int *)&((CActSequence *)sequence)->m_NextMethod;
}

extern CActBase * g_hostDrawAction;   // Action.cpp

// The action whose draw list is being drawn (the innermost), for widescreen's HUD (host/device.cpp): its id and its vtable, or 0
extern "C" int HostCurrentDrawAction(void ** vtable) {
	CActBase * draw = g_hostDrawAction;
	*vtable = draw ? *(void **)draw : 0;
	return draw ? (int)draw->m_ActID : -1;
}

// Widescreen's HUD (Hud/HudEdge.hpp): how far a part of the HUD of play is drawn from where the disc has it, to its
// side of the window (-1 left, 1 right). The host says how much wider than the 4:3 picture the window is on each
// side, on the 640x480 picture, and nothing in a menu or on a target that is not the window's.
#include "../Hud/HudEdge.hpp"
extern "C" float HostHudBar(void);   // host/device.cpp
extern "C" float HostWindowBar(void);
extern "C" float HostHudAway(void);   // host/device.cpp: the HUD hidden
float HudWindowDx(int side) { return (float)side * (HostHudAway() > 0.0f ? HostHudAway() : HostWindowBar()); }
float HudDx(int side) {
	if (HostHudAway() > 0.0f) return (float)side * HostHudAway();
	float bar = HostHudBar();
	if (bar <= 0.0f || !g_lpActMan) return 0.0f;
	int cameras = 0;
	for (int id = 0x4C; id <= 0x4F; id++)   // eACTID_PLAYERCAMERA_MIN to _MAX
		if (g_lpActMan->GetAction((eACTID)id)) cameras++;
	if (cameras > 1) return 0.0f;
	return (float)side * (bar + (bar < HUD_NEARER ? bar : HUD_NEARER));
}

// The action whose draw list is being drawn, or 0: what tells the game's own draws from an action's (host/device.cpp)
extern "C" void * HostDrawActionObject(void) { return g_hostDrawAction; }

// The save data as the title leaves it (CActSequence::PrepareTitle: CSaveData::Reset, and the default graffiti chosen
// by ResetSelectedTags), for a test that starts in a step of the main sequence the title would have led to
// (host/start.cpp's step:N). Without it every graffiti chosen was 0, the small grf_0_01, and the graffiti menu copied
// that one into the places of the large ones, reading past its end.
extern "C" void HostNewGameSave(void) {
	g_SaveData.Reset();
	g_SaveData.ResetSelectedTags();
}

// The flight recorder (host/log.cpp): the game's state for a crash's report and F12's, a line at a time: every global
// that is not zero and every action that has an id.
#include <stdio.h>
extern "C" void HostGameState(void (*put)(const char * line)) {
	if (!g_lpActMan) return;
	char line[160];
	int used = 0;
	put("the game's globals that are not zero (number=value, hex):");
	for (int g = 0; g < GLOBAL_CNT; g++) {
		DWORD value = g_lpActMan->GetGlobal((eGLOBAL)g);
		if (!value) continue;
		used += snprintf(line + used, sizeof line - used, " %x=%lx", g, (unsigned long)value);
		if (used > 120) put(line), used = 0;
	}
	if (used) put(line), used = 0;
	put("the actions with an id (hex):");
	for (int id = 0; id < eACTID_CNT; id++) {
		if (!g_lpActMan->GetAction((eACTID)id)) continue;
		used += snprintf(line + used, sizeof line - used, " %x", id);
		if (used > 120) put(line), used = 0;
	}
	if (used) put(line), used = 0;
	// An action's pointer that is none (the game's memory is all above 4 GB, and a block is on a multiple of 8): the
	// table was written over by something else. Its bytes around the first such say by what: sixty-four actions of
	// it, four a line, and the manager's own members in front of the table.
	int bad = 0, first = -1;
	for (int id = 0; id < eACTID_CNT; id++) {
		size_t p = (size_t)g_lpActMan->m_lpActTbl[id];
		if (p == 0 || (p >> 32 != 0 && p >> 47 == 0 && (p & 7) == 0)) continue;
		if (first < 0) first = id;
		bad++;
	}
	if (bad == 0) return;
	snprintf(line, sizeof line, "%d actions' pointers are none of the game's, the first action %x's: the table was written over", bad, first);
	put(line);
	auto bytes = [&](const char * what, const unsigned char * from, int count) {
		for (int at = 0; at < count; at += 32) {
			used = snprintf(line, sizeof line, " %s+%04x:", what, at);
			for (int b = at; b < at + 32 && b < count; b++)
				used += snprintf(line + used, sizeof line - used, b % 8 ? "%02x" : " %02x", from[b]);
			put(line);
		}
	};
	bytes("manager", (const unsigned char *)g_lpActMan, (int)((const unsigned char *)g_lpActMan->m_lpActTbl - (const unsigned char *)g_lpActMan));
	int from = first < 8 ? 0 : first - 8;
	if (from > eACTID_CNT - 64) from = eACTID_CNT - 64;
	snprintf(line, sizeof line, "the table from action %x:", from);
	put(line);
	bytes("table", (const unsigned char *)&g_lpActMan->m_lpActTbl[from], 64 * (int)sizeof g_lpActMan->m_lpActTbl[0]);
}

// The mission's talk characters, for a test's script (host/script.cpp, "where" and "near talk"): the n-th in the
// game's list, its number in the mission's file, its talk event (-1: none) and where its first entry stands; 0 past
// the last. A character is talked to by the right trigger inside its outer box, and by itself inside its inner one (CTalkRegistry).
#include "../Mission/RacePathManager.hpp"
static TalkCharacterNode * TalkNode(int n) {
	TalkCharacterNode * node = g_talkRegistry.characters;
	while (node && n-- > 0) node = node->next;
	return node;
}
extern "C" int HostTalkCharacter(int n, int * index, int * event, float * at) {
	TalkCharacterNode * node = TalkNode(n);
	if (!node) return 0;
	*index = node->index;
	*event = node->character.event;
	at[0] = at[1] = at[2] = 0.0f;
	if (node->entryCount && node->entries) {
		at[0] = node->entries[0].matrix[12];
		at[1] = node->entries[0].matrix[13];
		at[2] = node->entries[0].matrix[14];
	}
	return 1;
}
// Whether a point is in the n-th's boxes: 2 its inner one, 1 its outer, 0 neither
extern "C" int HostTalkInside(int n, const float * point) {
	TalkCharacterNode * node = TalkNode(n);
	if (!node) return 0;
	D3DVECTOR p = { point[0], point[1], point[2] };
	if (!node->character.boundsOnly_MAYBE && someVecsDirectionCheck(&p, node->character.bounds2)) return 2;
	return someVecsDirectionCheck(&p, node->character.bounds) ? 1 : 0;
}

// The talk character the first player can talk to now, by its number in the mission's file: they stand in its outer
// box, where the game shows the talk mark over it and the right trigger talks; -1 when there is none
#include "../Player/CPlayer.hpp"
extern "C" int HostTalkOffered(void) {
	CPlayer * p = g_lpActMan ? (CPlayer *)g_lpActMan->GetAction(eACTID_PLAYER_MIN) : NULL;
	if (!p || !p->talkTrigger.touched_MAYBE) return -1;
	// (the trigger does not keep whose box it touched: the one the player stands in)
	float at[3] = { p->position.x, p->position.y, p->position.z };
	int n = 0;
	for (TalkCharacterNode * node = g_talkRegistry.characters; node; node = node->next, n++)
		if (HostTalkInside(n, at) == 1) return node->index;
	return -1;
}

// The stage the mission is in, as the pause screen's map of the city has it (StageIndex: the story's stages 0 to 13
// in the game's order, the Garage 22), or -1 with no mission (host/discord.cpp)
#include "../Mission/CMission.hpp"
DWORD StageIndex(DWORD dwStageId);
extern "C" int HostStagePiece(void) {
	CMission * mission = g_lpActMan ? (CMission *)g_lpActMan->GetAction(eACTID_MISSION) : NULL;
	return mission ? (int)StageIndex(mission->stageId) : -1;
}
