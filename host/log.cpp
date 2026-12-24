#ifdef __vita__
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#endif
#include <windows.h>
#ifdef _WIN32
#include <dbghelp.h>
#include <tlhelp32.h>
#else
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
#if defined(__GLIBC__) || defined(__APPLE__) || defined(__ANDROID__)
#include <execinfo.h>
#endif
#include <sys/utsname.h>
#ifdef __APPLE__
#include <sys/sysctl.h>
#endif
#endif
#ifdef __ANDROID__
#include <android/log.h>
#endif
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <sys/stat.h>
#include <algorithm>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>
#include "host.h"
#include "video.h"
#include "inputlog.h"

namespace fs = std::filesystem;

// The last lines logged, for a report (F12): RECENT of them, the oldest overwritten first.
static const int RECENT = 200;
static char s_recent[RECENT][256];
static int s_recentNext;
static SRWLOCK s_recentLock = SRWLOCK_INIT;

// The flight recorder: the last EVENTS of the small things the game does, too many for the log (each file opened,
// each large block of memory taken and given back, each kind of sound buffer, the missions' files), kept in memory
// with the game's clock and the thread, and written into the log only when the game crashes (Report) and into F12's
// report. A line is a few hundred nanoseconds; nothing goes to the disk.
#ifdef PORT_RELEASE   // (a released Vita build records and logs nothing: Print)
static const LONG EVENTS = 1, GAME_EVENTS = 1, FRAMES = 1;
#else
static const LONG EVENTS = 2048, GAME_EVENTS = 4096, FRAMES = 1024;   // powers of 2
#endif
static char s_events[EVENTS][128];
static volatile LONG s_eventNext;
double HostGameSeconds();   // host/device.cpp

void HostEvent(const char * format, ...) {
#ifndef PORT_RELEASE
	char * line = s_events[(InterlockedIncrement(&s_eventNext) - 1) & (EVENTS - 1)];
	int n = snprintf(line, sizeof s_events[0], "%9.3f %5lu ", HostGameSeconds(), GetCurrentThreadId());
	va_list args;
	va_start(args, format);
	vsnprintf(line + n, sizeof s_events[0] - n, format, args);
	va_end(args);
#endif
}

// A ring's lines, the oldest first, each given to put (a crash's report logs them; F12's writes them to its file)
template <size_t W, class Put> static void Each(char (*ring)[W], LONG size, LONG next, Put put) {
	for (LONG i = next > size ? next - size : 0; i < next; i++)
		if (ring[i & (size - 1)][0]) put(ring[i & (size - 1)]);
}
template <class Put> static void Events(Put put) { Each(s_events, EVENTS, s_eventNext, put); }

// The game's ring: what the game's flow did, apart from the memory and the files above so that a load does not push it
// out. Each change of a global, each action with an id made or gone (the menus, the missions, the players), a menu's
// choices: GAME_EVENTS of them, with the game's clock and its tick.
unsigned long HostTicks();   // host/device.cpp
static char s_game[GAME_EVENTS][112];
static volatile LONG s_gameNext;
void HostGameEvent(const char * format, ...) {
#ifndef PORT_RELEASE
	char * line = s_game[(InterlockedIncrement(&s_gameNext) - 1) & (GAME_EVENTS - 1)];
	int n = snprintf(line, sizeof s_game[0], "%9.3f %7lu ", HostGameSeconds(), HostTicks());
	va_list args;
	va_start(args, format);
	vsnprintf(line + n, sizeof s_game[0] - n, format, args);
	va_end(args);
#endif
}

// The frames' ring: a line for each of the last FRAMES 60 Hz frames (17 seconds), which says where the game was and
// what the player and their pad were doing: the clock and tick, the flow (HostFlowState), chapter, mission and
// character, the first pad as the game was given it (buttons, sticks, the eight pressures), then the game's own words
// (HostFrameState in src/JSRF/Mission/CMission.cpp: the mission's state and the first player's).
int HostFlowState();                                              // host/start.cpp
void HostWhere(int * chapter, int * mission, int * character);
extern "C" int HostFrameState(char * out, int size);
extern "C" void HostGameState(void (*put)(const char * line));    // src/JSRF/Event/HostGlue.cpp
extern "C" void HostHeapCheck(void (*put)(const char * line));    // host/crt.cpp: the blocks written past their end
static char s_frames[FRAMES][400];
static volatile LONG s_frameNext;
void HostFrameRecord() {
#ifndef PORT_RELEASE
	static unsigned long last;
	unsigned long tick = HostTicks();
	if (tick - last < (unsigned long)(g_options.logic / 60)) return;
	last = tick;
	char * line = s_frames[(InterlockedIncrement(&s_frameNext) - 1) & (FRAMES - 1)];
	int chapter = 0, mission = 0, character = 0;
	HostWhere(&chapter, &mission, &character);
	LogPad pad = InputLogShown(0);
	int n = snprintf(line, sizeof s_frames[0], "%9.3f %7lu flow %d at %d/%d/%d pad %04x %d %d %d %d", HostGameSeconds(), tick, HostFlowState(),
	                 chapter, mission, character, pad.buttons, pad.lx, pad.ly, pad.rx, pad.ry);
	for (int i = 0; i < 8; i++) n += snprintf(line + n, sizeof s_frames[0] - n, "%c%u", i ? ',' : ' ', pad.analog[i]);
	n += snprintf(line + n, sizeof s_frames[0] - n, "; ");
	HostFrameState(line + n, (int)sizeof s_frames[0] - n);
#endif
}

