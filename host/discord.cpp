// Discord's Rich Presence: what a player's friends see of their game in Discord. The stage they are in and whether
// it is the story's or the online world's; online, what they are doing there (an event, watching one), how many
// players the world has, and a Join: a friend who presses it, their own game in the world or going there, goes to
// the player, or watches the event the player is in (host/online.cpp's HostNetJoin).
//
// Discord on the same machine listens on a pipe (discord-ipc-0 to -9: a named pipe on Windows, a socket in the
// temporary folder elsewhere). A message on it is two words, what it is and its length, and that much JSON. The game
// says which application it is, then its activity whenever that changes, and is told of a Join by its secret, which
// is the one the friend's game gave with its own activity. A thread of its own has the pipe, so that nothing of it
// waits in the game's: once a second the game's thread gives it the activity as it is now and takes a Join if one came.
// With no Discord running the thread looks for it again every ten seconds, and that is all it does.
//
// The application is Discord's number for the game (the Developer Portal's Application ID, whose name is the
// "Playing ..." line and whose icon is the picture): build.py gives DISCORD_APP from .local/online.txt's discord=
// line, and a build without one has no presence. JSRF_DISCORD is another, for a test. Android has no Discord to tell.
#include "host.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <errno.h>
#include <algorithm>
#include <mutex>
#include <string>
#include <thread>
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#endif
#include "netwire.h"

#ifndef DISCORD_APP
#define DISCORD_APP ""
#endif

extern "C" int HostInStory(void);       // host/start.cpp
extern "C" int HostStagePiece(void);    // src/JSRF/Event/HostGlue.cpp
void HostWhere(int * chapter, int * mission, int * character);
extern "C" int HostNetPresence(char * state, int stateSize, char * secret, int secretSize, int * players, int * most, int * mission);   // host/online.cpp
extern "C" void HostNetJoin(const char * secret);
extern "C" void HostNetJoinStep(void);

#ifdef __ANDROID__
void HostDiscordFrame() {}
#else

namespace {

// What the two threads share: the activity as the game last had it, and a Join's secret until the game takes it.
// (Never freed: the pipe's thread may outlive the game's.)
struct Shared {
	std::mutex lock;
	std::string activity, join;
};
Shared & s_shared = *new Shared;
std::string s_app;

std::string Json(const std::string & text) {
	std::string out;
	for (char c : text) {
		if (c == '"' || c == '\\') out += '\\';
		if ((unsigned char)c >= 0x20) out += c;
	}
	return out;
}
std::string Hex(const std::string & text) {
	std::string out;
	char two[3];
	for (unsigned char c : text) snprintf(two, sizeof two, "%02x", c), out += two;
	return out;
}
std::string Unhex(const std::string & hex) {
	std::string out;
	for (size_t i = 0; i + 1 < hex.size(); i += 2) out += (char)strtol(hex.substr(i, 2).c_str(), nullptr, 16);
	return out;
}

// ---- the pipe ----
#ifdef _WIN32
HANDLE s_pipe = INVALID_HANDLE_VALUE;
bool PipeIsOpen() { return s_pipe != INVALID_HANDLE_VALUE; }
void PipeClose() {
	if (PipeIsOpen()) CloseHandle(s_pipe);
	s_pipe = INVALID_HANDLE_VALUE;
}
bool PipeOpen() {
	for (int n = 0; n < 10 && !PipeIsOpen(); n++) {
		char name[64];
		snprintf(name, sizeof name, "\\\\.\\pipe\\discord-ipc-%d", n);
		s_pipe = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
	}
	return PipeIsOpen();
}
bool PipeWrite(const void * data, size_t size) {
	DWORD done = 0;
	return WriteFile(s_pipe, data, (DWORD)size, &done, nullptr) && done == size;
}
// What has come, up to size bytes: how many, 0 for none yet, -1 once the pipe is closed
int PipeRead(void * data, size_t size) {
	DWORD here = 0, done = 0;
	if (!PeekNamedPipe(s_pipe, nullptr, 0, nullptr, &here, nullptr)) return -1;
	if (!here) return 0;
	if (!ReadFile(s_pipe, data, (DWORD)std::min<size_t>(size, here), &done, nullptr)) return -1;
	return (int)done;
}
#else
int s_pipe = -1;
bool PipeIsOpen() { return s_pipe >= 0; }
void PipeClose() {
	if (PipeIsOpen()) close(s_pipe);
	s_pipe = -1;
}
bool PipeOpen() {
	// the temporary folder as Discord finds it, and on Linux where a Flatpak's or a Snap's Discord has it
	const char * folder = nullptr;
	for (const char * name : { "XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP" })
		if (!folder || !folder[0]) folder = getenv(name);
	if (!folder || !folder[0]) folder = "/tmp";
	for (const char * under : { "", "app/com.discordapp.Discord/", "snap.discord/" })
		for (int n = 0; n < 10; n++) {
			sockaddr_un address = {};
			address.sun_family = AF_UNIX;
			if (snprintf(address.sun_path, sizeof address.sun_path, "%s/%sdiscord-ipc-%d", folder, under, n) >= (int)sizeof address.sun_path) continue;
			int s = socket(AF_UNIX, SOCK_STREAM, 0);
			if (s < 0) return false;
			if (connect(s, (sockaddr *)&address, sizeof address) != 0) { close(s); continue; }
			fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#ifdef SO_NOSIGPIPE
			int on = 1;
			setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
#endif
			s_pipe = s;
			return true;
		}
	return false;
}
bool PipeWrite(const void * data, size_t size) {
	const char * at = (const char *)data;
	for (int tries = 0; size && tries < 200; ) {
#ifdef MSG_NOSIGNAL
		ssize_t done = send(s_pipe, at, size, MSG_NOSIGNAL);
#else
		ssize_t done = send(s_pipe, at, size, 0);
#endif
		if (done > 0) at += done, size -= (size_t)done;
		else if (done < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) tries++, std::this_thread::sleep_for(std::chrono::milliseconds(10));
		else return false;
	}
	return size == 0;
}
int PipeRead(void * data, size_t size) {
	ssize_t done = recv(s_pipe, data, size, 0);
	if (done > 0) return (int)done;
	return done < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) ? 0 : -1;
}
#endif

