// Online: the world every player shares, kept by one server (server/server.cpp) that every game connects to.
//
// Online on the title connects to the server (jsrf.ini's server=, else the game's own), with the name the player
// gave, and the game begins as a loaded game does: character select, then the stage with the most players in it, or
// the Garage. From then on each tick this file sends the server where this player is and how they stand, and is sent
// the others of the same stage, nearest first; five times a second it sends what changed (graffiti sprayed, lines of
// chat) and is told what changed in the world, until each side says it has it. A connection lost is made again by
// itself, and the world carries on as it was.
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
#include <array>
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

void HostPumpMessages();   // host/sdlwindow.cpp
void HostSetTickRate(int rate);   // host/device.cpp
void HostKeepAlive();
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

// ---- the others: those the server sends, shown a little behind what was last heard (NetGhost.cpp) ----
// A player sent less often (further away) is shown further behind, so that there are two states either side of the
// time shown.
struct Remote { int slot; double heard, every; std::deque<std::pair<double, GhostState>> states; StampClock clock; };
Remote s_remotes[28];
const double BEHIND = 0.1;

void Heard(int slot, const GhostState & state, double now) {
	Remote * found = nullptr, * empty = nullptr;
	for (Remote & r : s_remotes) {
		if (r.slot == slot) found = &r;
		else if (!r.slot && !empty) empty = &r;
	}
	if (!found) {
		if (!empty) return;
		found = empty;
		found->slot = slot;
		found->every = 1.0 / 30;
		found->states.clear();
		found->clock = {};
	}
	// where its stamp says, not when it came: the same one again is dropped
	double at = StampTime(found->clock, state.stamp, now);
	found->heard = now;
	if (at == 0) return;
	if (!found->states.empty()) {
		at = std::max(at, found->states.back().first + 0.001);
		found->every = found->every * 0.8 + std::min(1.0, at - found->states.back().first) * 0.2;
	}
	found->states.push_back({ at, state });
	while (found->states.size() > 2 && found->states[1].first < now - 2) found->states.pop_front();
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

// ---- the event (netwire.h), as the server says it stands ----
struct { int phase, id, race, me; double until, heard; std::string by; std::vector<Racer> racers; int kind, mission; uint32_t stake; int bets, laps; } s_event;
int s_eventWish;                  // what this player asked for, of the event s_eventWishId: 1 in, 2 out
int s_eventWishId, s_eventLap, s_eventSection;
uint32_t s_eventTime;

void WorldReset() {
	s_event = {};
	s_event.me = -1;
	s_eventWish = s_eventWishId = 0;
	memset(s_paint, 0, sizeof s_paint);
	s_paintRevision = 0;
	s_sprays.clear();
	s_itemsOut.clear(), s_itemsIn.clear(), s_itemsHave = 0;
	s_account = {}, s_accountKnown = false;
	s_sprayNumber = s_sprayTaken = 0;
	s_chosen.clear();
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
void SendRaw(const uint8_t * packet, size_t size) {
	if (s_socket != INVALID_SOCKET) sendto(s_socket, (const char *)packet, (int)size, 0, (const sockaddr *)&s_server, sizeof s_server);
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
	if (!r.ok || size >= SIZES || n > 16) return;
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
	if (!r.ok || size >= SIZES) return;
	Picture * p = FindPicture(size, hash);
	size_t from = index * PIECE;
	if (!p || p->whole || p->bad || from >= p->bytes.size() || p->asked[index] < 0) return;
	size_t expected = std::min(PIECE, p->bytes.size() - from);
	if (length != 0 && length != expected) return;
	memcpy(&p->bytes[from], bytes, expected);
	p->asked[index] = -1;
	if (--p->missing) return;
	if (PictureHash(p->bytes.data(), p->bytes.size()) == hash) {
		p->whole = true;
		return;
	}
	p->bad = ++p->failures >= 2;
	p->missing = p->asked.size();
	std::fill(p->asked.begin(), p->asked.end(), 0.0);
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
		for (int size = 0; size < SIZES && budget > 0; size++) {
			if (!(c.second.choice.custom >> size & 1)) continue;
			uint64_t hash = c.second.choice.hash[size];
			Picture * p = FindPicture(size, hash);
			if (p && (p->whole || p->bad)) continue;
			if (++fetching > 4) return;
			if (!p) {
				while (s_pictures.size() >= 96) {
					size_t oldest = s_pictures.size();
					for (size_t i = 0; i < s_pictures.size(); i++)
						if (!s_pictures[i].own && (oldest == s_pictures.size() || s_pictures[i].used < s_pictures[oldest].used)) oldest = i;
					if (oldest == s_pictures.size()) return;
					s_pictures.erase(s_pictures.begin() + oldest);
				}
				Picture fresh = {};
				fresh.size = size;
				fresh.hash = hash;
				fresh.bytes.resize(PICTURE[size]);
				fresh.asked.assign((PICTURE[size] + PIECE - 1) / PIECE, 0.0);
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
			if (pieces.empty()) continue;
			budget -= (int)pieces.size();
			w.u8((uint8_t)pieces.size());
			for (uint16_t piece : pieces) w.u16(piece);
			Send(PIECEASK, w);
		}
	}
}

void RaceTake(Reader & r, double now);   // a race session, below
void Receive(double now) {
	for (;;) {
		uint8_t packet[MAX_PACKET + 64];
		sockaddr_in from = {};
		socklen_t fromSize = sizeof from;
		int got = s_socket == INVALID_SOCKET ? -1 : recvfrom(s_socket, (char *)packet, (int)sizeof packet, 0, (sockaddr *)&from, &fromSize);
		if (got == SOCKET_ERROR) {
			int error = WSAGetLastError();
			if (error == WSAECONNRESET || error == WSAEMSGSIZE) continue;
			return;
		}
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
			uint16_t itemed = r.u16();
			while (r.ok && !s_itemsOut.empty() && (int16_t)(s_itemsOut.front().first - itemed) <= 0) s_itemsOut.pop_front();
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
		case ITEMS:
			for (int n = r.u8(); n > 0; n--) {
				uint32_t number = r.u32();
				int slot = r.u8();
				Item item;
				if (!GetItem(r, item)) break;
				if (number <= s_itemsHave) continue;
				s_itemsHave = number;
				if ((item.kind == ITEM_ADMIN) != (slot == 0)) continue;   // (an admin's is the server's own, and nothing else is)
				if (slot != s_slot && s_itemsIn.size() < 64) s_itemsIn.push_back(item);
			}
			break;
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
			s_event = { phase, id, race, me, until, now, PlainText(by, NAME_MAX) ? by : "Someone", racers, kind, mission, stake, bets, std::max(1, laps) };
			break;
		}
		case PIECEASK: SendPieces(r); break;
		case PIECES: TakePiece(r); break;
		case RACEPADS: RaceTake(r, now); break;
		default: break;
		}
	}
}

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
	double every = s_mine.place >= 0 ? 1.0 / 30 : 0.5;
	if (now - s_stateSent >= every) {
		s_stateSent = now;
		Writer w;
		PutState(w, s_mine);
		Send(STATE, w);
	}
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
		n = std::min(s_itemsOut.size(), (size_t)16);
		w.u8((uint8_t)n);
		for (size_t i = 0; i < n; i++) {
			w.u16(s_itemsOut[i].first);
			PutItem(w, s_itemsOut[i].second);
		}
		Send(STATUS, w);
	}
	AskWorld(now);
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