// All of it, for a crash's report and F12's: the game's state now, then the three rings
template <class Put> static void Recorder(Put put) {
#ifdef __vita__   // (no thread-local storage on the Vita: vita-elf-create cannot relocate it)
	static void * s_put;
#else
	static thread_local void * s_put;
#endif
	s_put = &put;
	HostGameState([](const char * line) { (*(Put *)s_put)(line); });
	HostHeapCheck([](const char * line) { (*(Put *)s_put)(line); });
	put("the last frames (game seconds, tick, flow, chapter/mission/character, pad 1: buttons lx ly rx ry pressures; the game):");
	Each(s_frames, FRAMES, s_frameNext, put);
	put("the game's last events (game seconds, tick):");
	Each(s_game, GAME_EVENTS, s_gameNext, put);
	put("the last events of memory and files (game seconds, thread):");
	Events(put);
}

void HostRecentLog(FILE * out) {
	AcquireSRWLockExclusive(&s_recentLock);
	for (int i = 0; i < RECENT; i++) {
		const char * line = s_recent[(s_recentNext + i) % RECENT];
		if (*line) fprintf(out, "%s\n", line);
	}
	ReleaseSRWLockExclusive(&s_recentLock);
	fprintf(out, "\n");
	Recorder([out](const char * line) { fprintf(out, "%s\n", line); });
}

// The line a run's log ends with when the game closed as it should (HostLogEnded). A log without it was cut short: a
// crash, the process ended from outside, or the machine went down.
static const char ENDED[] = "ended: ";

// A crash's log carries the run's input recording (host/inputlog.cpp: the build, the settings, the saves as they were
// and every press), so that the one file a player sends is enough to play the run again. Report appends it as the game crashes; the log of a run that was cut short with no report gets it from the
// next start (OpenLog). Past RECORDING_MOST bytes the oldest presses are left out.
static const size_t RECORDING_MOST = 6u << 20;
static const char RECORDING[] = "RECORDING ";
static char s_session[160];    // the last run's recording, by name (ReadEnding)
static bool s_recorded;        // and whether its log has it already

// Whether the log at path ends with the ENDED line, and whether it has a CRASH line
static void ReadEnding(const char * path, bool * ended, bool * crash) {
	*ended = *crash = false;
	s_session[0] = 0, s_recorded = false;
	FILE * file = fopen(path, "rb");
	if (!file) return;
	static char text[1 << 16];
	char last[512] = "";
	while (fgets(text, sizeof text, file)) {
		if (!strncmp(text, "CRASH ", 6)) *crash = true;
		if (!strncmp(text, RECORDING, sizeof RECORDING - 1)) s_recorded = true;
		if (!strncmp(text, "input logging to ", 17)) {
			const char * name = text + 17;
			for (const char * c = name; *c; c++) if (*c == '\\' || *c == '/') name = c + 1;
			snprintf(s_session, sizeof s_session, "%s", name);
			s_session[strcspn(s_session, "\r\n")] = 0;
		}
		if (text[0] != '\r' && text[0] != '\n') snprintf(last, sizeof last, "%s", text);
	}
	fclose(file);
	*ended = !strncmp(last, ENDED, sizeof ENDED - 1);
}

// The last run's recording, appended to its log (the one cut short, now at path) unless it is there already
static void AddRecording(const char * path) {
	if (s_recorded || !s_session[0]) return;
	if (FILE * file = fopen(path, "a")) {
		InputLogCopy(s_session, file, RECORDING_MOST);
		fclose(file);
	}
}

#ifndef JET2_VERSION
#define JET2_VERSION "?"
#endif

const char * HostIniPath();   // host/window.cpp

