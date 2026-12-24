// The window and the system's messages, on the Vita: there is one screen, 960 by 544, and no keyboard or mouse —
// the pads (pads_vita.cpp) are the game's whole input. vitaGL owns the screen; the game's window calls are answers
// about it, mostly fixed ones.
#include <windows.h>

#include <psp2/kernel/processmgr.h>
#include <psp2/apputil.h>
#include <psp2/gxm.h>
#include <psp2/power.h>
#include <psp2/kernel/sysmem.h>
#include <vitaGL.h>

#include <malloc.h>

#include <algorithm>

#include "host.h"
#include "video.h"

extern "C" void init_gxm(void);   // vitaGL's own, which vglInit... calls too: the second time it does nothing

struct SDL_Window;
extern SDL_Window * g_window;   // (host/window.cpp: nothing here — vitaGL holds the display, not SDL)

// (vitaGL's boot splash draws with sceGxm scenes of its own before the game's first frame, and the emulator's
// display queue takes one of them badly — the other Vita ports skip it the same way, by answering the call with
// nothing: the library's own definition loses to this one, the link allowing multiple definitions)
extern "C" void invoke_splashscreen(void) {}

// (plain C++ names, as host/sdlwindow.cpp's are on the other systems)

// (vitaGL's pools are dlmalloc spaces of the Shark's: the emulator answers sceClibMspaceCreate with one, and
// hands it back to vitaGL. If a pool's making fails, vitaGL keeps a null space and its first realloc on it is
// the emulator dereferencing null — so say what each making costs and what each null space was for, before that)
extern "C" void * __wrap_malloc(unsigned);
extern "C" void * __wrap_calloc(unsigned, unsigned);
extern "C" void * __wrap_realloc(void *, unsigned);
extern "C" void __wrap_free(void *);   // (crt.cpp's, the same four the link's --wrap routes to)

extern "C" void * __real_sceClibMspaceCreate(void * base, unsigned size);
extern "C" void * __wrap_sceClibMspaceCreate(void * base, unsigned size) {
	void * made = __real_sceClibMspaceCreate(base, size);
	HostLog("shacc: mspace of %u bytes at %p is %p", size, base, made);
	return made;
}

extern "C" void * __real_sceClibMspaceRealloc(void * space, void * p, unsigned size);
extern "C" void * __wrap_sceClibMspaceRealloc(void * space, void * p, unsigned size) {
	// (a space of none means the default one on a real Vita — sceClib falls back to the C heap, and vitaGL
	// counts on it for pointers that came from there. The emulator dereferences null instead. The C heap here
	// is the game's own heap (crt.cpp's), so that is where these belong.)
	if (!space) {
		HostLog("shacc: realloc of %u bytes at %p asked of no mspace, from %p", size, p, __builtin_return_address(0));
		return __wrap_realloc(p, size);
	}
	return __real_sceClibMspaceRealloc(space, p, size);
}

extern "C" void * __real_sceClibMspaceMalloc(void * space, unsigned size);
extern "C" void * __wrap_sceClibMspaceMalloc(void * space, unsigned size) {
	if (!space) return __wrap_malloc(size);
	return __real_sceClibMspaceMalloc(space, size);
}

extern "C" void * __real_sceClibMspaceCalloc(void * space, unsigned count, unsigned size);
extern "C" void * __wrap_sceClibMspaceCalloc(void * space, unsigned count, unsigned size) {
	if (!space) return __wrap_calloc(count, size);
	return __real_sceClibMspaceCalloc(space, count, size);
}

extern "C" void __real_sceClibMspaceFree(void * space, void * p);
extern "C" void __wrap_sceClibMspaceFree(void * space, void * p) {
	if (!space) { __wrap_free(p); return; }
	__real_sceClibMspaceFree(space, p);
}

extern "C" void * __real_sceClibMspaceMemalign(void * space, unsigned align, unsigned size);
extern "C" void * __wrap_sceClibMspaceMemalign(void * space, unsigned align, unsigned size) {
	if (!space) return nullptr;
	return __real_sceClibMspaceMemalign(space, align, size);
}

