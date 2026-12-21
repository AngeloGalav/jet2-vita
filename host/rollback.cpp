// JSRF_TEST_ROLLBACK=SECONDS,TICKS,ROUNDS: whether the whole game can be saved and put
// back, and plays the same again from there: what a network game that rewinds does every frame.
//
// SECONDS into play, and then ROUNDS times over with the game going on between: the game is saved (its own data, in
// the sections host/state.h puts it in; every run of the arena but the threads' stacks; what the heap keeps of the
// arena outside it), plays TICKS ticks, is put back as it was saved and plays the same ticks again with the pads of
// the first time. After each tick the players and the game's globals should be the first play's (HostStateHash), and
// at the end every byte of what was saved. The log has how long the saving, the putting back and the ticks took and
// how much had changed; rollback.txt has every place that ever differed, by how many rounds it did in: an offset into
// the game's data (the build's symbols name it) or into a block of the heap, with who asked for the block.
//
// JSRF_TEST_ROLLBACK_UNDRAWN=1: the second play is not drawn. What then differs is what drawing a tick leaves behind
// in the game, which is much: what is drawn decides what a player can touch. =2: the game draws the second play and
// the host sends none of it to the GPU (host/device.cpp's s_hollow), as a tick played again after a rewind would be.
//
// Run with JSRF_FAST=1 (every tick of the first play is drawn: what is drawn decides what a player can touch) and
// JSRF_MUTE=1.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#ifndef _WIN32
#include <sys/mman.h>
#include <unistd.h>
#endif
#include <time.h>
#include <atomic>
#include <thread>
#include <vector>
#include <map>
#include <deque>
#include <new>
#include <algorithm>
#include "host.h"
#include "inputlog.h"

extern "C" {
int  HostStateRuns(void ** bases, size_t * sizes, int most);            // posix/memory.cpp
bool HostStateRetake(void * base, size_t bytes);
void HostStateGive(void * base);
void HostStateHeap(void ** lists, size_t * listsBytes, void ** listed, size_t * listedBytes);
void HostStateBlocks(void ** blocks, size_t * bytes, void ** places, size_t * placesBytes);   // crt.cpp
void HostStateBlocksBack(void);
size_t HostStateMaker(const void * address, size_t * offset, size_t * bytes);
void HostStateMark(void);
void HostStateBack(void);
void HostStateMarkPush(void);                                           // posix/memory.cpp (and lowmem.cpp)
void HostStateMarkBack(int mark);
void HostStateMarkForget(int marks);
void HostStateMarkEnd(void);
int  HostStateStacks(void ** stacks, int most);                         // posix/kernel.cpp
unsigned HostStateHash(unsigned * parts);                               // src/JSRF/Player/CPlayer.cpp
#ifdef _WIN32
int  HostStateSpans(void ** bases, size_t * wholes, void ** ats, size_t * sizes, unsigned char * watched, int most);   // lowmem.cpp
void HostStateShape(void * base, size_t whole, void ** ats, size_t * sizes, int count);
// A section of the program by its name (host/state.h): where it begins, or ends
static const char & Section(const char * name, bool end) {
	const char * image = (const char *)GetModuleHandleA(nullptr);
	const IMAGE_NT_HEADERS * nt = (const IMAGE_NT_HEADERS *)(image + ((const IMAGE_DOS_HEADER *)image)->e_lfanew);
	const IMAGE_SECTION_HEADER * section = IMAGE_FIRST_SECTION(nt);
	for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++)
		if (!strncmp((const char *)section[i].Name, name, 8)) return image[section[i].VirtualAddress + (end ? section[i].Misc.VirtualSize : 0)];
	HostFatal("rollback: the program has no section %s", name);
}
#define s_data0 Section("gdata", false)
#define s_data1 Section("gdata", true)
#define s_bss0 Section("gbss", false)
#define s_bss1 Section("gbss", true)
#define s_text0 Section("gtext", false)
#define s_text1 Section("gtext", true)
#elif defined(__APPLE__)
extern const char s_data0 __asm("section$start$__DATA$__gdata"), s_data1 __asm("section$end$__DATA$__gdata");
extern const char s_bss0 __asm("section$start$__DATA$__gbss"), s_bss1 __asm("section$end$__DATA$__gbss");
extern const char s_text0 __asm("section$start$__TEXT$__gtext"), s_text1 __asm("section$end$__TEXT$__gtext");
#else
extern const char s_data0 __asm("__start_gdata"), s_data1 __asm("__stop_gdata");
extern const char s_bss0 __asm("__start_gbss"), s_bss1 __asm("__stop_gbss");
extern const char s_text0 __asm("__start_gtext"), s_text1 __asm("__stop_gtext");
#endif
bool HostStateGame(const void * code) { return (const char *)code >= &s_text0 && (const char *)code < &s_text1; }
}