// ---- a race session (netwire.h) ----
// An event of the world, a race or a Tagger's Tag, is one game in every one of its players' machines. The racers are made anew
// as the count begins, each machine's own among them (src/JSRF/Player/NetGhost.cpp), and from the session's tick 0
// every one of them is given the same pad in the same tick on every machine: a machine's own, as its game read it
// RACE_INPUT_DELAY ticks before, and the others' as the server passes them on. The ticks are the server's clock's,
// RACE_RATE a second, which every machine keeps to (RacePace): the game's update rate is RACE_RATE while the session is
// on, whatever the player's own is.
//
// The game is kept before every tick and put back (host/rollback.cpp), so a session waits for nobody, as a fighting
// game's rollback: a pad that is not here yet is guessed, the racer's last, and when a pad comes that was not as
// guessed the game is put back to as it was before that tick and played again to now, undrawn (Rewinding, below). A
// game waits only when it is RACE_GUESS ticks past the pads another racer has.
// The others' pads come by way of the server: what one machine guesses of another is the time from the other to the
// server and from the server to it. A machine far from the server has its own pad later (inputDelay: RaceDelayFor), so
// that it is not guessed for long by the others, and only it feels that. A machine guesses as far as it can play the
// ticks again within a part of a frame (guess: RaceStep), at least RACE_GUESS ticks.
const int RACE_INPUT_DELAY = 2;   // this machine's pad of a tick is read so many ticks before it, at the least
const int RACE_INPUT_MOST = 5;    // and at the most, far from the server
const int RACE_GUESS = 8;         // how far a game runs past the others' pads on guesses: at the least
const int RACE_GUESS_MOST = 20;   // and at the most, on a machine that plays ticks again fast
const double RACE_GUESS_BUDGET = 0.010;   // the seconds a frame may take to play ticks again
const int RACE_OWN_MOST = 2 * RACE_RATE;  // how far a game runs past what the server has of its own pads
const int RACE_DELAY = 3;    // (while the game reads files, when no tick is run on a guess: RaceStep)
const uint32_t RACE_NONE = 0xFFFFFFFF;
// A pad as it is played and told: the stick's direction in RACE_DIRECTIONS steps of a turn, how far it is pushed in
// RACE_PUSHES (none and all the way as they are), the right stick in five. The game turns a player toward the stick
// a few degrees a tick at most and asks of the push little more than whether it is past a half or all the way, and of
// the right stick whether it is all the way; and a pad that does not change is guessed right by the others (their
// guess is its last, below), where a hair's change of a stick was a guess gone wrong and the ticks since played again
const int RACE_DIRECTIONS = 1024, RACE_PUSHES = 32;
const int RACE_TURN_AHEAD = 8;   // how many ticks past a racer's last pad a steady turn of their stick is guessed on
RacePad RaceCoarse(RacePad pad) {
	const int step = 65536 / RACE_DIRECTIONS;
	int push = (pad.magnitude * (RACE_PUSHES - 1) + 65535 / 2) / 65535;
	pad.magnitude = (uint16_t)(push * 65535 / (RACE_PUSHES - 1));
	pad.angle = push ? (uint16_t)((pad.angle + step / 2) / step * step) : 0;   // (as the game has it of a stick let go)
	auto right = [](int8_t v) { return (int8_t)(v >= 96 ? 127 : v >= 32 ? 64 : v > -32 ? 0 : v > -96 ? -64 : -127); };
	pad.rightX = right(pad.rightX), pad.rightY = right(pad.rightY);
	return pad;
}
// A racer's pad of a tick that is not here yet: their last, without its lock-on's press (a press of one tick), and its
// direction turned on as it turned over the last ticks if it turned the same each of them: a player who carves, or
// swings the camera, turns their stick's direction in the world steadily, and a guess of the last was wrong every tick
RacePad RaceGuess(const std::vector<RacePad> & pads, uint32_t tick) {
	if (pads.empty()) return RacePad{};
	size_t n = pads.size();
	if (tick < n) return pads[tick];
	RacePad pad = pads[n - 1];
	pad.flags = 0;
	if (n < 3 || !pad.magnitude) return pad;
	const RacePad & a = pads[n - 3], & b = pads[n - 2];
	if (a.magnitude != pad.magnitude || b.magnitude != pad.magnitude || a.buttons != pad.buttons || b.buttons != pad.buttons) return pad;
	int turned = (int16_t)(uint16_t)(pad.angle - b.angle), before = (int16_t)(uint16_t)(b.angle - a.angle);
	if (turned == 0 || std::abs(turned - before) > 65536 / RACE_DIRECTIONS || std::abs(turned) > 4096) return pad;
	int ahead = (int)std::min<uint32_t>(tick - (uint32_t)(n - 1), RACE_TURN_AHEAD);
	pad.angle = (uint16_t)(pad.angle + turned * ahead);
	return pad;
}
struct RaceSession {
	bool known;                       // the server said who races and when
	uint16_t id;
	int n, mine;
	int slots[RACE_MOST];
	int characters[RACE_MOST];        // each racer's, as the server has them
	uint32_t go;                      // the tick the race begins at
	std::vector<RacePad> pads[RACE_MOST];   // each racer's, from tick 0
	uint32_t serverHas;               // how far the server has this machine's own
	uint32_t sent; unsigned asks;     // how far they were sent to it
	std::map<uint32_t, RacePad> ahead[RACE_MOST];   // pads that came before those before them
	double clock, delay;              // the moment the server's tick 0 was, by this machine's clock; the least a question took to be answered
	bool timed;
	bool armed, begun;                // the game has its racers to make; tick 0 was run
	uint32_t tick, serving;           // the tick about to be run; the tick whose pads the game reads
	double asked;
	RacePad sample;                   // this machine's pad as its game read it last
	int ownRate;                      // the player's update rate, to have again after
	// rewinding: the game is kept before each tick run on a guess (host/rollback.cpp)
	uint32_t right;                   // every tick below this was run with the pads the racers had
	bool replaying;
	uint32_t replayTo;
	std::deque<std::array<RacePad, RACE_MOST>> ran;   // the pads each tick from ranFrom on was run with
	uint32_t ranFrom;
	double rewound;
	unsigned long rewoundFrame;
	unsigned long rewinds, replayed, deepest, waits, late, keeps;   // (late: ticks of its own the server filled)
	unsigned long wrongButtons, wrongLock, wrongPush, wrongDirection, wrongRight;   // what was other than guessed, of each rewind
	double waited, longest;   // the waits: all of them, and the longest, in seconds
	double putBack, keeping, spent, since;   // (spent: from a rewind's start to the last tick played again)
	int inputDelay = RACE_INPUT_DELAY;       // how many ticks before its tick this machine's pad is read
	int guess = RACE_GUESS;                  // how far this machine runs past the others' pads
	double tickCost;                         // the seconds a tick played again takes, of late
	double replayStepAt;                     // when the last tick played again began (0: none is)
	int logged = -1;
	std::map<uint32_t, std::string> unsettled;   // JSRF_RACELOG's lines of the ticks run since `right`, as they were run last
	// what the game told of each tick since `right` (Player/NetGhost.cpp), as it was run last: a back this machine's
	// racer sprayed (racer), or how far it has come (racer -1)
	struct Tell { uint32_t tick; int racer; float sprayed, most; int lap, section; unsigned time; };
	std::vector<Tell> tells;
	uint8_t owedFlags = 0, owedPresses = 0;   // this machine's presses since its pad was last told
};
RaceSession s_race;
// This machine's pad as it is told: the last read, with every press since it was last told, which a tick that read it
// and was played again, or one whose pad was told already, would have lost (the left trigger's camera, a tap)
RacePad RaceOwn() {
	RacePad pad = s_race.sample;
	pad.flags |= s_race.owedFlags, pad.buttons |= s_race.owedPresses;
	s_race.owedFlags = s_race.owedPresses = 0;
	return pad;
}

