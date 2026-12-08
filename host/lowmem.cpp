// Memory below 2 GB. The game keeps pointers in 32-bit fields, so everything it may be handed (its heap, its
// VirtualAlloc, its threads' stacks) is below 2 GB; the rest of the process (the graphics driver above all, which
// takes more than a gigabyte) has the 64-bit address space above it. Windows gives no such promise by itself: each
// of the game's allocations asks for it here.
#include <windows.h>
#include <stdlib.h>
#include "host.h"
#include "p32.h"

#ifdef _WIN64
extern "C" {
__declspec(dllimport) void * __stdcall RtlCreateHeap(ULONG flags, void * base, SIZE_T reserve, SIZE_T commit, void * lock, void * parameters);
void HostCallOnStack(void * top, DWORD (WINAPI * routine)(void *), void * parameter, DWORD * result);   // host/stack.asm
}
#endif

// The free space below 2 GB is held from the start of the renderer on (host/device.cpp), in pieces, so that nothing
// but the game's allocations is put there; a piece is let go when one of them finds no room.
#ifdef _WIN64
namespace {
const int PIECES = 64;
void * s_held[PIECES];
int s_heldCount, s_heldNext;
SRWLOCK s_heldLock = SRWLOCK_INIT;

bool LetGo() {
	AcquireSRWLockExclusive(&s_heldLock);
	bool any = s_heldNext < s_heldCount;
	if (any) VirtualFree(s_held[s_heldNext++], 0, MEM_RELEASE);
	ReleaseSRWLockExclusive(&s_heldLock);
	return any;
}
}

extern "C" void HostHoldLow() {
#ifdef JET_WIDE
	{
	// the wide build (build.py --wide): the whole address range below 4 GB is held, so that nothing the game is handed
	// has an upper half of zero; a truncation to 32 bits is then a fault at once
	MEMORY_BASIC_INFORMATION m;
	for (char * p = (char *)0x10000; (unsigned long long)p < 0x100000000ull && VirtualQuery(p, &m, sizeof m); p = (char *)m.BaseAddress + m.RegionSize) {
		if (m.State != MEM_FREE) continue;
		char * from = (char *)(((unsigned long long)m.BaseAddress + 0xFFFF) & ~0xFFFFull);
		char * to = (char *)(((unsigned long long)m.BaseAddress + m.RegionSize < 0x100000000ull ? (unsigned long long)m.BaseAddress + m.RegionSize : 0x100000000ull) & ~0xFFFFull);
		if (from < to) VirtualAlloc(from, (SIZE_T)(to - from), MEM_RESERVE, PAGE_NOACCESS);
	}
	return;
	}
#endif
#ifdef P32_BASED
	return;   // the arena is the host's by its bounds: nothing else is placed there
#endif
	const SIZE_T PIECE = 32u << 20;
	MEMORY_BASIC_INFORMATION m;
	for (char * p = (char *)0x10000; (unsigned long long)p < 0x80000000ull && VirtualQuery(p, &m, sizeof m); p = (char *)m.BaseAddress + m.RegionSize) {
		if (m.State != MEM_FREE) continue;
		char * from = (char *)(((unsigned long long)m.BaseAddress + 0xFFFF) & ~0xFFFFull);
		char * to = (char *)(((unsigned long long)m.BaseAddress + m.RegionSize < 0x80000000ull ? (unsigned long long)m.BaseAddress + m.RegionSize : 0x80000000ull) & ~0xFFFFull);
		for (; from < to && s_heldCount < PIECES; from += PIECE) {
			SIZE_T bytes = (SIZE_T)(to - from) < PIECE ? (SIZE_T)(to - from) : PIECE;
			if (bytes < (1u << 20)) break;   // the small gaps are left for whatever must be low
			if (void * hold = VirtualAlloc(from, bytes, MEM_RESERVE, PAGE_NOACCESS)) s_held[s_heldCount++] = hold;
		}
	}
}
#else
extern "C" void HostHoldLow() {}
#endif

