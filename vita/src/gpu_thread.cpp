// The renderer (gpu_vita.cpp) on a thread and a core of its own. The game's thread writes what it asks of the graphics
// into a ring, with a copy of whatever its next draw will write over (constants, vertices sent with the draw), and goes
// on with its frame; this thread reads the ring and does the asking. Order is kept, so nothing else has to be: a
// texture let go is let go after the draws that use it.
//
// Only what gives something back waits for the ring to be empty: a picture read (screenshots). Textures and geometry are
// handles whose GL half is made when their turn comes (Vita::Fill). The game is at most one picture ahead.
//
// JSRF_ONETHREAD=1 (a test): all of it on the game's thread, as it was.
#include "gpu_thread.h"

#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <atomic>

#include "host.h"

void HostProfileThread(void * entry);                        // prof_vita.cpp
extern "C" int HostCurrentDrawAction(void ** vtable);        // src/JSRF/Event/HostGlue.cpp

volatile float g_hostGpuBusy;   // seconds a frame, about: device.cpp keeps to thirty pictures a second by it

namespace gpu {
namespace {

enum Op : uint32_t { OP_WRAP, OP_NONE, OP_DRAW, OP_TEXTURE, OP_GEOMETRY, OP_RELEASE_TEXTURE, OP_RELEASE_GEOMETRY, OP_CLEAR_COLOUR,
                     OP_CLEAR_DEPTH, OP_COPY, OP_END, OP_PRESENT, OP_VSYNC, OP_READ };

struct Head { Op op; uint32_t size; };   // size: with this, to the next one
struct DrawCommand { Draw draw; void * owner; };
struct TextureCommand { Texture * texture; TextureDesc desc; SubData * data; };   // data: one malloc, levels and all; or null
struct GeometryCommand { Geometry * geometry; float * vertices; UINT stride, vertexCount; uint32_t * indices; UINT indexCount; };
struct ClearCommand { Texture * target; float rgba[4]; bool all, depth, stencil; float z; uint8_t s; UINT count; };   // then the rectangles
struct PairCommand { Texture * to, * from; };
struct EndCommand { Texture * back; UINT width, height; };
struct ReadCommand { Texture * texture; std::vector<uint8_t> * pixels; UINT * width, * height; bool * ok; };

constexpr uint32_t Up(uint32_t bytes) { return (bytes + 15) & ~15u; }   // (NEON loads like it)

class Threaded : public Device {
public:
	Threaded(Renderer * (*make)()) : make(make) {
		ring = (uint8_t *)memalign(64, RING);
		work = sceKernelCreateSema("jsrf gpu work", 0, 0, 1, nullptr);
		room = sceKernelCreateSema("jsrf gpu room", 0, 0, 1, nullptr);
		// (the game's own priority: on the three cores the two are seldom in each other's way)
		SceUID id = sceKernelCreateThread("jsrf gpu", Main, sceKernelGetThreadCurrentPriority(), 1 << 20, 0, 0, nullptr);   // (Sony's compiler is run on it)
		Threaded * self = this;
		if (id < 0 || sceKernelStartThread(id, sizeof self, &self) < 0) HostLog("no thread for the graphics: %08x", id);
		Put(OP_NONE, 0);
		Drain();   // (the renderer is made)
	}

	const char * Name() override { return "vitaGL"; }

	Texture * CreateTexture(const TextureDesc & d, const SubData * initial) override {
		TextureCommand c = { inner->NewTexture(d), d, nullptr };
		size_t bytes = 0;
		if (initial) {
			UINT levels = d.generateMips ? 1 : d.levels, count = levels * (d.kind == KIND_CUBE ? 6 : 1);
			auto size = [&](UINT i) {
				UINT level = i % levels, h = std::max(d.height >> level, 1u), z = d.kind == KIND_3D ? std::max(d.depth >> level, 1u) : 1;
				bool blocks = d.format >= FORMAT_BC1 && d.format <= FORMAT_BC3;
				return !initial[i].data ? 0 : size_t(initial[i].rowPitch) * (blocks ? (h + 3) / 4 : h) + size_t(initial[i].slicePitch) * (z - 1);
			};
			size_t table = Up(count * sizeof(SubData));
			for (UINT i = 0; i < count; i++) bytes += size(i);
			c.data = (SubData *)malloc(table + bytes);
			if (!c.data) {   // (no memory for a copy: made while the game waits, from the game's own)
				c.data = const_cast<SubData *>(initial);
				Drain();
				direct = true;
				Put(OP_TEXTURE, c);
				Drain();
				direct = false;
				return c.texture;
			}
			uint8_t * to = (uint8_t *)c.data + table;
			for (UINT i = 0; i < count; i++) {
				c.data[i] = initial[i];
				if (!initial[i].data) continue;
				memcpy(to, initial[i].data, size(i));
				c.data[i].data = to;
				to += size(i);
			}
		}
		Put(OP_TEXTURE, c);
		// (a stage's textures all at once would otherwise be in memory twice)
		if ((copied += bytes) > 4 << 20) Drain();
		return c.texture;
	}