bool RaceEvent() {   // the event that is on is a race this player is in, at its count or run
	return Connected() && s_event.me >= 0 && s_event.phase >= EVENT_TRAVEL && s_event.phase <= EVENT_RESULTS;
}
bool RaceOn() { return RaceEvent() && s_race.known && s_race.id == s_event.id; }

// JSRF_RACE_BAD=lag,jitter,loss (a test): the session's packets are that many milliseconds late each way, give or
// take the jitter, and so many in a hundred are lost
struct Late { double due; bool out; std::vector<uint8_t> body; };
std::deque<Late> s_late;
int s_bad[3] = { -1 };
bool Bad() {
	if (s_bad[0] < 0) {
		s_bad[0] = 0;
		const char * bad = getenv("JSRF_RACE_BAD");
		if (bad) sscanf(bad, "%d,%d,%d", &s_bad[0], &s_bad[1], &s_bad[2]);
	}
	return s_bad[0] || s_bad[1] || s_bad[2];
}
bool BadKeeps(double now, bool out, const uint8_t * body, size_t size) {   // true: it is kept for later, or lost
	if (!Bad()) return false;
	if (rand() % 100 < s_bad[2]) return true;
	s_late.push_back({ now + (s_bad[0] + (s_bad[1] ? rand() % (2 * s_bad[1] + 1) - s_bad[1] : 0)) / 1000.0, out, std::vector<uint8_t>(body, body + size) });
	return true;
}

void RaceAsk(double now) {
	if (!RaceEvent()) return;   // (from the travel on: who the racers are, before the game goes to the track)
	s_race.asked = now;
	bool known = s_race.known && s_race.id == s_event.id;
	Writer w;
	w.u16((uint16_t)s_event.id);
	w.u32((uint32_t)(int64_t)(now * 10000));   // (given back with the answer: how long it took)
	w.u8((uint8_t)(known ? s_race.n : 0));
	for (int i = 0; known && i < s_race.n; i++) w.u32(i == s_race.mine ? 0 : (uint32_t)s_race.pads[i].size());
	w.u32(known ? s_race.serverHas : 0);
	if (known) {
		bool whole = s_race.asks++ % RACE_WHOLE == 0;
		uint32_t from = whole || s_race.sent < s_race.serverHas ? s_race.serverHas : std::max(s_race.serverHas, s_race.sent > (uint32_t)RACE_AGAIN ? s_race.sent - RACE_AGAIN : 0);
		s_race.sent = std::max(s_race.sent, PutPads(w, s_race.pads[s_race.mine], 0, from, 64));
	} else w.u32(0), w.u8(0);
	if (!BadKeeps(now, true, w.data, w.size)) Send(RACEPAD, w);
}

