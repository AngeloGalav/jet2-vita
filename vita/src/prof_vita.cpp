// JSRF_PROFILE=seconds (a test): where the processors' time went, in the log every so many seconds. The game runs its
// objects (CActBase's descendants, each with an Exec called every tick and a draw list called every frame) from one
// loop, and these are timed by their class, each without what it called of the others; and the time of each thread.
// A class is given as its vtable's address, where the program was loaded: vita/profile.py says whose it is.
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <algorithm>
#include <stdint.h>
#include <stdlib.h>
#include <vector>

void HostLog(const char * format, ...);

namespace {
struct Kind { uintptr_t of; bool draw; uint64_t us; unsigned times; };
struct Open { Kind * kind; uint64_t from, inner; };
struct Named { SceUID id; uintptr_t entry; uint64_t before; };
Kind s_kinds[512];
Open s_open[32];
int s_depth;
SceUID s_game;
Named s_threads[32];
volatile int s_threadCount;
double s_every = getenv("JSRF_PROFILE") ? atof(getenv("JSRF_PROFILE")) : 0;

Kind * KindOf(uintptr_t of, bool draw) {
	for (unsigned i = (of >> 2) * 31 + draw;; i++) {
		Kind & k = s_kinds[i & 511];
		if (!k.of) k.of = of, k.draw = draw;
		if (k.of == of && k.draw == draw) return &k;
	}
}
}

// A thread tells of itself as it starts
void HostProfileThread(void * entry) {
	int at = __sync_fetch_and_add(&s_threadCount, 1);
	if (at < 32) s_threads[at] = { sceKernelGetThreadId(), (uintptr_t)entry, 0 };
}

extern "C" void HostProfileEnter(void * object, int draw) {
	if (s_every <= 0 || s_depth >= 32) return;
	if (!s_game) s_game = sceKernelGetThreadId();
	if (sceKernelGetThreadId() != s_game) return;
	s_open[s_depth++] = { KindOf(*(uintptr_t *)object, draw), sceKernelGetProcessTimeWide(), 0 };
}

extern "C" void HostProfileLeave(void) {
	if (!s_depth || sceKernelGetThreadId() != s_game) return;
	Open & o = s_open[--s_depth];
	uint64_t took = sceKernelGetProcessTimeWide() - o.from;
	o.kind->us += took - std::min(took, o.inner);
	o.kind->times++;
	if (s_depth) s_open[s_depth - 1].inner += took;
}

// Once a frame, from Present
void HostProfileFrame() {
	if (s_every <= 0) return;
	static uint64_t from;
	static unsigned frames;
	uint64_t now = sceKernelGetProcessTimeWide();
	frames++;
	if (!from) from = now, frames = 0;
	if (now - from < s_every * 1e6) return;
	std::vector<Kind> all;
	uint64_t run = 0, drawn = 0;
	for (Kind & k : s_kinds) if (k.times) {
		all.push_back(k);
		(k.draw ? drawn : run) += k.us;
		k.us = k.times = 0;
	}
	std::sort(all.begin(), all.end(), [](const Kind & a, const Kind & b) { return a.us > b.us; });
	HostLog("profile: HostProfileFrame() is at %08x", (unsigned)(uintptr_t)&HostProfileFrame & ~1u);
	HostLog("profile: %u frames in %.1f s; a frame: objects' logic %.2f ms, objects' draws %.2f ms", frames, (now - from) / 1e6, run / 1e3 / frames, drawn / 1e3 / frames);
	for (size_t i = 0; i < all.size() && i < 24; i++)
		HostLog("profile: %s %08x %.2f ms a frame, %.1f calls", all[i].draw ? "draw " : "logic", (unsigned)all[i].of, all[i].us / 1e3 / frames, (double)all[i].times / frames);
	for (int i = 0; i < s_threadCount && i < 32; i++) {
		SceKernelThreadInfo info = {};
		info.size = sizeof info;
		if (sceKernelGetThreadInfo(s_threads[i].id, &info) < 0) continue;
		uint64_t ran = info.runClocks;
		HostLog("profile: thread %08x %.1f%% of a core, priority %d, core %d", (unsigned)s_threads[i].entry, (ran - s_threads[i].before) * 100.0 / (now - from), info.currentPriority, info.currentCpuId);
		s_threads[i].before = ran;
	}
	from = now, frames = 0;
}
