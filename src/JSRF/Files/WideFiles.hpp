/* Port: the data files' formats as they are on the disc, and the loaders that build the game's own structures from them.

The Xbox was 32-bit: the files hold structures with 4-byte offsets where the game wants pointers, and the game's loaders
added the block's address to each offset in place and then read the file's bytes as C structures. With 8-byte pointers
the C structure no longer has the file's layout. So each format has here

  - its layout as it is in the file (a structure named ...Disc: fixed-width members only, offsets as UINT), and
  - a loader (WideLoad...) that builds the game's own structure, with real pointers, from the bytes of the file.

A built structure keeps the arrays of plain numbers (keys, vectors) where they are in the file's block, which stays loaded
while the structure is used; it never changes the block. Whoever frees the block need not free what was built from it: the
built structures are recorded with WideOwn, and the host frees them at the moment the block is freed (WideBlockFreed,
called by every free of the host).

One block per format; each block's loaders are in WideFiles.cpp under the same heading.
*/

#ifndef WIDEFILES_HPP
#define WIDEFILES_HPP

#include <xtl.h>
#include <stddef.h>

// ---- animation (Motion, BoneKeys) --------------------------------------------------------------------------------

// A motion file (what RelocateEntries relocated): the offsets are from the start of the file's motion
struct MotionDisc {
	BYTE  channels; // 0x00, all channels in use
	BYTE  bones;    // 0x01, the count of BoneKeysDisc at keys
	WORD  frames;   // 0x02
	UINT  keys;     // 0x04, offset of bones BoneKeysDisc
};
// One bone: the channels that are present (eANIMCHANNEL bits) and the offsets of the three arrays of frames elements:
// D3DVECTOR translation, three 16-bit angles rotation (a whole number of dwords), D3DVECTOR scale. Every offset is
// relocated, an absent channel's too.
struct BoneKeysDisc {
	UINT  channels;    // 0x00
	UINT  translation; // 0x04
	UINT  rotation;    // 0x08
	UINT  scale;       // 0x0C
};
static_assert(sizeof(MotionDisc) == 8, "MotionDisc");
static_assert(offsetof(MotionDisc, keys) == 4, "MotionDisc::keys");
static_assert(sizeof(BoneKeysDisc) == 0x10, "BoneKeysDisc");
static_assert(offsetof(BoneKeysDisc, translation) == 4, "BoneKeysDisc::translation");
static_assert(offsetof(BoneKeysDisc, rotation) == 8, "BoneKeysDisc::rotation");
static_assert(offsetof(BoneKeysDisc, scale) == 0xC, "BoneKeysDisc::scale");

struct Motion;
// The motion that the file's bytes make: its bone records are new, the arrays of keys are the file's
Motion * WideLoadMotion(const MotionDisc * disc);
// The same from a copy of size bytes of the file's motion, made here: the result is one block with the copy, freed with
// operator delete (the file's block is not needed once this returns)
Motion * WideLoadMotionCopy(const void * data, UINT size);

// ---- camera motion (CameraAnim, CameraPath) ----------------------------------------------------------------------

// A camera motion file (version 0x1C1 at +8; the offsets are from the start of the file's camera motion)
struct CameraDisc {
	UINT  path;     // 0x00, offset of a CameraPathDisc
	UINT  frames;   // 0x04, length
	WORD  version;  // 0x08, 0x1C1: four values to a key
	WORD  unused_0x0A;
};
// The four key arrays and their counts; positions and directions are CameraKeyVectorDisc, the other two CameraKeyValueDisc
struct CameraPathDisc {
	UINT  position;       // 0x00, offset of positionCount CameraKeyVectorDisc
	UINT  direction;      // 0x04, offset of directionCount CameraKeyVectorDisc
	UINT  angleA;         // 0x08, offset of angleACount CameraKeyValueDisc
	UINT  angleB;         // 0x0C, offset of angleBCount CameraKeyValueDisc
	UINT  positionCount;  // 0x10
	UINT  directionCount; // 0x14
	UINT  angleACount;    // 0x18
	UINT  angleBCount;    // 0x1C
};
struct CameraKeyVectorDisc {
	UINT   time;    // 0x00, frames since the first key
	float  x;       // 0x04
	float  y;       // 0x08
	float  z;       // 0x0C, the game negates it
};
struct CameraKeyValueDisc {
	UINT  time;     // 0x00
	int   value;    // 0x04
};
static_assert(sizeof(CameraDisc) == 0xC, "CameraDisc");
static_assert(offsetof(CameraDisc, path) == 0, "CameraDisc::path");
static_assert(offsetof(CameraDisc, version) == 8, "CameraDisc::version");
static_assert(sizeof(CameraPathDisc) == 0x20, "CameraPathDisc");
static_assert(offsetof(CameraPathDisc, position) == 0x00, "CameraPathDisc::position");
static_assert(offsetof(CameraPathDisc, direction) == 0x04, "CameraPathDisc::direction");
static_assert(offsetof(CameraPathDisc, angleA) == 0x08, "CameraPathDisc::angleA");
static_assert(offsetof(CameraPathDisc, angleB) == 0x0C, "CameraPathDisc::angleB");
static_assert(offsetof(CameraPathDisc, positionCount) == 0x10, "CameraPathDisc::positionCount");
static_assert(sizeof(CameraKeyVectorDisc) == 0x10, "CameraKeyVectorDisc");
static_assert(sizeof(CameraKeyValueDisc) == 8, "CameraKeyValueDisc");

