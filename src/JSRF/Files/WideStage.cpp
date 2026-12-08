/* Port: the loaders of the collision tree, the tag record and the rail record (WideStage.hpp). */
#include <string.h>
#include "WideStage.hpp"
#include "FileTypeReaders.hpp"
#include "../Stage/CSysColiManager.hpp"
#include "../Stage/CSysTagManager.hpp"

static bool Fits(UINT off, unsigned long long bytes, UINT size) {
	return off <= size && bytes <= (unsigned long long)(size - off);
}

static int IndexOf(const UINT * table, UINT count, UINT off) {
	for (UINT i = 0; i < count; i++) {
		if (table[i] == off) return (int)i;
	}
	return -1;
}

// The index of a record at this offset in the table, added when it is new: -1 when there is no room for another
// (more records than the block could hold) or the offset is not a word's
static int FindOrAdd(UINT * table, UINT & count, UINT capacity, UINT off) {
	int i = IndexOf(table, count, off);
	if (i >= 0) return i;
	if (count >= capacity || (off & 3) != 0) return -1;
	table[count] = off;
	return (int)count++;
}

void FreeBuiltRecord(void * record) {
	if (record != NULL) operator delete(record);
}


// The nodes and parts of the tree, one allocation: the nodes (the root first), then the parts. The tables of the
// offsets of the nodes and parts found give each record its index, which is where it is built.
CollisionTreeNode * LoadCollisionTree(void * block, UINT size) {
	BYTE * base = (BYTE *)block;
	if (base == NULL || size < sizeof(CollisionTreeNodeDisc)) return NULL;
	UINT maxNodes = size / sizeof(CollisionTreeNodeDisc);
	UINT maxSources = size / sizeof(CollisionTreeSourceDisc);
	UINT * nodeOffsets = (UINT *)operator new((maxNodes + maxSources) * sizeof(UINT));
	UINT * sourceOffsets = nodeOffsets + maxNodes;
	UINT nodeCnt = 1, sourceCnt = 0;
	nodeOffsets[0] = 0;
	for (UINT k = 0; k < nodeCnt; k++) {
		const CollisionTreeNodeDisc * d = (const CollisionTreeNodeDisc *)(base + nodeOffsets[k]);
		if (d->source != 0 && Fits(d->source, sizeof(CollisionTreeSourceDisc), size)) FindOrAdd(sourceOffsets, sourceCnt, maxSources, d->source);
		if (d->child != 0 && Fits(d->child, sizeof(CollisionTreeNodeDisc), size)) FindOrAdd(nodeOffsets, nodeCnt, maxNodes, d->child);
		if (d->next != 0 && Fits(d->next, sizeof(CollisionTreeNodeDisc), size)) FindOrAdd(nodeOffsets, nodeCnt, maxNodes, d->next);
	}
	CollisionTreeNode * nodes = (CollisionTreeNode *)operator new(nodeCnt * sizeof(CollisionTreeNode) + sourceCnt * sizeof(CollisionTreeSource));
	CollisionTreeSource * sources = (CollisionTreeSource *)(nodes + nodeCnt);
	for (UINT k = 0; k < sourceCnt; k++) {
		const CollisionTreeSourceDisc * d = (const CollisionTreeSourceDisc *)(base + sourceOffsets[k]);
		CollisionTreeSource * s = &sources[k];
		s->vertices = NULL;
		s->vertexCnt = 0;
		s->triangles = NULL;
		s->triangleCnt = 0;
		if (d->vertices != 0 && Fits(d->vertices, (unsigned long long)d->vertexCnt * sizeof(D3DVECTOR), size)) {
			s->vertices = (D3DVECTOR *)(base + d->vertices);
			s->vertexCnt = d->vertexCnt;
		}
		if (d->triangles != 0 && Fits(d->triangles, (unsigned long long)d->triangleCnt * sizeof(ObjectModelTriangle), size)) {
			s->triangles = (ObjectModelTriangle *)(base + d->triangles);
			s->triangleCnt = d->triangleCnt;
		}
	}
	for (UINT k = 0; k < nodeCnt; k++) {
		const CollisionTreeNodeDisc * d = (const CollisionTreeNodeDisc *)(base + nodeOffsets[k]);
		CollisionTreeNode * n = &nodes[k];
		n->position.x = d->position[0];
		n->position.y = d->position[1];
		n->position.z = d->position[2];
		n->angles[0] = d->angles[0];
		n->angles[1] = d->angles[1];
		n->angles[2] = d->angles[2];
		n->scale.x = d->scale[0];
		n->scale.y = d->scale[1];
		n->scale.z = d->scale[2];
		int i = IndexOf(sourceOffsets, sourceCnt, d->source);
		n->source = d->source != 0 && i >= 0 ? &sources[i] : NULL;
		i = IndexOf(nodeOffsets, nodeCnt, d->child);
		n->child = d->child != 0 && i >= 0 ? &nodes[i] : NULL;
		i = IndexOf(nodeOffsets, nodeCnt, d->next);
		n->next = d->next != 0 && i >= 0 ? &nodes[i] : NULL;
	}
	operator delete(nodeOffsets);
	return nodes;
}

TagData * LoadTagRecord(void * block, UINT size) {
	BYTE * base = (BYTE *)block;
	if (base == NULL || size < sizeof(TagRecordDisc)) return NULL;
	const TagRecordDisc * d = (const TagRecordDisc *)base;
	static_assert(sizeof(d->volume) == sizeof(TagVolume), "TagRecordDisc::volume");
	static_assert(sizeof(TagPointBlock) == 0x50, "TagPointBlock");
	TagData * t = (TagData *)operator new(sizeof(TagData));
	memset(t, 0, sizeof(TagData));
	memcpy(&t->volume, d->volume, sizeof(TagVolume));
	t->position.x = d->position[0];
	t->position.y = d->position[1];
	t->position.z = d->position[2];
	t->type = (eTAGTYPE)d->type;
	t->idInMssnDat = d->idInMssnDat;
	if (d->marks != 0 && Fits(d->marks, (unsigned long long)d->markCount * sizeof(TagMarkSource), size)) {
		t->marks.offset.p = base + d->marks;
		t->marks.count = d->markCount;
	}
	return t;
}

ObjectGrindPathFile * LoadGrindPathRecord(void * block, UINT size) {
	BYTE * base = (BYTE *)block;
	if (base == NULL || size < sizeof(GrindPathRecordDisc)) return NULL;
	const GrindPathRecordDisc * d = (const GrindPathRecordDisc *)base;
	ObjectGrindPathFile * r = (ObjectGrindPathFile *)operator new(sizeof(ObjectGrindPathFile));
	r->nodes = NULL;
	r->nodeCnt = 0;
	r->flags = d->flags;
	if (d->nodes != 0 && Fits(d->nodes, (unsigned long long)d->nodeCnt * sizeof(GrindPathNode), size)) {
		r->nodes = (GrindPathNode *)(base + d->nodes);
		r->nodeCnt = d->nodeCnt;
	}
	return r;
}