// The ticks before its tick that this machine's pad is read, for answers of the server's that take so long at the
// least: RACE_INPUT_DELAY up to a tenth of a second, and a tick more for every 50 ms more, RACE_INPUT_MOST at the most
int RaceDelayFor(double took) {
	int more = took <= 0.100 ? 0 : (int)ceil((took - 0.100) / 0.050);
	return std::min(RACE_INPUT_DELAY + more, RACE_INPUT_MOST);
}
void RaceTaken(Reader & r, double now) {
	int id = r.u16();
	int32_t tick = (int32_t)r.u32();
	uint32_t part = r.u32();   // (the part of a tick the server's clock was past it, in 65536ths)
	uint32_t stamp = r.u32();
	uint32_t go = r.u32();
	int n = r.u8();
	if (!r.ok || !RaceEvent() || id != s_event.id || n < 1 || n > RACE_MOST) return;
	int slots[RACE_MOST], characters[RACE_MOST], mine = -1;
	for (int i = 0; i < n; i++) {
		slots[i] = r.u8();
		characters[i] = r.u8();   // (each racer's character, the same in every game: the server's, as the racers were fixed)
		if (slots[i] == s_slot) mine = i;
	}
	uint32_t has = r.u32();
	int fills = r.u8();
	uint32_t filled[8][2] = {};
	for (int i = 0; i < fills && i < 8; i++) filled[i][0] = r.u32(), filled[i][1] = r.u32();
	int streams = r.u8();
	if (!r.ok || mine < 0 || streams > RACE_MOST || fills > 8) return;
	if (!s_race.known || s_race.id != id) {
		int own = s_race.ownRate;
		s_race = RaceSession();
		s_race.ownRate = own;
		s_race.known = true, s_race.id = (uint16_t)id, s_race.n = n, s_race.mine = mine, s_race.go = go;
		memcpy(s_race.slots, slots, sizeof slots);
		memcpy(s_race.characters, characters, sizeof characters);
		Log("a race session: %d racers, this machine's is %d, the race begins at tick %u", n, mine, go);
	}
	// (as the racers travel the server says who they are and no more: its clock is set as the count begins)
	if (go == RACE_NONE) return;
	if (s_race.go != go) s_race.go = go, Log("the race session's clock is set: the race begins at tick %u", go);
	// the server's clock: the answer that came soonest after its question says best what it was (half the time
	// between them ago)
	double took = (uint32_t)((uint32_t)(int64_t)(now * 10000) - stamp) / 10000.0;
	if (took < 5 && (!s_race.timed || took < s_race.delay)) {
		s_race.timed = true;
		s_race.delay = took;
		s_race.clock = now - took / 2 - (tick + part / 65536.0) / RACE_RATE;
	}
	// ticks of this machine's own that came too late: the server gave them the pad before, as every other game has
	// them, and so has this one from here (if they were run already they are found wrong and played again: Rewinding)
	for (int i = 0; i < fills; i++) {
		uint32_t from = filled[i][0], to = filled[i][1];
		if (to <= s_race.serverHas || from > s_race.pads[mine].size() || from > to) continue;
		from = std::max(from, s_race.serverHas);
		RacePad pad = from ? s_race.pads[mine][from - 1] : RacePad{};
		if (s_race.pads[mine].size() < to) s_race.pads[mine].resize(to, pad);
		for (uint32_t t = from; t < to; t++) s_race.pads[mine][t] = pad;
		s_race.late += to - from;
		s_race.serverHas = to;
	}
	if (has > s_race.serverHas && has <= s_race.pads[mine].size()) s_race.serverHas = has;
	for (int i = 0; i < streams && r.ok; i++) {
		int racer = r.u8();
		if (racer >= n) return;
		if (!GetPads(r, s_race.pads[racer], 0, racer != mine, s_race.ahead[racer])) return;
	}
}
void RaceTake(Reader & r, double now) {
	if (BadKeeps(now, false, r.p, r.left)) return;
	RaceTaken(r, now);
}
void RaceLate(double now) {
	for (size_t i = 0; i < s_late.size();) {
		if (s_late[i].due > now) { i++; continue; }
		Late late = std::move(s_late[i]);
		s_late.erase(s_late.begin() + i);
		if (late.out) {
			Writer w;
			w.bytes(late.body.data(), late.body.size());
			Send(RACEPAD, w);
		} else {
			Reader r;
			r.p = late.body.data(), r.left = late.body.size();
			RaceTaken(r, now);
		}
	}
}

double RaceServerTick(double now) { return s_race.timed ? (now - s_race.clock) * RACE_RATE : -1e9; }
void RaceHear() {
	Receive(Now());
	RaceLate(Now());
	if (Now() - s_race.asked > 1.0 / RACE_RATE) RaceAsk(Now());
}
uint32_t RaceHave() {   // every racer's pads of the ticks before this one are here, as the server has them
	uint32_t have = RACE_NONE;
	for (int i = 0; i < s_race.n; i++) have = std::min<uint32_t>(have, i == s_race.mine ? s_race.serverHas : (uint32_t)s_race.pads[i].size());
	return have;
}
uint32_t RaceHaveOthers() {   // the other racers' pads of the ticks before this one are here
	uint32_t have = RACE_NONE;
	for (int i = 0; i < s_race.n; i++)
		if (i != s_race.mine) have = std::min<uint32_t>(have, (uint32_t)s_race.pads[i].size());
	return have;
}
// Until the other racers' pads of the ticks before `others` are here, and the server has this machine's before `own`.
// False: they did not come, and the session is over
bool RaceWait(uint32_t others, uint32_t own) {
	double began = Now(), pumped = began;
	while (RaceHaveOthers() < others || s_race.serverHas < own) {
		if (!RaceEvent() || Now() - began > 20) {
			Log("the race session waited too long at tick %u: it is over", s_race.tick);
			s_race.known = false;
			return false;
		}
		Sleep(1);
		RaceHear();
		if (Now() - pumped > 0.05) pumped = Now(), HostPumpMessages(), HostKeepAlive();
	}
	return true;
}
// The pads a tick is run with: each racer's own where it is here, their last where it is not. (What the game told of
// that tick and those after, as they were run before, is told anew as they are run again.)
void RaceServe(uint32_t tick) {
	while (!s_race.tells.empty() && s_race.tells.back().tick >= tick) s_race.tells.pop_back();
	if (s_race.ran.empty()) s_race.ranFrom = tick;
	while (s_race.ranFrom + s_race.ran.size() <= tick) s_race.ran.emplace_back();
	std::array<RacePad, RACE_MOST> & ran = s_race.ran[tick - s_race.ranFrom];
	for (int i = 0; i < s_race.n; i++) {
		const std::vector<RacePad> & pads = s_race.pads[i];
		ran[i] = RaceGuess(pads, tick);
	}
	s_race.serving = tick;
}
void RaceForget(uint32_t before) {   // the pads of the ticks before that one are not asked about again
	while (!s_race.ran.empty() && s_race.ranFrom < before) s_race.ran.pop_front(), s_race.ranFrom++;
}