// The machine, for a log's header: the system, the processor and the memory
#ifdef _WIN32
// A value of the registry under HKEY_LOCAL_MACHINE: "" or 0 when missing
static void RegistryText(const char * key, const char * value, char * out, DWORD size) {
	out[0] = 0;
	if (RegGetValueA(HKEY_LOCAL_MACHINE, key, value, RRF_RT_REG_SZ, nullptr, out, &size) != ERROR_SUCCESS) out[0] = 0;
}
static DWORD RegistryNumber(const char * key, const char * value) {
	DWORD number = 0, size = sizeof number;
	RegGetValueA(HKEY_LOCAL_MACHINE, key, value, RRF_RT_REG_DWORD, nullptr, &number, &size);
	return number;
}
// The machine, in two lines: its system, and its processor and memory (the log's header, and the online world's
// report of this machine: host/online.cpp)
static std::string MachineText() {
	// Windows: its name says 10 on 11 too, so 11 is told by the build
	const char * nt = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
	char product[128], display[64], build[32], text[512];
	RegistryText(nt, "ProductName", product, sizeof product);
	RegistryText(nt, "DisplayVersion", display, sizeof display);
	RegistryText(nt, "CurrentBuildNumber", build, sizeof build);
	if (atoi(build) >= 22000 && !strncmp(product, "Windows 10", 10)) memcpy(product + 8, "11", 2);
	int at = snprintf(text, sizeof text, "%s %s, build %s.%lu%s\n", product, display, build, RegistryNumber(nt, "UBR"),
	                  GetModuleHandleA("ntdll.dll") && GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version") ? " (Wine)" : "");
	char cpu[128];
	RegistryText("HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString", cpu, sizeof cpu);
	for (size_t n = strlen(cpu); n && cpu[n - 1] == ' '; n--) cpu[n - 1] = 0;   // (some pad it with spaces)
	MEMORYSTATUSEX memory = { sizeof memory };
	GlobalMemoryStatusEx(&memory);
	snprintf(text + at, sizeof text - at, "%s, %lu threads; memory %.1f GB, %.1f GB free\n", cpu, GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),
	         memory.ullTotalPhys / 1073741824.0, memory.ullAvailPhys / 1073741824.0);
	return text;
}
#else
static std::string MachineText() {
	char text[512] = "";
	int at = 0;
	struct utsname name;
	char system[96] = "";
#ifndef __APPLE__
	if (FILE * info = fopen("/etc/os-release", "r")) {
		char line[256];
		while (fgets(line, sizeof line, info))
			if (sscanf(line, "PRETTY_NAME=\"%80[^\"\r\n]", system) == 1) { strcat(system, ", "); break; }
		fclose(info);
	}
#endif
	if (!uname(&name)) at = snprintf(text, sizeof text, "%s%s %s, %s\n", system, name.sysname, name.release, name.machine);
	char cpu[128] = "a processor";
	unsigned long long memory = 0;
#ifdef __APPLE__
	size_t size = sizeof cpu;
	sysctlbyname("machdep.cpu.brand_string", cpu, &size, nullptr, 0);
	size = sizeof memory;
	sysctlbyname("hw.memsize", &memory, &size, nullptr, 0);
#else
	// (an Intel's or AMD's name; an ARM's chip, where its kernel says it)
	if (FILE * info = fopen("/proc/cpuinfo", "r")) {
		char line[256];
		while (fgets(line, sizeof line, info)) {
			const char * colon = strchr(line, ':');
			if (!colon || (strncmp(line, "model name", 10) && strncmp(line, "Hardware", 8))) continue;
			snprintf(cpu, sizeof cpu, "%s", colon + 1 + (colon[1] == ' '));
			cpu[strcspn(cpu, "\r\n")] = 0;
			break;
		}
		fclose(info);
	}
	memory = (unsigned long long)sysconf(_SC_PHYS_PAGES) * (unsigned long long)sysconf(_SC_PAGESIZE);
#endif
	snprintf(text + at, sizeof text - at, "%s, %ld threads; memory %.1f GB\n", cpu, sysconf(_SC_NPROCESSORS_ONLN), memory / 1073741824.0);
	return text;
}
#endif

char g_card[128];

void HostMachine(char * text, size_t size) {
	std::string machine = MachineText();
	while (!machine.empty() && machine.back() == '\n') machine.pop_back();
	std::replace(machine.begin(), machine.end(), '\n', ';');
	snprintf(text, size, "%s; %s", g_card[0] ? g_card : "no card", machine.c_str());
}

// A time as the logs' names have it, "2026-01-31_23-59-59", which sort as they were written
static std::string Stamp(time_t when, const char * format = "%Y-%m-%d_%H-%M-%S") {
	char text[32] = "";
	if (const struct tm * t = localtime(&when)) strftime(text, sizeof text, format, t);
	return text;
}

