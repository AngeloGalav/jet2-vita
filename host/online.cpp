// Online: the world every player shares, kept by one server (server/server.cpp) that every game connects to.
//
// Online on the title connects to the server (jsrf.ini's server=, else the game's own), with the name the player
// gave, and the game begins as a loaded game does: character select, then the stage with the most players in it, or
// the Garage. From then on each tick this file sends the server where this player is, how fast they go and how they
// stand, stamped by the server's clock (CLOCK keeps this game's reckoning of it), and is sent the others of the same
// stage: the nearest four the moment their states come to the server, the rest sixty times a second and less often the
// further they are. Each other player is shown where they are now (Remote: their last state, gone on for as long as it
// took to come, and a new one blended into over a tenth of a second), in the world as in a race or a Tagger's Tag.
// What this player takes, lays, throws or rams goes at once and again until the server has it (DID); five times a
// second the rest of what changed (graffiti sprayed, lines of chat) and what changed in the world, until each side says
// it has it. An event begins at a moment of the server's clock, the same on every machine. A connection lost is made
// again by itself, and the world carries on as it was.
//
// Safety: what the server sends is checked as a stranger's would be (host/netwire.h's GetState and GetChoice; a
// picture is a picture's length to the byte and is only ever copied into a texture). Every packet is sealed with the
// session's key; with jsrf.ini's serverkey= the game also checks that the server is the one with that key.
//
// The game's side: src/JSRF/Menu/NetLobby.cpp (Online on the title), Player/NetGhost.cpp (the other players),
// Graffiti/NetGraffiti.cpp (the world's graffiti), Event/ActMan.cpp (the chat as it is drawn).
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#ifndef _WIN32
#include <sys/file.h>
#endif
#include <stdio.h>
#include <math.h>
#include <algorithm>
#include <deque>
#include <map>
#include <set>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include "host.h"
#include "video.h"
#include "netwire.h"
#include "modelcheck.h"

#ifndef JET2_VERSION
#define JET2_VERSION "?"
#endif

// The world's server: its address, and the public half of its key. They are not kept with the source: build.py takes
// them from .local/online.txt (server= and serverkey= lines, as in jsrf.ini) and a build without that file has none,
// so its Online shows only when jsrf.ini names a server.
#ifndef MOTHER_SERVER
#error "every build is online: build.py gives MOTHER_SERVER and MOTHER_KEY from .local/online.txt"
#endif

using namespace wire;

void HostSetIniText(const char * key, const char * value);   // host/window.cpp
extern "C" int HostInStory(void);                            // host/start.cpp
extern "C" int HostAtTitle(void);
std::wstring HostDataFolder();                               // host/files.cpp

double HostGameSeconds();   // host/device.cpp

int HostSkinMine(int character, int kinds[4], uint64_t hashes[4], const uint8_t * bytes[4]);   // host/skins.cpp
bool HostModelMine(int character, const std::vector<uint8_t> * files[2]);                         // host/skins.cpp

namespace {

double Now() { return HostSeconds(); }

void Log(const char * format, ...) {
	char text[512];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof text, format, args);
	va_end(args);
	HostLog("online: %s", text);
}

enum State { CLOSED, CONNECTING, CONNECTED, FAILED };
State s_state;
std::string s_failure;
bool s_again;                  // the connection is being made again: the world as it was stays
double s_began, s_heard, s_sent, s_stateSent, s_statusSent;
SOCKET s_socket = INVALID_SOCKET;
sockaddr_in s_server;
Link s_link;
uint8_t s_gameSecret[32], s_gamePublic[32];
bool s_welcomed;               // the session's key is made; JOIN is sent until ACCEPT
int s_slot, s_painter, s_most, s_startPlace, s_players;
uint8_t s_where[MOST_PLAYERS + 1];   // the mission of the world each slot's player is in, as the server last said (NOWHERE: in none)
std::deque<std::pair<uint16_t, Item>> s_itemsOut;   // what this player did with a race's things, not yet taken by the server
std::deque<Item> s_itemsIn;                         // what the others did, for the game to do
uint32_t s_itemsHave;
std::set<uint32_t> s_itemsDone;                     // those of the others' that came at once, past s_itemsHave
uint16_t s_itemNumber;
Account s_account;          // this player's cash and what they bought, as UPDATE last said
bool s_accountKnown;
std::string s_worldName, s_motd, s_ownName;
bool s_followed;
uint32_t s_serverTime;         // the server's clock as UPDATE last said
GhostState s_mine;

// ---- the address, found by a thread of its own (a name may take a while) ----
std::mutex s_lookupLock;
bool s_lookupDone, s_lookupOk;
sockaddr_in s_lookupAddress;

void Lookup(std::string text) {
	std::string host = text;
	int port = DEFAULT_PORT;
	size_t colon = text.rfind(':');
	if (colon != std::string::npos) {
		host = text.substr(0, colon);
		port = atoi(text.c_str() + colon + 1);
	}
	addrinfo hints = {}, * found = nullptr;
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_DGRAM;
	sockaddr_in address = {};
	bool ok = port > 0 && port < 65536 && !getaddrinfo(host.c_str(), nullptr, &hints, &found) && found;
	if (ok) {
		address = *(sockaddr_in *)found->ai_addr;
		address.sin_port = htons((u_short)port);
	}
	if (found) freeaddrinfo(found);
	std::lock_guard<std::mutex> guard(s_lookupLock);
	s_lookupAddress = address;
	s_lookupOk = ok;
	s_lookupDone = true;
}

std::string ServerText() { return g_options.server[0] ? g_options.server : MOTHER_SERVER; }
std::string ServerKey() { return g_options.server[0] ? g_options.serverKey : MOTHER_KEY; }

// The secret that makes this player the same painter each time (save/online.key: the server keeps only a hash of it).
// A second copy of the game running on the same machine is somebody else for as long as it runs: the server takes
// the same painter twice for one player who started again.
// (asked for by the game's thread and by the story's save's: host/sync.cpp)
std::mutex s_secretLock;
std::wstring SecretPath() {
	const char * own = getenv("JSRF_SAVE");
	std::wstring folder;
	if (own) {
		for (const char * c = own; *c; c++) folder += (wchar_t)(unsigned char)*c;
	} else {
		wchar_t exe[MAX_PATH];
		GetModuleFileNameW(nullptr, exe, MAX_PATH);
		folder = exe;
		folder = folder.substr(0, folder.find_last_of(L'\\')) + L"\\save";
	}
	CreateDirectoryW(folder.c_str(), nullptr);
	return folder + L"\\online.key";
}

