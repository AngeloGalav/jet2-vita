#pragma once
// Someone is using this to attack our online server with fake clients. We never agreed to it.
//
// The online world's packets: what the game (host/online.cpp) and the world's server say to each
// other, and how they are sealed. Both compile this file, the game on Windows and the server on Linux or Windows.
//
// Every packet is a header and a body. The header is the packet's kind, the protocol's number and the session it
// belongs to. HELLO, WELCOME, INFOASK and INFO are open; everything else is sealed: encrypted and signed with the
// session's key (XChaCha20-Poly1305, host/monocypher.cpp), numbered, and dropped unless it opens, which nobody but
// the two ends can make it do. The key comes of an exchange (X25519) between the game's key for this session and two
// of the server's: the one it keeps for good, which a game may check, and one made for the session.
#include <map>
#include <stdint.h>
#include <string.h>
#include <string>
#include "monocypher.h"

namespace wire {

const uint32_t MAGIC = 0x3153324A;   // "J2S1"
const int PROTOCOL = 13;
const int DEFAULT_PORT = 52277;
const size_t HEADER = 12, SEALED = 8 + 16, MAX_PACKET = 1200, MAX_BODY = MAX_PACKET - HEADER - SEALED;
const size_t HELLO_SIZE = 160;       // a HELLO is padded to this, so that no answer is longer than what was asked
const int MOST_PLAYERS = 64;
const int SHOWN = 24;                // the others a player is sent at most: the nearest in their stage

enum Type : uint8_t {
	HELLO = 1, WELCOME, INFOASK, INFO,                     // open
	JOIN, ACCEPT, REFUSE, BYE,                             // sealed from here
	STATE, STATES, STATUS, UPDATE, PAINT, CHATS, ROSTER, CHOICEASK, CHOICES, PIECEASK, PIECES, NOTICE, EVENT,
	ITEMS,
	LINK, SAVE,                                            // (0.9.16: a server before it drops them unread)
	CLOCK, DID,                                            // the server's clock, and what a player did that the others must know now (below)
	SKIN, SKINASK, SKINS,                                  // skins (below); older servers drop these
	TYPES
};
inline bool Sealed(int type) { return type >= JOIN && type < TYPES; }

// ---- a player on more than one device ----
// A player is the secret their game keeps (save/online.key), so the same secret on another device is the same player
// there: their gangs, cash and graffiti in the world, and the story's save. The launcher's Link page asks the server
// for a code (LINK_MAKE, with the secret, as JOIN has it): eight digits, good for LINK_SECONDS, which the server keeps
// with the secret and no longer. The code typed into the launcher of the other device (LINK_TAKE) is answered with that
// secret, which that device keeps in place of its own from then on (the old one is kept beside it, online.key.old).
//
// The story's save follows the secret: the server keeps one file for each (SAVE), the game's JSRFDATA.SAV as it is,
// with a revision that goes up by one each time it is written. A game asks what is there (SAVE_ASK), fetches it a
// piece at a time (SAVE_GET), or sends its own (SAVE_PUT) saying which revision it had taken: the server takes one that
// was made of the revision it has, and says what it has to one that was not. Which of two saves that were both played
// on is kept is the game's to say (host/sync.cpp): its weight is how long it has been played.
//
// Both are a session's that has not joined (host/vault.h): nobody has to be in the world, or ever go there.
enum { LINK_MAKE = 1, LINK_TAKE };
enum { SAVE_ASK = 1, SAVE_GET, SAVE_PUT };   // (the answers: SAVE_ASK what the server has, SAVE_GET a piece of it, SAVE_PUT a piece taken)
const int LINK_SECONDS = 600;
const size_t LINK_CODE = 8, SAVE_MOST = 0x20000;
// The code as it is typed: its digits, whatever else was typed with them left out
inline std::string LinkCode(const std::string & typed) {
	std::string code;
	for (char c : typed)
		if (c >= '0' && c <= '9') code += c;
	return code;
}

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

// ---- the server's clock ----
// Every game keeps the server's clock, so that it knows how long ago another game made what it hears of. A game asks
// (CLOCK: its own clock, in milliseconds) and the server answers at once with what it was given and its own clock then,
// in microseconds since it started. Of the answers, the one that took the least time there and back says best where
// the server's clock is: halfway through that time (host/online.cpp's ClockHeard). A player's state is stamped with
// the server's clock as their game reckons it.
//
// ---- what a player does to the others ----
// What a player does that the others have to know of at once (a back sprayed, a ram, a bomb, a pickup taken: Item,
// below) is sent by itself the moment it is done (DID: how many, then each with its number), and again every
// DID_AGAIN seconds until the server says it has it (DID back: the number of the last it took). The server tells the
// others of the place then and there (ITEMS), and again with its updates for those that were lost.
const double DID_AGAIN = 0.05;
const int ITEMS_AT_ONCE = 0x80;   // of ITEMS' count: these are sent the moment they came, not with the updates

// ---- text: names and lines of chat ----
// Printable ASCII only ('$' begins a code of the game's own text), no space at either end, of the length allowed
#undef NAME_MAX   // (<limits.h> has one on POSIX systems)
const size_t NAME_MAX = 16, CHAT_MAX = 160;
// (dollars: a line of the server's own, which may name a sum; whoever draws it writes the sign as the game's text has it)
inline bool PlainText(const std::string & text, size_t most, bool dollars = false) {
	if (text.empty() || text.size() > most || text.front() == ' ' || text.back() == ' ') return false;
	for (char c : text)
		if (c < 32 || c > 126 || (c == '$' && !dollars)) return false;
	return true;
}

// ---- a player as the others see them ----
// What one game tells the others of its player (src/JSRF/Player/NetGhost.cpp has the same)
// A race of the online world is its players' alone, RACE_MOST of them at the most, as a Tagger's Tag is. /race takes how
// many laps it is (/race 5, /race chuo 5): LAPS_USUAL where it is not said, LAPS_MOST at the most, and one on a track
// that does not come round.
const int LAPS_USUAL = 2, LAPS_MOST = 5;
const int RACE_MOST = 16;   // the players of an event

// What a player did with the things of a race, which the others in the place have to know of. Each game has its own
// pickups and its own bombs: one tells what became of its own, the server tells the others of the place, and each of
// them does the same to its own. kind 1: a pickup taken (a: the mission's list, b: which of it). 2: a bomb or a mine
// went off at a place; victim is the slot of the player it went off at, 0 for nobody. 3: a mine was laid at a place.
// 4: a Tagger's Tag (below): the player sprayed the tag on the back of another, victim: at[0] frames of paint, of the
// at[1] that back takes in all. The server keeps what each back has left, and tells everyone with the event.
// 5: the player buys something with their cash (below): a is what kind of thing, b which.
// 6: the player rammed another, victim, with a boost dash: who is knocked down in their own game, as the versus
// game's is (the rammer's game pushes its player out of the other before the two overlap in the victim's).
// 7: the server's own doing, on an admin's word (server.cpp's Command), which it takes from no game and which comes
// from no player's slot: a is what (ADMIN_, below), victim whom it is for (0: everyone in the place), at where.
enum { ITEM_TAKEN = 1, ITEM_BLAST, ITEM_MINE, ITEM_TAGGED, ITEM_BUY, ITEM_RAM, ITEM_ADMIN };
// What an admin does to the players of a place. A drop is pickups thrown out from a place, as an enemy's are, which
// every game there has for its own player: a is ADMIN_DROP and the pickup's kind (a can, five cans, a red can of
// health, a box of the versus games' items), b how many (DROP_MOST at the most), and with DROP_ROUND each game throws
// them from where its own player is. A bomb goes off at the one it is for and a mine is laid at the place, as a
// race's; a slap knocks them down as a boost dash does; a power is ten seconds of b (the versus items' invincibility,
// or invisibility); a fill is all the cans and health they can have; a move puts them at the place,
// in the stage they are in (b 0) or in another of the world (b: 1 and its mission), where their game takes them.
enum { ADMIN_DROP = 0, ADMIN_BOMB = 8, ADMIN_MINE, ADMIN_SLAP, ADMIN_POWER, ADMIN_FILL, ADMIN_MOVE };
enum { DROP_CAN = 0, DROP_CANS = 1, DROP_HEALTH = 2, DROP_BOX = 5, DROP_MOST = 20, DROP_ROUND = 0x80 };
enum { POWER_INVINCIBLE, POWER_INVISIBLE };
struct Item { uint8_t kind, a, b, victim; float at[3]; };
inline void PutItem(Writer & w, const Item & e) { w.u8(e.kind); w.u8(e.a); w.u8(e.b); w.u8(e.victim); w.bytes(e.at, sizeof e.at); }
inline bool GetItem(Reader & r, Item & e) {
	e.kind = r.u8(); e.a = r.u8(); e.b = r.u8(); e.victim = r.u8();
	r.bytes(e.at, sizeof e.at);
	for (float v : e.at)
		if (!(v > -1e6f && v < 1e6f)) return false;
	return r.ok && e.kind >= ITEM_TAKEN && e.kind <= ITEM_ADMIN && e.victim <= MOST_PLAYERS;
}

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
	float velocity[3];          // how fast the player goes, in units a second, as their game had them last
	int   leap;                 // a count of the times the player was put somewhere (a door, a fall, a start): not skated there
	int   lap, section;         // in a race: the laps done and the gate of the track's path next,
	float gate;                 // and how far that gate is
	// When it was made, in milliseconds of the server's clock as its game reckons it (CLOCK). The states come as the
	// net lets them, late by this much and that, and one may come twice: a game puts each where its stamp says, and
	// shows the player where they are now, gone on from there as they were going. (Not in a file of states: stamped false.)
	uint32_t stamp;
};
const size_t STATE_MOST = 4 + 4 + 1 + 12 + 6 + 12 + 1 + 48 * 6 + 12 + 1 + 12 + 1 + 1 + 2 + 4;