namespace {

double Now() {
#ifdef _WIN32
	LARGE_INTEGER count, rate;
	QueryPerformanceCounter(&count);
	QueryPerformanceFrequency(&rate);
	return (double)count.QuadPart / (double)rate.QuadPart;
#else
	timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
#endif
}

// (on Windows a run is not all committed: a region is a stretch of it that is, and base and whole are the run)
// (watched: the system keeps track of the writes to it, which are asked of it, GetWriteWatch, rather than kept from)
struct Region { char * at; size_t bytes; char * saved; char * ended; const char * name; bool run; char * base; size_t whole; bool watched; };
char * Base(const Region & r) { return r.base ? r.base : r.at; }
size_t Whole(const Region & r) { return r.base ? r.whole : r.bytes; }
bool s_quick;   // a session's (host/net.cpp): the pages are put back without the count of their bytes, by a few threads
std::vector<Region> s_regions;   // (the host's own allocations are the C library's: HostStateGame)
const size_t PAGE = 16384;

// Whether all of a region can be read as it is now
bool Readable(const Region & r) {
#ifdef _WIN32
	MEMORY_BASIC_INFORMATION m;
	for (char * p = r.at; p < r.at + r.bytes; p = (char *)m.BaseAddress + m.RegionSize)
		if (!VirtualQuery(p, &m, sizeof m) || m.State != MEM_COMMIT || m.Protect != PAGE_READWRITE) return false;
#endif
	return true;
}

char * Room(size_t bytes) {
#ifdef _WIN32
	return (char *)VirtualAlloc(nullptr, bytes ? bytes : 1, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
	void * p = mmap(nullptr, bytes ? bytes : 1, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	return p == MAP_FAILED ? nullptr : (char *)p;
#endif
}

uint64_t Hash(uint64_t h, const char * p, size_t bytes) {
	size_t words = bytes / 8;
	for (size_t i = 0; i < words; i++) {
		uint64_t w;
		memcpy(&w, p + i * 8, 8);
		h = (h ^ w) * 0x9E3779B97F4A7C15ull;
		h ^= h >> 29;
	}
	for (size_t i = words * 8; i < bytes; i++) h = (h ^ (uint8_t)p[i]) * 0x100000001B3ull;
	return h;
}

// what there is to save, now: the game's data, the arena's runs but the stacks, the heap's lists and table
void Regions(std::vector<Region> & regions) {
	regions.clear();
	regions.push_back({ (char *)&s_data0, (size_t)(&s_data1 - &s_data0), nullptr, nullptr, "data", false });
	regions.push_back({ (char *)&s_bss0, (size_t)(&s_bss1 - &s_bss0), nullptr, nullptr, "bss", false });
	void * a, * b;
	size_t an, bn;
	HostStateHeap(&a, &an, &b, &bn);
	regions.push_back({ (char *)a, an, nullptr, nullptr, "heap lists", false });
	regions.push_back({ (char *)b, bn, nullptr, nullptr, "heap listed", false });
	HostStateBlocks(&a, &an, &b, &bn);
	regions.push_back({ (char *)a, an, nullptr, nullptr, "blocks", false });
	regions.push_back({ (char *)b, bn, nullptr, nullptr, "places", false });
#ifdef _WIN32
	{
		const int MOST = 1 << 17;
		static void ** bases = new void *[MOST], ** ats = new void *[MOST];
		static size_t * wholes = new size_t[MOST], * sizes = new size_t[MOST];
		static unsigned char * watched = new unsigned char[MOST];
		int spans = HostStateSpans(bases, wholes, ats, sizes, watched, MOST);
		if (spans > MOST) HostFatal("rollback: %d stretches of memory, more than there is room to list", spans);
		for (int i = 0; i < spans; i++) regions.push_back({ (char *)ats[i], sizes[i], nullptr, nullptr, "run", true, (char *)bases[i], wholes[i], watched[i] != 0 });
		return;
	}
#endif
	static void * bases[1 << 16], * stacks[256];
	static size_t sizes[1 << 16];
	int runs = HostStateRuns(bases, sizes, 1 << 16), threads = HostStateStacks(stacks, 256);
	for (int i = 0; i < runs && i < (1 << 16); i++) {
		bool stack = false;
		for (int t = 0; t < threads; t++) stack |= stacks[t] == bases[i];
		if (!stack) regions.push_back({ (char *)bases[i], sizes[i], nullptr, nullptr, "run", true });
	}
}

size_t Total(const std::vector<Region> & regions) {
	size_t total = 0;
	for (const Region & r : regions) total += r.bytes;
	return total;
}

uint64_t HashAll() {
	// (as the regions are now, not as they were saved: a run taken since is part of the state)
	std::vector<Region> now;
	Regions(now);
	uint64_t h = 0xCBF29CE484222325ull;
	for (const Region & r : now) {
		if (!strcmp(r.name, "blocks") || !strcmp(r.name, "places")) continue;   // (the table has addresses of the stacks' blocks too)
		h = Hash(h ^ (uint64_t)(uintptr_t)r.at ^ r.bytes, r.at, r.bytes);
	}
	return h;
}

// Every page of the saved regions that is not as it was saved is put back (back), or saved as it is now: by a few
// threads, each a share of the pages. Returns the pages written
bool Same(const std::vector<Region> & a, const std::vector<Region> & b) {
	if (a.size() != b.size()) return false;
	for (size_t i = 0; i < a.size(); i++)
		if (a[i].at != b[i].at || a[i].bytes != b[i].bytes) return false;
	return true;
}
size_t Pages(const std::vector<Region> & regions, bool back) {
	struct Piece { char * at, * saved; size_t bytes; };
	static std::vector<Piece> pieces;
	pieces.clear();
	const size_t PIECE = 64 * PAGE;
	for (const Region & r : regions)
		for (size_t at = 0; at < r.bytes; at += PIECE) pieces.push_back({ r.at + at, r.saved + at, r.bytes - at < PIECE ? r.bytes - at : PIECE });
	std::atomic<size_t> next{0}, written{0};
	auto work = [&] {
		size_t pages = 0;
		for (size_t i; (i = next.fetch_add(1)) < pieces.size();) {
			const Piece & p = pieces[i];
			for (size_t at = 0; at < p.bytes; at += PAGE) {
				size_t n = p.bytes - at < PAGE ? p.bytes - at : PAGE;
				if (!memcmp(p.at + at, p.saved + at, n)) continue;
				if (back) memcpy(p.at + at, p.saved + at, n);
				else memcpy(p.saved + at, p.at + at, n);
				pages++;
			}
		}
		written += pages;
	};
	std::thread others[3];
	for (std::thread & t : others) t = std::thread(work);
	work();
	for (std::thread & t : others) t.join();
	return written;
}

void Save() {
	HostStateMark();
	Regions(s_regions);
	for (Region & r : s_regions) {
		r.saved = Room(r.bytes);
		if (!r.saved) HostFatal("rollback: no room to save %zu bytes", r.bytes);
		memcpy(r.saved, r.at, r.bytes);
	}
}

// Puts the game back as it was saved (in those regions): each page that differs. The runs taken since are given back
// and those given back are taken again. Returns the pages written
size_t RestoreRegions(std::vector<Region> & saved, size_t * bytesChanged, int * taken, int * given) {
	std::vector<Region> now;
	Regions(now);
	*taken = *given = 0;
	bool same = Same(now, saved);
	char * last = nullptr;
	if (!same) for (const Region & n : now) {
		if (!n.run || Base(n) == last) continue;
		last = Base(n);
		bool was = false;
		for (const Region & r : saved) was |= r.run && Base(r) == Base(n);
		if (!was) HostStateGive(Base(n)), ++*taken;
	}
	last = nullptr;
	if (!same) for (const Region & r : saved) {
		if (!r.run || Base(r) == last) continue;
		last = Base(r);
		bool is = false;
		for (const Region & n : now) is |= n.run && Base(n) == Base(r);
		if (!is) {
			if (!HostStateRetake(Base(r), Whole(r))) HostFatal("rollback: a run given back since (%zu bytes) could not be taken again where it was", Whole(r));
			++*given;
		}
	}
#ifdef _WIN32
	// each run of the saved game has committed what it had then, and no more
	if (!same) for (size_t i = 0; i < saved.size();) {
		if (!saved[i].run) { i++; continue; }
		static std::vector<void *> ats;
		static std::vector<size_t> sizes;
		ats.clear(), sizes.clear();
		size_t first = i;
		for (; i < saved.size() && saved[i].run && saved[i].base == saved[first].base; i++)
			if (saved[i].bytes) ats.push_back(saved[i].at), sizes.push_back(saved[i].bytes);
		HostStateShape(saved[first].base, saved[first].whole, ats.data(), sizes.data(), (int)ats.size());
	}
#endif
	size_t pages = 0;
	*bytesChanged = 0;
	if (s_quick) pages = Pages(saved, true);
	else for (const Region & r : saved) {
		for (size_t at = 0; at < r.bytes; at += PAGE) {
			size_t n = r.bytes - at < PAGE ? r.bytes - at : PAGE;
			if (!memcmp(r.at + at, r.saved + at, n)) continue;
			for (size_t i = 0; i < n; i++) *bytesChanged += r.at[at + i] != r.saved[at + i];
			memcpy(r.at + at, r.saved + at, n);
			pages++;
		}
	}
	return pages;
}
size_t Restore(size_t * bytesChanged, int * taken, int * given) {
	size_t pages = RestoreRegions(s_regions, bytesChanged, taken, given);
	HostStateBlocksBack();
	HostStateBack();
	return pages;
}

struct Place { char label[120]; int rounds; unsigned char first[8], again[8]; };
std::map<uintptr_t, Place> s_places;   // by address, eight bytes each

// What differs now from the end of the first play: the places, counted once a round. Returns the bytes that differ
size_t Differences() {
	size_t total = 0;
	for (const Region & r : s_regions) {
		if (!r.ended) continue;
		for (size_t at = 0; at < r.bytes; at += PAGE) {
			size_t n = r.bytes - at < PAGE ? r.bytes - at : PAGE;
			if (!memcmp(r.at + at, r.ended + at, n)) continue;
			for (size_t i = at; i < at + n; i++) {
				if (r.at[i] == r.ended[i]) continue;
				total++;
				uintptr_t key = (uintptr_t)(r.at + i) & ~(uintptr_t)7;
				auto found = s_places.find(key);
				if (found == s_places.end()) {
					Place place = {};
					size_t offset = 0, bytes = 0, maker = r.run ? HostStateMaker(r.at + i, &offset, &bytes) : 0;
					size_t in = key - (uintptr_t)r.at;
					if (maker) snprintf(place.label, sizeof place.label, "heap: +0x%zx of a block of %zu bytes that image+0x%zx asked for", offset & ~(size_t)7, bytes, maker);
					else if (r.run) snprintf(place.label, sizeof place.label, "run of %zu bytes +0x%zx", r.bytes, in);
					else snprintf(place.label, sizeof place.label, "%s +0x%zx", r.name, in);
					for (size_t k = 0; k < 8 && in + k < r.bytes; k++) place.first[k] = (unsigned char)r.ended[in + k], place.again[k] = (unsigned char)r.at[in + k];
					found = s_places.insert({ key, place }).first;
					found->second.rounds = 0;
				}
				if (found->second.rounds >= 0) found->second.rounds = -found->second.rounds - 1;   // (once a round: below)
			}
		}
	}
	for (auto & place : s_places)
		if (place.second.rounds < 0) place.second.rounds = -place.second.rounds;
	return total;
}

void Report(int rounds) {
	FILE * file = fopen("rollback.txt", "w");
	if (!file) return;
	fprintf(file, "%d rounds; %zu places (of eight bytes) differed between a play and the same play again\n", rounds, s_places.size());
	for (const auto & place : s_places) {
		fprintf(file, "%6d rounds  %s:", place.second.rounds, place.second.label);
		for (int k = 0; k < 8; k++) fprintf(file, " %02X", place.second.first[k]);
		fprintf(file, " ->");
		for (int k = 0; k < 8; k++) fprintf(file, " %02X", place.second.again[k]);
		fprintf(file, "\n");
	}
	fclose(file);
}

void Forget() {
	for (Region & r : s_regions) {
#ifdef _WIN32
		if (r.saved) VirtualFree(r.saved, 0, MEM_RELEASE);
		if (r.ended) VirtualFree(r.ended, 0, MEM_RELEASE);
#else
		if (r.saved) munmap(r.saved, r.bytes ? r.bytes : 1);
		if (r.ended) munmap(r.ended, r.bytes ? r.bytes : 1);
#endif
	}
	s_regions.clear();
}

enum { WAIT, FIRST, AGAIN, DONE };
int s_phase = WAIT, s_tick, s_ticks, s_rounds = 1, s_round;
int s_undrawn;   // the second play: 0 drawn, 1 not drawn, 2 drawn by the game and not by the host
double s_after = -1;
std::vector<unsigned> s_kept;
struct PadCall { int tick, port; LogPad pad; };
std::vector<PadCall> s_pads;
size_t s_padAt;
int s_weakOff, s_padsShort;
double s_playAt;
// over the rounds
double s_saving, s_putting, s_first, s_again, s_worstAgain;
size_t s_pages, s_bytes, s_megabytes, s_differing;
int s_weakRounds, s_differRounds, s_padRounds, s_taken, s_given;

bool Asked() {
	static int asked = -1;
	if (asked < 0) {
		const char * text = getenv("JSRF_TEST_ROLLBACK");
		asked = 0;
		if (text) {
			double seconds = 0;
			int ticks = 0, rounds = 1;
			if (sscanf(text, "%lf,%d,%d", &seconds, &ticks, &rounds) >= 2 && ticks > 0) {
				s_after = seconds, s_ticks = ticks, s_rounds = rounds < 1 ? 1 : rounds;
				s_undrawn = getenv("JSRF_TEST_ROLLBACK_UNDRAWN") ? atoi(getenv("JSRF_TEST_ROLLBACK_UNDRAWN")) : 0;
				asked = 1;
			}
		}
	}
	return asked == 1;
}

void Begin() {
	double from = Now();
	Save();
	s_saving += Now() - from;
	s_megabytes = Total(s_regions) >> 20;
	s_kept.assign(s_ticks + 1, 0);
	s_pads.clear();
	s_phase = FIRST, s_tick = 0, s_playAt = Now();
}

}  // namespace

// For a session that rewinds (host/net.cpp): the game as it is now is kept, in place of what was kept before, and
// the game is put back as it was kept. Both at the same place in a tick.
// JSRF_STATE_DUMP="tick,file": the game's own data as it is after that tick, to compare between two machines of a
// session and name what differs (the bss and data sections, each from its start)
void HostStateDump(unsigned long tick) {
	static const char * dump = getenv("JSRF_STATE_DUMP");
	if (!dump || (unsigned long)atol(dump) != tick || !strchr(dump, ',')) return;
	FILE * f = fopen(strchr(dump, ',') + 1, "wb");
	if (!f) return;
	uint64_t sizes[2] = { (uint64_t)(&s_bss1 - &s_bss0), (uint64_t)(&s_data1 - &s_data0) };
	fwrite(sizes, 1, sizeof sizes, f);
	fwrite(&s_bss0, 1, sizes[0], f);
	fwrite(&s_data0, 1, sizes[1], f);
	fclose(f);
}
void HostStateSave() {
	// (most often what there is to save is where it was the last time: only the pages that changed are saved again)
	std::vector<Region> now;
	Regions(now);
	if (!s_regions.empty() && Same(now, s_regions)) {
		HostStateMark();
		Pages(s_regions, false);
		return;
	}
	Forget();
	Save();
}
size_t HostStateRestore() {
	s_quick = true;
	size_t bytes = 0;
	int taken = 0, given = 0;
	return Restore(&bytes, &taken, &given);
}

// A pad as the game is given it (host/input.cpp): kept in the first play, and the first play's in the second
void HostRollbackPad(int port, LogPad & pad) {
	if (!Asked()) return;
	if (s_phase == FIRST) s_pads.push_back({ s_tick, port, pad });
	else if (s_phase == AGAIN) {
		if (s_padAt < s_pads.size() && s_pads[s_padAt].tick == s_tick && s_pads[s_padAt].port == port) pad = s_pads[s_padAt++].pad;
		else s_padsShort++;
	}
}

// Each tick, before its actions (host/device.cpp's HostSkipDraw): since is the seconds of play so far, below 0 before
// any. 1 when the tick is not to be drawn, 2 when the game is to draw it and the host is not
int HostRollbackTick(unsigned long * ticks, double since) {
	if (!Asked() || s_phase == DONE) return 0;
	if (s_phase == WAIT) {
		if (since < s_after) return 0;
		HostLog("rollback: %d rounds of %d ticks, each played twice%s", s_rounds, s_ticks,
		        s_undrawn == 1 ? ", the second time undrawn" : s_undrawn == 2 ? ", the second time drawn by the game alone" : "");
		Begin();
		return 0;
	}
	// the state after tick s_tick
	s_tick++;
	unsigned parts[4], weak = HostStateHash(parts);
	if (s_phase == FIRST) s_kept[s_tick] = weak;
	else if (weak != s_kept[s_tick]) s_weakOff++;
	if (s_tick < s_ticks) return s_phase == AGAIN ? s_undrawn : 0;
	double played = Now() - s_playAt;
	if (s_phase == FIRST) {
		s_first += played;
		for (Region & r : s_regions) {   // the end of the first play, to tell the second's from
			if (!Readable(r)) continue;   // (let go of since it was saved)
			r.ended = Room(r.bytes);
			if (r.ended) memcpy(r.ended, r.at, r.bytes);
		}
		double from = Now();
		size_t bytes = 0;
		int taken = 0, given = 0;
		s_pages += Restore(&bytes, &taken, &given);
		s_putting += Now() - from;
		s_bytes += bytes, s_taken += taken, s_given += given;
		*ticks -= (unsigned long)s_ticks;
		s_phase = AGAIN, s_tick = 0, s_padAt = 0, s_weakOff = s_padsShort = 0, s_playAt = Now();
		return s_undrawn;
	}
	s_again += played;
	if (played > s_worstAgain) s_worstAgain = played;
	size_t differing = Differences();
	s_differing += differing;
	s_differRounds += differing != 0, s_weakRounds += s_weakOff != 0, s_padRounds += s_padsShort != 0;
	s_round++;
	Forget();
	if (s_round % 100 == 0 || s_round == s_rounds) {
		Report(s_round);
		HostLog("rollback: %d rounds of %d ticks: the players and the game's globals differed in %d of them, any byte of the game in %d (%zu places, "
		        "%.0f bytes a round); a pad was asked for out of turn in %d", s_round, s_ticks, s_weakRounds, s_differRounds, s_places.size(),
		        (double)s_differing / s_round, s_padRounds);
		HostLog("rollback:   %zu MB saved in %.1f ms and put back in %.1f ms (%.0f pages of 16 KB changed, %.0f bytes in them; %d runs taken and %d given "
		        "back in all); the ticks %.2f ms each the first time and %.2f ms the second, %.1f ms for the slowest %d",
		        s_megabytes, s_saving * 1000 / s_round, s_putting * 1000 / s_round, (double)s_pages / s_round, (double)s_bytes / s_round, s_taken, s_given,
		        s_first * 1000 / s_round / s_ticks, s_again * 1000 / s_round / s_ticks, s_worstAgain * 1000, s_ticks);
	}
	if (s_round >= s_rounds) {
		HostLog("rollback: done");
		s_phase = DONE;
		return 0;
	}
	Begin();
	return 0;
}

// ---- the game kept before each tick that may be played again (a race session: host/online.cpp) ---------------------
//
// As a game that rewinds keeps it (GGPO's way): before every tick that is run on a guess, and put back to any of those
// kept, to the first whose guess was wrong. The newest kept is a whole copy of the regions (s_shadow); each one before
// it is the pages that differ between it and the one after it, so that going back is putting those back, newest
// first. A keep looks only at the pages written since the last: those of a region whose writes the system keeps track
// of (watched: Windows' runs, lowmem.cpp) it is asked for (Collect); every other page whole inside a region is kept
// from writes, and the first write to one (HostStateWritten, from the crash handler: host/log.cpp) makes it writable and
// notes it. (Kept from writes, each page a tick wrote was a fault and two calls of the system, a millisecond and more of
// a tick on Windows, whose pages are 4 KB.)
// What is not whole pages (a region's ends, the small ones) is compared at each keep. Regions taken or given back
// between two keeps (another layout: rare, a run of the arena) are kept whole for the one before.
namespace {
size_t s_osPage;
size_t OsPage() {
	if (!s_osPage) {
#ifdef _WIN32
		SYSTEM_INFO info;
		GetSystemInfo(&info);
		s_osPage = info.dwPageSize;
#else
		s_osPage = (size_t)sysconf(_SC_PAGESIZE);
#endif
	}
	return s_osPage;
}
unsigned long s_split;   // the stretches that were more than one allocation
void Writable(char * at, size_t bytes, bool writable) {
#ifdef _WIN32
	// Windows does nothing to a range that goes from one allocation into the next (the arena's runs are side by side)
	// or over a page decommitted since: such a stretch was not kept from writes, which went unseen, nor let be written
	// again as the session ended, and the game's next write there was its end. Each committed stretch of one
	// allocation, then
	DWORD protect = writable ? PAGE_READWRITE : PAGE_READONLY, was;
	if (VirtualProtect(at, bytes, protect, &was)) return;
	s_split++;
	MEMORY_BASIC_INFORMATION m;
	for (char * p = at, * end = at + bytes; p < end && VirtualQuery(p, &m, sizeof m);) {
		char * next = (char *)m.BaseAddress + m.RegionSize, * stop = next < end ? next : end;
		if (m.State == MEM_COMMIT) VirtualProtect(p, (size_t)(stop - p), protect, &was);
		p = stop;
	}
#else
	mprotect(at, bytes, writable ? PROT_READ | PROT_WRITE : PROT_READ);
#endif
}

// The pages kept from writes, sorted, each with its region; and which were written since the last keep. Made anew
// when the regions change: the old is not freed while a session keeps (a thread's fault may be looking at it)
struct Table {
	size_t bytes = 0, count = 0;
	char ** pages = nullptr;
	uint32_t * region = nullptr;
	uint8_t * watched = nullptr;          // the page is a watched region's, never kept from writes
	std::atomic<uint8_t> * written = nullptr;
	size_t * list = nullptr;              // the pages written, by index, in the order they were
	std::atomic<size_t> listed{0};
};
std::atomic<Table *> s_table{nullptr};
std::vector<Table *> s_tables;            // every one made, freed at the session's end
std::atomic_flag s_listing = ATOMIC_FLAG_INIT;   // held to look at the table or change it (a fault's, on any thread)
// (taken again by the thread that has it, as a write of its own to a page kept from writes is noted while it looks:
// a keep's list of patches grew, the block it left was freed, and the freeing wrote the game's own lock of its wide
// blocks, WideFiles.cpp, kept from writes; the fault waited for the keep, which waited for the fault, and the game
// of Windows stopped for good as a race with the story's cans began)
thread_local int t_listing;
struct Listing {
	Listing() {
		if (t_listing++) return;
		while (s_listing.test_and_set(std::memory_order_acquire)) {}
	}
	~Listing() {
		if (!--t_listing) s_listing.clear(std::memory_order_release);
	}
};
bool s_untracked;                         // pages were kept from writes, and are not now
struct Loose { uint32_t region; size_t offset, bytes; };
std::vector<Loose> s_loose;               // what is not whole pages, compared at each keep

struct Patch { uint32_t region; bool page; size_t offset, bytes, at; };   // page: a page kept from writes
struct Kept {
	uint32_t tick;
	// how this one is had from the next kept (none for the newest): its pages put back, or its regions whole
	std::vector<Patch> patches;
	std::vector<char> data;
	std::vector<Region> whole;
};
std::deque<Kept> s_ring;
std::vector<Region> s_shadow;
unsigned long s_ringKeeps, s_ringPages, s_ringWholes;
double s_wholeSeconds, s_collectSeconds;   // (the log's, at the session's end: the keeps of every region whole, and Collect)
size_t s_wholeBytes;

void FreeRegions(std::vector<Region> & regions) {
	for (Region & r : regions) {
#ifdef _WIN32
		if (r.saved) VirtualFree(r.saved, 0, MEM_RELEASE);
#else
		if (r.saved) munmap(r.saved, r.bytes ? r.bytes : 1);
#endif
		r.saved = nullptr;
	}
	regions.clear();
}

// The watched runs of the regions, each once: the base and the whole of each (the system is asked of a run whole, its
// stretches not committed having nothing written)
void WatchedRuns(const std::vector<Region> & regions, std::vector<std::pair<char *, size_t>> & runs) {
	runs.clear();
	for (const Region & r : regions)
		if (r.watched && (runs.empty() || runs.back().first != Base(r))) runs.push_back({ Base(r), Whole(r) });
}
// Each page of the watched runs written since the system was last asked of them, and the system's count of them begun
// again (all of it: the buffer has a place for every page)
template <typename Each> void WrittenPages(const std::vector<std::pair<char *, size_t>> & runs, Each each) {
	static std::vector<void *> written;
	size_t page = OsPage();
	for (const auto & run : runs) {
		ULONG_PTR count = run.second / page;
		if (written.size() < count) written.resize(count);
		ULONG granularity = 0;
		if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, run.first, run.second, written.data(), &count, &granularity))
			HostFatal("rollback: the system said nothing of the writes to a run of %zu bytes (error %lu)", run.second, (unsigned long)GetLastError());
		for (ULONG_PTR i = 0; i < count; i++) each((char *)written[i]);
	}
}
std::vector<std::pair<char *, size_t>> s_watchedRuns;   // of the regions tracked (Track)
// The pages of the watched runs written since the last keep, noted in the table as a write to a page kept from
// writes is (HostStateWritten)
void Collect(Table * t) {
	double from = Now();
	Listing listing;
	WrittenPages(s_watchedRuns, [&](char * page) {
		size_t low = 0, high = t->count;
		while (low < high) {
			size_t middle = (low + high) / 2;
			if (t->pages[middle] < page) low = middle + 1;
			else high = middle;
		}
		if (low < t->count && t->pages[low] == page && !t->written[low].exchange(1)) t->list[t->listed.fetch_add(1)] = low;
	});
	s_collectSeconds += Now() - from;
}

// Every page of the regions that is whole inside one is noted in a new table, and then kept from writes, or the
// system's count of the writes to it begun again
void Track(const std::vector<Region> & regions) {
	size_t page = OsPage();
	std::vector<std::pair<char *, uint32_t>> pages;
	std::vector<std::pair<char *, size_t>> stretches;
	s_loose.clear();
	for (uint32_t r = 0; r < regions.size(); r++) {
		char * at = regions[r].at, * end = at + regions[r].bytes;
		char * first = (char *)(((uintptr_t)at + page - 1) & ~(uintptr_t)(page - 1));
		char * last = (char *)((uintptr_t)end & ~(uintptr_t)(page - 1));
		if (first >= last) {
			if (end > at) s_loose.push_back({ r, 0, regions[r].bytes });
			continue;
		}
		if (first > at) s_loose.push_back({ r, 0, (size_t)(first - at) });
		if (end > last) s_loose.push_back({ r, (size_t)(last - at), (size_t)(end - last) });
		for (char * p = first; p < last; p += page) pages.push_back({ p, r });
		if (!regions[r].watched) stretches.push_back({ first, (size_t)(last - first) });
	}
	std::sort(pages.begin(), pages.end());
	// (in memory of the system's own, which no page kept from writes can be: the fault handler writes to it)
	size_t count = pages.size(), bytes = sizeof(Table) + (count + 1) * (sizeof(char *) + sizeof(uint32_t) + sizeof(size_t) + 2) + 64;
	char * room = Room(bytes);
	if (!room) HostFatal("rollback: no room for the table of %zu pages", count);
	Table * t = new (room) Table;
	t->bytes = bytes;
	t->count = count;
	t->pages = (char **)(room + ((sizeof(Table) + 15) & ~(size_t)15));
	t->list = (size_t *)(t->pages + count + 1);
	t->region = (uint32_t *)(t->list + count + 1);
	t->written = (std::atomic<uint8_t> *)(t->region + count + 1);
	t->watched = (uint8_t *)(t->written + count + 1);
	for (size_t i = 0; i < count; i++)
		t->pages[i] = pages[i].first, t->region[i] = pages[i].second, t->written[i].store(0), t->watched[i] = regions[pages[i].second].watched;
	s_tables.push_back(t);
	{
		Listing listing;
		s_table.store(t);
	}
	for (const auto & stretch : stretches) Writable(stretch.first, stretch.second, false);
	WatchedRuns(regions, s_watchedRuns);
	WrittenPages(s_watchedRuns, [](char *) {});
}
// No page is kept from writes any more
void Untrack() {
	Listing listing;
	Table * t = s_table.exchange(nullptr);
	if (!t) return;
	s_untracked = true;
	size_t page = OsPage();
	for (size_t i = 0; i < t->count;) {   // (in stretches of pages one after another)
		if (t->watched[i]) { i++; continue; }
		size_t j = i + 1;
		while (j < t->count && t->pages[j] == t->pages[j - 1] + page && !t->watched[j]) j++;
		Writable(t->pages[i], (size_t)(t->pages[j - 1] + page - t->pages[i]), true);
		i = j;
	}
	s_watchedRuns.clear();
}

// The pages written since the last keep, each to that (on the game's thread), and kept from writes again: before
// it is looked at, when it is only read (keep: another thread's write to it meanwhile waits for the lock,
// HostStateWritten, and is noted after), or after, when it is written (put back)
template <typename Each> size_t Drain(Table * t, bool reading, Each each) {
	Listing listing;
	size_t listed = t->listed.load(), page = OsPage();
	for (size_t i = 0; i < listed; i++) {
		size_t index = t->list[i];
		t->written[index].store(0);
		bool kept = !t->watched[index];
		if (reading && kept) Writable(t->pages[index], page, false);
		each(index);
		if (!reading && kept) Writable(t->pages[index], page, false);
	}
	// the pages this thread wrote meanwhile (Listing) are noted for the next
	size_t more = t->listed.load();
	for (size_t i = listed; i < more; i++) t->list[i - listed] = t->list[i];
	t->listed.store(more - listed);
	return listed;
}

double s_regionsSeconds;   // (the time keeps took to list the regions)
void Keep(uint32_t tick) {
	std::vector<Region> now;
	double listing = Now();
	Regions(now);
	s_regionsSeconds += Now() - listing;
	Kept * last = s_ring.empty() ? nullptr : &s_ring.back();
	Table * t = s_table.load();
	if (!t || !Same(now, s_shadow)) {   // the first keep, or another layout: every region whole
		double from = Now();
		Untrack();
		if (last) last->whole = std::move(s_shadow);
		else FreeRegions(s_shadow);
		s_shadow = now;
		for (Region & r : s_shadow) {
			r.saved = Room(r.bytes);
			if (!r.saved) HostFatal("rollback: no room to keep %zu bytes", r.bytes);
			memcpy(r.saved, r.at, r.bytes);
		}
		Track(s_shadow);
		s_ringWholes++;
		s_wholeSeconds += Now() - from;
		s_wholeBytes += Total(s_shadow);
	} else {
		Collect(t);
		auto patch = [&](uint32_t r, bool page, size_t offset, size_t bytes) {
			Region & region = s_shadow[r];
			if (!memcmp(region.at + offset, region.saved + offset, bytes)) return;
			if (last) {
				last->patches.push_back({ r, page, offset, bytes, last->data.size() });
				last->data.insert(last->data.end(), region.saved + offset, region.saved + offset + bytes);
			}
			memcpy(region.saved + offset, region.at + offset, bytes);
		};
		size_t page = OsPage();
		s_ringPages += Drain(t, true, [&](size_t index) {
			uint32_t r = t->region[index];
			patch(r, true, (size_t)(t->pages[index] - s_shadow[r].at), page);
		});
		for (const Loose & l : s_loose) patch(l.region, false, l.offset, l.bytes);
	}
	s_ring.push_back({ tick, {}, {}, {} });
	HostStateMarkPush();
	s_ringKeeps++;
}

bool BackTo(uint32_t tick) {
	size_t j = 0;
	while (j < s_ring.size() && s_ring[j].tick != tick) j++;
	if (j == s_ring.size()) return false;
	size_t page = OsPage();
	// back to the newest keep: what was written since, as it was then (or every region, when they changed since)
	std::vector<Region> now;
	Regions(now);
	Table * t = s_table.load();
	if (!t || !Same(now, s_shadow)) {
		Untrack();
		size_t bytes = 0;
		int taken = 0, given = 0;
		RestoreRegions(s_shadow, &bytes, &taken, &given);
		Track(s_shadow);
	} else {
		Collect(t);
		Drain(t, false, [&](size_t index) {
			const Region & region = s_shadow[t->region[index]];
			memcpy(t->pages[index], region.saved + (t->pages[index] - region.at), page);
		});
		for (const Loose & l : s_loose) {
			const Region & region = s_shadow[l.region];
			if (memcmp(region.at + l.offset, region.saved + l.offset, l.bytes)) memcpy(region.at + l.offset, region.saved + l.offset, l.bytes);
		}
	}
	// back through the keeps, the newest first
	for (size_t i = s_ring.size() - 1; i-- > j;) {
		Kept & k = s_ring[i];
		if (!k.whole.empty()) {
			Untrack();
			FreeRegions(s_shadow);
			s_shadow = std::move(k.whole);
			size_t bytes = 0;
			int taken = 0, given = 0;
			RestoreRegions(s_shadow, &bytes, &taken, &given);
			Track(s_shadow);
			continue;
		}
		for (const Patch & p : k.patches) {
			Region & region = s_shadow[p.region];
			memcpy(region.saved + p.offset, k.data.data() + p.at, p.bytes);
			bool kept = p.page && !region.watched;
			if (kept) Writable(region.at + p.offset, p.bytes, true);
			memcpy(region.at + p.offset, k.data.data() + p.at, p.bytes);
			if (kept) Writable(region.at + p.offset, p.bytes, false);
		}
	}
	// (what was put back is as kept: the system's count of the writes is begun again)
	WrittenPages(s_watchedRuns, [](char *) {});
	s_ring.erase(s_ring.begin() + (long)j + 1, s_ring.end());
	s_ring[j].patches.clear(), s_ring[j].data.clear();
	FreeRegions(s_ring[j].whole);
	HostStateBlocksBack();
	HostStateMarkBack((int)j);
	return true;
}

void ForgetBefore(uint32_t tick) {
	int dropped = 0;
	while (!s_ring.empty() && s_ring.front().tick < tick) {
		FreeRegions(s_ring.front().whole);
		s_ring.pop_front();
		dropped++;
	}
	if (dropped) HostStateMarkForget(dropped);
}

void RingEnd() {
	Untrack();
	for (Kept & k : s_ring) FreeRegions(k.whole);
	s_ring.clear();
	FreeRegions(s_shadow);
	s_loose.clear();
	HostStateMarkEnd();
	Listing listing;
	for (Table * t : s_tables) {
		size_t bytes = t->bytes;
		t->~Table();
#ifdef _WIN32
		VirtualFree(t, 0, MEM_RELEASE);
		(void)bytes;
#else
		munmap(t, bytes);
#endif
	}
	s_tables.clear();
}
}   // namespace

