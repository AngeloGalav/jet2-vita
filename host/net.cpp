// Multiplayer over the network: the game's versus mode, each player on their own machine.
//
// How: every machine runs the whole game, from the same state, and the only thing that crosses the network is each
// player's pad, a tick at a time ("lockstep"). A tick is run once the pads of all the players for it are here; a
// machine's own pad is given to a tick a few ticks ahead (the delay, set from the connection's round trip), so that it
// has reached the others by then. The same ticks with the same pads give the same game on every machine, as long as
// nothing else decides anything: a session is its own process (the game starts itself again for it) with an empty
// save, the same settings where they touch the game's logic, file reads that are waited for and no frame left out. The
// state is hashed twice a second and compared, so a game that goes its own way is noticed and ended.
//
// A session is begun by its environment (JSRF_NET, below), as tools/nettest.py begins one: the online world of the
// title's Online is host/online.cpp's, and has nothing of this.
//
// Safety: nothing but pads and a few checked numbers is ever read from the network. No file, save, name or text of
// another player's reaches the game. Every packet carries a keyed hash (HMAC-SHA256, Windows' own, the key from the
// session's secret), and one without it is dropped before anything in it is looked at; a session's packets are taken
// from its players' addresses alone.
//
// The machines are a star: everyone talks to the first, which passes the pads on.
//
// The packets are the same on every system: what Windows does with Winsock and bcrypt, the others do with their own
// sockets and OpenSSL, to the same bytes.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#else
#include <windows.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <spawn.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <wctype.h>
#include <algorithm>
#include <deque>
#include <mutex>
#include <thread>
#include <string>
#include <vector>
#include "host.h"
#include "video.h"
#include "net.h"

#ifndef JET2_VERSION
#define JET2_VERSION "?"
#endif

void HostKeepAlive();              // host/device.cpp: the watchdog is told the game is waiting, not stuck
unsigned long HostTicks();
const char * HostIniPath();        // host/window.cpp
std::wstring HostDataFolder();     // host/files.cpp

#ifndef _WIN32
// Winsock's names, for the sockets of the other systems
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define closesocket close
#define WSAGetLastError() errno
#define WSAECONNRESET ECONNRESET
#define WSAEMSGSIZE EMSGSIZE
static int ioctlsocket(SOCKET s, unsigned long request, u_long * value) {
	int v = (int)*value;
	return ioctl(s, request, &v);
}

// The window's title, of the unit that has the window on these systems
extern "C" BOOL SetWindowTextA(HWND window, const char * text);
#ifndef FILE_ATTRIBUTE_REPARSE_POINT
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400
#endif
extern char ** environ;   // what a process started from this one is given (Restart)
#endif

namespace {

const uint32_t MAGIC = 0x324E324A;   // "J2N2"
const int PROTOCOL = 5;
const int DEFAULT_PORT = 52277;
const size_t TAG = 8, HEADER = 8, MAX_PACKET = 1200;
const size_t SEALED = 8 + 16;                 // what a sealed packet has besides its header and body: counter, tag
const size_t MAX_BODY = MAX_PACKET - HEADER - SEALED;
enum Type : uint8_t { READY = 9, INPUT, BYE, TYPES };
enum Refusal : uint8_t { REFUSE_VERSION = 1, REFUSE_FILES, REFUSE_FULL };

SOCKET s_socket = INVALID_SOCKET;
#ifdef _WIN32
BCRYPT_ALG_HANDLE s_hmac;
#endif
uint8_t s_key[32];      // the packets' key, from it

double Now() { return HostSeconds(); }

void Log(const char * format, ...) {
	char text[512];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof text, format, args);
	va_end(args);
	HostLog("net: %s", text);
}

// ---- packets ----------------------------------------------------------------------------------------------------------
struct Writer {
	uint8_t data[MAX_PACKET];
	size_t size = 0;
	bool full = false;
	void bytes(const void * p, size_t n) {
		if (size + n > MAX_BODY) { full = true; return; }
		memcpy(data + size, p, n);
		size += n;
	}
	void u8(uint8_t v) { bytes(&v, 1); }
	void u16(uint16_t v) { bytes(&v, 2); }
	void u32(uint32_t v) { bytes(&v, 4); }
};

// Everything read is checked against what is left; once past the end every read gives zero and ok is false.
struct Reader {
	const uint8_t * p = nullptr;
	size_t left = 0;
	bool ok = true;
	void bytes(void * out, size_t n) {
		if (n > left) { ok = false; left = 0; memset(out, 0, n); return; }
		memcpy(out, p, n);
		p += n;
		left -= n;
	}
	uint8_t u8() { uint8_t v; bytes(&v, 1); return v; }
	uint16_t u16() { uint16_t v; bytes(&v, 2); return v; }
	uint32_t u32() { uint32_t v; bytes(&v, 4); return v; }
};

// The hashes are the system's: Windows' own (bcrypt), OpenSSL's (libcrypto) on the others, to the same bytes.
void Sha256(const void * a, size_t an, const void * b, size_t bn, uint8_t out[32]) {
	memset(out, 0, 32);
#ifdef _WIN32
	BCRYPT_ALG_HANDLE alg;
	BCRYPT_HASH_HANDLE hash;
	if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return;
	if (BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) >= 0) {
		BCryptHashData(hash, (PUCHAR)a, (ULONG)an, 0);
		BCryptHashData(hash, (PUCHAR)b, (ULONG)bn, 0);
		BCryptFinishHash(hash, out, 32, 0);
		BCryptDestroyHash(hash);
	}
	BCryptCloseAlgorithmProvider(alg, 0);