// (vitaGL takes its small memory, and all of the shader compiler's, from malloc, and gives it back by address: what
// is in none of its pools must lie in the C library's heap. The program's malloc is the game's heap (crt.cpp), which
// is neither, and there vitaGL's free did nothing at all: a shader compiled left up to two hundred thousand blocks
// behind, and by the title's dozenth the compiler had no more memory, said "fatal internal error", and vitaGL read
// the program it had not made. So the two have what they were written for, the C library's own heap, which is there
// whether anything uses it or not; it is also quicker than the game's, which keeps a book of every block, and the
// compiler takes and gives hundreds of thousands. What the game's heap did give them goes back to it.)
extern "C" {
bool HostOwns(const void * address);   // memory_vita.cpp
size_t HostBlockBytes(const void * p);   // crt.cpp
void * __real_malloc(size_t bytes);
void * __real_calloc(size_t count, size_t bytes);
void * __real_realloc(void * p, size_t bytes);
void __real_free(void * p);

vglMemType vgl_mem_get_type_by_addr(void * p);
static bool Pooled(void * p) { return (unsigned)vgl_mem_get_type_by_addr(p) < VGL_MEM_EXTERNAL; }

void * __real_vgl_malloc(size_t size, vglMemType type);
void * __wrap_vgl_malloc(size_t size, vglMemType type) {
	return type == VGL_MEM_EXTERNAL ? __real_malloc(size) : __real_vgl_malloc(size, type);
}
void * __real_vgl_calloc(size_t count, size_t size, vglMemType type);
void * __wrap_vgl_calloc(size_t count, size_t size, vglMemType type) {
	return type == VGL_MEM_EXTERNAL ? __real_calloc(count, size) : __real_vgl_calloc(count, size, type);
}
void * __real_vgl_memalign(size_t align, size_t size, vglMemType type);
void * __wrap_vgl_memalign(size_t align, size_t size, vglMemType type) {
	if (type != VGL_MEM_EXTERNAL) return __real_vgl_memalign(align, size, type);
	// (what the pools have no room for: textures and vertices, which the chip reads here as well, MapHeap)
	static unsigned times;
	static size_t bytes;
	bytes += size;
	if (!(times & times + 1)) HostLog("vitaGL: its pools are full: %u times, %u KB in all, from the C library's heap", times + 1, unsigned(bytes >> 10));
	times++;
	return memalign(align, size);
}
void * __real_vgl_realloc(void * p, size_t size);
void * __wrap_vgl_realloc(void * p, size_t size) {
	if (!p) return __real_malloc(size);
	if (HostOwns(p)) return __wrap_realloc(p, size);
	if (!Pooled(p)) return __real_realloc(p, size);
	// (a compressed texture's memory, grown for each of its smaller levels. The level before is still being copied
	// into it, by the GPU, in its own time: moved meanwhile, the texture is without that level, and the copy goes over
	// whatever the pool has made of the old place, its own lists of the free among it.)
	sceGxmTransferFinish();
	return __real_vgl_realloc(p, size);
}
void __real_vgl_free(void * p);
void __wrap_vgl_free(void * p) {
	if (!p) return;
	if (HostOwns(p)) __wrap_free(p);
	else if (Pooled(p)) __real_vgl_free(p);
	else __real_free(p);
}
size_t __real_vgl_malloc_usable_size(void * p);
size_t __wrap_vgl_malloc_usable_size(void * p) {
	if (HostOwns(p)) return HostBlockBytes(p);
	return Pooled(p) ? __real_vgl_malloc_usable_size(p) : malloc_usable_size(p);
}
}

// The C library's heap, for the chip to read. vitaGL means to do it when it starts, and asks malloc for something to know
// the heap by; but that malloc is the game's (above), so it was a piece of the game's memory the chip was given, and
// the first texture or vertices the pools had no room for were read where it may not: the console said the GPU had
// crashed, in the first pictures of a stage, when nothing of it is kept yet.
static void MapHeap() {
	void * some = __real_malloc(1);
	SceKernelMemBlockInfo info = {};
	info.size = sizeof info;
	int found = sceKernelGetMemBlockInfoByAddr(some, &info);
	int mapped = found < 0 ? found : sceGxmMapMemory(info.mappedBase, info.mappedSize, SCE_GXM_MEMORY_ATTRIB_RW);
	__real_free(some);
	if (mapped < 0) HostLog("the C library's heap cannot be given to the graphics chip: %08x", mapped);
	else HostLog("the C library's heap, %u MB at %p, is the graphics chip's to read", unsigned(info.mappedSize >> 20), info.mappedBase);
}

