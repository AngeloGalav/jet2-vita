// Input logging, always on (JSRF_INPUTLOG=0 leaves it off, for tests): every run writes one file,
// logs\session-YYYYMMDD-HHMMSS.jsrfinput beside the executable (the newest KEPT_SESSIONS are kept, jsrf.log names this
// run's), so that a player's crash comes with what is needed to play the session again on
// another machine: the build, the settings (jsrf.ini as it was), the saves as they were at boot (save\JSRFDATA.SAV and mods\graffiti),
// then every change of every pad (after the keyboard is mapped onto the first), which pads were plugged in when, and
// where the first player was (stage, position, angle, speed, the game's random number) at each change and once a
// second, with the game's clock and the wall clock beside it.
//
// Timing: the game's ticks go on while it loads, and a load takes as long as the machine's disk does, so a press is not
// timed from boot but from the last change of the game's flow (HostFlowState: the main sequence's step, and play up or
// not): a segment, numbered from boot, and the ticks since it began. A load ends in such a change, so whatever it took,
// the presses after it land on the same ticks of the game's logic.
//
// JSRF_REPLAY=file plays one back (tools/replay.py sets it up): the pads and their plugging come from the file, the
// real pads and keyboard are ignored; each segment's flow state and each checkpoint are checked against the game's own,
// and the first that differs is logged ("replay: diverged ...").
// JSRF_REPLAY_HANDOVER=tick: at that tick of the game the replay ends and the real pads and keyboard play on, at the
// real pace if it ran fast: a player put back where they were, with all that had happened in the mission (tools/replay.py
// --handover).
//
// Format, a line each, text:
//   JET2 INPUT LOG 2 ("JET2PC INPUT LOG" before 0.5.2)
//   version 0.3.8 / exe Jet2.exe <bytes> / recorded <date> / env JSRF_X=... / ini <a line of jsrf.ini>
//   file <path under save\> <bytes> <hex>
//   start
//   s <tick> <segment> <flow state>                                 a segment begins
//   m <tick> <segment> <rel> <mask>                                 pads plugged in (bit per port)
//   p <tick> <segment> <rel> <port> <buttons> <a0..a7> <lx> <ly> <rx> <ry>   a pad's whole state from then on
//   w|c <tick> <segment> <rel> <game s> <wall ms> <play> <chapter> <mission> <char> <x> <y> <z> <angle> <speed> <random>
//     w: at a pad change; c: a checkpoint at the end of a frame about once a second, the ones a replay checks
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include <string>
#include <vector>
#include <algorithm>
#include "host.h"
#include "video.h"
#include "inputlog.h"

unsigned long HostTicks();                       // host/device.cpp
double HostGameSeconds();
bool HostPlaying();                              // host/start.cpp
int HostFlowState();
void HostWhere(int * chapter, int * mission, int * character);
extern "C" int HostPlayerState(float * f, int * i);

#ifndef JET2_VERSION
#define JET2_VERSION "?"
#endif

static FILE * s_log;
static bool s_replaying;

static std::wstring ExeFolder() {
	wchar_t path[MAX_PATH];
	GetModuleFileNameW(nullptr, path, MAX_PATH);
	std::wstring s = path;
	return s.substr(0, s.find_last_of(L'\\') + 1);
}

static std::wstring Widen(const char * s) {
	std::wstring w;
	while (*s) w += (wchar_t)(unsigned char)*s++;
	return w;
}

static std::wstring IniFile() {
	if (const char * own = getenv("JSRF_INI")) return Widen(own);
	return ExeFolder() + L"jsrf.ini";
}

static std::wstring SaveFolder() {
	if (const char * own = getenv("JSRF_SAVE")) return Widen(own);
	return ExeFolder() + L"save";
}

// every file under folder (relative paths with '/'), for the saves
static void Files(const std::wstring & folder, const std::wstring & rel, std::vector<std::wstring> & out) {
	WIN32_FIND_DATAW found;
	HANDLE h = FindFirstFileW((folder + L"\\" + rel + L"*").c_str(), &found);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		std::wstring name = found.cFileName;
		if (name == L"." || name == L"..") continue;
		if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) Files(folder, rel + name + L"\\", out);
		else out.push_back(rel + name);
	} while (FindNextFileW(h, &found));
	FindClose(h);
}

