/* Port: the mission file mssnCCMM.bin as it is on the disc, and the loader that builds the game's own structures from it
(see WideFiles.hpp for the idea).

The file is a MissionBin header of 0x220 bytes (lists of an offset and a count) and a body of lists of records. Every
offset is from the start of the file. The old loader (resolveMissionBinPtrs) added the file's address to each slot in
place; here the records that have a slot are built with real pointers (the MissionBin, the commands, the tag, enemy,
path, challenge, death warp, talk character and effect records, ...), and the arrays of plain numbers, strings and the
records without a slot stay in the file's block and are pointed into. The file is not changed.

What WideLoadMission returns is a MissionBin; what was built for it is freed when the file's block is (WideOwn). */
#ifndef WIDEMISSION_HPP
#define WIDEMISSION_HPP

#include <stddef.h>
#include <xtl.h>

struct MissionBin;

// An offset and a count: the header of every list
struct MissionListDisc {
	UINT offset;   // 0x00, from the start of the file, 0: none
	UINT count;    // 0x04
};
static_assert(sizeof(MissionListDisc) == 8, "MissionListDisc");

// The file's header: the first words, then the lists (offsets of their records, the counts) in this order
struct MissionBinDisc {
	UINT            stageId;                // 0x00
	UINT            missionFlags[5];        // 0x04
	UINT            global19FValue;         // 0x18
	UINT            multipleControllers;    // 0x1C
	UINT            professorKMode;         // 0x20
	BYTE            pad_0x24[0x34 - 0x24];
	MissionListDisc resources;              // 0x34, ResourceDisc
	MissionListDisc coordinates;            // 0x3C, plain Coordinates (0x2C bytes)
	MissionListDisc tagLists;               // 0x44, TagListDisc
	MissionListDisc enemies;                // 0x4C, EnemyDisc
	MissionListDisc enemyPaths;             // 0x54, EnemyPathDisc
	MissionListDisc enemyGroupLists;        // 0x5C, ListDisc of UINT (indices of enemies)
	MissionListDisc planeRegions;           // 0x64, plain
	MissionListDisc portals;                // 0x6C, plain
	MissionListDisc teleporters;            // 0x74, plain
	MissionListDisc boxRegionLists;         // 0x7C, ListDisc of plain volumes
	MissionListDisc pickupLists;            // 0x84, ListDisc of plain pickups
	MissionListDisc objectLists;            // 0x8C, ListDisc of plain stage object spawns
	MissionListDisc stationaryCarsLists;    // 0x94, ListDisc of plain stage object spawns
	MissionListDisc pedestrianLists;        // 0x9C, ListDisc of EffectDisc
	MissionListDisc talkCharacters;         // 0xA4, TalkDisc
	MissionListDisc graffitiSouls;          // 0xAC, plain
	MissionListDisc challengeRegionLists;   // 0xB4, ListDisc of ChallengeDisc
	MissionListDisc unused2;                // 0xBC, plain
	MissionListDisc exitNameRegions;        // 0xC4, plain
	MissionListDisc racePathLists;          // 0xCC, ListDisc of plain sections
	MissionListDisc cameraRegions;          // 0xD4, plain
	MissionListDisc playerPaths;            // 0xDC, PlayerPathDisc
	MissionListDisc recordings;             // 0xE4, UINT offsets of MissionPlayerRecordDisc
	MissionListDisc mapObjects;             // 0xEC, plain
	MissionListDisc deathWarps;             // 0xF4, DeathWarpDisc
	MissionListDisc copSpawnCameras;        // 0xFC, plain
	MissionListDisc flagLists;              // 0x104, ListDisc of plain flags
	MissionListDisc mysteryTapes;           // 0x10C, plain
	MissionListDisc deathBalls;             // 0x114, plain
	MissionListDisc characterPreviewLists;  // 0x11C, ListDisc of plain previews
	BYTE            pad_0x124[0x174 - 0x124];
	MissionListDisc immediateCmds;          // 0x174, CmdDisc
	MissionListDisc listenerCmds;           // 0x17C, CmdDisc
	MissionListDisc nonblockingCmds;        // 0x184, CmdDisc
	MissionListDisc blockingCmds;           // 0x18C, CmdDisc
	MissionListDisc missionExits;           // 0x194, ExitDisc
	BYTE            playerItemWeights[0x21C - 0x19C];
	UINT            totalTags;              // 0x21C
};
static_assert(sizeof(MissionBinDisc) == 0x220, "MissionBinDisc");
static_assert(offsetof(MissionBinDisc, resources) == 0x34, "MissionBinDisc::resources");
static_assert(offsetof(MissionBinDisc, tagLists) == 0x44, "MissionBinDisc::tagLists");
static_assert(offsetof(MissionBinDisc, enemies) == 0x4C, "MissionBinDisc::enemies");
static_assert(offsetof(MissionBinDisc, pedestrianLists) == 0x9C, "MissionBinDisc::pedestrianLists");
static_assert(offsetof(MissionBinDisc, challengeRegionLists) == 0xB4, "MissionBinDisc::challengeRegionLists");
static_assert(offsetof(MissionBinDisc, playerPaths) == 0xDC, "MissionBinDisc::playerPaths");
static_assert(offsetof(MissionBinDisc, recordings) == 0xE4, "MissionBinDisc::recordings");
static_assert(offsetof(MissionBinDisc, deathWarps) == 0xF4, "MissionBinDisc::deathWarps");
static_assert(offsetof(MissionBinDisc, characterPreviewLists) == 0x11C, "MissionBinDisc::characterPreviewLists");
static_assert(offsetof(MissionBinDisc, immediateCmds) == 0x174, "MissionBinDisc::immediateCmds");
static_assert(offsetof(MissionBinDisc, missionExits) == 0x194, "MissionBinDisc::missionExits");
static_assert(offsetof(MissionBinDisc, totalTags) == 0x21C, "MissionBinDisc::totalTags");