// The first lines of every log, what is needed to read the rest: the game's version and build, the machine and the
// settings as jsrf.ini has them (the server's key left out). The display follows when the window is made, the card and
// its driver when the renderer starts, the pads as they are found.
static void Header(FILE * file) {
	char exe[MAX_PATH];
	GetModuleFileNameA(nullptr, exe, MAX_PATH);
	const char * exeName = strrchr(exe, '\\') ? strrchr(exe, '\\') + 1 : exe;
	fprintf(file, "Jet2 %s, %s (%d-bit), built %s, started %s\n", JET2_VERSION, exeName, (int)sizeof(void *) * 8, __DATE__,
	        Stamp(time(nullptr), "%Y-%m-%d %H:%M:%S").c_str());
	std::string folder(exe, exeName - exe);
	std::replace(folder.begin(), folder.end(), '\\', (char)fs::path::preferred_separator);
	fprintf(file, "folder %s\n", folder.c_str());
	fputs(MachineText().c_str(), file);
	if (FILE * ini = fopen(HostIniPath(), "r")) {
		char line[512], all[4096] = "";
		size_t used = 0;
		while (fgets(line, sizeof line, ini)) {
			line[strcspn(line, "\r\n")] = 0;
			if (!line[0] || !strncmp(line, "serverkey=", 10)) continue;
			used += snprintf(all + used, used < sizeof all ? sizeof all - used : 0, "%s%s", used ? " " : "", line);
			if (used >= sizeof all) break;
		}
		fclose(ini);
		fprintf(file, "settings: %s\n", all);
	} else {
		fprintf(file, "settings: no jsrf.ini, the defaults\n");
	}
	for (const char * name : { "JSRF_DATA", "JSRF_START", "JSRF_SAVE", "JSRF_INI", "JSRF_REPLAY" })
		if (const char * value = getenv(name)) fprintf(file, "%s=%s\n", name, value);
}

// What OpenLog found of the last run, said in this run's log once it is open
static std::string s_lastRun;

// The log just opened: its header, and what was found of the last run
static FILE * Started(FILE * file) {
	if (file) {
		Header(file);
		if (!s_lastRun.empty()) fprintf(file, "%s\n", s_lastRun.c_str());
	}
	return file;
}

// Deletes the oldest of the last runs' logs, those cut short or the others, past kept of them
#ifdef __vita__
// (the Vita's app folder takes no writes — the system mounts it read-only — so there the log lives in the
// game's own folder, beside the disc's files, where the player can find it too)
#define LOG_FOLDER "ux0:/data/jet2/"
#else
#define LOG_FOLDER ""
#endif

static void Prune(bool crashed, size_t kept) {
	std::vector<fs::path> found;
	std::error_code error;
	for (fs::directory_iterator each(LOG_FOLDER "logs", error), end; !error && each != end; each.increment(error)) {
		std::string name = each->path().filename().string();
		if (name.starts_with("jsrf-") && name.ends_with(".log") && (name.find("-crashed") != std::string::npos) == crashed) found.push_back(each->path());
	}
	std::sort(found.begin(), found.end());   // (the first are the oldest)
	for (size_t i = 0; i + kept < found.size(); i++) fs::remove(found[i], error);
}

// jsrf.log is this run's. The last run's is moved first to logs\jsrf-<when it was last written>.log, with "-crashed"
// before the .log when it did not end as it should (no ENDED line: a player sends that one, not the new jsrf.log), and
// "-2", "-3" ... when a log of the same second is there already; nothing in logs\ is replaced. The newest KEPT logs
// are kept and the newest KEPT_CRASHED of those cut short besides. When jsrf.log can't be moved (on Windows, a second
// game running from the same folder writes it), this run's log is logs\jsrf-<now>-<process id>.log instead, and the
// other game's is left alone.
static FILE * OpenLog() {
	const size_t KEPT = 50, KEPT_CRASHED = 20;
	std::error_code error;
	const fs::path logs = LOG_FOLDER "logs";
	fs::create_directory(logs, error);
	struct stat data;
	if (!stat(LOG_FOLDER "jsrf.log", &data)) {
		bool ended, crash;
		ReadEnding(LOG_FOLDER "jsrf.log", &ended, &crash);
		const std::string stem = "jsrf-" + Stamp(data.st_mtime) + (ended ? "" : "-crashed");
		fs::path name = logs / (stem + ".log");
		for (int n = 2; fs::exists(name, error) && n < 1000; n++) name = logs / (stem + "-" + std::to_string(n) + ".log");
		fs::rename(LOG_FOLDER "jsrf.log", name, error);
		if (error) {
			name = logs / ("jsrf-" + Stamp(time(nullptr)) + "-" + std::to_string(GetCurrentProcessId()) + ".log");
			s_lastRun = "jsrf.log is another game's, running: this one's log is " + name.string();
			return Started(fopen(name.string().c_str(), "w"));
		}
		if (!ended) {
			s_lastRun = std::string("the last run did not end as it should (") + (crash ? "a crash" : "cut short, no crash seen") +
			            "): its log is " + name.string();
			AddRecording(name.string().c_str());
		}
		Prune(false, KEPT);
		Prune(true, KEPT_CRASHED);
	}
	return Started(fopen(LOG_FOLDER "jsrf.log", "w"));
}

