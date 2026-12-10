#pragma once
// The online world's packets: what the game (host/online.cpp) and the world's server (server/server.cpp) say to each
// other, and how they are sealed. Both compile this file, the game on Windows and the server on Linux or Windows.
//
// Every packet is a header and a body. The header is the packet's kind, the protocol's number and the session it
// belongs to. HELLO, WELCOME, INFOASK and INFO are open; everything else is sealed: encrypted and signed with the
// session's key (XChaCha20-Poly1305, host/monocypher.cpp), numbered, and dropped unless it opens, which nobody but
// the two ends can make it do. The key comes of an exchange (X25519) between the game's key for this session and two
// of the server's: the one it keeps for good, which a game may check, and one made for the session.
#include <stdint.h>
#include <string.h>
#include <string>
#include "monocypher.h"

namespace wire {

const uint32_t MAGIC = 0x3153324A;   // "J2S1"
const int PROTOCOL = 1;
const int DEFAULT_PORT = 52277;
const size_t HEADER = 12, SEALED = 8 + 16, MAX_PACKET = 1200, MAX_BODY = MAX_PACKET - HEADER - SEALED;
const size_t HELLO_SIZE = 160;       // a HELLO is padded to this, so that no answer is longer than what was asked
const int MOST_PLAYERS = 64;
const int SHOWN = 24;                // the others a player is sent at most: the nearest in their stage

enum Type : uint8_t {
	HELLO = 1, WELCOME, INFOASK, INFO,                     // open
	JOIN, ACCEPT, REFUSE, BYE,                             // sealed from here
	STATE, STATES, STATUS, UPDATE, PAINT, CHATS, ROSTER, CHOICEASK, CHOICES, PIECEASK, PIECES, NOTICE,
	TYPES
};
inline bool Sealed(int type) { return type >= JOIN && type < TYPES; }

// ---- reading and writing a body ----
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
	void u64(uint64_t v) { bytes(&v, 8); }
	void str(const std::string & s) { u8((uint8_t)(s.size() < 255 ? s.size() : 255)); bytes(s.data(), s.size() < 255 ? s.size() : 255); }
	size_t room() const { return full ? 0 : MAX_BODY - size; }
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
	uint64_t u64() { uint64_t v; bytes(&v, 8); return v; }
	std::string str() {
		char buffer[256];
		size_t n = u8();
		bytes(buffer, n);
		return ok ? std::string(buffer, n) : std::string();
	}
};

// ---- text: names and lines of chat ----
// Printable ASCII only ('$' begins a code of the game's own text), no space at either end, of the length allowed
#undef NAME_MAX   // (<limits.h> has one on POSIX systems)
const size_t NAME_MAX = 16, CHAT_MAX = 160;
inline bool PlainText(const std::string & text, size_t most) {
	if (text.empty() || text.size() > most || text.front() == ' ' || text.back() == ' ') return false;
	for (char c : text)
		if (c < 32 || c > 126 || c == '$') return false;
	return true;
}

// ---- a player as the others see them ----
// What one game tells the others of its player (src/JSRF/Player/NetGhost.cpp has the same)
struct GhostState {
	int   place;       // chapter * 1000 + mission; -1: not in play
	int   character;
	float position[3];
	int   angles[3];
	float root[3];              // the pose: where the first bone is, and how each bone is turned (0x10000 a turn)
	int   bones;
	short rotation[48][3];
	float move[3];              // the body's move of a 60 Hz frame
	int   contact;              // 0: no body to meet; else 1 + the body's kind (1 down, 2 invincible, 3 boosting)
};
const size_t STATE_MOST = 4 + 1 + 12 + 6 + 12 + 1 + 48 * 6 + 12 + 1;

inline void PutState(Writer & w, const GhostState & s) {
	w.u32((uint32_t)s.place);
	w.u8((uint8_t)s.character);
	w.bytes(s.position, sizeof s.position);
	for (int a : s.angles) w.u16((uint16_t)a);
	w.bytes(s.root, sizeof s.root);
	w.u8((uint8_t)s.bones);
	w.bytes(s.rotation, (size_t)s.bones * 6);
	w.bytes(s.move, sizeof s.move);
	w.u8((uint8_t)s.contact);
}