bool s_raceSafe;   // the game reads no file: a tick may be run on a guess and played again
}   // namespace
void HostStateKeep(uint32_t tick);       // host/rollback.cpp
bool HostStateBackTo(uint32_t tick);
void HostStateForgetBefore(uint32_t tick);
void HostStateEnd();
void HostStateKeepCosts(double * listing, double * asking, double * wholes, unsigned long * whole);
extern "C" unsigned long HostSoundNotBegun(void);   // host/sound.cpp: sounds not begun again in ticks played again
extern "C" unsigned long HostSoundUnstopped(void);  // and stops of them not done
void HostTicksBack(unsigned long ticks); // host/device.cpp: the count of ticks, which the game's clock is
void HostStreamsRewound(uint32_t kept);  // host/net.cpp: what the game asked of its streams since
void HostStreamsKept(uint32_t kept);
extern "C" unsigned long HostFrameNumber(void);   // host/device.cpp: the frames shown so far
namespace {
void RaceKeep(uint32_t tick) {
	double from = Now();
	HostStateKeep(tick);
	s_race.keeping += Now() - from;
	s_race.keeps++;
}
bool RaceSame(uint32_t t) {   // the tick was run with every racer's own pad
	for (int i = 0; i < s_race.n; i++)
		if (!SamePad(s_race.ran[t - s_race.ranFrom][i], s_race.pads[i][t])) return false;
	return true;
}
// The first tick since `right` that was run with a pad other than what is here of it now (another's that came, or this
// machine's own that the server filled), or `tick`: none. Each racer's pads are compared as far as they are here, not
// as far as every racer's are: a wrong guess is put right as soon as it is known
uint32_t RaceFirstWrong(uint32_t tick, int * racer) {
	for (uint32_t t = s_race.right; t < tick && t - s_race.ranFrom < s_race.ran.size(); t++)
		for (int i = 0; i < s_race.n; i++)
			if (t < s_race.pads[i].size() && !SamePad(s_race.ran[t - s_race.ranFrom][i], s_race.pads[i][t])) return *racer = i, t;
	return tick;
}
// JSRF_RACELOG's (HostRaceLog): a tick's line is written once it and every tick before it were run with the racers' own
// pads (the line is made as the tick is run, after the racers before Player/NetGhost.cpp's turn have had their pad)
FILE * RaceLogFile() {
	static const char * name = getenv("JSRF_RACELOG");
	static FILE * file = name ? fopen(name, "w") : nullptr;
	return file;
}
void RaceLogSettled() {
	FILE * file = RaceLogFile();
	while (file && !s_race.unsettled.empty() && s_race.unsettled.begin()->first < s_race.right) {
		auto first = s_race.unsettled.begin();
		if ((int)first->first > s_race.logged) {
			s_race.logged = (int)first->first;
			fprintf(file, "%u %s\n", first->first, first->second.c_str());
			if (first->first % 120 == 0) fflush(file);
		}
		s_race.unsettled.erase(first);
	}
}
// What the game told of a tick (HostRaceTagged, HostNetEventRun), now that it is so in every machine: the server is told
void RaceTold(const RaceSession::Tell & tell) {
	if (tell.racer >= 0) {
		s_itemsOut.push_back({ ++s_itemNumber, Item{ ITEM_TAGGED, 0, 0, (uint8_t)s_race.slots[tell.racer], { tell.sprayed, tell.most, 0 } } });
		return;
	}
	if (tell.time && !s_eventTime) Log("this machine's racer is done, in %u ms", tell.time);
	if (tell.lap != s_eventLap || tell.section != s_eventSection) Log("tick %u: lap %d, section %d", tell.tick, tell.lap, tell.section);
	s_eventLap = tell.lap, s_eventSection = tell.section, s_eventTime = tell.time;
}
void RaceSettle(uint32_t before) {   // `right` over the ticks before that one that were run with the racers' own pads
	uint32_t have = std::min(RaceHave(), before);
	while (s_race.right < have && RaceSame(s_race.right)) s_race.right++;
	RaceLogSettled();
	// what the game told of a tick that was run with the racers' own pads is so in every machine: the server is told
	size_t told = 0;
	while (told < s_race.tells.size() && s_race.tells[told].tick < s_race.right) RaceTold(s_race.tells[told++]);
	s_race.tells.erase(s_race.tells.begin(), s_race.tells.begin() + (long)told);
}
// A tick of a session. Every tick below `right` was run with the racers' own pads, and the game was kept before each
// tick since that was run on a guess. A pad that comes and is not what its tick was run with: back to the game as it
// was kept before that tick, and through the ticks again to now, the host drawing none of it, keeping the game again
// before each that still has a guess.
void RaceRewinding() {
	if (s_race.replaying) {   // a tick played again
		uint32_t tick = s_race.serving + 1;
		RaceSettle(tick);
		if (tick >= RaceHave()) RaceKeep(tick);
		s_race.replayed++;
		RaceServe(tick);
		if (tick == s_race.replayTo) {
			s_race.replaying = false;
			s_race.tick = tick + 1;
			s_race.spent += Now() - s_race.since;
			s_race.rewound = Now();
		}
		return;
	}
	uint32_t tick = s_race.tick;
	// while the game reads files nothing is guessed, and what was is put right first: a file is not read twice
	bool safe = s_raceSafe;
	if (!safe && !RaceWait(tick + 1, tick + 1)) return;
	// no further past the others' pads than this machine guesses (s_race.guess): then it waits for them. Its own pads
	// are as it made them unless the server filled them (they came too late to it), which the server says within
	// the time an answer takes: it goes on past what the server has of them by RACE_OWN_MOST ticks
	uint32_t others = RaceHaveOthers(), guess = (uint32_t)s_race.guess, own = RACE_OWN_MOST;
	if ((tick > others && tick - others >= guess) || (tick > s_race.serverHas && tick - s_race.serverHas >= own)) {
		s_race.waits++;
		double from = Now();
		if (!RaceWait(tick + 1 > guess ? tick + 1 - guess : 0, tick + 1 > own ? tick + 1 - own : 0)) return;
		s_race.waited += Now() - from;
		s_race.longest = std::max(s_race.longest, Now() - from);
	}
	RaceSettle(tick);
	// a tick that was run with a pad its racer did not have: played again from there (not more than once for a frame
	// that is shown, unless the game reads files: what is put right between two frames is not seen sooner)
	int racer = -1;
	uint32_t back = RaceFirstWrong(tick, &racer);
	bool wrong = back < tick;
	bool shown = HostFrameNumber() != s_race.rewoundFrame;
	if (wrong && (!safe || shown)) {
		double from = Now();
		if (!HostStateBackTo(back)) {
			Log("the race session has no game kept before tick %u: it is over", back);
			s_race.known = false;
			return;
		}
		s_race.putBack += Now() - from;
		HostTicksBack(tick - back);
		HostStreamsRewound(back);
		s_race.rewoundFrame = HostFrameNumber();
		s_race.rewinds++;
		{   // (what of the pad was other than guessed)
			const RacePad & was = s_race.ran[back - s_race.ranFrom][racer], & is = s_race.pads[racer][back];
			if (was.buttons != is.buttons) s_race.wrongButtons++;
			else if (was.flags != is.flags) s_race.wrongLock++;
			else if (was.magnitude != is.magnitude) s_race.wrongPush++;
			else if (was.angle != is.angle) s_race.wrongDirection++;
			else s_race.wrongRight++;
		}
		s_race.deepest = std::max<unsigned long>(s_race.deepest, tick - back);
		s_race.replaying = true;
		s_race.replayTo = tick;
		s_race.rewound = s_race.since = from;
		s_race.replayStepAt = Now();
		RaceServe(back);   // (kept before it already: the newest kept now)
		static double told;
		if (Now() - told > 5) {
			told = Now();
			double listing, asking, wholes;
			unsigned long whole;
			HostStateKeepCosts(&listing, &asking, &wholes, &whole);
			Log("race rewinds: %lu in %u ticks so far, %.1f ticks played again each (the most %lu), %.2f ms to put the game back, %.2f ms a tick played again; "
			    "%lu keeps, %.2f ms each; %lu waits (%.0f ms in all, the longest %.1f ms), %lu ticks of its own filled by the server; %.1f ticks ahead of the server; "
			    "its pad %d ticks before its tick, %d ticks guessed at most",
			    s_race.rewinds, tick, (double)s_race.replayed / s_race.rewinds, s_race.deepest, s_race.putBack * 1000 / s_race.rewinds, s_race.tickCost * 1000,
			    s_race.keeps, s_race.keeping * 1000 / std::max(1ul, s_race.keeps), s_race.waits, s_race.waited * 1000, s_race.longest * 1000, s_race.late,
			    tick - RaceServerTick(Now()), s_race.inputDelay, s_race.guess);
			Log("race rewinds: guessed wrong %lu buttons, %lu lock-ons, %lu pushes, %lu directions, %lu right sticks; keeps %.3f ms listing the memory, %.3f ms "
			    "asking the system of its writes, %lu of all of it (%.1f ms each); %lu sounds not begun again in ticks played again, %lu stops of them not done",
			    s_race.wrongButtons, s_race.wrongLock, s_race.wrongPush, s_race.wrongDirection, s_race.wrongRight, listing * 1000 / std::max(1ul, s_race.keeps),
			    asking * 1000 / std::max(1ul, s_race.keeps), whole, whole ? wholes * 1000 / whole : 0.0, HostSoundNotBegun(), HostSoundUnstopped());
		}
		return;
	}
	// what every machine has had is not asked about again
	HostStateForgetBefore(s_race.right);
	RaceForget(s_race.right);
	HostStreamsKept(s_race.right);
	if (safe && tick >= RaceHave()) RaceKeep(tick);   // a tick run on a guess: the game is kept before it
	RaceServe(tick);
	s_race.tick = tick + 1;
}

// Before a tick of the game (host/input.cpp's HostNetTick): once the game has armed the session it waits here for
// tick 0, and from then on for every racer's pad of the tick about to be run.
void RaceStep() {
	double now = Now();
	if (!RaceOn() && s_race.keeps) {   // (the session is over, or went wrong: no page is kept from writes any more)
		HostStateEnd();
		s_race.keeps = 0;
	}
	if (!RaceEvent()) {
		if (s_race.known) Log("the race session is over at tick %u", s_race.tick);
		if (s_race.ownRate) HostSetTickRate(s_race.ownRate);
		if (s_race.known || s_race.ownRate) s_race = RaceSession();
		return;
	}
	if (g_options.logic != RACE_RATE) {   // the session's rate, from the way to the track on
		if (!s_race.ownRate) s_race.ownRate = g_options.logic;
		HostSetTickRate(RACE_RATE);
	}
	if (s_race.replaying) {
		// what a tick played again takes here, of late, and so how far this machine can guess: as far as it plays again
		// within RACE_GUESS_BUDGET (RACE_GUESS at least, on a machine that is slow)
		if (s_race.replayStepAt > 0) {
			double took = now - s_race.replayStepAt;
			s_race.tickCost = s_race.tickCost > 0 ? s_race.tickCost * 0.95 + took * 0.05 : took;
			int guess = (int)(RACE_GUESS_BUDGET / std::max(s_race.tickCost, 1e-5));
			s_race.guess = std::max(RACE_GUESS, std::min(RACE_GUESS_MOST, guess));
		}
		s_race.replayStepAt = now;
		static const char * slow = getenv("JSRF_RACE_SLOW");
		if (slow)
			for (double until = Now() + atoi(slow) / 1e6; Now() < until;) {}
		RaceRewinding();
		if (!s_race.replaying) s_race.replayStepAt = 0;
		return;
	}
	Receive(now);   // (the others' pads that came since the frame began: a guess less)
	RaceLate(now);
	if (now - s_race.asked > (s_race.begun ? 0.5 / RACE_RATE : 1.0 / 30)) RaceAsk(now);
	if (!RaceOn() || !s_race.armed || g_options.logic != RACE_RATE) return;
	// this machine's pad of a tick is the one read s_race.inputDelay ticks before it (HostRaceSample), the same number
	// of ticks all the race long (RaceDelayFor the time an answer of the server's takes at best, as the race begins): a
	// game behind the server's clock has its pads later for the others, who guess them, and never a pad its player
	// did not have then (it was: a game behind had its last pad told again for the ticks between, and the pads it read
	// after went unsaid, so that a button was let go a tick or three later than it was, and a jump, whose height is
	// how long the button is held, came out another)
	{
		if (!s_race.begun && s_race.timed) s_race.inputDelay = RaceDelayFor(s_race.delay);
		double server = s_race.begun ? RaceServerTick(now) : 0;
		// (while the game reads files nothing is guessed, this machine's pad neither: its pad as its game read it last
		// is told RACE_DELAY ticks ahead, and the ticks after are run with what was told until the tick comes to them
		// again)
		uint32_t to = s_raceSafe ? s_race.tick + s_race.inputDelay
		                         : std::max(s_race.tick, server > 0 ? (uint32_t)server : 0) + std::max(RACE_DELAY, s_race.inputDelay);
		if (to > s_race.tick + RACE_RATE) to = s_race.tick + RACE_RATE;
		while (s_race.pads[s_race.mine].size() < to) s_race.pads[s_race.mine].push_back(RaceOwn());
	}
	// JSRF_RACE_SLOW=us (a test): a machine whose every tick takes that much longer
	{
		static const char * slow = getenv("JSRF_RACE_SLOW");
		if (slow && s_race.begun)
			for (double until = Now() + atoi(slow) / 1e6; Now() < until;) {}
	}
	if (!s_race.begun) {   // tick 0 is not run before the server's clock comes to it
		double began = now, pumped = now;
		while (RaceServerTick(Now()) < 0) {
			// (the others may yet be on their way to the track: the server is told this game is there meanwhile)
			if (Now() - s_stateSent >= 1.0 / 30) {
				s_stateSent = Now();
				Writer w;
				PutState(w, s_mine);
				Send(STATE, w);
			}
			if (!RaceEvent() || Now() - began > 70) {
				Log("the race session waited too long for its first tick: it is over");
				s_race.known = false;
				return;
			}
			Sleep(1);
			RaceHear();
			if (Now() - pumped > 0.05) pumped = Now(), HostPumpMessages(), HostKeepAlive();
		}
		s_race.begun = true;
		Log("the race session begins: tick 0 (the server's is %.1f, an answer takes %.0f ms; this machine's pad is %d ticks before its tick)", RaceServerTick(Now()), s_race.delay * 1000, s_race.inputDelay);
	}
	// well ahead of the server's clock: it waits here (a little ahead or behind is the pace's to put right: RacePace)
	for (int waited = 0; s_race.tick > RaceServerTick(Now()) + 3 && waited < 50; waited++) Sleep(1), RaceHear();
	RaceRewinding();
}

}  // namespace