inline void PutState(Writer & w, const GhostState & s, bool stamped = true) {
	if (stamped) w.u32(s.stamp);
	w.u32((uint32_t)s.place);
	w.u8((uint8_t)s.character);
	w.bytes(s.position, sizeof s.position);
	for (int a : s.angles) w.u16((uint16_t)a);
	w.bytes(s.root, sizeof s.root);
	w.u8((uint8_t)s.bones);
	w.bytes(s.rotation, (size_t)s.bones * 6);
	w.bytes(s.move, sizeof s.move);
	w.u8((uint8_t)s.contact);
	w.bytes(s.velocity, sizeof s.velocity);
	w.u8((uint8_t)s.leap);
	w.u8((uint8_t)s.lap);
	w.u16((uint16_t)s.section);
	w.bytes(&s.gate, sizeof s.gate);
}

// Only numbers the game can take are let through. The game looks nothing up by them but the character, which is one
// of its 24; the rest are places, angles and speeds, and any angle is one.
inline bool GetState(Reader & r, GhostState & s, bool stamped = true) {
	memset(&s, 0, sizeof s);
	if (stamped) s.stamp = r.u32();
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
	r.bytes(s.velocity, sizeof s.velocity);
	s.leap = r.u8();
	s.lap = r.u8();
	s.section = r.u16();
	r.bytes(&s.gate, sizeof s.gate);
	if (!r.ok || s.contact > 4) return false;
	for (float v : s.position)
		if (!(v > -1e6f && v < 1e6f)) return false;
	for (float v : s.root)
		if (!(v > -1e3f && v < 1e3f)) return false;
	for (float v : s.move)
		if (!(v > -100.0f && v < 100.0f)) return false;
	for (float & v : s.velocity)
		if (!(v > -5000.0f && v < 5000.0f)) v = 0;
	if (!(s.gate >= 0 && s.gate < 1e6f)) s.gate = 0;
	if (s.character > 23 || s.place < -1 || s.place > 99999) s.place = -1;
	return true;
}