// A list of lists: the offset of the items, their count (the items are plain, except where the list says)
struct ListDisc {
	UINT items;    // 0x00, offset, 0: none
	UINT count;    // 0x04
};
static_assert(sizeof(ListDisc) == 8, "ListDisc");

// A resource the mission loads (0x20 bytes); the conditions and the flags to write are arrays of flag words
struct ResourceDisc {
	UINT            resType;     // 0x00
	UINT            resId;       // 0x04
	MissionListDisc conditions;  // 0x08, offset 0: none
	MissionListDisc writes;      // 0x10, offset 0: none
	UINT            unknown[2];  // 0x18
};
static_assert(sizeof(ResourceDisc) == 0x20, "ResourceDisc");
static_assert(offsetof(ResourceDisc, writes) == 0x10, "ResourceDisc::writes");

// The tags: a list holds entries (0xC bytes); the data of an entry of kind 0 is a TagDisc (0xB8 bytes) whose offsets are
// from the start of the file; for the other kinds (1 and 2, the game reads them as the first word of a stage object
// spawn) the word is kept as the pointer the old loader made of it
struct TagEntryDisc {
	int  kind;       // 0x00
	UINT tagId;      // 0x04
	UINT data;       // 0x08, offset, 0: none
};
static_assert(sizeof(TagEntryDisc) == 0xC, "TagEntryDisc");
struct TagDisc {
	float volume[36];   // 0x00, six points and six normals
	float position[3];  // 0x90
	UINT  marks;        // 0x9C, offset of markCount TagMarkSources (0xA8 bytes each), 0: none
	UINT  markCount;    // 0xA0
	UINT  type;         // 0xA4
	UINT  idInMssnDat;  // 0xA8
	UINT  points;       // 0xAC, offset of 0x50 bytes (five vertices and a normal), 0: none
	UINT  volume2;      // 0xB0, offset of 0x90 bytes (a volume), 0: none
	UINT  matrix;       // 0xB4, offset of 0x40 bytes (a matrix), 0: none
};
static_assert(sizeof(TagDisc) == 0xB8, "TagDisc");
static_assert(offsetof(TagDisc, marks) == 0x9C, "TagDisc::marks");
static_assert(offsetof(TagDisc, points) == 0xAC, "TagDisc::points");
static_assert(offsetof(TagDisc, matrix) == 0xB4, "TagDisc::matrix");