	Geometry * CreateGeometry(const float * vertices, UINT stride, UINT vertexCount, const uint32_t * indices, UINT indexCount) override {
		size_t first = size_t(stride) * vertexCount;
		float * copy = (float *)malloc(first + size_t(indexCount) * 4);
		if (!copy) return nullptr;
		memcpy(copy, vertices, first);
		memcpy((uint8_t *)copy + first, indices, size_t(indexCount) * 4);
		GeometryCommand c = { inner->NewGeometry(stride, vertexCount, indexCount), copy, stride, vertexCount, (uint32_t *)((uint8_t *)copy + first), indexCount };
		Put(OP_GEOMETRY, c);
		return c.geometry;
	}

	void Release(Texture * t) override { if (t) Put(OP_RELEASE_TEXTURE, t); }
	void Release(Geometry * g) override { if (g) Put(OP_RELEASE_GEOMETRY, g); }

	void ClearColour(Texture * target, const float rgba[4], const RECT * rects, UINT count) override {
		if (!rects) count = 0;
		ClearCommand c = {};
		c.target = target, c.all = !rects, c.count = count;
		memcpy(c.rgba, rgba, sizeof c.rgba);
		uint8_t * at = Begin(OP_CLEAR_COLOUR, Up(sizeof c) + count * sizeof(RECT));
		memcpy(at, &c, sizeof c);
		if (count) memcpy(at + Up(sizeof c), rects, count * sizeof(RECT));
		End();
	}
	void ClearDepth(Texture * target, bool depth, bool stencil, float z, uint8_t s) override {
		ClearCommand c = {};
		c.target = target, c.depth = depth, c.stencil = stencil, c.z = z, c.s = s;
		Put(OP_CLEAR_DEPTH, c);
	}
	void Copy(Texture * to, Texture * from) override { Put(OP_COPY, PairCommand{ to, from }); }

	bool Read(Texture * texture, std::vector<uint8_t> & pixels, UINT & width, UINT & height) override {
		bool ok = false;
		Put(OP_READ, ReadCommand{ texture, &pixels, &width, &height, &ok });
		Drain();
		return ok;
	}

	// (nothing of GL's in either: vitaGL compiles when a pair is linked, which is at its first draw)
	Shader * CreateShader(Stage stage, const std::string & source, uint16_t attributes) override { return inner->CreateShader(stage, source, attributes); }
	bool ShaderCached(Stage stage, const std::string & source) override { return inner->ShaderCached(stage, source); }

	void Submit(const Draw & r) override {
		// (the pixel's constants, mostly the last draw's, are then not sent again: comparing them is in the cache, the ring
		// is not. The vertices' are nearly always others, and comparing them cost more than it saved.)
		uint32_t vertex = Up(r.vertexConstantBytes);
		uint32_t pixel = sentPixel.Same(r.pixelConstants, r.pixelConstantBytes) ? 0 : Up(r.pixelConstantBytes);
		uint32_t vertices = r.geometry || !r.vertices ? 0 : Up(r.vertexCount * r.stride), indices = r.geometry ? 0 : Up(r.indexCount * 4);
		uint8_t * at = Begin(OP_DRAW, Up(sizeof(DrawCommand)) + vertex + pixel + vertices + indices);
		DrawCommand & c = *(DrawCommand *)at;
		c.draw = r;
		c.owner = nullptr;
		static const bool owners = getenv("JSRF_DRAWCOST") != nullptr;
		if (owners) HostCurrentDrawAction(&c.owner);
		at += Up(sizeof(DrawCommand));
		auto keep = [&](const void * from, uint32_t bytes, uint32_t room) -> const void * {
			if (!room) return nullptr;
			void * to = at;
			sceClibMemcpy(to, from, bytes);
			at += room;
			return to;
		};
		c.draw.vertexConstants = keep(r.vertexConstants, r.vertexConstantBytes, vertex);
		c.draw.pixelConstants = keep(r.pixelConstants, r.pixelConstantBytes, pixel);
		c.draw.vertices = (const float *)keep(r.vertices, r.vertexCount * r.stride, vertices);
		c.draw.indices = (const uint32_t *)keep(r.indices, r.indexCount * 4, indices);
		End();
	}

