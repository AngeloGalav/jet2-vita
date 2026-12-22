// The story's save, the same on every device of the player's. The world's server keeps it (host/netwire.h's SAVE) for
// the player the game is there (save/online.key, whether or not the game has ever been online), and a thread of this
// file's talks to it on a session of its own (host/vault.h). Nothing is asked of the player: a device the launcher's
// Link page made the same player has the same save from the next time the game starts.
//
// As the game starts, and whenever it comes to the title, the server is asked what it has. A save made on another
// device since this one last looked is fetched, and is the game's own before the title looks for one (HostSyncGate:
// the save that was here is kept beside it, JSRFDATA.SAV.bak). A save made here (the Garage's Save: the file is looked
// at every few seconds) is sent. Where both were played on since they were last the same, or they never were (a device
// just linked), the one that has been played the longest is kept, here and there. Nothing is put in the save's place
// while a game is being played: a save fetched then waits for the title. The game waits two seconds at the most for
// the server as it starts, and not at all after a start it did not answer (no network): it is asked all the same.
//
// save/sync.dat is what this device last had in common with the server: whose it was, the revision and its hash.
// jsrf.ini's sync=0 turns all of it off. A test (JSRF_SAVE) has it only with a server of its own.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "host.h"
#include "video.h"
#include "netwire.h"
#include "vault.h"

using namespace wire;

bool HostNetOwnSecret(uint8_t secret[32]);   // host/online.cpp
std::string HostNetServerText();
std::string HostNetServerKeyText();
bool HostNetServerOfficial();
std::wstring HostSaveFolder();               // host/files.cpp
extern "C" int HostAtTitle(void);            // host/start.cpp
extern "C" void HostScreen(const char * format, ...);   // host/script.cpp

namespace {

void Log(const char * format, ...) {
	char text[512];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof text, format, args);
	va_end(args);
	HostLog("sync: %s", text);
}

std::mutex s_lock;                  // everything below, and the save's file while it is read or put in place
std::condition_variable s_changed;
bool s_started, s_kick;
int s_runs;                         // the times the server was asked, answered or not
bool s_reached;                     // it answered the last time
double s_ran;                       // when that was
uint64_t s_settled;                 // the hash of the save here that nothing more is to be done about
struct { bool is; uint8_t key[16]; uint32_t revision; uint64_t hash; std::vector<uint8_t> bytes; } s_fetched;   // a save of the server's, for the title
uint32_t s_revision;                // the revision this device has (a test's script steps on it)
bool s_same;                        // and whether the save here is it

bool Enabled() {
	if (!g_options.sync || HostNetServerText().empty() || !HostNetServerOfficial()) return false;   // (it sends the player's own secret)
	return !getenv("JSRF_SAVE") || g_options.server[0];
}

std::wstring SavePath() { return HostSaveFolder() + L"JSRFDATA.SAV"; }

bool ReadWhole(const std::wstring & path, std::vector<uint8_t> & out) {
	out.clear();
	FILE * f = _wfopen(path.c_str(), L"rb");
	if (!f) return false;
	uint8_t buffer[16384];
	size_t n;
	while ((n = fread(buffer, 1, sizeof buffer, f)) > 0 && out.size() <= SAVE_MOST) out.insert(out.end(), buffer, buffer + n);
	fclose(f);
	return true;
}

