#include <windows.h>
#ifdef _WIN32
#include <dbghelp.h>
#include <tlhelp32.h>
#else
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#endif
#endif
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

// The last lines logged, for a report (F12): RECENT of them, the oldest overwritten first.
static const int RECENT = 200;
static char s_recent[RECENT][256];
static int s_recentNext;
static SRWLOCK s_recentLock = SRWLOCK_INIT;

void HostRecentLog(FILE * out) {
	AcquireSRWLockExclusive(&s_recentLock);
	for (int i = 0; i < RECENT; i++) {
		const char * line = s_recent[(s_recentNext + i) % RECENT];
		if (*line) fprintf(out, "%s\n", line);
	}
	ReleaseSRWLockExclusive(&s_recentLock);
}

// jsrf.log is this run's; the last run's is moved first to logs\jsrf-<when it was last written>.log, and the oldest
// there past KEPT are deleted
static FILE * OpenLog() {
	const int KEPT = 50;
	WIN32_FILE_ATTRIBUTE_DATA data;
	if (GetFileAttributesExA("jsrf.log", GetFileExInfoStandard, &data)) {
		CreateDirectoryA("logs", nullptr);
		FILETIME local;
		SYSTEMTIME t;
		FileTimeToLocalFileTime(&data.ftLastWriteTime, &local);
		FileTimeToSystemTime(&local, &t);
		char name[MAX_PATH];
		snprintf(name, sizeof name, "logs\\jsrf-%04d-%02d-%02d_%02d-%02d-%02d.log", t.wYear, t.wMonth, t.wDay, t.wHour,
		         t.wMinute, t.wSecond);
		MoveFileExA("jsrf.log", name, MOVEFILE_REPLACE_EXISTING);
		// the names sort by time: the first ones are the oldest
		static char found[512][MAX_PATH];
		int count = 0;
		WIN32_FIND_DATAA entry;
		HANDLE find = FindFirstFileA("logs\\jsrf-*.log", &entry);
		if (find != INVALID_HANDLE_VALUE) {
			do snprintf(found[count++], MAX_PATH, "logs\\%s", entry.cFileName);
			while (count < 512 && FindNextFileA(find, &entry));
			FindClose(find);
		}
		qsort(found, count, MAX_PATH, [](const void * a, const void * b) { return strcmp((const char *)a, (const char *)b); });
		for (int i = 0; i < count - KEPT; i++) DeleteFileA(found[i]);
	}
	return fopen("jsrf.log", "w");
}

static void Print(const char * format, va_list args) {
	static FILE * file = OpenLog();
	char line[2048];
	vsnprintf(line, sizeof line, format, args);
	AcquireSRWLockExclusive(&s_recentLock);
	snprintf(s_recent[s_recentNext], sizeof s_recent[0], "%s", line);
	s_recentNext = (s_recentNext + 1) % RECENT;
	ReleaseSRWLockExclusive(&s_recentLock);
	printf("%s\n", line);
	fflush(stdout);
	if (file) {
		fprintf(file, "%s\n", line);
		fflush(file);
	}
}

void HostLog(const char * format, ...) {
	va_list args;
	va_start(args, format);
	Print(format, args);
	va_end(args);
}

// For the C units of src/ (CRI): one line, as it is
extern "C" void HostLogLine(const char * line) {
	HostLog("%s", line);
}

void HostFatal(const char * format, ...) {
	va_list args;
	va_start(args, format);
	Print(format, args);
	va_end(args);
	ExitProcess(1);
}

#ifdef _WIN32
static void Describe(void * address) {
	HANDLE process = GetCurrentProcess();
	char buffer[sizeof(SYMBOL_INFO) + 512] = {};
	SYMBOL_INFO * symbol = (SYMBOL_INFO *)buffer;
	symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
	symbol->MaxNameLen = 511;
	DWORD64 offset = 0;
	char module[MAX_PATH] = "?";
	HMODULE handle = nullptr;
	if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	                       (const char *)address, &handle)) {
		GetModuleFileNameA(handle, module, MAX_PATH);
		if (const char * slash = strrchr(module, '\\')) memmove(module, slash + 1, strlen(slash));
	}
	if (SymFromAddr(process, (DWORD64)(DWORD_PTR)address, &offset, symbol))
		HostLog("  %p %s!%s+0x%llx", address, module, symbol->Name, offset);
	else
		HostLog("  %p %s", address, module);
}