// The enemies (mission objects): the kind, a record the game reads as a region (offset, unknown size), the count and the
// offset of the data, an array of count records whose size depends on the kind. Kinds 10 and 0x10 have records with an
// offset (to places of a route, to points of a path); the data of the other kinds is plain.
struct EnemyDisc {
	int  kind;          // 0x00
	int  testIndex;     // 0x04
	UINT region;        // 0x08, offset, 0: none
	UINT count;         // 0x0C
	UINT data;          // 0x10, offset, 0: none
};
static_assert(sizeof(EnemyDisc) == 0x14, "EnemyDisc");
struct EnemyData10Disc {    // kind 10: a stop of a route
	float position[3];  // 0x00
	float length;       // 0x0C
	UINT  frames;       // 0x10
	UINT  places;       // 0x14, offset of the places of the stop (D3DVECTORs, unknown count), 0: none
};
static_assert(sizeof(EnemyData10Disc) == 0x18, "EnemyData10Disc");
struct EnemyData16Disc {    // kind 0x10: a member of a group walking a path
	float position[3];  // 0x00
	int   angles[3];    // 0x0C
	UINT  count;        // 0x18
	UINT  points;       // 0x1C, offset of count D3DVECTORs, 0: none
};
static_assert(sizeof(EnemyData16Disc) == 0x20, "EnemyData16Disc");

// The graphs of the enemy paths: a graph is the count of its nodes, the offset of the nodes and the offset of a matrix
struct EnemyPathDisc {
	UINT count;         // 0x00
	UINT nodes;         // 0x04, offset, 0: none
	UINT matrix;        // 0x08, offset of 16 floats, 0: none
};
static_assert(sizeof(EnemyPathDisc) == 0xC, "EnemyPathDisc");
struct GraphNodeDisc {      // 0x2C bytes
	float min[3];       // 0x00
	float max[3];       // 0x0C
	float center[3];    // 0x18
	UINT  linkCount;    // 0x24
	UINT  links;        // 0x28, offset of linkCount GraphLinks (16 bytes each), 0: none
};
static_assert(sizeof(GraphNodeDisc) == 0x2C, "GraphNodeDisc");
static_assert(offsetof(GraphNodeDisc, links) == 0x28, "GraphNodeDisc::links");

// A pedestrian list is a table of effect records of 0x14 bytes that ends at a record of kind 0xFF; count says how many
// there are. The record has the offset of its path (points, count in the record's byte 3)
struct EffectDisc {
	BYTE kind;          // 0x00, 0xFF ends the table
	BYTE variant;       // 0x01
	BYTE reserved;      // 0x02
	BYTE pointCount;    // 0x03
	UINT path;          // 0x04, offset of pointCount D3DVECTORs, 0: none (read only when kind is not 0xFF)
	BYTE rest[0x0C];    // 0x08
};
static_assert(sizeof(EffectDisc) == 0x14, "EffectDisc");
static_assert(offsetof(EffectDisc, path) == 4, "EffectDisc::path");

// A talk character (0x170 bytes): the placement and the bounds are plain, then the offset of its entries
struct TalkDisc {
	BYTE pad_0x00[0x168];
	UINT entries;       // 0x168, offset of entryCount TalkEntries (0x48 bytes each), 0: none
	UINT entryCount;    // 0x16C
};
static_assert(sizeof(TalkDisc) == 0x170, "TalkDisc");

// A challenge region is a list of steps (ChallengeDisc, 0x20 bytes): volumes to be in and volumes that fail it
struct ChallengeDisc {
	BYTE            pad_0x00[0x10];
	MissionListDisc volumes;       // 0x10, count of 0x90-byte volumes; offset 0 when the count is 0
	MissionListDisc failVolumes;   // 0x18
};
static_assert(sizeof(ChallengeDisc) == 0x20, "ChallengeDisc");