// A write to a page kept from writes (the crash handlers': host/log.cpp, on any thread): it is let be written and
// noted. False: the address is in no such page
bool HostStateWritten(void * address) {
	if (!s_osPage) return false;   // (no page was ever kept from writes)
	char * page = (char *)((uintptr_t)address & ~(uintptr_t)(s_osPage - 1));
	{
		Listing listing;
		Table * t = s_table.load();
		size_t low = 0, high = t ? t->count : 0;
		while (low < high) {
			size_t middle = (low + high) / 2;
			if (t->pages[middle] < page) low = middle + 1;
			else high = middle;
		}
		if (t && low < t->count && t->pages[low] == page) {
			if (!t->written[low].exchange(1)) t->list[t->listed.fetch_add(1)] = low;
			Writable(page, s_osPage, true);
			return true;
		}
	}
	// a page that was kept from writes when it was written may have been let be written since, before this thread
	// came here (the session over, or its regions changed): the write is tried again, once
	static thread_local char * again;
	if (s_untracked && again != page) {
		again = page;
		return true;
	}
	again = nullptr;
	return false;
}
// Pages that the system has made anew (a run given back, posix/memory.cpp; committed again, lowmem.cpp) are noted as
// written: they may be writable now without a fault
void HostStateWriting(void * at, size_t bytes) {
	if (!s_table.load() || !bytes) return;
	char * first = (char *)((uintptr_t)at & ~(uintptr_t)(s_osPage - 1));
	for (char * p = first; p < (char *)at + bytes; p += s_osPage) HostStateWritten(p);
}

