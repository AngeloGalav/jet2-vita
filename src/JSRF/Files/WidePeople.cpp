/* Port: the parameter blocks of a player's .bin built as the game's records (see WidePeople.hpp). */
#include <string.h>
#include "WidePeople.hpp"
#include "WideFiles.hpp"
#include "../Stage/CSysColiManager.hpp"
#include "../Player/CPlayer.hpp"

ColliderSphere * WideBuildPlayerSphere(const void * block) {
	if (block == NULL) {
		return NULL;
	}
	const BYTE * base = (const BYTE *)block;
	PlayerSphereDisc d;
	memcpy(&d, base + PLAYER_SPHERE_AT, sizeof(d));
	ColliderSphere * out = (ColliderSphere *)operator new(sizeof(ColliderSphere));
	memset(out, 0, sizeof(ColliderSphere));
	out->parts = d.parts != 0 ? (ColliderSpherePart *)(base + d.parts) : NULL;
	out->partCnt = d.partCnt;
	out->bounds.x = d.bounds[0];
	out->bounds.y = d.bounds[1];
	out->bounds.z = d.bounds[2];
	out->bounds.w = d.bounds[3];
	WideOwn(base + PLAYER_SPHERE_AT, out);
	return out;
}

FrameFlagLists * WideBuildFrameFlags(const void * table) {
	if (table == NULL) {
		return NULL;
	}
	const BYTE * base = (const BYTE *)table;
	PlayerFlagListsDisc d;
	memcpy(&d, base + PLAYER_FLAGS_AT, sizeof(d));
	FrameFlagLists * out = (FrameFlagLists *)operator new(sizeof(FrameFlagLists));
	memset(out, 0, sizeof(FrameFlagLists));
	out->count = d.count;
	for (UINT i = 0; i < 31; i++) {
		out->lists[i].animation = d.lists[i].animation;
		out->lists[i].count = d.lists[i].count;
		out->lists[i].unused_0x0C = d.lists[i].unused0C;
		// the file's offsets are those of the lists in use; the others are never read
		out->lists[i].flags = (i < d.count && d.lists[i].flags != 0) ? (BYTE *)(base + d.lists[i].flags) : NULL;
	}
	WideOwn(base + PLAYER_FLAGS_AT, out);
	return out;
}