static FILE * LogFile() {
#ifdef PORT_RELEASE
	return nullptr;
#endif
	// (not a plain static: OpenLog says things while it opens — the arena's first pages are logged as they are
	// taken, and taking them allocates, and the log's own opening allocates first — and a static asks the same
	// question that is being asked. So the opening is claimed, and a nested ask gets no file: its line goes to
	// the standard output, which is where the first lines of a run belong anyway.)
	static FILE * file;
	static volatile long opening;
	if (!file && !__sync_lock_test_and_set(&opening, 1)) file = OpenLog();
	return file;
}

// JSRF_CRASH=overrun (HostCrashTest): a block of the game's heap written twelve bytes past its end, and then a fault
// somewhere else, as such a write ends: the report names the block (host/crt.cpp's HostHeapCheck)
static void Overrun() {
	volatile char * block = (volatile char *)malloc(100);
	for (int i = 0; i < 112; i++) block[i] = (char)0xEE;
	*(volatile int *)0x10 = 1;
}

// What a crash's report has past the frames: the flight recorder, and the run's recording
static void Aftermath() {
	Recorder([](const char * line) { HostLog("  %s", line); });
}
static void AftermathRecording() {
	if (FILE * file = LogFile()) {
		InputLogCopy(nullptr, file, RECORDING_MOST);
		fflush(file);
	}
}

#ifdef __vita__
// The lines wait here, and one thread of the log's own puts them in the file, twice a second: it opens it, writes and
// closes it, which is what makes the card keep them (and what lets the file be read over FTP as the game runs). No other
// thread touches it: a write is tens of milliseconds and more, and one at the same time as a sync of the file never came
// back, nor did whoever logged after it.
static char s_lines[32 << 10];
static size_t s_linesBytes;
static SRWLOCK s_linesLock = SRWLOCK_INIT;
static int LogKeeper(SceSize, void * file) {
	static char out[sizeof s_lines];
	fclose(*(FILE **)file);
	for (;; sceKernelDelayThread(500000)) {
		AcquireSRWLockExclusive(&s_linesLock);
		size_t bytes = s_linesBytes;
		memcpy(out, s_lines, bytes);
		ReleaseSRWLockExclusive(&s_linesLock);
		if (!bytes) continue;
		SceUID to = sceIoOpen("ux0:/data/jet2/jsrf.log", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0666);
		if (to < 0) continue;
		sceIoWrite(to, out, bytes);
		sceIoClose(to);
		AcquireSRWLockExclusive(&s_linesLock);
		s_linesBytes -= bytes;
		memmove(s_lines, s_lines + bytes, s_linesBytes);
		ReleaseSRWLockExclusive(&s_linesLock);
	}
}
// Until the file has what was logged: for the program's end
extern "C" void HostLogKept(void) { for (int i = 0; i < 100 && s_linesBytes; i++) sceKernelDelayThread(20000); }
// The C library's own abort ends the program without a word: the log says so, and a trap has the console write its dump
extern "C" void __wrap_abort(void) {
	HostLog("abort from %p", __builtin_return_address(0));
	HostLogKept();
	__builtin_trap();
}
#endif

static void Print(const char * format, va_list args) {
#ifdef PORT_RELEASE   // nothing is logged
	return;
#endif
	FILE * file = LogFile();
#ifdef __vita__
	static volatile long keeping;
	if (file && !__sync_lock_test_and_set(&keeping, 1)) {
		SceUID keeper = sceKernelCreateThread("jet2 log", LogKeeper, 100, 0x4000, 0, 0, nullptr);
		if (keeper >= 0) sceKernelStartThread(keeper, sizeof file, &file);
	}
#endif
	char line[2048];
	vsnprintf(line, sizeof line, format, args);
	AcquireSRWLockExclusive(&s_recentLock);
	snprintf(s_recent[s_recentNext], sizeof s_recent[0], "%s", line);
	s_recentNext = (s_recentNext + 1) % RECENT;
	ReleaseSRWLockExclusive(&s_recentLock);
#ifdef __ANDROID__
	__android_log_write(ANDROID_LOG_INFO, "Jet2", line);   // (logcat: an app has no standard output)
#elif defined(__vita__)
	// (the emulator shows what a game writes to its standard error, live, in its own log — while a written file
	// waits on the emulator's own buffering, which outlives none of a crash. So every line comes here too.)
	// (JSRF_STDERR=1: on a console each is milliseconds of whoever logs, and the lines of the frame rate alone made a
	// frame late every two seconds)
	static const bool tell = getenv("JSRF_STDERR") != nullptr;
	if (tell) write(2, line, strlen(line)), write(2, "\n", 1);
#else
	printf("%s\n", line);
	fflush(stdout);
#endif
	if (file) {
#ifdef __vita__
		AcquireSRWLockExclusive(&s_linesLock);
		int put = snprintf(s_lines + s_linesBytes, sizeof s_lines - s_linesBytes, "[%7.2f] %s\n", sceKernelGetProcessTimeWide() / 1e6, line);
		if (put > 0 && s_linesBytes + put < sizeof s_lines) s_linesBytes += put;   // (else there is no room: it is left out)
		ReleaseSRWLockExclusive(&s_linesLock);
#else
		fprintf(file, "%s\n", line);
		fflush(file);
#endif
	}
}

