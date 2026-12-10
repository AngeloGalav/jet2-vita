// Line coverage, for tests (tools/tour.py): which lines of the game's own source a run carried out.
//
// JSRF_COVER=file names the points: the address of the first instruction of every line of the game's units, as the
// executable's line records give them (tools/tour.py reads them from the .pdb). As the process starts, each point's
// first byte becomes a breakpoint (int3). The first time the game reaches one, the trap lands in the handler below,
// which puts the instruction's byte back, marks the point and lets the game go on, as if nothing had stopped it; the
// point never traps again. A run so pays one trap per line it reaches, once, whatever it does after: a few seconds over
// a long run at the most.
//
// What was reached is written to JSRF_COVER_OUT (cover.hits in the run's folder by default), a byte per point in the
// order of the file, 1 for reached; every half second, and when the game ends by any of its ways (HostLogEnded).
//
// The points file: "JCOV", the executable's link time (its PE header's TimeDateStamp, so a file made for another build
// is refused), the number of points, then each point's offset from the image's base, all 32-bit, rising.
#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "host.h"

static uint8_t * s_base;      // the image
static uint32_t * s_points;   // offsets, rising
static uint8_t * s_saved;     // each point's own first byte
static volatile uint8_t * s_hit;
static uint32_t s_count;
static char s_out[MAX_PATH];
static SRWLOCK s_writing = SRWLOCK_INIT;
static char s_said[512];   // what Start found, logged by the writer: the log is not to be opened before main

static void Write() {
	if (!s_count) return;
	AcquireSRWLockExclusive(&s_writing);
	char temp[MAX_PATH + 4];
	snprintf(temp, sizeof temp, "%s.tmp", s_out);
	if (FILE * file = fopen(temp, "wb")) {
		fwrite((const void *)s_hit, 1, s_count, file);
		fclose(file);
		MoveFileExA(temp, s_out, MOVEFILE_REPLACE_EXISTING);
	}
	ReleaseSRWLockExclusive(&s_writing);
}

void HostCoverWrite() { Write(); }

static LONG CALLBACK Trap(EXCEPTION_POINTERS * info) {
	if (info->ExceptionRecord->ExceptionCode != EXCEPTION_BREAKPOINT) return EXCEPTION_CONTINUE_SEARCH;
	uint8_t * at = (uint8_t *)info->ExceptionRecord->ExceptionAddress;
	if (at < s_base || at - s_base >= 0x80000000ll) return EXCEPTION_CONTINUE_SEARCH;
	uint32_t offset = (uint32_t)(at - s_base);
	uint32_t low = 0, high = s_count;
	while (low < high) {
		uint32_t middle = (low + high) / 2;
		if (s_points[middle] < offset) low = middle + 1;
		else high = middle;
	}
	if (low == s_count || s_points[low] != offset) return EXCEPTION_CONTINUE_SEARCH;
	// (two threads may meet the same point: each puts the same byte back, and the second finds it there already)
	*at = s_saved[low];
	FlushInstructionCache(GetCurrentProcess(), at, 1);
	s_hit[low] = 1;
	info->ContextRecord->Rip = (DWORD64)at;
	return EXCEPTION_CONTINUE_EXECUTION;
}

static DWORD WINAPI Writer(void *) {
	Sleep(500);
	HostLog("%s", s_said);
	for (;;) {
		Sleep(500);
		Write();
	}
}

static void Start() {
	const char * path = getenv("JSRF_COVER");
	if (!path) return;
	FILE * file = fopen(path, "rb");
	if (!file) {
		fprintf(stderr, "cover: no points file %s\n", path);
		return;
	}
	s_base = (uint8_t *)GetModuleHandleA(nullptr);
	IMAGE_NT_HEADERS * nt = (IMAGE_NT_HEADERS *)(s_base + ((IMAGE_DOS_HEADER *)s_base)->e_lfanew);
	uint32_t header[3] = {};
	if (fread(header, 4, 3, file) != 3 || memcmp(header, "JCOV", 4) || header[1] != nt->FileHeader.TimeDateStamp) {
		fprintf(stderr, "cover: %s is not this build's points (link time %08lx)\n", path, nt->FileHeader.TimeDateStamp);
		fclose(file);
		return;
	}
	uint32_t count = header[2];
	s_points = (uint32_t *)malloc(count * 4ull);
	s_saved = (uint8_t *)malloc(count);
	s_hit = (uint8_t *)calloc(count, 1);
	if (fread(s_points, 4, count, file) != count) {
		fprintf(stderr, "cover: %s is cut short\n", path);
		fclose(file);
		return;
	}
	fclose(file);
	const char * out = getenv("JSRF_COVER_OUT");
	snprintf(s_out, sizeof s_out, "%s", out ? out : "cover.hits");
	// every point inside the image's code: the sections that can be run
	IMAGE_SECTION_HEADER * section = IMAGE_FIRST_SECTION(nt);
	uint32_t textFrom = 0, textTo = 0;
	for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
		if (!memcmp(section->Name, ".text", 6)) textFrom = section->VirtualAddress, textTo = section->VirtualAddress + section->Misc.VirtualSize;
	DWORD was;
	if (!textTo || !VirtualProtect(s_base + textFrom, textTo - textFrom, PAGE_EXECUTE_READWRITE, &was)) {
		fprintf(stderr, "cover: the code cannot be written\n");
		return;
	}
	AddVectoredExceptionHandler(1, Trap);
	uint32_t placed = 0;
	for (uint32_t i = 0; i < count; i++) {
		if (s_points[i] < textFrom || s_points[i] >= textTo) continue;
		s_saved[i] = s_base[s_points[i]];
		s_base[s_points[i]] = 0xCC;
		placed++;
	}
	FlushInstructionCache(GetCurrentProcess(), s_base + textFrom, textTo - textFrom);
	s_count = count;
	Write();
	snprintf(s_said, sizeof s_said, "cover: %u points of %s", placed, path);
	CreateThread(nullptr, 0, Writer, nullptr, 0, nullptr);
}

// Before main, with the image's other static objects (the game's may be made before or after)
static struct CoverStarter { CoverStarter() { Start(); } } s_starter;
#elif defined(JET2_COVER)
#include <stdlib.h>
#include <string.h>
// On a Mac the game is built for it instead (build.py --cover, clang's -fprofile-instr-generate, jsrf_cover): its
// counters go to LLVM_PROFILE_FILE, which tools/tour.py names in continuous mode (%c), so a run that crashes keeps
// them too, and there is nothing to write; otherwise they are written as the game ends.
extern "C" int __llvm_profile_write_file(void);
void HostCoverWrite() {
	const char * file = getenv("LLVM_PROFILE_FILE");
	if (!(file && strstr(file, "%c"))) __llvm_profile_write_file();
}
#else
void HostCoverWrite() {}
#endif
