// The game's memory. Its pointers are native, of 64 bits, and everything it may be handed (its heap, its VirtualAlloc,
// its threads' stacks) is above 4 GB: an address cut to 32 bits somewhere in the game's code is then never one that
// works by luck, but a fault at once.
#include <windows.h>
#include <stdlib.h>
#include <vector>
#include "host.h"
#include "p32.h"

extern "C" {
__declspec(dllimport) void * __stdcall RtlCreateHeap(ULONG flags, void * base, SIZE_T reserve, SIZE_T commit, void * lock, void * parameters);
// HostCallOnStack(top, routine, parameter, result): runs routine(parameter) on the stack ending at top and stores what
// it returns. For the game's threads, whose stacks are the game's memory.
extern "C" void HostCallOnStack(void * top, DWORD (WINAPI * routine)(void *), void * parameter, DWORD * result);
__asm__(R"(
	.intel_syntax noprefix
	.text
	.globl HostCallOnStack
	.def HostCallOnStack; .scl 2; .type 32; .endef
	.seh_proc HostCallOnStack
HostCallOnStack:
	push rbp
	.seh_pushreg rbp
	push rbx
	.seh_pushreg rbx
	mov rbp, rsp
	.seh_setframe rbp, 0
	.seh_endprologue
	mov rbx, r9
	mov rsp, rcx
	and rsp, -16
	sub rsp, 32
	mov rcx, r8
	call rdx
	mov dword ptr [rbx], eax
	mov rsp, rbp
	pop rbx
	pop rbp
	ret
	.seh_endproc
)");
}

// The free space below 4 GB is held from the start of the renderer on (host/device.cpp), so that nothing the game is
// handed, by Windows or a library, has an upper half of zero.
extern "C" void HostHoldLow() {
	MEMORY_BASIC_INFORMATION m;
	for (char * p = (char *)0x10000; (unsigned long long)p < 0x100000000ull && VirtualQuery(p, &m, sizeof m); p = (char *)m.BaseAddress + m.RegionSize) {
		if (m.State != MEM_FREE) continue;
		char * from = (char *)(((unsigned long long)m.BaseAddress + 0xFFFF) & ~0xFFFFull);
		char * to = (char *)(((unsigned long long)m.BaseAddress + m.RegionSize < 0x100000000ull ? (unsigned long long)m.BaseAddress + m.RegionSize : 0x100000000ull) & ~0xFFFFull);
		if (from < to) VirtualAlloc(from, (SIZE_T)(to - from), MEM_RESERVE, PAGE_NOACCESS);
	}
}

// The lowest and the highest address handed to the game (logged when either goes further, by more than a megabyte)
static volatile unsigned long long s_lowest = ~0ull, s_highest = 0;
static void NoteLowest(void * p, SIZE_T bytes) {
	unsigned long long a = (unsigned long long)p;
	if (p && a + (1ull << 20) < s_lowest) {
		s_lowest = a;
		HostLog("wide: lowest address handed out 0x%llx (%llu bytes)", a, (unsigned long long)bytes);
	}
	if (p && a + bytes > s_highest + (1ull << 20)) {
		s_highest = a + bytes;
		HostLog("wide: highest address handed out 0x%llx (%llu bytes)", a + bytes, (unsigned long long)bytes);
	}
}

// For host/rollback.cpp, which saves the game's memory and puts it back: every allocation handed to
// the game is a run that is kept here. One that is let go is not given back to Windows: nothing of it stays committed
// and it is parked, for the next allocation of its size, the oldest first. So a game that is put back as it was
// saved has its runs where they were, and the game that is then played again is handed the runs it was handed the
// first time, in their order.
namespace {
struct Run { char * base; SIZE_T bytes; bool live, stack, watch; void * heap; };   // watch: the game asked for MEM_WRITE_WATCH
std::vector<Run> * s_runs;
SRWLOCK s_runLock = SRWLOCK_INIT;
thread_local bool s_stackNext;   // the run this thread asks for next is its stack
SIZE_T Whole(SIZE_T bytes) { return (bytes + 0xFFFF) & ~(SIZE_T)0xFFFF; }
Run * RunAt(void * base) {
	if (s_runs) for (Run & run : *s_runs) if (run.base == base) return &run;
	return nullptr;
}
}

void HostStateWriting(void * at, size_t bytes);   // rollback.cpp

// How many times what is committed of the runs has changed by a call of the game's or the host's (HostStateSpans lists
// a run again only then; a heap's, which Windows commits itself, every time)
static volatile LONG s_layout;
extern "C" void HostLayoutChanged(void) { InterlockedIncrement(&s_layout); }
namespace {
struct LayoutChange {   // before and after: a list made between the two is made again
	LayoutChange() { HostLayoutChanged(); }
	~LayoutChange() { HostLayoutChanged(); }
};
}

