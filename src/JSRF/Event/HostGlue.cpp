/* The port's own unit: what the host reads of the game's objects, with the offsets the compiler gives them (the
host does not see the game's headers, and on x64 their layout is not the Xbox's: a vtable pointer is eight bytes). */
#include "ActSequence.hpp"
#include "../Files/SaveData.hpp"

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

// Widescreen's HUD (host/device.cpp): the side of the window that what the action being drawn draws keeps to. Only
// the HUD of play moves: to the left edge the trick names, the count of tricks, the combo's multiplication and the
// score; to the right edge the health gauge, the cans with their boost mark, the counts under them and the speed gauge.
// -1 left, 1 right, 2 the side it is drawn on (the counter that the windows of both sides use), 0 everything else,
// which stays 4:3. Nothing moves with a second player's camera: each player's HUD is in their own part of the screen.
// Known by the class's name, once a vtable.
#include <typeinfo>
#include <string.h>
#include <unordered_map>
extern "C" int HostHudSide(void) {
	CActBase * draw = g_hostDrawAction;
	if (!draw || !g_lpActMan) return 0;
	int cameras = 0;
	for (int id = 0x4C; id <= 0x4F; id++)   // eACTID_PLAYERCAMERA_MIN to _MAX
		if (g_lpActMan->GetAction((eACTID)id)) cameras++;
	if (cameras > 1) return 0;
	// an effect model of the window's own (its parts 7 and 8, beside the cans) goes with the cans; one elsewhere stays
	if (!strcmp(typeid(*draw).name(), "struct CEffectModel"))
		return draw->m_lpParent && !strcmp(typeid(*draw->m_lpParent).name(), "struct CMissionWindow") ? 1 : 0;
	static std::unordered_map<void *, int> known;
	void * vtable = *(void **)draw;
	auto it = known.find(vtable);
	if (it != known.end()) return it->second;
	static const struct { const char * name; int side; } hud[] = {
		{ "struct CTrickName", -1 }, { "struct CNumberCounter", -1 }, { "struct CCounterWindow", -1 }, { "struct CScoreCounter", -1 },
		{ "struct CFillBar", 1 }, { "struct CTickGauge", 1 }, { "struct CCanCounter", 1 }, { "struct CEntryPictures", 1 },
		{ "struct CNumberPair", 1 }, { "struct CSlotGlyphs_MAYBE", 1 }, { "struct CSummaryGlyphs_MAYBE", 1 },
		{ "struct CDigitCounter", 2 },
	};
	const char * name = typeid(*draw).name();
	int side = 0;
	for (auto & h : hud) if (!strcmp(name, h.name)) side = h.side;
	known[vtable] = side;
	return side;
}

// The action whose draw list is being drawn, or 0: what tells one draw of a model from another's (host/device.cpp, DLAA)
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
