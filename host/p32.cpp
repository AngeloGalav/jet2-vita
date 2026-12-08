// The bases of the game's 32-bit pointers (p32.h), and the start of a P32_BASED program: the arena is chosen, the
// 32-bit pointers of the game's static tables are filled in, and the C runtime (the game's static constructors, then
// its main) runs on a stack in the arena, since the game keeps pointers to what is on its stack.
#include <windows.h>
#include "host.h"
#include "p32.h"

#ifdef P32_BASED
extern "C" {
extern IMAGE_DOS_HEADER __ImageBase;
char * p32_arena;
char * p32_image;
uint64_t p32_image_bytes;
int mainCRTStartup();
void HostCallOnStack(void * top, DWORD (WINAPI * routine)(void *), void * parameter, DWORD * result);   // host/stack.asm
}

// A pointer the game put in 32 bits that is in neither the arena nor the image: something it was handed that the
// host allocated elsewhere. The first of each are logged; the low 32 bits go on, which are wrong.
extern "C" uint32_t p32_bad(void * pointer) {
	static volatile LONG count;
	LONG n = InterlockedIncrement(&count);
	if (n <= 32) {
		HostLog("p32: %p is outside the arena and the image", pointer);
		void * frames[12];
		USHORT got = CaptureStackBackTrace(1, 12, frames, nullptr);
		for (USHORT i = 0; i < got; i++) HostLog("p32:   from %p", (char *)frames[i] - p32_image + 0x140000000ull);
	}
	return (uint32_t)(uintptr_t)pointer;
}

// A 64-bit integer cast to a pointer (p32pass calls this for each such cast it cannot see the source of). A number
// from 64 KB to 4 GB that is the address of nothing is 32 bits of the game's that were widened as a number: it is
// reported, the first times, and decoded.
extern "C" void * p32_wide(uint64_t value) {
	if (value - 0x10000 >= 0xFFFF0000ull) return (void *)value;
	if ((char *)value >= p32_image && (char *)value < p32_image + p32_image_bytes) return (void *)value;
	MEMORY_BASIC_INFORMATION m;
	if (VirtualQuery((void *)value, &m, sizeof m) && m.State == MEM_COMMIT) return (void *)value;
	static volatile LONG count;
	if (InterlockedIncrement(&count) <= 64) {
		HostLog("p32: the number %08x was cast to a pointer", (unsigned)value);
		void * frames[10];
		USHORT got = CaptureStackBackTrace(1, 10, frames, nullptr);
		// as the link's map has them: the image is loaded elsewhere each run
		for (USHORT i = 0; i < got; i++) HostLog("p32:   from %p", (char *)frames[i] - p32_image + 0x140000000ull);
	}
	return P32Decode((uint32_t)value);
}

// The records of the static tables' 32-bit pointers (p32pass's p32.fixups of every unit), between two marks: the
// linker sorts the parts of a section by what follows the $ of their names.
#pragma section(".p32fx$A", read)
#pragma section(".p32fx$Z", read)
__declspec(allocate(".p32fx$A")) extern const void * const p32_fixups_first = nullptr;
__declspec(allocate(".p32fx$Z")) extern const void * const p32_fixups_last = nullptr;