// A path a computer player follows (0x10 bytes): the parts and a list of sections it blocks
struct PlayerPathDisc {
	MissionListDisc parts;      // 0x00, PathPartDisc
	MissionListDisc sections;   // 0x08, PathSectionDisc
};
static_assert(sizeof(PlayerPathDisc) == 0x10, "PlayerPathDisc");
struct PathPartDisc {       // 8 bytes: kind 0 a graph (PathGraphDisc), kind 1 a target (PathTargetDisc)
	int  kind;          // 0x00
	UINT data;          // 0x04, offset
};
static_assert(sizeof(PathPartDisc) == 8, "PathPartDisc");
struct PathTargetDisc {     // 0x0C bytes
	UINT            goalKind;   // 0x00
	MissionListDisc graphs;     // 0x04, PathGraphDisc; offset 0 when the count is 0
};
static_assert(sizeof(PathTargetDisc) == 0xC, "PathTargetDisc");
struct PathGraphDisc {      // 0x20 bytes
	UINT            condition;       // 0x00
	int             conditionValue;  // 0x04
	BYTE            pad_0x08[8];
	MissionListDisc nodes;           // 0x10, PathNodeDisc; offset 0 when the count is 0
	MissionListDisc sections;        // 0x18, int[]; offset 0 when the count is 0
};
static_assert(sizeof(PathGraphDisc) == 0x20, "PathGraphDisc");
struct PathNodeDisc {       // 0xD0 bytes
	BYTE            volume[0x90];    // 0x00
	float           position[3];     // 0x90
	UINT            kind;            // 0x9C
	BYTE            pad_0xA0[0x0C];  // 0xA0
	float           stickMagnitude;  // 0xAC
	UINT            flags;           // 0xB0
	MissionListDisc sectionIndices;  // 0xB4, int[]; offset 0 when the count is 0
	MissionListDisc neighbours;      // 0xBC, UINT[]; offset 0 when the count is 0
	BYTE            pad_0xC4[0x0C];  // 0xC4
};
static_assert(sizeof(PathNodeDisc) == 0xD0, "PathNodeDisc");
static_assert(offsetof(PathNodeDisc, sectionIndices) == 0xB4, "PathNodeDisc::sectionIndices");
struct PathSectionDisc {    // 8 bytes
	int  kind;          // 0x00
	UINT data;          // 0x04, offset (eight vectors, or a volume)
};
static_assert(sizeof(PathSectionDisc) == 8, "PathSectionDisc");

// A recording of a player's input (the offsets of the recordings are in the list): a player's state block of 0x34
// bytes, whose input pointer is the data that follows it
struct MissionPlayerRecordDisc {
	UINT  state;            // 0x00
	UINT  startFlags;       // 0x04
	float startSpeed;       // 0x08
	float startPos[3];      // 0x0C
	UINT  startAngles[3];   // 0x18
	UINT  movementState;    // 0x24
	UINT  recordOffset;     // 0x28
	UINT  input;            // 0x2C, an offset in the file of the old loader: it made it the address of the data at 0x34
	UINT  path;             // 0x30
};
static_assert(sizeof(MissionPlayerRecordDisc) == 0x34, "MissionPlayerRecordDisc");

// A death warp (0x30 bytes): the offset of its sections (count of 0x30-byte sections)
struct DeathWarpDisc {
	UINT  id;           // 0x00
	UINT  sections;     // 0x04, offset, always relocated
	UINT  count;        // 0x08
	UINT  unused_0x0C;
	float position[3];  // 0x10
	UINT  section;      // 0x1C
	UINT  angles[3];    // 0x20
	UINT  unused_0x2C;
};
static_assert(sizeof(DeathWarpDisc) == 0x30, "DeathWarpDisc");

// A command (0x54 bytes): the flags that must hold, the flags to write, the opcode and sixteen arguments. For the opcodes
// 0xBE-0xC0, 0xE8-0xEA and 0xEF the first seven arguments are offsets of strings (0: none).
struct CmdDisc {
	MissionListDisc conditions;  // 0x00, offset of flag words, 0: none
	MissionListDisc writes;      // 0x08
	int             opcode;      // 0x10
	UINT            args[16];    // 0x14
};
static_assert(sizeof(CmdDisc) == 0x54, "CmdDisc");
static_assert(offsetof(CmdDisc, opcode) == 0x10, "CmdDisc::opcode");
struct ExitDisc {           // 0x44 bytes
	int  opcode;        // 0x00
	UINT args[16];      // 0x04
};
static_assert(sizeof(ExitDisc) == 0x44, "ExitDisc");

// The mission bin the file's bytes make: every list of it points at records built here or into the file. The file's
// block must stay loaded for as long as the result is used; what was built is freed with it.
MissionBin * WideLoadMission(void * block);

#endif