// false: the secret is a second copy's, which is nobody for good
bool OwnSecret(uint8_t secret[32]) {
	std::lock_guard<std::mutex> guard(s_secretLock);
	static uint8_t second[32];
	static int copy;   // 1: the first copy of the game here; 2: another
	if (!copy) {
#ifdef _WIN32
		CreateMutexW(nullptr, FALSE, L"Jet2 online player");
		copy = GetLastError() == ERROR_ALREADY_EXISTS ? 2 : 1;
#else
		// a lock on a file of the user's, held while the game runs, in place of Windows' named mutex
		std::string lock = std::string(getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp/") + "/jet2-online-player.lock";
		int fd = open(lock.c_str(), O_RDWR | O_CREAT, 0600);
		copy = fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) ? 2 : 1;
#endif
		if (copy == 2 && !getenv("JSRF_SAVE")) BCryptGenRandom(nullptr, second, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
		else copy = 1;   // (a test's copies each have a save folder of their own)
	}
	if (copy == 2) { memcpy(secret, second, 32); return false; }
	std::wstring path = SecretPath();
	if (FILE * f = _wfopen(path.c_str(), L"rb")) {
		bool ok = fread(secret, 1, 32, f) == 32;
		fclose(f);
		if (ok) return true;
	}
	BCryptGenRandom(nullptr, secret, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
	if (FILE * f = _wfopen(path.c_str(), L"wb")) {
		fwrite(secret, 1, 32, f);
		fclose(f);
	}
	return true;
}

// ---- the server's clock (netwire.h's CLOCK) ----
// Where the server's clock is, by this machine's: asked a few times a second (ten in an event), and of the answers of
// the last half minute the one that came back soonest says it best, being the least held up on its way either way.
struct ClockSample { double took, offset, at; };
std::deque<ClockSample> s_clock;
double s_clockOffset;   // the server's clock less this machine's, in seconds
bool s_clockSet;
double s_clockAsked;
double ServerNow() { return Now() + s_clockOffset; }

void ClockHeard(Reader & r, double now) {
	uint32_t mine = r.u32();
	uint64_t theirs = r.u64();
	if (!r.ok) return;
	double asked = mine / 1000.0, took = now - asked;
	if (took < 0 || took > 2) return;   // (an answer of another connection, or of before a clock begun again)
	s_clock.push_back({ took, theirs / 1e6 - (asked + now) / 2, now });
	while (!s_clock.empty() && (s_clock.size() > 120 || now - s_clock.front().at > 30)) s_clock.pop_front();
	const ClockSample * best = &s_clock.back();
	for (const ClockSample & c : s_clock)
		if (c.took < best->took) best = &c;
	if (!s_clockSet) Log("the server's clock is set: an answer takes %.0f ms", best->took * 1000);
	s_clockOffset = best->offset;
	s_clockSet = true;
}

// ---- the others: those the server sends, shown where they are now (NetGhost.cpp) ----
// A player's state comes late, by the time it took to come here (it is stamped with the server's clock when it was
// made). Each other player is shown where their state says they are now: where it put them, gone on for as long as it
// was on its way at the speed it gave, and the way that speed was changing for the first moment of it (Project).
// When a new state puts them somewhere else than they were shown, the difference is kept as an offset that fades out,
// so they never jump. Only a leap (a door, a fall, a start) or a long way off is put there at once.
struct Remote {
	int slot;
	double heard, every;          // when a state of theirs last came, and the seconds between two of them
	bool has;
	GhostState last;              // the newest state
	std::deque<GhostState> poses; // the last few, oldest first: their poses are played back a little late (PoseAt)
	double late;                  // how old nearly all of their states are when they come, in seconds
	float accel[3];               // how their speed was changing, by their last two states
	float off[3], offAngles[3];   // how far they were shown from where the newest state has them,
	double from;                  // when it came
};
Remote s_remotes[28];
const double AHEAD_MOST = 0.25;   // the seconds a player is taken on past their last state, at the most: they stop there
const double TURNING = 0.12;      // the seconds of that for which their speed is taken to change as it was changing
const double FADE = 0.1;          // the offset is down to a third after this many seconds
const float SNAP = 150;           // further than that from where they were shown: put there at once

void Project(const Remote & r, double at, float position[3], float velocity[3]) {
	double since = std::min(AHEAD_MOST, std::max(0.0, at - r.last.stamp / 1000.0)), turning = std::min(since, TURNING);
	for (int i = 0; i < 3; i++) {
		position[i] = r.last.position[i] + r.last.velocity[i] * (float)since + r.accel[i] * (float)(turning * (since - turning / 2));
		velocity[i] = since < AHEAD_MOST ? r.last.velocity[i] + r.accel[i] * (float)turning : 0.0f;
	}
}
// Where the player is shown at a moment of the server's clock, how fast they go and which way they face
void Shown(const Remote & r, double at, float position[3], float velocity[3], int angles[3]) {
	Project(r, at, position, velocity);
	float left = (float)exp(-std::max(0.0, at - r.from) / FADE);
	for (int i = 0; i < 3; i++) {
		position[i] += r.off[i] * left;
		velocity[i] -= r.off[i] * left / (float)FADE;
		angles[i] = r.last.angles[i] + (int)(r.offAngles[i] * left);
	}
}

// What the log tells every ten seconds of the others' states (Heard): how many came, how old they were as they came
// (by the server's clock: the way from their game to the server and here), and how far each was from where its player
// was shown as it came, which is what the prediction got wrong; a snap is one put there at once
struct { int states, snaps, leaps; double age, ageMost, off, offMost, since; } s_heardStats;
void HeardStats(double age, float off, bool snapped, bool leapt, double now) {
	auto & h = s_heardStats;
	h.states++, h.snaps += snapped && !leapt, h.leaps += leapt;
	h.age += age, h.ageMost = std::max(h.ageMost, age);
	if (!snapped && !leapt) h.off += off, h.offMost = std::max(h.offMost, (double)off);
	if (now - h.since < 10) return;
	if (h.states > 0)
		HostLog("online: %d states of the others in %.0f s, %.0f ms old as they came (%.0f at most), %.2f off where they were shown (%.1f at most), %d snapped, %d put elsewhere",
			h.states, now - h.since, h.age / h.states * 1000, h.ageMost * 1000, h.states > h.snaps + h.leaps ? h.off / (h.states - h.snaps - h.leaps) : 0.0, h.offMost, h.snaps, h.leaps);
	h = {};
	h.since = now;
}

// Poses are played back by their stamps, late enough that the next one is nearly always here, so that uneven packets
// do not stall or skip an animation
const double LATE_MOST = 0.3, POSES_KEPT = 0.6;
void KeepPose(Remote & r, const GhostState & state, double at) {
	double age = std::max(0.0, std::min(LATE_MOST, at - state.stamp / 1000.0));
	if (r.poses.empty() || !s_clockSet) r.late = age;
	else r.late += 0.2 * std::min(0.1, r.every) * (age > r.late ? 1.0 : -0.03 - (r.late - age));   // (slowly: it is the speed of the animation)
	auto place = r.poses.end();
	while (place != r.poses.begin() && (int32_t)((place - 1)->stamp - state.stamp) > 0) --place;
	if (place != r.poses.begin() && (place - 1)->stamp == state.stamp) return;
	r.poses.insert(place, state);
	while (r.poses.size() > 2 && at - r.poses[1].stamp / 1000.0 > POSES_KEPT) r.poses.pop_front();
}
void PoseAt(const Remote & r, double at, GhostState * out) {
	double when = (at - r.late - r.every) * 1000;
	size_t next = 0;
	while (next < r.poses.size() && r.poses[next].stamp <= when) next++;
	const GhostState & b = r.poses[std::min(next, r.poses.size() - 1)], & a = next ? r.poses[next - 1] : b;
	float t = b.stamp != a.stamp ? (float)((when - a.stamp) / (b.stamp - a.stamp)) : 0.0f;
	out->bones = std::min(a.bones, b.bones);
	for (int i = 0; i < 3; i++) out->root[i] = a.root[i] + (b.root[i] - a.root[i]) * t;
	for (int bone = 0; bone < out->bones; bone++)
		for (int i = 0; i < 3; i++)
			out->rotation[bone][i] = (short)(a.rotation[bone][i] + (int)((int16_t)(b.rotation[bone][i] - a.rotation[bone][i]) * t));
}

void Heard(int slot, const GhostState & state, double now) {
	Remote * found = nullptr, * empty = nullptr;
	for (Remote & r : s_remotes) {
		if (r.slot == slot) found = &r;
		else if (!r.slot && !empty) empty = &r;
	}
	if (!found) {
		if (!empty) return;
		found = empty;
		*found = Remote();
		found->slot = slot;
		found->every = 1.0 / 30;
	}
	Remote & r = *found;
	double at = ServerNow();
	if (r.has && (int32_t)(state.stamp - r.last.stamp) <= 0) {   // (the same again, or one older than the newest)
		r.heard = now;
		if (state.place == r.last.place && state.character == r.last.character) KeepPose(r, state, at);
		return;
	}
	float shown[3] = {}, moving[3] = {};
	int facing[3] = {};
	if (r.has) Shown(r, at, shown, moving, facing);
	bool leapt = !r.has || state.place != r.last.place || state.leap != r.last.leap;
	if (!leapt) {
		double between = (state.stamp - r.last.stamp) / 1000.0;
		for (int i = 0; i < 3; i++) {
			float change = between > 0.004 && between < 0.25 ? (state.velocity[i] - r.last.velocity[i]) / (float)between : 0.0f;
			change = std::max(-1500.0f, std::min(1500.0f, change));
			r.accel[i] = r.accel[i] * 0.5f + change * 0.5f;
		}
		between = std::min(0.25, between);
		r.every += (between - r.every) * between / 0.5;
	} else {
		memset(r.accel, 0, sizeof r.accel);
	}
	if (r.has && (state.place != r.last.place || state.character != r.last.character)) r.poses.clear();
	KeepPose(r, state, at);
	r.last = state;
	r.heard = now;
	r.has = true;
	float to[3], toVelocity[3];
	Project(r, at, to, toVelocity);
	float dx = to[0] - shown[0], dy = to[1] - shown[1], dz = to[2] - shown[2];
	float off = sqrtf(dx * dx + dy * dy + dz * dz);
	bool snap = leapt || off > SNAP;
	if (s_clockSet && !leapt) HeardStats(at - state.stamp / 1000.0, off, snap, leapt, now);
	r.from = at;
	for (int i = 0; i < 3; i++) {
		r.off[i] = snap ? 0.0f : shown[i] - to[i];
		r.offAngles[i] = snap ? 0.0f : (float)(int16_t)(facing[i] - state.angles[i]);
	}
}

// ---- the roster: who is here ----
struct Roster { uint32_t revision; int parts, got; std::map<int, std::pair<int, std::string>> slots; std::set<int> bots; std::map<int, int> gangs, wins; std::map<int, uint32_t> colours, cash; };   // colours: of the names (0xRRGGBB), of those who have one
Roster s_roster, s_rosterNext;

// ---- chat ----
struct ChatLine { double at; std::string text; int named; uint32_t colour; };   // named: how many characters of it, the first, are the name of who said it, written in the colour (red, green, blue: the server's, each painter's own)
std::deque<ChatLine> s_chat;
const size_t CHAT_KEPT = 200;       // the lines that can be scrolled back to
int s_chatFresh;                    // how many were said since the chat was last drawn
int s_chatUp;                       // how many rows up it is scrolled
float s_chatScroll;                 // how many rows up the player asked for, which the chat has not gone yet
std::string s_typing;
bool s_typingOpen, s_typingSkip;
uint32_t s_linesHave;
uint16_t s_lineNumber, s_lineTaken;
std::deque<std::pair<uint16_t, std::string>> s_said;   // this player's lines the server has not taken yet

void ChatShow(const std::string & text, int named = 0, uint32_t colour = 0) {
	std::string line;   // (a dollar sign, which the server's lines may have, is "$$" to the game's text: '$' begins a code; a name has none)
	for (char c : text) line += c == '$' ? "$$" : std::string(1, c);
	s_chat.push_back({ Now(), line, named, colour });
	s_chatFresh++;
	while (s_chat.size() > CHAT_KEPT) s_chat.pop_front();
}

// An admin's announcement (the server's say): written large across the picture for a few seconds (Event/ActMan.cpp)
ChatLine s_announce = { -100, "" };
const double ANNOUNCE = 7;

// ---- the name, as the Online menu types it ----
std::string s_entry;
bool s_entryOpen;
int s_entryKey;                // 1 Enter, 2 Esc: for the menu

// ---- graffiti ----
// The world's table as this game has it: who owns each mark, by painter, and the revision it has everything up to.
// This player's sprays are numbered and sent until the server says it has taken them; until then they are this
// player's whatever the table says.
struct Paint { uint16_t owner[PAINT_MARKS]; uint8_t gang[PAINT_MARKS]; uint32_t revision; };
Paint s_paint[PAINT_TAGS];
uint32_t s_paintRevision;
int s_persona;                    // which of this game's players of the world it joins as (netwire.h's PERSONAS),
struct Persona { int which, gang, cash, reputation; };
std::vector<Persona> s_personas;  // and all of them, as ACCEPT said
int s_gang;                       // this player's gang (netwire.h): told with their choice of graffiti, and kept by the server
struct Spray { uint32_t number; uint16_t tag; uint8_t mark, gang; };
std::deque<Spray> s_sprays;
uint32_t s_sprayNumber, s_sprayTaken;
Choice s_ownChoice;
bool s_ownChosen;
bool s_kept[GANGS + 1];           // the server has this player's graffiti for each gang, from when they were last in it:
Choice s_keptChoice[GANGS + 1];   // these
struct Chosen { bool known; Choice choice; double asked, used; };
std::map<uint32_t, Chosen> s_chosen;   // the painters this game has been asked to show, each for a gang (OwnerOf)
double s_choicesAsked, s_piecesAsked;

struct Picture {
	int size;
	uint64_t hash;
	bool own, whole, bad;
	std::vector<uint8_t> bytes;
	std::vector<double> asked;
	size_t missing;
	int failures;
	double used;
};
std::deque<Picture> s_pictures;

Picture * FindPicture(int size, uint64_t hash) {
	for (Picture & p : s_pictures)
		if (p.size == size && p.hash == hash) return &p;
	return nullptr;
}

// ---- skins (netwire.h) ----
struct Skinned { Skin skin; bool known; double asked; int painter; };   // painter: who had the slot
std::map<int, Skinned> s_skins;   // by slot
Skin s_ownSkin;
double s_ownSkinLooked, s_ownSkinSent;

// ---- the event (netwire.h), as the server says it stands ----
struct { int phase, id, race, me; double until, heard; std::string by; std::vector<Racer> racers; int kind, mission; uint32_t stake; int bets, laps; double go; } s_event;   // go: the moment it is played, on the server's clock (0: not known yet)
int s_eventWish;                  // what this player asked for, of the event s_eventWishId: 1 in, 2 out
int s_eventWishId, s_eventLap, s_eventSection;
uint32_t s_eventTime;

// The event's phase as it is now: played from the moment it is played by the server's clock (EVENT's go), the same
// moment on every machine, not from when the server's word of it comes, a way's time later
int PhaseNow() {
	if (s_event.phase == EVENT_COUNT && s_event.go > 0 && s_clockSet && ServerNow() >= s_event.go) return EVENT_PLAY;
	return s_event.phase;
}

void WorldReset() {
	s_event = {};
	s_event.me = -1;
	s_eventWish = s_eventWishId = 0;
	memset(s_paint, 0, sizeof s_paint);
	s_paintRevision = 0;
	s_sprays.clear();
	s_itemsOut.clear(), s_itemsIn.clear(), s_itemsHave = 0, s_itemsDone.clear();
	s_account = {}, s_accountKnown = false;
	s_sprayNumber = s_sprayTaken = 0;
	s_chosen.clear();
	s_skins.clear();
	s_ownSkinSent = 0;
	for (size_t i = 0; i < s_pictures.size();)
		if (s_pictures[i].own) i++;
		else s_pictures.erase(s_pictures.begin() + i);
	for (Remote & r : s_remotes) r.slot = 0;
	s_roster = Roster();
	s_rosterNext = Roster();
	memset(s_where, NOWHERE, sizeof s_where);
	s_linesHave = 0;
	s_said.clear();
	s_lineNumber = s_lineTaken = 0;
}

// ---- packets ----
// JSRF_NET_BAD=LAG,JITTER,LOSS (a test): this game as far from the server as a player of the world may be. Each packet
// either way is held LAG/2 milliseconds and up to JITTER/2 more (so that some come before others sent earlier), and
// LOSS in a hundred are lost
struct Held { double due; bool out; std::vector<uint8_t> bytes; sockaddr_in from; };
std::deque<Held> s_held;
bool BadNet(double * lag, double * jitter, double * loss) {
	static const char * bad = getenv("JSRF_NET_BAD");
	static double l, j, o;
	static bool read = bad && sscanf(bad, "%lf,%lf,%lf", &l, &j, &o) >= 1;
	*lag = l / 2000, *jitter = j / 2000, *loss = o / 100;
	return read;
}
// Whether a packet is held (or lost) by JSRF_NET_BAD
bool Holds(bool out, const uint8_t * packet, size_t size, const sockaddr_in & from) {
	double lag, jitter, loss;
	if (!BadNet(&lag, &jitter, &loss)) return false;
	static std::mt19937 random{ 12345 };
	if (std::uniform_real_distribution<double>(0, 1)(random) < loss) return true;
	double due = Now() + lag + std::uniform_real_distribution<double>(0, jitter)(random);
	Held held{ due, out, std::vector<uint8_t>(packet, packet + size), from };
	auto at = s_held.end();
	while (at != s_held.begin() && (at - 1)->due > due) --at;
	s_held.insert(at, held);
	return true;
}

void SendNow(const uint8_t * packet, size_t size) {
	if (s_socket != INVALID_SOCKET) sendto(s_socket, (const char *)packet, (int)size, 0, (const sockaddr *)&s_server, sizeof s_server);
}
void SendRaw(const uint8_t * packet, size_t size) {
	if (!Holds(true, packet, size, s_server)) SendNow(packet, size);
}
// A packet from the socket, or one of those JSRF_NET_BAD held that is due: its size, or -1 when there is none
int ReceiveRaw(uint8_t * packet, size_t room, sockaddr_in & from) {
	for (;;) {
		if (!s_held.empty() && s_held.front().due <= Now()) {
			Held held = s_held.front();
			s_held.pop_front();
			if (held.out) { SendNow(held.bytes.data(), held.bytes.size()); continue; }
			memcpy(packet, held.bytes.data(), std::min(room, held.bytes.size()));
			from = held.from;
			return (int)std::min(room, held.bytes.size());
		}
		socklen_t fromSize = sizeof from;
		int got = s_socket == INVALID_SOCKET ? -1 : recvfrom(s_socket, (char *)packet, (int)room, 0, (sockaddr *)&from, &fromSize);
		if (got == SOCKET_ERROR) {
			int error = WSAGetLastError();
			if (error == WSAECONNRESET || error == WSAEMSGSIZE) continue;
			return -1;
		}
		if (got < 0) return -1;
		if (Holds(false, packet, (size_t)got, from)) continue;
		return got;
	}
}

void Send(Type type, const Writer & w) {
	if (w.full || !s_welcomed) return;
	uint8_t packet[MAX_PACKET];
	SendRaw(packet, Seal(s_link, packet, type, w.data, w.size));
}

void CloseSocket() {
	if (s_socket != INVALID_SOCKET) closesocket(s_socket);
	s_socket = INVALID_SOCKET;
}

void Fail(const std::string & why) {
	CloseSocket();
	s_state = FAILED;
	s_failure = why;
	s_welcomed = false;
	Log("%s", why.c_str());
}

bool OpenSocket() {
	static bool started;
	if (!started) {
		WSADATA data;
		if (WSAStartup(MAKEWORD(2, 2), &data)) return false;
		started = true;
	}
	CloseSocket();
	s_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (s_socket == INVALID_SOCKET) return false;
	sockaddr_in local = {};
	local.sin_family = AF_INET;
	if (bind(s_socket, (sockaddr *)&local, sizeof local)) { CloseSocket(); return false; }
	u_long on = 1;
	ioctlsocket(s_socket, FIONBIO, &on);
	BOOL off = FALSE;
	DWORD bytes = 0;
	WSAIoctl(s_socket, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, nullptr, 0, &bytes, nullptr, nullptr);
	int size = 1 << 19;
	setsockopt(s_socket, SOL_SOCKET, SO_RCVBUF, (const char *)&size, sizeof size);
	return true;
}

// Begins (or begins again) the connection: a new key for the session, and HELLO until the server answers
void Begin() {
	if (!OpenSocket()) { Fail("Could not open a network port."); return; }
	BCryptGenRandom(nullptr, s_gameSecret, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
	crypto_x25519_public_key(s_gamePublic, s_gameSecret);
	s_link = Link();
	s_welcomed = false;
	s_state = CONNECTING;
	s_began = Now();
	s_clock.clear(), s_clockSet = false;   // (the server may have started again, with a clock begun again)
	s_held.clear();
	s_sent = 0;
	{
		std::lock_guard<std::mutex> guard(s_lookupLock);
		s_lookupDone = false;
	}
	std::thread(Lookup, ServerText()).detach();
}

void Welcome(const uint8_t * packet, size_t size) {
	if (s_welcomed || size < HEADER + 80) return;
	const uint8_t * lasting = packet + HEADER, * fresh = packet + HEADER + 32, * proof = packet + HEADER + 64;
	uint8_t pinned[32];
	std::string key = ServerKey();
	if (!key.empty() && (!FromHex(key, pinned, 32) || crypto_verify32(pinned, lasting))) {
		Fail("The server is not the one this game knows (its key differs).");
		return;
	}
	uint8_t a[32], b[32], expected[16];
	crypto_x25519(a, s_gameSecret, lasting);
	crypto_x25519(b, s_gameSecret, fresh);
	s_link.session = SessionOf(packet);
	SessionKey(lasting, fresh, s_gamePublic, a, b, s_link.key);
	crypto_wipe(a, 32);
	crypto_wipe(b, 32);
	WelcomeProof(s_link.key, s_link.session, expected);
	if (crypto_verify16(expected, proof)) return;   // not an answer to this HELLO
	s_link.server = false;
	s_welcomed = true;
	s_sent = 0;
}

void SendJoin() {
	uint8_t secret[32];
	OwnSecret(secret);
	Writer w;
	w.str(JET2_VERSION);
	w.bytes(secret, 32);
	w.str(s_ownName);
	w.u8((uint8_t)s_persona);
	Send(JOIN, w);
	crypto_wipe(secret, 32);
	crypto_wipe(w.data, sizeof w.data);
}

void SendPieces(Reader & r) {
	int size = r.u8();
	uint64_t hash = r.u64();
	int n = r.u8();
	if (!r.ok || size >= KINDS || n > 16) return;
	Picture * p = FindPicture(size, hash);
	if (!p || !p->own || !p->whole) return;
	for (; n > 0; n--) {
		size_t index = r.u16(), from = index * PIECE;
		if (!r.ok || from >= p->bytes.size()) return;
		size_t length = std::min(PIECE, p->bytes.size() - from);
		bool empty = true;
		for (size_t i = 0; i < length && empty; i++) empty = p->bytes[from + i] == 0;
		Writer w;
		w.u8((uint8_t)size);
		w.u64(hash);
		w.u16((uint16_t)index);
		w.u16((uint16_t)(empty ? 0 : length));
		if (!empty) w.bytes(&p->bytes[from], length);
		Send(PIECES, w);
	}
}

void TakePiece(Reader & r) {
	int size = r.u8();
	uint64_t hash = r.u64();
	size_t index = r.u16(), length = r.u16();
	uint8_t bytes[PIECE] = {};
	if (length > PIECE) return;
	r.bytes(bytes, length);
	if (!r.ok || size >= KINDS) return;
	Picture * p = FindPicture(size, hash);
	size_t from = index * PIECE;
	if (!p || p->whole || p->bad || from >= p->bytes.size() || p->asked[index] < 0) return;
	size_t expected = std::min(PIECE, p->bytes.size() - from);
	if (length != 0 && length != expected) return;
	memcpy(&p->bytes[from], bytes, expected);
	p->asked[index] = -1;
	if (--p->missing) return;
	if (PictureHash(p->bytes.data(), p->bytes.size()) == hash) {
		std::string why;
		if (size == MODEL_DAT && !modelcheck::CheckDat(p->bytes.data(), p->bytes.size(), &why)) p->bad = true;
		if (size == MODEL_BIN && !modelcheck::CheckBin(p->bytes.data(), p->bytes.size(), &why)) p->bad = true;
		if (p->bad) Log("a model is refused: %s", why.c_str());
		else p->whole = true;
		return;
	}
	p->bad = ++p->failures >= 2;
	p->missing = p->asked.size();
	std::fill(p->asked.begin(), p->asked.end(), 0.0);
}

// Ask the server for pieces of a missing picture; false when enough are in flight
bool Fetch(int size, uint64_t hash, double now, int & budget, int & fetching, size_t bytes = 0) {
	if (!bytes) bytes = PICTURE[size];
	Picture * p = FindPicture(size, hash);
	if (p && (p->whole || p->bad || p->bytes.size() != bytes)) return true;
	if (++fetching > 4) return false;
	if (!p) {
		auto held = [] { size_t n = 0; for (const Picture & q : s_pictures) n += q.own ? 0 : q.bytes.size(); return n; };
		while (s_pictures.size() >= 96 || held() + bytes > (48u << 20)) {
			size_t oldest = s_pictures.size();
			for (size_t i = 0; i < s_pictures.size(); i++)
				if (!s_pictures[i].own && (oldest == s_pictures.size() || s_pictures[i].used < s_pictures[oldest].used)) oldest = i;
			if (oldest == s_pictures.size()) return false;
			s_pictures.erase(s_pictures.begin() + oldest);
		}
		Picture fresh = {};
		fresh.size = size;
		fresh.hash = hash;
		fresh.bytes.resize(bytes);
		fresh.asked.assign((bytes + PIECE - 1) / PIECE, 0.0);
		fresh.missing = fresh.asked.size();
		fresh.used = now;
		s_pictures.push_back(fresh);
		p = &s_pictures.back();
	}
	Writer w;
	w.u8((uint8_t)size);
	w.u64(hash);
	std::vector<uint16_t> pieces;
	for (size_t i = 0; i < p->asked.size() && (int)pieces.size() < std::min(budget, 16); i++)
		if (p->asked[i] >= 0 && (p->asked[i] == 0 || now - p->asked[i] > 0.5)) {
			p->asked[i] = now;
			pieces.push_back((uint16_t)i);
		}
	if (pieces.empty()) return true;
	budget -= (int)pieces.size();
	w.u8((uint8_t)pieces.size());
	for (uint16_t piece : pieces) w.u16(piece);
	Send(PIECEASK, w);
	return true;
}

// Send our skin to the server and ask for the skins of players we can see
void Skins(double now) {
	if (now - s_ownSkinLooked >= 1) {
		s_ownSkinLooked = now;
		int kinds[SKIN_MOST];
		uint64_t hashes[SKIN_MOST];
		const uint8_t * bytes[SKIN_MOST];
		Skin mine;
		int character = s_mine.character;
		if (HostSkinMine(character, kinds, hashes, bytes)) {
			mine.character = (uint8_t)character;
			for (int i = 0; i < SKIN_MOST; i++) {
				if (!hashes[i]) continue;
				mine.kind[i] = (uint8_t)kinds[i], mine.hash[i] = hashes[i];
				if (Picture * p = FindPicture(kinds[i], hashes[i])) { if (p->own) continue; }
				Picture p = {};
				p.size = kinds[i];
				p.hash = hashes[i];
				p.own = p.whole = true;
				p.bytes.assign(bytes[i], bytes[i] + PICTURE[kinds[i]]);
				s_pictures.push_back(p);
			}
		}
		const std::vector<uint8_t> * files[2] = {};
		if (HostModelMine(character, files)) {
			mine = Skin();
			mine.character = (uint8_t)character;
			for (int i = 0; i < 2; i++) {
				if (!files[i]) continue;
				mine.model[i] = PictureHash(files[i]->data(), files[i]->size());
				mine.modelBytes[i] = (uint32_t)files[i]->size();
				if (Picture * p = FindPicture(MODEL_DAT + i, mine.model[i])) { if (p->own) continue; }
				Picture p = {};
				p.size = MODEL_DAT + i;
				p.hash = mine.model[i];
				p.own = p.whole = true;
				p.bytes = *files[i];
				s_pictures.push_back(p);
			}
		}
		for (size_t i = 0; i < s_pictures.size();) {   // drop our old skin pictures
			const Picture & p = s_pictures[i];
			bool used = false;
			for (int k = 0; k < SKIN_MOST; k++) used = used || (mine.kind[k] == p.size && mine.hash[k] == p.hash);
			for (int k = 0; k < 2; k++) used = used || (MODEL_DAT + k == p.size && mine.model[k] == p.hash);
			if (p.own && p.size >= SIZES && !used) s_pictures.erase(s_pictures.begin() + i);
			else i++;
		}
		if (!(mine == s_ownSkin)) {
			s_ownSkin = mine, s_ownSkinSent = 0;
			if (mine.character != SKIN_NONE) Log("this player's skin of character %d changed", mine.character);
		}
	}
	if (now - s_ownSkinSent >= 3) {
		s_ownSkinSent = now;
		Writer w;
		PutSkin(w, s_ownSkin);
		Send(SKIN, w);
	}
	static double asked;
	if (now - asked < 0.5) return;
	asked = now;
	Writer w;
	w.u8(0);
	int n = 0;
	for (Remote & r : s_remotes) {
		if (!r.slot || n >= 24) continue;
		Skinned & s = s_skins[r.slot];
		auto who = s_roster.slots.find(r.slot);
		int painter = who == s_roster.slots.end() ? -1 : who->second.first;
		if (painter != s.painter) s = Skinned{ Skin(), false, 0, painter };   // slot taken by someone else
		if (s.known ? now - s.asked < 5 : now - s.asked < 1) continue;
		s.asked = now;
		w.u8((uint8_t)r.slot);
		n++;
	}
	w.data[0] = (uint8_t)n;
	if (n) Send(SKINASK, w);
}

// The pictures of the painters being shown that this game lacks, asked of the server: twelve pieces a tenth of a
// second; and the choices of painters not known yet, or not asked again for a while (a player may choose again)
void AskWorld(double now) {
	if (now - s_choicesAsked >= 0.5) {
		s_choicesAsked = now;
		Writer w;
		w.u8(0);
		int n = 0;
		for (auto & c : s_chosen) {
			if (n >= 24 || now - c.second.used > 30) continue;
			if (c.second.known ? now - c.second.asked < 15 : now - c.second.asked < 1) continue;
			c.second.asked = now;
			w.u32(c.first);
			n++;
		}
		w.data[0] = (uint8_t)n;
		if (n) Send(CHOICEASK, w);
	}
	if (now - s_piecesAsked < 0.1) return;
	s_piecesAsked = now;
	int budget = 12, fetching = 0;
	for (auto & c : s_chosen) {
		if (!c.second.known || now - c.second.used > 30 || c.first == OwnerOf(s_painter, s_gang)) continue;
		for (int size = 0; size < SIZES && budget > 0; size++)
			if (c.second.choice.custom >> size & 1)
				if (!Fetch(size, c.second.choice.hash[size], now, budget, fetching)) return;
	}
	// the skins of the others shown
	for (Remote & r : s_remotes) {
		if (!r.slot) continue;
		auto found = s_skins.find(r.slot);
		if (found == s_skins.end() || !found->second.known) continue;
		const Skin & skin = found->second.skin;
		for (int i = 0; i < SKIN_MOST && budget > 0; i++)
			if (skin.hash[i] && !Fetch(skin.kind[i], skin.hash[i], now, budget, fetching)) return;
		for (int i = 0; i < 2 && budget > 0; i++)
			if (skin.model[i] && !Fetch(MODEL_DAT + i, skin.model[i], now, budget, fetching, skin.modelBytes[i])) return;
	}
}

void Receive(double now) {
	for (;;) {
		uint8_t packet[MAX_PACKET + 64];
		sockaddr_in from = {};
		int got = ReceiveRaw(packet, sizeof packet, from);
		if (got < 0) return;
		if (from.sin_addr.s_addr != s_server.sin_addr.s_addr || from.sin_port != s_server.sin_port) continue;
		int type = Kind(packet, (size_t)got);
		if (type == WELCOME) { Welcome(packet, (size_t)got); continue; }
		if (!Sealed(type) || !s_welcomed || SessionOf(packet) != s_link.session) continue;
		size_t bodySize = 0;
		if (!Open(s_link, packet, (size_t)got, bodySize)) continue;
		s_heard = now;
		Reader r{ packet + HEADER, bodySize };
		switch (type) {
		case ACCEPT: {
			if (s_state == CONNECTED) break;
			int slot = r.u8(), painter = r.u16(), most = r.u8(), start = (int)r.u32();
			std::string world = r.str(), motd = r.str(), name = r.str();
			int gang = r.u8();
			bool known[GANGS + 1] = {};
			Choice choice[GANGS + 1] = {};
			for (int g = 1; g <= GANGS; g++) {
				known[g] = r.u8() != 0;
				GetChoice(r, choice[g]);
			}
			int persona = r.u8();
			std::vector<Persona> personas;
			for (int n = r.u8(); n > 0 && r.ok; n--) {
				Persona one;
				one.which = r.u8(), one.gang = r.u8(), one.cash = (int)r.u32(), one.reputation = r.u16();
				if (one.which < PERSONAS && one.gang <= GANGS && personas.size() < (size_t)PERSONAS) personas.push_back(one);
			}
			if (!r.ok || !slot || !painter || gang > GANGS || persona >= PERSONAS) break;
			s_persona = persona, s_personas = personas;
			if (!s_again) {   // (connected again, this player is in the gang they have here)
				s_gang = gang;
				s_ownChosen = false;
				for (int g = 1; g <= GANGS; g++) s_kept[g] = known[g] && (choice[g].custom & CHOSEN), s_keptChoice[g] = choice[g];
			}
			s_slot = slot, s_painter = painter, s_most = most, s_startPlace = start;
			s_worldName = PlainText(world, 32) ? world : "the server";
			s_motd = PlainText(motd, 200) ? motd : "";
			if (PlainText(name, NAME_MAX)) s_ownName = name;
			s_state = CONNECTED;
			s_lineTaken = s_lineNumber;
			Log("connected to %s as %s (painter %d)%s", s_worldName.c_str(), s_ownName.c_str(), painter, s_again ? ", again" : "");
			if (!s_again && !s_motd.empty()) ChatShow(s_motd);
			if (s_again) ChatShow("Connected again.");
			break;
		}
		case REFUSE: {
			std::string why = r.str();
			Fail(PlainText(why, 200) ? why : "The server would not let this game in.");
			return;
		}
		case BYE: {
			std::string why = r.str();
			std::string text = why == "removed" ? "You were removed from the server." : why == "banned" ? "You are banned from this server." :
			                   PlainText(why, 200) ? "The server closed: " + why + "." : "The server closed.";
			ChatShow(text);
			Fail(text);
			return;
		}
		case STATES:
			for (int n = r.u8(); n > 0 && r.ok; n--) {
				int slot = r.u8();
				GhostState state;
				if (!GetState(r, state)) break;
				if (slot != s_slot && slot >= 1 && slot <= MOST_PLAYERS) Heard(slot, state, now);
			}
			break;
		case UPDATE: {
			uint32_t time = r.u32(), sprayTaken = r.u32();
			uint16_t said = r.u16();
			int players = r.u8();
			if (!r.ok) break;
			s_serverTime = time;
			s_players = players;
			if (sprayTaken > s_sprayTaken && sprayTaken <= s_sprayNumber) s_sprayTaken = sprayTaken;
			// the sprays the server has taken are the table's now (its word of the tag follows)
			while (!s_sprays.empty() && s_sprays.front().number <= s_sprayTaken) {
				const Spray & s = s_sprays.front();
				s_paint[s.tag].owner[s.mark] = (uint16_t)s_painter;
				s_paint[s.tag].gang[s.mark] = s.gang;
				s_sprays.pop_front();
			}
			while (!s_said.empty() && (int16_t)(s_said.front().first - said) <= 0) s_said.pop_front();
			Account account;
			account.cash = r.u32(), account.characters = r.u32();
			r.bytes(account.tags, sizeof account.tags);
			if (r.ok) {
				if (!s_accountKnown || account.cash != s_account.cash) Log("this player has $%u", account.cash);
				s_account = account, s_accountKnown = true;
			}
			// then where everyone is (a server before 0.9.16 says nothing of it)
			if (r.ok && r.left) {
				uint8_t where[MOST_PLAYERS + 1];
				memset(where, NOWHERE, sizeof where);
				for (int n = r.u8(); n > 0 && r.ok; n--) {
					int slot = r.u8(), mission = r.u8();
					if (r.ok && slot >= 1 && slot <= MOST_PLAYERS) where[slot] = (uint8_t)mission;
				}
				if (r.ok) memcpy(s_where, where, sizeof where);
			}
			break;
		}
		case ITEMS: {
			// Each is sent the moment it came to the server (ITEMS_AT_ONCE), and again with the updates, all this player
			// has not had in order, for one that was lost: one that came the first way is done then and there, and not
			// again when it comes the second (s_itemsDone)
			int head = r.u8();
			bool once = (head & ITEMS_AT_ONCE) != 0;
			for (int n = head & ~ITEMS_AT_ONCE; n > 0; n--) {
				uint32_t number = r.u32();
				int slot = r.u8();
				Item item;
				if (!GetItem(r, item)) break;
				if (number <= s_itemsHave) continue;
				bool done = s_itemsDone.count(number) != 0;
				if (once) s_itemsDone.insert(number);
				else s_itemsHave = number;
				while (!s_itemsDone.empty() && (*s_itemsDone.begin() <= s_itemsHave || s_itemsDone.size() > 256)) s_itemsDone.erase(s_itemsDone.begin());
				if (done) continue;
				if ((item.kind == ITEM_ADMIN) != (slot == 0)) continue;   // (an admin's is the server's own, and nothing else is)
				if (slot != s_slot && s_itemsIn.size() < 64) s_itemsIn.push_back(item);
			}
			break;
		}
		case PAINT: {
			uint32_t from = r.u32();
			int n = r.u8();
			if (!r.ok || from > s_paintRevision) break;   // of use when this game has everything up to there
			uint32_t last = 0;
			for (; n > 0; n--) {
				uint32_t revision = r.u32();
				int tag = r.u16();
				uint16_t owner[PAINT_MARKS];
				uint8_t gang[PAINT_MARKS];
				r.bytes(owner, sizeof owner);
				r.bytes(gang, sizeof gang);
				for (uint8_t & g : gang) g = g > GANGS ? 0 : g;
				if (!r.ok || tag >= PAINT_TAGS || revision < last) break;
				last = revision;
				if (revision <= s_paint[tag].revision) continue;
				memcpy(s_paint[tag].owner, owner, sizeof owner);
				memcpy(s_paint[tag].gang, gang, sizeof gang);
				s_paint[tag].revision = revision;
			}
			if (last > s_paintRevision) s_paintRevision = last;
			break;
		}
		case CHATS: {
			struct Said { uint32_t number; int kind; std::string name, text; uint32_t colour; };
			std::vector<Said> lines;
			int count = r.u8();
			for (int n = count; n > 0; n--) {
				Said one = {};
				one.number = r.u32();
				one.kind = r.u8();
				one.name = r.str(), one.text = r.str();
				if (!r.ok) break;
				lines.push_back(one);
			}
			// then the colour of each line's name (red, green, blue; none: all 0), which a server before 0.9.16 does not send
			if ((int)lines.size() == count && r.left >= 3 * lines.size())
				for (Said & one : lines) {
					uint8_t part[3];
					r.bytes(part, 3);
					one.colour = (uint32_t)(part[0] << 16 | part[1] << 8 | part[2]);
				}
			for (const Said & one : lines) {
				if (one.number <= s_linesHave) continue;
				s_linesHave = one.number;
				if (!PlainText(one.text, 200, one.kind != 0) || (one.kind == 0 && !PlainText(one.name, NAME_MAX))) continue;
				if (one.kind == 0) ChatShow(one.name + ": " + one.text, one.colour ? (int)one.name.size() : 0, one.colour);
				else ChatShow(one.text);
				if (one.kind == 2) s_announce = { now, s_chat.back().text };   // an admin's announcement: large, too
			}
			break;
		}
		case NOTICE: {
			std::string text = r.str();
			static std::string last;
			static double lastAt;
			if (PlainText(text, 240, true) && !(text == last && now - lastAt < 1)) ChatShow(text);
			last = text, lastAt = now;
			break;
		}
		case ROSTER: {
			uint32_t revision = r.u32();
			int part = r.u8(), parts = r.u8(), n = r.u8();
			if (!r.ok || parts < 1 || parts > 8 || part >= parts || revision == s_roster.revision) break;
			if (s_rosterNext.revision != revision) s_rosterNext = Roster{ revision, parts, 0, {} };
			if (s_rosterNext.got >> part & 1) break;
			std::vector<int> listed;   // the part's players in its order, the ones not taken too
			bool whole = true;
			for (; n > 0; n--) {
				int slot = r.u8(), painter = r.u16(), gang = r.u8(), wins = r.u16();
				std::string name = r.str();
				if (!r.ok) { whole = false; break; }
				listed.push_back(slot);
				if (slot >= 1 && slot <= MOST_PLAYERS && PlainText(name, NAME_MAX)) {
						s_rosterNext.slots[slot] = { painter & 0x7FFF, name };   // (the top bit says a bot)
						if (painter & 0x8000) s_rosterNext.bots.insert(slot);
						s_rosterNext.gangs[slot] = gang > GANGS ? 0 : gang;
						s_rosterNext.wins[slot] = wins;
					}
			}
			// then the colour of each one's name (red, green, blue; none: all 0), which a server before 0.9.16 does not send
			if (whole && r.left >= 3 * listed.size())
				for (int slot : listed) {
					uint8_t rgb[3];
					r.bytes(rgb, 3);
					uint32_t colour = (uint32_t)(rgb[0] << 16 | rgb[1] << 8 | rgb[2]);
					if (colour && s_rosterNext.slots.count(slot)) s_rosterNext.colours[slot] = colour;
				}
			// then each one's cash, which a server before 0.9.18 does not send
			if (whole && r.left >= 4 * listed.size())
				for (int slot : listed) {
					uint32_t cash = r.u32();
					if (s_rosterNext.slots.count(slot)) s_rosterNext.cash[slot] = cash;
				}
			s_rosterNext.got |= 1 << part;
			if (s_rosterNext.got == (1 << parts) - 1) s_roster = s_rosterNext;
			break;
		}
		case CHOICES:
			for (int n = r.u8(); n > 0; n--) {
				uint32_t id = r.u32();
				Choice choice;
				GetChoice(r, choice);
				if (!r.ok) break;
				auto found = s_chosen.find(id);
				if (found != s_chosen.end()) {
					found->second.known = true;
					found->second.choice = choice;
				}
			}
			break;
		case EVENT: {
			int phase = r.u8(), id = r.u16(), race = r.u8(), kind = r.u8(), mission = r.u8();
			uint32_t stake = r.u32();
			int bets = r.u8();
			double until = now + r.u32() / 1000.0;
			std::string by = r.str();
			std::vector<Racer> racers;
			int me = -1;
			for (int n = r.u8(); n > 0 && r.ok; n--) {
				Racer one;
				one.slot = r.u8(), one.flags = r.u8(), one.lap = r.u8(), one.section = r.u16(), one.time = r.u32();
				if (one.slot == s_slot) me = (int)racers.size();
				racers.push_back(one);
			}
			int laps = r.u8();
			double go = r.u32() / 1000.0;
			if (!r.ok || phase > EVENT_RESULTS || race >= (int)(sizeof RACES / sizeof *RACES) || kind > EVENT_TAG || mission > 99) break;
			// One who is out of a Tagger's Tag is out of the event, a moment after they fell: they go back to the world
			// (Mission/NetRace.cpp) and do not wait for the others. The server keeps their place in it, and their bet.
			{
				static int outId = -1;
				static double outAt;
				if (kind == EVENT_TAG && phase >= EVENT_PLAY && me >= 0 && (racers[me].flags & RACER_OUT)) {
					if (outId != id) outId = id, outAt = now;
					if (now - outAt >= 3.0) me = -1;
				}
			}
			// (the earliest end heard of a phase is the one that was the least on its way)
			if (phase == s_event.phase && id == s_event.id && phase != EVENT_PLAY) until = std::min(until, s_event.until);
			if (phase != s_event.phase) Log("the event is in phase %d, this player %s", phase, me < 0 ? "not in it" : "in it");
			if (id != s_event.id) s_eventLap = s_eventSection = 0, s_eventTime = 0;
			s_event = { phase, id, race, me, until, now, PlainText(by, NAME_MAX) ? by : "Someone", racers, kind, mission, stake, bets, std::max(1, laps), go };
			break;
		}
		case PIECEASK: SendPieces(r); break;
		case PIECES: TakePiece(r); break;
		case SKINS:
			for (int n = r.u8(); n > 0 && r.ok; n--) {
				int slot = r.u8();
				Skin skin;
				GetSkin(r, skin);
				if (!r.ok || slot < 1 || slot > MOST_PLAYERS) break;
				Skinned & s = s_skins[slot];
				if (!s.known || !(s.skin == skin)) Log("player %d's skin: character %d", slot, skin.character == SKIN_NONE ? -1 : skin.character);
				s.skin = skin, s.known = true;
			}
			break;
		case CLOCK: ClockHeard(r, now); break;
		case DID: {   // the server has this player's doings up to that one
			uint16_t itemed = r.u16();
			while (r.ok && !s_itemsOut.empty() && (int16_t)(s_itemsOut.front().first - itemed) <= 0) s_itemsOut.pop_front();
			break;
		}
		default: break;
		}
	}
}

// What this player did that the others must know of now (netwire.h's DID): sent the moment it is done, and again
// every DID_AGAIN seconds until the server says it has it
double s_didSent;
void SendDid(double now, bool fresh = false) {
	if (s_itemsOut.empty() || (!fresh && now - s_didSent < DID_AGAIN) || s_state != CONNECTED) return;
	s_didSent = now;
	Writer w;
	size_t n = std::min(s_itemsOut.size(), (size_t)16);
	w.u8((uint8_t)n);
	for (size_t i = 0; i < n; i++) {
		w.u16(s_itemsOut[i].first);
		PutItem(w, s_itemsOut[i].second);
	}
	Send(DID, w);
}
extern "C" int HostNetInEvent(void);

// Each tick of play and each frame of the menu: the packets, and what is due to be sent
void Leave();

void Poll() {
	if (s_state != CONNECTING && s_state != CONNECTED) return;
	// back at the title from the online game (the pause screen's Return to Title): the world is left
	static bool played;
	if (!s_followed) played = false;
	else if (HostInStory()) played = true;
	else if (played && HostAtTitle()) {   // (not the garage's menus: the graffiti menu, another character)
		Log("back at the title: leaving the server");
		Leave();
		return;
	}
	double now = Now();
	if (s_state == CONNECTING && s_server.sin_port == 0) {
		std::lock_guard<std::mutex> guard(s_lookupLock);
		if (s_lookupDone) {
			if (!s_lookupOk) {
				s_lookupDone = false;
				if (!s_again) { Fail("The server could not be found. Check your connection."); return; }
			} else {
				s_server = s_lookupAddress;
			}
		}
	}
	Receive(now);
	if (s_state == CONNECTING) {
		if (s_server.sin_port && now - s_sent > 0.5) {
			s_sent = now;
			if (!s_welcomed) {
				uint8_t packet[HELLO_SIZE] = {};
				Header(packet, HELLO, 0);
				memcpy(packet + HEADER, s_gamePublic, 32);
				SendRaw(packet, sizeof packet);
			} else {
				SendJoin();
			}
		}
		if (!s_again && now - s_began > 10) Fail("No answer from the server.");
		if (s_again && now - s_began > 20) Begin();   // (and again, until it answers or the player leaves)
		return;
	}
	if (now - s_heard > 6) {
		Log("the server has not been heard for six seconds: connecting again");
		ChatShow("Lost the connection to the server: connecting again...");
		s_again = true;
		s_server = {};
		Begin();
		return;
	}
	// this player's state each tick, 120 times a second at the most (the server sends it on to those nearest them
	// the moment it comes), stamped with the server's clock as it is sent
	double every = s_mine.place >= 0 ? 1.0 / 120 - 0.0005 : 0.5;
	if (now - s_stateSent >= every) {
		s_stateSent = now;
		s_mine.stamp = (uint32_t)(int64_t)(ServerNow() * 1000);
		Writer w;
		PutState(w, s_mine);
		Send(STATE, w);
	}
	if (now - s_clockAsked >= (s_clock.size() < 8 || HostNetInEvent() ? 0.1 : 0.5)) {
		s_clockAsked = now;
		Writer w;
		w.u32((uint32_t)(int64_t)(now * 1000));
		Send(CLOCK, w);
	}
	SendDid(now);
	if (now - s_statusSent >= 0.2) {
		s_statusSent = now;
		Writer w;
		w.u32(s_serverTime);
		w.u32(s_paintRevision);
		w.u32(s_linesHave);
		w.u32(s_roster.revision);
		w.u8(s_ownChosen ? 1 : 0);
		PutChoice(w, s_ownChoice);
		w.u8((uint8_t)s_gang);
		w.u16((uint16_t)s_event.id);
		w.u8((uint8_t)(s_eventWishId == s_event.id ? s_eventWish : 0));
		w.u8((uint8_t)s_eventLap);
		w.u16((uint16_t)s_eventSection);
		w.u32(s_eventTime);
		size_t n = std::min(s_sprays.size(), (size_t)60);
		w.u8((uint8_t)n);
		for (size_t i = 0; i < n; i++) {
			w.u32(s_sprays[i].number);
			w.u16(s_sprays[i].tag);
			w.u8(s_sprays[i].mark);
		}
		n = std::min(s_said.size(), (size_t)2);
		w.u8((uint8_t)n);
		for (size_t i = 0; i < n; i++) {
			w.u16(s_said[i].first);
			w.str(s_said[i].second);
		}
		w.u32(s_itemsHave);
		Send(STATUS, w);
	}
	AskWorld(now);
	Skins(now);
	for (Remote & r : s_remotes)
		if (r.slot && now - r.heard > 1.5) r.slot = 0;
}

void Leave() {
	if (s_welcomed) {
		Writer w;
		w.str("");
		for (int i = 0; i < 2; i++) Send(BYE, w);
	}
	CloseSocket();
	s_state = CLOSED;
	s_welcomed = false;
	s_again = false;
	s_typingOpen = false;
}

bool Connected() { return s_state == CONNECTED || (s_state == CONNECTING && s_again); }

}  // namespace

// For the story's save (host/sync.cpp), which is the same player's on the same server: the secret (false: a second
// copy of the game, which is nobody), and the server and its key. The secret may be another's from one time to the
// next: the launcher's Link page puts another device's in its place (host/vault.h)
bool HostNetOwnSecret(uint8_t secret[32]) { return OwnSecret(secret); }
std::string HostNetServerText() { return ServerText(); }
std::string HostNetServerKeyText() { return ServerKey(); }

extern "C" {

// ---- the title's Online (src/JSRF/Menu/NetLobby.cpp) ----
// Whether there is a server to connect to
int HostNetOnlineAvailable(void) { return !ServerText().empty(); }

void HostNetConnect(void) {
	if (s_state == CONNECTING || s_state == CONNECTED) return;
	s_ownName = PlainText(g_options.name, NAME_MAX) ? g_options.name : "Rudie";
	s_again = false;
	s_followed = false;
	s_server = {};
	WorldReset();
	s_chat.clear();
	Begin();
	Log("connecting to %s as %s", ServerText().c_str(), s_ownName.c_str());
}

void HostNetCancel(void) { Leave(); }

// This game's players of the world (netwire.h's PERSONAS; Menu/NetLobby.cpp): the one it is connected as; each of
// them by its place in the list, 0 past the last; and connecting again as another
int HostNetPersona(void) { return s_persona; }
int HostNetPersonas(int index, int * which, int * gang, int * cash, int * reputation) {
	if (!Connected() || index < 0 || index >= (int)s_personas.size()) return 0;
	*which = s_personas[index].which, *gang = s_personas[index].gang, *cash = s_personas[index].cash, *reputation = s_personas[index].reputation;
	return 1;
}
// The player of the world and the character last played there (save/online.last, beside the key), which the
// launcher's Online starts as (host/start.cpp): kept as they are played, read as the game starts
static std::wstring LastPath() {
	std::wstring path = SecretPath();
	return path.substr(0, path.size() - 3) + L"last";
}
void HostNetRemember(int character) {
	static int kept = -1, keptPersona = -1;
	if (!Connected() || character < 0 || (character == kept && s_persona == keptPersona)) return;
	kept = character, keptPersona = s_persona;
	if (FILE * file = _wfopen(LastPath().c_str(), L"w")) {
		fprintf(file, "%d %d\n", s_persona, character);
		fclose(file);
	}
}
int HostNetRemembered(int * persona, int * character) {
	FILE * file = _wfopen(LastPath().c_str(), L"r");
	if (!file) return 0;
	int read = fscanf(file, "%d %d", persona, character);
	fclose(file);
	return read == 2 && *persona >= 0 && *persona < PERSONAS && *character >= 0;
}
// (before the game connects: the one it joins as)
void HostNetPersonaFirst(int which) {
	if (which >= 0 && which < PERSONAS && !Connected()) s_persona = which;
}
void HostNetPersonaPick(int which) {
	if (which < 0 || which >= PERSONAS || which == s_persona) return;
	Leave();
	s_persona = which;
	HostNetConnect();
}

// 0 closed, 2 connecting, 3 connected, 5 failed: what the menu and the game ask (host/start.cpp: an online game has
// no scenes)
int HostNetState(void) {
	switch (s_state) {
	case CONNECTING: return s_again ? 3 : 2;
	case CONNECTED: return 3;
	case FAILED: return 5;
	default: return 0;
	}
}

// Once a frame while the menu is open: the packets, and the state; the line to show is written to text
int HostNetLobby(char * text, int size) {
	Poll();
	std::string t;
	if (s_state == CONNECTING) t = "Connecting to the server...";
	else if (s_state == CONNECTED) t = "Connected.";
	else if (s_state == FAILED) t = s_failure;
	snprintf(text, size, "%s", t.c_str());
	return HostNetState();
}

// The mission of chapter 9 to begin in, once connected (once each time): the stage the server names, a stage of the
// world (a multiple of 5 below 94) this disc has, or the Garage (0)
int HostNetFollow(int * mission) {
	if (s_state != CONNECTED || s_followed) return 0;
	s_followed = true;
	int number = s_startPlace % 1000;
	*mission = 0;
	wchar_t name[40];
	swprintf(name, 40, L"Media\\Mission\\mssn09%02d.bin", number);
	if (s_startPlace / 1000 == 9 && number > 0 && number < 94 && number % 5 == 0 &&
	    GetFileAttributesW((HostDataFolder() + name).c_str()) != INVALID_FILE_ATTRIBUTES) *mission = number;
	Log("beginning in mission %d", *mission);
	return 1;
}

// The name, typed in the Online menu: opened with the one jsrf.ini has; Enter keeps it (and writes it there)
void HostNetNameEntry(int open) {
	s_entryOpen = open != 0;
	s_entryKey = 0;
	s_entry = open ? std::string(g_options.name) : "";
}

int HostNetNameText(char * text, int size) {
	if (!s_entryOpen) return 0;
	snprintf(text, size, "%s%s", s_entry.c_str(), fmod(Now(), 1.0) < 0.5 ? "_" : "");
	return 1;
}

int HostNetNameKey(void) {
	int key = s_entryKey;
	s_entryKey = 0;
	return key;
}

// Whether a name is set: the menu asks for one first
int HostNetHasName(void) { return PlainText(g_options.name, NAME_MAX); }

// Takes the name typed: 1 if it is one (letters, digits and punctuation, a space between words)
int HostNetNameDone(void) {
	std::string name = s_entry;
	while (!name.empty() && name.back() == ' ') name.pop_back();
	if (!PlainText(name, NAME_MAX)) return 0;
	snprintf(g_options.name, sizeof g_options.name, "%s", name.c_str());
	HostSetIniText("name", g_options.name);
	s_entryOpen = false;
	return 1;
}

// ---- the game ----
static void TestSay(void);
void HostNetEventJoin(void);
extern "C" void HostScreen(const char * format, ...);   // host/script.cpp
// This game's player, each tick (src/JSRF/Player/NetGhost.cpp)
void HostNetGhostSend(const GhostState * mine) {
	static int place = -2;
	if (mine->place != place) {
		place = mine->place;
		if (Connected()) Log(place < 0 ? "this player is not in play" : "this player is in chapter %d mission %d", place / 1000, place % 1000);
	}
	if (Connected() && place >= 0) HostScreen("online:stage mission=%d", place % 1000);   // (a flow waits for the stage a player came to)
	// how fast the player goes, by where they were a tick ago (in units a second of the game's clock), and a leap where
	// they were put somewhere: another place, or further in a tick than anyone skates
	static GhostState was;
	static double wasAt = -1;
	static int leaps;
	double at = HostGameSeconds();
	GhostState now = *mine;
	if (at != wasAt) {
		float d[3] = { now.position[0] - was.position[0], now.position[1] - was.position[1], now.position[2] - was.position[2] };
		double step = at - wasAt;
		bool leapt = wasAt < 0 || step <= 0 || step > 0.2 || now.place != was.place || d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > 3000.0 * 3000.0 * step * step;
		if (leapt) leaps++;
		for (int i = 0; i < 3; i++) now.velocity[i] = leapt ? 0.0f : (float)(d[i] / step);
		was = now, wasAt = at;
	} else {
		memcpy(now.velocity, s_mine.velocity, sizeof now.velocity);   // (the same tick told again)
	}
	now.leap = leaps & 0xFF;
	s_mine = now;
	if (Connected()) TestSay();
	// (a test's script steps on the lines of chat that are up: host/script.cpp)
	for (const ChatLine & line : s_chat)
		if (Now() - line.at <= 12) HostScreen("chat %s", line.text.c_str());
	if (Now() - s_announce.at <= ANNOUNCE) HostScreen("announce %s", s_announce.text.c_str());
	Poll();
}

// Another player as of now: 0 when nobody is that one. Where they are and which way they face as they are shown now
// (Shown), and their pose of a moment ago (PoseAt)
int HostNetGhostGet(int index, GhostState * theirs) {
	if (index < 0 || index >= 28 || !s_remotes[index].slot || !s_remotes[index].has) return 0;
	const Remote & r = s_remotes[index];
	*theirs = r.last;
	Shown(r, ServerNow(), theirs->position, theirs->velocity, theirs->angles);
	PoseAt(r, ServerNow(), theirs);
	return 1;
}

// The name of another player, as the world's roster has it: 0 when nobody is that one or the name is not known yet
int HostNetGhostName(int index, char * text, int size) {
	if (index < 0 || index >= 28 || !s_remotes[index].slot) return 0;
	auto found = s_roster.slots.find(s_remotes[index].slot);
	if (found == s_roster.slots.end()) return 0;
	snprintf(text, size, "%s", found->second.second.c_str());
	return 1;
}

// ---- the things of a race (netwire.h's Item; Mission/NetItems.cpp) ----
// A pickup of this game's was taken by its player: the others' go too
extern "C" void HostNetItemTaken(int list, int item) {
	if (!Connected() || list < 0 || list > 255 || item < 0 || item > 255) return;
	s_itemsOut.push_back({ ++s_itemNumber, Item{ ITEM_TAKEN, (uint8_t)list, (uint8_t)item, 0, { 0, 0, 0 } } });
	SendDid(Now(), true);
}

// A bomb or a mine of this player's went off (ghost: the other player it went off at, or -1), or a mine was laid
extern "C" void HostNetItemAt(int kind, const float at[3], int ghost) {
	if (!Connected()) return;
	int victim = ghost >= 0 && ghost < 28 ? s_remotes[ghost].slot : 0;
	s_itemsOut.push_back({ ++s_itemNumber, Item{ (uint8_t)kind, 0, 0, (uint8_t)victim, { at[0], at[1], at[2] } } });
	while (s_itemsOut.size() > 64) s_itemsOut.pop_front();
	SendDid(Now(), true);
}

// The next thing another player did, 0 when there is none: its kind, a pickup's list and number, the place, and whether
// it went off at this player
extern "C" int HostNetItemNext(int * a, int * b, float at[3], int * mine) {
	if (s_itemsIn.empty()) return 0;
	Item item = s_itemsIn.front();
	s_itemsIn.pop_front();
	*a = item.a, *b = item.b, *mine = item.victim == s_slot;
	if (item.kind == ITEM_ADMIN && item.victim == 0) *mine = 1;   // (everyone's)
	memcpy(at, item.at, sizeof item.at);
	return item.kind;
}

// Whether another player is a bot, as the roster says
extern "C" int HostNetGhostIsBot(int index) {
	if (index < 0 || index >= 28 || !s_remotes[index].slot) return 0;
	return s_roster.bots.count(s_remotes[index].slot) ? 1 : 0;
}

// The colour (0xRRGGBB) a player's name is written in wherever it is shown: their own, the server's (/color); their
// gang's where they have none (a bot, a server before 0.9.16)
static unsigned NameColour(int slot) {
	auto found = s_roster.colours.find(slot);
	if (found != s_roster.colours.end()) return found->second;
	auto gang = s_roster.gangs.find(slot);
	return GANG[gang == s_roster.gangs.end() ? 0 : gang->second].colour;
}
// How many players are on a piece of the map of the whole city (netwire.h's CityPiece). The bots are on no map
extern "C" int HostNetCityPlayers(int piece) {
	if (!Connected()) return 0;
	int count = 0;
	for (int slot = 1; slot <= MOST_PLAYERS; slot++)
		if (s_where[slot] != NOWHERE && CityPiece(s_where[slot]) == piece && s_roster.slots.count(slot) && !s_roster.bots.count(slot)) count++;
	return count;
}
unsigned HostNetGhostColour(int index) { return index < 0 || index >= 28 ? 0xFFFFFF : NameColour(s_remotes[index].slot); }
// And a racer's of the event, by their place in it: 0 where they have none of their own
unsigned HostNetEventRacerColour(int index) {
	if (index < 0 || index >= (int)s_event.racers.size()) return 0;
	auto found = s_roster.colours.find(s_event.racers[index].slot);
	return found == s_roster.colours.end() ? 0 : found->second;
}

// Another player's gang, as the roster says
int HostNetGhostGang(int index) {
	if (index < 0 || index >= 28 || !s_remotes[index].slot) return 0;
	auto found = s_roster.gangs.find(s_remotes[index].slot);
	return found == s_roster.gangs.end() ? 0 : found->second;
}

// A player's reputation (netwire.h): this game's own (index -1), or another's by their place among the ghosts. -1 for
// one who has none: a bot, nobody. What the gangs hold is counted five times a second.
int HostNetReputation(int index) {
	if (!Connected()) return -1;
	int slot = index < 0 ? s_slot : index < 28 ? s_remotes[index].slot : 0;
	auto found = s_roster.slots.find(slot);
	if (!slot || found == s_roster.slots.end() || found->second.first == 0 || s_roster.bots.count(slot)) return -1;
	static double at;
	static int held[GANGS + 1];
	double now = Now();
	if (at == 0 || now - at >= 0.2) {
		at = now;
		for (int g = 1; g <= GANGS; g++) held[g] = Reputation(s_paint, g, 0);
	}
	auto gang = s_roster.gangs.find(slot);
	auto wins = s_roster.wins.find(slot);
	return (wins == s_roster.wins.end() ? 0 : wins->second * 10) + held[gang == s_roster.gangs.end() ? 0 : gang->second];
}

// A player's cash, as HostNetReputation numbers them: -1 for a bot, or where the server does not say
int HostNetGhostCash(int index) {
	if (HostNetReputation(index) < 0) return -1;
	int slot = index < 0 ? s_slot : index < 28 ? s_remotes[index].slot : 0;
	auto found = s_roster.cash.find(slot);
	return found == s_roster.cash.end() ? -1 : (int)std::min<uint32_t>(found->second, 999999999);
}

// ---- the gangs and how much of the world is theirs (src/JSRF/Hud/GangWar.cpp) ----
int HostGangOfTag(int tag) { return GangOfTag(tag); }
int HostGangSignature(int gang, int size) { return SignatureTag(gang, size); }
const char * HostGangName(int gang, int sentence) { return sentence ? GANG[gang].the : GANG[gang].name; }
unsigned HostGangColour(int gang) { return GANG[gang].colour; }
int HostNetGang(void) { return s_gang; }
// The gang picked as the online game is entered (Menu/NetLobby.cpp)
void HostNetJoinGang(int gang) {
	if (gang < 1 || gang > GANGS || gang == s_gang) return;
	s_gang = gang;
}

// One of a gang's own graffiti of a size, at random: what a player has who never picked any in that gang
int HostGangPick(int gang, int size) {
	static std::mt19937 random{ std::random_device{}() };
	int pool[28], count = 0;
	for (int tag = size * 28; tag < size * 28 + 28; tag++)
		if (GangOfTag(tag) == gang) pool[count++] = tag;
	return count ? pool[random() % count] : SignatureTag(gang, size);
}

// The parts of the world (stage -1) or a stage each gang has, 0 to 1, in share[1] to share[3]: 0 when there is no
// graffiti to be had there (the Garage). Counted again a few times a second.
int HostNetGangShare(int stage, float share[4]) {
	struct Counted { double at; Territory t; };
	static Counted counted[STAGES + 1];
	memset(share, 0, sizeof(float) * 4);
	if (stage < -1 || stage >= STAGES || !Connected()) return 0;
	Counted & c = counted[stage + 1];
	double now = Now();
	if (c.at == 0 || now - c.at >= 0.2) c.t = TerritoryOf(s_paint, stage), c.at = now;
	if (!c.t.total) return 0;
	for (int g = 1; g <= GANGS; g++) share[g] = (float)c.t.marks[g] / c.t.total;
	return 1;
}

// ---- the world's graffiti (src/JSRF/Graffiti/NetGraffiti.cpp) ----
// Who this player's graffiti is sprayed for while connected (their painter and their gang: netwire.h's OwnerOf); 0
// otherwise
int HostNetGraffitiId(void) { return Connected() ? (int)OwnerOf(s_painter, s_gang) : 0; }

// This player's graffiti as the server kept it from when they were last here, or 0
int HostNetGraffitiKept(Choice * choice) {
	if (!s_kept[s_gang]) return 0;
	*choice = s_keptChoice[s_gang];
	return 1;
}

// Who owns each mark of a tag: 0 nobody, else a painter and the gang they sprayed it for (OwnerOf). This player's
// sprays the server has not taken yet are theirs already.
void HostNetGraffitiOwners(int tag, int owner[10]) {
	memset(owner, 0, sizeof(int) * PAINT_MARKS);
	if (tag < 0 || tag >= PAINT_TAGS || !Connected()) return;
	for (int m = 0; m < PAINT_MARKS; m++) owner[m] = (int)OwnerOf(s_paint[tag].owner[m], s_paint[tag].gang[m]);
	for (const Spray & s : s_sprays)
		if (s.tag == tag) owner[s.mark] = (int)OwnerOf(s_painter, s.gang);
}

void HostNetGraffitiSpray(int tag, int mark) {
	if (tag < 0 || tag >= PAINT_TAGS || mark < 0 || mark >= MarksOf(tag) || !Connected()) return;   // (MarksOf: the server takes no other)
	s_sprays.push_back({ ++s_sprayNumber, (uint16_t)tag, (uint8_t)mark, (uint8_t)s_gang });
	while (s_sprays.size() > 500) s_sprays.pop_front();
}

// This player's gang and choice, and the pictures of the sizes that are their own drawings
void HostNetGraffitiMine(int gang, const Choice * choice, const void * const * pictures) {
	if (gang >= 0 && gang <= GANGS) s_gang = gang;
	Choice mine = *choice;
	for (int size = 0; size < SIZES; size++) {
		if (!(mine.custom >> size & 1) || !pictures[size]) { mine.custom &= ~(1 << size); continue; }
		const uint8_t * bytes = (const uint8_t *)pictures[size];
		mine.hash[size] = PictureHash(bytes, PICTURE[size]);
		if (FindPicture(size, mine.hash[size])) continue;
		Picture p = {};
		p.size = size;
		p.hash = mine.hash[size];
		p.own = p.whole = true;
		p.bytes.assign(bytes, bytes + PICTURE[size]);
		s_pictures.push_back(p);
	}
	for (size_t i = 0; i < s_pictures.size();)   // this player's own of before, which they no longer use
		if (s_pictures[i].own && s_pictures[i].size < SIZES && !(mine.custom >> s_pictures[i].size & 1 && mine.hash[s_pictures[i].size] == s_pictures[i].hash))
			s_pictures.erase(s_pictures.begin() + i);
		else i++;
	mine.custom |= CHOSEN;   // (theirs for this gang from now on: the server keeps it, and it is what they come back to)
	s_ownChoice = mine;
	s_ownChosen = true;
	s_kept[s_gang] = true, s_keptChoice[s_gang] = mine;
}

// A painter's choice: 1 once known (it is asked of the server meanwhile)
int HostNetGraffitiOf(int owner, Choice * choice) {
	if (owner <= 0 || !Connected()) return 0;
	if (owner == (int)OwnerOf(s_painter, s_gang) && s_ownChosen) { *choice = s_ownChoice; return 1; }
	Chosen & c = s_chosen[owner];
	c.used = Now();
	if (!c.known) return 0;
	*choice = c.choice;
	return 1;
}

int HostNetGraffitiPicture(int size, unsigned long long hash, void * out) {
	if (size < 0 || size >= SIZES) return 0;
	Picture * p = FindPicture(size, hash);
	if (!p || !p->whole) return 0;
	p->used = Now();
	memcpy(out, p->bytes.data(), PICTURE[size]);
	return 1;
}

// Another player's skin texture, once downloaded (host/skins.cpp)
bool HostNetSkinPicture(int ghost, int character, int index, const uint8_t ** bytes, int * kind, uint64_t * hash) {
	if (ghost < 0 || ghost >= 28 || index < 0 || index >= SKIN_MOST || !s_remotes[ghost].slot) return false;
	auto found = s_skins.find(s_remotes[ghost].slot);
	if (found == s_skins.end() || !found->second.known) return false;
	const Skin & skin = found->second.skin;
	if (skin.character != character || !skin.hash[index]) return false;
	Picture * p = FindPicture(skin.kind[index], skin.hash[index]);
	if (!p || !p->whole) return false;
	p->used = Now();
	*bytes = p->bytes.data(), *kind = p->size, *hash = p->hash;
	return true;
}

// Another player's custom model, once downloaded and checked: the .dat, and the .bin or null for the disc's
bool HostNetModel(int ghost, int character, const std::vector<uint8_t> ** dat, const std::vector<uint8_t> ** bin, uint64_t * hash) {
	if (ghost < 0 || ghost >= 28 || !s_remotes[ghost].slot) return false;
	auto found = s_skins.find(s_remotes[ghost].slot);
	if (found == s_skins.end() || !found->second.known) return false;
	const Skin & skin = found->second.skin;
	if (skin.character != character || !skin.model[0]) return false;
	Picture * d = FindPicture(MODEL_DAT, skin.model[0]);
	Picture * b = skin.model[1] ? FindPicture(MODEL_BIN, skin.model[1]) : nullptr;
	if (!d || !d->whole || (skin.model[1] && (!b || !b->whole))) return false;
	d->used = Now();
	if (b) b->used = Now();
	*dat = &d->bytes, *bin = b ? &b->bytes : nullptr;
	*hash = skin.model[0] ^ skin.model[1] * 31;
	return true;
}

// ---- tests (tools/nettest.py) ----
double HostNetTestSpray(void) {
	const char * value = getenv("JSRF_NET_SPRAY");
	return value ? atof(value) : -1;
}
int HostNetTestTag(int size) {
	const char * value = getenv("JSRF_NET_TAGS");
	int tags[SIZES] = { -1, -1, -1, -1, -1 };
	if (value) sscanf(value, "%d,%d,%d,%d,%d", &tags[0], &tags[1], &tags[2], &tags[3], &tags[4]);
	return size >= 0 && size < SIZES ? tags[size] : -1;
}
int HostNetTestCustom(void) { return getenv("JSRF_NET_CUSTOM") != nullptr; }

// ---- the chat (host/window.cpp gives it the keys; src/JSRF/Event/ActMan.cpp draws it) ----
// On the pause screen: how many are in the world, the bots (tools/netbots.cpp) told apart
int HostNetCode(char * text, int size) {
	if (!Connected()) return 0;
	int bots = (int)s_roster.bots.size(), players = std::max(s_players - bots, 1);   // (the list may be a moment behind: this player is there)
	int n = snprintf(text, size, "%d player%s", players, players == 1 ? "" : "s");
	if (bots > 0 && n > 0 && n < size) snprintf(text + n, size - n, ", %d bot%s", bots, bots == 1 ? "" : "s");
	return 1;
}

// ---- the event (src/JSRF/Mission/NetRace.cpp) ----
// How it stands: its phase (netwire.h's EventPhase), the arena's mission, the seconds its phase has left, how many are in
// it and which of them this player is (as they stand; -1: not in it)
// (once the moment it is played has come by the server's clock, it is played here, before the server's word of it
// has come: PhaseNow)
int HostNetEvent(int * mission, float * left, int * racers, int * me) {
	if (!Connected()) return 0;
	*mission = s_event.mission;
	*left = (float)std::max(0.0, s_event.until - Now());
	*racers = (int)s_event.racers.size();
	*me = s_event.me;
	return PhaseNow();
}

// This player's place in the race, 1 the first: those who are done before those who are not, by their times; and of
// the rest, those who have come further, by each one's state (the laps, the gate next and how far it is), which comes
// sixty times a second and more, not the server's count of five
int HostNetEventRank(int lap, int section, float gate) {
	if (!Connected() || s_event.me < 0) return 1;
	int rank = 1;
	for (size_t i = 0; i < s_event.racers.size(); i++) {
		if ((int)i == s_event.me) continue;
		const Racer & other = s_event.racers[i];
		if (s_eventTime || (other.flags & RACER_DONE)) {
			rank += (other.flags & RACER_DONE) && (!s_eventTime || other.time < s_eventTime);
			continue;
		}
		int theirLap = other.lap, theirSection = other.section;
		float theirGate = -1;
		for (const Remote & r : s_remotes)
			if (r.slot == other.slot && r.has && r.last.place == s_mine.place) theirLap = r.last.lap, theirSection = r.last.section, theirGate = r.last.gate;
		if (theirLap != lap) rank += theirLap > lap;
		else if (theirSection != section) rank += theirSection > section;
		else rank += theirGate >= 0 && theirGate < gate;
	}
	return rank;
}

// The seconds since the event began to be played (before then, less than 0), by the server's clock, the same moment on
// every machine whatever the way from the server takes: 0 when that moment is not known yet
int HostNetEventClock(double * since) {
	if (!Connected() || s_event.phase < EVENT_COUNT || s_event.go <= 0) return 0;
	*since = ServerNow() - s_event.go;
	return 1;
}

// Where this player starts: how many of the racers came online before them
// (of the places the race's line has, the four the game's own race has: past them the racers share them, one inside
// another, and nobody meets another's body until five seconds into the race: Mission/NetRace.cpp's NetRaceApart)
int HostNetEventGrid(void) {
	int n = 0;
	for (const Racer & racer : s_event.racers) n += racer.slot < s_slot;
	return s_event.kind == EVENT_TAG ? 0 : n % RACES[s_event.race].grid;
}

// The bet on the event (netwire.h): its stake, how many are in it, and whether this player is. 0: there is none
int HostNetEventBet(int * stake, int * bets, int * mine) {
	if (!Connected() || s_event.phase == EVENT_NONE || !s_event.bets) return 0;
	*stake = (int)s_event.stake, *bets = s_event.bets;
	*mine = s_event.me >= 0 && (s_event.racers[s_event.me].flags & RACER_BET) != 0;
	return 1;
}

// ---- cash (netwire.h; Hud/GangWar.cpp) ----
// This player's cash, -1 when it is not known; whether a character or a graffiti of the board is theirs (until the
// server has said what they have: Yoyo alone, and every graffiti), what one costs, and buying one, which the server does if they can pay
int HostNetCash(void) { return Connected() && s_accountKnown ? (int)s_account.cash : -1; }
int HostNetOwnsCharacter(int character) { return !Connected() || OwnsCharacter(s_account, character, s_gang); }   // (their gang's alone until it is known)
int HostNetGangCharacter(void) { return GangCharacter(s_gang); }
// Whether their gang's own is the one character this player has: there is then none to choose (host/start.cpp)
int HostNetOneCharacter(void) { return Connected() && s_accountKnown && (s_account.characters & ~(1u << 12 | 1u << 13 | 1u << 14)) == 0; }   // (the gangs' own are nobody's to have bought)
int HostNetOwnsTag(int tag) { return !Connected() || !s_accountKnown || OwnsTag(s_account, tag, s_gang); }
int HostNetCharacterPrice(int character) { return CharacterPrice(character); }
int HostNetCharacterGang(int character) { return GangOfCharacter(character); }   // the gang whose own it is: not sold
int HostNetTagPrice(int tag) { return TagPrice(tag); }
void HostNetBuy(int kind, int which) {
	if (!Connected() || which < 0 || which > 255) return;
	s_itemsOut.push_back({ ++s_itemNumber, Item{ ITEM_BUY, (uint8_t)kind, (uint8_t)which, 0, { 0, 0, 0 } } });
	SendDid(Now(), true);
	Log("this player buys %s %d", kind == BUY_CHARACTER ? "character" : "graffiti", which);
}

// ---- a Tagger's Tag (netwire.h; Mission/NetRace.cpp, Player/NetGhost.cpp) ----
int HostNetEventKind(void) { return Connected() && s_event.phase != EVENT_NONE ? s_event.kind : 0; }

// Whether this player is in a Tagger's Tag that is on, from its countdown: nobody leaves its stage
int HostNetTagHolds(void) { return Connected() && s_event.kind == EVENT_TAG && s_event.me >= 0 && s_event.phase >= EVENT_COUNT; }

// Whether this player is in an event that is on: from the way there to its results
int HostNetInEvent(void) { return Connected() && s_event.me >= 0 && s_event.phase >= EVENT_TRAVEL; }

// Whether another player (as HostNetGhostGet numbers them) is in the Tagger's Tag this player is in: 0 not; 1 their back
// is this player's to spray now; 2 not now (before it is played, after, or one of the two is out)
int HostNetTagTarget(int ghost) {
	if (!Connected() || s_event.kind != EVENT_TAG || s_event.phase < EVENT_COUNT || s_event.phase > EVENT_PLAY || s_event.me < 0) return 0;
	if (ghost < 0 || ghost >= 28 || !s_remotes[ghost].slot) return 0;
	for (const Racer & racer : s_event.racers)
		if (racer.slot == s_remotes[ghost].slot)
			return PhaseNow() == EVENT_PLAY && !((racer.flags | s_event.racers[s_event.me].flags) & RACER_OUT) ? 1 : 2;
	return 0;
}

// What that player's back has left, in thousandths, as the server has it; -1: they are in no game of it with this one
int HostNetTagLeft(int ghost) {
	if (HostNetTagTarget(ghost) == 0) return -1;
	for (const Racer & racer : s_event.racers)
		if (racer.slot == s_remotes[ghost].slot) return racer.flags & RACER_OUT ? 0 : racer.section;
	return -1;
}

// This player sprayed that one's back: so many frames of paint, of the so many it takes. Sent at once (DID)
void HostNetTagged(int ghost, float sprayed, float most) {
	if (HostNetTagTarget(ghost) != 1) return;
	s_itemsOut.push_back({ ++s_itemNumber, Item{ ITEM_TAGGED, 0, 0, (uint8_t)s_remotes[ghost].slot, { sprayed, most, 0 } } });
	SendDid(Now(), true);
}


// This player's own in it: how many they put out, what their back has left in thousandths, and whether they are out.
// 0: not in one
int HostNetTagMine(int * outs, int * left, int * out) {
	if (!Connected() || s_event.kind != EVENT_TAG || s_event.phase == EVENT_NONE || s_event.me < 0) return 0;
	const Racer & mine = s_event.racers[s_event.me];
	*outs = mine.lap, *out = (mine.flags & RACER_OUT) != 0, *left = *out ? 0 : mine.section;
	return 1;
}

// A racer of the event by their standing: what HostNetTagMine says of this player
int HostNetTagRacer(int index, int * left, int * out) {
	if (index < 0 || index >= (int)s_event.racers.size()) return 0;
	*out = (s_event.racers[index].flags & RACER_OUT) != 0, *left = *out ? 0 : s_event.racers[index].section;
	return 1;
}

int HostNetEventLaps(void) { return std::max(1, s_event.laps); }
// Whether a mission of chapter 9 is a race's track, which only a race leads to
int HostNetTrack(int mission) { return RaceOfMission(mission) >= 0; }
void HostNetEventTitle(char * text, int size) {
	if (s_event.kind == EVENT_TAG) snprintf(text, size, "%s started a Tagger's Tag", s_event.by.c_str());
	else snprintf(text, size, "%s started a City Rush at %s, %d lap%s", s_event.by.c_str(), RACES[s_event.race].name, s_event.laps, s_event.laps == 1 ? "" : "s");
}

int HostNetEventRacer(int index, char * name, int size, int * lap, unsigned * time) {
	if (index < 0 || index >= (int)s_event.racers.size()) return 0;
	const Racer & racer = s_event.racers[index];
	auto found = s_roster.slots.find(racer.slot);
	snprintf(name, size, "%s", racer.slot == s_slot ? s_ownName.c_str() : found == s_roster.slots.end() ? "?" : found->second.second.c_str());
	*lap = racer.lap;
	*time = racer.time;
	return 1;
}

// In, or out again: J, or the pad's D-pad down
void HostNetEventJoin(void) {
	if (s_event.phase != EVENT_GATHER) return;
	s_eventWish = s_event.me < 0 ? 1 : 2;
	s_eventWishId = s_event.id;
}

// Out of an event that is on (one who died in it: Mission/NetRace.cpp)
void HostNetEventLeave(void) {
	if (s_event.phase < EVENT_TRAVEL || s_event.me < 0) return;
	s_eventWish = 2;
	s_eventWishId = s_event.id;
}

// /spectate: this player watches the event that is on, which they are not in. Their game takes them to its place, as
// a racer's does, where nobody sees them (the others are told a place far under the stage) and the camera is on a
// player of the event: the first of it, and the next at each click (Mission/NetRace.cpp). Again, and they are back.
static bool s_spectate;
static int s_watchSlot;   // the slot of the player watched; 0: the first of the event
extern "C" int HostNetSpectating(void) {
	if (!Connected() || s_event.phase == EVENT_NONE || s_event.me >= 0) s_spectate = false;
	return s_spectate && s_event.phase >= EVENT_TRAVEL;
}
// Which of the other players is watched, by their place among the ghosts, or -1 while none of the event is here.
// next: the one after them in the event's standing
extern "C" int HostNetWatch(int next) {
	auto remote = [](int slot) {
		for (int i = 0; i < 28; i++)
			if (s_remotes[i].slot == slot && s_remotes[i].has) return i;
		return -1;
	};
	int count = (int)s_event.racers.size(), at = -1;
	for (int i = 0; i < count; i++)
		if (s_event.racers[i].slot == s_watchSlot && remote(s_watchSlot) >= 0) at = i;
	for (int n = 1; n <= count && (at < 0 || next); n++) {
		int i = (at + n) % count;
		if (at < 0) i = n - 1;
		if (remote(s_event.racers[i].slot) < 0) continue;
		at = i;
		break;
	}
	if (at < 0) return -1;
	s_watchSlot = s_event.racers[at].slot;
	return remote(s_watchSlot);
}

// /go STAGE: this player goes to a stage of the world, where the game begins there. It is the game's own
// to do, as a door is, and the server is not asked. The line is not said.
static int s_teleport = -1;
static bool Teleport(const std::string & line) {
	size_t space = line.find(' ');
	std::string word = line.substr(0, space), stage = space == std::string::npos ? "" : line.substr(line.find_first_not_of(' ', space) == std::string::npos ? line.size() : line.find_first_not_of(' ', space));
	for (char & c : word) c = (char)tolower((unsigned char)c);
	for (char & c : stage) c = (char)tolower((unsigned char)c);
	if (word == "/spectate") {
		if (s_spectate) s_spectate = false;   // (and back to where they were: Mission/NetRace.cpp)
		else if (s_event.phase == EVENT_NONE) ChatShow("There is no event to watch.");
		else if (s_event.me >= 0) ChatShow("You are in it.");
		else {
			s_spectate = true;
			s_watchSlot = 0;
			ChatShow(s_event.phase == EVENT_GATHER ? "You will watch it once it begins. /spectate again to leave." : "Spectating. /spectate again to leave.");
		}
		return true;
	}
	if (word != "/go") return false;
	if (s_spectate) { ChatShow("Not while spectating: /spectate to leave."); return true; }
	if (s_event.me >= 0 && s_event.phase >= EVENT_TRAVEL) { ChatShow("Not in the middle of an event."); return true; }
	for (int i = 0; i < WORLD_STAGES; i++)
		if (stage == WORLD_STAGE[i].word) {
			s_teleport = WORLD_STAGE[i].mission;
			return true;
		}
	// (the stages the story alone has, which the world has no door to and the list does not name: Mission/NetDoors.cpp)
	static const struct { int mission; const char * word; } HIDDEN_STAGE[] = {
		{ 1, "tower" }, { 2, "tower2" }, { 3, "tower3" }, { 4, "hall" }, { 6, "akumu" },
		{ 7, "city1" }, { 8, "city2" }, { 9, "city3" }, { 11, "city4" }, { 12, "city5" }, { 13, "city6" }, { 14, "city7" }, { 16, "city8" },
	};
	for (const auto & hidden : HIDDEN_STAGE)
		if (stage == hidden.word) {
			s_teleport = hidden.mission;
			return true;
		}
	std::string usage = "/go STAGE: ";
	for (int i = 0; i < WORLD_STAGES; i++) usage += std::string(i ? ", " : "") + WORLD_STAGE[i].word;
	ChatShow(usage);
	return true;
}
// The mission of chapter 9 to go to now, once, or -1 (Mission/NetDoors.cpp)
int HostNetTeleport(void) {
	int to = Connected() ? s_teleport : -1;
	s_teleport = -1;
	return to;
}

// How far this player has come in the race, and their time once they are done (by their own game's clock, from the
// moment the race was played on every machine: HostNetEventClock): told the server with the status
void HostNetEventRun(int lap, int section, unsigned time) {
	s_eventLap = lap < 0 ? 0 : lap, s_eventSection = section < 0 ? 0 : section, s_eventTime = time;
}

// JSRF_NET_SAY="20:/race" (a test): said at that time of the game's clock
static void TestSay(void) {
	static const char * say = getenv("JSRF_NET_SAY");   // (several: "20:/race;24:/bet 50")
	if (!say || !strchr(say, ':') || HostGameSeconds() < atof(say)) return;
	const char * text = strchr(say, ':') + 1, * end = strchr(text, ';');
	std::string line = end ? std::string(text, end) : std::string(text);
	if (!Teleport(line)) s_said.push_back({ ++s_lineNumber, line });
	say = end ? end + 1 : nullptr;
}

// The announcement that is up, if any: its text and how solid it is (it comes and goes in half a second)
extern "C" int HostNetAnnounce(char * text, int size, float * alpha) {
	double age = Now() - s_announce.at;
	if (!Connected() || age < 0 || age > ANNOUNCE) return 0;
	*alpha = age < 0.5 ? (float)(age * 2) : age > ANNOUNCE - 0.5 ? (float)((ANNOUNCE - age) * 2) : 1.0f;
	snprintf(text, size, "%s", s_announce.text.c_str());
	return 1;
}

// A line said by a test's script (host/script.cpp's "say"), as if typed: 0 while the game is not online
extern "C" int HostNetSay(const char * text) {
	if (!Connected() || !PlainText(text, CHAT_MAX) || s_said.size() >= 8) return 0;
	if (!Teleport(text)) s_said.push_back({ ++s_lineNumber, text });
	return 1;
}

// The chat scrolled by so many rows, up to the older lines (the up and down keys, the mouse's wheel, a finger on Android:
// host/sdlwindow.cpp), while a line of it is open
void HostNetChatScroll(float rows) {
	if (s_typingOpen) s_chatScroll += rows;
}
// For who draws the chat (src/JSRF/Event/ActMan.cpp): how many rows up it is, the whole rows more it was asked for (the rest
// is kept for the next) and the lines said since it was last drawn; then where it went
int HostNetChatUp(int * asked, int * fresh) {
	if (!s_typingOpen) s_chatScroll = 0;
	*asked = (int)s_chatScroll;
	s_chatScroll -= (float)*asked;
	*fresh = s_chatFresh;
	s_chatFresh = 0;
	return s_chatUp;
}
void HostNetChatGo(int up) { s_chatUp = up; }

// The window's keys: in the Online menu the name's; online, T or Enter opens a line of chat, Enter sends it, Esc drops
// it, up and down scroll to the lines before it. Nonzero: the key was taken here.
int HostNetKey(unsigned message, unsigned long long key) {
	if (s_entryOpen) {
		if (message == WM_KEYDOWN) {
			if (key == VK_RETURN) s_entryKey = 1;
			if (key == VK_ESCAPE) s_entryKey = 2;
			return 1;
		}
		if (message != WM_CHAR) return 0;
		if (key == '\b') {
			if (!s_entry.empty()) s_entry.pop_back();
		} else if (key >= 32 && key <= 126 && key != '$' && s_entry.size() < NAME_MAX && !(key == ' ' && s_entry.empty())) {
			s_entry.push_back((char)key);
		}
		return 1;
	}
	if (!Connected()) { s_typingOpen = false; return 0; }
	if (message == WM_KEYDOWN) {
		if (!s_typingOpen) {
			if (key == 'J' && s_event.phase == EVENT_GATHER) { HostNetEventJoin(); return 1; }
			if (key != 'T' && key != VK_RETURN) return 0;
			s_typingOpen = true;
			s_typingSkip = true;   // the key's own character
			s_typing.clear();
			return 1;
		}
		if (key == VK_ESCAPE) s_typingOpen = false;
		if (key == VK_UP || key == VK_DOWN) HostNetChatScroll(key == VK_UP ? 1.0f : -1.0f);
		return 1;
	}
	if (message != WM_CHAR || !s_typingOpen) return 0;
	if (s_typingSkip) { s_typingSkip = false; return 1; }
	if (key == '\b') {
		if (!s_typing.empty()) s_typing.pop_back();
	} else if (key == '\r') {
		s_typingOpen = false;
		while (!s_typing.empty() && s_typing.back() == ' ') s_typing.pop_back();
		if (PlainText(s_typing, CHAT_MAX) && s_said.size() < 8 && !Teleport(s_typing)) s_said.push_back({ ++s_lineNumber, s_typing });
	} else if (key >= 32 && key <= 126 && key != '$' && s_typing.size() < CHAT_MAX && !(key == ' ' && s_typing.empty())) {
		s_typing.push_back((char)key);
	}
	return 1;
}

// Whether a line is being typed: the keyboard is not the pad meanwhile (host/input.cpp)
int HostNetTyping(void) { return s_typingOpen || s_entryOpen; }

// The chat as the game draws it: line 0 is the one being typed, 1 and up the lines said, newest first. 0: no such
// line; else its opacity is in *alpha (a line fades out after twelve seconds).
int HostNetChatLine(int line, char * text, int size, float * alpha) {
	if (line == 0) {
		if (!s_typingOpen) return 0;
		// the cursor is always in the text, so the line wraps the same with it shown or not: 2 says it is not shown
		snprintf(text, size, "Say: %s_", s_typing.c_str());
		*alpha = 1.0f;
		return fmod(Now(), 1.0) < 0.5 ? 1 : 2;
	}
	if (line > (int)s_chat.size()) return 0;
	const ChatLine & c = s_chat[s_chat.size() - line];
	double age = Now() - c.at;
	if (age > 12 && !s_typingOpen) return 0;
	*alpha = s_typingOpen || age < 11 ? 1.0f : (float)(12 - age);
	snprintf(text, size, "%s", c.text.c_str());
	return 1;
}
// How many characters of a line said, its first, are the name of who said it, and the colour (0xRRGGBB) the name is
// written in. 0: the line has no name of a colour
int HostNetChatName(int line, unsigned * colour) {
	if (line < 1 || line > (int)s_chat.size()) return 0;
	const ChatLine & c = s_chat[s_chat.size() - line];
	*colour = c.colour;
	return c.named;
}


// ---- Discord (host/discord.cpp) ----
// What Discord shows of this player in the world: what they are doing there, how many players it has of how many it
// takes, the mission they are in (-1: in none), and the secret a friend's game joins them by: who they are in the
// world and which world it is. 0: not in the world
int HostNetPresence(char * state, int stateSize, char * secret, int secretSize, int * players, int * most, int * mission) {
	if (!Connected() || !s_followed) return 0;
	const char * event = s_event.kind == EVENT_TAG ? "a Tagger's Tag" : "a City Rush";
	if (HostNetSpectating()) snprintf(state, stateSize, "Spectating %s", event);
	else if (s_event.phase != EVENT_NONE && s_event.me >= 0) snprintf(state, stateSize, "In %s", event);
	else snprintf(state, stateSize, "Online");
	snprintf(secret, secretSize, "%d@%s", s_painter & 0x7FFF, ServerText().c_str());
	*players = std::max(s_players - (int)s_roster.bots.size(), 1);
	*most = std::max(s_most, *players);
	*mission = s_mine.place >= 0 ? s_mine.place % 1000 : -1;
	return 1;
}

// A friend's Join in Discord: this player goes to them, as /go and an admin's goto would take them: to the stage they
// are in and then to where they stand; if they are in an event, this player watches it, and them, as /spectate does.
// It waits for this player to be in the world (it is theirs to go Online) and for the friend to be somewhere, three
// minutes at the most.
static int s_joinPainter = -1, s_joinGone;
static double s_joinUntil;
void HostNetJoin(const char * secret) {
	const char * at = strchr(secret, '@');
	if (!at || secret[0] < '0' || secret[0] > '9') return;
	if (ServerText() != at + 1) {
		Log("a join from Discord is of another world's server");
		ChatShow("That player is in another world.");
		return;
	}
	s_joinPainter = atoi(secret), s_joinGone = -1, s_joinUntil = Now() + 180;
	Log("a join from Discord: painter %d", s_joinPainter);
}
// Each frame: the next step of it
void HostNetJoinStep(void) {
	if (s_joinPainter < 0) return;
	int slot = 0;
	std::string name = "That player";
	for (const auto & entry : s_roster.slots)
		if (entry.second.first == s_joinPainter && entry.first != s_slot && !s_roster.bots.count(entry.first)) slot = entry.first, name = entry.second.second;
	auto end = [&](const std::string & text) {
		ChatShow(text);
		Log("the join: %s", text.c_str());
		s_joinPainter = -1;
	};
	if (Now() > s_joinUntil) return end(slot ? name + " could not be reached." : name + " is not in the world.");
	if (!Connected() || !s_followed || !HostInStory() || s_mine.place / 1000 != 9 || !slot) return;
	bool racing = false;
	for (const Racer & racer : s_event.racers) racing |= racer.slot == slot;
	if (s_event.phase != EVENT_NONE && racing) {
		if (s_event.me >= 0) return end(name + " is in the event with you.");
		s_spectate = true;
		s_watchSlot = slot;
		return end(s_event.phase == EVENT_GATHER ? "You will watch " + name + "'s event once it begins. /spectate to leave." : "Spectating " + name + ". /spectate to leave.");
	}
	if (s_spectate) { s_spectate = false; return; }   // (watching another event: back from it first)
	if (s_event.me >= 0 && s_event.phase >= EVENT_TRAVEL) return end("Not in the middle of an event.");
	int mine = s_mine.place % 1000, theirs = s_where[slot];
	if (theirs == NOWHERE || RaceOfMission(theirs) >= 0 || RaceOfMission(mine) >= 0) return;   // (a track is its race's alone)
	if (theirs != mine) {
		if (s_joinGone != theirs) s_teleport = s_joinGone = theirs;   // (once for a stage: the game is on its way)
		return;
	}
	for (const Remote & remote : s_remotes) {
		if (remote.slot != slot || !remote.has || remote.last.place != s_mine.place) continue;
		const float * at = remote.last.position;
		s_itemsIn.push_back(Item{ ITEM_ADMIN, ADMIN_MOVE, 0, (uint8_t)s_slot, { at[0], at[1], at[2] } });
		return end("You are with " + name + ".");
	}
}

}