struct CameraAnim;
// The camera motion that the file's bytes make, in one block: the path, and the position and direction keys with the z
// negated (the file is not written). The value keys are the file's. NULL for any other version than 0x1C1.
CameraAnim * WideLoadCamera(const CameraDisc * disc);

// ---- the built structures' list ----------------------------------------------------------------------------------

// Records that built (allocated with operator new) was built from the file block that holds inFile: it is deleted when
// that block is freed. A structure of several allocations is recorded once for each.
void WideOwn(const void * inFile, void * built);
// Called by the host's every free of a block, [block, block + size) being what is freed (operator delete and the heap's
// free, VirtualFree, HeapFree): deletes what was recorded for any address inside it, and forgets it. Almost every call
// is answered without a lock or a search.
void WideBlockFreed(void * block, size_t size);

// ---- BEGIN texture record (CTextureSlots.cpp) ----------------------------------------------
// The record of a texture in the texture and .dat files: the key, three reserved words, the
// description (a slot the game's data pointer takes, width, height, flags, levels), then the pixel
// data at +0x20.
struct TextureRecordDisc {
	UINT  key;          // 0x00
	UINT  reserved[3];  // 0x04
	UINT  unusedData;   // 0x10, where the Xbox's description kept the address of the data
	WORD  width;        // 0x14
	WORD  height;       // 0x16
	UINT  flags;        // 0x18
	UINT  levels;       // 0x1C
};
static_assert(sizeof(TextureRecordDisc) == 0x20, "TextureRecordDisc");
static_assert(offsetof(TextureRecordDisc, key) == 0x00, "TextureRecordDisc key");
static_assert(offsetof(TextureRecordDisc, unusedData) == 0x10, "TextureRecordDisc unusedData");
static_assert(offsetof(TextureRecordDisc, width) == 0x14, "TextureRecordDisc width");
static_assert(offsetof(TextureRecordDisc, height) == 0x16, "TextureRecordDisc height");
static_assert(offsetof(TextureRecordDisc, flags) == 0x18, "TextureRecordDisc flags");
static_assert(offsetof(TextureRecordDisc, levels) == 0x1C, "TextureRecordDisc levels");
// ---- END texture record ---------------------------------------------------------------------

// ---- BEGIN effect record (EffectModels.cpp) -------------------------------------------------
// ptcl*.dat: a count, then for each record a word and the record. The record is 0x66C bytes in the
// file, the first 0x658 of them data; the last 0x14 (texture key, model, sprites or mesh frames,
// an unused word, the next record) are slots the game fills, whatever the file holds there.
static const UINT EFFECT_FILE_STRIDE = 0x66C;
static const UINT EFFECT_FILE_DATA = 0x658;
// ---- END effect record ----------------------------------------------------------------------

// ---- BEGIN cache tables (CacheCarEndingFiles.cpp) -------------------------------------------
// CacheNN.tbl and DmCacheNN.tbl: the count and the offset of a table of count offsets, each the
// offset of a string, all from the start of the file.
struct CacheTableDisc {
	UINT count;   // 0x00
	UINT paths;   // 0x04, the offset of the offsets
};
static_assert(sizeof(CacheTableDisc) == 8, "CacheTableDisc");
static_assert(offsetof(CacheTableDisc, paths) == 4, "CacheTableDisc paths");
// ---- END cache tables -----------------------------------------------------------------------

