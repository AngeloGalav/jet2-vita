/* Port: the play demo files (A:\Media\Title\playdemoNN.dat, A:\Media\Ending\playdemo01.dat) and the per-player record, as they
are in the file (the ...Disc structures) and as the game uses them (DemoEntry, DemoCamEntry, SomePerPlayerObjMember).

The file: a header (count, the chapter and mission, four character ids), then count entries of 0x1C bytes from +0x18. An entry
holds the frames it plays, the offsets of four player records (0: none) and of an array of camera entries. A player record is
0x34 bytes, and the input stream the player replays follows it in the file. A camera entry is 0x30 bytes; its keys are the offset
of a camera motion (0: none).

WideLoadDemo builds the game's entries, player records and camera entries once, when the file is read, in one block that is
freed with the file (WideOwn). The input streams and the camera motions' arrays of keys stay in the file. The game writes into
the built player records while it plays (recordOffset, state, inputRecord), never into the file.

The player record is also the debug key file D:\KeyNN.dat (a record and its stream), and the mission file's recordings. The record
of the file is PlayerRecordDisc; the record in memory is the game's SomePerPlayerObjMember (Mission/CMission.hpp), which has real
pointers and a size of its own. What follows a record in the FILE is at sizeof(PlayerRecordDisc), never at the in-memory
record + 1; a block made in memory (the key editor's) has its stream after the in-memory record, PlayerRecordStream. */

#ifndef WIDEDEMO_HPP
#define WIDEDEMO_HPP

#include <xtl.h>
#include <stddef.h>

struct SomePerPlayerObjMember;
struct CameraAnim;

// ---- the file --------------------------------------------------------------------------------------------------------------

// A player record of the file (0x34 bytes). +0x2C is the offset of the input stream, 0x34 in every file (the old loader set it to
// the address of the stream whatever it held); +0x30 is 0 in every file and nothing reads it for a replay.
struct PlayerRecordDisc {
	UINT   state;             // 0x00, 1 replays the stream
	UINT   startFlags;        // 0x04
	float  startSpeed;        // 0x08
	float  startPos[3];       // 0x0C
	UINT   startAngleX;       // 0x18
	UINT   startAngleMaybe;   // 0x1C
	UINT   startAngleZ;       // 0x20
	UINT   movementState;     // 0x24
	UINT   recordOffset;      // 0x28
	UINT   inputRecord;       // 0x2C, an offset from the start of the record
	UINT   path;              // 0x30
};
static_assert(sizeof(PlayerRecordDisc) == 0x34, "PlayerRecordDisc");
static_assert(offsetof(PlayerRecordDisc, startPos) == 0x0C, "PlayerRecordDisc::startPos");
static_assert(offsetof(PlayerRecordDisc, recordOffset) == 0x28, "PlayerRecordDisc::recordOffset");
static_assert(offsetof(PlayerRecordDisc, inputRecord) == 0x2C, "PlayerRecordDisc::inputRecord");
static_assert(offsetof(PlayerRecordDisc, path) == 0x30, "PlayerRecordDisc::path");

// A camera entry of the file (0x30 bytes)
struct DemoCamDisc {
	UINT   frames;            // 0x00, frames to stay on this entry
	UINT   flags;             // 0x04
	UINT   mode;              // 0x08
	UINT   keys;              // 0x0C, offset from the start of the file of a camera motion, or 0
	float  eye[3];            // 0x10
	float  target[3];         // 0x1C
	UINT   projection;        // 0x28
	UINT   angle;             // 0x2C
};
static_assert(sizeof(DemoCamDisc) == 0x30, "DemoCamDisc");
static_assert(offsetof(DemoCamDisc, keys) == 0x0C, "DemoCamDisc::keys");
static_assert(offsetof(DemoCamDisc, eye) == 0x10, "DemoCamDisc::eye");
static_assert(offsetof(DemoCamDisc, target) == 0x1C, "DemoCamDisc::target");
static_assert(offsetof(DemoCamDisc, angle) == 0x2C, "DemoCamDisc::angle");

// An entry of the file (0x1C bytes); the offsets are from the start of the file
struct DemoEntryDisc {
	UINT   frames;            // 0x00, how long the entry plays
	UINT   players[4];        // 0x04, offsets of player records, 0 for none
	UINT   cameras;           // 0x14, offset of cameraCount DemoCamDisc, or 0
	UINT   cameraCount;       // 0x18
};
static_assert(sizeof(DemoEntryDisc) == 0x1C, "DemoEntryDisc");
static_assert(offsetof(DemoEntryDisc, players) == 0x04, "DemoEntryDisc::players");
static_assert(offsetof(DemoEntryDisc, cameras) == 0x14, "DemoEntryDisc::cameras");

// The start of the file
struct DemoFileDisc {
	UINT   count;             // 0x00
	UINT   chapterAndMission; // 0x04, mission digits 3-4 in the low byte, the chapter in the next
	int    charIds[4];        // 0x08, character id + 1 of players 1-4
	DemoEntryDisc entries[1]; // 0x18
};
static_assert(sizeof(DemoFileDisc) == 0x18 + 0x1C, "DemoFileDisc");
static_assert(offsetof(DemoFileDisc, entries) == 0x18, "DemoFileDisc::entries");

// ---- the game's ------------------------------------------------------------------------------------------------------------

// Animation of the camera of an entry (what SampleCameraAnim reads) is a CameraAnim.
// One entry of the camera path, see CDemoCamera::Exec0Default
struct DemoCamEntry {
	UINT             frames;   // frames to stay on this entry
	UINT             flags;
	UINT             mode;     // below 4: attached to that player
	CameraAnim *     keys;     // animation of the camera, or NULL
	D3DVECTOR        eye;
	D3DVECTOR        target;
	DWORD            projection_MAYBE;
	DWORD            angle_MAYBE;
};
// One entry of the demo file
struct DemoEntry {
	UINT                     frames;      // how long the entry plays
	SomePerPlayerObjMember * players[4];  // globals 0x14D-0x150, NULL for none
	DemoCamEntry *           cameras;     // NULL for none
	UINT                     cameraCount;
};

// The entries the file's bytes make (the same in the game's FileManager::ending.entries and playdemo.entries): one block, with
// the player records and camera entries, freed with the block that holds the file. file is the start of the file.
DemoEntry * WideLoadDemo(const DemoFileDisc * file);

// A player record of the game from one of the file: the fields, the input stream where the caller says (the bytes after the
// record in its file), no path.
void WidePlayerRecord(SomePerPlayerObjMember * out, const PlayerRecordDisc * disc, DWORD * stream);
// The record of the file from one of the game: the offset of the stream is as the file keeps it.
void WidePlayerRecordDisc(PlayerRecordDisc * out, const SomePerPlayerObjMember * record);
// The input stream of a record that is followed by its stream in memory (the key editor's blocks)
DWORD * PlayerRecordStream(SomePerPlayerObjMember * record);

#endif