// ---- graffiti ----
// A tag is the save data's: its stage (16) and its number in the stage (80); it has up to ten marks. Each mark is
// owned by a painter, a player as the world knows them for good (0: nobody), so that graffiti stays theirs when they
// have gone. A painter's graffiti is one of each of the five sizes: one of the 150 the disc has, by its number, or one
// the player drew, which is its picture (the compressed texture as the game keeps it) named by a hash of it.
const int PAINT_TAGS = 16 * 80, PAINT_MARKS = 10, SIZES = 5, DISC_TAGS = 150;
// Picture kinds for PIECEASK/PIECES: the five graffiti sizes, skin textures (512x512 DXT1 or DXT3), then a custom
// model's .dat and .bin, whose sizes vary (the skin names them)
const int SKIN_PLAIN = SIZES, SKIN_ALPHA = SIZES + 1, MODEL_DAT = SIZES + 2, MODEL_BIN = SIZES + 3, KINDS = SIZES + 4;
const unsigned SKIN_SIDE = 512;
const size_t PICTURE[KINDS] = { 0x4000, 0x4000, 0x18000, 0x20000, 0x40000, 0x20000, 0x40000, 4u << 20, 2u << 20 };   // models: at most
const size_t PIECE = 1024;
inline bool ModelKind(int kind) { return kind == MODEL_DAT || kind == MODEL_BIN; }
inline bool PictureBytesOk(int kind, size_t bytes) {
	return kind >= 0 && kind < KINDS && (ModelKind(kind) ? bytes >= 0x20 && bytes <= PICTURE[kind] : bytes == PICTURE[kind]);
}