// For the story's save (host/sync.cpp), which is the same player's on the same server: the secret (false: a second
// copy of the game, which is nobody), and the server and its key. The secret may be another's from one time to the
// next: the launcher's Link page puts another device's in its place (host/vault.h)
bool HostNetOwnSecret(uint8_t secret[32]) { return OwnSecret(secret); }
std::string HostNetServerText() { return ServerText(); }
std::string HostNetServerKeyText() { return ServerKey(); }

extern "C" {

// ---- a race session, as the game has it (src/JSRF/Player/NetGhost.cpp, Input/CPlayerInput.cpp) ----
void HostRaceStep(void) { RaceStep(); }
// 0: none. 1: a race this player goes to, whose track is loaded with no player of the mission's own. 2: the racers
// are known, and the game makes them
int HostRaceState(void) { return !RaceEvent() ? 0 : RaceOn() ? 2 : 1; }
int HostRaceRacers(void) { return RaceOn() ? s_race.n : 0; }
int HostRaceMine(void) { return RaceOn() ? s_race.mine : -1; }
// A racer's character: this machine's own, or the one that player was last seen as
int HostRaceCharacter(int racer) {
	if (!RaceOn() || racer < 0 || racer >= s_race.n) return -1;
	return s_race.characters[racer];
}
// The other player a racer is, as HostNetGhostName numbers them: -1 for this machine's own, or one not seen
int HostRaceGhost(int racer) {
	if (!RaceOn() || racer < 0 || racer >= s_race.n || racer == s_race.mine) return -1;
	for (int i = 0; i < 28; i++)
		if (s_remotes[i].slot == s_race.slots[racer]) return i;
	return -1;
}
// The game is in the track with every racer's files read: the session's tick 0 is the next tick it runs
void HostRaceArm(void) {
	if (RaceOn() && !s_race.armed) s_race.armed = true, Log("the race session is armed");
}
int HostRaceBegun(void) { return RaceOn() && s_race.begun; }
int HostRaceOn(void) { return RaceOn(); }
int HostRaceTick(void) { return RaceOn() && s_race.begun ? (int)s_race.serving : -1; }
int HostRaceRate(void) { return RACE_RATE; }   // the session's ticks a second
int HostRaceGo(void) { return RaceOn() ? (int)s_race.go : 0; }
int HostRaceId(void) { return RaceOn() ? (int)s_race.id : -1; }
void HostRaceSample(const RacePad * read) {
	if (!RaceOn() || !s_race.begun) return;
	RacePad coarse = RaceCoarse(*read);
	const RacePad * pad = &coarse;
	s_race.owedFlags |= pad->flags;
	s_race.owedPresses |= pad->buttons & ~s_race.sample.buttons;
	if (s_race.replaying) return;   // (a tick played again read its pad the first time: a press of now is owed)
	s_race.sample = *pad;
	// the pad is the own of the tick inputDelay on, if that one has none yet (RaceStep)
	std::vector<RacePad> & mine = s_race.pads[s_race.mine];
	if (mine.size() == s_race.serving + (uint32_t)s_race.inputDelay) {
		mine.push_back(RaceOwn());
		RaceAsk(Now());   // (sent as it is read, not with the next tick: the others guess it a tick less)
	}
}
int HostRaceInput(int racer, RacePad * pad) {
	*pad = RacePad{};
	if (!RaceOn() || !s_race.begun || racer < 0 || racer >= s_race.n) return 0;
	if (s_race.serving >= s_race.ranFrom && s_race.serving - s_race.ranFrom < s_race.ran.size()) *pad = s_race.ran[s_race.serving - s_race.ranFrom][racer];
	return 1;
}
// JSRF_RACELOG=file (a test): a line of the game's state as a tick is run, once it is settled, to compare between
// machines (RaceLogSettled)
void HostRaceLog(const char * line) {
	if (!RaceLogFile() || !RaceOn() || !s_race.begun) return;
	s_race.unsettled[s_race.serving] = line;
	RaceLogSettled();
}
int HostRaceLogs(void) { static const char * name = getenv("JSRF_RACELOG"); return name != nullptr; }
// How far the game is ahead of the server's clock, in ticks (behind: less than 0), and the pace that puts it right
double HostRaceAhead(void) { return RaceOn() && s_race.begun ? s_race.tick - RaceServerTick(Now()) : 0; }
int HostRaceReplaying(void) { return RaceOn() && s_race.replaying; }
void HostRaceSafe(int safe) { s_raceSafe = safe != 0; }
int HostRaceJournal(unsigned * serving, unsigned * kept, int * replaying) {
	if (!RaceOn() || !s_race.begun) return 0;
	*serving = s_race.serving, *kept = s_race.right, *replaying = s_race.replaying;
	return 1;
}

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
	s_mine = *mine;
	s_mine.stamp = (uint32_t)(Now() * 1000);
	if (Connected()) TestSay();
	// (a test's script steps on the lines of chat that are up: host/script.cpp)
	for (const ChatLine & line : s_chat)
		if (Now() - line.at <= 12) HostScreen("chat %s", line.text.c_str());
	if (Now() - s_announce.at <= ANNOUNCE) HostScreen("announce %s", s_announce.text.c_str());
	Poll();
}