// ---- the messages ----
enum { OP_HANDSHAKE, OP_FRAME, OP_CLOSE, OP_PING, OP_PONG };

bool Tell(unsigned op, const std::string & json) {
	std::string packet(8, 0);
	unsigned words[2] = { op, (unsigned)json.size() };   // (little-endian, as every system the game is on is)
	memcpy(&packet[0], words, 8);
	return PipeWrite((packet + json).data(), 8 + json.size());
}

// The value of a string of the JSON by its key, as far as the game needs one (a Join's secret, which is its own hex)
std::string Value(const std::string & json, const char * key) {
	size_t at = json.find(std::string("\"") + key + "\"");
	if (at == std::string::npos) return "";
	at = json.find(':', at);
	size_t from = at == std::string::npos ? at : json.find('"', at), to = from == std::string::npos ? from : json.find('"', from + 1);
	return to == std::string::npos ? "" : json.substr(from + 1, to - from - 1);
}

void Thread() {
	std::string in, sent;
	bool ready = false;
	double sentAt = 0;
	unsigned nonce = 0;
#ifdef _WIN32
	long long pid = GetCurrentProcessId();
#else
	long long pid = getpid();
#endif
	for (;;) {
		if (!PipeIsOpen()) {
			in.clear(), sent.clear(), ready = false;
			if (!PipeOpen() || !Tell(OP_HANDSHAKE, "{\"v\":1,\"client_id\":\"" + s_app + "\"}")) {
				PipeClose();
				std::this_thread::sleep_for(std::chrono::seconds(10));
				continue;
			}
		}
		char data[4096];
		int got = PipeRead(data, sizeof data);
		bool ok = got >= 0;
		if (got > 0) in.append(data, got);
		while (ok && in.size() >= 8) {
			unsigned words[2];
			memcpy(words, in.data(), 8);
			if (words[1] > 1 << 20) { ok = false; break; }
			if (in.size() < 8 + (size_t)words[1]) break;
			std::string json = in.substr(8, words[1]);
			in.erase(0, 8 + (size_t)words[1]);
			if (words[0] == OP_PING) ok = Tell(OP_PONG, json);
			else if (words[0] == OP_CLOSE) {
				static std::string last;   // (said once: a Discord nobody is logged in to closes it every time)
				if (json != last) HostLog("discord: closed by Discord: %s", json.c_str());
				last = json;
				ok = false;
			} else if (words[0] == OP_FRAME && Value(json, "evt") == "READY") {
				HostLog("discord: connected");
				ready = true;
				ok = Tell(OP_FRAME, "{\"nonce\":\"" + std::to_string(++nonce) + "\",\"cmd\":\"SUBSCRIBE\",\"evt\":\"ACTIVITY_JOIN\"}");
			} else if (words[0] == OP_FRAME && Value(json, "evt") == "ACTIVITY_JOIN") {
				std::lock_guard<std::mutex> guard(s_shared.lock);
				s_shared.join = Unhex(Value(json, "secret"));
			} else if (words[0] == OP_FRAME && Value(json, "evt") == "ERROR") {
				HostLog("discord: %s", json.c_str());
			}
		}
		// the activity, when it is another than Discord has: no more often than every four seconds (Discord takes five in twenty)
		if (ok && ready && HostSeconds() - sentAt >= 4) {
			std::string activity;
			{
				std::lock_guard<std::mutex> guard(s_shared.lock);
				activity = s_shared.activity;
			}
			if (!activity.empty() && activity != sent) {
				ok = Tell(OP_FRAME, "{\"nonce\":\"" + std::to_string(++nonce) + "\",\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" +
				                           std::to_string(pid) + ",\"activity\":" + activity + "}}");
				sent = activity, sentAt = HostSeconds();
			}
		}
		if (!ok) {
			PipeClose();
			std::this_thread::sleep_for(std::chrono::seconds(10));
		} else {
			std::this_thread::sleep_for(std::chrono::milliseconds(250));
		}
	}
}

