// Memory whose writes Windows keeps track of (MEM_WRITE_WATCH), so the textures in it are hashed again only when a
// page of theirs was written, where every texture in use was hashed every frame. The game's VirtualAlloc reserves its
// blocks so (xapi_names.cpp), and so do the large blocks of its heap and of the runtime's (crt.cpp).
//
// Each page has a generation, raised when a write to it is seen; HostWatchChanged compares a range's highest with the
// one its caller saw last. Reading the writes resets them, so they are read only here, where every page written gets a
// new generation: two textures sharing a page each see the write. A block's writes are read once a frame, by the first
// texture in it looked at (after the game's logic, before its draws): a write between that and a later draw of the
// same frame is seen the frame after.
#include <windows.h>
#include <stdlib.h>
#include <stdint.h>
#include <map>
#include <vector>
#include "host.h"

extern "C" void * HostLowAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect);   // host/lowmem.cpp
#ifdef _WIN32
extern "C" BOOL HostLowFree(void * base);
extern "C" void HostLayoutChanged(void);
#else
static BOOL HostLowFree(void * base) { return VirtualFree(base, 0, MEM_RELEASE); }
#endif

// An address is kept here as 32 bits, its offset from a base.
// The game's memory is anywhere above 4 GB (host/lowmem.cpp): the 4 GB watched here are those around the first block
// watched, 2 GB on either side, and a block outside them is not watched (HostWatchAlloc gives null).
static size_t s_watchBase;
#define WATCH_BASE s_watchBase
static bool Inside(const void * p) { return (size_t)p - WATCH_BASE < 0x100000000ull; }
static DWORD Offset(const void * p) { return (DWORD)((size_t)p - WATCH_BASE); }
static void * Address(DWORD offset) { return (void *)(WATCH_BASE + offset); }

static const UINT PAGE = 4096, PAGES = 1u << 20;   // the 4 GB a 32-bit process with /largeaddressaware has
static uint32_t s_generation[PAGES];
static uint8_t s_watched[PAGES];
static uint32_t s_next = 1;
static SRWLOCK s_lock = SRWLOCK_INIT;
struct Region { DWORD base; DWORD bytes; DWORD frame; };   // its size, and the frame its writes were last read
// The regions live in chunks that are never freed, so one can be looked at without the lock (HostWatchGeneration):
// s_regionOf has each page's, as its number + 1.
static const UINT CHUNK = 1024;
static Region * s_chunks[1024];
static std::vector<uint32_t> * s_freeRegions;
static uint32_t s_regionCount;
static uint32_t s_regionOf[PAGES];
static std::map<DWORD, uint32_t> * s_regions;   // by base, the blocks reserved here
static DWORD s_frame = 1;

void HostWatchFrame() { s_frame++; }

static Region & RegionAt(uint32_t index) { return s_chunks[index / CHUNK][index % CHUNK]; }

static void Mark(void * base, SIZE_T bytes, uint32_t region) {
	DWORD first = Offset(base) / PAGE, last = (DWORD)(((size_t)Offset(base) + bytes - 1) / PAGE);
	for (DWORD p = first; p <= last && p < PAGES; p++) {
		s_watched[p] = region != 0;
		s_regionOf[p] = region;
		s_generation[p] = s_next;   // its contents are new
	}
	s_next++;
}

// With the lock held: the writes to a region since they were last read, once a frame; false when Windows has none.
static bool ReadWrites(Region & region) {
	if (region.frame == s_frame) return true;
	region.frame = s_frame;
	static std::vector<void *> written;
	written.resize((region.bytes + PAGE - 1) / PAGE);
	ULONG_PTR count = written.size();
	ULONG granularity;
	if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, Address(region.base), region.bytes, written.data(), &count, &granularity))
		return false;
	if (count) {
		uint32_t generation = s_next++;
		for (ULONG_PTR i = 0; i < count; i++) s_generation[Offset(written[i]) / PAGE] = generation;
	}
	return true;
}