// What the game is told of a painter's graffiti (src/JSRF/Graffiti/NetGraffiti.cpp has the same)
struct Choice {
	uint8_t  tag[SIZES];     // of each size, the disc's number,
	uint8_t  custom;         // or (a bit for each size) the player's own picture; and CHOSEN,
	uint8_t  unused[2];
	uint64_t hash[SIZES];    // which is this one
};

// Of custom: the graffiti are the ones the player has for this gang, picked by them or drawn for them at random the
// first time they came online in it (Graffiti/NetGraffiti.cpp). A choice without it is from before, and is drawn again.
const uint8_t CHOSEN = 0x80;

inline void PutChoice(Writer & w, const Choice & c) {
	w.u8(c.custom);
	w.bytes(c.tag, SIZES);
	for (uint64_t hash : c.hash) w.u64(hash);
}

// (a number the disc does not have becomes the first of its size's)
inline void GetChoice(Reader & r, Choice & c) {
	static const uint8_t first[SIZES] = { 0, 0x1C, 0x38, 0x54, 0x70 };
	memset(&c, 0, sizeof c);
	c.custom = r.u8() & (CHOSEN | ((1 << SIZES) - 1));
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

// ---- the gangs ----
// The world is fought over by three gangs, and a player picks one the first time they come online, for good. A mark is the gang's its
// painter sprayed it for, for good, whatever gang they are in later, until it is sprayed over. Any graffiti is any
// gang's to spray (a player has those they bought: the cash, below); each gang has one of each size for its own, which
// its players have from the start (SignatureTag).
const int GANGS = 3;   // 1 to 3; 0: none
// A player of the world is one of the PERSONAS their game's secret has there: each has a gang of its own, picked once,
// and its own cash, reputation and graffiti. A game says which it joins as (JOIN), and is told of them all (ACCEPT).
const int PERSONAS = 3;
struct Gang { const char * name, * the; uint32_t colour; };   // (the: in a sentence)
const Gang GANG[GANGS + 1] = {
	{ "No gang", "no gang", 0xFFFFFF }, { "Poison Jam", "Poison Jam", 0xE868FF },
	{ "Immortals", "the Immortals", 0xFFB020 }, { "Noise Tanks", "the Noise Tanks", 0x50F070 },
};

// The gang of one of the disc's graffiti (the story's own after the 140th are nobody's)
inline int GangOfTag(int tag) {
	static const char * const gangs[SIZES] = {
		"0133231323311221212323321112",
		"0232223231232311121313331211",
		"0222312232211333213231311113",
		"0222231132131332312122133311",
		"0131222332121132231112123333",
	};
	return tag >= 0 && tag < SIZES * 28 ? gangs[tag / 28][tag % 28] - '0' : 0;
}

// The gang's own graffiti of each size, as it has in the story: the pictures of its row of the disc's graffiti
// textures of the chapters it is met in (Media/Mark/PRESS: Poison Jam's of chapter 1, the Immortals' of 4, the Noise
// Tanks' of 8), each found among the board's (Media/Mark/TEX), where it is the same picture. But the Immortals' second
// size, which the disc has as the board's next picture, a face that is none of theirs: theirs is the gold horn before it
inline int SignatureTag(int gang, int size) {
	static const uint8_t signature[GANGS + 1][SIZES] = {
		{ 0x00, 0x1C, 0x38, 0x54, 0x70 }, { 0x18, 0x34, 0x4D, 0x5A, 0x7C }, { 0x0D, 0x20, 0x41, 0x58, 0x75 }, { 0x13, 0x2F, 0x4A, 0x59, 0x77 },
	};
	return signature[gang][size];
}

// The world to be had: how many marks each tag has (as a character, from '0'; nothing after a stage's last). The first
// three tags of a stage are not graffiti to cover (getTotalTagCount in Stage/CSysTagManager.cpp) and count for nobody.
// Taken from the game in each mission of the world (chapter 9's), where every stage has the same in all of its missions.
const int STAGES = 16, STAGE_TAGS = PAINT_TAGS / STAGES;
inline int MarksOf(int tag) {
	static const char * const marks[STAGES] = {
		"",
		"",
		"000111111111313330000111111111111111336336:001110001110000:0000600030:063",
		"0001111166311:6:36311336:36630111000:00100111101311111100101111060000006",
		"0000600306366000000031113:1111003130060000006303000331111113606011111366",
		"00001013000131111613131111133033666:136136310611:113:::6033:3",
		"00011111111:6:311111311611311666:61000000000060111111311116060006000000101106:1",
		"000111111110010061101033363111131",
		"00011:11111:1:1316060160:36303311:31113011013013000:130600006300010030031166006",
		"0001111116333311113661111100::611",
		"00036003011133303100000000000603:361:311331:3111661636000613111113111",
		"000311111300111011111113111133636:63111663611006:113:16:33103611113361311",
		"00013::1311131161::1611:130131136",
		"",
		"00013:0301101111311116:111111106",
		"0000061111:333:36666601306666611036666636660:336:",
	};
	const char * stage = marks[tag / STAGE_TAGS];
	size_t n = (size_t)(tag % STAGE_TAGS);
	return n < strlen(stage) ? stage[n] - '0' : 0;
}

// Who a mark is drawn and held for, as one number: a painter, and the gang they sprayed it for
const uint32_t OWNER_GANGS = GANGS + 1;
inline uint32_t OwnerOf(int painter, int gang) { return painter ? (uint32_t)painter * OWNER_GANGS + (uint32_t)gang : 0; }

// How many marks of a stage (or of the world: -1) each gang has ([0]: painted, but no gang's), and how many there are
struct Territory { int marks[GANGS + 1], total; };
template <class Paint> inline Territory TerritoryOf(const Paint * paint, int stage) {
	Territory t = {};
	for (int tag = stage < 0 ? 0 : stage * STAGE_TAGS; tag < (stage < 0 ? PAINT_TAGS : (stage + 1) * STAGE_TAGS); tag++) {
		int marks = MarksOf(tag);
		t.total += marks;
		for (int m = 0; m < marks; m++)
			if (paint[tag].owner[m]) t.marks[paint[tag].gang[m]]++;
	}
	return t;
}

// ---- reputation ----
// What a player has to show for their part in the world, a number over their name. Ten for each event they have won
// against another player (a race, a Tagger's Tag),
// which the server keeps with the painter for good (ROSTER tells each player's wins); and, for as long as it holds,
// what their gang has: a point for each hundredth of the world's marks that are the gang's, and ten for each stage
// whose marks are all the gang's. A player in another gang the next time has that gang's.
template <class Paint> inline int Reputation(const Paint * paint, int gang, int wins) {
	int reputation = wins * 10;
	if (gang < 1 || gang > GANGS) return reputation;
	Territory world = TerritoryOf(paint, -1);
	if (world.total) reputation += (int)(100.0 * world.marks[gang] / world.total + 0.5);
	for (int stage = 0; stage < STAGES; stage++) {
		Territory t = TerritoryOf(paint, stage);
		if (t.total && t.marks[gang] == t.total) reputation += 10;
	}
	return reputation;
}

// ---- cash ----
// What a player has in the world, kept by the server with the painter: cash, and what they bought with it. Everyone
// begins with nothing (CASH_START), and has of the gang they are in its own character (GangCharacter) and its own
// graffiti of each size (SignatureTag). The other characters and every other graffiti of the board are bought (ITEM_BUY),
// dearer the later the story gives them; a graffiti bought is theirs in whatever gang they are. Cash comes of the war (a tag
// made all one's gang's pays the one who finished it CASH_MARK for each of its marks) and of events. A race pays by
// the lap (RacePrize): the more laps it has the more it pays, by the place among all who raced, and something to
// everyone who stayed to its end; a Tagger's Tag pays what a race of TAG_LAPS laps does. And
// there are the bets.
// A bet (/bet 200, while an event gathers): the first names the stake, anyone else in the event may match it, and the
// one of them who ends before the others who bet has it all, whoever won the event.
const int YOYO = 6, CHARACTERS = 24, BOARD_TAGS = SIZES * 28;
const uint32_t CASH_START = 0, CASH_MARK = 1, CASH_MOST = 100000000;
enum { BUY_CHARACTER, BUY_TAG };
struct Account { uint32_t cash, characters; uint8_t tags[(BOARD_TAGS + 7) / 8]; };

// Beat, Corn, Gum, Combo, Rhyth, Soda, Yoyo, NT-3000, Garam, Boogie, Cube, Love Shockers, Poison Jam, Noise Tank,
// Immortals, Doom Riders, Rapid 99, Pots, Gouji, Roboy, Clutch, Jazz, A.KU.MU, Zero Beat: the GGs as they join in the
// story, then the rival gangs, then those the story has last or the versus game alone. A price is for the look of
// one more than for how they skate (the disc's numbers differ little: how fast they gather speed and turn, their
// health, their cans): the GGs one begins the story with are cheap, the rare ones dear, and Gum and Pots the dearest of all.
// The Love Shockers, who are the Immortals in every number, and Combo, who is Poison Jam in every number, cost one
// race won: whoever is not in a gang has its own character's like
// A gang's own character (Poison Jam, Noise Tank, Immortals) is its players' alone, for as long as they are in it:
// nobody buys one (its price is 0), and one bought before that was so is no longer its buyer's (the server gave them
// what they paid: GANG_PAID). The gang it is the own character of, or 0
inline int GangOfCharacter(int character) { return character == 12 ? 1 : character == 14 ? 2 : character == 13 ? 3 : 0; }
const uint32_t GANG_PAID[4] = { 0, 500, 150, 500 };   // by the gang: what its character cost while it was sold
inline int CharacterPrice(int character) {
	if (GangOfCharacter(character)) return 0;
	static const uint16_t price[CHARACTERS] = { 100, 100, 2000, 50, 200, 200, 100, 1000, 200, 1000, 500, 50, 500, 500,
	                                            150, 500, 500, 2000, 1000, 500, 200, 200, 1500, 1500 };
	return character >= 0 && character < CHARACTERS ? price[character] : 0;
}
// The character a gang's players have from the start, who is the gang's own (Yoyo for one in no gang)
inline int GangCharacter(int gang) {
	static const int own[GANGS + 1] = { YOYO, 12, 14, 13 };
	return gang >= 1 && gang <= GANGS ? own[gang] : YOYO;
}
inline bool OwnsCharacter(const Account & a, int character, int gang) {
	return character == GangCharacter(gang) || (character >= 0 && character < CHARACTERS && !GangOfCharacter(character) && (a.characters >> character & 1));
}

// A graffiti of the board, for a player of a gang: free when it is the gang's own; else by its size and how far down
// the board it is
inline bool FreeTag(int tag, int gang) {
	return tag < 0 || tag >= BOARD_TAGS || (gang >= 1 && gang <= GANGS && SignatureTag(gang, tag / 28) == tag);
}
inline int TagPrice(int tag) { return tag < 0 || tag >= BOARD_TAGS ? 0 : (25 * (1 + tag / 28) + 5 * (tag % 28)) / 2; }
inline bool OwnsTag(const Account & a, int tag, int gang) { return FreeTag(tag, gang) || (a.tags[tag >> 3] >> (tag & 7) & 1); }

// ---- skins ----
// SKIN: a game's current skin (character, then kind + hash per texture, hash 0 = none), sent every few seconds.
// SKINASK: a list of slots; SKINS: slot + skin for each. Textures are fetched like graffiti pictures.
// A custom model replaces the textures: model[0] is its .dat. model[1] is always 0: the disc's .bin animates it.
const int SKIN_MOST = 4, SKIN_NONE = 255;
struct Skin {
	uint8_t character = SKIN_NONE;
	uint8_t kind[SKIN_MOST] = {};
	uint64_t hash[SKIN_MOST] = {};
	uint64_t model[2] = {};
	uint32_t modelBytes[2] = {};
};
inline bool operator==(const Skin & a, const Skin & b) {
	return a.character == b.character && !memcmp(a.kind, b.kind, sizeof a.kind) && !memcmp(a.hash, b.hash, sizeof a.hash) &&
	       !memcmp(a.model, b.model, sizeof a.model) && !memcmp(a.modelBytes, b.modelBytes, sizeof a.modelBytes);
}
inline void PutSkin(Writer & w, const Skin & s) {
	w.u8(s.character);
	for (int i = 0; i < SKIN_MOST; i++) w.u8(s.kind[i]), w.u64(s.hash[i]);
	for (int i = 0; i < 2; i++) w.u64(s.model[i]), w.u32(s.modelBytes[i]);
}
// Players' own models are sent (host/modelcheck.h checks them)
const bool MODELS_ONLINE = true;

inline void GetSkin(Reader & r, Skin & s) {
	s = Skin();
	s.character = r.u8();
	if (s.character >= CHARACTERS) s.character = SKIN_NONE;
	for (int i = 0; i < SKIN_MOST; i++) {
		s.kind[i] = r.u8(), s.hash[i] = r.u64();
		if ((s.kind[i] != SKIN_PLAIN && s.kind[i] != SKIN_ALPHA) || !s.hash[i] || s.character == SKIN_NONE) s.kind[i] = 0, s.hash[i] = 0;
	}
	for (int i = 0; i < 2; i++) s.model[i] = r.u64(), s.modelBytes[i] = r.u32();
	for (int i = 0; i < 2; i++)
		if (!MODELS_ONLINE || !s.model[i] || !PictureBytesOk(MODEL_DAT + i, s.modelBytes[i]) || s.character == SKIN_NONE) s.model[i] = 0, s.modelBytes[i] = 0;
	s.model[1] = 0, s.modelBytes[1] = 0;   // (no .bin is sent: the disc's animates the model)
	if (s.model[0])
		for (int i = 0; i < SKIN_MOST; i++) s.kind[i] = 0, s.hash[i] = 0;
}

// ---- events ----
// A versus game played in the world: someone starts it (/race), everyone is told and has thirty seconds to join, those who did
// go to its arena together, and are sent back where they were when it is over. One at a time. The server says how it
// stands ten times a second (EVENT); a game says with its STATUS whether its player is in and how far they have come.
enum EventPhase : uint8_t {
	EVENT_NONE, EVENT_GATHER,   // thirty seconds to join
	EVENT_TRAVEL,               // the racers load the arena
	EVENT_COUNT,                // all there: held at the start
	EVENT_PLAY, EVENT_RESULTS
};
// A race: its track's mission in chapter 9 (src/JSRF/Mission/NetDoors.cpp, which has the file each is made of), the word
// /race takes for it, its name, its laps and how many places its line has. Every race the disc has a path for: the six
// of the versus game's City Rush (three laps, as its own missions say), the story's race down Dogenzaka Hill and the two of the Test Runs' Jet Dashes
// that are a course of their own (Dogenzaka Hill's and Highway Zero's are those two tracks over again), which are run once
// from one end to the other.
struct Arena { int mission; const char * key, * name; int laps, grid; };   // laps: the disc's own, 1 where the track does not come round (a race's are the event's: EVENT)
const Arena RACES[] = {
	{ 82, "expo", "the Rokkaku Expo track", 3, 4 },
	{ 83, "sewage", "the Sewage Facility track", 3, 4 },
	{ 87, "stadium", "Rokkaku Expo Stadium", 3, 4 },
	{ 88, "chuo", "Chuo Street", 3, 4 },
	{ 89, "bottom", "the Bottom point of Sewage Facility", 3, 4 },
	{ 91, "highway", "Highway Zero", 3, 4 },
	{ 92, "dogenzaka", "Dogenzaka Hill", 3, 4 },
	{ 98, "kibogaoka", "Kibogaoka Hill (Jet Dash)", 3, 1 },
	{ 99, "dino", "Sky Dinosaurian Square (Jet Dash)", 1, 1 },
};
const int RACE_COUNT = sizeof RACES / sizeof *RACES;
// What a race pays a player who stayed to its end: the place they finished in, 0 if they did not finish. alone: no
// other player was in it, only bots. One who went less than RACE_IDLE in all of it only stood
// there: nothing, and they are nobody's other player
const float RACE_IDLE = 1000;
inline uint32_t RacePrize(int place, bool alone, int laps) {
	uint32_t lap = place == 0 ? 5 : place == 1 ? 25 : place == 2 ? 20 : place == 3 ? 15 : 10;
	if (alone && lap > 15) lap = 15;   // (so that the second is not paid more than the first)
	return lap * (uint32_t)laps;
}
const int TAG_LAPS = 2;   // a Tagger's Tag's prizes are those of a race of so many laps
inline int RaceOfMission(int mission) {   // by the mission's number in chapter 9, or -1
	for (int i = 0; i < RACE_COUNT; i++)
		if (RACES[i].mission == mission) return i;
	return -1;
}
// The stages of the world, by the mission of each that a player comes into it by and the word the chat takes for it:
// the Garage, the story's own and the versus game's three parks. /go takes a player to one, where the game
// begins there (the game's own: host/online.cpp); a Tagger's Tag is played in any but the Garage (WORLD_STAGE_FIRST on)
// (tag: the mission of chapter 9 a Tagger's Tag in that stage is played in, the stage with its cans and no more, which
// nobody of the world is in: Mission/NetDoors.cpp makes it)
struct WorldStage { int mission; const char * word, * name; int tag; };
const WorldStage WORLD_STAGE[] = {
	{ 0, "garage", "the Garage", 0 },
	{ 10, "shibuya", "Shibuya Terminal", 17 }, { 15, "chuo", "Chuo Street", 18 }, { 20, "dogenzaka", "Dogenzaka Hill", 23 },
	{ 25, "hikage", "Hikage Street", 28 }, { 30, "rokkaku", "Rokkaku-dai Heights", 33 }, { 35, "sewage", "the Sewage Facility", 38 },
	{ 40, "kibogaoka", "Kibogaoka Hill", 43 }, { 45, "bottom", "the bottom point of the Sewage Facility", 48 },
	{ 50, "fortified", "the fortified residential zone", 53 }, { 55, "99th", "99th Street", 58 },
	{ 60, "dino", "Sky Dinosaurian Square", 63 }, { 65, "expo", "the Rokkaku Expo Stadium site", 68 }, { 70, "highway", "Highway Zero", 73 },
	{ 75, "skyscraper", "the skyscraper district", 78 },
	{ 81, "showa", "Showa Park", 79 }, { 84, "raden", "Raden Park", 93 }, { 86, "tsuzura", "Tsuzura Park", 96 },   // (the versus game's)
};
const int WORLD_STAGES = sizeof WORLD_STAGE / sizeof *WORLD_STAGE, WORLD_STAGE_FIRST = 1;
// The stage of the world that a mission is a Tagger's Tag's of, or -1
inline int TagStageOf(int mission) {
	for (int i = WORLD_STAGE_FIRST; i < WORLD_STAGES; i++)
		if (WORLD_STAGE[i].tag == mission) return WORLD_STAGE[i].mission;
	return -1;
}
// Where a player is, as UPDATE tells everyone of everyone: their mission of the world (chapter 9's), or NOWHERE
const int NOWHERE = 255;
// The piece of the pause screen's map of the whole city that a mission of the world is on: the story's stages in the
// game's order of them (0 to 13), the Garage (22); an arena is on the piece of the stage it is in, and the three parks,
// which the city's map has no piece for, are the Garage's, where their doors are. -1: none
inline int CityPiece(int mission) {
	if (TagStageOf(mission) >= 0) mission = TagStageOf(mission);
	if (mission == 0 || mission == 81 || mission == 84 || mission == 86) return 22;
	if (mission >= 10 && mission < 80) return (mission - 10) / 5;
	switch (mission) {
	case 82: case 87: return 11;   // the Rokkaku Expo Stadium site
	case 83: case 89: return 7;    // the bottom point of the Sewage Facility
	case 88: return 1;             // Chuo Street
	case 91: return 12;            // Highway Zero
	case 92: return 2;             // Dogenzaka Hill
	case 98: return 6;             // Kibogaoka Hill
	case 99: return 10;            // Sky Dinosaurian Square
	}
	return -1;
}
// A Tagger's Tag (/tag) is the versus game's, played in any stage of the world, the one its starter is in: whoever
// joined comes there, and each has a tag on their back for the others to spray. A back has as many frames of paint
// to take as its character has in the versus game, whoever sprays it (the server keeps the count: ITEM_TAGGED), and
// its player is out when it is full. The last one in has won; when the time is up, the one whose back has the most
// left. Of a racer then: lap is how many they put out, section what their back has left in thousandths, RACER_OUT
// that they are out.
enum { EVENT_RACE, EVENT_TAG };
const int TAG_MINUTES = 10;
enum { RACER_THERE = 1, RACER_DONE = 2, RACER_OUT = 4, RACER_BET = 8 };   // (BET: they are in the event's bet)
struct Racer { uint8_t slot, flags, lap; uint16_t section; uint32_t time; };   // in the order they stand; time: milliseconds, once done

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

// The secret for a server that isn't the official one: of no use anywhere else
inline void SecretFor(const uint8_t secret[32], const uint8_t server[32], uint8_t out[32]) {
	uint8_t mix[11 + 32];
	memcpy(mix, "jet2 server", 11);
	memcpy(mix + 11, server, 32);
	crypto_blake2b_keyed(out, 32, secret, 32, mix, sizeof mix);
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