static void EmbedFile(const std::wstring & full, const std::wstring & rel) {
	FILE * in = _wfopen(full.c_str(), L"rb");
	if (!in) return;
	std::vector<unsigned char> bytes;
	unsigned char buffer[65536];
	size_t n;
	while ((n = fread(buffer, 1, sizeof buffer, in)) > 0) bytes.insert(bytes.end(), buffer, buffer + n);
	fclose(in);
	std::string name;
	for (wchar_t c : rel) name += c == L'\\' ? '/' : (char)c;
	fprintf(s_log, "file %s %u ", name.c_str(), (unsigned)bytes.size());
	static const char digits[] = "0123456789abcdef";
	std::string hex(bytes.size() * 2, '0');
	for (size_t i = 0; i < bytes.size(); i++) hex[2 * i] = digits[bytes[i] >> 4], hex[2 * i + 1] = digits[bytes[i] & 15];
	fputs(hex.c_str(), s_log);
	fputc('\n', s_log);
}


// ---- segments ----------------------------------------------------------------------------------------------------------
typedef unsigned long long Key;   // a segment and the ticks since it began
static unsigned long s_segment, s_segmentStart;
static int s_flow = -2;
static std::vector<int> s_flows;   // a replay's: each segment's recorded flow state
static bool s_diverged;

static void Diverged(const char * format, ...) {
	if (s_diverged) return;
	s_diverged = true;
	char text[512];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof text, format, args);
	va_end(args);
	HostLog("replay: diverged at tick %lu (segment %lu +%lu): %s", HostTicks(), s_segment, HostTicks() - s_segmentStart, text);
}

// the time now, after noting a change of the flow
static Key Now() {
	unsigned long tick = HostTicks();
	int flow = HostFlowState();
	if (flow != s_flow) {
		if (s_flow != -2) s_segment++;
		s_flow = flow;
		s_segmentStart = tick;
		if (s_log) fprintf(s_log, "s %lu %lu %d\n", tick, s_segment, flow);
		if (s_replaying) {
			if (s_segment < s_flows.size() && s_flows[s_segment] != flow)
				Diverged("flow state %d, recorded %d", flow, s_flows[s_segment]);
			else if (s_segment >= s_flows.size() && !s_flows.empty())
				Diverged("flow state %d, past the recording's last segment", flow);
		}
	}
	return (Key)s_segment << 32 | (tick - s_segmentStart);
}

// ---- replay -----------------------------------------------------------------------------------------------------------
struct PadEntry { Key key; LogPad pad; };
struct WhereEntry { Key key; float x, y, z; int angle; };
static std::vector<PadEntry> s_pads[4];
static std::vector<std::pair<Key, DWORD>> s_masks;
static std::vector<WhereEntry> s_wheres;
static size_t s_padAt[4], s_maskAt, s_whereAt;