	UINT Samples(UINT) override { return 1; }
	float Seen() override { return inner->Seen(); }
	void EndFrame(Texture * back, UINT width, UINT height) override { Put(OP_END, EndCommand{ back, width, height }); }
	void Present() override {
		// one picture ahead and no more: what the player does is seen that much later
		WaitFor(shown);
		asked++;
		Put(OP_PRESENT, 0);
		Wake();
		shown = mine;
		static const bool said = getenv("JSRF_PROFILE") != nullptr;
		static uint64_t from;
		uint64_t now = sceKernelGetProcessTimeWide();
		if (said && now - from > 5000000) {
			uint32_t frames = asked - saidAt, busyNow = busy.load(), swapNow = swapping.load();
			if (from && frames) HostLog("profile: the graphics thread: %.1f ms a frame, and %.1f at the swap; the game waited for it %.1f",
				(busyNow - saidBusy) / 1e3 / frames, (swapNow - saidSwap) / 1e3 / frames, waited / 1e3 / frames);
			from = now, saidAt = asked, saidBusy = busyNow, saidSwap = swapNow, waited = 0;
		}
	}
	void SetVSync(bool on) override { Put(OP_VSYNC, on); }
	void Resize(UINT, UINT) override {}

private:
	// (a frame of the title's 640 draws is some 3 MB, most of it the vertices sent with the draws)
	static constexpr uint32_t RING = 4 << 20;
	Renderer * (*make)();
	Renderer * inner = nullptr;
	uint8_t * ring;
	// The constants of the last draw, as this side sent them and as the other has them
	struct Constants {
		alignas(64) uint32_t words[1024];
		uint32_t bytes = 0;
		bool Same(const void * from, uint32_t size) {
			if (!size || size > sizeof words || size % 4) { bytes = 0; return false; }
			const uint32_t * p = (const uint32_t *)from;
			uint32_t n = size / 4, i = 0;
			if (size == bytes) while (i < n && words[i] == p[i]) i++;
			if (size == bytes && i == n) return true;
			sceClibMemcpy(words + i, p + i, (n - i) * 4);
			bytes = size;
			return false;
		}
		const void * Take(const void * from, uint32_t size) {
			if (!from) return words;
			if (size <= sizeof words) sceClibMemcpy(words, from, size);
			return from;
		}
	} sentPixel, hasPixel;
	// how many bytes were ever written and read (they run over together: only their difference is looked at)
	// (What the two threads tell each other has lines of the cache of its own, one a side. Beside what one side alone
	// uses, every command read took that from the other core, several times a draw.)
	alignas(64) std::atomic<uint32_t> written{ 0 };
	alignas(64) std::atomic<uint32_t> read{ 0 };
	alignas(64) uint32_t mine = 0;   // as far as this side has written, told (written) for some commands at a time: Wake
	uint32_t gone = 0;   // as far as that thread was last seen to have read: looked at again only when that is not enough
	alignas(64) std::atomic<bool> idle{ false }, wanting{ false };   // that thread waits for work; the game waits for it, to read to:
	std::atomic<uint32_t> wantedAt{ 0 };
	std::atomic<uint32_t> busy{ 0 }, swapping{ 0 };
	alignas(64) uint32_t opened = 0, shown = 0 /* where the last picture's commands end */, asked = 0, saidAt = 0, saidBusy = 0, saidSwap = 0;
	uint64_t waited = 0;
	size_t copied = 0;
	bool direct = false;   // the texture being made is the game's memory, not a copy to free
	SceUID work, room;

	// Until the other thread has read as far as this
	void WaitFor(uint32_t position) {
		if (int32_t(gone - position) >= 0) return;
		auto done = [&] { return int32_t((gone = read.load()) - position) >= 0; };
		if (done()) return;
		Wake();
		uint64_t from = sceKernelGetProcessTimeWide();
		wantedAt = position;
		while (true) {
			wanting = true;
			if (done()) break;
			SceUInt most = 5000;
			sceKernelWaitSema(room, 1, &most);
		}
		wanting = false;
		waited += sceKernelGetProcessTimeWide() - from;
	}
	void Drain() {
		WaitFor(mine);
		copied = 0;
	}

