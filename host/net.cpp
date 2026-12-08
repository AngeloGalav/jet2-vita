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
// Safety: nothing but pads and a few checked numbers is ever read from the network. No file, save, name or text of
// another player's reaches the game. Every packet carries a keyed hash (HMAC-SHA256, the system's own, the key from the
// invitation code), and one without it is dropped before anything in it is looked at; a session's packets are taken
// from its players' addresses alone. Players do learn each other's IP address: that is what peer to peer means.
//
// Finding each other, with no server of ours: the host's game shows a code (its public address, asked of a public STUN
// server, its address on the local network, and the key) and puts it on the clipboard; the host sends it to the others
// (a chat message) and they join with it on their clipboard. That works at once on one network, or when the host's
// port is open, and the host's game asks its router to open it (host/portmap.cpp). Where the router will not, a
// public game still lets players in: the list hands the host each joiner's address (a knock), and both then send to
// each other until one gets through ("hole punching").
//
// The machines are a star: everyone talks to the host, which passes the pads on.
//
// The packets are the same on every system: what Windows does with Winsock, bcrypt and WinHTTP, the others do with
// their own sockets and OpenSSL, to the same bytes.
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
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
#include <signal.h>
#include <pthread.h>
#include <spawn.h>
#include <openssl/bn.h>
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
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
#include "words.h"
#include "portmap.h"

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

// The window's, of the unit that has the window on these systems: its title, whether a key is down, the clipboard's
// text (none: an empty string)
extern "C" BOOL SetWindowTextA(HWND window, const char * text);
extern "C" SHORT GetKeyState(int key);
std::string HostClipboardGet();
void HostClipboardSet(const char * text);
#ifndef WM_KEYDOWN
#define WM_KEYDOWN 0x0100
#define WM_CHAR 0x0102
#endif
#ifndef VK_RETURN
#define VK_RETURN 0x0D
#define VK_CONTROL 0x11
#define VK_ESCAPE 0x1B
#endif
#ifndef FILE_ATTRIBUTE_REPARSE_POINT
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400
#endif
extern char ** environ;   // what a process started from this one is given (Restart)
#endif

