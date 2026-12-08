/* JSRF: JSRF/Files/WideFiles.cpp
The functions that read the data files through the layouts of WideFiles.hpp.
*/

#include <string.h>
#include <xtl.h>

#include "WideFiles.hpp"
#include "../Effect/CLensFlare.hpp"   // ProgressNode, ProgressMeshPart, MeshDescription, PackedMaterial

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