	uint8_t * Begin(Op op, uint32_t bytes) {
		uint32_t size = Up(sizeof(Head)) + Up(bytes), at = mine, place = at % RING;
		if (size > RING / 2) {   // (never seen: said, so that it would be)
			HostLog("a graphics command of %u bytes is more than the ring takes", bytes);
			abort();
		}
		uint32_t skip = place + size > RING ? RING - place : 0;
		WaitFor(at + skip + size - RING);
		if (skip) {
			*(Head *)(ring + place) = { OP_WRAP, skip };
			place = 0;
		}
		*(Head *)(ring + place) = { op, size };
		opened = at + skip + size;
		return ring + place + Up(sizeof(Head));
	}
	void End() {
		mine = opened;
		if (++unsaid >= 16) Wake();
	}
	// (that thread is often done before the next draw comes, and sleeps: waking it is a call of the system's and longer
	// than the draw's own copying, so it is woken for some draws at a time, and at what ends a frame or is waited for)
	// (telling it how far to read is a barrier too, which waits until all that was just written is out of this core)
	uint32_t unsaid = 0;
	void Wake() {
		unsaid = 0;
		written.store(mine);
		if (idle.exchange(false)) sceKernelSignalSema(work, 1);
	}
	template <class T> void Put(Op op, const T & command) {
		memcpy(Begin(op, sizeof command), &command, sizeof command);
		End();
	}

	static int Main(SceSize, void * argument) {
		(*(Threaded **)argument)->Run();
		return 0;
	}
	void Run() {
		HostProfileThread((void *)&Main);
		inner = make();   // (its GL state is this thread's from the first call)
		uint32_t at = 0, before = 0;
		uint64_t from = sceKernelGetProcessTimeWide();
		while (true) {
			if (at == written.load(std::memory_order_acquire)) {
				busy += uint32_t(sceKernelGetProcessTimeWide() - from);
				idle = true;
				if (at == written.load()) {
					SceUInt most = 5000;
					sceKernelWaitSema(work, 1, &most);
				}
				idle = false;
				from = sceKernelGetProcessTimeWide();
				continue;
			}
			const Head & h = *(const Head *)(ring + at % RING);
			uint32_t size = h.size;
			if (h.op == OP_PRESENT) {
				uint64_t swap = sceKernelGetProcessTimeWide();
				inner->Present();
				uint64_t now = sceKernelGetProcessTimeWide();
				swapping += uint32_t(now - swap);   // (waiting for the screen or the chip is not work)
				busy += uint32_t(swap - from);
				from = now;
				uint32_t total = busy.load();
				if (total - before < 200000) g_hostGpuBusy = g_hostGpuBusy + ((total - before) * 1e-6f - g_hostGpuBusy) * 0.05f;
				before = total;
			} else if (h.op != OP_WRAP) Do(h.op, (uint8_t *)&h + Up(sizeof(Head)));
			at += size;
			read.store(at);
			if (wanting.load() && int32_t(at - wantedAt.load()) >= 0 && wanting.exchange(false)) sceKernelSignalSema(room, 1);
		}
	}

	void Do(Op op, uint8_t * at) {
		switch (op) {
		case OP_DRAW: {
			DrawCommand & c = *(DrawCommand *)at;
			inner->owner = c.owner;
			c.draw.pixelConstants = hasPixel.Take(c.draw.pixelConstants, c.draw.pixelConstantBytes);
			inner->Submit(c.draw);
			break;
		}
		case OP_TEXTURE: {
			TextureCommand & c = *(TextureCommand *)at;
			inner->Fill(c.texture, c.desc, c.data);
			if (c.data && !direct) free(c.data);
			break;
		}
		case OP_GEOMETRY: {
			GeometryCommand & c = *(GeometryCommand *)at;
			inner->Fill(c.geometry, c.vertices, c.indices);
			free(c.vertices);
			break;
		}
		case OP_RELEASE_TEXTURE: inner->Release(*(Texture **)at); break;
		case OP_RELEASE_GEOMETRY: inner->Release(*(Geometry **)at); break;
		case OP_CLEAR_COLOUR: {
			ClearCommand & c = *(ClearCommand *)at;
			inner->ClearColour(c.target, c.rgba, c.all ? nullptr : (const RECT *)(at + Up(sizeof c)), c.count);
			break;
		}
		case OP_CLEAR_DEPTH: {
			ClearCommand & c = *(ClearCommand *)at;
			inner->ClearDepth(c.target, c.depth, c.stencil, c.z, c.s);
			break;
		}
		case OP_COPY: inner->Copy(((PairCommand *)at)->to, ((PairCommand *)at)->from); break;
		case OP_END: inner->EndFrame(((EndCommand *)at)->back, ((EndCommand *)at)->width, ((EndCommand *)at)->height); break;
		case OP_VSYNC: inner->SetVSync(*(bool *)at); break;
		case OP_READ: {
			ReadCommand & c = *(ReadCommand *)at;
			*c.ok = inner->Read(c.texture, *c.pixels, *c.width, *c.height);
			break;
		}
		default: break;
		}
	}
};

}  // namespace

Device * OnAThread(Renderer * (*make)()) {
	static Threaded device(make);
	return &device;
}

}  // namespace gpu