void HostLog(const char * format, ...) {
#ifndef PORT_RELEASE
	va_list args;
	va_start(args, format);
	Print(format, args);
	va_end(args);
#endif
}

// The game closes as it should, for why: the log's last line says so (ENDED), which the next start looks for
void HostCoverWrite();   // host/cover.cpp: a test's coverage, saved as the game ends
void HostInputEnd();     // host/input.cpp: a pad that has to be told
void HostLogEnded(const char * why) {
	HostLog("%s%s", ENDED, why);
	HostCoverWrite();
	HostInputEnd();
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
#ifdef __vita__
	HostLogKept();
#endif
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
	// (the offset in the module is what the build's map names, wherever the module was loaded)
	unsigned long long in = handle ? (unsigned long long)((char *)address - (char *)handle) : 0;
	if (SymFromAddr(process, (DWORD64)(DWORD_PTR)address, &offset, symbol))
		HostLog("  %p %s+0x%llx %s+0x%llx", address, module, in, symbol->Name, offset);
	else
		HostLog("  %p %s+0x%llx", address, module, in);
}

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

// A small dump of the crash beside the log (logs\jsrf-crash-<time>.dmp): the threads' stacks and what they point to,
// without the heap. The newest KEPT are kept.
static void WriteDump(EXCEPTION_POINTERS * info) {
	const int KEPT = 5;
	CreateDirectoryA("logs", nullptr);
	SYSTEMTIME t;
	GetLocalTime(&t);
	char name[MAX_PATH];
	snprintf(name, sizeof name, "logs\\jsrf-crash-%04d-%02d-%02d_%02d-%02d-%02d.dmp", t.wYear, t.wMonth, t.wDay, t.wHour,
	         t.wMinute, t.wSecond);
	HANDLE file = CreateFileA(name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) {
		HostLog("  no dump (%lu)", GetLastError());
		return;
	}
	MINIDUMP_EXCEPTION_INFORMATION exception = { GetCurrentThreadId(), info, FALSE };
	BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file,
	                            (MINIDUMP_TYPE)(MiniDumpNormal | MiniDumpWithThreadInfo | MiniDumpWithIndirectlyReferencedMemory |
	                                            MiniDumpWithUnloadedModules),
	                            info ? &exception : nullptr, nullptr, nullptr);
	DWORD error = GetLastError();
	CloseHandle(file);
	if (ok) HostLog("  dump %s", name);
	else HostLog("  dump failed (%08lx)", error);
	static char found[64][MAX_PATH];
	int count = 0;
	WIN32_FIND_DATAA entry;
	HANDLE find = FindFirstFileA("logs\\jsrf-crash-*.dmp", &entry);
	if (find != INVALID_HANDLE_VALUE) {
		do snprintf(found[count++], MAX_PATH, "logs\\%s", entry.cFileName);
		while (count < 64 && FindNextFileA(find, &entry));
		FindClose(find);
	}
	qsort(found, count, MAX_PATH, [](const void * a, const void * b) { return strcmp((const char *)a, (const char *)b); });
	for (int i = 0; i < count - KEPT; i++) DeleteFileA(found[i]);
}

// The one report of a crash, whichever path found it (the unhandled filter, the vectored handler for what the filter
// is not given, the CRT's own failure paths): what it was, where, the registers, the frames, a dump. Only the first
// to arrive reports; the others wait for it (the process is about to end), so that a second thread's crash does not
// end the process in the middle of the report.
static volatile LONG s_reporting;
static void Report(EXCEPTION_POINTERS * info, const char * how) {
	if (InterlockedExchange(&s_reporting, 1)) {
		Sleep(10000);
		return;
	}
	EXCEPTION_RECORD * record = info->ExceptionRecord;
	CONTEXT context = *info->ContextRecord;
	HostLog("CRASH %08lx at %p, access %p (%s, thread %lu)", record->ExceptionCode, record->ExceptionAddress,
	        record->NumberParameters > 1 ? (void *)record->ExceptionInformation[1] : nullptr, how, GetCurrentThreadId());
	HostLog("  rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx rbp=%llx rsp=%llx", context.Rax,
	        context.Rbx, context.Rcx, context.Rdx, context.Rsi, context.Rdi, context.Rbp, context.Rsp);
	HostLog("  r8=%llx r9=%llx r10=%llx r11=%llx r12=%llx r13=%llx r14=%llx r15=%llx rip=%llx; image %p", context.R8, context.R9, context.R10,
	        context.R11, context.R12, context.R13, context.R14, context.R15, context.Rip, (void *)GetModuleHandleA(nullptr));
	Walk(context);
	Aftermath();
	WriteDump(info);
	AftermathRecording();
}

