/* Port: loaders that build the game's structures from the data files' own layouts (see WideFiles.hpp). */
#include <string.h>
#include "WideFiles.hpp"
#include "../Core/KeyframeAnimation.hpp"

// ---- the built structures' list ----------------------------------------------------------------------------------

// What was built from a file's bytes is freed at the moment the block that holds the file is: WideOwn records it,
// WideBlockFreed (called by every free of the host, host/crt.cpp, host/watch.cpp, host/posix/memory.cpp) frees it.
// The list is sorted by the address in the file, so the entries of a block [block, block + size) are one run, found by
// bisection. s_low and s_high (the lowest and the highest address recorded) answer the many frees of blocks that hold
// nothing recorded without taking the lock.
struct WideBuilt {
	size_t  inFile;
	void *  built;
};
static WideBuilt *      s_built = NULL;
static UINT             s_count = 0;
static UINT             s_capacity = 0;
static volatile size_t  s_low = (size_t)-1;
static volatile size_t  s_high = 0;
static volatile LONG    s_lock = 0;

static void WideLock(void) {
	while (InterlockedExchange(&s_lock, 1) != 0) {
		Sleep(0);
	}
}
static void WideUnlock(void) {
	InterlockedExchange(&s_lock, 0);
}

// The index of the first entry whose address is at least address
static UINT WideFirstAt(size_t address) {
	UINT lo = 0, hi = s_count;
	while (lo < hi) {
		UINT mid = (lo + hi) / 2;
		if (s_built[mid].inFile < address) {
			lo = mid + 1;
		} else {
			hi = mid;
		}
	}
	return lo;
}

static void WideBounds(void) {
	s_low = s_count ? s_built[0].inFile : (size_t)-1;
	s_high = s_count ? s_built[s_count - 1].inFile : 0;
}

void WideOwn(const void * inFile, void * built) {
	if (built == NULL) {
		return;
	}
	void * old = NULL;   // the list that was outgrown: freed with the lock released (a free is a call of WideBlockFreed, which takes it)
	WideLock();
	if (s_count == s_capacity) {
		UINT capacity = s_capacity ? s_capacity * 2 : 1024;
		WideBuilt * list = (WideBuilt *)operator new(capacity * sizeof(WideBuilt));
		if (s_count != 0) {
			memcpy(list, s_built, s_count * sizeof(WideBuilt));
		}
		old = s_built;
		s_built = list;
		s_capacity = capacity;
	}
	UINT at = WideFirstAt((size_t)inFile);
	memmove(s_built + at + 1, s_built + at, (s_count - at) * sizeof(WideBuilt));
	s_built[at].inFile = (size_t)inFile;
	s_built[at].built = built;
	s_count++;
	WideBounds();
	WideUnlock();
	operator delete(old);
}

extern "C" void HostMissionBuiltFreed(void * built);   // host/watch.cpp: says so when a mission still runs on it

void WideBlockFreed(void * block, size_t size) {
	size_t from = (size_t)block;
	if (from > s_high || from + size <= s_low || size == 0) {
		return;
	}
	for (;;) {
		// up to 64 at a time are taken out of the list, and freed with the lock released (a free is a call of this)
		void * batch[64];
		UINT taken = 0;
		WideLock();
		UINT first = WideFirstAt(from);
		UINT end = first;
		while (end < s_count && taken < 64 && s_built[end].inFile - from < size) {
			batch[taken++] = s_built[end++].built;
		}
		if (taken != 0) {
			memmove(s_built + first, s_built + end, (s_count - end) * sizeof(WideBuilt));
			s_count -= taken;
			WideBounds();
		}
		WideUnlock();
		for (UINT i = 0; i < taken; i++) {
			HostMissionBuiltFreed(batch[i]);
			operator delete(batch[i]);
		}
		if (taken < 64) {
			return;
		}
	}
}


// ---- animation ---------------------------------------------------------------------------------------------------