// VirtualAlloc, above 4 GB when Windows chooses the address. (Pages committed again are made anew: rollback.cpp's ring
// of a race session is to look at them at its next keep, HostStateWriting.)
extern "C" void * HostLowAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect) {
	LayoutChange change;
	if (!address && (type & MEM_RESERVE)) {
		AcquireSRWLockExclusive(&s_runLock);
		if (!s_runs) s_runs = new std::vector<Run>;
		bool watch = (type & MEM_WRITE_WATCH) != 0, stack = s_stackNext;
		for (Run & run : *s_runs) {
			if (run.live || run.bytes != Whole(bytes) || run.watch != watch) continue;
			if ((type & MEM_COMMIT) && !VirtualAlloc(run.base, bytes, MEM_COMMIT, protect)) break;
			if (type & MEM_COMMIT) HostStateWriting(run.base, bytes);
			run.live = true, run.stack = stack, run.heap = nullptr;
			s_stackNext = false;
			void * got = run.base;
			ReleaseSRWLockExclusive(&s_runLock);
			return got;
		}
		ReleaseSRWLockExclusive(&s_runLock);
	}
	if (!address) {
		MEM_ADDRESS_REQUIREMENTS where = {};
		// anywhere above 4 GB, from the top of the address space down: the game's pointers are whole, with nothing assumed
		// of their upper half but that it is not zero
		where.LowestStartingAddress = (void *)0x100000000ull;
		MEM_EXTENDED_PARAMETER parameter = {};
		parameter.Type = MemExtendedParameterAddressRequirements;
		parameter.Pointer = &where;
		typedef void * (WINAPI * VirtualAlloc2Type)(HANDLE, void *, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER *, ULONG);
		static VirtualAlloc2Type allocate = (VirtualAlloc2Type)GetProcAddress(GetModuleHandleA("kernelbase.dll"), "VirtualAlloc2");
		// (a run is whole pieces of 64 KB, reserved; what was asked for of it is committed. Windows keeps track of the
		// writes to every run, which rollback.cpp asks it of, HostStateWatched, rather than keeping them from writes)
		bool watch = (type & MEM_WRITE_WATCH) != 0, stack = false;
		void * got = (type & MEM_RESERVE) ? allocate(GetCurrentProcess(), nullptr, Whole(bytes), MEM_RESERVE | MEM_TOP_DOWN | MEM_WRITE_WATCH, PAGE_READWRITE, &parameter, 1)
		                                 : allocate(GetCurrentProcess(), nullptr, bytes, type | MEM_TOP_DOWN, protect, &parameter, 1);
		if (got && (type & MEM_RESERVE)) {
			if ((type & MEM_COMMIT) && !VirtualAlloc(got, bytes, MEM_COMMIT, protect)) {
				VirtualFree(got, 0, MEM_RELEASE);
				return nullptr;
			}
			AcquireSRWLockExclusive(&s_runLock);
			stack = s_stackNext, s_stackNext = false;
			s_runs->push_back({ (char *)got, Whole(bytes), true, stack, watch, nullptr });
			ReleaseSRWLockExclusive(&s_runLock);
		}
		NoteLowest(got, bytes);
		return got;
	}
	void * got = VirtualAlloc(address, bytes, type, protect);
	if (got && (type & MEM_COMMIT)) HostStateWriting(got, bytes);
	NoteLowest(got, bytes);
	return got;
}

// A whole allocation of HostLowAlloc's let go. One let go already is not let go again, as Windows (and the Xbox)
// refuses to: the game does let one go twice (FileManager's tag file, in CopyTagToImage and again in
// WriteCombinedImage0 and 1). Released to Windows, a parked run's address was handed out anew while the run still had
// it, and so handed out by both: two blocks at one address, which crashed 0.9.17 as the character select was let go.
extern "C" BOOL HostLowFree(void * base) {
	LayoutChange change;
	AcquireSRWLockExclusive(&s_runLock);
	Run * run = RunAt(base);
	bool live = run && run->live;
	if (live) {
		VirtualFree(run->base, run->bytes, MEM_DECOMMIT);
		run->live = false;
	}
	ReleaseSRWLockExclusive(&s_runLock);
	if (live) return TRUE;
	if (run) {
		SetLastError(ERROR_INVALID_ADDRESS);
		return FALSE;
	}
	return VirtualFree(base, 0, MEM_RELEASE);
}

// The heap of the small blocks (host/crt.cpp): heaps of Windows' in address space reserved here, another when one is
// full. Null when there is no room.
namespace {
const SIZE_T HEAP_BYTES = 256u << 20;
const int HEAPS = 7;
void * s_heaps[HEAPS];
volatile LONG s_heapCount;
SRWLOCK s_heapLock = SRWLOCK_INIT;
}

