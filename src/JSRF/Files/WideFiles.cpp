/* JSRF: JSRF/Files/WideFiles.cpp
The functions that read the data files through the layouts of WideFiles.hpp.
*/

#include <string.h>
#include <xtl.h>

#include "WideFiles.hpp"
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