void HostVitaInit() {
	// (the app util lets the system know us: screenshots, the PS button's menu; the clocks, so the game gets its two
	// cores at full speed)
	SceAppUtilInitParam init = {};
	SceAppUtilBootParam boot = {};
	sceAppUtilInit(&init, &boot);
	scePowerSetArmClockFrequency(444);
	scePowerSetBusClockFrequency(222);
	scePowerSetGpuClockFrequency(222);
	scePowerSetGpuXbarClockFrequency(166);
}

void HostCreateWindow() {
	// The pools. The video memory is a memory of its own, which the game's arena cannot be made of (memory_vita.cpp):
	// all of it is vitaGL's, for the display's pictures, the targets with their depth, and the textures. So is the
	// physically contiguous memory, less a megabyte. (With a pool too small for a target's depth vitaGL does not fail:
	// it sleeps a second and tries again, eight times, in the middle of a draw, and the game sees a disc too slow to
	// read.) Of the main memory a third of what is free, at least 8 MB and at most 32, is for what must lie there, and
	// the rest is the arena's.
	// The game chains many passes and draws in a frame and the command buffers' defaults (VDM 128 KB, vertex 2 MB,
	// fragment 512 KB, USSE 16 KB) do not fit one: an overflow is a data abort inside sceGxm, as sh2-vita found.
	vglSetVDMBufferSize(1 << 20);
	vglSetVertexBufferSize(4 << 20);
	vglSetFragmentBufferSize(1 << 20);
	vglSetUSSEBufferSize(2048 * 1024);
	vglSetupRenderTargetScenesNum(1, 4);   // more scenes per surface, for a frame split between them
	// (sceGxm is started before the memory is counted, and with the buffers' sizes above: on the console it keeps 16 MB
	// of the video memory for itself, which the emulator's does not. Counted before, the pool asked for all of it, was
	// refused, and every texture and target went to the main memory.)
	init_gxm();
	SceKernelFreeMemorySizeInfo free = { int(sizeof free) };
	sceKernelGetFreeMemorySize(&free);
	int ramPool = std::min(32 << 20, std::max(8 << 20, free.size_user / 3));
	const int MB = 1 << 20;
	int videoPool = free.size_cdram & ~(256 * 1024 - 1);   // (video memory is given in blocks of 256 KB)
	int contiguousPool = std::max(1 * MB, (free.size_phycont - 1 * MB) & ~(1 * MB - 1));   // (and this in 1 MB)
	vglInitWithCustomSizes(256 << 10, 960, 544, ramPool, videoPool, contiguousPool, 6 * MB, SCE_GXM_MULTISAMPLE_NONE);
	MapHeap();
	HostLog("vitaGL: pools of %d MB of %d free, %d MB of video memory, %d MB contiguous", ramPool >> 20,
	        free.size_user >> 20, videoPool >> 20, contiguousPool >> 20);
	g_options.width = 960;
	g_options.height = 544;
	g_options.fullscreen = true;
	// (no glViewport here: there is no render target yet, and a viewport set outside a scene is a call the
	// emulator answers by ignoring it — badly, as it turns out. vitaGL sets it with each render target)
}

// (once a frame. The console dims and sleeps when no button is pressed for a while, a cutscene or a load as much as a
// game left alone: it is told that this one is awake.)
void HostPumpMessages() {
	static unsigned frames;
	if (frames++ % 64 == 0) sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}
void HostResizeWindow() {}

void HostMonitorSize(int & width, int & height) { width = 960; height = 544; }
bool HostWindowRoom(int & width, int & height) { width = 960; height = 544; return true; }
bool HostWindowFront() { return true; }
void HostWindowTitle(const char *) {}
void HostErrorBox(const char * text) { HostLog("error: %s", text); }

// no keyboard, no mouse: the keys are never down, and the pointer is always over the one screen there is
bool HostKeyDown(int) { return false; }
bool HostKeyName(int, char *, int) { return false; }
bool HostPointerInWindow() { return true; }
void HostMouseHold(bool) {}

void HostDiscordFrame() {}   // (host/discord.cpp is not built here: no unix sockets on the Vita)
void HostCoverWrite() {}     // (host/cover.cpp is not built here either)