// Another player as of now: 0 when nobody is that one
int HostNetGhostGet(int index, GhostState * theirs) {
	if (index < 0 || index >= 28 || !s_remotes[index].slot || s_remotes[index].states.empty()) return 0;
	Remote & remote = s_remotes[index];
	auto & states = remote.states;
	double at = Now() - std::max(BEHIND, std::min(0.5, remote.every * 1.5 + 0.03));
	size_t next = 0;
	while (next < states.size() && states[next].first <= at) next++;
	if (next == 0) { *theirs = states.front().second; return 1; }
	if (next == states.size()) { *theirs = states.back().second; return 1; }
	const GhostState & a = states[next - 1].second, & b = states[next].second;
	*theirs = b;
	// between the two, unless the player was put somewhere else (another place, a jump of a restart)
	float t = (float)((at - states[next - 1].first) / (states[next].first - states[next - 1].first));
	float dx = b.position[0] - a.position[0], dy = b.position[1] - a.position[1], dz = b.position[2] - a.position[2];
	if (a.place != b.place || dx * dx + dy * dy + dz * dz > 100.0f * 100.0f) return 1;
	for (int i = 0; i < 3; i++) {
		theirs->position[i] = a.position[i] + (b.position[i] - a.position[i]) * t;
		theirs->angles[i] = a.angles[i] + (int)((int16_t)(b.angles[i] - a.angles[i]) * t);
		theirs->root[i] = a.root[i] + (b.root[i] - a.root[i]) * t;
	}
	for (int bone = 0; bone < b.bones && bone < a.bones; bone++)
		for (int i = 0; i < 3; i++)
			theirs->rotation[bone][i] = (short)(a.rotation[bone][i] + (int)((int16_t)(b.rotation[bone][i] - a.rotation[bone][i]) * t));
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
}