// A block of write-watched memory, committed and zeroed; null if Windows has none.
extern "C" void * HostWatchAlloc(SIZE_T bytes) {
	void * base = HostLowAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE);
	if (!base) return nullptr;
	AcquireSRWLockExclusive(&s_lock);
	if (!s_watchBase) s_watchBase = (size_t)base > 0x80000000ull ? (size_t)base - 0x80000000ull : 1;
	if (!Inside(base) || (size_t)Offset(base) + bytes > 0x100000000ull) {
		ReleaseSRWLockExclusive(&s_lock);
		HostLowFree(base);
		return nullptr;
	}
	if (!s_regions) {
		s_regions = new std::map<DWORD, uint32_t>;
		s_freeRegions = new std::vector<uint32_t>;
	}
	uint32_t index;
	if (!s_freeRegions->empty()) {
		index = s_freeRegions->back();
		s_freeRegions->pop_back();
	} else if (s_regionCount < CHUNK * (sizeof s_chunks / sizeof *s_chunks)) {
		index = s_regionCount++;
		if (!s_chunks[index / CHUNK]) s_chunks[index / CHUNK] = new Region[CHUNK]();
	} else {
		// more blocks than there is room to keep track of: this one is not watched
		ReleaseSRWLockExclusive(&s_lock);
		HostLowFree(base);
		return nullptr;
	}
	RegionAt(index) = { Offset(base), (DWORD)bytes, 0 };
	(*s_regions)[Offset(base)] = index;
	Mark(base, bytes, index + 1);
	ReleaseSRWLockExclusive(&s_lock);
	return base;
}

// src/JSRF/Files/WideFiles.cpp: frees what the data-file loaders built from the block [block, block + size)
void WideBlockFreed(void * block, size_t size);

// Whether base is a block of HostWatchAlloc; if so it is released.
extern "C" bool HostWatchFree(void * base) {
	if (!Inside(base)) return false;
	AcquireSRWLockExclusive(&s_lock);
	auto it = s_regions ? s_regions->find(Offset(base)) : decltype(s_regions->end()){};
	bool ours = s_regions && it != s_regions->end();
	if (ours) {
		DWORD bytes = RegionAt(it->second).bytes;
		ReleaseSRWLockExclusive(&s_lock);
		WideBlockFreed(base, bytes);   // (a free of its own: not under the lock)
		AcquireSRWLockExclusive(&s_lock);
		it = s_regions->find(Offset(base));
		Mark(base, RegionAt(it->second).bytes, 0);
		s_freeRegions->push_back(it->second);
		s_regions->erase(it);
	}
	ReleaseSRWLockExclusive(&s_lock);
	if (ours) HostLowFree(base);
	return ours;
}

// The game's VirtualAlloc: what it reserves is watched; a commit inside it, and everything else, is as asked.
extern "C" void * __stdcall HostVirtualAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect) {
	void * base = nullptr;
	if (!address && (type & MEM_RESERVE) && (type & MEM_COMMIT) && protect == PAGE_READWRITE) base = HostWatchAlloc(bytes);
	if (!base) base = HostLowAlloc(address, bytes, type, protect);
	HostEvent("VirtualAlloc %p, %zu bytes, type %lx: %p", address, bytes, type, base);
	return base;
}

// The mission files in use (CMission::WaitMssnBin and setupFromBin take one, the mission's end lets it go): one
// released while its mission still runs is a bug, and the log gets who released it, the frames of the caller. An online
// map change crashed in CMission::InitStage1 reading a mission file already released.
extern "C" void HostLogStack(const char * why);   // host/log.cpp
struct MissionFile { void * mission, * file; };
static MissionFile s_missionFiles[4];
static SRWLOCK s_missionLock = SRWLOCK_INIT;

extern "C" void HostMissionFile(void * mission, void * file, unsigned id) {
	HostLog("mission %x takes its file %p", id, file);
	AcquireSRWLockExclusive(&s_missionLock);
	MissionFile * slot = nullptr;
	for (MissionFile & m : s_missionFiles)
		if (m.mission == mission || (!slot && !m.mission)) slot = &m;
	if (slot) *slot = { mission, file };
	ReleaseSRWLockExclusive(&s_missionLock);
}

extern "C" void HostMissionEnded(void * mission) {
	AcquireSRWLockExclusive(&s_missionLock);
	for (MissionFile & m : s_missionFiles)
		if (m.mission == mission) m = {};
	ReleaseSRWLockExclusive(&s_missionLock);
}

// The 64-bit game's missions hold what was built of the file (WideLoadMission), which goes with the file's own block:
// WideBlockFreed tells of each thing built that it frees
extern "C" void HostMissionBuiltFreed(void * built) {
	AcquireSRWLockExclusive(&s_missionLock);
	bool inUse = false;
	for (MissionFile & m : s_missionFiles)
		if (m.mission && m.file == built) inUse = true, m = {};
	ReleaseSRWLockExclusive(&s_missionLock);
	if (!inUse) return;
	char line[96];
	snprintf(line, sizeof line, "ERROR: a running mission's file %p is released, by:", built);
	HostLogStack(line);
}