namespace {

const uint32_t MAGIC = 0x324E324A;   // "J2N2"
const int PROTOCOL = 4;
const int DEFAULT_PORT = 52277;
const size_t TAG = 8, HEADER = 8, MAX_PACKET = 1200;
const size_t SEALED = 8 + 16;                 // what a sealed packet has besides its header and body: counter, tag
const size_t MAX_BODY = MAX_PACKET - HEADER - SEALED;
enum Type : uint8_t { JOIN = 1, WELCOME, REFUSE, LOBBY, KEEP, START, STARTED, PUNCH, READY, INPUT, BYE, STATE, STATES, CHAT, TYPES };
enum Refusal : uint8_t { REFUSE_VERSION = 1, REFUSE_FILES, REFUSE_FULL };

SOCKET s_socket = INVALID_SOCKET;
#ifdef _WIN32
BCRYPT_ALG_HANDLE s_hmac;
#endif
uint8_t s_secret[8];    // of the invitation code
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

// The hashes, the random numbers, the exchange and the seal are the system's: Windows' own (bcrypt), OpenSSL's
// (libcrypto) on the others. Each is one function here with a body for either, and both give the same bytes.

// SHA-256 of a and then b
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

// Random bytes, the system's
bool Random(void * out, size_t size) {
#ifdef _WIN32
	return BCryptGenRandom(nullptr, (PUCHAR)out, (ULONG)size, BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
#else
	return RAND_bytes((unsigned char *)out, (int)size) == 1;
#endif
}

void SetSecret(const uint8_t secret[8]) {
	memcpy(s_secret, secret, 8);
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

// ---- a link: the packets between the host and one joiner, sealed ---------------------------------------------------------
// The invitation code only opens the door: JOIN and WELCOME are signed with its key, and carry each side's public key
// of an elliptic-curve exchange (ECDH, P-256) made for this one game. What the two then say to each other is sealed
// with a key that only they have (AES-256-GCM: unreadable, and unchangeable, by anyone else, the other players
// included), each packet numbered so that one sent again is dropped. All of it is the system's own (bcrypt, or
// OpenSSL).
#ifdef _WIN32
typedef BCRYPT_KEY_HANDLE PairKey, SealKey;
BCRYPT_ALG_HANDLE s_ecdh, s_aes;
void FreeSealKey(SealKey key) { BCryptDestroyKey(key); }
#else
typedef EVP_PKEY * PairKey;
typedef EVP_CIPHER_CTX * SealKey;
void FreeSealKey(SealKey key) { EVP_CIPHER_CTX_free(key); }
#endif
struct Link {
	sockaddr_in address = {};
	SealKey key = nullptr;
	bool toHost = false;                 // this end is the joiner's
	uint64_t sent = 0, highest = 0, seen = 0;   // the last number sent; the highest received, and which of the 64 before it
};
std::vector<Link> s_links;
PairKey s_ownPair;
uint8_t s_ownPublic[64];                 // the point's two coordinates, 32 bytes each, the highest first
unsigned s_rejected;                     // sealed packets that did not open (a test reads it in the log)

bool Sealed(Type type) {
	return !net::Session() && (type == LOBBY || type == KEEP || type == STATE || type == STATES || type == CHAT || type == BYE);
}

Link * LinkOf(const sockaddr_in & address) {
	for (Link & l : s_links)
		if (SameAddress(l.address, address)) return &l;
	return nullptr;
}

void DropLink(const sockaddr_in & address) {
	for (size_t i = 0; i < s_links.size(); i++) {
		if (!SameAddress(s_links[i].address, address)) continue;
		if (s_links[i].key) FreeSealKey(s_links[i].key);
		s_links.erase(s_links.begin() + i);
		return;
	}
}

void DropLinks() {
	for (Link & l : s_links)
		if (l.key) FreeSealKey(l.key);
	s_links.clear();
}

// A new pair of keys for this game: the public one goes in JOIN or WELCOME
bool MakeOwnPair() {
#ifdef _WIN32
	if (!s_ecdh && BCryptOpenAlgorithmProvider(&s_ecdh, BCRYPT_ECDH_P256_ALGORITHM, nullptr, 0) < 0) return false;
	if (s_ownPair) BCryptDestroyKey(s_ownPair);
	s_ownPair = nullptr;
	if (BCryptGenerateKeyPair(s_ecdh, &s_ownPair, 256, 0) < 0 || BCryptFinalizeKeyPair(s_ownPair, 0) < 0) return false;
	uint8_t blob[sizeof(BCRYPT_ECCKEY_BLOB) + 64];
	ULONG size = 0;
	if (BCryptExportKey(s_ownPair, nullptr, BCRYPT_ECCPUBLIC_BLOB, blob, sizeof blob, &size, 0) < 0 || size != sizeof blob) return false;
	memcpy(s_ownPublic, blob + sizeof(BCRYPT_ECCKEY_BLOB), 64);
	return true;
#else
	if (s_ownPair) EVP_PKEY_free(s_ownPair);
	s_ownPair = EVP_EC_gen("P-256");
	if (!s_ownPair) return false;
	BIGNUM * x = nullptr, * y = nullptr;
	bool ok = EVP_PKEY_get_bn_param(s_ownPair, OSSL_PKEY_PARAM_EC_PUB_X, &x) > 0 &&
	          EVP_PKEY_get_bn_param(s_ownPair, OSSL_PKEY_PARAM_EC_PUB_Y, &y) > 0 &&
	          BN_bn2binpad(x, s_ownPublic, 32) == 32 && BN_bn2binpad(y, s_ownPublic + 32, 32) == 32;
	BN_free(x);
	BN_free(y);
	return ok;
#endif
}

// What the exchange gives this machine's pair and the other end's public key (either system refuses one that is not a
// point of the curve): the SHA-256 of the secret the two have in common, which is the first coordinate of a point,
// its highest byte first.
bool Exchange(const uint8_t theirs[64], uint8_t shared[32]) {
#ifdef _WIN32
	uint8_t blob[sizeof(BCRYPT_ECCKEY_BLOB) + 64];
	BCRYPT_ECCKEY_BLOB head = { BCRYPT_ECDH_PUBLIC_P256_MAGIC, 32 };
	memcpy(blob, &head, sizeof head);
	memcpy(blob + sizeof head, theirs, 64);
	BCRYPT_KEY_HANDLE peer = nullptr;
	if (BCryptImportKeyPair(s_ecdh, nullptr, BCRYPT_ECCPUBLIC_BLOB, &peer, blob, sizeof blob, 0) < 0) return false;
	BCRYPT_SECRET_HANDLE secret = nullptr;
	ULONG size = 0;
	bool ok = BCryptSecretAgreement(s_ownPair, peer, &secret, 0) >= 0;
	if (ok) {
		BCryptBuffer hash = { (ULONG)sizeof BCRYPT_SHA256_ALGORITHM, KDF_HASH_ALGORITHM, (PVOID)BCRYPT_SHA256_ALGORITHM };
		BCryptBufferDesc parameters = { BCRYPTBUFFER_VERSION, 1, &hash };
		ok = BCryptDeriveKey(secret, BCRYPT_KDF_HASH, &parameters, shared, 32, &size, 0) >= 0 && size == 32;
		BCryptDestroySecret(secret);
	}
	BCryptDestroyKey(peer);
	return ok;
#else
	// the public key as OpenSSL takes one: a 4, and the two coordinates
	uint8_t point[65] = { 4 };
	memcpy(point + 1, theirs, 64);
	char curve[] = "P-256";
	OSSL_PARAM parameters[] = {
		OSSL_PARAM_construct_utf8_string(OSSL_PKEY_PARAM_GROUP_NAME, curve, 0),
		OSSL_PARAM_construct_octet_string(OSSL_PKEY_PARAM_PUB_KEY, point, sizeof point),
		OSSL_PARAM_construct_end(),
	};
	EVP_PKEY * peer = nullptr;
	EVP_PKEY_CTX * import = EVP_PKEY_CTX_new_from_name(nullptr, "EC", nullptr);
	bool ok = import && EVP_PKEY_fromdata_init(import) > 0 && EVP_PKEY_fromdata(import, &peer, EVP_PKEY_PUBLIC_KEY, parameters) > 0;
	EVP_PKEY_CTX_free(import);
	uint8_t secret[32];
	size_t size = sizeof secret;
	EVP_PKEY_CTX * agreement = ok ? EVP_PKEY_CTX_new_from_pkey(nullptr, s_ownPair, nullptr) : nullptr;
	ok = agreement && EVP_PKEY_derive_init(agreement) > 0 && EVP_PKEY_derive_set_peer_ex(agreement, peer, 1) > 0 &&
	     EVP_PKEY_derive(agreement, secret, &size) > 0 && size == 32;
	EVP_PKEY_CTX_free(agreement);
	EVP_PKEY_free(peer);
	if (ok) Sha256(secret, 32, nullptr, 0, shared);
	return ok;
#endif
}

// The key a link's packets are sealed with (AES-256-GCM), from its 32 bytes; null if there is none to be had
SealKey NewSealKey(const uint8_t key[32]) {
#ifdef _WIN32
	if (!s_aes) {
		if (BCryptOpenAlgorithmProvider(&s_aes, BCRYPT_AES_ALGORITHM, nullptr, 0) < 0) return nullptr;
		BCryptSetProperty(s_aes, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM, sizeof BCRYPT_CHAIN_MODE_GCM, 0);
	}
	SealKey made = nullptr;
	if (BCryptGenerateSymmetricKey(s_aes, &made, nullptr, 0, (PUCHAR)key, 32, 0) < 0) return nullptr;
	return made;
#else
	SealKey made = EVP_CIPHER_CTX_new();
	if (made && EVP_CipherInit_ex(made, EVP_aes_256_gcm(), nullptr, key, nullptr, 1) > 0) return made;
	EVP_CIPHER_CTX_free(made);
	return nullptr;
#endif
}

// Seals (or opens) size bytes from one place to another with the key and a nonce of twelve bytes; what is at also is
// signed with them and not sealed. The tag is sixteen bytes: written when sealing, checked when opening, and nothing
// opens whose tag is not the one its bytes, the signed ones and the nonce give.
bool Gcm(SealKey key, bool seal, const uint8_t nonce[12], const uint8_t * also, size_t alsoSize, const uint8_t * from, size_t size,
         uint8_t * to, uint8_t * tag) {
#ifdef _WIN32
	BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
	BCRYPT_INIT_AUTH_MODE_INFO(info);
	info.pbNonce = (PUCHAR)nonce;
	info.cbNonce = 12;
	info.pbAuthData = (PUCHAR)also;
	info.cbAuthData = (ULONG)alsoSize;
	info.pbTag = tag;
	info.cbTag = 16;
	ULONG done = 0;
	if (seal) return BCryptEncrypt(key, (PUCHAR)from, (ULONG)size, &info, nullptr, 0, to, (ULONG)size, &done, 0) >= 0;
	return BCryptDecrypt(key, (PUCHAR)from, (ULONG)size, &info, nullptr, 0, to, (ULONG)size, &done, 0) >= 0;
#else
	int done = 0;
	uint8_t rest[16];
	if (EVP_CipherInit_ex(key, nullptr, nullptr, nullptr, nonce, seal) <= 0) return false;
	if (!seal && EVP_CIPHER_CTX_ctrl(key, EVP_CTRL_GCM_SET_TAG, 16, tag) <= 0) return false;
	if (EVP_CipherUpdate(key, nullptr, &done, also, (int)alsoSize) <= 0) return false;
	if (size && EVP_CipherUpdate(key, to, &done, from, (int)size) <= 0) return false;
	if (EVP_CipherFinal_ex(key, rest, &done) <= 0) return false;   // opening: the tag is checked here
	return !seal || EVP_CIPHER_CTX_ctrl(key, EVP_CTRL_GCM_GET_TAG, 16, tag) > 0;
#endif
}

// The link to the other end, from its public key. The key is of the exchange's secret, the code's key and both public
// keys: the joiner's first.
bool MakeLink(const sockaddr_in & address, const uint8_t theirs[64], bool toHost) {
	if (!s_ownPair) return false;
	uint8_t shared[32];
	if (!Exchange(theirs, shared)) return false;
	uint8_t mix[32 + 64 + 64], key[32];
	memcpy(mix, s_key, 32);
	memcpy(mix + 32, toHost ? s_ownPublic : theirs, 64);
	memcpy(mix + 96, toHost ? theirs : s_ownPublic, 64);
	Sha256(shared, 32, mix, sizeof mix, key);
	Link link;
	link.address = address;
	link.toHost = toHost;
	link.key = NewSealKey(key);
	if (!link.key) return false;
	DropLink(address);
	s_links.push_back(link);
	return true;
}

// Seals body after the header at packet (the header is signed with it): the counter, the sealed body, the tag.
// Opens the same in place. The size of the whole packet, or 0.
size_t Seal(Link & l, uint8_t * packet, const uint8_t * body, size_t size) {
	uint64_t counter = ++l.sent;
	uint8_t nonce[12] = { (uint8_t)(l.toHost ? 1 : 0) };
	memcpy(nonce + 4, &counter, 8);
	memcpy(packet + HEADER, &counter, 8);
	uint8_t none = 0;
	if (!Gcm(l.key, true, nonce, packet, HEADER + 8, size ? body : &none, size, packet + HEADER + 8, packet + HEADER + 8 + size))
		return 0;
	return HEADER + SEALED + size;
}

bool Open(Link & l, uint8_t * packet, size_t size, size_t & bodySize) {
	if (size < HEADER + SEALED) return false;
	uint64_t counter;
	memcpy(&counter, packet + HEADER, 8);
	// a number already taken, or older than the 64 before the highest: sent again by someone, or very late
	if (counter == 0) return false;
	if (counter <= l.highest) {
		uint64_t back = l.highest - counter;
		if (back >= 64 || (l.seen >> back & 1)) return false;
	}
	uint8_t nonce[12] = { (uint8_t)(l.toHost ? 0 : 1) };   // the other end's direction
	memcpy(nonce + 4, &counter, 8);
	bodySize = size - HEADER - SEALED;
	uint8_t plain[MAX_PACKET];
	if (!Gcm(l.key, false, nonce, packet, HEADER + 8, packet + HEADER + 8, bodySize, plain, packet + size - 16)) return false;
	memcpy(packet + HEADER, plain, bodySize);
	if (counter > l.highest) {
		uint64_t forward = counter - l.highest;
		l.seen = forward >= 64 ? 1 : (l.seen << forward) | 1;
		l.highest = counter;
	} else {
		l.seen |= 1ull << (l.highest - counter);
	}
	return true;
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
	if (Sealed(type)) {
		Link * link = LinkOf(to);
		size_t sealed = link ? Seal(*link, packet, body.data, body.size) : 0;
		if (sealed) sendto(s_socket, (const char *)packet, (int)sealed, 0, (const sockaddr *)&to, sizeof to);
		return;
	}
	memcpy(packet + HEADER, body.data, body.size);
	size_t size = HEADER + body.size;
	if (!Tag(packet, size, packet + size)) return;
	sendto(s_socket, (const char *)packet, (int)(size + TAG), 0, (const sockaddr *)&to, sizeof to);
}

bool StunAnswer(const uint8_t * data, int size, const sockaddr_in & from);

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
		p.size = (int)recvfrom(s_socket, (char *)p.data, (int)sizeof p.data, 0, (sockaddr *)&p.from, &fromSize);
		if (p.size != SOCKET_ERROR) return true;
		int error = WSAGetLastError();
		if (error == WSAECONNRESET || error == WSAEMSGSIZE) continue;   // a port that was closed; a packet too long
#ifndef _WIN32
		if (error == EINTR) continue;   // a signal came first
#endif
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
		if (StunAnswer(p.data, p.size, p.from)) continue;
		if (p.size < (int)(HEADER + TAG) || p.size > (int)MAX_PACKET || memcmp(p.data, &MAGIC, 4)) continue;
		if (p.data[6] != PROTOCOL || p.data[4] == 0 || p.data[4] >= TYPES) continue;
		p.type = (Type)p.data[4];
		p.slot = p.data[5];
		if (Sealed(p.type)) {
			Link * link = LinkOf(p.from);
			size_t bodySize = 0;
			if (!link) continue;
			if (!Open(*link, p.data, (size_t)p.size, bodySize)) {
				if (++s_rejected == 1 || s_rejected % 25 == 0) Log("%u sealed packets did not open and were dropped", s_rejected);
				continue;
			}
			p.body = Reader{ p.data + HEADER, bodySize };
			return true;
		}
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
	BOOL broadcast = TRUE;   // a joiner asks its own network for the host (JoinCode)
	setsockopt(s_socket, SOL_SOCKET, SO_BROADCAST, (const char *)&broadcast, sizeof broadcast);
	int size = 1 << 18;
	setsockopt(s_socket, SOL_SOCKET, SO_RCVBUF, (const char *)&size, sizeof size);
	return true;
}

void CloseSocket() {
	PortMapClose(false);   // the host's port in its router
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
	char path[4096] = "";
	GetModuleFileNameA(nullptr, path, sizeof path);
	for (char * c = path; *c; c++)
		if (*c == '\\') *c = '/';
	return path;
}
#endif

uint32_t BuildHash() {
	static uint32_t hash;
	if (hash) return hash;
	hash = Fnv(2166136261u, JET2_VERSION, sizeof JET2_VERSION);
	// The version is what players who roam must share: each sends where it is, so a player on Windows and one on
	// another system, whose programs are not the same bytes, play together. The program's bytes count only where the
	// games run in step (a test's versus session), which two different programs do not.
	if (!getenv("JSRF_NET_VERSUS")) return hash ? hash : 1;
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
	PortMapClose(true);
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
int s_freeLook = 1, s_far = 5000, s_objects = 500, s_visibility = 1, s_language = 1;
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

// JSRF_NET="slot,players,rate,delay,port,freelook,far,objects,visibility,language,secret" and JSRF_NET_PEERS=
// "ip:port,..." (the host's: the other players in the order of their ports; another's: the host). Without peers the
// session is played alone, the other pads untouched: a test of the game doing the same twice.
void Boot() {
	static bool done;
	if (done) return;
	done = true;
	const char * value = getenv("JSRF_NET");
	if (!value || !*value) return;
	char secret[32] = "";
	int n = sscanf(value, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%16[0-9a-fA-F]", &s_slot, &s_players, &s_rate, &s_delay, &s_port,
	               &s_freeLook, &s_far, &s_objects, &s_visibility, &s_language, secret);
	if (n < 11 || s_players < 2 || s_players > 4 || s_slot < 0 || s_slot >= s_players || s_delay < 1 || s_delay > 240 ||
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
	g_options.authentic = false;
	g_options.logic = s_rate;
	g_options.freeLook = s_freeLook != 0;
	g_options.drawDistance = s_far;
	g_options.objectDistance = s_objects;
	g_options.visibilityList = s_visibility != 0;
	g_options.language = s_language;
}

void Tick(const LogPad & local) {
	if (!s_session || s_ended) return;
	if (!s_started) Barrier();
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

#ifndef _WIN32
// ---- HTTP, where there is no WinHTTP -----------------------------------------------------------------------------------
// One request and its answer, over a connection of its own that the server is asked to close after it: what the list
// of public games and the router (host/portmap.cpp) are asked with. An https address is spoken to over TLS (OpenSSL's
// libssl), the server's certificate checked against the system's authorities and its name. No proxy is used and a
// redirection is not followed: the status is the answer's own.
namespace {

struct Stream {
	int s = -1;
	SSL * ssl = nullptr;
	ULONGLONG until = 0;      // when the request is given up, however far it is
	int step = 0;             // the longest any one wait is, in milliseconds
};

// Until the socket can be read (or written): false when it could not in time
bool StreamWait(Stream & m, short events) {
	for (;;) {
		ULONGLONG now = GetTickCount64();
		if (now >= m.until) return false;
		pollfd waited = { m.s, events, 0 };
		int ready = poll(&waited, 1, (int)std::min<ULONGLONG>((ULONGLONG)m.step, m.until - now));
		if (ready < 0 && errno == EINTR) continue;
		return ready > 0;
	}
}

// A step of TLS that is not done yet waits for what it needs; false: it failed, or the other end closed
bool StreamAgain(Stream & m, int result) {
	int error = SSL_get_error(m.ssl, result);
	return error == SSL_ERROR_WANT_READ ? StreamWait(m, POLLIN) : error == SSL_ERROR_WANT_WRITE ? StreamWait(m, POLLOUT) : false;
}

// Up to size bytes; 0 when the server has closed, or nothing more came in time
int StreamRead(Stream & m, char * buffer, int size) {
	for (;;) {
		if (m.ssl) {
			int got = SSL_read(m.ssl, buffer, size);
			if (got > 0) return got;
			if (!StreamAgain(m, got)) return 0;
		} else {
			ssize_t got = recv(m.s, buffer, (size_t)size, 0);
			if (got > 0) return (int)got;
			if (got == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) return 0;
			if (!StreamWait(m, POLLIN)) return 0;
		}
	}
}

bool StreamWrite(Stream & m, const char * data, size_t size) {
	while (size) {
		ssize_t sent;
		if (m.ssl) {
			sent = SSL_write(m.ssl, data, (int)size);
			if (sent <= 0) {
				if (!StreamAgain(m, (int)sent)) return false;
				continue;
			}
		} else {
			sent = send(m.s, data, size, 0);
			if (sent < 0) {
				if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) return false;
				if (!StreamWait(m, POLLOUT)) return false;
				continue;
			}
		}
		data += sent;
		size -= (size_t)sent;
	}
	return true;
}

// A connection to the first of the name's addresses that takes one
bool StreamConnect(Stream & m, const std::string & host, int port) {
	addrinfo hints = {}, * found = nullptr;
	hints.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found)) return false;
	for (addrinfo * a = found; a; a = a->ai_next) {
		m.s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
		if (m.s < 0) continue;
		fcntl(m.s, F_SETFD, FD_CLOEXEC);
		fcntl(m.s, F_SETFL, fcntl(m.s, F_GETFL) | O_NONBLOCK);
		int error = 0;
		socklen_t size = sizeof error;
		if (!connect(m.s, a->ai_addr, a->ai_addrlen) ||
		    (errno == EINPROGRESS && StreamWait(m, POLLOUT) && !getsockopt(m.s, SOL_SOCKET, SO_ERROR, &error, &size) && !error))
			break;
		close(m.s);
		m.s = -1;
	}
	freeaddrinfo(found);
	return m.s >= 0;
}

// Writing to a connection the other end has closed is a signal (SIGPIPE) that ends the program unless something
// takes it. For as long as one of these lives its thread takes none, and one that came meanwhile is taken off
// before the thread is as it was.
struct NoPipeSignal {
	sigset_t pipe, before;
	NoPipeSignal() {
		sigemptyset(&pipe);
		sigaddset(&pipe, SIGPIPE);
		pthread_sigmask(SIG_BLOCK, &pipe, &before);
	}
	~NoPipeSignal() {
		sigset_t waiting;
		int taken;
		if (!sigismember(&before, SIGPIPE) && !sigpending(&waiting) && sigismember(&waiting, SIGPIPE)) sigwait(&pipe, &taken);
		pthread_sigmask(SIG_SETMASK, &before, nullptr);
	}
};

}  // namespace

// The request of the address (http://host:port/path, or https), with its method, any more header lines (each ended
// "\r\n") and a body if there is one. False if no answer came; else the answer's status, and its body up to about
// `most` bytes, whatever of it came in time.
bool HostHttp(const std::string & url, const char * method, const std::string & headers, const std::string & body, int milliseconds,
              size_t most, int & status, std::string & answer) {
	const size_t none = std::string::npos;
	bool secure = !strncasecmp(url.c_str(), "https://", 8);
	if (!secure && strncasecmp(url.c_str(), "http://", 7)) return false;
	size_t at = secure ? 8 : 7, end = url.find_first_of("/?#", at);
	std::string authority = url.substr(at, end == none ? none : end - at), path = end == none ? "" : url.substr(end);
	path = path.substr(0, path.find('#'));
	if (path.empty() || path[0] != '/') path = "/" + path;
	if (authority.rfind('@') != none) authority.erase(0, authority.rfind('@') + 1);
	std::string host = authority;
	int port = secure ? 443 : 80;
	size_t colon = authority.rfind(':');
	if (colon != none && authority.find(']', colon) == none) {
		port = atoi(authority.c_str() + colon + 1);
		host = authority.substr(0, colon);
	}
	if (host.size() > 2 && host[0] == '[' && host.back() == ']') host = host.substr(1, host.size() - 2);   // an IPv6 address
	if (host.empty() || port <= 0 || port > 65535) return false;

	NoPipeSignal quiet;
	Stream m;
	m.step = milliseconds;
	m.until = GetTickCount64() + 4 * (ULONGLONG)milliseconds;
	SSL_CTX * context = nullptr;
	bool ok = StreamConnect(m, host, port);
	if (ok && secure) {
		context = SSL_CTX_new(TLS_client_method());
		ok = context && SSL_CTX_set_default_verify_paths(context) == 1 && SSL_CTX_set_min_proto_version(context, TLS1_2_VERSION) == 1;
		if (ok) {
			SSL_CTX_set_verify(context, SSL_VERIFY_PEER, nullptr);
			m.ssl = SSL_new(context);
		}
		ok = ok && m.ssl && SSL_set_fd(m.ssl, m.s) == 1 && SSL_set_tlsext_host_name(m.ssl, host.c_str()) == 1 &&
		     SSL_set1_host(m.ssl, host.c_str()) == 1;
		while (ok) {
			int result = SSL_connect(m.ssl);
			if (result == 1) break;
			ok = StreamAgain(m, result);
		}
	}
	if (ok) {
		std::string request = std::string(method) + " " + path + " HTTP/1.1\r\nHost: " + authority +
		                      "\r\nUser-Agent: Jet2\r\nConnection: close\r\n";
		if (!body.empty() || strcmp(method, "GET")) request += "Content-Length: " + std::to_string(body.size()) + "\r\n";
		request += headers + "\r\n" + body;
		ok = StreamWrite(m, request.data(), request.size());
	}
	// the status line and the header lines, to the empty line after them (and again past a "100 Continue")
	std::string raw;
	char buffer[4096];
	size_t head = none;
	status = 0;
	while (ok) {
		while (ok && (head = raw.find("\r\n\r\n")) == none) {
			int got = raw.size() > 65536 ? 0 : StreamRead(m, buffer, sizeof buffer);
			if (got <= 0) ok = false;
			else raw.append(buffer, (size_t)got);
		}
		if (ok && sscanf(raw.c_str(), "HTTP/%*d.%*d %d", &status) != 1) ok = false;
		if (!ok || status != 100) break;
		raw.erase(0, head + 4);
	}
	if (ok) {
		// the body: as long as the server said, or in pieces each after its length (in hexadecimal, one of none the
		// last), or all there is until the server closes
		std::string lines = raw.substr(0, head + 2);
		for (char & c : lines) c = (char)tolower((unsigned char)c);
		size_t line = lines.find("\ncontent-length:");
		long long length = line == none ? -1 : atoll(lines.c_str() + line + 16);
		line = lines.find("\ntransfer-encoding:");
		bool pieces = line != none && lines.substr(line + 1, lines.find('\r', line) - line - 1).find("chunked") != none;
		raw.erase(0, head + 4);
		answer.clear();
		size_t piece = 0;   // where in raw the next piece's length is
		for (bool done = false;;) {
			if (pieces) {
				for (size_t after; !done && (after = raw.find("\r\n", piece)) != none;) {
					size_t size = strtoul(raw.c_str() + piece, nullptr, 16);
					if (!size || size > (1u << 24)) done = true;
					else if (raw.size() < after + 2 + size + 2) break;
					else {
						answer.append(raw, after + 2, size);
						piece = after + 2 + size + 2;
					}
				}
				if (raw.size() - piece > most + 65536) done = true;
			} else {
				answer += raw;
				raw.clear();
				if (length >= 0 && answer.size() >= (size_t)length) {
					answer.resize((size_t)length);
					done = true;
				}
			}
			if (done || answer.size() >= most) break;
			int got = StreamRead(m, buffer, sizeof buffer);
			if (got <= 0) break;
			raw.append(buffer, (size_t)got);
		}
	}
	if (m.ssl) SSL_free(m.ssl);
	if (context) SSL_CTX_free(context);
	if (m.s >= 0) close(m.s);
	return ok;
}
#endif

// ---- the lobby --------------------------------------------------------------------------------------------------------
// In the game as it is played alone, from the title's Multiplayer: hosting or joining, until the host starts the game
// and every machine starts itself again as a session.
namespace {

enum Lobby { CLOSED, HOSTING, JOINING, JOINED, STARTING, FAILED };
const int ROAMERS = 8;   // the players of one game, its host among them

// What one game tells the others of its player (src/JSRF/Player/NetGhost.cpp has the same)
struct NetGhostState {
	int   place;       // chapter * 1000 + mission; -1: not in play
	int   character;
	float position[3];
	int   angles[3];
	float root[3];              // the pose: where the first bone is, and how each bone is turned (0x10000 a turn)
	int   bones;
	short rotation[48][3];
};
Lobby s_lobby;
std::string s_failure;

struct Member {
	sockaddr_in address;
	double heard, roundTrip;
	int rate;
	bool started;
	uint8_t pub[64];        // its public key: the same joiner asking again has the same
	double second;          // the second its packets are being counted in, and how many so far
	int packets;
	double chatted;         // when it last said something
	int id;                 // 1 to 255, its own for as long as it is here
	NetGhostState state;    // its player, as it last said
	double stated;          // when
};
std::vector<Member> s_members;              // the host's: who joined, in the order of their ports
std::vector<sockaddr_in> s_candidates;      // the joiner's: where the host may be; the host's: where joiners may be
double s_candidatesUntil;
sockaddr_in s_hostAddress;                  // the joiner's: where the host answered from

void AddCandidate(const sockaddr_in & a) {
	for (auto & c : s_candidates)
		if (SameAddress(c, a)) return;
	if (s_candidates.size() < 16) s_candidates.push_back(a);
}
int s_joinedSlot, s_joinedPlayers;
bool s_followed;                            // the joiner's: its game has begun where the host is
double s_lobbySent, s_lobbyHeard, s_lobbyBegan, s_startAt;

// -- addresses: this machine's on its network, and the public one a STUN server sees --
sockaddr_in s_lan, s_public;
bool s_publicKnown;
int s_mappedPort;                // the host's: the port its router sends on to it (host/portmap.cpp), its public one then
struct StunServer { const char * name; int port; sockaddr_in address; volatile LONG resolved; };
StunServer s_stun[] = { { "stun.l.google.com", 19302 }, { "stun.cloudflare.com", 3478 } };
uint8_t s_stunId[12];
double s_stunSent;
int s_stunTries;

DWORD WINAPI ResolveStun(void *) {
	for (StunServer & s : s_stun) {
		if (s.resolved) continue;
		addrinfo hints = {}, * found = nullptr;
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_DGRAM;
		if (!getaddrinfo(s.name, std::to_string(s.port).c_str(), &hints, &found) && found) {
			memcpy(&s.address, found->ai_addr, sizeof s.address);
			freeaddrinfo(found);
			InterlockedExchange(&s.resolved, 1);
		}
	}
	return 0;
}

void FindAddresses() {
	s_publicKnown = false;
	s_public = {};
	s_mappedPort = 0;
	s_stunTries = 0;
	s_stunSent = 0;
	Random(s_stunId, sizeof s_stunId);
	// the address the machine would send from: a UDP socket "connected" to an address outside sends nothing
	s_lan = Address(htonl(INADDR_LOOPBACK), htons((u_short)LocalPort()));
	SOCKET probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (probe != INVALID_SOCKET) {
		sockaddr_in outside = Address(htonl(0x08080808), htons(53)), mine = {};
		socklen_t size = sizeof mine;
		if (!connect(probe, (sockaddr *)&outside, sizeof outside) && !getsockname(probe, (sockaddr *)&mine, &size) &&
		    mine.sin_addr.s_addr)
			s_lan.sin_addr = mine.sin_addr;
		closesocket(probe);
	}
	if (getenv("JSRF_NET_NOSTUN")) return;
	if (HANDLE thread = CreateThread(nullptr, 0, ResolveStun, nullptr, 0, nullptr)) CloseHandle(thread);
}

void AskStun() {
	if (s_publicKnown || s_stunTries >= 8 || Now() - s_stunSent < 0.5 || getenv("JSRF_NET_NOSTUN")) return;
	bool any = false;
	for (StunServer & s : s_stun) {
		if (!s.resolved) continue;
		uint8_t request[20] = { 0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42 };   // a binding request, no attributes, the magic cookie
		memcpy(request + 8, s_stunId, 12);
		sendto(s_socket, (const char *)request, sizeof request, 0, (const sockaddr *)&s.address, sizeof s.address);
		any = true;
	}
	if (any) {
		s_stunSent = Now();
		s_stunTries++;
	}
}

// A STUN server's answer to our request: this machine's address as the internet sees it (RFC 5389)
bool StunAnswer(const uint8_t * data, int size, const sockaddr_in & from) {
	static const uint8_t cookie[4] = { 0x21, 0x12, 0xA4, 0x42 };
	if (size < 20 || data[0] != 1 || data[1] != 1 || memcmp(data + 4, cookie, 4)) return false;
	if (memcmp(data + 8, s_stunId, 12)) return true;
	bool ours = false;
	for (StunServer & s : s_stun) ours |= s.resolved && SameAddress(s.address, from);
	if (!ours) return true;
	int length = data[2] << 8 | data[3];
	if (length > size - 20) return true;
	for (int at = 20; at + 4 <= 20 + length;) {
		int type = data[at] << 8 | data[at + 1], n = data[at + 2] << 8 | data[at + 3];
		if (at + 4 + n > 20 + length) break;
		if ((type == 0x0020 || type == 0x0001) && n >= 8 && data[at + 5] == 1) {
			uint8_t port[2] = { data[at + 6], data[at + 7] }, ip[4];
			memcpy(ip, data + at + 8, 4);
			if (type == 0x0020) {
				port[0] ^= cookie[0], port[1] ^= cookie[1];
				for (int i = 0; i < 4; i++) ip[i] ^= cookie[i];
			}
			memcpy(&s_public.sin_addr, ip, 4);
			memcpy(&s_public.sin_port, port, 2);
			if (s_mappedPort) s_public.sin_port = htons((u_short)s_mappedPort);
			s_public.sin_family = AF_INET;
			if (!s_publicKnown) Log("public address %s", Text(s_public).c_str());
			s_publicKnown = true;
			if (type == 0x0020) break;
		}
		at += 4 + ((n + 3) & ~3);
	}
	return true;
}

// -- codes: letters and digits that are not mistaken for each other, in groups of five --
const char ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

std::string Encode(const std::vector<uint8_t> & bytes) {
	std::string out;
	uint32_t bits = 0;
	int count = 0;
	for (uint8_t b : bytes) {
		bits = bits << 8 | b;
		count += 8;
		while (count >= 5) {
			out += ALPHABET[bits >> (count - 5) & 31];
			count -= 5;
		}
	}
	if (count) out += ALPHABET[bits << (5 - count) & 31];
	std::string grouped;
	for (size_t i = 0; i < out.size(); i++) {
		if (i && i % 5 == 0) grouped += '-';
		grouped += out[i];
	}
	return grouped;
}

bool Decode(const std::string & text, size_t size, std::vector<uint8_t> & bytes) {
	bytes.clear();
	uint32_t bits = 0;
	int count = 0;
	for (char c : text) {
		if (c == '-' || c == ' ' || c == '\r' || c == '\n' || c == '\t') continue;
		if (c >= 'a' && c <= 'z') c -= 32;
		const char * at = c ? strchr(ALPHABET, c) : nullptr;
		if (!at) return false;
		bits = bits << 5 | (uint32_t)(at - ALPHABET);
		count += 5;
		if (count >= 8) {
			bytes.push_back((uint8_t)(bits >> (count - 8)));
			count -= 8;
		}
		if (bytes.size() > size) return false;
	}
	return bytes.size() == size;
}

uint8_t Sum(const std::vector<uint8_t> & bytes, size_t n) {
	uint32_t hash = Fnv(2166136261u, bytes.data(), n);
	return (uint8_t)(hash ^ hash >> 8 ^ hash >> 16 ^ hash >> 24);
}

// An invitation: 'I', the host's public and local addresses, the secret, a check byte. A reply: 'R', the joiner's two
// addresses, a check byte.
const size_t INVITATION = 1 + 12 + 8 + 1, REPLY = 1 + 12 + 1;

void PutAddresses(std::vector<uint8_t> & b) {
	auto put = [&b](const sockaddr_in & a) {
		const uint8_t * ip = (const uint8_t *)&a.sin_addr, * port = (const uint8_t *)&a.sin_port;
		b.insert(b.end(), ip, ip + 4);
		b.insert(b.end(), port, port + 2);
	};
	put(s_public);
	put(s_lan);
}

void GetAddresses(const std::vector<uint8_t> & b, std::vector<sockaddr_in> & out) {
	for (int i = 0; i < 2; i++) {
		sockaddr_in a = {};
		a.sin_family = AF_INET;
		memcpy(&a.sin_addr, &b[1 + 6 * i], 4);
		memcpy(&a.sin_port, &b[1 + 6 * i + 4], 2);
		if (!a.sin_addr.s_addr || !a.sin_port) continue;
		bool known = false;
		for (auto & c : out) known |= SameAddress(c, a);
		if (!known && out.size() < 16) out.push_back(a);
	}
}

std::string InvitationCode() {
	std::vector<uint8_t> b = { 'I' };
	PutAddresses(b);
	b.insert(b.end(), s_secret, s_secret + 8);
	b.push_back(Sum(b, b.size()));
	return Encode(b);
}

std::string ReplyCode() {
	std::vector<uint8_t> b = { 'R' };
	PutAddresses(b);
	b.push_back(Sum(b, b.size()));
	return Encode(b);
}

std::string GetClipboard();
void SetClipboard(const std::string & text) {
	if (getenv("JSRF_NET_CODEFILE")) {   // a test's clipboard
		if (FILE * f = fopen(getenv("JSRF_NET_CODEFILE"), "w")) {
			fputs(text.c_str(), f);
			fclose(f);
		}
		return;
	}
#ifdef _WIN32
	if (!OpenClipboard(g_window)) return;
	EmptyClipboard();
	if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1)) {
		memcpy(GlobalLock(memory), text.c_str(), text.size() + 1);
		GlobalUnlock(memory);
		if (!SetClipboardData(CF_TEXT, memory)) GlobalFree(memory);
	}
	CloseClipboard();
#else
	HostClipboardSet(text.c_str());
#endif
}

std::string GetClipboard() {
	std::string text;
	if (getenv("JSRF_NET_CODEFILE")) {
		if (FILE * f = fopen(getenv("JSRF_NET_CODEFILE"), "r")) {
			char buffer[128] = "";
			fgets(buffer, sizeof buffer, f);
			fclose(f);
			text = buffer;
		}
		return text;
	}
#ifdef _WIN32
	if (!OpenClipboard(g_window)) return text;
	if (HANDLE data = GetClipboardData(CF_TEXT)) {
		if (const char * p = (const char *)GlobalLock(data)) {
			text.assign(p, strnlen(p, 128));
			GlobalUnlock(data);
		}
	}
	CloseClipboard();
#else
	text = HostClipboardGet().substr(0, 128);
#endif
	return text;
}

std::string s_code;          // the invitation or reply in full: what the list of public games is told
std::string s_words;         // the same as the players say it
bool s_codeFinal;

// -- a code in words: what a player reads out, types or pastes --
// An address, eleven bits a word (host/words.h). Three words: an internet address whose port is the usual one (most
// hosts'). Five: any address and port. Nothing else is in it: the packets'
// key is made from the address, so the words are all a friend needs, and all that anyone who knows the host's
// address needs too. What a player who is let in can do is the same as in a public game.
enum { WORDS_HOST };

std::string WordsOf(int kind, const sockaddr_in & a) {
	uint64_t ip = ntohl(a.sin_addr.s_addr), port = ntohs(a.sin_port), bits;
	int count;
	if (kind == WORDS_HOST && port == DEFAULT_PORT) {
		bits = ip;                 // 33 bits, the first clear
		count = 3;
	} else {
		bits = 1ull << 54 | ip << 22 | port << 6 | (uint64_t)kind;
		count = 5;
	}
	std::string out;
	for (int i = count - 1; i >= 0; i--) {
		if (!out.empty()) out += '-';   // dashes: a code is one thing to type, with no question of where its spaces go
		out += WORDS[bits >> (11 * i) & 2047];
	}
	return out;
}

// A code as it is typed: small letters, and one dash where there are spaces or dashes between them. Nothing else is
// kept (the join box's keys and what is pasted into it).
std::string WordsTyped(const std::string & text) {
	std::string out;
	for (char c : text) {
		if ((unsigned char)c < 128 && isalpha((unsigned char)c)) out += (char)tolower((unsigned char)c);
		else if ((c == ' ' || c == '-') && !out.empty() && out.back() != '-') out += '-';
	}
	return out.substr(0, 60);
}

// Words with a dash between each, and nothing else
bool WordsRead(const std::string & text, int & kind, sockaddr_in & a) {
	uint64_t bits = 0;
	int count = 0;
	for (size_t at = 0; at <= text.size();) {
		size_t end = text.find('-', at);
		if (end == std::string::npos) end = text.size();
		std::string word = text.substr(at, end - at);
		int found = -1;
		for (int i = 0; i < 2048 && found < 0; i++)
			if (word == WORDS[i]) found = i;
		if (found < 0 || ++count > 5) return false;
		bits = bits << 11 | (uint64_t)found;
		at = end + 1;
	}
	uint32_t ip;
	int port;
	if (count == 3 && !(bits >> 32)) {
		ip = (uint32_t)bits;
		port = DEFAULT_PORT;
		kind = WORDS_HOST;
	} else if (count == 5 && bits >> 54 == 1) {
		ip = (uint32_t)(bits >> 22);
		port = (int)(bits >> 6 & 0xFFFF);
		kind = (int)(bits & 63);
	} else return false;
	if (!ip || !port || kind != WORDS_HOST) return false;
	a = Address(htonl(ip), htons((u_short)port));
	return true;
}

// The secret of a game whose code is words: of the address the words are
void WordsSecret(const sockaddr_in & a, uint8_t secret[8]) {
	static const char purpose[] = "Jet2 code in words";
	uint8_t hash[32], address[6];
	memcpy(address, &a.sin_addr, 4);
	memcpy(address + 4, &a.sin_port, 2);
	Sha256(address, 6, purpose, sizeof purpose, hash);
	memcpy(secret, hash, 8);
}

// -- the list of public games (tools/lobbylist.py), asked over HTTP (WinHTTP, or HostHttp) by a thread of its own --
// What comes back is plain text, taken apart line by line here with every field checked: the list is no more
// trusted than a stranger is.
enum HttpKind { HTTP_NONE, HTTP_LIST, HTTP_HOST };
struct Game { std::string code, name; int players, most; };
std::vector<Game> s_games;
bool s_browsing, s_public_;
std::string s_joinListed;        // the code of the listed game being joined: the list is told this machine knocks
double s_knocked, s_announced;
std::mutex s_httpLock;
std::vector<std::pair<HttpKind, std::string>> s_httpDone;
LONG s_httpBusy;

void HttpThread(HttpKind kind, std::string method, std::string path, std::string body, std::string url) {
	std::string answer;
	bool ok = false;
#ifdef _WIN32
	std::wstring wide(url.begin(), url.end());
	URL_COMPONENTS parts = { sizeof parts };
	wchar_t host[128] = L"", base[128] = L"";
	parts.lpszHostName = host;
	parts.dwHostNameLength = 128;
	parts.lpszUrlPath = base;
	parts.dwUrlPathLength = 128;
	if (WinHttpCrackUrl(wide.c_str(), 0, 0, &parts)) {
		std::wstring full = std::wstring(base);
		while (!full.empty() && full.back() == L'/') full.pop_back();
		full += std::wstring(path.begin(), path.end());
		HINTERNET session = WinHttpOpen(L"Jet2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
		HINTERNET connect = session ? WinHttpConnect(session, host, parts.nPort, 0) : nullptr;
		HINTERNET request = connect ? WinHttpOpenRequest(connect, std::wstring(method.begin(), method.end()).c_str(), full.c_str(),
		                                                 nullptr, nullptr, nullptr,
		                                                 parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
		if (request) {
			WinHttpSetTimeouts(request, 4000, 4000, 4000, 4000);
			DWORD status = 0, size = sizeof status, got = 0;
			if (WinHttpSendRequest(request, nullptr, 0, body.empty() ? nullptr : (void *)body.data(), (DWORD)body.size(),
			                       (DWORD)body.size(), 0) &&
			    WinHttpReceiveResponse(request, nullptr) &&
			    WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr) &&
			    status == 200) {
				char buffer[2048];
				ok = true;
				while (answer.size() < 16384 && WinHttpReadData(request, buffer, sizeof buffer, &got) && got) answer.append(buffer, got);
			}
		}
		if (request) WinHttpCloseHandle(request);
		if (connect) WinHttpCloseHandle(connect);
		if (session) WinHttpCloseHandle(session);
	}
#else
	while (!url.empty() && url.back() == '/') url.pop_back();
	int status = 0;
	ok = HostHttp(url + path, method.c_str(), "", body, 4000, 16384, status, answer) && status == 200;
#endif
	if (kind != HTTP_NONE) {
		std::lock_guard<std::mutex> guard(s_httpLock);
		s_httpDone.push_back({ kind, ok ? answer : std::string("\x01") });   // \x01: the list did not answer
	}
	InterlockedDecrement(&s_httpBusy);
}

void Http(HttpKind kind, const char * method, const char * path, const std::string & body) {
	if (!g_options.lobby[0] || s_httpBusy >= 4) return;
	InterlockedIncrement(&s_httpBusy);
	std::thread(HttpThread, kind, std::string(method), std::string(path), body, std::string(g_options.lobby)).detach();
}

bool PlainName(const std::string & name) {
	if (name.empty() || name.size() > 24) return false;
	for (char c : name)
		if (c < 32 || c > 126 || c == '$') return false;
	return true;
}

// What the list answered, taken on the game's thread
void TakeHttp() {
	std::vector<std::pair<HttpKind, std::string>> done;
	{
		std::lock_guard<std::mutex> guard(s_httpLock);
		done.swap(s_httpDone);
	}
	for (auto & d : done) {
		bool failed = d.second == "\x01";
		std::vector<std::string> lines;
		for (size_t at = 0; !failed && at < d.second.size() && lines.size() < 120;) {
			size_t end = d.second.find('\n', at);
			if (end == std::string::npos) end = d.second.size();
			lines.push_back(d.second.substr(at, end - at));
			at = end + 1;
		}
		if (d.first == HTTP_LIST) {
			s_browsing = false;
			s_games.clear();
			for (auto & line : lines) {
				// code, players, most, name: a tab between them
				size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1),
				       c = b == std::string::npos ? b : line.find('\t', b + 1);
				if (c == std::string::npos) continue;
				Game g = { line.substr(0, a), line.substr(c + 1), atoi(line.c_str() + a + 1), atoi(line.c_str() + b + 1) };
				std::vector<uint8_t> bytes;
				if (!Decode(g.code, INVITATION, bytes) || bytes[0] != 'I' || Sum(bytes, INVITATION - 1) != bytes[INVITATION - 1]) continue;
				if (!PlainName(g.name) || g.players < 1 || g.players > ROAMERS || g.most < g.players || g.most > ROAMERS) continue;
				if (s_games.size() < 40) s_games.push_back(g);
			}
		} else if (d.first == HTTP_HOST && s_lobby == HOSTING) {
			// the knocks: the reply codes of the players who want in, as if each had been pasted
			for (size_t i = 1; i < lines.size() && i <= 16; i++) {
				std::vector<uint8_t> bytes;
				if (!Decode(lines[i], REPLY, bytes) || bytes[0] != 'R' || Sum(bytes, REPLY - 1) != bytes[REPLY - 1]) continue;
				GetAddresses(bytes, s_candidates);
				s_candidatesUntil = Now() + 30;
			}
		}
	}
}

// Each tick: a public game tells the list it is there every three seconds, and a player joining a listed game knocks
void ListTick(double now) {
	TakeHttp();
	static const bool local = getenv("JSRF_NET_NOSTUN") != nullptr;   // a test on one machine: its own network's address will do
	if (s_lobby == HOSTING && s_public_ && s_codeFinal && (s_publicKnown || local) && now - s_announced > 3) {
		s_announced = now;
		std::string name = PlainName(g_options.lobbyName) ? g_options.lobbyName : "JSRF";
		Http(HTTP_HOST, "POST", "/host", s_code + "\t" + std::to_string(s_members.size() + 1) + "\t" + name);
	}
	if (s_lobby == JOINING && !s_joinListed.empty() && (s_publicKnown || local) && now - s_knocked > 4) {
		s_knocked = now;
		Http(HTTP_NONE, "POST", "/knock", s_joinListed + "\t" + ReplyCode());
	}
}

void Fail(const char * why) {
	CloseSocket();
	s_lobby = FAILED;
	s_failure = why;
	Log("%s", why);
}

int OwnRate() {
	return g_options.logic == 120 || g_options.logic == 240 || g_options.logic == 480 ? g_options.logic : 60;
}

// The session's process: this executable again, told the session by its environment, its saves an empty folder of its
// own (the players' saves are neither read nor written: each machine must start from the same)
[[noreturn]] void StartSession(int slot, int players, int rate, int delay, uint32_t options, const std::string & peers) {
	int port = LocalPort();
	char secret[17];
	for (int i = 0; i < 8; i++) sprintf(secret + 2 * i, "%02x", s_secret[i]);
	char value[160];
	snprintf(value, sizeof value, "%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%s", slot, players, rate, delay, port, options & 1,
	         options >> 8 & 0xFFFF, (options >> 24 & 0xFF) * 500, options >> 1 & 1, options >> 2 & 7, secret);
	wchar_t old[MAX_PATH];
	if (GetEnvironmentVariableW(L"JSRF_SAVE", old, MAX_PATH)) SetEnvironmentVariableW(L"JSRF_NET_OLDSAVE", old);
	wchar_t temp[MAX_PATH];
	GetTempPathW(MAX_PATH, temp);
	std::wstring save = std::wstring(temp) + L"Jet2-net-" + std::to_wstring(GetCurrentProcessId());
	RemoveFolder(save);
	CreateDirectoryW(save.c_str(), nullptr);
	SetEnvironmentVariableW(L"JSRF_SAVE", save.c_str());
	SetEnvironmentVariableA("JSRF_NET", value);
	SetEnvironmentVariableA("JSRF_NET_PEERS", peers.c_str());
	SetEnvironmentVariableA("JSRF_NET_MESSAGE", nullptr);
	Log("starting the session: %s, peers %s", value, peers.c_str());
	Restart();
}

// The settings that touch the game's logic, the host's for everyone: freelook, visibility list, language, the two
// draw distances (what is drawn decides what can be touched)
uint32_t HostOptions() {
	uint32_t language = g_options.language < 0 || g_options.language > 4 ? 1 : g_options.language;
	return (g_options.freeLook ? 1 : 0) | (g_options.visibilityList ? 2 : 0) | language << 2 |
	       (uint32_t)(g_options.drawDistance & 0xFFFF) << 8 | (uint32_t)(g_options.objectDistance / 500) << 24;
}

// -- the other players, as they are shown in this game (src/JSRF/Player/NetGhost.cpp) --
// Each game sends its player's state 30 times a second: a joiner to the host, the host everyone's to every joiner.
// A player is shown a tenth of a second behind what was last heard, between the two states either side of that time.
const double STATE_EVERY = 1.0 / 30, BEHIND = 0.1;
struct Remote { int id; double heard; std::deque<std::pair<double, NetGhostState>> states; };
Remote s_remotes[28];
NetGhostState s_mine;
double s_stateSent;
int s_lastId;
std::vector<uint32_t> s_banned;   // the addresses the host removed from this game

void PutState(Writer & w, const NetGhostState & s) {
	w.u32((uint32_t)s.place);
	w.u8((uint8_t)s.character);
	w.bytes(s.position, sizeof s.position);
	for (int a : s.angles) w.u16((uint16_t)a);
	w.bytes(s.root, sizeof s.root);
	w.u8((uint8_t)s.bones);
	w.bytes(s.rotation, (size_t)s.bones * 6);
}
const size_t STATE_MOST = 4 + 1 + 12 + 6 + 12 + 1 + 48 * 6;

// Only numbers the game can take are let through. The game looks nothing up by them but the character, which is one
// of its 24; the rest are places and angles, and any angle is one.
bool GetState(Reader & r, NetGhostState & s) {
	memset(&s, 0, sizeof s);
	s.place = (int)r.u32();
	s.character = r.u8();
	r.bytes(s.position, sizeof s.position);
	for (int & a : s.angles) a = (int16_t)r.u16();
	r.bytes(s.root, sizeof s.root);
	s.bones = r.u8();
	if (s.bones > 48) return false;
	r.bytes(s.rotation, (size_t)s.bones * 6);
	if (!r.ok) return false;
	for (float v : s.position)
		if (!(v > -1e6f && v < 1e6f)) return false;
	for (float v : s.root)
		if (!(v > -1e3f && v < 1e3f)) return false;
	if (s.character > 23) s.place = -1;
	return true;
}

void Heard(int id, const NetGhostState & state, double now) {
	id++;   // the host is 0, and 0 here is nobody
	Remote * found = nullptr, * empty = nullptr;
	for (Remote & r : s_remotes) {
		if (r.id == id) found = &r;
		else if (!r.id && !empty) empty = &r;
	}
	if (!found) {
		if (!empty) return;
		found = empty;
		found->id = id;
		found->states.clear();
	}
	found->heard = now;
	found->states.push_back({ now, state });
	while (found->states.size() > 16) found->states.pop_front();
}

// -- text chat --
// A line typed on one machine is shown on every one: to the host, and from the host to the others. Letters, digits
// and punctuation of ASCII only, CHAT_MAX at most, checked where it is received; each line is sent three times with
// its number, and one seen before is dropped.
const size_t CHAT_MAX = 80;
struct ChatLine { double at; std::string text; };
std::deque<ChatLine> s_chat;
std::string s_typing;
bool s_typingOpen, s_typingSkip;
std::string s_entry;         // the host's code as a joiner types it
bool s_entryOpen;
uint16_t s_chatNumber;
uint32_t s_chatSeen[64];
int s_chatSeenAt;

void ChatShow(const std::string & line) {
	s_chat.push_back({ Now(), line });
	while (s_chat.size() > 6) s_chat.pop_front();
}

std::string ChatName(int id) { return id == 0 ? "Host" : "Player " + std::to_string(id + 1); }

void PutChat(Writer & w, int id, uint16_t number, const std::string & text) {
	w.u8((uint8_t)id);
	w.u16(number);
	w.u8((uint8_t)text.size());
	w.bytes(text.data(), text.size());
}

bool GetChat(Reader & r, int & id, uint16_t & number, std::string & text) {
	id = r.u8();
	number = r.u16();
	size_t size = r.u8();
	char buffer[256];
	r.bytes(buffer, size);
	if (!r.ok || size == 0 || size > CHAT_MAX) return false;
	for (size_t i = 0; i < size; i++)
		if (buffer[i] < 32 || buffer[i] > 126 || buffer[i] == '$') return false;   // '$' starts a code of the game's text
	text.assign(buffer, size);
	return true;
}

// Whether the line is new (and it is then remembered)
bool ChatNew(int id, uint16_t number) {
	uint32_t key = 0x80000000u | (uint32_t)id << 16 | number;
	for (uint32_t seen : s_chatSeen)
		if (seen == key) return false;
	s_chatSeen[s_chatSeenAt++ % 64] = key;
	return true;
}

void HostPoll(double now);
void JoinPoll(double now);

// Each tick of the game and each frame of the menu
void Roam(double now) {
	if (s_lobby == HOSTING) {
		HostPoll(now);
		PortMapKeep();
		int mappedPort = 0;
		uint32_t mappedIp = 0;
		int mapped = PortMapState(&mappedPort, &mappedIp);
		if (!s_codeFinal && ((s_publicKnown && mapped) || now - s_lobbyBegan > 5 || getenv("JSRF_NET_NOSTUN"))) {
			// the code, once the public address is known (or is not to be had: a code for the local network) and the
			// router has said whether it sends a port on to this machine: that port is the public one then, whatever
			// port the STUN server saw, unless the router's own internet address is not the one the internet sees (a
			// second router beyond it, the provider's: its port leads nowhere). The packets' key is of the address, so
			// nobody is heard before
			s_codeFinal = true;
			if (mapped == 1 && s_publicKnown && (!mappedIp || mappedIp == s_public.sin_addr.s_addr)) {
				s_mappedPort = mappedPort;
				s_public.sin_port = htons((u_short)mappedPort);
			} else if (mapped == 1) {
				Log("the router's port is not the internet's (the router's address is not the public one)");
			}
			sockaddr_in address = s_publicKnown ? s_public : s_lan;
			uint8_t secret[8];
			WordsSecret(address, secret);
			SetSecret(secret);
			s_code = InvitationCode();
			s_words = WordsOf(WORDS_HOST, address);
			SetClipboard(s_words);
			Log("the code: %s", s_words.c_str());
		}
	} else if (s_lobby == JOINING || s_lobby == JOINED) {
		JoinPoll(now);
	}
	for (Remote & r : s_remotes)
		if (r.id && (now - r.heard > 3 || (s_lobby != HOSTING && s_lobby != JOINED))) r.id = 0;
	if (now - s_stateSent < STATE_EVERY) return;
	s_stateSent = now;
	if (s_lobby == JOINED) {
		Writer w;
		PutState(w, s_mine);
		Send(s_hostAddress, STATE, s_joinedSlot, w);
	} else if (s_lobby == HOSTING) {
		// to each joiner the others' players, the host's first: as many to a packet as fit it
		for (Member & to : s_members) {
			std::vector<std::pair<int, const NetGhostState *>> list = { { 0, &s_mine } };
			for (Member & m : s_members)
				if (&m != &to && now - m.stated < 3) list.push_back({ m.id, &m.state });
			for (size_t at = 0; at < list.size();) {
				size_t fit = std::min(list.size() - at, (MAX_BODY - 1) / (STATE_MOST + 1));
				Writer w;
				w.u8((uint8_t)fit);
				for (size_t i = 0; i < fit; i++, at++) {
					w.u8((uint8_t)list[at].first);
					PutState(w, *list[at].second);
				}
				Send(to.address, STATES, 0, w);
			}
		}
	}
}

void HostPoll(double now) {
	Packet k;
	while (Receive(k)) {
		Member * member = nullptr;
		for (Member & m : s_members)
			if (SameAddress(m.address, k.from)) member = &m;
		// a joiner that sends faster than any game does is not listened to for the rest of the second
		if (member) {
			if (now - member->second >= 1) { member->second = now; member->packets = 0; }
			if (++member->packets > 200) continue;
		}
		if (k.type == JOIN) {
			uint32_t build = k.body.u32(), files = k.body.u32();
			int rate = k.body.u16();
			uint8_t pub[64];
			k.body.bytes(pub, sizeof pub);
			if (!k.body.ok || s_lobby != HOSTING) continue;
			bool banned = false;
			for (uint32_t ip : s_banned) banned |= ip == k.from.sin_addr.s_addr;
			if (banned) continue;
			Writer w;
			// the same address with another key: the joiner started again. Only once the old one has gone quiet, so
			// that nobody with the code can cut a player off by asking in their name.
			if (member && memcmp(member->pub, pub, 64)) {
				if (now - member->heard < 4) continue;
				DropLink(member->address);
				s_members.erase(s_members.begin() + (member - s_members.data()));
				member = nullptr;
			}
			bool twice = false;   // the same joiner by another way (its network's address and the internet's)
			for (Member & m : s_members) twice |= !member && !memcmp(m.pub, pub, 64);
			if (twice) continue;
			if (!member) {
				// (the files only where the games run in step, a test's versus session: players who roam send where
				// they are, and a disc of another region, or one copied out with other names, plays with this one)
				Refusal refusal = build != BuildHash() ? REFUSE_VERSION :
				                  getenv("JSRF_NET_VERSUS") && files != FilesHash() ? REFUSE_FILES :
				                  s_members.size() >= ROAMERS - 1 ? REFUSE_FULL : (Refusal)0;
				if (refusal) {
					w.u8(refusal);
					Send(k.from, REFUSE, 0, w);
					continue;
				}
				if (!MakeLink(k.from, pub, false)) continue;   // not a key
				Member m = {};
				m.address = k.from;
				m.heard = now;
				m.roundTrip = -1;
				m.rate = rate == 120 || rate == 240 || rate == 480 ? rate : 60;
				memcpy(m.pub, pub, 64);
				for (bool taken = true; taken;) {
					s_lastId = s_lastId % 255 + 1;
					taken = false;
					for (Member & other : s_members) taken |= other.id == s_lastId;
				}
				m.id = s_lastId;
				m.state.place = -1;
				s_members.push_back(m);
				member = &s_members.back();
				Log("player joined from %s", Text(k.from).c_str());
				ChatShow(ChatName(m.id) + " joined.");
			}
			member->heard = now;
			w.u8((uint8_t)member->id);
			w.u8((uint8_t)(s_members.size() + 1));
			w.bytes(s_ownPublic, 64);
			Send(k.from, WELCOME, 0, w);
		} else if (k.type == KEEP && member) {
			uint32_t echo = k.body.u32();
			member->heard = now;
			if (k.body.ok && echo) {
				double trip = (int32_t)(Milliseconds() - echo) / 1000.0;
				if (trip >= 0 && trip < 5) member->roundTrip = member->roundTrip < 0 ? trip : member->roundTrip * 0.7 + trip * 0.3;
			}
		} else if (k.type == STATE && member) {
			NetGhostState state;
			if (GetState(k.body, state)) {
				member->state = state;
				member->stated = now;
				member->heard = now;
				Heard(member->id, state, now);
			}
		} else if (k.type == CHAT && member) {
			int id;
			uint16_t number;
			std::string text;
			if (GetChat(k.body, id, number, text) && ChatNew(member->id, number) && now - member->chatted > 0.5) {
				member->chatted = now;
				ChatShow(ChatName(member->id) + ": " + text);
				Writer w;
				PutChat(w, member->id, number, text);
				for (Member & m : s_members)
					if (&m != member)
						for (int i = 0; i < 3; i++) Send(m.address, CHAT, 0, w);
			}
		} else if (k.type == STARTED && member) {
			member->started = true;
		} else if (k.type == BYE && member && s_lobby == HOSTING) {
			Log("player left the lobby");
			ChatShow(ChatName(member->id) + " left.");
			DropLink(member->address);
			s_members.erase(s_members.begin() + (member - s_members.data()));
		}
	}
	if (s_lobby == HOSTING) {
		for (size_t i = 0; i < s_members.size();)
			if (now - s_members[i].heard > 15) {
				ChatShow(ChatName(s_members[i].id) + " left.");
				DropLink(s_members[i].address);
				s_members.erase(s_members.begin() + i);
			}
			else i++;
		if (now - s_lobbySent > 0.25) {
			s_lobbySent = now;
			for (size_t i = 0; i < s_members.size(); i++) {
				Writer w;
				w.u8((uint8_t)s_members[i].id);
				w.u8((uint8_t)(s_members.size() + 1));
				w.u32(Milliseconds());
				Send(s_members[i].address, LOBBY, 0, w);
			}
			// towards the joiners who knocked (the list of public games), so that this side's router lets them in
			if (now >= s_candidatesUntil) s_candidates.clear();
			if (now < s_candidatesUntil) {
				Writer w;
				w.u8(0);
				for (auto & c : s_candidates) Send(c, PUNCH, 0, w);
			}
		}
		return;
	}
	// STARTING: everyone is told the session until they have said so, or two seconds
	int rate = OwnRate();
	double trip = 0;
	bool all = true;
	for (Member & m : s_members) {
		rate = std::min(rate, m.rate);
		trip = std::max(trip, m.roundTrip > 0 ? m.roundTrip : 0.03);
		all &= m.started;
	}
	// a pad reaches the furthest machine through the host: half a round trip to it, and half one from it; a frame and
	// a half over that for the times the network takes longer. At least two frames.
	double seconds = trip * (s_members.size() > 1 ? 1.0 : 0.5) + 0.025;
	int delay = std::max(2 * rate / 60, std::min(240, (int)(seconds * rate + 0.999)));
	if (const char * own = getenv("JSRF_NET_DELAY")) delay = std::max(1, std::min(240, atoi(own)));
	uint32_t options = HostOptions();
	if (now - s_lobbySent > 0.1) {
		s_lobbySent = now;
		for (size_t i = 0; i < s_members.size(); i++) {
			Writer w;
			w.u8((uint8_t)(i + 1));
			w.u8((uint8_t)(s_members.size() + 1));
			w.u16((uint16_t)rate);
			w.u16((uint16_t)delay);
			w.u32(options);
			Send(s_members[i].address, START, 0, w);
		}
	}
	if (all || now - s_startAt > 2) {
		std::string peers;
		for (Member & m : s_members) peers += (peers.empty() ? "" : ",") + Text(m.address);
		StartSession(0, (int)s_members.size() + 1, rate, delay, options, peers);
	}
}

void JoinPoll(double now) {
	Packet k;
	while (Receive(k)) {
		bool known = s_lobby == JOINED && SameAddress(k.from, s_hostAddress);
		for (auto & c : s_candidates) known |= SameAddress(c, k.from);
		if (k.type == PUNCH && !known && s_candidates.size() < 16) {
			// the host, from an address its router gave it for us: it holds the key, so it is the host
			s_candidates.push_back(k.from);
			continue;
		}
		if (!known && k.type == WELCOME && s_lobby == JOINING && s_candidates.size() < 16) {
			// the host, found on this network by asking all of it: it holds the key
			s_candidates.push_back(k.from);
			known = true;
		}
		if (!known) continue;
		if (k.type == WELCOME || k.type == LOBBY) {
			int slot = k.body.u8(), players = k.body.u8();
			if (!k.body.ok || slot < 1 || players < 2 || players > ROAMERS) continue;
			if (k.type == WELCOME) {
				// the host's key, once: the link is made with it, and what follows is sealed
				uint8_t pub[64];
				k.body.bytes(pub, sizeof pub);
				if (!k.body.ok) continue;
				if (s_lobby == JOINED) continue;
				if (!MakeLink(k.from, pub, true)) continue;
			}
			if (s_lobby != JOINED) Log("joined %s as player %d", Text(k.from).c_str(), slot + 1);
			s_lobby = JOINED;
			s_hostAddress = k.from;
			s_joinedSlot = slot;
			s_joinedPlayers = players;
			s_lobbyHeard = now;
			if (k.type == LOBBY) {
				Writer w;
				w.u32(k.body.u32());
				if (k.body.ok) Send(s_hostAddress, KEEP, slot, w);
			}
		} else if (k.type == REFUSE && s_lobby == JOINING) {
			int why = k.body.u8();
			Fail(why == REFUSE_VERSION ? "The host has another version of Jet2." :
			     why == REFUSE_FILES ? "The host's game files are another release's." : "The game is full.");
			return;
		} else if (k.type == START && s_lobby == JOINED && SameAddress(k.from, s_hostAddress) && getenv("JSRF_NET_VERSUS")) {
			// (a test's only: a host could otherwise pull every player out of their game into a versus session)
			int slot = k.body.u8(), players = k.body.u8(), rate = k.body.u16(), delay = k.body.u16();
			uint32_t options = k.body.u32();
			int farPlane = options >> 8 & 0xFFFF, objects = (options >> 24 & 0xFF) * 500, language = options >> 2 & 7;
			if (!k.body.ok || players < 2 || players > 4 || slot < 1 || slot >= players || delay < 1 || delay > 240 ||
			    (rate != 60 && rate != 120 && rate != 240 && rate != 480) || farPlane < 5000 || farPlane > 22000 || objects < 500 ||
			    objects > 22000 || language > 4)
				continue;
			Writer w;
			w.u8(0);
			for (int i = 0; i < 3; i++) Send(s_hostAddress, STARTED, slot, w);
			StartSession(slot, players, rate, delay, options, Text(s_hostAddress));
		} else if (k.type == STATES && s_lobby == JOINED && SameAddress(k.from, s_hostAddress)) {
			s_lobbyHeard = now;
			for (int n = k.body.u8(); n > 0 && k.body.ok; n--) {
				int id = k.body.u8();
				NetGhostState state;
				if (GetState(k.body, state) && id != s_joinedSlot) Heard(id, state, now);
			}
		} else if (k.type == CHAT && s_lobby == JOINED && SameAddress(k.from, s_hostAddress)) {
			int id;
			uint16_t number;
			std::string text;
			if (GetChat(k.body, id, number, text) && id != s_joinedSlot && ChatNew(id, number)) ChatShow(ChatName(id) + ": " + text);
		} else if (k.type == BYE && s_lobby == JOINED) {
			bool removed = k.body.u8() == 1;
			ChatShow(removed ? "The host removed you from the game." : "The host closed the game.");
			DropLinks();
			Fail(removed ? "The host removed you from the game." : "The host closed the game.");
			return;
		}
	}
	if (s_lobby == JOINING) {
		if (now - s_lobbySent > 0.25) {
			s_lobbySent = now;
			Writer w;
			w.u32(BuildHash());
			w.u32(FilesHash());
			w.u16((uint16_t)OwnRate());
			w.bytes(s_ownPublic, 64);
			for (auto & c : s_candidates) Send(c, JOIN, 0, w);
		}
		if (now - s_lobbyBegan > 30) Fail("No answer from the host.");
	} else if (s_lobby == JOINED && now - s_lobbyHeard > 15) {
		Fail("The connection to the host was lost.");
	}
}

void Bye() {
	Writer w;
	w.u8(0);
	if (s_lobby == HOSTING || s_lobby == STARTING)
		for (Member & m : s_members) Send(m.address, BYE, 0, w);
	if (s_lobby == JOINED) Send(s_hostAddress, BYE, s_joinedSlot, w);
}

}  // namespace

