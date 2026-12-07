// JSRF_PROFILE=1: samples where the game thread is, a thousand times a second, and every five seconds writes
// profile.txt beside the executable: one "address count" a line, most first, which tools/profile.py names with the map.
// Only the samples since the last JSRF_PROFILE_SKIP seconds (default 15) after start are counted, past the loading.
#include <windows.h>
#include <mmsystem.h>
#include <process.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <unordered_map>
#include <vector>

static HANDLE s_thread;

// The first word on the stack that is an address in the executable, as a return address into it is; 0 if none.
static DWORD ReturnInto(const DWORD * stack, DWORD exeEnd) {
	__try {
		for (int i = 0; i < 2048; i++)
			if (stack[i] >= 0x401000 && stack[i] < exeEnd) return stack[i];
	} __except (1) {}
	return 0;
}

#if defined(_M_X64)
#define CONTEXT_PC(c) (c).Rip
#define CONTEXT_STACK(c) (c).Rsp
#else
#define CONTEXT_PC(c) (c).Eip
#define CONTEXT_STACK(c) (c).Esp
#endif

static unsigned __stdcall Sampler(void *) {
	const char * skipText = getenv("JSRF_PROFILE_SKIP");
	DWORD skip = (skipText ? atoi(skipText) : 15) * 1000, start = GetTickCount(), written = start;
	std::unordered_map<DWORD, unsigned> counts, callers;
	DWORD exeEnd = 0x401000;
	{
		const BYTE * base = (const BYTE *)GetModuleHandleA(nullptr);
		const IMAGE_NT_HEADERS * nt = (const IMAGE_NT_HEADERS *)(base + ((const IMAGE_DOS_HEADER *)base)->e_lfanew);
		// return addresses are in the code
		exeEnd = (DWORD)(size_t)base + nt->OptionalHeader.BaseOfCode + nt->OptionalHeader.SizeOfCode;
	}
	unsigned total = 0;
	timeBeginPeriod(1);
	for (;;) {
		Sleep(1);
		DWORD now = GetTickCount();
		if (now - start < skip) continue;
		if (SuspendThread(s_thread) == (DWORD)-1) continue;
		// Nothing is allocated while the game thread is stopped: it may be stopped inside malloc, holding the heap's
		// lock, and a sampler that then waits for that lock never resumes it. The maps are added to after.
		CONTEXT context = {};
		context.ContextFlags = CONTEXT_CONTROL;
		bool sampled = GetThreadContext(s_thread, &context) != 0;
		DWORD caller = 0;
		// outside the executable: the first return address into it on the stack, counted as "caller"
		if (sampled && (CONTEXT_PC(context) < 0x401000 || CONTEXT_PC(context) >= exeEnd))
			caller = ReturnInto((const DWORD *)(size_t)CONTEXT_STACK(context), exeEnd);   // the low halves of its 8-byte slots: the exe is below 4 GB
		ResumeThread(s_thread);
		if (sampled) {
			counts[(DWORD)CONTEXT_PC(context)]++;
			total++;
			if (caller) callers[caller]++;
		}
		if (now - written >= 5000) {
			written = now;
			std::vector<std::pair<DWORD, unsigned>> sorted(counts.begin(), counts.end());
			std::sort(sorted.begin(), sorted.end(), [](auto & a, auto & b) { return a.second > b.second; });
			char path[MAX_PATH];
			GetModuleFileNameA(nullptr, path, MAX_PATH);
			char * slash = strrchr(path, '\\');
			if (slash) strcpy(slash + 1, "profile.txt");
			if (FILE * f = fopen(path, "w")) {
				fprintf(f, "total %u\n", total);
				for (auto & [address, count] : sorted) fprintf(f, "%08lx %u\n", (unsigned long)address, count);
				for (auto & [address, count] : callers) fprintf(f, "caller %08lx %u\n", (unsigned long)address, count);
				// the modules, for the addresses outside the executable
				HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, 0);
				MODULEENTRY32 module = { sizeof module };
				for (BOOL more = Module32First(snapshot, &module); more; more = Module32Next(snapshot, &module))
					fprintf(f, "module %08lx %08lx %s\n", (unsigned long)(size_t)module.modBaseAddr, module.modBaseSize, module.szModule);
				CloseHandle(snapshot);
				fclose(f);
			}
		}
	}
}

void HostProfileStart(HANDLE gameThread) {
	if (!getenv("JSRF_PROFILE") || s_thread) return;
	s_thread = gameThread;
	CloseHandle((HANDLE)_beginthreadex(nullptr, 0, Sampler, nullptr, 0, nullptr));
}