// For a race session (host/online.cpp): the game as it is before a tick is kept (after the last kept: a tick later
// than it), the game is put back to as it was before a tick kept (false: none was), and what was kept before a tick
// is let go of; and at the session's end every page is let be written again
void HostStateKeep(uint32_t tick) { Keep(tick); }
bool HostStateBackTo(uint32_t tick) { return BackTo(tick); }
void HostStateForgetBefore(uint32_t tick) { ForgetBefore(tick); }
void HostStateEnd() {
	RingEnd();
	if (s_ringKeeps) HostLog("rollback: %lu keeps, %.1f pages of %zu KB written in each, %lu of every region whole (%.1f ms and %.1f MB each); %.3f ms a keep "
	                         "asking the system of the writes; %lu stretches kept from writes or let be written were more than one allocation", s_ringKeeps,
	                         (double)s_ringPages / s_ringKeeps, OsPage() / 1024, s_ringWholes, s_ringWholes ? s_wholeSeconds * 1000 / s_ringWholes : 0.0,
	                         s_ringWholes ? s_wholeBytes / 1048576.0 / s_ringWholes : 0.0, s_collectSeconds * 1000 / s_ringKeeps, s_split);
	s_ringKeeps = s_ringPages = s_ringWholes = s_split = 0;
	s_wholeSeconds = s_collectSeconds = s_regionsSeconds = 0, s_wholeBytes = 0;
}
size_t HostStateKeptCount() { return s_ring.size(); }
// What the keeps took so far, in seconds: listing the regions, asking the system of the writes, and keeping every region
// whole (and how many times); for host/online.cpp's log
void HostStateKeepCosts(double * listing, double * asking, double * wholes, unsigned long * whole) {
	*listing = s_regionsSeconds, *asking = s_collectSeconds, *wholes = s_wholeSeconds, *whole = s_ringWholes;
}
