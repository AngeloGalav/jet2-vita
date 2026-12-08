/* Port: loaders that build the game's structures from the data files' own layouts (see WideFiles.hpp). */
#include <string.h>
#include "WideFiles.hpp"
#include "../Core/KeyframeAnimation.hpp"

// ---- the built structures' list ----------------------------------------------------------------------------------

// What was built from the bytes at disc: freed once the block that holds disc is gone. The first bytes of the file's
// structure are kept to tell: a block freed and then used for something else shows other bytes there.
struct WideBuilt {
	const void *  disc;
	void *        built;
	UINT          headSize;
	BYTE          head[12];
};
static WideBuilt * s_built = NULL;
static UINT        s_count = 0;
static UINT        s_capacity = 0;
static UINT        s_sweepAt = 512;

// Windows' MEMORY_BASIC_INFORMATION for 64 bits (the Xbox's is 28 bytes, which Windows' VirtualQuery refuses)
#pragma pack(push, 8)
struct WideRegion {
	unsigned long long  BaseAddress;
	unsigned long long  AllocationBase;
	DWORD     AllocationProtect;
	WORD      PartitionId;
	unsigned long long  RegionSize;
	DWORD     State;
	DWORD     Protect;
	DWORD     Type;
	DWORD     pad;
};
#pragma pack(pop)
static_assert(sizeof(WideRegion) == 48, "WideRegion");

static BOOL WideAlive(const WideBuilt * b) {
	WideRegion m;
	if (VirtualQuery(b->disc, (MEMORY_BASIC_INFORMATION *)&m, 48) == 0 || m.State != MEM_COMMIT) {
		return FALSE;
	}
	if ((size_t)b->disc + b->headSize > (size_t)m.BaseAddress + (size_t)m.RegionSize) {
		return FALSE;
	}
	return memcmp(b->disc, b->head, b->headSize) == 0;
}

void WideSweep(void) {
	UINT kept = 0;
	for (UINT i = 0; i < s_count; i++) {
		if (WideAlive(&s_built[i])) {
			s_built[kept++] = s_built[i];
		} else {
			operator delete(s_built[i].built);
		}
	}
	s_count = kept;
}

static void WideKeep(const void * disc, void * built, UINT headSize) {
	if (s_count >= s_sweepAt) {
		WideSweep();
		s_sweepAt = s_count * 2 > 512 ? s_count * 2 : 512;
	}
	if (s_count == s_capacity) {
		UINT capacity = s_capacity ? s_capacity * 2 : 1024;
		WideBuilt * list = (WideBuilt *)operator new(capacity * sizeof(WideBuilt));
		if (s_count != 0) {
			memcpy(list, s_built, s_count * sizeof(WideBuilt));
		}
		operator delete(s_built);
		s_built = list;
		s_capacity = capacity;
	}
	WideBuilt * b = &s_built[s_count++];
	b->disc = disc;
	b->built = built;
	b->headSize = headSize;
	memcpy(b->head, disc, headSize);
}



// ---- animation ---------------------------------------------------------------------------------------------------

// Fills motion, with room for its bones' records after it, from disc: the arrays of keys are the file's, the offsets
// of each bone's three arrays relative to the motion (every one, as RelocateEntries did).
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
}

Motion * WideLoadMotion(const MotionDisc * disc) {
	if (disc == NULL) {
		return NULL;
	}
	Motion * motion = (Motion *)operator new(sizeof(Motion) + disc->bones * sizeof(BoneKeys));
	if (motion == NULL) {
		return NULL;
	}
	WideBuildMotion(motion, disc);
	WideKeep(disc, motion, sizeof(MotionDisc));
	return motion;
}

Motion * WideLoadMotionCopy(const void * data, UINT size) {
	if (data == NULL || size < sizeof(MotionDisc)) {
		return NULL;
	}
	UINT bones = ((const MotionDisc *)data)->bones;
	size_t head = (sizeof(Motion) + bones * sizeof(BoneKeys) + 15) & ~(size_t)15;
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
	WideKeep(disc, anim, sizeof(CameraDisc));
	return anim;
}