// A model can have more meshes than the motion it is drawn with has bones (the people of 31,20 that scatter, 11 meshes
// on a motion of 3): DrawMeshTreeAtKeys takes a record per mesh, so after the bones' records come SPARE_BONES records
// with no channels, which leave the meshes past the last bone where the model puts them. On the Xbox the records past
// the last bone are the bytes of the arrays; here they were whatever the heap had next, and pointers out of them crashed.
static const UINT SPARE_BONES = 32;

// Fills motion, with room for its bones' records (and SPARE_BONES empty ones) after it, from disc: the arrays of keys
// are the file's, the offsets of each bone's three arrays relative to the motion (every one, as RelocateEntries did).
static void WideBuildMotion(Motion * motion, const MotionDisc * disc) {
	UINT bones = disc->bones;
	const BYTE * base = (const BYTE *)disc;
	BoneKeys * keys = (BoneKeys *)(motion + 1);
	const BoneKeysDisc * in = (const BoneKeysDisc *)(base + disc->keys);
	motion->channels = disc->channels;
	motion->bones = (BYTE)bones;
	motion->frames = (short)disc->frames;
	motion->keys = keys;
	for (UINT i = 0; i < bones; i++) {
		keys[i].channels = in[i].channels;
		keys[i].arrays.translation = (D3DVECTOR *)(base + in[i].translation);
		keys[i].arrays.rotation = (AngleTriple *)(base + in[i].rotation);
		keys[i].arrays.scale = (D3DVECTOR *)(base + in[i].scale);
	}
	memset(keys + bones, 0, SPARE_BONES * sizeof(BoneKeys));
}

Motion * WideLoadMotion(const MotionDisc * disc) {
	if (disc == NULL) {
		return NULL;
	}
	Motion * motion = (Motion *)operator new(sizeof(Motion) + (disc->bones + SPARE_BONES) * sizeof(BoneKeys));
	if (motion == NULL) {
		return NULL;
	}
	WideBuildMotion(motion, disc);
	WideOwn(disc, motion);
	return motion;
}

Motion * WideLoadMotionCopy(const void * data, UINT size) {
	if (data == NULL || size < sizeof(MotionDisc)) {
		return NULL;
	}
	UINT bones = ((const MotionDisc *)data)->bones;
	size_t head = (sizeof(Motion) + (bones + SPARE_BONES) * sizeof(BoneKeys) + 15) & ~(size_t)15;
	BYTE * block = (BYTE *)operator new(head + size);
	if (block == NULL) {
		return NULL;
	}
	memcpy(block + head, data, size);
	WideBuildMotion((Motion *)block, (const MotionDisc *)(block + head));
	return (Motion *)block;
}

// ---- camera motion -----------------------------------------------------------------------------------------------

static void WideVectorKeys(CameraKeyVector * out, const CameraKeyVectorDisc * in, UINT count) {
	for (UINT i = 0; i < count; i++) {
		out[i].time = in[i].time;
		out[i].value.x = in[i].x;
		out[i].value.y = in[i].y;
		out[i].value.z = in[i].z * -1.0f;
	}
}