namespace {

void Fixups() {
	const void * const * at = &p32_fixups_first + 1;
	while (at + 1 < &p32_fixups_last) {
		if (!at[0]) {   // the linker's padding between two units' records
			at++;
			continue;
		}
		*(uint32_t *)at[0] = P32Encode(at[1]);
		at += 2;
	}
}

DWORD WINAPI Runtime(void *) { return (DWORD)mainCRTStartup(); }

// A fault before the host's own report of one is set up (crash.cpp), written with nothing of the C runtime's.
LONG WINAPI EarlyFault(EXCEPTION_POINTERS * info) {
	static volatile LONG once;
	DWORD code = info->ExceptionRecord->ExceptionCode;
	if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_STACK_OVERFLOW) return EXCEPTION_CONTINUE_SEARCH;
	if (InterlockedExchange(&once, 1)) return EXCEPTION_CONTINUE_SEARCH;
	char text[2048];
	CONTEXT * c = info->ContextRecord;
	int n = wsprintfA(text, "arena %p image %p thread %lu\r\nfault %08lx at %p, access %p\r\nrax=%p rbx=%p rcx=%p rdx=%p rsi=%p rdi=%p rsp=%p rbp=%p r8=%p r9=%p\r\n",
		p32_arena, p32_image, GetCurrentThreadId(), code, info->ExceptionRecord->ExceptionAddress, (void *)info->ExceptionRecord->ExceptionInformation[1],
		(void *)c->Rax, (void *)c->Rbx, (void *)c->Rcx, (void *)c->Rdx, (void *)c->Rsi, (void *)c->Rdi, (void *)c->Rsp, (void *)c->Rbp, (void *)c->R8, (void *)c->R9);
	n += wsprintfA(text + n, "r10=%p r11=%p r12=%p r13=%p r14=%p r15=%p\r\n", (void *)c->R10, (void *)c->R11, (void *)c->R12, (void *)c->R13, (void *)c->R14, (void *)c->R15);
	if ((char *)c->R14 >= p32_arena && (char *)c->R14 < p32_arena + P32_ARENA_BYTES && !IsBadReadPtr((void *)c->R14, 128)) {
		for (int i = 0; i < 32; i++) n += wsprintfA(text + n, "%08x%s", ((unsigned *)c->R14)[i], i % 8 == 7 ? "\r\n" : " ");
	}
	void ** stack = (void **)c->Rsp;
	for (int i = 0; i < 96 && n < 1900; i++) {   // what on the stack points into the program: the calls
		void * v = stack[i];
		if ((char *)v >= p32_image && (char *)v < p32_image + p32_image_bytes) n += wsprintfA(text + n, "  %p\r\n", v);
	}
	HANDLE file = CreateFileA("p32-fault.txt", GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
	DWORD wrote;
	WriteFile(file, text, n, &wrote, nullptr);
	CloseHandle(file);
	return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

// The program's entry (build.py links with /entry:HostEntry).
extern "C" int HostEntry() {
	// The arena is 2 GB of address space the host allocates in (lowmem.cpp), not a block of its own: Windows places
	// each allocation in it by the bounds it is given. It starts at 8 GB, above the image and below Windows' own
	// libraries, where a process has nothing of its own.
	p32_arena = (char *)0x200000000ull;
	p32_image = (char *)&__ImageBase;
	p32_image_bytes = ((IMAGE_NT_HEADERS *)(p32_image + __ImageBase.e_lfanew))->OptionalHeader.SizeOfImage;
	AddVectoredExceptionHandler(1, EarlyFault);
	Fixups();
	const SIZE_T STACK_BYTES = 1 << 20;
	// the C runtime has not started: HostLowAlloc (lowmem.cpp), which counts on it, is not called yet
	MEM_ADDRESS_REQUIREMENTS where = {};
	where.LowestStartingAddress = p32_arena + 0x10000;
	where.HighestEndingAddress = p32_arena + P32_ARENA_BYTES - 1;
	MEM_EXTENDED_PARAMETER parameter = {};
	parameter.Type = MemExtendedParameterAddressRequirements;
	parameter.Pointer = &where;
	typedef void * (WINAPI * VirtualAlloc2Type)(HANDLE, void *, SIZE_T, ULONG, ULONG, MEM_EXTENDED_PARAMETER *, ULONG);
	VirtualAlloc2Type allocate = (VirtualAlloc2Type)GetProcAddress(GetModuleHandleA("kernelbase.dll"), "VirtualAlloc2");
	char * stack = allocate ? (char *)allocate(GetCurrentProcess(), nullptr, STACK_BYTES, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, &parameter, 1) : nullptr;
	if (!stack) ExitProcess(3);
	NT_TIB * tib = (NT_TIB *)NtCurrentTeb();
	tib->StackBase = stack + STACK_BYTES;
	tib->StackLimit = stack;
	*(void **)((char *)tib + 0x1478) = stack;   // the stack's whole allocation, as lowmem.cpp tells Windows of a thread's
	DWORD result = 0;
	HostCallOnStack(stack + STACK_BYTES - 64, Runtime, nullptr, &result);
	ExitProcess(result);
}
#endif