static LONG WINAPI Crash(EXCEPTION_POINTERS * info) {
	Report(info, "unhandled");
	return EXCEPTION_EXECUTE_HANDLER;
}

// The codes no code of the game or a driver is expected to handle and go on
static bool Fatal(DWORD code) {
	switch (code) {
	case EXCEPTION_ACCESS_VIOLATION:
	case EXCEPTION_ILLEGAL_INSTRUCTION:
	case EXCEPTION_PRIV_INSTRUCTION:
	case EXCEPTION_INT_DIVIDE_BY_ZERO:
	case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
	case EXCEPTION_STACK_OVERFLOW:
	case EXCEPTION_NONCONTINUABLE_EXCEPTION:
	case EXCEPTION_INVALID_DISPOSITION:
	case 0xC0000374:   // heap corruption
	case 0xC0000409:   // a failed security check (a stack buffer overrun)
	case 0xC0000420:   // an assertion failure
		return true;
	}
	return false;
}

// A stack overflow's report is made by another thread: the overflowing one has no stack left to make it on
static DWORD WINAPI ReportThread(void * argument) {
	Report((EXCEPTION_POINTERS *)argument, "stack overflow");
	return 0;
}

// Sees every exception first, before the frames' handlers, and changes none: a stack overflow is reported at once (the
// handlers above may be unable to run, or the process be ended by a handler beside ours); another fatal code is
// logged as seen (a line each, 16 at most: a driver may handle one itself and go on), which is what is left of a crash
// that no unhandled filter is given (a filter replaced by a driver, a thread that ended in the middle of it).
static LONG CALLBACK Vectored(EXCEPTION_POINTERS * info) {
	DWORD code = info->ExceptionRecord->ExceptionCode;
	if (!Fatal(code))
		return EXCEPTION_CONTINUE_SEARCH;
	if (code == EXCEPTION_STACK_OVERFLOW) {
		HANDLE thread = CreateThread(nullptr, 0, ReportThread, info, 0, nullptr);
		if (thread) {
			WaitForSingleObject(thread, 30000);
			CloseHandle(thread);
		}
		return EXCEPTION_CONTINUE_SEARCH;
	}
	static volatile LONG seen;
	if (!s_reporting && InterlockedIncrement(&seen) <= 16) {
		void * address = info->ExceptionRecord->ExceptionAddress;
		HostLog("exception %08lx at %p, access %p, thread %lu (first chance: reported as a crash if nothing handles it)", code,
		        address, info->ExceptionRecord->NumberParameters > 1 ? (void *)info->ExceptionRecord->ExceptionInformation[1] : nullptr,
		        GetCurrentThreadId());
		Describe(address);
	}
	return EXCEPTION_CONTINUE_SEARCH;
}

// The CRT's own ways of ending a process: they do not raise an exception the filter is given, and abort() ends with a
// fast fail that no handler sees (what a failed invalid-parameter or purecall check, an uncaught C++ exception and
// abort() all come to). Each reports through a made-up exception record, then ends the process.
static void FromCrt(DWORD code, const char * how) {
	CONTEXT context = {};
	RtlCaptureContext(&context);
	EXCEPTION_RECORD record = {};
	record.ExceptionCode = code;
	record.ExceptionAddress = (void *)CONTEXT_IP(context);
	EXCEPTION_POINTERS info = { &record, &context };
	Report(&info, how);
	TerminateProcess(GetCurrentProcess(), code);
}

static void __cdecl OnInvalidParameter(const wchar_t * expression, const wchar_t * function, const wchar_t * file,
                                       unsigned line, uintptr_t) {
	HostLog("invalid parameter: %ls in %ls (%ls:%u)", expression ? expression : L"?", function ? function : L"?",
	        file ? file : L"?", line);
	FromCrt(0xE0000001, "invalid parameter");
}
static void __cdecl OnPurecall() { FromCrt(0xE0000002, "pure virtual call"); }
static void __cdecl OnTerminate() { FromCrt(0xE0000003, "terminate (an uncaught C++ exception)"); }
static void __cdecl OnAbort(int) { FromCrt(0xE0000004, "abort"); }

// A driver or a runtime that sets its own unhandled filter (some do) would take the crashes from ours: it is set again
// every two seconds (from the frame's statistics, host/device.cpp), and what had replaced it is logged once.
void HostKeepCrashFilter() {
	LPTOP_LEVEL_EXCEPTION_FILTER was = SetUnhandledExceptionFilter(Crash);
	static bool said;
	if (was != Crash && !said) {
		said = true;
		HostLog("another unhandled exception filter had replaced the game's: %p", (void *)was);
		Describe((void *)was);
	}
}