// A CameraAnim, its CameraPath and the position and direction keys, one block. A key array of no keys is where the file's
// offset says, as RelocateCameraMotion left it.
CameraAnim * WideLoadCamera(const CameraDisc * disc) {
	if (disc == NULL) {
		return NULL;
	}
	if (disc->version != 0x1C1) {
		OutputDebugStringA("only 4-parameter camera motions are supported");
		return NULL;
	}
	const BYTE * base = (const BYTE *)disc;
	const CameraPathDisc * in = (const CameraPathDisc *)(base + disc->path);
	UINT positions = in->positionCount;
	UINT directions = in->directionCount;
	BYTE * block = (BYTE *)operator new(sizeof(CameraAnim) + sizeof(CameraPath) + ((size_t)positions + directions) * sizeof(CameraKeyVector));
	if (block == NULL) {
		return NULL;
	}
	CameraAnim * anim = (CameraAnim *)block;
	CameraPath * path = (CameraPath *)(anim + 1);
	CameraKeyVector * positionKeys = (CameraKeyVector *)(path + 1);
	CameraKeyVector * directionKeys = positionKeys + positions;
	anim->path = path;
	anim->frames = disc->frames;
	if (positions != 0) {
		WideVectorKeys(positionKeys, (const CameraKeyVectorDisc *)(base + in->position), positions);
		path->position = positionKeys;
	} else {
		path->position = (CameraKeyVector *)(base + in->position);
	}
	if (directions != 0) {
		WideVectorKeys(directionKeys, (const CameraKeyVectorDisc *)(base + in->direction), directions);
		path->direction = directionKeys;
	} else {
		path->direction = (CameraKeyVector *)(base + in->direction);
	}
	path->angleA_MAYBE = (CameraKeyValue *)(base + in->angleA);
	path->angleB_MAYBE = (CameraKeyValue *)(base + in->angleB);
	path->positionCount = positions;
	path->directionCount = directions;
	path->angleACount_MAYBE = in->angleACount;
	path->angleBCount_MAYBE = in->angleBCount;
	WideOwn(disc, anim);
	return anim;
}

#include <xtl.h>

#include "../Effect/CLensFlare.hpp"   // ProgressNode, ProgressMeshPart, MeshDescription, PackedMaterial
#include "../Mission/RacePathManager.hpp"   // StageVisuals, StageVisual, StageObjectGroup, StageObject
#include "../Stage/CSysColiManager.hpp"   // Collisions, GrindPath
#include <map>

// ---- BEGIN model files ----------------------------------------------------------------------

static inline UINT Rd32(const BYTE * p) {
	UINT v;
	memcpy(&v, p, 4);
	return v;
}


ModelNodes::ModelNodes(const void * table, const void * models) {
	const BYTE * base = (const BYTE *)models;
	UINT count = Rd32((const BYTE *)table + 4);
	nodes = NULL;
	if (count == 0) {
		return;
	}
	// what the arrays hold: the headers, the parts of the nodes that have them
	UINT headers = 0, partTotal = 0;
	for (UINT i = 0; i < count; i++) {
		ModelNodeDisc d;
		memcpy(&d, base + i * sizeof(ModelNodeDisc), sizeof(d));
		if (d.model != 0) {
			headers++;
		}
		if (d.parts != 0) {
			partTotal += d.partCount;
		}
	}
	BYTE * block = (BYTE *)operator new(count * sizeof(ProgressNode) + headers * sizeof(MeshDescription) + partTotal * sizeof(ProgressMeshPart));
	ProgressNode * out = (ProgressNode *)block;
	MeshDescription * descs = (MeshDescription *)(out + count);
	ProgressMeshPart * parts = (ProgressMeshPart *)(descs + headers);
	nodes = out;
	for (UINT i = 0; i < count; i++, out++) {
		ModelNodeDisc d;
		memcpy(&d, base + i * sizeof(ModelNodeDisc), sizeof(d));
		if (d.model != 0) {
			MeshDescriptionDisc h;
			memcpy(&h, base + d.model, sizeof(h));
			descs->vertices = (BYTE *)(base + h.vertices);
			descs->vertexCount = h.vertexCount;
			descs->flags = h.flags;
			descs->stride = h.stride;
			descs->indices = (WORD *)(base + h.indices);
			descs->indexCount = h.indexCount;
			descs->primitiveKind = h.primitiveKind;
			descs->unused_0x1C = h.unused1C;
			out->model = descs++;
		} else {
			out->model = NULL;
		}
		out->textures = d.textures != 0 ? (PackedMaterial *)(base + d.textures) : NULL;
		out->unused_0x08 = d.unused08;
		out->partTextureIndex = d.partTextureIndex;
		memcpy(&out->sphere, d.sphere, sizeof(d.sphere));
		memcpy(&out->matrix, d.matrix, sizeof(d.matrix));
		// the offset of a node is that of one of the array
		out->child = (d.child != 0 && d.child % sizeof(ModelNodeDisc) == 0 && d.child / sizeof(ModelNodeDisc) < count) ? nodes + d.child / sizeof(ModelNodeDisc) : NULL;
		out->sibling = (d.sibling != 0 && d.sibling % sizeof(ModelNodeDisc) == 0 && d.sibling / sizeof(ModelNodeDisc) < count) ? nodes + d.sibling / sizeof(ModelNodeDisc) : NULL;
		out->unused_0x68 = d.unused68;
		out->textureCount = d.textureCount;
		out->partCount = d.partCount;
		if (d.parts == 0) {
			out->parts = NULL;
		} else if (d.partCount == 0) {
			out->parts = (ProgressMeshPart *)(base + d.parts);   // never read: a node without parts is drawn whole
		} else {
			out->parts = parts;
			for (UINT j = 0; j < d.partCount; j++, parts++) {
				ModelPartDisc p;
				memcpy(&p, base + d.parts + j * sizeof(ModelPartDisc), sizeof(p));
				parts->triangles = p.triangles;
				parts->firstIndex = p.firstIndex;
				parts->vertexStart_MAYBE = p.vertexStart;
				parts->partTextureIndex = p.partTextureIndex;
				parts->texture = p.texture;
				parts->unused_0x14 = p.unused14;
				parts->unused_0x18 = p.unused18;
				parts->partSphere = (p.sphere == 0xFFFFFFFF || p.sphere == 0xCDCDCDCD || p.sphere == 0) ? NULL : (void *)(base + p.sphere);
			}
		}
		out->pad_0x78[0] = d.pad78[0];
		out->pad_0x78[1] = d.pad78[1];
	}

}