extern "C" void * HostLowHeapAlloc(SIZE_T bytes, void ** heap) {
	for (;;) {
		LONG count = s_heapCount;
		for (LONG i = count - 1; i >= 0; i--) {   // the newest first: the older ones are full, or nearly
			if (void * p = HeapAlloc(s_heaps[i], HEAP_ZERO_MEMORY, bytes)) {
				*heap = s_heaps[i];
				return p;
			}
		}
		AcquireSRWLockExclusive(&s_heapLock);
		if (s_heapCount == count) {
			void * base = count < HEAPS ? HostLowAlloc(nullptr, HEAP_BYTES, MEM_RESERVE, PAGE_READWRITE) : nullptr;
			// (one that never gives back what it committed: what is committed of it is one stretch from its base, which
			// grows now and then, and HostStateSpans has it with two questions of Windows; giving pages back, a heap was
			// stretches by the hundred, asked of at each of a race session's keeps, and every change of them was a keep of
			// all the game's memory)
			struct { ULONG length; SIZE_T segmentReserve, segmentCommit, decommitBlock, decommitTotal, most, virtualThreshold, initialCommit, initialReserve;
			         void * commitRoutine; SIZE_T reserved[2]; } parameters = {};
			parameters.length = sizeof parameters;
			parameters.decommitBlock = parameters.decommitTotal = HEAP_BYTES;
			void * made = base ? RtlCreateHeap(0, base, HEAP_BYTES, 1 << 16, nullptr, &parameters) : nullptr;
			if (!made) {
				if (base) HostLowFree(base);
				ReleaseSRWLockExclusive(&s_heapLock);
				return nullptr;
			}
			s_heaps[count] = made;
			s_heapCount = count + 1;
			AcquireSRWLockExclusive(&s_runLock);
			if (Run * run = RunAt(base)) run->heap = made;
			ReleaseSRWLockExclusive(&s_runLock);
		}
		ReleaseSRWLockExclusive(&s_heapLock);
	}
}