#ifdef JET_WIDE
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
#endif

// VirtualAlloc, below 2 GB when Windows chooses the address.
extern "C" void * HostLowAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect) {
#ifdef JET_WIDE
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
		void * got = allocate(GetCurrentProcess(), nullptr, bytes, type | MEM_TOP_DOWN, protect, &parameter, 1);
		NoteLowest(got, bytes);
		return got;
	}
	void * got = VirtualAlloc(address, bytes, type, protect);
	NoteLowest(got, bytes);
	return got;
#endif
#ifdef _WIN64
	if (!address) {
		typedef void * (WINAPI * VirtualAlloc2Type)(HANDLE, void *, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER *, ULONG);
		static VirtualAlloc2Type allocate = (VirtualAlloc2Type)GetProcAddress(GetModuleHandleA("kernelbase.dll"), "VirtualAlloc2");
		if (allocate) {
			MEM_ADDRESS_REQUIREMENTS where = {};
#ifdef P32_BASED
			// in the arena (p32.h), past its first 64 KB, whose offsets are numbers and not pointers
			where.LowestStartingAddress = p32_arena + 0x10000;
			where.HighestEndingAddress = p32_arena + P32_ARENA_BYTES - 1;
#else
			where.HighestEndingAddress = (void *)0x7FFFFFFFull;
#endif
			MEM_EXTENDED_PARAMETER parameter = {};
			parameter.Type = MemExtendedParameterAddressRequirements;
			parameter.Pointer = &where;
			for (;;) {
				void * got = allocate(GetCurrentProcess(), nullptr, bytes, type, protect, &parameter, 1);
				if (got || !LetGo()) return got;
			}
		}
		for (;;) {   // a Windows without VirtualAlloc2: wherever it lands, if that is low
			void * base = VirtualAlloc(nullptr, bytes, type, protect);
			if (base && (unsigned long long)base + bytes > 0x80000000ull) {
				VirtualFree(base, 0, MEM_RELEASE);
				base = nullptr;
			}
			if (base || !LetGo()) return base;
		}
	}
#endif
	return VirtualAlloc(address, bytes, type, protect);
}

#ifdef _WIN64
// The heap of the small blocks (host/crt.cpp): heaps of Windows' in address space reserved here, another when one is
// full. Null when there is no room below 2 GB.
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
			void * made = base ? RtlCreateHeap(0, base, HEAP_BYTES, 1 << 16, nullptr, nullptr) : nullptr;
			if (!made) {
				if (base) VirtualFree(base, 0, MEM_RELEASE);
				ReleaseSRWLockExclusive(&s_heapLock);
				return nullptr;
			}
			s_heaps[count] = made;
			s_heapCount = count + 1;
		}
		ReleaseSRWLockExclusive(&s_heapLock);
	}
}

// A thread of the game's: its routine runs on a stack below 2 GB (the game keeps pointers to what is on it).
namespace {
struct LowStart {
	LPTHREAD_START_ROUTINE routine;
	void * parameter;
};
const SIZE_T STACK_BYTES = 1 << 20;

DWORD WINAPI OnLowStack(void * data) {
	LowStart start = *(LowStart *)data;
	HeapFree(GetProcessHeap(), 0, data);
	char * stack = (char *)HostLowAlloc(nullptr, STACK_BYTES, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if (!stack) HostFatal("no room below 2 GB for a thread's stack");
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
	VirtualFree(stack, 0, MEM_RELEASE);
	return result;
}
}
#endif

// What a thread of the game's is started with, in place of its routine and parameter.
extern "C" void HostLowThread(LPTHREAD_START_ROUTINE * routine, void ** parameter) {
#ifdef _WIN64
	LowStart * start = (LowStart *)HeapAlloc(GetProcessHeap(), 0, sizeof(LowStart));
	*start = { *routine, *parameter };
	*routine = OnLowStack;
	*parameter = start;
#endif
}