ModelNodes::~ModelNodes() {
	if (nodes != NULL) {
		operator delete(nodes);
	}
}

// ---- END model files ------------------------------------------------------------------------

// ---- BEGIN stage file -----------------------------------------------------------------------

// What the loader below relies on: the game's records that are plain numbers are the file's.
static_assert(sizeof(StageObject) == sizeof(StageObjectDisc), "StageObject");
static_assert(sizeof(StageSubRegion) == 0x90, "StageSubRegion");
static_assert(sizeof(ColourZone) == 0x40, "ColourZone");
static_assert(sizeof(DirectionZone) == 0x30, "DirectionZone");
static_assert(sizeof(LightZone) == 0x80, "LightZone");
static_assert(sizeof(CollisionTriangle) == sizeof(CollisionTriangleDisc), "CollisionTriangle");
static_assert(sizeof(GrindPathNode) == sizeof(GrindPathNodeDisc), "GrindPathNode");
static_assert(sizeof(D3DVECTOR) == 12, "D3DVECTOR");
static_assert(sizeof(AABB) == 24, "AABB");

template <class T> static inline void RdDisc(T * out, const BYTE * base, UINT offset) {
	memcpy(out, base + offset, sizeof(T));
}

// The collisions: a Collisions, count CollisionModelGroup, then every group's CollisionModels, in one block (the Collisions first).
static BYTE * BuildCollisions(const BYTE * base) {
	CollisionsDisc c;
	RdDisc(&c, base, 0);
	UINT sets = c.sets != 0 ? c.count : 0;
	UINT models = 0;
	for (UINT i = 0; i < sets; i++) {
		CollisionModelGroupDisc s;
		RdDisc(&s, base, c.sets + i * sizeof(s));
		if (s.models != 0) {
			models += s.modelCount;
		}
	}
	BYTE * block = (BYTE *)operator new(sizeof(Collisions) + sets * sizeof(CollisionModelGroup) + models * sizeof(CollisionModel));
	Collisions * out = (Collisions *)block;
	CollisionModelGroup * outSets = (CollisionModelGroup *)(out + 1);
	CollisionModel * outModels = (CollisionModel *)(outSets + sets);
	out->groupCnt = c.count;
	memcpy(out->pad_0x08, c.pad08, sizeof(c.pad08));
	out->groups = c.sets != 0 ? outSets : NULL;
	for (UINT i = 0; i < sets; i++) {
		CollisionModelGroupDisc s;
		RdDisc(&s, base, c.sets + i * sizeof(s));
		CollisionModelGroup * set = &outSets[i];
		memcpy(&set->bounds, s.bounds, sizeof(s.bounds));
		set->modelCnt = s.modelCount;
		if (s.models == 0) {
			set->models = NULL;
		} else if (s.modelCount == 0) {
			set->models = (CollisionModel *)(base + s.models);   // an empty array, never read
		} else {
			set->models = outModels;
			for (UINT j = 0; j < s.modelCount; j++, outModels++) {
				CollisionModelDisc m;
				RdDisc(&m, base, s.models + j * sizeof(m));
				memcpy(&outModels->bounds, m.bounds, sizeof(m.bounds));
				memcpy(outModels->transform, m.transform, sizeof(m.transform));
				outModels->vertices = m.vertices != 0 ? (D3DVECTOR *)(base + m.vertices) : NULL;
				outModels->vertexCnt = m.vertexCount;
				outModels->triangles = m.triangles != 0 ? (CollisionTriangle *)(base + m.triangles) : NULL;
				outModels->triangleCnt = m.triangleCount;
				outModels->unused_0x68 = m.unused68;
				outModels->unused_0x6C = m.unused6C;
			}
		}
	}
	return block;
}