// ---- BEGIN model files (MotionFile.cpp RelocateModels; WideFiles.cpp ModelNodes) -------------
// The models of a file: an array of nodes of 0x80 bytes (the table's count of them), the offsets
// counted from the first node. A node tree is made of them (child and sibling are the offsets of
// other nodes of the array), a node's header is a mesh description, its textures are materials
// of 0x14 bytes (the node's textureCount of them; a part's texture is an index of them), its
// parts (partCount of them) are 0x20 bytes each. The vertices, indices, materials and part
// spheres are plain numbers that stay in the file's block; everything else is read when the
// model is created (Progress::Create and the classes derived from it) and not kept.
struct ModelNodeDisc {
	UINT   model;             // 0x00, offset of a MeshDescriptionDisc, 0: none
	UINT   textures;          // 0x04, offset of the materials, 0: none
	UINT   unused08;          // 0x08
	UINT   partTextureIndex;  // 0x0C
	float  sphere[4];         // 0x10, a bounding sphere
	float  matrix[16];        // 0x20
	UINT   child;             // 0x60, offset of a node, 0: none
	UINT   sibling;           // 0x64, offset of a node, 0: none
	UINT   unused68;          // 0x68
	UINT   textureCount;      // 0x6C
	UINT   parts;             // 0x70, offset of the parts, 0: none
	UINT   partCount;         // 0x74
	UINT   pad78[2];          // 0x78
};
static_assert(sizeof(ModelNodeDisc) == 0x80, "ModelNodeDisc");
static_assert(offsetof(ModelNodeDisc, model) == 0x00, "ModelNodeDisc model");
static_assert(offsetof(ModelNodeDisc, textures) == 0x04, "ModelNodeDisc textures");
static_assert(offsetof(ModelNodeDisc, partTextureIndex) == 0x0C, "ModelNodeDisc partTextureIndex");
static_assert(offsetof(ModelNodeDisc, sphere) == 0x10, "ModelNodeDisc sphere");
static_assert(offsetof(ModelNodeDisc, matrix) == 0x20, "ModelNodeDisc matrix");
static_assert(offsetof(ModelNodeDisc, child) == 0x60, "ModelNodeDisc child");
static_assert(offsetof(ModelNodeDisc, sibling) == 0x64, "ModelNodeDisc sibling");
static_assert(offsetof(ModelNodeDisc, textureCount) == 0x6C, "ModelNodeDisc textureCount");
static_assert(offsetof(ModelNodeDisc, parts) == 0x70, "ModelNodeDisc parts");
static_assert(offsetof(ModelNodeDisc, partCount) == 0x74, "ModelNodeDisc partCount");

// A node's header: the vertices and indices are offsets from the first node.
struct MeshDescriptionDisc {
	UINT   vertices;       // 0x00, offset of vertexCount vertices of stride bytes
	UINT   vertexCount;    // 0x04
	UINT   flags;          // 0x08
	UINT   stride;         // 0x0C
	UINT   indices;        // 0x10, offset of indexCount 16-bit indices
	UINT   indexCount;     // 0x14
	UINT   primitiveKind;  // 0x18
	UINT   unused1C;       // 0x1C
};
static_assert(sizeof(MeshDescriptionDisc) == 0x20, "MeshDescriptionDisc");
static_assert(offsetof(MeshDescriptionDisc, vertices) == 0x00, "MeshDescriptionDisc vertices");
static_assert(offsetof(MeshDescriptionDisc, indices) == 0x10, "MeshDescriptionDisc indices");

// A part of a node: the sphere is the offset of four floats, 0, 0xFFFFFFFF and 0xCDCDCDCD: none.
struct ModelPartDisc {
	UINT   triangles;          // 0x00
	UINT   firstIndex;         // 0x04
	UINT   vertexStart;        // 0x08
	UINT   partTextureIndex;   // 0x0C
	int    texture;            // 0x10, the index of a material of the node's, -1: none
	UINT   unused14;           // 0x14
	UINT   unused18;           // 0x18
	UINT   sphere;             // 0x1C
};
static_assert(sizeof(ModelPartDisc) == 0x20, "ModelPartDisc");
static_assert(offsetof(ModelPartDisc, texture) == 0x10, "ModelPartDisc texture");
static_assert(offsetof(ModelPartDisc, sphere) == 0x1C, "ModelPartDisc sphere");

// The nodes of a model file as the game's own records (real pointers), made from the file's
// without changing it: table is the section whose count is the number of nodes, models their
// first. What Progress::Create and the others read of them is made here; they are freed with
// this object, after the model is created. The vertices, indices, materials and part spheres
// point into the file's block.
struct ModelNodes {
	struct ProgressNode * nodes;
	ModelNodes(const void * table, const void * models);
	~ModelNodes();
private:
	ModelNodes(const ModelNodes &);
	ModelNodes & operator=(const ModelNodes &);
};
// ---- END model files ------------------------------------------------------------------------

#endif