static void LoadReplay(const char * path) {
	FILE * f = fopen(path, "r");
	if (!f) { HostLog("replay: cannot open %s", path); return; }
	s_replaying = true;
	static char line[1 << 16];
	bool started = false;
	while (fgets(line, sizeof line, f)) {
		size_t len = strlen(line);
		if (len && line[len - 1] != '\n' && !feof(f)) {   // a long "file" line: skipped to its end
			int c;
			while ((c = fgetc(f)) != EOF && c != '\n') {}
			continue;
		}
		if (!started) {
			if (!strncmp(line, "JET2PC INPUT LOG", 16) && atoi(line + 17) < 2) {
				HostLog("replay: %s is a version 1 log, timed by tick from boot: not replayed", path);
				fclose(f);
				s_replaying = false;
				return;
			}
			started = !strncmp(line, "start", 5);
			continue;
		}
		unsigned long tick, seg, rel;
		if (line[0] == 's') {
			int flow;
			if (sscanf(line + 1, "%lu %lu %d", &tick, &seg, &flow) == 3) {
				if (s_flows.size() <= seg) s_flows.resize(seg + 1, -3);
				s_flows[seg] = flow;
			}
		} else if (line[0] == 'p') {
			unsigned port, b, a[8];
			int lx, ly, rx, ry;
			if (sscanf(line + 1, "%lu %lu %lu %u %u %u %u %u %u %u %u %u %u %d %d %d %d", &tick, &seg, &rel, &port, &b, &a[0],
			           &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7], &lx, &ly, &rx, &ry) != 17 || port > 3) continue;
			PadEntry e = { (Key)seg << 32 | rel };
			e.pad.buttons = (WORD)b;
			for (int i = 0; i < 8; i++) e.pad.analog[i] = (BYTE)a[i];
			e.pad.lx = (SHORT)lx, e.pad.ly = (SHORT)ly, e.pad.rx = (SHORT)rx, e.pad.ry = (SHORT)ry;
			s_pads[port].push_back(e);
		} else if (line[0] == 'm') {
			unsigned mask;
			if (sscanf(line + 1, "%lu %lu %lu %u", &tick, &seg, &rel, &mask) == 4) s_masks.push_back({ (Key)seg << 32 | rel, (DWORD)mask });
		} else if (line[0] == 'c') {
			double seconds, wall;
			int play, ch, mi, chr, angle;
			float x, y, z;
			if (sscanf(line + 1, "%lu %lu %lu %lf %lf %d %d %d %d %f %f %f %d", &tick, &seg, &rel, &seconds, &wall, &play, &ch, &mi,
			           &chr, &x, &y, &z, &angle) == 13 && play)
				s_wheres.push_back({ (Key)seg << 32 | rel, x, y, z, angle });
		}
	}
	fclose(f);
	HostLog("replay: %s, %u segments, %u/%u/%u/%u pad states, %u checkpoints", path, (unsigned)s_flows.size(),
	        (unsigned)s_pads[0].size(), (unsigned)s_pads[1].size(), (unsigned)s_pads[2].size(), (unsigned)s_pads[3].size(),
	        (unsigned)s_wheres.size());
}

// ---- recording ---------------------------------------------------------------------------------------------------------
static LARGE_INTEGER s_frequency, s_wallStart;

static double WallMs() {
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (now.QuadPart - s_wallStart.QuadPart) * 1000.0 / s_frequency.QuadPart;
}

static std::wstring s_path;   // this run's recording

bool InputLogCopy(const char * session, FILE * out, size_t most) {
	if (!session && !s_log) return false;
	if (!session) fflush(s_log);
	std::wstring path = session ? ExeFolder() + L"logs\\" + Widen(session) : s_path;
	FILE * in = _wfopen(path.c_str(), L"rb");
	if (!in) return false;
	std::string all;
	static char part[1 << 16];   // (not on the stack: a crash's report runs on a small one)
	for (size_t n; (n = fread(part, 1, sizeof part, in)) > 0;) all.append(part, n);
	fclose(in);
	std::string name;
	for (size_t i = path.find_last_of(L"\\/") + 1; i < path.size(); i++) name += (char)path[i];
	fprintf(out, "RECORDING %s %zu bytes (the run's input recording: tools/replay.py plays this log)\n", name.c_str(), all.size());
	size_t header = all.find("\nstart\n");
	header = header == std::string::npos ? 0 : header + 7;
	if (all.size() <= most || all.size() - header <= most / 2) {
		fwrite(all.data(), 1, all.size(), out);
	} else {
		// too long: the header (the build, the settings, the saves) and the newest presses, from a line's start
		size_t from = all.find('\n', all.size() - most / 2) + 1;
		fwrite(all.data(), 1, header, out);
		fprintf(out, "# %zu bytes of the oldest presses are left out here: the whole recording is logs\\%s\n", from - header, name.c_str());
		fwrite(all.data() + from, 1, all.size() - from, out);
	}
	if (!all.empty() && all.back() != '\n') fputc('\n', out);
	fprintf(out, "RECORDING END\n");
	return true;
}