// Only numbers the game can take are let through. The game looks nothing up by them but the character, which is one
// of its 24; the rest are places and angles, and any angle is one.
inline bool GetState(Reader & r, GhostState & s) {
	memset(&s, 0, sizeof s);
	s.place = (int)r.u32();
	s.character = r.u8();
	r.bytes(s.position, sizeof s.position);
	for (int & a : s.angles) a = (int16_t)r.u16();
	r.bytes(s.root, sizeof s.root);
	s.bones = r.u8();
	if (s.bones > 48) return false;
	r.bytes(s.rotation, (size_t)s.bones * 6);
	r.bytes(s.move, sizeof s.move);
	s.contact = r.u8();
	if (!r.ok || s.contact > 4) return false;
	for (float v : s.position)
		if (!(v > -1e6f && v < 1e6f)) return false;
	for (float v : s.root)
		if (!(v > -1e3f && v < 1e3f)) return false;
	for (float v : s.move)
		if (!(v > -100.0f && v < 100.0f)) return false;
	if (s.character > 23 || s.place < -1 || s.place > 99999) s.place = -1;
	return true;
}

// ---- graffiti ----
// A tag is the save data's: its stage (16) and its number in the stage (80); it has up to ten marks. Each mark is
// owned by a painter, a player as the world knows them for good (0: nobody), so that graffiti stays theirs when they
// have gone. A painter's graffiti is one of each of the five sizes: one of the 150 the disc has, by its number, or one
// the player drew, which is its picture (the compressed texture as the game keeps it) named by a hash of it.
const int PAINT_TAGS = 16 * 80, PAINT_MARKS = 10, SIZES = 5, DISC_TAGS = 150;
const size_t PICTURE[SIZES] = { 0x4000, 0x4000, 0x18000, 0x20000, 0x40000 };
const size_t PIECE = 1024;

// What the game is told of a painter's graffiti (src/JSRF/Graffiti/NetGraffiti.cpp has the same)
struct Choice {
	uint8_t  tag[SIZES];     // of each size, the disc's number,
	uint8_t  custom;         // or (a bit for each size) the player's own picture,
	uint8_t  unused[2];
	uint64_t hash[SIZES];    // which is this one
};

inline void PutChoice(Writer & w, const Choice & c) {
	w.u8(c.custom);
	w.bytes(c.tag, SIZES);
	for (uint64_t hash : c.hash) w.u64(hash);
}

// (a number the disc does not have becomes the first of its size's)
inline void GetChoice(Reader & r, Choice & c) {
	static const uint8_t first[SIZES] = { 0, 0x1C, 0x38, 0x54, 0x70 };
	memset(&c, 0, sizeof c);
	c.custom = r.u8() & ((1 << SIZES) - 1);
	r.bytes(c.tag, SIZES);
	for (uint64_t & hash : c.hash) hash = r.u64();
	for (int s = 0; s < SIZES; s++)
		if (c.tag[s] >= DISC_TAGS) c.tag[s] = first[s];
}

inline uint64_t PictureHash(const uint8_t * bytes, size_t size) {
	uint8_t full[8];
	crypto_blake2b(full, sizeof full, bytes, size);
	uint64_t hash;
	memcpy(&hash, full, 8);
	return hash ? hash : 1;
}

// ---- sealing ----
// One end of a session: its key, and the numbers of the packets each way. The game's packets are numbered on their
// own and the server's on their own (the nonce's first byte says which way), so that no number is used twice with the
// key; one received again, or older than the 64 before the newest, is dropped.
struct Link {
	uint8_t key[32] = {};
	uint32_t session = 0;
	bool server = false;                        // this end is the server's
	uint64_t sent = 0, highest = 0, seen = 0;   // the last number sent; the highest received, and which of the 64 before it
};

inline void Header(uint8_t * packet, Type type, uint32_t session) {
	memcpy(packet, &MAGIC, 4);
	packet[4] = (uint8_t)type;
	packet[5] = (uint8_t)PROTOCOL;
	packet[6] = packet[7] = 0;
	memcpy(packet + 8, &session, 4);
}