// The rails (the 0x400 GrindPathGroups first): the 0x400 GrindPathGroups, the arrays of path pointers they point to, then each distinct path once.
static BYTE * BuildRails(const BYTE * base, UINT limit) {
	RailsDisc r;
	RdDisc(&r, base, 0);
	const UINT cells = 0x400;
	typedef decltype(GrindPathGroup::grindPaths) SlotArray;   // the array of pointers to paths, as the game declares it
	std::map<UINT, GrindPath *> paths;   // the offset of a path of the file, the path built
	UINT slots = 0;
	for (UINT i = 0; i < cells; i++) {
		RailListDisc l;
		RdDisc(&l, base, r.lists + i * sizeof(l));
		if (l.items != 0) {
			slots += l.count;
			for (UINT j = 0; j < l.count; j++) {
				paths[Rd32(base + l.items + j * 4)] = NULL;
			}
		}
	}
	BYTE * block = (BYTE *)operator new(cells * sizeof(GrindPathGroup) + slots * sizeof(*((GrindPathGroup *)0)->grindPaths) + paths.size() * sizeof(GrindPath));
	GrindPathGroup * out = (GrindPathGroup *)block;
	SlotArray outSlots = (SlotArray)(out + cells);
	GrindPath * outPaths = (GrindPath *)(outSlots + slots);
	for (std::map<UINT, GrindPath *>::iterator it = paths.begin(); it != paths.end(); ++it) {
		GrindPathDisc d;
		RdDisc(&d, base, it->first);
		GrindPath * path = outPaths++;
		// an offset at or past the limit is a path already made (the file's own relocation told them apart that way)
		path->nodes = d.nodes < limit ? (GrindPathNode *)(base + d.nodes) : NULL;
		path->nodeCnt = d.nodeCount;
		path->flags = d.flags;
		memcpy(&path->bounds, d.bounds, sizeof(d.bounds));
		it->second = path;
	}
	for (UINT i = 0; i < cells; i++) {
		RailListDisc l;
		RdDisc(&l, base, r.lists + i * sizeof(l));
		out[i].cnt = l.count;
		if (l.items == 0) {
			out[i].grindPaths = NULL;
		} else if (l.count == 0) {
			out[i].grindPaths = (SlotArray)(base + l.items);   // an empty array, never read
		} else {
			out[i].grindPaths = outSlots;
			for (UINT j = 0; j < l.count; j++) {
				*outSlots++ = paths[Rd32(base + l.items + j * 4)];
			}
		}
	}
	return block;
}