static void StartLog() {
	std::wstring folder = ExeFolder() + L"logs";
	CreateDirectoryW(folder.c_str(), nullptr);
	// the newest KEPT_SESSIONS - 1 of the earlier runs' are kept (the names sort by time: the first ones are the oldest)
	const size_t KEPT_SESSIONS = 20;
	std::vector<std::wstring> old;
	WIN32_FIND_DATAW entry;
	HANDLE find = FindFirstFileW((folder + L"\\session-*.jsrfinput").c_str(), &entry);
	if (find != INVALID_HANDLE_VALUE) {
		do old.push_back(entry.cFileName);
		while (FindNextFileW(find, &entry));
		FindClose(find);
	}
	std::sort(old.begin(), old.end());
	for (size_t i = 0; i + KEPT_SESSIONS - 1 < old.size(); i++) DeleteFileW((folder + L"\\" + old[i]).c_str());
	SYSTEMTIME t;
	GetLocalTime(&t);
	wchar_t name[64];
	swprintf_s(name, L"\\session-%04d%02d%02d-%02d%02d%02d.jsrfinput", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
	s_path = folder + name;
	s_log = _wfopen(s_path.c_str(), L"w");
	if (!s_log) return;
	setvbuf(s_log, nullptr, _IOFBF, 1 << 16);
	fprintf(s_log, "JET2 INPUT LOG 2\nversion %s\n", JET2_VERSION);
	wchar_t exe[MAX_PATH];
	GetModuleFileNameW(nullptr, exe, MAX_PATH);
	WIN32_FILE_ATTRIBUTE_DATA data = {};
	GetFileAttributesExW(exe, GetFileExInfoStandard, &data);
	std::string exeName;
	for (const wchar_t * p = wcsrchr(exe, L'\\') + 1; *p; p++) exeName += (char)*p;
	fprintf(s_log, "exe %s %lu\n", exeName.c_str(), data.nFileSizeLow);
	fprintf(s_log, "recorded %04d-%02d-%02d %02d:%02d:%02d\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
	for (char ** e = _environ; e && *e; e++)
		if (!strncmp(*e, "JSRF_", 5)) fprintf(s_log, "env %s\n", *e);
	if (FILE * ini = _wfopen(IniFile().c_str(), L"r")) {
		char line[512];
		while (fgets(line, sizeof line, ini)) {
			line[strcspn(line, "\r\n")] = 0;
			if (!strncmp(line, "serverkey=", 10)) continue;   // the server's key stays on the machine
			if (line[0]) fprintf(s_log, "ini %s\n", line);
		}
		fclose(ini);
	}
	// the saves: the game's own, the graffiti, and an older version's (save\U, which the game moves when it looks for
	// its save, host/files.cpp). Not the online key, which stays on the machine.
	std::vector<std::wstring> files;
	if (GetFileAttributesW((SaveFolder() + L"\\JSRFDATA.SAV").c_str()) != INVALID_FILE_ATTRIBUTES) files.push_back(L"JSRFDATA.SAV");
	Files(SaveFolder(), L"U\\", files);
	for (const std::wstring & rel : files) EmbedFile(SaveFolder() + L"\\" + rel, rel);
	// the graffiti the player saved (mods\graffiti; a test's are in its save folder), as graffiti\ of the replay's
	std::wstring mods = getenv("JSRF_SAVE") ? SaveFolder() : ExeFolder() + L"mods";
	files.clear();
	Files(mods, L"graffiti\\", files);
	for (const std::wstring & rel : files) EmbedFile(mods + L"\\" + rel, rel);
	fprintf(s_log, "start\n");
	fflush(s_log);
	HostLog("input logging to logs%ls", name);
}

// at boot, before the game reads its saves
static struct InputLogInit {
	InputLogInit() {
		QueryPerformanceFrequency(&s_frequency);
		QueryPerformanceCounter(&s_wallStart);
		if (const char * replay = getenv("JSRF_REPLAY")) { LoadReplay(replay); return; }
		const char * env = getenv("JSRF_INPUTLOG");
		if (!env || atoi(env) != 0) StartLog();
	}
} s_inputLogInit;


static void Where(char kind, unsigned long tick, Key key) {
	float f[5] = {};
	int i[5] = {};
	int ch = 0, mi = 0, chr = 0;
	HostWhere(&ch, &mi, &chr);
	int playing = HostPlaying() && HostPlayerState(f, i) ? 1 : 0;
	fprintf(s_log, "%c %lu %lu %lu %.4f %.1f %d %d %d %d %.3f %.3f %.3f %d %.4f %08X\n", kind, tick, (unsigned long)(key >> 32),
	        (unsigned long)(key & 0xFFFFFFFF), HostGameSeconds(), WallMs(), playing, ch, mi, chr, f[0], f[1], f[2], i[1], f[3],
	        (unsigned)i[4]);
}

bool InputReplaying() { return s_replaying; }

static LogPad s_shown[4];
LogPad InputLogShown(int port) { return s_shown[port & 3]; }

void InputLogPad(int port, LogPad & pad) {
	if (!s_replaying) s_shown[port] = pad;
	if (!s_replaying && !s_log) return;
	Key key = Now();
	if (s_replaying) {
		std::vector<PadEntry> & list = s_pads[port];
		size_t & at = s_padAt[port];
		while (at < list.size() && list[at].key <= key) at++;
		pad = at ? list[at - 1].pad : LogPad{};
		s_shown[port] = pad;
		return;
	}
	static LogPad last[4];
	static bool any[4];
	if (any[port] && !memcmp(&pad, &last[port], sizeof pad)) return;
	any[port] = true;
	last[port] = pad;
	unsigned long tick = HostTicks();
	fprintf(s_log, "p %lu %lu %lu %d %u", tick, (unsigned long)(key >> 32), (unsigned long)(key & 0xFFFFFFFF), port, pad.buttons);
	for (int i = 0; i < 8; i++) fprintf(s_log, " %u", pad.analog[i]);
	fprintf(s_log, " %d %d %d %d\n", pad.lx, pad.ly, pad.rx, pad.ry);
	Where('w', tick, key);
}

DWORD InputLogMask(DWORD mask) {
	if (!s_replaying && !s_log) return mask;
	Key key = Now();
	if (s_replaying) {
		while (s_maskAt < s_masks.size() && s_masks[s_maskAt].first <= key) s_maskAt++;
		return s_maskAt ? s_masks[s_maskAt - 1].second : 1;
	}
	static DWORD last = ~0u;
	if (mask != last) {
		last = mask;
		fprintf(s_log, "m %lu %lu %lu %lu\n", HostTicks(), (unsigned long)(key >> 32), (unsigned long)(key & 0xFFFFFFFF), mask);
	}
	return mask;
}

// Once a frame (host/device.cpp Present): a checkpoint about once a second while recording; checked while replaying.
void HostFastOff();   // host/device.cpp

void InputLogFrame() {
	if (!s_replaying && !s_log) return;
	Key key = Now();
	unsigned long tick = HostTicks();
	static const unsigned long handover = getenv("JSRF_REPLAY_HANDOVER") ? strtoul(getenv("JSRF_REPLAY_HANDOVER"), nullptr, 10) : 0;
	if (s_replaying && handover && tick >= handover) {
		s_replaying = false;
		HostFastOff();
		HostLog("replay: handed over to the player at tick %lu%s", tick, s_diverged ? " (it had diverged)" : "");
		return;
	}
	if (s_log) {
		static unsigned long lastWhere;
		if (tick - lastWhere >= (unsigned long)g_options.logic) {
			lastWhere = tick;
			Where('c', tick, key);
			fflush(s_log);
		}
		return;
	}
	while (s_whereAt < s_wheres.size() && s_wheres[s_whereAt].key < key) s_whereAt++;   // one at a tick not shown here
	if (s_whereAt >= s_wheres.size() || s_wheres[s_whereAt].key != key) return;
	const WhereEntry & w = s_wheres[s_whereAt++];
	float f[5] = {};
	int i[5] = {};
	if (!HostPlayerState(f, i)) {
		Diverged("no player, recorded at %.3f %.3f %.3f", w.x, w.y, w.z);
		return;
	}
	float d = fabsf(f[0] - w.x) + fabsf(f[1] - w.y) + fabsf(f[2] - w.z);
	if (d > 0.01f)
		Diverged("recorded %.3f %.3f %.3f, here %.3f %.3f %.3f", w.x, w.y, w.z, f[0], f[1], f[2]);
	if (s_whereAt == s_wheres.size())
		HostLog("replay: last checkpoint at tick %lu, %s", tick, s_diverged ? "diverged" : "matched throughout");
}

// at exit, what is left
static struct InputLogExit { ~InputLogExit() { if (s_log) fflush(s_log); } } s_inputLogExit;