extern "C" int __stdcall HostVirtualFree(void * address, SIZE_T bytes, DWORD type) {
	HostEvent("VirtualFree %p, %zu bytes, type %lx", address, bytes, type);
	if (type == MEM_RELEASE && address) {
		AcquireSRWLockExclusive(&s_missionLock);
		bool inUse = false;
		for (MissionFile & m : s_missionFiles)
			if (m.file == address) inUse = true, m = {};
		ReleaseSRWLockExclusive(&s_missionLock);
		if (inUse) {
			char line[96];
			snprintf(line, sizeof line, "ERROR: a running mission's file %p is released, by:", address);
			HostLogStack(line);
		}
	}
	if (type == MEM_RELEASE && HostWatchFree(address)) return TRUE;
#ifdef _WIN32   // (the other systems' VirtualFree does it itself: host/posix/memory.cpp)
	if (type == MEM_RELEASE && address) {
		// not a watched block: its extent is what Windows has of the allocation
		SIZE_T bytes = 0;
		MEMORY_BASIC_INFORMATION m;
		for (char * p = (char *)address; VirtualQuery(p, &m, sizeof m) && m.AllocationBase == address; p = (char *)m.BaseAddress + m.RegionSize) bytes += m.RegionSize;
		WideBlockFreed(address, bytes);
	}
#endif
	if (type == MEM_RELEASE && address) return HostLowFree(address);
#ifdef _WIN32
	HostLayoutChanged();   // (lowmem.cpp: a run's stretches are other now; before and after)
	BOOL done = VirtualFree(address, bytes, type);
	HostLayoutChanged();
	return done;
#else
	return VirtualFree(address, bytes, type);
#endif
}

// The game's HeapAlloc of the process heap: large blocks (file buffers, streams) are watched.
static const SIZE_T LARGE = 64 * 1024;
extern "C" void * __stdcall HostHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
	if (bytes >= LARGE)
		if (void * base = HostWatchAlloc(bytes)) {
			HostEvent("HeapAlloc %zu bytes: %p", bytes, base);
			return base;
		}
	return malloc(bytes);   // the game's (host/lowmem.cpp), zeroed
}

extern "C" int __stdcall HostHeapFree(HANDLE heap, DWORD flags, void * p) {
	if (p && HostWatchFree(p)) {
		HostEvent("HeapFree %p", p);
		return TRUE;
	}
	free(p);
	return TRUE;
}

// 1 when [data, data + bytes) was written since the generation in seen (which it updates), 0 when not, -1 when the
// memory is not watched and the caller must look for itself.
int HostWatchChanged(const void * data, SIZE_T bytes, uint32_t & seen) {
	if (!bytes) return 0;
	if (!Inside(data)) return -1;
	DWORD first = Offset(data) / PAGE, last = (DWORD)(((size_t)Offset(data) + bytes - 1) / PAGE);
	if (last >= PAGES) return -1;
	for (DWORD p = first; p <= last; p++)
		if (!s_watched[p]) return -1;
	AcquireSRWLockExclusive(&s_lock);
	auto it = s_regions->upper_bound(Offset(data));
	if (it == s_regions->begin()) {
		ReleaseSRWLockExclusive(&s_lock);
		return -1;
	}
	--it;
	DWORD base = it->first;
	Region & region = RegionAt(it->second);
	if ((size_t)Offset(data) + bytes > (size_t)base + region.bytes || !ReadWrites(region)) {
		ReleaseSRWLockExclusive(&s_lock);
		return -1;
	}
	ReleaseSRWLockExclusive(&s_lock);
	uint32_t newest = 0;
	for (DWORD p = first; p <= last; p++)
		if (s_generation[p] > newest) newest = s_generation[p];
	bool changed = newest != seen;
	seen = newest;
	return changed;
}

// The newest generation of the pages of [data, data + bytes), with the writes of this frame so far read: it changes
// when one of them is written. 0 when the memory is not watched. For what is asked of every draw (the geometry cache
// of device.cpp): once a region's writes are read this frame, no lock is taken.
uint32_t HostWatchGeneration(const void * data, SIZE_T bytes) {
	if (!bytes || !Inside(data)) return 0;
	DWORD first = Offset(data) / PAGE, last = (DWORD)(((size_t)Offset(data) + bytes - 1) / PAGE);
	if (last >= PAGES) return 0;
	uint32_t index = s_regionOf[first];
	if (!index || s_regionOf[last] != index) return 0;
	if (RegionAt(index - 1).frame != s_frame) {
		AcquireSRWLockExclusive(&s_lock);
		index = s_regionOf[first];   // it may have been freed meanwhile
		bool read = index && s_regionOf[last] == index && ReadWrites(RegionAt(index - 1));
		ReleaseSRWLockExclusive(&s_lock);
		if (!read) return 0;
	}
	uint32_t newest = 0;
	for (DWORD p = first; p <= last; p++)
		if (s_generation[p] > newest) newest = s_generation[p];
	return newest;
}