#else
	EVP_MD_CTX * hash = EVP_MD_CTX_new();
	if (!hash) return;
	unsigned size = 0;
	if (EVP_DigestInit_ex(hash, EVP_sha256(), nullptr) > 0) {
		EVP_DigestUpdate(hash, a, an);
		EVP_DigestUpdate(hash, b, bn);
		EVP_DigestFinal_ex(hash, out, &size);
	}
	EVP_MD_CTX_free(hash);
#endif
}

void SetSecret(const uint8_t secret[8]) {
	static const char purpose[] = "Jet2 multiplayer packets 2";
	Sha256(secret, 8, purpose, sizeof purpose, s_key);
#ifdef _WIN32
	if (!s_hmac) BCryptOpenAlgorithmProvider(&s_hmac, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG);
#endif
}

bool Tag(const uint8_t * data, size_t size, uint8_t out[TAG]) {
	uint8_t full[32];
#ifdef _WIN32
	BCRYPT_HASH_HANDLE hash;
	if (!s_hmac || BCryptCreateHash(s_hmac, &hash, nullptr, 0, s_key, sizeof s_key, 0) < 0) return false;
	bool ok = BCryptHashData(hash, (PUCHAR)data, (ULONG)size, 0) >= 0 && BCryptFinishHash(hash, full, 32, 0) >= 0;
	BCryptDestroyHash(hash);
#else
	unsigned length = 0;
	bool ok = HMAC(EVP_sha256(), s_key, (int)sizeof s_key, data, size, full, &length) && length == 32;
#endif
	memcpy(out, full, TAG);
	return ok;
}

bool SameAddress(const sockaddr_in & a, const sockaddr_in & b) {
	return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}

sockaddr_in Address(uint32_t ip, uint16_t port) {   // both in the network's byte order
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = ip;
	a.sin_port = port;
	return a;
}

std::string Text(const sockaddr_in & a) {
	char ip[32] = "?";
	inet_ntop(AF_INET, &a.sin_addr, ip, sizeof ip);
	return std::string(ip) + ":" + std::to_string(ntohs(a.sin_port));
}

void Send(const sockaddr_in & to, Type type, int slot, const Writer & body) {
	if (s_socket == INVALID_SOCKET || body.full || !to.sin_port || !to.sin_addr.s_addr) return;
	uint8_t packet[MAX_PACKET];
	memcpy(packet, &MAGIC, 4);
	packet[4] = (uint8_t)type;
	packet[5] = (uint8_t)slot;
	packet[6] = (uint8_t)PROTOCOL;
	packet[7] = 0;
	memcpy(packet + HEADER, body.data, body.size);
	size_t size = HEADER + body.size;
	if (!Tag(packet, size, packet + size)) return;
	sendto(s_socket, (const char *)packet, (int)(size + TAG), 0, (const sockaddr *)&to, sizeof to);
}


struct Packet {
	uint8_t data[MAX_PACKET + 64];
	sockaddr_in from;
	Type type;
	int slot;
	Reader body;
	int size;
};

// JSRF_NET_BAD="lag,jitter,loss" (tools/nettest.py): every packet received is late by lag milliseconds and up to jitter
// more, and loss percent of them never arrive: a worse network than the loopback address, to test with.
struct Held { double at; int size; sockaddr_in from; uint8_t data[MAX_PACKET + 64]; };
std::deque<Held> s_held;
double s_badLag, s_badJitter, s_badLoss;
bool s_bad = [] {
	const char * bad = getenv("JSRF_NET_BAD");
	return bad && sscanf(bad, "%lf,%lf,%lf", &s_badLag, &s_badJitter, &s_badLoss) >= 1;
}();

bool FromSocket(Packet & p) {
	for (;;) {
		socklen_t fromSize = sizeof p.from;
		p.size = recvfrom(s_socket, (char *)p.data, (int)sizeof p.data, 0, (sockaddr *)&p.from, &fromSize);
		if (p.size != SOCKET_ERROR) return true;
		int error = WSAGetLastError();
		if (error == WSAECONNRESET || error == WSAEMSGSIZE) continue;   // a port that was closed; a packet too long
		return false;
	}
}

bool Raw(Packet & p) {
	if (!s_bad) return FromSocket(p);
	double now = Now();
	while (FromSocket(p)) {
		if (rand() % 10000 < s_badLoss * 100) continue;
		Held h;
		if (rand() % 20 == 0 && p.size > 12) {   // and one in twenty arrives twice, the second time damaged or as it was
			h.at = now;
			h.size = p.size;
			h.from = p.from;
			memcpy(h.data, p.data, p.size);
			if (rand() % 2) h.data[8 + rand() % (p.size - 8)] ^= 1 << rand() % 8;
			s_held.push_back(h);
		}
		h.at = now + (s_badLag + s_badJitter * (rand() % 1000) / 1000.0) / 1000.0;
		h.size = p.size;
		h.from = p.from;
		memcpy(h.data, p.data, p.size);
		s_held.push_back(h);
	}
	for (size_t i = 0; i < s_held.size(); i++) {
		if (s_held[i].at > now) continue;
		p.size = s_held[i].size;
		p.from = s_held[i].from;
		memcpy(p.data, s_held[i].data, p.size);
		s_held.erase(s_held.begin() + i);
		return true;
	}
	return false;
}

