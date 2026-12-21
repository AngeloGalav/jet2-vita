// The game's memory. Its pointers are native, of 64 bits, and everything it may be handed (its heap, its VirtualAlloc,
// its threads' stacks) is above 4 GB: an address cut to 32 bits somewhere in the game's code is then never one that
// works by luck, but a fault at once.
#include <windows.h>
#include <stdlib.h>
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

// VirtualAlloc, above 4 GB when Windows chooses the address. (Not noted: the heap's own is noted once its lock is let
// go, as the log's first line allocates.)
static void * AllocHigh(void * address, SIZE_T bytes, DWORD type, DWORD protect) {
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
		return allocate(GetCurrentProcess(), nullptr, bytes, type | MEM_TOP_DOWN, protect, &parameter, 1);
	}
	return VirtualAlloc(address, bytes, type, protect);
}

extern "C" void * HostLowAlloc(void * address, SIZE_T bytes, DWORD type, DWORD protect) {
	void * got = AllocHigh(address, bytes, type, protect);
	NoteLowest(got, bytes);
	return got;
}

// Not noted: JSRF_GUARD's blocks (host/crt.cpp), the log's own among them
extern "C" void * HostLowAllocQuiet(void * address, SIZE_T bytes, DWORD type, DWORD protect) {
	return AllocHigh(address, bytes, type, protect);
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
		void * base = nullptr;
		if (s_heapCount == count) {
			base = count < HEAPS ? AllocHigh(nullptr, HEAP_BYTES, MEM_RESERVE, PAGE_READWRITE) : nullptr;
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
		// (logged with the lock let go: the log opened by it allocates, and so comes here again)
		if (base) NoteLowest(base, HEAP_BYTES);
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
	VirtualFree(stack, 0, MEM_RELEASE);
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