#if defined(_M_X64)
// The return addresses of the context's frames, by the unwind data of x64 (no symbol handler, which can wait on a
// lock the stuck thread holds).
static int Frames(CONTEXT context, DWORD64 * out, int most) {
	int n = 0;
	while (n < most && context.Rip) {
		out[n++] = context.Rip;
		DWORD64 base = 0;
		RUNTIME_FUNCTION * function = RtlLookupFunctionEntry(context.Rip, &base, nullptr);
		if (!function) {
			// a leaf: the return address is at the stack pointer
			if (!ReadProcessMemory(GetCurrentProcess(), (void *)context.Rsp, &context.Rip, 8, nullptr)) break;
			context.Rsp += 8;
			continue;
		}
		void * data = nullptr;
		DWORD64 frame = 0;
		RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, function, &context, &data, &frame, nullptr);
	}
	return n;
}
#define CONTEXT_IP(c) (c).Rip
#define CONTEXT_SP(c) (c).Rsp
#else
// x86 (jsrf_x86.exe): the instruction pointer, then the values on the stack that point into the executable's code,
// the likely return addresses (VC7's game code keeps no frame pointer to follow).
static int Frames(CONTEXT context, DWORD64 * out, int most) {
	int n = 0;
	out[n++] = context.Eip;
	HMODULE module = GetModuleHandleA(nullptr);
	IMAGE_NT_HEADERS * nt = (IMAGE_NT_HEADERS *)((char *)module + ((IMAGE_DOS_HEADER *)module)->e_lfanew);
	DWORD low = (DWORD)module + nt->OptionalHeader.BaseOfCode, high = low + nt->OptionalHeader.SizeOfCode;
	DWORD * sp = (DWORD *)context.Esp;
	for (int i = 0; i < 4096 && n < most; i++) {
		DWORD value;
		if (!ReadProcessMemory(GetCurrentProcess(), sp + i, &value, 4, nullptr)) break;
		if (value >= low && value < high) out[n++] = value;
	}
	return n;
}
#define CONTEXT_IP(c) (c).Eip
#define CONTEXT_SP(c) (c).Esp
#endif

static void Walk(const CONTEXT & context) {
	HANDLE process = GetCurrentProcess();
	static bool symbols;
	if (!symbols) {
		SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
		SymInitialize(process, nullptr, TRUE);
		symbols = true;
	}
	DWORD64 frames[32];
	int n = Frames(context, frames, 32);
	HostLog(" frames:");
	for (int i = 0; i < n; i++) Describe((void *)frames[i]);
}

// Where the thread is, when it has stopped presenting.
void HostDumpThread(void * thread) {
	CONTEXT context = {};
	context.ContextFlags = CONTEXT_FULL;
	SuspendThread(thread);
	bool got = GetThreadContext(thread, &context) != 0;
	DWORD64 frames[24];
	int n = got ? Frames(context, frames, 24) : 0;
	ResumeThread(thread);
	if (!got) {
		HostLog("  no context (%lu)", GetLastError());
		return;
	}
	// raw addresses, for the map
	HostLog("  ip %016llx sp %016llx", (DWORD64)CONTEXT_IP(context), (DWORD64)CONTEXT_SP(context));
	HostLog(" frames:");
	for (int i = 0; i < n; i++) HostLog("  %016llx", frames[i]);
}

// Every thread but the caller, with its suspend count.
void HostDumpOtherThreads() {
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	THREADENTRY32 entry = { sizeof entry };
	for (BOOL more = Thread32First(snapshot, &entry); more; more = Thread32Next(snapshot, &entry)) {
		if (entry.th32OwnerProcessID != GetCurrentProcessId() || entry.th32ThreadID == GetCurrentThreadId()) continue;
		HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, entry.th32ThreadID);
		if (!thread) continue;
		DWORD count = SuspendThread(thread);
		ResumeThread(thread);
		HostLog("thread %lu, suspended %lu, priority %d:", entry.th32ThreadID, count, GetThreadPriority(thread));
		HostDumpThread(thread);
		CloseHandle(thread);
	}
	CloseHandle(snapshot);
	snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
	MODULEENTRY32 module = { sizeof module };
	for (BOOL more = Module32First(snapshot, &module); more; more = Module32Next(snapshot, &module))
		HostLog("module %p %08lx %s", module.modBaseAddr, module.modBaseSize, module.szModule);
	CloseHandle(snapshot);
}