// The visuals (the StageVisuals first): a StageVisuals, its count object groups and count regions, in one block.
static BYTE * BuildVisuals(const BYTE * base) {
	VisualsDisc v;
	RdDisc(&v, base, 0);
	BYTE * block = (BYTE *)operator new(sizeof(StageVisuals) + v.count * (sizeof(StageObjectGroup) + sizeof(StageVisual)));
	StageVisuals * out = (StageVisuals *)block;
	StageObjectGroup * groups = (StageObjectGroup *)(out + 1);
	StageVisual * regions = (StageVisual *)(groups + v.count);
	out->count = v.count;
	out->groups.p = v.count != 0 ? (void *)groups : (void *)(base + v.groups);
	out->regions.p = v.count != 0 ? (void *)regions : (void *)(base + v.regions);
	for (UINT i = 0; i < v.count; i++) {
		ObjectGroupDisc g;
		RdDisc(&g, base, v.groups + i * sizeof(g));
		groups[i].objects.p = (void *)(base + g.objects);
		groups[i].count = g.count;
		StageVisualDisc d;
		RdDisc(&d, base, v.regions + i * sizeof(d));
		StageVisual * r = &regions[i];
		memcpy(r->bounds, d.bounds, sizeof(d.bounds));
		r->subs.p = (void *)(base + d.subs);
		r->subCount = d.subCount;
		r->visible.p = (void *)(base + d.visible);
		r->visibleCount = d.visibleCount;
		memcpy(&r->direction, d.direction, sizeof(d.direction));
		r->colour = d.colour;
		r->specular1_MAYBE = d.specular1;
		r->colour2 = d.colour2;
		r->specular2_MAYBE = d.specular2;
		memcpy(&r->direction2, d.direction2, sizeof(d.direction2));
		r->lightColour = d.lightColour;
		r->ambient = d.ambient;
		r->value = d.value;
		r->fogEnable = d.fogEnable;
		memcpy(r->fog, d.fog, sizeof(d.fog));
		r->fogDensity = d.fogDensity;
		r->key100Index = d.key100Index;
		r->key101Index = d.key101Index;
		r->directionZones.p = (void *)(base + d.directionZones);
		r->directionZoneCount = d.directionZoneCount;
		r->colourZones.p = (void *)(base + d.colourZones);
		r->colourZoneCount = d.colourZoneCount;
		r->colourZones2.p = (void *)(base + d.colourZones2);
		r->colourZoneCount2 = d.colourZoneCount2;
		r->lightZones.p = (void *)(base + d.lightZones);
		r->lightZoneCount = d.lightZoneCount;
		r->missionValue_MAYBE = d.missionValue;
		memcpy(r->pad_0x114, d.pad114, sizeof(d.pad114));
	}
	return block;
}

StageBuilt::StageBuilt(const void * file) {
	const BYTE * f = (const BYTE *)file;
	StageHeaderDisc h;
	RdDisc(&h, f, 0);
	collisions = NULL;
	railLists = NULL;
	visuals = NULL;
	blocks[0] = BuildCollisions(f + h.collisions);
	collisions = (Collisions *)blocks[0];
	blocks[1] = BuildRails(f + h.rails, h.railOffsetLimit);
	railLists = (GrindPathGroup *)blocks[1];
	blocks[2] = BuildVisuals(f + h.visuals);
	visuals = (StageVisuals *)blocks[2];
}

StageBuilt::~StageBuilt() {
	for (int i = 0; i < 3; i++) {
		operator delete(blocks[i]);
	}
}

// ---- END stage file -------------------------------------------------------------------------