// A stage's name as a line begins with it
std::string Named(const char * name) {
	std::string text = name;
	if (!text.empty()) text[0] = (char)toupper((unsigned char)text[0]);
	return text;
}
// The stage of a piece of the city's map (HostStagePiece): the world's stages have the story's in that order
std::string PieceName(int piece) {
	if (piece == 22) return Named(wire::WORLD_STAGE[0].name);
	if (piece >= 0 && piece < 14) return Named(wire::WORLD_STAGE[wire::WORLD_STAGE_FIRST + piece].name);
	return "";
}

}  // namespace

// Once a frame (host/device.cpp): a Join that came is the online world's to carry out, and once a second the activity
// as it is now is the pipe's thread's to tell
void HostDiscordFrame() {
	static int state;   // 0: not begun; 1: on; -1: there is no application to be
	static double next;
	static long long began;
	if (state == 0) {
		const char * app = getenv("JSRF_DISCORD");
		s_app = app ? app : DISCORD_APP;
		for (char c : s_app)
			if (c < '0' || c > '9') s_app.clear();
		state = s_app.empty() ? -1 : 1;
		if (state < 0) return;
		began = (long long)time(nullptr);
		std::thread(Thread).detach();
	}
	if (state < 0) return;
	HostNetJoinStep();
	double now = HostSeconds();
	if (now < next) return;
	next = now + 1;
	std::string join;
	{
		std::lock_guard<std::mutex> guard(s_shared.lock);
		join.swap(s_shared.join);
	}
	if (!join.empty()) HostNetJoin(join.c_str());

	// the first line is where the player is, the second what they are doing there
	char doing[64] = "", secret[200] = "";
	int players = 0, most = 0, mission = -1, chapter = 0, storyMission = 0, character = 0;
	std::string details, state2, party;
	if (HostNetPresence(doing, sizeof doing, secret, sizeof secret, &players, &most, &mission)) {
		for (int i = 0; i < wire::WORLD_STAGES; i++)
			if (wire::WORLD_STAGE[i].mission == mission) details = Named(wire::WORLD_STAGE[i].name);
		if (wire::RaceOfMission(mission) >= 0) details = Named(wire::RACES[wire::RaceOfMission(mission)].name);
		if (details.empty() && HostInStory()) details = PieceName(HostStagePiece());
		if (details.empty()) details = "In the world";
		state2 = doing;
		// (the party is the world: its players of the most it takes. Its name is not the secret, which only a Join is given)
		party = ",\"party\":{\"id\":\"world-" + Hex(strchr(secret, '@') ? strchr(secret, '@') + 1 : "") + "\",\"size\":[" + std::to_string(players) + "," +
		        std::to_string(most) + "]},\"secrets\":{\"join\":\"" + Hex(secret) + "\"}";
	} else if (HostInStory()) {
		HostWhere(&chapter, &storyMission, &character);
		details = PieceName(HostStagePiece());
		if (chapter >= 1 && chapter <= 8) state2 = "Story, chapter " + std::to_string(chapter);
		if (details.empty()) details = state2.empty() ? "Playing" : state2, state2.clear();
	} else {
		details = "At the title";
	}
	std::string activity = "{\"details\":\"" + Json(details) + "\"";
	if (!state2.empty()) activity += ",\"state\":\"" + Json(state2) + "\"";
	activity += ",\"timestamps\":{\"start\":" + std::to_string(began) + "}" + party + ",\"instance\":" + (party.empty() ? "false" : "true") + "}";
	std::lock_guard<std::mutex> guard(s_shared.lock);
	s_shared.activity = activity;
}

#endif