// The next packet of ours waiting on the socket, checked: false when there is none. Anything else that arrives (a
// stranger's, a damaged one, one keyed otherwise) is dropped here.
bool Receive(Packet & p) {
	for (;;) {
		if (s_socket == INVALID_SOCKET) return false;
		if (!Raw(p)) return false;
		if (p.size < (int)(HEADER + TAG) || p.size > (int)MAX_PACKET || memcmp(p.data, &MAGIC, 4)) continue;
		if (p.data[6] != PROTOCOL || p.data[4] == 0 || p.data[4] >= TYPES) continue;
		p.type = (Type)p.data[4];
		p.slot = p.data[5];
		uint8_t tag[TAG];
		if (!Tag(p.data, p.size - TAG, tag)) continue;
		uint8_t differs = 0;
		for (size_t i = 0; i < TAG; i++) differs |= tag[i] ^ p.data[p.size - TAG + i];
		if (differs) continue;
		p.body = Reader{ p.data + HEADER, (size_t)p.size - HEADER - TAG };
		return true;
	}
}

bool OpenSocket(int port) {
#ifdef _WIN32
	static bool started;
	if (!started) {
		WSADATA data;
		if (WSAStartup(MAKEWORD(2, 2), &data)) return false;
		started = true;
	}
#endif
	if (s_socket != INVALID_SOCKET) closesocket(s_socket);
	s_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (s_socket == INVALID_SOCKET) return false;
	sockaddr_in local = Address(htonl(INADDR_ANY), htons((u_short)port));
	if (bind(s_socket, (sockaddr *)&local, sizeof local)) {
		closesocket(s_socket);
		s_socket = INVALID_SOCKET;
		return false;
	}
	u_long on = 1;
	ioctlsocket(s_socket, FIONBIO, &on);
#ifdef _WIN32
	// a packet to a port that has closed comes back as an error on the next call: not wanted (SIO_UDP_CONNRESET).
	// The other systems tell a socket that is not connected nothing of it.
	BOOL off = FALSE;
	DWORD bytes = 0;
	WSAIoctl(s_socket, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, nullptr, 0, &bytes, nullptr, nullptr);
#else
	fcntl(s_socket, F_SETFD, FD_CLOEXEC);   // the session's process opens its own
#endif
	int size = 1 << 18;
	setsockopt(s_socket, SOL_SOCKET, SO_RCVBUF, (const char *)&size, sizeof size);
	return true;
}

void CloseSocket() {
	if (s_socket != INVALID_SOCKET) closesocket(s_socket);
	s_socket = INVALID_SOCKET;
}

int LocalPort() {
	sockaddr_in a = {};
	socklen_t size = sizeof a;
	if (s_socket == INVALID_SOCKET || getsockname(s_socket, (sockaddr *)&a, &size)) return 0;
	return ntohs(a.sin_port);
}

// Waits for a packet, at most the time given
void WaitSocket(double seconds) {
	if (s_socket == INVALID_SOCKET || s_bad) { Sleep(1); return; }
#ifdef _WIN32
	fd_set set;
	FD_ZERO(&set);
	FD_SET(s_socket, &set);
	timeval time = { 0, (long)(seconds * 1e6) };
	select(0, &set, nullptr, nullptr, &time);
#else
	pollfd waited = { s_socket, POLLIN, 0 };
	poll(&waited, 1, std::max(1, (int)(seconds * 1000.0 + 0.5)));
#endif
}

// ---- this build and this disc -----------------------------------------------------------------------------------------
// The machines of a session must be the same build, and those of a session in step must have the same game files, or
// their games differ: a hash of the executable, and of the names and sizes of the disc's missions.
uint32_t Fnv(uint32_t hash, const void * data, size_t size) {
	const uint8_t * p = (const uint8_t *)data;
	for (size_t i = 0; i < size; i++) hash = (hash ^ p[i]) * 16777619u;
	return hash;
}

#ifndef _WIN32
// Where this executable is, as the system writes a path
std::string OwnPath() {
	return HostRealExecutable();
}
#endif

uint32_t BuildHash() {
	static uint32_t hash;
	if (hash) return hash;
	hash = Fnv(2166136261u, JET2_VERSION, sizeof JET2_VERSION);
#ifdef _WIN32
	wchar_t path[MAX_PATH];
	GetModuleFileNameW(nullptr, path, MAX_PATH);
	FILE * file = _wfopen(path, L"rb");
#else
	FILE * file = fopen(OwnPath().c_str(), "rb");
#endif
	if (file) {
		static uint8_t buffer[1 << 16];
		size_t n;
		while ((n = fread(buffer, 1, sizeof buffer, file)) > 0) hash = Fnv(hash, buffer, n);
		fclose(file);
	}
	return hash ? hash : 1;
}

uint32_t FilesHash() {
	static uint32_t hash;
	if (hash) return hash;
	hash = 2166136261u;
	std::vector<std::pair<std::wstring, uint64_t>> files;
	for (const wchar_t * folder : { L"Media\\Mission\\", L"Media\\Stage\\", L"Media\\Player\\" }) {
		WIN32_FIND_DATAW found;
		HANDLE find = FindFirstFileW((HostDataFolder() + folder + L"*").c_str(), &found);
		if (find == INVALID_HANDLE_VALUE) continue;
		do {
			if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
			std::wstring name = std::wstring(folder) + found.cFileName;
			for (wchar_t & c : name) c = (wchar_t)towlower(c);
			files.push_back({ name, (uint64_t)found.nFileSizeHigh << 32 | found.nFileSizeLow });
		} while (FindNextFileW(find, &found));
		FindClose(find);
	}
	std::sort(files.begin(), files.end());
	for (auto & f : files) {
		// a name sixteen bits a character, as Windows has it, whatever a wchar_t is here
		std::vector<uint16_t> name(f.first.begin(), f.first.end());
		hash = Fnv(hash, name.data(), name.size() * sizeof(uint16_t));
		hash = Fnv(hash, &f.second, sizeof f.second);
	}
	return hash ? hash : 1;
}