// A thread of the game's: its routine runs on a stack of the game's memory (the game keeps pointers to what is on it).
namespace {
struct LowStart {
	LPTHREAD_START_ROUTINE routine;
	void * parameter;
};
const SIZE_T STACK_BYTES = 1 << 20;

DWORD WINAPI OnLowStack(void * data) {
	LowStart start = *(LowStart *)data;
	HeapFree(GetProcessHeap(), 0, data);
	s_stackNext = true;
	char * stack = (char *)HostLowAlloc(nullptr, STACK_BYTES, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (!stack) HostFatal("no room for a thread's stack");
	// Windows is told of the stack (exceptions and the stack checks look at its bounds), and of the old one again after
	NT_TIB * tib = (NT_TIB *)NtCurrentTeb();
	void ** deallocation = (void **)((char *)tib + 0x1478);
	void * base = tib->StackBase, * limit = tib->StackLimit, * whole = *deallocation;
	tib->StackBase = stack + STACK_BYTES;
	tib->StackLimit = stack;
	*deallocation = stack;
	DWORD result = 0;
	HostCallOnStack(stack + STACK_BYTES - 64, start.routine, start.parameter, &result);
	tib->StackBase = base;
	tib->StackLimit = limit;
	*deallocation = whole;
	HostLowFree(stack);
	return result;
}
}

// What a thread of the game's is started with, in place of its routine and parameter.
extern "C" void HostLowThread(LPTHREAD_START_ROUTINE * routine, void ** parameter) {
	LowStart * start = (LowStart *)HeapAlloc(GetProcessHeap(), 0, sizeof(LowStart));
	*start = { *routine, *parameter };
	*routine = OnLowStack;
	*parameter = start;
}

extern "C" {
__declspec(dllimport) void * __stdcall RtlDestroyHeap(void * heap);

// For host/rollback.cpp. What the game has in its runs now, but its threads' stacks: each stretch of a run that is
// committed to read and write, or to read (rollback.cpp's ring keeps pages from writes), one of no bytes for a run that
// has none, with the run it is of, and whether the writes to it are rollback.cpp's to ask Windows of (GetWriteWatch):
// not those of a run the game asked to be watched itself (host/watch.cpp's, whose asking would take them). Returns how
// many
// (Each run's stretches are asked of Windows again only when the layout changed since they were, or the run is a
// heap's: a question of Windows a stretch, at every keep, was most of the keep's time on Windows.)
int HostStateSpans(void ** bases, size_t * wholes, void ** ats, size_t * sizes, unsigned char * watched, int most) {
	AcquireSRWLockExclusive(&s_runLock);
	static std::vector<std::vector<std::pair<char *, size_t>>> known;   // each run's stretches, by its place in s_runs
	static LONG knownLayout = -1;
	LONG layout = s_layout;
	bool again = layout != knownLayout;
	knownLayout = layout;
	int count = 0;
	if (s_runs) {
		if (known.size() < s_runs->size()) known.resize(s_runs->size());
		for (size_t i = 0; i < s_runs->size(); i++) {
			const Run & run = (*s_runs)[i];
			if (!run.live || run.stack) continue;
			std::vector<std::pair<char *, size_t>> & spans = known[i];
			if (again || run.heap) {
				spans.clear();
				MEMORY_BASIC_INFORMATION m;
				for (char * p = run.base; p < run.base + run.bytes && VirtualQuery(p, &m, sizeof m); p = (char *)m.BaseAddress + m.RegionSize) {
					char * end = (char *)m.BaseAddress + m.RegionSize < run.base + run.bytes ? (char *)m.BaseAddress + m.RegionSize : run.base + run.bytes;
					if (m.State != MEM_COMMIT || (m.Protect != PAGE_READWRITE && m.Protect != PAGE_READONLY)) continue;
					if (!spans.empty() && spans.back().first + spans.back().second == p) spans.back().second += (size_t)(end - p);
					else spans.push_back({ p, (size_t)(end - p) });
				}
				if (spans.empty()) spans.push_back({ run.base, 0 });
			}
			for (const auto & span : spans) {
				if (count < most) bases[count] = run.base, wholes[count] = run.bytes, ats[count] = span.first, sizes[count] = span.second, watched[count] = !run.watch;
				count++;
			}
		}
	}
	ReleaseSRWLockExclusive(&s_runLock);
	return count;
}
// The game is put back. A run of the saved game that was let go since is the game's again (with nothing committed:
// HostStateShape, next), and one taken since is let go: a heap among them is no heap any more
bool HostStateRetake(void * base, size_t bytes) {
	LayoutChange change;
	AcquireSRWLockExclusive(&s_runLock);
	Run * run = RunAt(base);
	bool can = run && !run->live && run->bytes == bytes;
	if (can) run->live = true;
	ReleaseSRWLockExclusive(&s_runLock);
	return can;
}
void HostStateGive(void * base) {
	AcquireSRWLockExclusive(&s_runLock);
	Run * run = RunAt(base);
	void * heap = run ? run->heap : nullptr;
	if (run) run->heap = nullptr;
	ReleaseSRWLockExclusive(&s_runLock);
	if (heap) {
		AcquireSRWLockExclusive(&s_heapLock);
		if (s_heapCount > 0 && s_heaps[s_heapCount - 1] == heap) s_heapCount = s_heapCount - 1;
		ReleaseSRWLockExclusive(&s_heapLock);
		RtlDestroyHeap(heap);
	}
	HostLowFree(base);
}
// A run of the saved game has committed what it had then, those stretches, and nothing more
void HostStateShape(void * base, size_t whole, void ** ats, size_t * sizes, int count) {
	LayoutChange change;
	MEMORY_BASIC_INFORMATION m;
	char * from = (char *)base;
	for (int i = 0; i <= count; i++) {
		char * to = i < count ? (char *)ats[i] : (char *)base + whole;
		for (char * p = from; p < to && VirtualQuery(p, &m, sizeof m); p = (char *)m.BaseAddress + m.RegionSize) {
			char * end = (char *)m.BaseAddress + m.RegionSize < to ? (char *)m.BaseAddress + m.RegionSize : to;
			if (m.State == MEM_COMMIT && (m.Protect == PAGE_READWRITE || m.Protect == PAGE_READONLY)) VirtualFree(p, (SIZE_T)(end - p), MEM_DECOMMIT);
		}
		if (i < count) {
			if (sizes[i] && !VirtualAlloc(ats[i], sizes[i], MEM_COMMIT, PAGE_READWRITE)) HostFatal("rollback: %zu bytes of a run could not be committed again", sizes[i]);
			from = (char *)ats[i] + sizes[i];
		}
	}
}
// (the other systems' arena has these to keep: host/posix/memory.cpp, kernel.cpp)
void HostStateMark(void) {}
void HostStateBack(void) {}
void HostStateMarkPush(void) {}
void HostStateMarkBack(int) {}
void HostStateMarkForget(int) {}
void HostStateMarkEnd(void) {}
void HostStateHeap(void ** lists, size_t * listsBytes, void ** listed, size_t * listedBytes) { *lists = *listed = nullptr, *listsBytes = *listedBytes = 0; }
int HostStateRuns(void **, size_t *, int) { return 0; }
int HostStateStacks(void **, int) { return 0; }
}
