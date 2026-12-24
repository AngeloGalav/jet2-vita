// What the game asks of the device in a frame, done in order by a thread of its own (host/device.cpp; not with JSRF_DRAWTHREAD=0).
// The game's thread puts each call here, a function with what it was given copied, and goes on with the next object; the
// thread does them on the third core. Wait gives back only when all is done, and then the device's state is the caller's
// to touch until it puts another. One thread puts; any may wait.
#pragma once
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <malloc.h>
#include <stdint.h>
#include <string.h>

#include <atomic>
#include <type_traits>

void HostProfileThread(void * entry);   // prof_vita.cpp

class DrawQueue {
public:
	static constexpr uint32_t RING = 2 << 20, MOST = 256 << 10;   // (a frame of the city is some 400 KB; the largest call it takes)
	uint32_t waited = 0, busy = 0;   // microseconds: the callers', and the thread's work (read after a Wait)

	// The thread, made at the first call; false if it could not be
	bool Start() {
		if (thread > 0) return true;
		if (thread < 0) return false;
		if (!ring) ring = (uint8_t *)memalign(64, RING);
		work = sceKernelCreateSema("jsrf draws work", 0, 0, 1, nullptr);
		room = sceKernelCreateSema("jsrf draws done", 0, 0, 1, nullptr);
		thread = ring && work > 0 && room > 0 ? sceKernelCreateThread("jsrf draws", Main, sceKernelGetThreadCurrentPriority(), 1 << 20, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr) : -1;
		DrawQueue * queue = this;
		if (thread > 0 && sceKernelStartThread(thread, sizeof queue, &queue) < 0) thread = -1;
		return thread > 0;
	}

	// call(extra) is run by the thread, extra being its copy of the bytes given
	template <class F> void Put(const F & call, const void * extra = nullptr, uint32_t bytes = 0) {
		static_assert(std::is_trivially_copyable_v<F> && alignof(F) <= 16);
		const uint32_t size = HEAD + Up(sizeof(F)) + Up(bytes), place = mine % RING;
		const uint32_t skip = place + size > RING ? RING - place : 0;
		Until(mine + skip + size - RING);
		if (skip) *(Head *)(ring + place) = { nullptr, skip };
		uint8_t * at = ring + (skip ? 0 : place);
		*(Head *)at = { [](const uint8_t * p) { (*(const F *)p)(p + Up(sizeof(F))); }, size };
		memcpy(at + HEAD, &call, sizeof call);
		if (bytes) memcpy(at + HEAD + Up(sizeof(F)), extra, bytes);
		mine += skip + size;
		if (++unsaid >= 24) Tell();   // (told of some at a time: it is a barrier, and mostly the thread has enough to do)
	}

	void Wait() { Until(mine); }
	// The same from another thread than the one that puts: until what it was told of so far is done
	void WaitElsewhere() {
		for (const uint32_t to = written.load(); int32_t(read.load() - to) < 0;) sceKernelDelayThread(200);
	}
	// Whether this is the queue's own thread: asked at every call of the device's, so by the register that has the
	// thread's own memory, and not of the system
	bool Mine() const { return Self() == self; }

private:
	struct Head { void (*run)(const uint8_t *); uint32_t size; };
	static constexpr uint32_t Up(uint32_t n) { return (n + 15) & ~15u; }
	static constexpr uint32_t HEAD = 16;
	static uintptr_t Self() {
#ifdef __arm__
		uintptr_t own;
		__asm__("mrc p15, 0, %0, c13, c0, 3" : "=r"(own));
		return own;
#else
		static thread_local char own;
		return (uintptr_t)&own;
#endif
	}
	std::atomic<uintptr_t> self{ 0 };
	SceUID thread = 0, work = 0, room = 0;
	uint8_t * ring = nullptr;
	// (each side's own in lines of the cache of their own: gpu_thread.cpp)
	alignas(64) std::atomic<uint32_t> written{ 0 };
	alignas(64) std::atomic<uint32_t> read{ 0 };
	alignas(64) std::atomic<bool> idle{ false }, wanting{ false };
	std::atomic<uint32_t> wantedAt{ 0 };
	alignas(64) uint32_t mine = 0, gone = 0, unsaid = 0;

	void Tell() {
		unsaid = 0;
		written.store(mine);
		if (idle.load() && idle.exchange(false)) sceKernelSignalSema(work, 1);
	}

	void Until(uint32_t position) {
		auto done = [&] { return int32_t((gone = read.load()) - position) >= 0; };
		if (int32_t(gone - position) >= 0 || done()) return;
		Tell();
		const uint32_t from = sceKernelGetProcessTimeLow();
		// (mostly it is a moment: no longer than going to sleep and being woken takes)
		while (sceKernelGetProcessTimeLow() - from < 40) if (done()) { waited += sceKernelGetProcessTimeLow() - from; return; }
		wantedAt = position;
		while (true) {
			wanting = true;
			if (done()) break;
			SceUInt most = 5000;
			sceKernelWaitSema(room, 1, &most);
		}
		wanting = false;
		waited += sceKernelGetProcessTimeLow() - from;
	}

	static int Main(SceSize, void * argument) {
		HostProfileThread((void *)&Main);
		(*(DrawQueue **)argument)->Run();
		return 0;
	}
	void Done(uint32_t at) {
		read.store(at);
		if (wanting.load() && int32_t(at - wantedAt.load()) >= 0 && wanting.exchange(false)) sceKernelSignalSema(room, 1);
	}
	void Run() {
		self = Self();
		uint32_t at = 0;
		while (true) {
			const uint32_t to = written.load();
			if (at == to) {
				const uint32_t from = sceKernelGetProcessTimeLow();
				while (written.load() == at && sceKernelGetProcessTimeLow() - from < 60) {}
				if (written.load() != at) continue;
				idle = true;
				if (at == written.load()) {
					SceUInt most = 5000;
					sceKernelWaitSema(work, 1, &most);
				}
				idle = false;
				continue;
			}
			const uint32_t from = sceKernelGetProcessTimeLow();
			for (int some = 0; at != to;) {
				const Head & h = *(const Head *)(ring + at % RING);
				const uint32_t size = h.size;
				if (h.run) h.run((const uint8_t *)&h + HEAD);
				at += size;
				if (++some % 16 == 0 && at != to) Done(at);
			}
			busy += sceKernelGetProcessTimeLow() - from;
			Done(at);
		}
	}
};
