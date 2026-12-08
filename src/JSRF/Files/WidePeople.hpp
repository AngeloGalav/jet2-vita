/* Port: the parameter blocks of a player's .bin as they are in the file, and the game's records built from them (see WideFiles.hpp).

A player's .bin (D:\Media\Player\<name>.bin) and the animations of its size class (<size>.bin) have four sections.
The first holds the player's parameters (PlayerStats, and after them at 0xB40 the collision sphere template), the
fourth a table (the lists of the frames' part flags at 0x900). Both have a few offsets in them, where the game's
structures (ColliderSphere, FrameFlagLists) have pointers; the loader used to write addresses over them.
Everything else in the two blocks is numbers and is read where it is.
*/

#ifndef WIDEPEOPLE_HPP
#define WIDEPEOPLE_HPP

#include <xtl.h>
#include <stddef.h>

// The collision sphere template of the player, at 0xB40 of the first section's block: the offset of partCnt parts
// (from the start of the block), their count and the bounding sphere. The parts are plain numbers.
struct PlayerSphereDisc {
	UINT   parts;       // 0x00, offset of partCnt ColliderSpherePart, 0: none
	UINT   partCnt;     // 0x04
	float  bounds[4];   // 0x08, x, y, z, radius
};
static_assert(sizeof(PlayerSphereDisc) == 0x18, "PlayerSphereDisc");
static_assert(offsetof(PlayerSphereDisc, partCnt) == 0x04, "PlayerSphereDisc::partCnt");
static_assert(offsetof(PlayerSphereDisc, bounds) == 0x08, "PlayerSphereDisc::bounds");
static const UINT PLAYER_SPHERE_AT = 0xB40;

// The lists of the frames' part flags, at 0x900 of the fourth section's block (the table): 31 lists and then the
// count of those in use. A list is an animation, the offset of count frames of four bytes each (from the start of
// the table; only those of the lists in use are offsets), their count and a word the game does not read.
struct PlayerFlagListDisc {
	int    animation;   // 0x00
	UINT   flags;       // 0x04, offset of count frames of 4 bytes
	UINT   count;       // 0x08
	int    unused0C;    // 0x0C
};
struct PlayerFlagListsDisc {
	PlayerFlagListDisc lists[31];   // 0x00
	UINT                count;      // 0x1F0
};
static_assert(sizeof(PlayerFlagListDisc) == 0x10, "PlayerFlagListDisc");
static_assert(offsetof(PlayerFlagListDisc, flags) == 0x04, "PlayerFlagListDisc::flags");
static_assert(offsetof(PlayerFlagListDisc, count) == 0x08, "PlayerFlagListDisc::count");
static_assert(sizeof(PlayerFlagListsDisc) == 0x1F4, "PlayerFlagListsDisc");
static_assert(offsetof(PlayerFlagListsDisc, count) == 0x1F0, "PlayerFlagListsDisc::count");
static const UINT PLAYER_FLAGS_AT = 0x900;

struct ColliderSphere;
struct FrameFlagLists;

// The sphere template of the first section's block (whose start is block) as the game's own record, its parts the
// file's. Freed when the block is.
ColliderSphere * WideBuildPlayerSphere(const void * block);
// The lists of the fourth section's block (whose start is table) as the game's own record, the frames of flags the
// file's. Freed when the block is.
FrameFlagLists * WideBuildFrameFlags(const void * table);

#endif