// What the game's Multiplayer menu (src/JSRF/Menu/NetLobby.cpp) calls.
extern "C" {

// Whether the title has Multiplayer: not in Classic, which is the game as it was
int HostNetAvailable(void) { return !g_options.authentic && !net::Session(); }

// Whether this process plays a session, and how many players it has
int HostNetSession(void) { return net::Session() ? net::Players() : 0; }

void HostNetHost(void) {
	if (s_lobby != CLOSED && s_lobby != FAILED) return;
	if (!OpenSocket(DEFAULT_PORT) && !OpenSocket(0)) { Fail("Could not open a network port."); return; }
	uint8_t secret[8];
	if (!Random(secret, sizeof secret)) { Fail("No random numbers."); return; }
	SetSecret(secret);
	if (!MakeOwnPair()) { Fail("No keys."); return; }
	DropLinks();
	s_banned.clear();
	s_members.clear();
	s_candidates.clear();
	FindAddresses();
	if (!getenv("JSRF_NET_NOSTUN")) PortMapOpen(s_lan.sin_addr.s_addr, LocalPort());
	s_lobby = HOSTING;
	s_lobbyBegan = Now();
	s_code.clear();
	s_words.clear();
	s_codeFinal = false;
	Log("hosting on port %d", LocalPort());
}

static void JoinCode(const std::string & code, bool listed) {
	if (s_lobby != CLOSED && s_lobby != FAILED) return;
	std::vector<uint8_t> b;
	int kind = -1;
	sockaddr_in said = {};
	bool words = !listed && WordsRead(WordsTyped(code), kind, said) && kind == WORDS_HOST;
	if (!words && (!Decode(code, INVITATION, b) || b[0] != 'I' || Sum(b, INVITATION - 1) != b[INVITATION - 1])) {
		s_lobby = FAILED;
		s_failure = listed ? "That game's code is not one." : "That is not a host's code.";
		return;
	}
	s_joinListed = listed ? code : "";
	s_knocked = 0;
	if (!OpenSocket(0)) { Fail("Could not open a network port."); return; }
	if (!MakeOwnPair()) { Fail("No keys."); return; }
	DropLinks();
	s_candidates.clear();
	if (words) {
		// where the words say, and for a host on this network or this machine (whose router may not send its own
		// internet address back in): everyone here, at the port said and the usual one. Only the host can answer.
		uint8_t secret[8];
		WordsSecret(said, secret);
		SetSecret(secret);
		AddCandidate(said);
		for (u_short port : { said.sin_port, htons((u_short)DEFAULT_PORT) }) {
			AddCandidate(Address(htonl(INADDR_BROADCAST), port));
			AddCandidate(Address(htonl(INADDR_LOOPBACK), port));
		}
	} else {
		SetSecret(&b[13]);
		GetAddresses(b, s_candidates);
	}
	FindAddresses();
	s_lobby = JOINING;
	s_lobbyBegan = Now();
	s_lobbySent = 0;
	s_followed = false;
	s_code.clear();
	s_words.clear();
	Log("joining");
}

void HostNetJoin(void) { JoinCode(GetClipboard(), false); }

// -- public games --
int HostNetListed(void) { return g_options.lobby[0] != 0; }   // whether there is a list of public games to use

void HostNetHostPublic(void) {
	HostNetHost();
	s_public_ = s_lobby == HOSTING;
}

// Asks the list for its games; HostNetGame gives them once they are here
void HostNetBrowse(void) {
	s_games.clear();
	s_browsing = true;
	Http(HTTP_LIST, "GET", "/list", "");
}

// The nth game of the list, as a row of the menu; 0: no such row. -1 in *state while the list is on its way
int HostNetGame(int n, char * text, int size) {
	TakeHttp();
	if (n < 0 || n >= (int)s_games.size()) return 0;
	snprintf(text, size, "%s   %d/%d", s_games[n].name.c_str(), s_games[n].players, s_games[n].most);
	return 1;
}

int HostNetBrowsing(void) { TakeHttp(); return s_browsing; }

void HostNetJoinGame(int n) {
	if (n >= 0 && n < (int)s_games.size()) JoinCode(s_games[n].code, true);
}

void HostNetCopy(void) {
	if (!s_words.empty()) SetClipboard(s_words);
}

int HostNetStart(void) {
	if (s_lobby != HOSTING || s_members.empty()) return 0;
	s_lobby = STARTING;
	s_startAt = Now();
	s_lobbySent = 0;
	return 1;
}

void HostNetCancel(void) {
	if (s_public_ && !s_code.empty()) Http(HTTP_NONE, "POST", "/unhost", s_code);
	s_public_ = false;
	Bye();
	DropLinks();
	CloseSocket();
	s_lobby = CLOSED;
	s_members.clear();
}

// Once a frame while the menu is open: the lobby's packets, and its state: 0 closed, 1 hosting, 2 joining, 3 joined,
// 4 starting, 5 failed. The lines to show are written to text, a '\n' between them.
int HostNetLobby(char * text, int size) {
	double now = Now();
	if (s_lobby == HOSTING || s_lobby == JOINING) AskStun();
	if (s_lobby == STARTING) HostPoll(now);
	else Roam(now);
	ListTick(now);
	std::string t;
	switch (s_lobby) {
	case HOSTING:
		if (s_words.empty()) t = "Finding this computer's address...\n";
		else if (!s_publicKnown) t = "(No internet address found: this code works on your own network.)\n";
		else if (!s_mappedPort) t = "(Your router did not open a port: players outside\nyour network may not get in.)\n";
		t += "Players: " + std::to_string(s_members.size() + 1) + " of " + std::to_string(ROAMERS) + "\n";
		break;
	case JOINING:
		t = "Connecting to the host...\n";
		break;
	case JOINED:
		t = "Connected. Players: " + std::to_string(s_joinedPlayers) + " of " + std::to_string(ROAMERS) + "\n";
		break;
	case STARTING: t = "Starting...\n"; break;
	case FAILED: t = s_failure + "\n"; break;
	default: break;
	}
	snprintf(text, size, "%s", t.c_str());
	return (int)s_lobby;
}

// How many players the host has, itself among them
int HostNetPlayers(void) { return s_lobby == HOSTING ? (int)s_members.size() + 1 : s_lobby == JOINED ? s_joinedPlayers : 1; }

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


int HostNetKey(unsigned message, unsigned long long key);
void HostNetHostPublic(void);
void HostNetBrowse(void);
void HostNetJoinGame(int n);

// This game's player, each tick (src/JSRF/Player/NetGhost.cpp): the network's work of a game being played is done here
void HostNetGhostSend(const NetGhostState * mine) {
	s_mine = *mine;
	double now = Now();
	static int place = -2;
	if (mine->place != place) {
		place = mine->place;
		if (place < 0) Log("this player is not in play");
		else Log("this player is in chapter %d mission %d", place / 1000, place % 1000);
	}
	static const bool echo = getenv("JSRF_NET_ECHO") != nullptr;   // a test: another character beside this player, half a second behind
	if (echo) {
		NetGhostState beside = *mine;
		beside.position[0] += (float)atof(getenv("JSRF_NET_ECHO"));
		beside.character = (beside.character + 2) % 7;
		Heard(1, beside, now + 0.5 - BEHIND);
	}
	// JSRF_NET_FUZZ=seconds (a test): a player beside this one who is every character in turn, that long each, in
	// every animation, two ticks each, with angles, frames and speeds anywhere the checks let through
	static const char * fuzz = getenv("JSRF_NET_FUZZ");
	if (fuzz && mine->place != -1) {
		static unsigned tick, seed = 12345;
		static double began;
		if (!began) began = now;
		auto random = [&] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
		NetGhostState junk = *mine;
		junk.position[0] += 20.0f;
		junk.character = (int)(tick / (atof(fuzz) * 60)) % 24;   // by ticks: a test runs faster than the clock
		tick++;
		for (int & a : junk.angles) a = (int16_t)random();
		junk.bones = (int)(random() % 49);
		for (auto & bone : junk.rotation)
			for (short & turn : bone) turn = (short)random();
		for (float & v : junk.root) v = (float)(random() % 2000) - 1000.0f;
		static int last = -1;
		if (junk.character != last) Log("fuzz: character %d", last = junk.character);
		Heard(1, junk, now - BEHIND);
		return;
	}
	if (net::Session() || echo) return;
	if (s_lobby == HOSTING || s_lobby == JOINING) AskStun();
	Roam(now);
	ListTick(now);
	// JSRF_NET_SAY=text (a test): typed and sent three seconds after the game is hosted or joined
	static const char * say = getenv("JSRF_NET_SAY");
	static double connected;
	if (say && (s_lobby == HOSTING || s_lobby == JOINED)) {
		if (!connected) connected = now;
		if (now - connected > 3) {
			HostNetKey(WM_KEYDOWN, 'T');
			HostNetKey(WM_CHAR, 't');
			for (const char * c = say; *c; c++) HostNetKey(WM_CHAR, (unsigned char)*c);
			HostNetKey(WM_CHAR, '\r');
			say = nullptr;
		}
	}
}

// Another player as of now: 0 when nobody is that one
int HostNetGhostGet(int index, NetGhostState * theirs) {
	if (index < 0 || index >= 28 || !s_remotes[index].id || s_remotes[index].states.empty()) return 0;
	auto & states = s_remotes[index].states;
	double at = Now() - BEHIND;
	size_t next = 0;
	while (next < states.size() && states[next].first <= at) next++;
	if (next == 0) { *theirs = states.front().second; return 1; }
	if (next == states.size()) { *theirs = states.back().second; return 1; }
	const NetGhostState & a = states[next - 1].second, & b = states[next].second;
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
	// each bone the short way round from the one turn to the other
	for (int bone = 0; bone < b.bones && bone < a.bones; bone++)
		for (int i = 0; i < 3; i++)
			theirs->rotation[bone][i] = (short)(a.rotation[bone][i] + (int)((int16_t)(b.rotation[bone][i] - a.rotation[bone][i]) * t));
	return 1;
}


int HostNetState(void) { return (int)s_lobby; }

// The code of the game hosted, in words, for the Multiplayer menu and the pause screen; 0: none (yet)
int HostNetCode(char * text, int size) {
	if (s_lobby != HOSTING || s_words.empty()) return 0;
	snprintf(text, size, "%s", s_words.c_str());
	return 1;
}

// -- the host's code, typed (the Multiplayer menu's Join) --
// Opened with what is on the clipboard if that is a code. The window's keys are its while it is open (HostNetKey).
void HostNetEntry(int open) {
	s_entryOpen = open != 0;
	s_entry.clear();
	if (!open) return;
	int kind;
	sockaddr_in said;
	std::string text = GetClipboard();
	if (WordsRead(WordsTyped(text), kind, said) && kind == WORDS_HOST) s_entry = WordsOf(kind, said);
}

// What is typed so far; 0: the entry is not open
int HostNetEntryText(char * text, int size) {
	if (!s_entryOpen) return 0;
	snprintf(text, size, "%s%s", s_entry.c_str(), fmod(Now(), 1.0) < 0.5 ? "_" : "");
	return 1;
}

void HostNetEntryJoin(void) {
	if (!s_entryOpen) return;
	s_entryOpen = false;
	JoinCode(s_entry, false);
}

// The joiner's, asked by its title, once for each game joined: the mission of the online game (chapter 9) the joiner
// begins in, the one the host's player is in. Not before the host has said where it is; the Garage (0) when the host
// is not in play yet or is in no stage of its own (a Garage's menu, a scene, a challenge's mission, which are not
// multiples of 5), or in one this disc does not have: the number is the host's.
int HostNetFollow(int * mission) {
	if (s_lobby != JOINED || s_followed) return 0;
	for (Remote & r : s_remotes) {
		if (r.id != 1 || r.states.empty()) continue;   // the host
		int place = r.states.back().second.place, number = place % 1000;
		s_followed = true;
		*mission = 0;
		wchar_t name[40];
		swprintf(name, 40, L"Media\\Mission\\mssn09%02d.bin", number);
		if (place / 1000 == 9 && number < 94 && number % 5 == 0 &&
		    GetFileAttributesW((HostDataFolder() + name).c_str()) != INVALID_FILE_ATTRIBUTES) *mission = number;
		Log("the host is at %d: beginning in mission %d", place, *mission);
		return 1;
	}
	return 0;
}

// The host removes a player: told so, cut off, and their address not let in again while this game is hosted
int HostNetKick(int id) {
	if (s_lobby != HOSTING) return 0;
	for (size_t i = 0; i < s_members.size(); i++) {
		if (s_members[i].id != id) continue;
		Writer w;
		w.u8(1);
		for (int n = 0; n < 3; n++) Send(s_members[i].address, BYE, 0, w);
		s_banned.push_back(s_members[i].address.sin_addr.s_addr);
		DropLink(s_members[i].address);
		ChatShow(ChatName(id) + " was removed.");
		Log("player %d removed", id + 1);
		s_members.erase(s_members.begin() + i);
		return 1;
	}
	return 0;
}

// The players the host has, for its menu: the id of the nth, or -1
int HostNetMember(int n) { return s_lobby == HOSTING && n >= 0 && n < (int)s_members.size() ? s_members[n].id : -1; }

// A line that begins with '/' is the host's own and is not sent: "/kick 3" removes Player 3, "/players" lists them
bool ChatCommand(const std::string & line) {
	if (line.empty() || line[0] != '/') return false;
	if (s_lobby != HOSTING) { ChatShow("Only the host can do that."); return true; }
	int number = 0;
	if (sscanf(line.c_str(), "/kick %d", &number) == 1) {
		if (!HostNetKick(number - 1)) ChatShow("No such player.");
	} else if (line == "/players") {
		std::string list = "Here: Host (you)";
		for (Member & m : s_members) list += ", " + ChatName(m.id);
		ChatShow(list);
	} else {
		ChatShow("/kick N removes Player N.  /players lists them.");
	}
	return true;
}

// The window's keys (host/window.cpp), in a game hosted or joined: T or Enter opens a line of chat, Enter sends it,
// Esc drops it. Nonzero: the key was the chat's.
int HostNetKey(unsigned message, unsigned long long key) {
	if (s_entryOpen) {
		if (message == WM_KEYDOWN) {
			if (key == VK_ESCAPE) HostNetEntry(0);
			else if (key == 'V' && GetKeyState(VK_CONTROL) < 0) s_entry = WordsTyped(GetClipboard());
			return 1;
		}
		if (message != WM_CHAR) return 0;
		if (key == '\b') {
			if (!s_entry.empty()) s_entry.pop_back();
		} else if (key == '\r') {
			HostNetEntryJoin();
		} else if (key < 128) {   // letters, and a dash between words (a space typed is one)
			s_entry = WordsTyped(s_entry + (char)key);
		}
		return 1;
	}
	if (s_lobby != HOSTING && s_lobby != JOINED) { s_typingOpen = false; return 0; }
	if (message == WM_KEYDOWN) {
		if (!s_typingOpen) {
			if (key != 'T' && key != VK_RETURN) return 0;
			s_typingOpen = true;
			s_typingSkip = true;   // the key's own character
			s_typing.clear();
			return 1;
		}
		if (key == VK_ESCAPE) s_typingOpen = false;
		return 1;
	}
	if (message != WM_CHAR || !s_typingOpen) return 0;
	if (s_typingSkip) { s_typingSkip = false; return 1; }
	if (key == '\b') {
		if (!s_typing.empty()) s_typing.pop_back();
	} else if (key == '\r') {
		s_typingOpen = false;
		if (!s_typing.empty() && !ChatCommand(s_typing)) {
			Writer w;
			PutChat(w, s_lobby == JOINED ? s_joinedSlot : 0, ++s_chatNumber, s_typing);
			for (int i = 0; i < 3; i++) {
				if (s_lobby == JOINED) Send(s_hostAddress, CHAT, s_joinedSlot, w);
				else for (Member & m : s_members) Send(m.address, CHAT, 0, w);
			}
			ChatShow("You: " + s_typing);
		}
	} else if (key >= 32 && key <= 126 && key != '$' && s_typing.size() < CHAT_MAX) {
		s_typing.push_back((char)key);
	}
	return 1;
}

// Whether a line is being typed: the keyboard is not the pad meanwhile (host/input.cpp)
int HostNetTyping(void) { return s_typingOpen || s_entryOpen; }

// The chat as the game draws it (src/JSRF/Event/ActMan.cpp): line 0 is the one being typed, 1 and up the lines
// said, newest first. 0: no such line; else its opacity is in *alpha (a line fades out after twelve seconds).
int HostNetChatLine(int line, char * text, int size, float * alpha) {
	if (line == 0) {
		if (!s_typingOpen) return 0;
		snprintf(text, size, "Say: %s%s", s_typing.c_str(), fmod(Now(), 1.0) < 0.5 ? "_" : "");
		*alpha = 1.0f;
		return 1;
	}
	if (line > (int)s_chat.size()) return 0;
	const ChatLine & c = s_chat[s_chat.size() - line];
	double age = Now() - c.at;
	if (age > 12 && !s_typingOpen) return 0;
	*alpha = s_typingOpen || age < 11 ? 1.0f : (float)(12 - age);
	snprintf(text, size, "%s", c.text.c_str());
	return 1;
}

}