// ---- starting the game again ------------------------------------------------------------------------------------------
std::wstring Widen(const std::string & s) {
	std::wstring w;
	for (char c : s) w += (wchar_t)(unsigned char)c;
	return w;
}

// Everything in a folder of ours under the temporary folder, and the folder: a session's save
void RemoveFolder(const std::wstring & folder) {
	if (folder.find(L"Jet2-net-") == std::wstring::npos) return;
	WIN32_FIND_DATAW found;
	HANDLE find = FindFirstFileW((folder + L"\\*").c_str(), &found);
	if (find != INVALID_HANDLE_VALUE) {
		do {
			std::wstring name = found.cFileName;
			if (name == L"." || name == L"..") continue;
			if (found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
			if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveFolder(folder + L"\\" + name);
			else DeleteFileW((folder + L"\\" + name).c_str());
		} while (FindNextFileW(find, &found));
		FindClose(find);
	}
	RemoveDirectoryW(folder.c_str());
}

// This executable, started again in its own folder with this process's environment, which then ends
[[noreturn]] void Restart() {
	CloseSocket();
	HostLogEnded("restarting after the network session");
	fflush(nullptr);
#ifdef _WIN32
	wchar_t exe[MAX_PATH];
	GetModuleFileNameW(nullptr, exe, MAX_PATH);
	std::wstring folder = exe;
	folder = folder.substr(0, folder.find_last_of(L'\\'));
	std::wstring command = std::wstring(L"\"") + exe + L"\"";
	STARTUPINFOW si = { sizeof si };
	PROCESS_INFORMATION pi;
	if (CreateProcessW(exe, command.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &si, &pi)) {
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
	}
#else
	// The new process is left the three standard files and nothing else this one has open (its window's connection,
	// its devices): every other is marked to close as the new program begins.
	std::string exe = OwnPath(), folder = exe.substr(0, exe.find_last_of('/'));
	long files = sysconf(_SC_OPEN_MAX);
	for (int file = 3; file < (files > 0 && files < 65536 ? files : 65536); file++) {
		int flags = fcntl(file, F_GETFD);
		if (flags >= 0) fcntl(file, F_SETFD, flags | FD_CLOEXEC);
	}
	if (!folder.empty() && chdir(folder.c_str())) Log("cannot go to %s", folder.c_str());
	char * arguments[] = { exe.data(), nullptr };
	pid_t started;
	int error = posix_spawn(&started, exe.c_str(), nullptr, nullptr, arguments, environ);
	if (error) Log("cannot start %s again (%d)", exe.c_str(), error);
#endif
	TerminateProcess(GetCurrentProcess(), 0);
	for (;;) {}
}

// ---- the session ------------------------------------------------------------------------------------------------------
struct Peer {
	sockaddr_in address;
	int slot;
	bool ready;
	double heard;                 // when its last packet came
	uint32_t has[4];              // the ticks of each player's pads it has
	uint32_t tick;                // the tick it was at
	uint32_t echo;                // its clock in its last packet, sent back so it can time the round trip
	double echoAt;
	double roundTrip;             // seconds, smoothed; < 0 not known yet
	double lead;                  // how many ticks ahead of this machine it is, smoothed
	uint32_t checkTick, checkHash;   // a hash of its state not compared yet (this machine was not there yet)
};

bool s_session, s_offline, s_started, s_ended;
int s_slot, s_players = 1, s_rate = 60, s_delay = 2, s_port;
int s_freeLook = 1, s_far = 5000, s_objects = 500, s_language = 1;
std::vector<Peer> s_peers;          // the host's: the others; another's: the host
std::deque<LogPad> s_pads[4];       // each player's pads, from the tick s_first on
uint32_t s_first[4];
uint32_t s_tick;                    // the tick about to be run, or being run
uint32_t s_serving;                 // the tick whose pads the game reads
DWORD s_mainThread;
struct Check { uint32_t tick, hash; };
Check s_checks[64];
uint32_t s_checkCount;
Check s_checkSent;                  // the one told to the others

uint32_t Has(int slot) { return s_first[slot] + (uint32_t)s_pads[slot].size(); }

uint32_t Milliseconds() { return (uint32_t)(Now() * 1000.0) | 1; }

void SendBye() {
	Writer w;
	w.u8(0);
	for (int i = 0; i < 3; i++)
		for (Peer & p : s_peers) Send(p.address, BYE, s_slot, w);
}

void Compare(Peer & p) {
	if (!p.checkTick) return;
	for (const Check & c : s_checks) {
		if (c.tick != p.checkTick) continue;
		if (c.hash != p.checkHash) {
			Log("out of sync with player %d at tick %u: %08X here, %08X there", p.slot + 1, c.tick, c.hash, p.checkHash);
			p.checkTick = 0;
			static const bool keep = getenv("JSRF_NET_KEEP") != nullptr;
			if (!keep) net::End("The games went out of sync.");
			return;
		}
		p.checkTick = 0;
		return;
	}
}

// The pads this machine owes a peer: its own player's to the host, everyone else's from the host, from the tick the
// peer has them to, a run of ticks with the same pad as one entry.
void SendInputs(Peer & p) {
	Writer w;
	w.u32(s_tick);
	for (int s = 0; s < 4; s++) w.u32(Has(s));
	w.u32(Milliseconds());
	w.u32(p.echo);
	w.u16((uint16_t)std::min(60000.0, (Now() - p.echoAt) * 1000.0));
	w.u32(s_checkSent.tick);
	w.u32(s_checkSent.hash);
	size_t countAt = w.size;
	w.u8(0);
	int streams = 0;
	for (int s = 0; s < s_players; s++) {
		if (s == p.slot || (s_slot != 0 && s != s_slot)) continue;
		uint32_t from = std::max(p.has[s], s_first[s]), to = Has(s);
		if (from >= to) continue;
		w.u8((uint8_t)s);
		w.u32(from);
		size_t runsAt = w.size;
		w.u8(0);
		int runs = 0;
		for (uint32_t t = from; t < to && runs < 16;) {
			const LogPad & pad = s_pads[s][t - s_first[s]];
			uint32_t n = 1;
			while (t + n < to && n < 255 && !memcmp(&s_pads[s][t + n - s_first[s]], &pad, sizeof pad)) n++;
			w.u8((uint8_t)n);
			w.bytes(&pad, sizeof pad);
			runs++;
			t += n;
		}
		w.data[runsAt] = (uint8_t)runs;
		streams++;
	}
	w.data[countAt] = (uint8_t)streams;
	Send(p.address, INPUT, s_slot, w);
}

void SendAll() {
	for (Peer & p : s_peers) SendInputs(p);
}

Peer * PeerOf(const Packet & k) {
	for (Peer & p : s_peers)
		if (p.slot == k.slot && SameAddress(p.address, k.from)) return &p;
	return nullptr;
}

void TakeInput(Peer & p, Reader & r) {
	uint32_t tick = r.u32();
	uint32_t has[4];
	for (int s = 0; s < 4; s++) has[s] = r.u32();
	uint32_t clock = r.u32(), echo = r.u32();
	uint16_t held = r.u16();
	uint32_t checkTick = r.u32(), checkHash = r.u32();
	int streams = r.u8();
	if (!r.ok || streams > 4) return;
	double now = Now();
	p.heard = now;
	if (tick >= p.tick) {
		p.tick = tick;
		p.echo = clock;
		p.echoAt = now;
		if (echo) {
			double trip = ((int32_t)(Milliseconds() - echo) - held) / 1000.0;
			if (trip >= 0 && trip < 5) p.roundTrip = p.roundTrip < 0 ? trip : p.roundTrip * 0.9 + trip * 0.1;
		}
		double lead = (double)tick + (p.roundTrip > 0 ? p.roundTrip * 0.5 * s_rate : 0) - (double)s_tick;
		p.lead = p.lead * 0.95 + lead * 0.05;
	}
	for (int s = 0; s < 4; s++)
		if (has[s] > p.has[s] && has[s] <= Has(s)) p.has[s] = has[s];
	if (checkTick && checkTick != p.checkTick) {
		p.checkTick = checkTick;
		p.checkHash = checkHash;
		Compare(p);
	}
	for (int i = 0; i < streams; i++) {
		int slot = r.u8();
		uint32_t from = r.u32();
		int runs = r.u8();
		if (!r.ok || runs > 16) return;
		// the host is told a player's pads by that player alone; the others are told everyone's but their own by the host
		bool wanted = slot < s_players && (s_slot == 0 ? slot == p.slot : slot != s_slot);
		for (int j = 0; j < runs; j++) {
			int n = r.u8();
			LogPad pad;
			r.bytes(&pad, sizeof pad);
			if (!r.ok) return;
			for (int k = 0; k < n; k++, from++)
				if (wanted && from == Has(slot)) s_pads[slot].push_back(pad);
		}
	}
}

void ReceiveAll() {
	Packet k;
	while (Receive(k)) {
		Peer * p = PeerOf(k);
		if (!p) continue;
		if (k.type == INPUT) {
			TakeInput(*p, k.body);
			p->ready = true;
		} else if (k.type == READY) {
			p->ready = true;
			p->heard = Now();
		} else if (k.type == BYE) {
			Log("player %d left", p->slot + 1);
			net::End(s_players > 2 ? "A player left the game." : "The other player left the game.");
		}
	}
}

void Waiting(const char * what) {
	static double last;
	double now = Now();
	if (now - last < 0.05) return;
	last = now;
	HostPumpMessages();
	HostKeepAlive();
	if (what && g_window) SetWindowTextA(g_window, what);
}

// Before the first tick: every machine waits here until all of them are (they do not take the same time to start).
// The others tell the host they are ready until its first pads come; the host waits for all of them.
void Barrier() {
	s_started = true;
	s_mainThread = GetCurrentThreadId();
	if (s_offline) return;
	double began = Now(), sent = 0;
	Log("ready, waiting for the other players");
	for (;;) {
		ReceiveAll();
		bool all = true;
		for (Peer & p : s_peers) all &= p.ready;
		if (all) break;
		double now = Now();
		if (now - sent > 0.1) {
			sent = now;
			Writer w;
			w.u32(BuildHash());
			for (Peer & p : s_peers) Send(p.address, READY, s_slot, w);
		}
		if (now - began > 45) net::End("The other players did not get into the game.");
		Waiting("Jet2 - waiting for the other players");
		WaitSocket(0.01);
	}
	double now = Now();
	for (Peer & p : s_peers) p.heard = now;
	Log("all players ready: %d players, %d Hz, delay %d ticks", s_players, s_rate, s_delay);
}

}  // namespace