// Written whole or not at all: to a file beside it, then put in its place
bool WriteWhole(const std::wstring & path, const void * data, size_t size) {
	std::wstring fresh = path + L".new";
	FILE * f = _wfopen(fresh.c_str(), L"wb");
	if (!f) return false;
	bool ok = fwrite(data, 1, size, f) == size;
	ok = (fclose(f) == 0) && ok;
	if (!ok) return false;
	return MoveFileExW(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

// The save here: false when there is none the server would take (none, an empty one, one too large to be the game's)
bool ReadSave(std::vector<uint8_t> & bytes, uint64_t & hash) {
	hash = 0;
	if (!ReadWhole(SavePath(), bytes) || bytes.empty() || bytes.size() > SAVE_MOST) return false;
	hash = PictureHash(bytes.data(), bytes.size());
	return true;
}

// How long a save has been played, in seconds, all three of its games together (the save file's header: after the 20
// bytes of its signature, "JSRF" and six words, then of each game whether it is used, its chapter and its seconds)
uint32_t Weight(const std::vector<uint8_t> & save) {
	uint64_t seconds = 0;
	for (int game = 0; game < 3; game++) {
		size_t at = 20 + 0x1C + (size_t)game * 16;
		uint32_t used = 0, played = 0;
		if (at + 16 > save.size()) break;
		memcpy(&used, &save[at], 4);
		memcpy(&played, &save[at + 8], 4);
		if (used) seconds += played;
	}
	return (uint32_t)(seconds < 0xFFFFFFFFu ? seconds : 0xFFFFFFFFu);
}

struct Common { bool is; uint8_t key[16]; uint32_t revision; uint64_t hash; };

Common ReadCommon() {
	Common c = {};
	std::vector<uint8_t> file;
	if (!ReadWhole(HostSaveFolder() + L"sync.dat", file) || file.size() != 32 || memcmp(file.data(), "J2SY", 4)) return c;
	memcpy(c.key, &file[4], 16);
	memcpy(&c.revision, &file[20], 4);
	memcpy(&c.hash, &file[24], 8);
	c.is = true;
	return c;
}

void WriteCommon(const uint8_t key[16], uint32_t revision, uint64_t hash) {
	uint8_t file[32];
	memcpy(file, "J2SY", 4);
	memcpy(file + 4, key, 16);
	memcpy(file + 20, &revision, 4);
	memcpy(file + 24, &hash, 8);
	WriteWhole(HostSaveFolder() + L"sync.dat", file, sizeof file);
}

// ---- the server's side of it (netwire.h's SAVE) ----
struct Info { uint32_t revision, size; uint64_t hash; uint32_t weight; };

bool GetInfo(Reader & r, Info & info) {
	if (r.u8() != SAVE_ASK) return false;
	info.revision = r.u32(), info.size = r.u32(), info.hash = r.u64(), info.weight = r.u32();
	return r.ok;
}

bool Ask(vault::Session & session, const uint8_t secret[32], Info & info) {
	Writer w;
	w.u8(SAVE_ASK);
	w.bytes(secret, 32);
	bool ok = session.Ask(SAVE, w, [&](Reader & r) { return GetInfo(r, info); });
	crypto_wipe(w.data, sizeof w.data);
	return ok;
}

// The save the server has, of the revision it said. 1: there it is; 0: no answer; -1: it has another now, which info is
int Fetch(vault::Session & session, const uint8_t secret[32], Info & info, std::vector<uint8_t> & bytes) {
	if (!info.size || info.size > SAVE_MOST) return 0;
	bytes.assign(info.size, 0);
	size_t pieces = (info.size + PIECE - 1) / PIECE, missing = pieces;
	std::vector<double> asked(pieces, 0.0);   // when each was last asked for; -1 once here
	double began = vault::Clock(), heard = began;
	while (missing) {
		double now = vault::Clock();
		if (now - heard > 4 || now - began > 60) return 0;
		Writer w;
		w.u8(SAVE_GET);
		w.bytes(secret, 32);
		w.u32(info.revision);
		w.u8(0);
		int n = 0;
		for (size_t i = 0; i < pieces && n < 16; i++)
			if (asked[i] >= 0 && (asked[i] == 0 || now - asked[i] > 0.5)) {
				asked[i] = now;
				w.u16((uint16_t)i);
				n++;
			}
		w.data[1 + 32 + 4] = (uint8_t)n;
		if (n) session.Send(SAVE, w);
		crypto_wipe(w.data, sizeof w.data);
		std::vector<uint8_t> body;
		double until = vault::Clock() + 0.1;
		while (missing && vault::Clock() < until && session.Wait(SAVE, body, until - vault::Clock())) {
			Reader r{ body.data(), body.size() };
			Info other;
			if (GetInfo(r, other)) {
				if (other.revision == info.revision) continue;
				info = other;
				return -1;
			}
			r = Reader{ body.data(), body.size() };
			if (r.u8() != SAVE_GET || r.u32() != info.revision) continue;
			size_t index = r.u16(), length = r.u16(), at = index * PIECE;
			if (index >= pieces || asked[index] < 0 || length != std::min(PIECE, (size_t)info.size - at)) continue;
			r.bytes(&bytes[at], length);
			if (!r.ok) continue;
			asked[index] = -1;
			missing--;
			heard = vault::Clock();
		}
	}
	return PictureHash(bytes.data(), bytes.size()) == info.hash ? 1 : 0;
}

// The save here, sent as the one after the revision base. True: the server answered with what it has now (info): this
// save when it took it, another when its own was no longer that revision
bool Send(vault::Session & session, const uint8_t secret[32], const std::vector<uint8_t> & bytes, uint64_t hash, uint32_t base, Info & info) {
	size_t pieces = (bytes.size() + PIECE - 1) / PIECE, missing = pieces;
	std::vector<double> sent(pieces, 0.0);   // when each was last sent; -1 once the server has it
	double began = vault::Clock(), heard = began;
	for (;;) {
		double now = vault::Clock();
		if (now - heard > 4 || now - began > 60) return false;
		int n = 0;
		for (size_t i = 0; i < pieces && n < 16; i++) {
			if (sent[i] < 0 || (sent[i] != 0 && now - sent[i] <= 0.5)) continue;
			sent[i] = now;
			n++;
			size_t at = i * PIECE, length = std::min(PIECE, bytes.size() - at);
			Writer w;
			w.u8(SAVE_PUT);
			w.bytes(secret, 32);
			w.u32(base);
			w.u32((uint32_t)bytes.size());
			w.u64(hash);
			w.u32(Weight(bytes));
			w.u16((uint16_t)i);
			w.u16((uint16_t)length);
			w.bytes(&bytes[at], length);
			session.Send(SAVE, w);
			crypto_wipe(w.data, sizeof w.data);
		}
		if (!missing && !n) {   // (all of it is there and nothing was said of it: what does the server have?)
			if (!Ask(session, secret, info)) return false;
			return true;
		}
		std::vector<uint8_t> body;
		double until = vault::Clock() + 0.1;
		while (vault::Clock() < until && session.Wait(SAVE, body, until - vault::Clock())) {
			Reader r{ body.data(), body.size() };
			if (GetInfo(r, info)) return true;
			r = Reader{ body.data(), body.size() };
			if (r.u8() != SAVE_PUT || r.u64() != hash) continue;
			size_t index = r.u16();
			if (!r.ok || index >= pieces || sent[index] < 0) continue;
			sent[index] = -1;
			missing--;
			heard = vault::Clock();
		}
	}
}

// What is to be done, done: false when the server could not be asked
bool Exchange() {
	uint8_t secret[32], key[16];
	if (!HostNetOwnSecret(secret)) return true;   // (a second copy of the game: nobody's save)
	PainterKey(secret, key);
	vault::Session session;
	Info server = {};
	bool ok = session.Open(HostNetServerText(), HostNetServerKeyText()) && Ask(session, secret, server);
	for (int turn = 0; ok && turn < 4; turn++) {
		std::vector<uint8_t> bytes;
		uint64_t hash = 0;
		Common common;
		bool here;
		{
			std::lock_guard<std::mutex> guard(s_lock);
			here = ReadSave(bytes, hash);
			common = ReadCommon();
			if (common.is && memcmp(common.key, key, 16)) common.is = false;   // (another player's: this device was linked since)
			s_revision = common.is ? common.revision : 0;
			s_same = common.is && here && common.hash == hash;
		}
		auto settle = [&](bool same) {
			std::lock_guard<std::mutex> guard(s_lock);
			s_settled = hash;
			if (!same) return;
			WriteCommon(key, server.revision, hash);
			s_fetched.is = false;
			s_revision = server.revision, s_same = true;
		};
		if (!here && !server.revision) { settle(false); break; }
		if (here && server.revision && hash == server.hash) { settle(true); break; }
		bool send;
		if (!server.revision) send = true;
		else if (!here) send = false;
		else if (common.is && common.hash == hash) send = false;                    // not played here since: the server's is the newer
		else if (common.is && common.revision == server.revision) send = true;      // played here alone
		else {
			send = Weight(bytes) > server.weight;
			Log("the save here and the server's were both played on: %s is kept, the one played the longest (%u minutes here, %u there)",
			    send ? "this one" : "the server's", Weight(bytes) / 60, server.weight / 60);
		}
		if (send) {
			Info now = {};
			ok = Send(session, secret, bytes, hash, server.revision, now);
			if (!ok) break;
			bool taken = now.hash == hash && now.size == bytes.size();
			server = now;
			if (!taken) continue;   // (another device's came first: looked at again)
			Log("the save is the server's too: revision %u", server.revision);
			settle(true);
			break;
		}
		{
			std::lock_guard<std::mutex> guard(s_lock);
			if (s_fetched.is && s_fetched.hash == server.hash && !memcmp(s_fetched.key, key, 16)) { s_settled = hash; break; }
		}
		std::vector<uint8_t> theirs;
		int got = Fetch(session, secret, server, theirs);
		if (got < 0) continue;
		ok = got > 0;
		if (!ok) break;
		std::lock_guard<std::mutex> guard(s_lock);
		s_fetched.is = true;
		memcpy(s_fetched.key, key, 16);
		s_fetched.revision = server.revision, s_fetched.hash = server.hash;
		s_fetched.bytes = std::move(theirs);
		s_settled = hash;
		Log("the server has a save of another device's, revision %u: it is the game's own at the title", server.revision);
		break;
	}
	crypto_wipe(secret, 32);
	return ok;
}

void Thread() {
	double retry = 0, wait = 30;
	uint64_t before = 0;
	bool first = true;
	for (;;) {
		bool due = first;
		{
			std::unique_lock<std::mutex> guard(s_lock);
			if (!first) s_changed.wait_for(guard, std::chrono::seconds(3), [] { return s_kick; });
			if (s_kick) due = true, retry = 0;
			s_kick = false;
			// the save here is another than the one last looked at, and has been for two looks (it is not being written)
			std::vector<uint8_t> bytes;
			uint64_t hash;
			ReadSave(bytes, hash);
			if (hash != s_settled && hash == before && vault::Clock() >= retry) due = true;
			before = hash;
		}
		first = false;
		if (!due) continue;
		bool ok = Exchange();
		// (a server that did not answer is not waited for the next time the game starts: save/sync.off says so)
		std::wstring off = HostSaveFolder() + L"sync.off";
		if (ok) DeleteFileW(off.c_str());
		else if (FILE * f = _wfopen(off.c_str(), L"wb")) fclose(f);
		if (ok) wait = 30;
		else retry = vault::Clock() + wait, wait = std::min(wait * 2, 600.0);
		std::lock_guard<std::mutex> guard(s_lock);
		s_runs++;
		s_reached = ok;
		s_ran = vault::Clock();
		s_changed.notify_all();
	}
}

void Start() {
	std::lock_guard<std::mutex> guard(s_lock);
	if (s_started) return;
	s_started = true;
	std::thread(Thread).detach();
}

}  // namespace

// Each frame: the thread is begun with the game, so that the server has answered before the title asks
void HostSyncFrame() {
	static int enabled = -1;
	if (enabled < 0) enabled = Enabled();
	if (!enabled) return;
	Start();
	std::lock_guard<std::mutex> guard(s_lock);
	if (s_runs) HostScreen("sync revision=%u asked=%d%s%s", s_revision, s_runs, s_same ? " same" : "", s_fetched.is ? " fetched" : "");   // (a test's script steps on it)
}

// The game looks for its save (host/files.cpp's XCreateSaveGame). At the title, where no game is being played on it:
// the server is given a moment to say what it has, the first time and when it was last asked a while ago, and a save
// it had from another device is put in the place of the one here.
void HostSyncGate() {
	if (!Enabled() || !HostAtTitle()) return;
	Start();
	std::unique_lock<std::mutex> guard(s_lock);
	static bool asked;
	if (!asked) {
		asked = true;
		// (not when it did not answer the last time, with no network or a server that keeps no saves: the game does not
		// wait on it at every start, and has what it fetches the next time it is at the title)
		if (GetFileAttributesW((HostSaveFolder() + L"sync.off").c_str()) == INVALID_FILE_ATTRIBUTES)
			s_changed.wait_for(guard, std::chrono::milliseconds(2000), [] { return s_runs > 0; });
	} else if (s_runs > 0 && s_reached && vault::Clock() - s_ran > 20) {
		int runs = s_runs;
		s_kick = true;
		s_changed.notify_all();
		s_changed.wait_for(guard, std::chrono::milliseconds(1500), [runs] { return s_runs > runs; });
	}
	if (!s_fetched.is) return;
	uint8_t secret[32], key[16];
	bool own = HostNetOwnSecret(secret);
	PainterKey(secret, key);
	crypto_wipe(secret, 32);
	std::vector<uint8_t> bytes;
	uint64_t hash;
	bool here = ReadSave(bytes, hash);
	s_fetched.is = false;
	if (!own || memcmp(key, s_fetched.key, 16)) return;   // (another player's: this device was linked since)
	if (here && hash == s_fetched.hash) return;
	std::wstring path = SavePath();
	if (here) CopyFileW(path.c_str(), (path + L".bak").c_str(), FALSE);
	if (!WriteWhole(path, s_fetched.bytes.data(), s_fetched.bytes.size())) {
		Log("the server's save could not be written here");
		return;
	}
	WriteCommon(key, s_fetched.revision, s_fetched.hash);
	s_settled = s_fetched.hash;
	s_revision = s_fetched.revision, s_same = true;
	Log("the save is the server's now, revision %u%s", s_fetched.revision, here ? ": the one that was here is JSRFDATA.SAV.bak" : "");
}