static LONG WINAPI Crash(EXCEPTION_POINTERS * info) {
	static bool once;
	if (once) return EXCEPTION_EXECUTE_HANDLER;
	once = true;
	EXCEPTION_RECORD * record = info->ExceptionRecord;
	CONTEXT context = *info->ContextRecord;
	HostLog("CRASH %08lx at %p, access %p", record->ExceptionCode, record->ExceptionAddress,
	        record->NumberParameters > 1 ? (void *)record->ExceptionInformation[1] : nullptr);
#if defined(_M_X64)
	HostLog("  rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx rbp=%llx rsp=%llx", context.Rax,
	        context.Rbx, context.Rcx, context.Rdx, context.Rsi, context.Rdi, context.Rbp, context.Rsp);
#else
	HostLog("  eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx ebp=%08lx esp=%08lx", context.Eax,
	        context.Ebx, context.Ecx, context.Edx, context.Esi, context.Edi, context.Ebp, context.Esp);
#endif
	Walk(context);
	return EXCEPTION_EXECUTE_HANDLER;
}

static struct CrashInstaller {
	CrashInstaller() {
		SetUnhandledExceptionFilter(Crash);
#ifdef JET_WIDE
		// a heap corruption or a fast fail ends the process without the unhandled filter: look at it first
		AddVectoredExceptionHandler(1, [](EXCEPTION_POINTERS * info) -> LONG {
			DWORD code = info->ExceptionRecord->ExceptionCode;
			if (code == 0xC0000374 || code == 0xC0000409 || code == 0xC00000FD) Crash(info);
			return EXCEPTION_CONTINUE_SEARCH;
		});
#endif
	}
} installer;
#else

// The other systems: a thread cannot be looked at from outside as Windows lets one be, so the watchdog's dump says
// only that; a debugger attached to the process shows where each thread is.
void HostDumpThread(void *) { HostLog("  (a thread's frames are not read from outside on this system)"); }
void HostDumpOtherThreads() {}

extern "C" char * p32_arena, * p32_image;   // posix/memory.cpp

// A fault: the signal, the address it was at, and the frames as offsets into the program's image, which is loaded
// somewhere else each run (the program's symbols give the function of an offset). Then the system's own handling,
// which ends the program.
static void Crash(int signal, siginfo_t * info, void * context) {
	static volatile LONG once;
	if (!InterlockedExchange(&once, 1)) {
		HostLog("CRASH signal %d, access %p; image %p, arena %p", signal, info->si_addr, p32_image, p32_arena);
#if defined(__linux__) && defined(__x86_64__)
		greg_t * r = ((ucontext_t *)context)->uc_mcontext.gregs;
		HostLog("  rip=%llx (image+%llx) rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx rbp=%llx rsp=%llx", (long long)r[REG_RIP],
		        (long long)r[REG_RIP] - (long long)(size_t)p32_image, (long long)r[REG_RAX], (long long)r[REG_RBX], (long long)r[REG_RCX],
		        (long long)r[REG_RDX], (long long)r[REG_RSI], (long long)r[REG_RDI], (long long)r[REG_RBP], (long long)r[REG_RSP]);
		HostLog("  r8=%llx r9=%llx r10=%llx r11=%llx r12=%llx r13=%llx r14=%llx r15=%llx", (long long)r[REG_R8], (long long)r[REG_R9],
		        (long long)r[REG_R10], (long long)r[REG_R11], (long long)r[REG_R12], (long long)r[REG_R13], (long long)r[REG_R14], (long long)r[REG_R15]);
#endif
#if defined(__GLIBC__) || defined(__APPLE__)
		void * frames[32];
		int n = backtrace(frames, 32);
		HostLog(" frames:");
		for (int i = 0; i < n; i++) HostLog("  %p image+%llx", frames[i], (long long)((char *)frames[i] - p32_image));
#endif
	}
	struct sigaction standard = {};
	standard.sa_handler = SIG_DFL;
	sigaction(signal, &standard, nullptr);
	raise(signal);
}

// The handler runs on a stack of its own: the fault may be the game's stack running out.
static struct CrashInstaller {
	CrashInstaller() {
		static char stack[1 << 16];
		stack_t alternate = {};
		alternate.ss_sp = stack;
		alternate.ss_size = sizeof stack;
		sigaltstack(&alternate, nullptr);
		struct sigaction action = {};
		action.sa_sigaction = Crash;
		action.sa_flags = SA_SIGINFO | SA_ONSTACK;
		sigemptyset(&action.sa_mask);
		for (int signal : { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT }) sigaction(signal, &action, nullptr);
	}
} installer;
#endif