namespace net {

bool Session() { return s_session; }
int Players() { return s_players; }
int Slot() { return s_slot; }
bool MainThread() { return s_mainThread && GetCurrentThreadId() == s_mainThread; }

// JSRF_NET="slot,players,rate,delay,port,freelook,far,objects,language,secret" and JSRF_NET_PEERS=
// "ip:port,..." (the host's: the other players in the order of their ports; another's: the host). Without peers the
// session is played alone, the other pads untouched: a test of the game doing the same twice.
void Boot() {
	static bool done;
	if (done) return;
	done = true;
	const char * value = getenv("JSRF_NET");
	if (!value || !*value) return;
	char secret[32] = "";
	int n = sscanf(value, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%16[0-9a-fA-F]", &s_slot, &s_players, &s_rate, &s_delay, &s_port,
	               &s_freeLook, &s_far, &s_objects, &s_language, secret);
	if (n < 10 || s_players < 2 || s_players > 4 || s_slot < 0 || s_slot >= s_players || s_delay < 1 || s_delay > 240 ||
	    (s_rate != 60 && s_rate != 120 && s_rate != 240 && s_rate != 480) || strlen(secret) != 16) {
		Log("JSRF_NET is not a session: %s", value);
		return;
	}
	uint8_t bytes[8];
	for (int i = 0; i < 8; i++) {
		unsigned b = 0;
		sscanf(secret + 2 * i, "%2x", &b);
		bytes[i] = (uint8_t)b;
	}
	SetSecret(bytes);
	const char * peers = getenv("JSRF_NET_PEERS");
	int slot = s_slot == 0 ? 1 : 0;
	for (const char * p = peers; p && *p; p = strchr(p, ','), p = p ? p + 1 : p) {
		char ip[32];
		int port;
		if (sscanf(p, "%31[0-9.]:%d", ip, &port) != 2) break;
		Peer peer = {};
		peer.address.sin_family = AF_INET;
		if (inet_pton(AF_INET, ip, &peer.address.sin_addr) != 1) break;
		peer.address.sin_port = htons((u_short)port);
		peer.slot = slot++;
		peer.roundTrip = -1;
		s_peers.push_back(peer);
	}
	s_offline = s_peers.empty();
	if (!s_offline) {
		if ((int)s_peers.size() != (s_slot == 0 ? s_players - 1 : 1)) {
			Log("JSRF_NET_PEERS does not name the session's players");
			return;
		}
		// the port is the one the session was arranged on, which the game that arranged it may still be letting go of
		bool open = false;
		for (int i = 0; i < 100 && !(open = OpenSocket(s_port)); i++) Sleep(50);
		if (!open) {
			Log("cannot open port %d", s_port);
			return;
		}
	}
	s_session = true;
	// each machine's own pad reaches the game the delay later: the ticks before it are untouched pads
	for (int i = 0; i < s_delay; i++) s_pads[s_slot].push_back(LogPad{});
	Log("session: player %d of %d, %d Hz, delay %d ticks%s", s_slot + 1, s_players, s_rate, s_delay, s_offline ? ", alone" : "");
}

void Options() {
	Boot();
	if (!s_session) return;
	g_options.logic = s_rate;
	g_options.freeLook = s_freeLook != 0;
	g_options.drawDistance = s_far;
	g_options.objectDistance = s_objects;
	g_options.language = s_language;
}

#ifdef JET2_STATE
}   // namespace net
void HostStateSave();                    // host/rollback.cpp
size_t HostStateRestore();
void HostTicksBack(unsigned long ticks); // host/device.cpp: the count of ticks, which the game's clock is
bool HostPlaying();                      // host/start.cpp
namespace {
// JSRF_NET_ROLLBACK=1: the session does not wait for the other players' pads in play. A pad that is not here yet is
// guessed (the player's last), the tick is run with it, and the game is kept as it was before the first tick that was
// run with a guess (s_kept). When pads have come since, the game is put back to there and those ticks are played
// again with them, the host drawing none of it: up to the tick whose pads are all here, where the game is kept anew,
// and on with guesses to the tick it had reached, all before the next frame is shown. A hit is then decided by
// every machine from the same pads, a few ticks after it happened at the latest. Outside play (menus, loading) the
// session waits for every pad as ever: nothing is guessed while files are read.
const uint32_t NONE = 0xFFFFFFFF;
bool s_rollback = getenv("JSRF_NET_ROLLBACK") != nullptr;
uint32_t s_kept = NONE;      // the tick the kept game is about to run
uint32_t s_keepAt;           // while ticks are played again: the tick to keep the game before
uint32_t s_settled = NONE;   // every tick below this was run with the players' own pads (NONE: all that were run)
bool s_replaying;
uint32_t s_replayTo;
unsigned long s_rewinds, s_replayed, s_deepest, s_keeps;
double s_putBack, s_keeping;

uint32_t AllHave() {
	uint32_t have = NONE;
	for (int s = 0; s < s_players; s++) have = std::min(have, Has(s));
	return have;
}

void WaitFor(uint32_t have) {   // until every player's pads up to (not including) that tick are here
	double began = Now(), sent = began;
	while (AllHave() < have) {
		WaitSocket(0.002);
		ReceiveAll();
		double now = Now();
		if (now - sent > 0.008) {
			sent = now;
			SendAll();
		}
		if (now - began > 0.25) Waiting(now - began > 1.5 ? "Jet2 - waiting for the other players" : nullptr);
		for (Peer & p : s_peers)
			if (now - p.heard > 12) {
				Log("nothing from player %d for 12 seconds", p.slot + 1);
				net::End("The connection was lost.");
			}
	}
}

// What the game asked of its streams (music, voices), which are not put back with it, in each tick since the kept
// one (src/JSRF/Sound/CTrtADXStreamManagerXbox.cpp). In a tick played again, what is asked again in the same order
// was done the first time and is not done again; it is given the answer it had.
struct Asked { uint32_t tick; unsigned key; int result; };
std::deque<Asked> s_asked, s_askedBefore;
size_t s_askedAt;
unsigned s_askedKey;

void StreamsRewound() {   // the ticks from s_kept on are to be played again
	s_askedBefore.clear();
	while (!s_asked.empty() && s_asked.back().tick >= s_kept) {
		s_askedBefore.push_front(s_asked.back());
		s_asked.pop_back();
	}
	s_asked.clear();   // (the ticks before the kept one are never played again)
	s_askedAt = 0;
}

void RollbackTick(const LogPad & local) {
	if (s_replaying) {   // a tick played again
		uint32_t tick = s_serving + 1;
		if (tick == s_keepAt) {
			double from = Now();
			HostStateSave();
			s_keeping += Now() - from;
			s_keeps++;
			s_kept = tick;
		}
		s_replayed++;
		s_serving = tick;
		if (tick == s_replayTo) {
			s_replaying = false;
			s_tick = tick + 1;
		}
		return;
	}
	uint32_t tick = s_tick;
	if (Has(s_slot) == tick + s_delay) s_pads[s_slot].push_back(local);
	ReceiveAll();
	SendAll();
	bool playing = HostPlaying();
	if (s_kept == NONE) {
		if (!playing) {   // as a session that does not rewind
			WaitFor(tick + 1);
			s_serving = tick;
			s_tick = tick + 1;
			return;
		}
		WaitFor(tick);   // the first tick that may be run with a guess
		HostStateSave();
		s_kept = s_settled = tick;
	}
	// (from here: s_kept <= s_settled <= tick, and a tick is run with a guess only from the kept game on)
	if (!playing) WaitFor(tick + 1);   // a menu, or loading: nothing is guessed, and what was is put right first
	else {
		// no further ahead of the slowest player's pads than a quarter of a second
		uint32_t most = (uint32_t)s_rate / 4;
		if (tick - std::min(tick, AllHave()) > most) WaitFor(tick - most);
	}
	uint32_t have = std::min(AllHave(), tick + 1);   // every pad of the ticks before this one is here
	if (s_settled < tick && have > s_settled) {
		// ticks that were run with a guess, and their pads have come: back to the kept game and through them again
		double from = Now();
		HostStateRestore();
		s_putBack += Now() - from;
		HostTicksBack(tick - s_kept);
		StreamsRewound();
		s_rewinds++;
		s_deepest = std::max<unsigned long>(s_deepest, tick - s_kept);
		s_keepAt = std::min(have, tick);
		s_settled = have;
		s_replaying = true;
		s_replayTo = tick;
		s_serving = s_kept;
		static double told;
		if (Now() - told > 5) {
			told = Now();
			Log("rollback: %lu rewinds in %u ticks so far, %.1f ticks played again each (the most %lu), %.2f ms to put the game back and %.2f ms to keep it each time it was kept (%lu times)",
			    s_rewinds, tick, (double)s_replayed / s_rewinds, s_deepest, s_putBack * 1000 / s_rewinds, s_keeping * 1000 / std::max(1ul, s_keeps), s_keeps);
		}
		return;
	}
	if (s_settled == tick) {
		if (have > tick) s_settled = tick + 1;   // this tick's pads are all here
		else if (s_kept != tick) {               // the first with a guess since the game was kept
			double from = Now();
			HostStateSave();
			s_keeping += Now() - from;
			s_keeps++;
			s_kept = tick;
			while (!s_asked.empty() && s_asked.front().tick < s_kept) s_asked.pop_front();
		}
	}
	if (!playing) s_kept = s_settled = NONE;   // (every tick is settled: WaitFor, and the rewind above)
	s_serving = tick;
	s_tick = tick + 1;
}
}   // namespace
extern "C" int HostStreamCall(unsigned key, int * result) {
	s_askedKey = key;
	if (!s_rollback || !s_replaying) return 0;
	while (s_askedAt < s_askedBefore.size() && s_askedBefore[s_askedAt].tick < s_serving) s_askedAt++;
	if (s_askedAt < s_askedBefore.size() && s_askedBefore[s_askedAt].tick == s_serving && s_askedBefore[s_askedAt].key == key) {
		*result = s_askedBefore[s_askedAt].result;
		s_asked.push_back(s_askedBefore[s_askedAt++]);
		return 1;
	}
	// the tick went another way this time: the rest of what it asked the first time is no guide
	while (s_askedAt < s_askedBefore.size() && s_askedBefore[s_askedAt].tick == s_serving) s_askedAt++;
	return 0;
}
extern "C" unsigned HostNetServing(void) { return s_serving; }
extern "C" int HostStreamModelled(void) { return s_rollback && s_session && !s_offline; }
extern "C" void HostStreamDone(int result) {
	if (s_rollback && s_kept != NONE) s_asked.push_back({ s_serving, s_askedKey, result });
}
namespace net {
bool Replayed() { return s_rollback && s_replaying; }
unsigned Serving() { return s_serving; }
// (asked after the tick's pads are served: the state then is that of the ticks before s_serving)
bool Settled() { return !s_rollback || s_settled == NONE || s_serving <= s_settled; }
#endif

void Tick(const LogPad & local) {
	if (!s_session || s_ended) return;
	if (!s_started) Barrier();
#ifdef JET2_STATE
	if (s_rollback && !s_offline) {
		RollbackTick(local);
		return;
	}
#endif
	uint32_t tick = s_tick;
	if (Has(s_slot) == tick + s_delay) s_pads[s_slot].push_back(local);
	if (s_offline) {
		for (int s = 0; s < s_players; s++)
			while (Has(s) <= tick) s_pads[s].push_back(LogPad{});
	} else {
		ReceiveAll();
		SendAll();
		double began = Now(), sent = began;
		for (;;) {
			bool all = true;
			for (int s = 0; s < s_players; s++) all &= Has(s) > tick;
			if (all) break;
			WaitSocket(0.002);
			ReceiveAll();
			double now = Now();
			if (now - sent > 0.008) {
				sent = now;
				SendAll();
			}
			if (now - began > 0.25) Waiting(now - began > 1.5 ? "Jet2 - waiting for the other players" : nullptr);
			for (Peer & p : s_peers)
				if (now - p.heard > 12) {
					Log("nothing from player %d for 12 seconds", p.slot + 1);
					End("The connection was lost.");
				}
		}
	}
	s_serving = tick;
	s_tick = tick + 1;
	// what every machine has is not needed again
	for (int s = 0; s < s_players; s++) {
		if (s_pads[s].size() < 4096) continue;
		uint32_t keep = s_serving;
#ifdef JET2_STATE
		if (s_rollback && s_kept != NONE) keep = std::min(keep, s_kept);
#endif
		for (Peer & p : s_peers) keep = std::min(keep, p.has[s]);
		while (s_first[s] + 64 < keep) {
			s_pads[s].pop_front();
			s_first[s]++;
		}
	}
}

void Pad(int port, LogPad & pad) {
	pad = LogPad{};
	if (port < 0 || port >= s_players || !s_started) return;
	uint32_t at = s_serving - s_first[port];
	if (s_serving >= s_first[port] && at < s_pads[port].size()) pad = s_pads[port][at];
#ifdef JET2_STATE
	else if (s_rollback && !s_pads[port].empty()) pad = s_pads[port].back();   // not here yet: the player's last
#endif
}

void Checkpoint(unsigned long tick, unsigned hash) {
	if (!s_session || s_offline || s_ended) return;
	Check c = { (uint32_t)tick, hash };
	s_checks[s_checkCount++ % 64] = c;
	if (s_checkCount % 30 == 0) s_checkSent = c;
	for (Peer & p : s_peers) Compare(p);
}

// A machine that is ahead of the others waits for their pads every tick, and its game stutters: the one ahead runs a
// little slower and the one behind a little faster, until they are together.
double Pace() {
	if (!s_session || s_offline || s_peers.empty()) return 1.0;
	double lead = 0;
	for (Peer & p : s_peers) lead += p.lead;
	lead /= s_peers.size();
	double limit = 0.75 * s_rate / 60;
	return lead > limit ? 0.97 : lead < -limit ? 1.03 : 1.0;
}

// The session is over: the others are told, and the game starts again as it was before it, at the title, with the
// reason to show there.
void End(const char * why) {
	if (s_ended) for (;;) Sleep(1000);
	s_ended = true;
	Log("session over: %s", why ? why : "left");
	if (!s_offline) SendBye();
	if (getenv("JSRF_NET_NORELAUNCH")) {
		HostLogEnded("the network session is over (JSRF_NET_NORELAUNCH)");
		fflush(nullptr);
		TerminateProcess(GetCurrentProcess(), 0);
	}
	wchar_t save[MAX_PATH];
	if (GetEnvironmentVariableW(L"JSRF_SAVE", save, MAX_PATH)) RemoveFolder(save);
	wchar_t old[MAX_PATH];
	bool had = GetEnvironmentVariableW(L"JSRF_NET_OLDSAVE", old, MAX_PATH) != 0;
	SetEnvironmentVariableW(L"JSRF_SAVE", had ? old : nullptr);
	SetEnvironmentVariableW(L"JSRF_NET_OLDSAVE", nullptr);
	SetEnvironmentVariableW(L"JSRF_NET", nullptr);
	SetEnvironmentVariableW(L"JSRF_NET_PEERS", nullptr);
	SetEnvironmentVariableW(L"JSRF_START", L"title");
	SetEnvironmentVariableW(L"JSRF_NET_MESSAGE", why ? Widen(why).c_str() : nullptr);
	Restart();
}

}  // namespace net

// What the title asks of a session (src/JSRF/Menu/PauseSettings.cpp, host/start.cpp)
extern "C" {

// Whether this process plays a session, and how many players it has
int HostNetSession(void) { return net::Session() ? net::Players() : 0; }

// What the last session ended with, to show at the title: once
int HostNetMessage(char * text, int size) {
	static bool taken;
	const char * message = getenv("JSRF_NET_MESSAGE");
	if (taken || !message || !*message) return 0;
	taken = true;
	snprintf(text, size, "%s", message);
	return 1;
}

// The session's player leaves it (the game is back at its title): the game starts again without it
void HostNetLeave(void) {
	if (net::Session()) net::End(nullptr);
}

}