static struct CrashInstaller {
	CrashInstaller() {
		SetUnhandledExceptionFilter(Crash);
		AddVectoredExceptionHandler(1, Vectored);
		// room for the reporting of a crash on the stack of the main thread (static initialisers run on it)
		ULONG guarantee = 64 * 1024;
		SetThreadStackGuarantee(&guarantee);
		_set_invalid_parameter_handler(OnInvalidParameter);
		_set_purecall_handler(OnPurecall);
		std::set_terminate(OnTerminate);
		signal(SIGABRT, OnAbort);
		_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	}
} installer;

// A line, and the frames of the caller (a tripwire's report: host/watch.cpp HostTripwire)
extern "C" void HostLogStack(const char * why) {
	CONTEXT context = {};
	RtlCaptureContext(&context);
	HostLog("%s", why);
	Walk(context);
}

// JSRF_CRASH=av|overrun|stack|abort|param|purecall|throw|fastfail (a test): ends the game as that, to see what the
// report of a crash has of it
static int Recurse(int n) {
	volatile char pad[4096];
	pad[0] = (char)n;
	return Recurse(n + 1) + pad[0];
}
void HostCrashTest(const char * how) {
	HostLog("test: crashing as %s", how);
	if (!strcmp(how, "overrun")) Overrun();
	if (!strcmp(how, "av")) *(volatile int *)0x10 = 1;
	else if (!strcmp(how, "stack")) Recurse(0);
	else if (!strcmp(how, "abort")) abort();
	else if (!strcmp(how, "param")) printf(nullptr);
	else if (!strcmp(how, "throw")) throw 1;
	else if (!strcmp(how, "fastfail")) __fastfail(7);
}
#else

// The other systems: a thread cannot be looked at from outside as Windows lets one be, so the watchdog's dump says
// only that; a debugger attached to the process shows where each thread is.
void HostDumpThread(void *) { HostLog("  (a thread's frames are not read from outside on this system)"); }
void HostDumpOtherThreads() {}

extern "C" char * g_image;   // posix/memory.cpp

// A fault: the signal, the address it was at, and the frames as offsets into the program's image, which is loaded
// somewhere else each run (the program's symbols give the function of an offset). Then the system's own handling,
// which ends the program.
#ifndef __vita__   // (the Vita ends the program itself on a fault; there is no sigaction to install over it)
static void Crash(int signal, siginfo_t * info, void * context) {
	static volatile LONG once;
	if (!InterlockedExchange(&once, 1)) {
		HostLog("CRASH signal %d, access %p; image %p", signal, info->si_addr, g_image);
#if defined(__linux__) && defined(__x86_64__)
		greg_t * r = ((ucontext_t *)context)->uc_mcontext.gregs;
		HostLog("  rip=%llx (image+%llx) rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx rbp=%llx rsp=%llx", (long long)r[REG_RIP],
		        (long long)r[REG_RIP] - (long long)(size_t)g_image, (long long)r[REG_RAX], (long long)r[REG_RBX], (long long)r[REG_RCX],
		        (long long)r[REG_RDX], (long long)r[REG_RSI], (long long)r[REG_RDI], (long long)r[REG_RBP], (long long)r[REG_RSP]);
		HostLog("  r8=%llx r9=%llx r10=%llx r11=%llx r12=%llx r13=%llx r14=%llx r15=%llx", (long long)r[REG_R8], (long long)r[REG_R9],
		        (long long)r[REG_R10], (long long)r[REG_R11], (long long)r[REG_R12], (long long)r[REG_R13], (long long)r[REG_R14], (long long)r[REG_R15]);
#endif
#if defined(__GLIBC__) || defined(__APPLE__) || defined(__ANDROID__)
		void * frames[32];
		int n = backtrace(frames, 32);
		HostLog(" frames:");
		for (int i = 0; i < n; i++) HostLog("  %p image+%llx", frames[i], (long long)((char *)frames[i] - g_image));
#endif
		Aftermath();
		AftermathRecording();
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

// A line, and the caller's frames: here the line alone (the system's frames are read only at a crash)
extern "C" void HostLogStack(const char * why) { HostLog("%s", why); }
void HostCrashTest(const char * how) {
	HostLog("test: crashing as %s", how);
	if (!strcmp(how, "abort")) abort();
	if (!strcmp(how, "overrun")) Overrun();
	*(volatile int *)0x10 = 1;
}
#endif

#ifndef _WIN32
// Windows' unhandled-exception filter has no counterpart here: the signal handlers stay as they were set
void HostKeepCrashFilter() {}
#endif