// A bomb or a mine of this player's went off (ghost: the other player it went off at, or -1), or a mine was laid
extern "C" void HostNetItemAt(int kind, const float at[3], int ghost) {
	if (!Connected()) return;
	int victim = ghost >= 0 && ghost < 28 ? s_remotes[ghost].slot : 0;
	s_itemsOut.push_back({ ++s_itemNumber, Item{ (uint8_t)kind, 0, 0, (uint8_t)victim, { at[0], at[1], at[2] } } });
	while (s_itemsOut.size() > 64) s_itemsOut.pop_front();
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
		if (s_pictures[i].own && !(mine.custom >> s_pictures[i].size & 1 && mine.hash[s_pictures[i].size] == s_pictures[i].hash))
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
int HostNetEvent(int * mission, float * left, int * racers, int * me) {
	if (!Connected()) return 0;
	*mission = s_event.mission;
	*left = (float)std::max(0.0, s_event.until - Now());
	*racers = (int)s_event.racers.size();
	*me = s_event.me;
	return s_event.phase;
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
	Log("this player buys %s %d", kind == BUY_CHARACTER ? "character" : "graffiti", which);
}

// ---- a Tagger's Tag (netwire.h; Mission/NetRace.cpp, Player/NetGhost.cpp) ----
int HostNetEventKind(void) { return Connected() && s_event.phase != EVENT_NONE ? s_event.kind : 0; }

// Whether this player is in a Tagger's Tag that is on, from its countdown: nobody leaves its stage
int HostNetTagHolds(void) { return Connected() && s_event.kind == EVENT_TAG && s_event.me >= 0 && s_event.phase >= EVENT_COUNT; }

// Whether this player is in an event that is on: from the way there to its results
int HostNetInEvent(void) { return Connected() && s_event.me >= 0 && s_event.phase >= EVENT_TRAVEL; }

// This machine's racer sprayed that racer's back (Player/NetGhost.cpp): so many frames of paint, of the so many it takes.
// Told the server when the tick it was sprayed in was run with every racer's own pad (RaceSettle)
void HostRaceTagged(int racer, float sprayed, float most) {
	if (!RaceOn() || !s_race.begun || racer < 0 || racer >= s_race.n || racer == s_race.mine) return;
	s_race.tells.push_back({ s_race.serving, racer, sprayed, most, 0, 0, 0 });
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
			if (s_remotes[i].slot == slot && !s_remotes[i].states.empty()) return i;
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

// How far this machine's racer has come, and its time: told the server when the tick is run with every racer's own pad
// (RaceSettle)
void HostNetEventRun(int lap, int section, unsigned time) {
	if (RaceOn() && s_race.begun) s_race.tells.push_back({ s_race.serving, -1, 0, 0, lap < 0 ? 0 : lap, section < 0 ? 0 : section, time });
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
		if (remote.slot != slot || remote.states.empty() || remote.states.back().second.place != s_mine.place) continue;
		const float * at = remote.states.back().second.position;
		s_itemsIn.push_back(Item{ ITEM_ADMIN, ADMIN_MOVE, 0, (uint8_t)s_slot, { at[0], at[1], at[2] } });
		return end("You are with " + name + ".");
	}
}

}
