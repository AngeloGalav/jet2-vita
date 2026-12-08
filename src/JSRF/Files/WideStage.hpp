/* Port: the collision tree, the tag record and the rail record of the data files, as the files hold them, and the loaders
that make the game's own structures from them.

The files hold offsets where the game wants pointers. The loaders of the files used to add the block's address to each
offset in place (CSysColiManager::RelocateTree, RelocateTagRecord, AddIfNonZero), which needs a slot that holds an
address to be as wide as the file's. These structures are the bytes as they are in the file (fixed-width members,
offsets as UINT, each relative to the start of the record it is in); the loaders (WideStage.cpp) build the game's
structures (CollisionTreeNode, TagData, ObjectGrindPathFile) from them, and point the arrays of plain numbers
(vertices, triangles, marks, matrices, rail nodes) into the block, which stays loaded.

What a loader returns is one allocation of the game's operator new, and goes with operator delete where the block is
freed (FreeLoadedRecords, FreeGrindPathRecords). */
#ifndef WIDESTAGE_HPP
#define WIDESTAGE_HPP

#include <stddef.h>
#include <xtl.h>

struct CollisionTreeNode;
struct TagData;
struct ObjectGrindPathFile;

// ---- the collision tree (section 3 of a stage object .bin, section 5 of a car .bin, section 2 of an enemy .bin) ----
// A record of the section is a node at its start: the nodes of a level are the node's `child` and `next` chains, and every
// offset is from the start of the record. Nodes and parts are not shared.

// A node (0x30 bytes)
struct CollisionTreeNodeDisc {
	float position[3];  // 0x00
	int   angles[3];    // 0x0C, 0x10000 a turn
	float scale[3];     // 0x18
	UINT  source;       // 0x24, offset of a CollisionTreeSourceDisc, 0: none
	UINT  child;        // 0x28, offset of the first node of the next level, 0: none
	UINT  next;         // 0x2C, offset of the next node of this level, 0: none
};
static_assert(sizeof(CollisionTreeNodeDisc) == 0x30, "CollisionTreeNodeDisc");
static_assert(offsetof(CollisionTreeNodeDisc, source) == 0x24, "CollisionTreeNodeDisc::source");
static_assert(offsetof(CollisionTreeNodeDisc, child) == 0x28, "CollisionTreeNodeDisc::child");
static_assert(offsetof(CollisionTreeNodeDisc, next) == 0x2C, "CollisionTreeNodeDisc::next");

// The part of a node (0x10 bytes)
struct CollisionTreeSourceDisc {
	UINT vertices;      // 0x00, offset of vertexCnt D3DVECTORs (12 bytes each), 0: none
	UINT vertexCnt;     // 0x04
	UINT triangles;     // 0x08, offset of triangleCnt ObjectModelTriangles (12 bytes each), 0: none
	UINT triangleCnt;   // 0x0C
};
static_assert(sizeof(CollisionTreeSourceDisc) == 0x10, "CollisionTreeSourceDisc");
static_assert(offsetof(CollisionTreeSourceDisc, vertices) == 0x00, "CollisionTreeSourceDisc::vertices");
static_assert(offsetof(CollisionTreeSourceDisc, triangles) == 0x08, "CollisionTreeSourceDisc::triangles");

// ---- the tag record (section 4 of a car .bin) ----
// A record is a header of 0xAC bytes and its marks, which follow it (the marks offset is from the start of the record).
// The game's TagData has three more slots after the header (pointsAndNormal, secondVolume, matrix: copies a tag the
// game makes itself may carry); the files' records do not have them, their marks begin where those slots would be, and
// RelocateTagRecord, which read them as slots, added the record's address to words of the first mark.
struct TagRecordDisc {
	float volume[36];   // 0x00, a TagVolume: six points and six normals
	float position[3];  // 0x90
	UINT  marks;        // 0x9C, offset of markCount TagMarkSources (0xA8 bytes each), 0: none
	UINT  markCount;    // 0xA0
	UINT  type;         // 0xA4, an eTAGTYPE
	UINT  idInMssnDat;  // 0xA8
};
static_assert(sizeof(TagRecordDisc) == 0xAC, "TagRecordDisc");
static_assert(offsetof(TagRecordDisc, marks) == 0x9C, "TagRecordDisc::marks");

// ---- the rail record (entries 0 to 4 of section 4 of a kind 2 stage object .bin, entries 7 to 0x12 of a kind 3 one) ----
// A record is 12 bytes (MakeRail copies the nodes); the offset is from the start of the record.
struct GrindPathRecordDisc {
	UINT nodes;         // 0x00, offset of nodeCnt GrindPathNodes (24 bytes each), 0: none
	UINT nodeCnt;       // 0x04
	UINT flags;         // 0x08
};
static_assert(sizeof(GrindPathRecordDisc) == 12, "GrindPathRecordDisc");
static_assert(offsetof(GrindPathRecordDisc, nodes) == 0x00, "GrindPathRecordDisc::nodes");

// The loaders take the record's bytes (the file's block, at the record's start) and its size in the file. A record
// that does not fit in its size (an offset or a count that goes beyond it) is cut where it stops fitting: the offset
// reads as 0 and the count as 0.
CollisionTreeNode *   LoadCollisionTree(void * block, UINT size);
TagData *             LoadTagRecord(void * block, UINT size);
ObjectGrindPathFile * LoadGrindPathRecord(void * block, UINT size);

// Whether entry i of section 4 of a stage object file of this kind is a rail record (and so one LoadGrindPathRecord made)
inline bool GrindPathEntryIsBuilt(UINT kind, UINT i) {
	return (kind == 2 && i <= 4) || (kind == 3 && i >= 7 && i <= 0x12);
}

void FreeBuiltRecord(void * record);

// Frees what the loaders made, the entries of a table that holds them all (colliders, tags, an enemy's extras, a
// stage object's collision trees); the table itself is freed by its owner as before.
template <class T> void FreeLoadedRecords(T * table, UINT count) {
	if (table == NULL) return;
	for (UINT i = 0; i < count; i++) FreeBuiltRecord((void *)table[i]);
}
// The same for section 4 of a stage object file, where only the rail records are built.
template <class T> void FreeGrindPathRecords(T * table, UINT count, UINT kind) {
	if (table == NULL) return;
	for (UINT i = 0; i < count; i++) {
		if (GrindPathEntryIsBuilt(kind, i)) FreeBuiltRecord((void *)table[i]);
	}
}

#endif