// Whether a packet is of this protocol: its kind, else 0
inline int Kind(const uint8_t * packet, size_t size) {
	if (size < HEADER || size > MAX_PACKET || memcmp(packet, &MAGIC, 4) || packet[5] != PROTOCOL) return 0;
	return packet[4] > 0 && packet[4] < TYPES ? packet[4] : 0;
}

inline uint32_t SessionOf(const uint8_t * packet) {
	uint32_t session;
	memcpy(&session, packet + 8, 4);
	return session;
}

// The whole packet of a sealed body, written to packet; its size
inline size_t Seal(Link & l, uint8_t * packet, Type type, const uint8_t * body, size_t size) {
	Header(packet, type, l.session);
	uint64_t counter = ++l.sent;
	memcpy(packet + HEADER, &counter, 8);
	uint8_t nonce[24] = { (uint8_t)(l.server ? 1 : 2) };
	memcpy(nonce + 8, &counter, 8);
	crypto_aead_lock(packet + HEADER + 8, packet + HEADER + 8 + size, l.key, nonce, packet, HEADER + 8, body, size);
	return HEADER + SEALED + size;
}

// Opens a sealed packet in place: the body is then at packet + HEADER, of bodySize bytes
inline bool Open(Link & l, uint8_t * packet, size_t size, size_t & bodySize) {
	if (size < HEADER + SEALED) return false;
	uint64_t counter;
	memcpy(&counter, packet + HEADER, 8);
	if (counter == 0) return false;
	if (counter <= l.highest) {
		uint64_t back = l.highest - counter;
		if (back >= 64 || (l.seen >> back & 1)) return false;
	}
	uint8_t nonce[24] = { (uint8_t)(l.server ? 2 : 1) };   // the other end's way
	memcpy(nonce + 8, &counter, 8);
	bodySize = size - HEADER - SEALED;
	uint8_t plain[MAX_PACKET];
	if (crypto_aead_unlock(plain, packet + size - 16, l.key, nonce, packet, HEADER + 8, packet + HEADER + 8, bodySize)) return false;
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

// The session's key, the same at both ends: of the game's key and both of the server's
inline void SessionKey(const uint8_t lasting[32], const uint8_t fresh[32], const uint8_t game[32],
                       const uint8_t secretA[32], const uint8_t secretB[32], uint8_t key[32]) {
	uint8_t mix[32 * 5] = {};
	memcpy(mix, secretA, 32);
	memcpy(mix + 32, secretB, 32);
	memcpy(mix + 64, game, 32);
	memcpy(mix + 96, lasting, 32);
	memcpy(mix + 128, fresh, 32);
	crypto_blake2b(key, 32, mix, sizeof mix);
	crypto_wipe(mix, sizeof mix);
}

// What WELCOME proves: that the server holds the key the session's is of
inline void WelcomeProof(const uint8_t key[32], uint32_t session, uint8_t out[16]) {
	uint8_t text[12] = { 'w', 'e', 'l', 'c', 'o', 'm', 'e', 0 };
	memcpy(text + 8, &session, 4);
	crypto_blake2b_keyed(out, 16, key, 32, text, sizeof text);
}

// A painter for good: a hash of the secret a game keeps (the server never has the secret itself)
inline void PainterKey(const uint8_t secret[32], uint8_t out[16]) {
	crypto_blake2b_keyed(out, 16, (const uint8_t *)"jet2 painter", 12, secret, 32);
}

inline std::string Hex(const uint8_t * bytes, size_t n) {
	static const char digits[] = "0123456789abcdef";
	std::string s;
	for (size_t i = 0; i < n; i++) s += digits[bytes[i] >> 4], s += digits[bytes[i] & 15];
	return s;
}

inline bool FromHex(const std::string & text, uint8_t * bytes, size_t n) {
	if (text.size() != n * 2) return false;
	for (size_t i = 0; i < n; i++) {
		int v = 0;
		for (int k = 0; k < 2; k++) {
			char c = text[i * 2 + k];
			int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
			if (d < 0) return false;
			v = v * 16 + d;
		}
		bytes[i] = (uint8_t)v;
	}
	return true;
}

}  // namespace wire
