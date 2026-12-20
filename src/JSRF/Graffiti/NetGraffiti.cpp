/* Port: the graffiti of the online world (host/online.cpp), which is one for every player of it.

The game keeps, for each mark of each tag, three bits that say who sprayed it: 7 nobody, else the number of a player
of this machine, and a player can spray any mark that is not theirs (CPlayer::spray_MAYBE). The paint of a mark is
drawn from one texture that holds four players' graffiti, one above the other, and the three bits choose which
(Tag::DrawPaint). Online this machine has one player, number 0. A mark another player of the game sprayed has the
number OTHER here, so that it can be sprayed over, and whose it is is kept beside it (s_applied): the paint is then
drawn from a texture of this file's that holds that painter's graffiti. A painter is a player as the world knows them
for good (the server's number for them), so that a mark stays theirs, in their graffiti, when they have gone.

The world is three gangs' (host/netwire.h): a player picks one as they come online (Menu/NetLobby.cpp), and every mark is held by
the gang it was sprayed for. An "owner" here is a painter and a gang in one number, so a painter who changes gangs is
somebody else from then on, and what they sprayed before stays the old gang's, in the graffiti they had in it. A mark
of this player's own gang has their number, 0, whoever painted it: it is not to be sprayed over, and the game shows no
spray marker on it. The other gangs' graffiti are not this player's to pick (NetGraffitiLocked).

NetGraffitiTick runs once a 60 Hz frame before the actions. For each tag of the stage it compares the marks with what
host/online.cpp says the world has: a mark that became this player's is a spray to tell the others of, and a mark the
world gives to another player is taken over here. Tags are known by the save data's stage and number, which every
disc has the same, and the save data is written as the tags are, so a stage entered later begins as the world has it.

A player's graffiti is the one of each of the five sizes they selected: one of the disc's, read from this machine's own
disc by its number, or one they drew, whose picture host/online.cpp fetches. This player's own is taken from the texture
the game wrote for itself (the Z: drive's JSRF_TEXS0 and JSRF_TEXS1) when it last loaded it, so the others see what
this player's game shows. The pictures are the compressed blocks the texture is made of, copied a rectangle at a time:
nothing here reads into them. */
#include <string.h>
#include <math.h>
#include "../Stage/CSysTagManager.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Files/WideFiles.hpp"   // TextureRecordDisc
#include "../Core/TickRate.hpp"
#include "../Files/SaveData.hpp"
#include "../../MUSASHI/CMGameGL.hpp"
#include "../../MUSASHI/MGameGL.hpp"

enum { SIZES = 5, MARKS = 10, TAGS = 16 * 80, PAINTERS = 16, SETS = PAINTERS / 4, MINE = 0, OTHER = 1, NOBODY = 7, GANG_BITS = 3 };

// What host/online.cpp says of a painter's graffiti (host/netwire.h's Choice)
struct NetGraffitiChoice {
	unsigned char      tag[SIZES];
	unsigned char      custom;
	unsigned char      unused[2];
	unsigned __int64 hash[SIZES];
};
extern "C" int  HostInStory(void);                                              // host/start.cpp
extern "C" int  HostNetGraffitiId(void);                                        // host/online.cpp, as the rest
extern "C" void HostNetGraffitiOwners(int tag, int owner[10]);
extern "C" void HostNetGraffitiSpray(int tag, int mark);
extern "C" int  HostNetGraffitiKept(NetGraffitiChoice * choice);
extern "C" int  HostNetGang(void);
extern "C" int  HostGangOfTag(int tag);
extern "C" int  HostGangSignature(int gang, int size);
extern "C" int  HostGangPick(int gang, int size);
extern "C" void HostNetGraffitiMine(int gang, const NetGraffitiChoice * choice, const void * const * pictures);
extern "C" int  HostNetGraffitiOf(int owner, NetGraffitiChoice * choice);
extern "C" int  HostNetGraffitiPicture(int size, unsigned __int64 hash, void * out);
extern "C" double HostNetTestSpray(void);                                       // tests (tools/nettest.py --spray)
extern "C" int  HostNetTestTag(int size);
extern "C" int  HostNetTestCustom(void);
extern "C" int  HostModGraffiti(int size, void * out);                          // host/textures.cpp: a picture in mods/graffiti
extern void HostLog(const char * format, ...);
extern "C" void HostScreen(const char * format, ...);                             // host/script.cpp: what a flow waits for

extern unsigned g_stageIdToStageIndex[60];      // Files/SaveData.cpp
extern UINT     g_tagRects[5][4];               // Files/FileManager.cpp: where each size is in a player's part of the texture
extern char *   g_MarkPressTextFilenames[150];  // the disc's graffiti

// The bytes of a picture of each size, and the first of the disc's of each size
static const UINT g_pictureBytes[SIZES] = { 0x4000, 0x4000, 0x18000, 0x20000, 0x40000 };
static const unsigned char g_firstTag[SIZES] = { 0, 0x1C, 0x38, 0x54, 0x70 };

// A texture of four players' graffiti as the game reads one from a file: the record CTextureSlots::ParseTexture takes
// (TextureRecordDisc, the file's 32 bytes: the game's TextureDesc has a pointer of 8 bytes, and with it in the record
// the sizes were read from the wrong words, so the first mark another player sprayed asked for a texture of 2.4 GB),
// then the blocks, 1024 by 1024 pixels of them. `small` holds the four smaller sizes and `large` the largest, as the
// game's own two do.
struct PaintTexture {
	TextureRecordDisc record;
	DWORD             blocks[0x40000];
};
enum { SMALL, LARGE };
static PaintTexture * s_textures[SETS][2];
static BOOL           s_parsed[SETS][2];

// A painter whose graffiti a texture holds: the nth is in part n % 4 of set n / 4
struct Painter {
	int               owner;      // the painter; 0: free
	NetGraffitiChoice choice;     // what its part of the textures was made from
	BOOL              whole;      // every picture of the player's own was here when it was made
	UINT              used;       // the frame a mark of the player's was last drawn or made
	UINT              made;
};
static Painter s_painters[PAINTERS];
static int           s_applied[TAGS][MARKS];   // each mark's owner as the tag here has it (0: as the save data began)
static unsigned char s_shown[TAGS][MARKS];     // and the number its state was given for that: MINE, OTHER or NOBODY
static int           s_gang;                   // the gang this player is in
static int           s_wanted[16];             // the owners a draw found no texture for (0: none)
static UINT  s_frame, s_seenTag;
static BOOL  s_loaded;
static BYTE * s_scratch;

static BOOL Online() { return HostNetGraffitiId() != 0 && HostInStory(); }

// The tag's number in the world's table, or -1: the tags of the save data, which a stage's missions all share
int NetGraffitiKey(UINT stageID, UINT tagIndex) {
	if (stageID == (UINT)-1 || tagIndex >= 80) return -1;
	UINT stage = g_stageIdToStageIndex[(stageID & 0xFFFF) % 10 + ((stageID >> 16) % 10) * 10];
	return stage < 16 ? (int)(stage * 80 + tagIndex) : -1;
}

// Copies a picture into (or out of) the part of a texture that is a player's of that size: the rectangle of
// FileManager::CopyTagToImage, in blocks of four bytes, 1024 to a row
static void CopyPicture(DWORD * blocks, UINT size, UINT part, DWORD * picture, BOOL out) {
	UINT x = g_tagRects[size][0] * 128, w = g_tagRects[size][2] * 128;
	UINT y = (g_tagRects[size][1] + part * 2) * 32, h = g_tagRects[size][3] * 32;
	for (UINT row = 0; row < h; row++) {
		if (out) memcpy(picture + row * w, blocks + (y + row) * 1024 + x, w * 4);
		else memcpy(blocks + (y + row) * 1024 + x, picture + row * w, w * 4);
	}
}

// Reads a file that is exactly this long
static BOOL ReadWhole(const char * path, void * out, UINT bytes) {
	HANDLE file = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE) return FALSE;
	DWORD read = 0;
	BOOL ok = GetFileSize(file, NULL) == bytes && ReadFile(file, out, bytes, &read, NULL) && read == bytes;
	CloseHandle(file);
	return ok;
}

// One of the disc's graffiti, which must be of the size
static BOOL ReadDiscTag(UINT tag, UINT size, void * out) {
	char path[256];
	if (tag >= 150) return FALSE;
	strcpy(path, g_MarkPressTextFilenames[tag]);
	path[0] = 'D';
	return ReadWhole(path, out, g_pictureBytes[size]);
}

// Gives the game's graphics a texture of this file's as it is now
static void Upload(UINT set, UINT which) {
	PaintTexture * texture = s_textures[set][which];
	if (texture == NULL) return;
	if (!s_parsed[set][which]) {
		g_textureSlots.ParseTexture(texture);
		s_parsed[set][which] = TRUE;
		return;
	}
	int slot = g_textureSlots.getTexIndex(texture->record.key);
	if (slot < 0) return;
	TextureDesc desc;
	desc.data = texture->blocks;
	desc.width = texture->record.width;
	desc.height = texture->record.height;
	desc.flags = texture->record.flags | 0x1000000;
	desc.levels = texture->record.levels;
	g_pMGameGLInterface->LoadTexture(slot, &desc);
}

// Makes a painter's part of its set's two textures from the player's choice. A size whose picture is not here yet
// (or is not on this disc) has the disc's first of the size meanwhile.
static void Paint(UINT n) {
	Painter & painter = s_painters[n];
	UINT set = n / 4, part = n % 4;
	if (s_scratch == NULL) s_scratch = (BYTE *)operator new(0x40000);
	for (UINT which = 0; which < 2; which++) {
		if (s_textures[set][which] != NULL) continue;
		PaintTexture * texture = (PaintTexture *)operator new(sizeof(PaintTexture));
		memset(texture, 0, sizeof(PaintTexture));
		texture->record.key = 0x7F5A0000 + set * 2 + which;
		texture->record.width = 0x400;   // (the Xbox's record has 0x400 as the dimensions' word: a width of 1024, a height of 0)
		texture->record.flags = 0x206;
		s_textures[set][which] = texture;
	}
	painter.whole = TRUE;
	for (UINT size = 0; size < SIZES; size++) {
		BOOL have = FALSE;
		if (painter.choice.custom >> size & 1) {
			have = HostNetGraffitiPicture(size, painter.choice.hash[size], s_scratch);
			if (!have) painter.whole = FALSE;
		} else {
			have = ReadDiscTag(painter.choice.tag[size], size, s_scratch);
		}
		if (!have && !ReadDiscTag(g_firstTag[size], size, s_scratch)) memset(s_scratch, 0, g_pictureBytes[size]);
		CopyPicture(s_textures[set][size == 4 ? LARGE : SMALL]->blocks, size, part, (DWORD *)s_scratch, FALSE);
	}
	Upload(set, SMALL);
	Upload(set, LARGE);
	painter.made = s_frame;
}

// The painter of an owner, or -1
static int PainterOf(int owner) {
	for (int n = 0; n < PAINTERS; n++)
		if (s_painters[n].owner == owner) return n;
	return -1;
}

// Which texture and which part of it the paint of a mark is drawn from (Tag::DrawPaint): FALSE for a mark that is
// this machine's to draw as it always has. large: the tag is of the largest size.
BOOL NetGraffitiPaint(int key, UINT mark, BOOL large, UINT * textureKey, UINT * part) {
	if (key < 0 || mark >= MARKS || !Online()) return FALSE;
	int owner = s_applied[key][mark];
	if (owner == 0 || owner == HostNetGraffitiId()) return FALSE;
	int n = PainterOf(owner);
	if (n < 0 || !s_parsed[n / 4][large ? LARGE : SMALL]) {
		for (int w = 0; w < 16; w++)
			if (s_wanted[w] == owner || s_wanted[w] == 0) { s_wanted[w] = owner; break; }
		return FALSE;
	}
	s_painters[n].used = s_frame;
	*textureKey = s_textures[n / 4][large ? LARGE : SMALL]->record.key;
	*part = n % 4;
	return TRUE;
}

// Whether a mark is nobody's in the online world, and so bare: the paint the story's missions put on the walls for
// its rival gangs is not shown there (Tag::DrawPaint)
BOOL NetGraffitiBare(int key, UINT mark) { return Online() && key >= 0 && mark < MARKS && s_applied[key][mark] == 0; }

// Whether marks other players sprayed are here to be sprayed over (Tag::Exec0Default)
BOOL NetGraffitiShared() { return Online(); }

BOOL NetGraffitiLocked(int tag);

// A new world (Menu/NetLobby.cpp's HostNetWorld, which empties the save data): no mark is anyone's
void NetGraffitiReset() {
	memset(s_applied, 0, sizeof s_applied);
	memset(s_shown, NOBODY, sizeof s_shown);
	memset(s_painters, 0, sizeof s_painters);
	memset(s_wanted, 0, sizeof s_wanted);
	s_loaded = FALSE;
	// the gang they picked (Menu/NetLobby.cpp), and the graffiti they had in it when they were last in it; one who never
	// had any in this gang gets one of the gang's own of each size at random, so that a wall is not all one graffiti,
	// and has those from then on (TellMine tells the server, which keeps them by gang). A drawing of theirs is in a
	// save of their own, which the online game has not: one of the gang's stands for it
	s_gang = HostNetGang();
	NetGraffitiChoice kept;
	BOOL known = HostNetGraffitiKept(&kept);
	for (UINT size = 0; size < SIZES && s_gang != 0; size++) {
		BOOL good = known && !(kept.custom >> size & 1) && kept.tag[size] / 28 == size && !NetGraffitiLocked(kept.tag[size]);
		g_SaveData.SetSelectedTag(0, (eTAGTYPE)size, good ? kept.tag[size] : HostGangSignature(s_gang, size), FALSE);
		HostLog("graffiti: gang %d, size %u: %s %d", s_gang, size, good ? "kept" : "the gang's own,", (int)g_SaveData.GetSelectedTag(0, (eTAGTYPE)size, FALSE));
	}
	for (UINT size = 0; size < SIZES; size++)   // (a test's selection)
		if (HostNetTestTag(size) >= 0) {
			g_SaveData.SetSelectedTag(0, (eTAGTYPE)size, HostNetTestTag(size), FALSE);
			s_gang = HostGangOfTag(HostNetTestTag(size));
		}
}

// Whether one of the disc's graffiti is another gang's, and so not this player's to pick (CGraffitiEditor, state 3)
// A graffiti of the board that is not this player's to pick: one they have not bought (host/netwire.h's cash)
extern "C" int HostNetOwnsTag(int tag);
BOOL NetGraffitiLocked(int tag) {
	if (HostNetGraffitiId() == 0) return FALSE;
	return !HostNetOwnsTag(tag);
}

// This player's graffiti, once the game has loaded its own texture of it: the selection, and of each size that is the
// player's own drawing its picture, from that texture's file
static void TellMine() {
	static const char * files[2] = { "Z:\\Media\\Mark\\DEFAULT\\JSRF_TEXS0.JTX", "Z:\\Media\\Mark\\DEFAULT\\JSRF_TEXS1.JTX" };
	NetGraffitiChoice choice;
	const void * pictures[SIZES];
	memset(&choice, 0, sizeof choice);
	DWORD * image = NULL;
	UINT read = 2;   // which of the two files image holds
	for (UINT size = 0; size < SIZES; size++) {
		pictures[size] = NULL;
		choice.tag[size] = (unsigned char)g_SaveData.GetSelectedTag(0, (eTAGTYPE)size, FALSE);
		if (!g_SaveData.GetCustomTagSelected(0, (eTAGTYPE)size, FALSE) && !HostNetTestCustom() && !HostModGraffiti(size, NULL)) continue;
		choice.tag[size] = g_firstTag[size];
		UINT which = size == 4 ? LARGE : SMALL;
		if (image == NULL) image = (DWORD *)operator new(0x100000);
		if (read != which && !ReadWhole(files[which], image, 0x100000)) continue;
		read = which;
		DWORD * picture = (DWORD *)operator new(g_pictureBytes[size]);
		CopyPicture(image, size, 0, picture, TRUE);
		pictures[size] = picture;
		choice.custom |= 1 << size;
	}
	HostNetGraffitiMine(s_gang, &choice, pictures);
	for (UINT size = 0; size < SIZES; size++)
		if (pictures[size] != NULL) operator delete((void *)pictures[size]);
	if (image != NULL) operator delete(image);
}

// The painters: one more made a frame for an owner a draw wanted, in a free place or the place of the one whose marks
// were drawn longest ago; and each second, those whose player chose other graffiti, or whose pictures have come
static void Painters() {
	for (int w = 0; w < 16; w++) {
		int owner = s_wanted[w];
		if (!owner) continue;
		s_wanted[w] = 0;
		NetGraffitiChoice choice;
		if (PainterOf(owner) >= 0 || !HostNetGraffitiOf(owner, &choice)) continue;
		int place = 0;
		for (int n = 1; n < PAINTERS; n++)
			if (s_painters[place].owner != 0 && (s_painters[n].owner == 0 || s_painters[n].used < s_painters[place].used)) place = n;
		if (s_painters[place].owner != 0 && s_frame - s_painters[place].used < 120) continue;   // all of them are in sight
		s_painters[place].owner = owner;
		s_painters[place].choice = choice;
		s_painters[place].used = s_frame;
		Paint(place);
		HostLog("painter %d's graffiti is shown here", owner);
		return;
	}
	if (s_frame % 60 != 0) return;
	for (int n = 0; n < PAINTERS; n++) {
		Painter & painter = s_painters[n];
		NetGraffitiChoice choice;
		if (painter.owner == 0 || !HostNetGraffitiOf(painter.owner, &choice)) continue;
		if (painter.whole && !memcmp(&choice, &painter.choice, sizeof choice)) continue;
		painter.choice = choice;
		Paint(n);
		return;
	}
}

// A test's player (tools/nettest.py --spray): held at the place a mark is sprayed from, facing it, with cans to spray
// it with. Every `seconds` at the next mark that is not this player's, until its presses of the spray button have made
// it theirs; or (0) at the mark another player sprayed last. Only marks about as high as the player began are used: the
// others are of rails and roofs, and a player held there falls for good. Each player begins at another mark, so that
// they are not put into each other.
static UINT s_testTag, s_testMark, s_testWait, s_testSprayed;
static int  s_testNext = -1;      // the mark to go on at, counted over the stage's that are used
static float s_testHeight;
enum { TEST_REACH = 5 };
static void TestSpray(int me) {
	double seconds = HostNetTestSpray();
	if (seconds < 0) return;
	CPlayerInput * input = (CPlayerInput *)g_lpActMan->GetAction(eACTID_SOMEPLAYERSTATE_MIN);
	CPlayer * player = input ? (CPlayer *)g_lpActMan->GetAction(input->childActID) : NULL;
	if (player == NULL) return;
	CSysTagManagerChild * tag = s_testTag ? g_lpTagManager.FindTag(s_testTag) : NULL;
	if (seconds > 0 && tag != NULL && (tag->frontTagState >> s_testMark * 3 & 7) == 0) {
		HostLog("test: sprayed mark %d of tag %d", s_testMark, NetGraffitiKey(tag->stageID, tag->tagIndex));
		tag = NULL;
		s_testTag = 0;
		s_testSprayed++;
		s_testWait = (UINT)(seconds * 60.0);
	}
	if (seconds > 0 && tag == NULL) {
		if (s_testWait > 0) {
			s_testWait--;
			return;
		}
		if (s_testNext < 0) {
			s_testNext = me / (GANG_BITS + 1) * 5;
			s_testHeight = player->position.y;
		}
		int n = 0, best = -1;   // the first from s_testNext on, or else the first of all
		CSysTagManagerChild * found = NULL;
		for (CSysTagManagerChild * t = g_lpTagManager.getTagList(); t != NULL; t = t->next) {
			if (t->excludeFromTagProgress || !t->active || t->type == 5 || NetGraffitiKey(t->stageID, t->tagIndex) < 0) continue;
			for (UINT i = 0; i < t->GMarkCnt && i < MARKS; i++) {
				if (fabs(t->marks[i].cameraPosition.y - s_testHeight) > TEST_REACH) continue;
				n++;
				if ((t->frontTagState >> i * 3 & 7) == 0) continue;
				if (best >= s_testNext || (best >= 0 && n - 1 < s_testNext)) continue;
				best = n - 1;
				found = t;
				s_testMark = i;
			}
		}
		if (found == NULL) {
			int tags = 0;
			for (CSysTagManagerChild * t = g_lpTagManager.getTagList(); t != NULL; t = t->next) tags++;
			HostScreen("spray none tags=%d marks=%d height=%d sprayed=%u", tags, n, (int)s_testHeight, s_testSprayed);
			// (the player began far above every mark, as in Shibuya Terminal: the height most marks are at instead)
			float best = s_testHeight;
			int most = 0;
			for (CSysTagManagerChild * a = g_lpTagManager.getTagList(); a != NULL && n == 0; a = a->next) {
				if (a->excludeFromTagProgress || !a->active || a->type == 5 || a->GMarkCnt == 0) continue;
				int count = 0;
				for (CSysTagManagerChild * b = g_lpTagManager.getTagList(); b != NULL; b = b->next)
					if (!b->excludeFromTagProgress && b->active && b->type != 5 && b->GMarkCnt != 0 && fabs(b->marks[0].cameraPosition.y - a->marks[0].cameraPosition.y) <= TEST_REACH) count++;
				if (count > most) most = count, best = a->marks[0].cameraPosition.y;
			}
			s_testHeight = best;
			return;
		}
		tag = found;
		s_testNext = best + 1;
		s_testTag = tag->id;
		HostLog("test: at mark %d of tag %d, number %d of %d (height %.1f, the player began at %.1f), which has state %d", s_testMark,
			NetGraffitiKey(tag->stageID, tag->tagIndex), best, n, tag->marks[s_testMark].cameraPosition.y, s_testHeight, tag->frontTagState >> s_testMark * 3 & 7);
	}
	if (seconds == 0 && tag == NULL) {   // a watcher who came after the spraying: the first mark that is another's
		for (CSysTagManagerChild * t = g_lpTagManager.getTagList(); t != NULL && tag == NULL; t = t->next) {
			int key = t->excludeFromTagProgress || t->type == 5 ? -1 : NetGraffitiKey(t->stageID, t->tagIndex);
			for (UINT i = 0; key >= 0 && i < t->GMarkCnt && i < MARKS; i++)
				if (s_applied[key][i] != 0 && s_applied[key][i] != me) {
					tag = t;
					s_testTag = t->id;
					s_testMark = i;
					break;
				}
		}
	}
	if (tag == NULL) {
		HostScreen("spray sprayed=%u", s_testSprayed);
		return;
	}
	// (a flow's screens: the mark the player is at, and for another's whether its pictures are all here)
	int key = NetGraffitiKey(tag->stageID, tag->tagIndex);
	int painter = key >= 0 ? PainterOf(s_applied[key][s_testMark]) : -1;
	HostScreen("spray at tag=%d mark=%u size=%u sprayed=%u%s", key, s_testMark, (UINT)tag->type, s_testSprayed, painter >= 0 && s_painters[painter].whole ? " whole" : "");
	TagMark & mark = tag->marks[s_testMark];
	player->position = mark.cameraPosition;
	player->lastPosition = mark.cameraPosition;
	// JSRF_NET_SPRAYED (a flow, which presses nothing by the clock): the mark is the player's after a second there, as
	// if sprayed, with its paint whole
	static UINT s_held;
	s_held = seconds > 0 ? s_held + 1 : 0;
	if (s_held > 60 && getenv("JSRF_NET_SPRAYED")) {
		s_held = 0;
		tag->frontTagState &= ~(7 << s_testMark * 3);
		tag->backTagState2_MAYBE = tag->frontTagState;
		mark.paintFade = 1.5f;
	}
	player->speedForwards = 0.0f;
	player->cans = 30;
	player->angleY = (UINT)(int)(atan2(mark.position.x - mark.cameraPosition.x, mark.position.z - mark.cameraPosition.z) * (32768.0 / 3.14159265358979));
	player->someAngleXZ = (int)player->angleY;
}

void NetGraffitiTick() {
	if (!g_tick60) return;
	int me = HostNetGraffitiId();
	if (me == 0 || !HostInStory()) {
		s_loaded = FALSE;
		return;
	}
	s_frame++;
	// the game's own graffiti textures were loaded again: this player's choice is told, and this file's textures are
	// given again, as the game gives its own (it frees the textures it has between two missions)
	BOOL loaded = g_lpActMan->GetGlobal(eGLOBAL_MARKDEFAULTLOADED_MAYBE) != 0;
	if (loaded && !s_loaded) {
		TellMine();
		for (UINT set = 0; set < SETS; set++) {
			Upload(set, SMALL);
			Upload(set, LARGE);
		}
	}
	s_loaded = loaded;
	Painters();

	UINT newest = s_seenTag;
	for (CSysTagManagerChild * tag = g_lpTagManager.getTagList(); tag != NULL; tag = tag->next) {
		// a save point's tag (type 5) is each player's own: sprayed over by another it would be no save point until
		// sprayed again, and gone from under a player whose menu is up
		int key = tag->excludeFromTagProgress || tag->type == 5 ? -1 : NetGraffitiKey(tag->stageID, tag->tagIndex);
		if (key < 0) continue;
		BOOL fresh = tag->id > s_seenTag;   // made since the last frame: its marks are as the save data has them
		if (tag->id > newest) newest = tag->id;
		int owner[MARKS];
		HostNetGraffitiOwners(key, owner);
		BOOL changed = FALSE;
		for (UINT i = 0; i < tag->GMarkCnt && i < MARKS; i++) {
			UINT state = tag->frontTagState >> i * 3 & 7;
			if (state == MINE && s_shown[key][i] != MINE) {
				// this player sprayed it
				s_applied[key][i] = me;
				s_shown[key][i] = MINE;
				HostNetGraffitiSpray(key, i);
				continue;
			}
			if (owner[i] == 0) continue;
			BOOL ours = owner[i] == me || (owner[i] & GANG_BITS) != 0 && (owner[i] & GANG_BITS) == (me & GANG_BITS);
			UINT shown = ours ? MINE : OTHER;
			BOOL sprayed = owner[i] != s_applied[key][i];   // (else this player is in another gang than they were)
			if (!sprayed && shown == s_shown[key][i]) continue;
			s_applied[key][i] = owner[i];
			s_shown[key][i] = (unsigned char)shown;
			changed = TRUE;
			tag->frontTagState &= ~(7 << i * 3);
			tag->frontTagState |= shown << i * 3;
			if (!sprayed || owner[i] == me) continue;   // (its own, sprayed in a game it left and came back to)
			if (fresh) {
				tag->marks[i].paintFade = 1.5f;
			} else {
				// sprayed now: the paint comes as this player's own does, with the same puff of spray
				tag->marks[i].paintFade = 0.0f;
				CEffectManager * effects = (CEffectManager *)g_lpActMan->GetAction(eACTID_EFFECTMANAGER);
				if (effects != NULL) effects->CreateEffect(0xC, &tag->marks[i].position, NULL);
				if (HostNetTestSpray() == 0) {   // (a test's watcher goes there)
					s_testTag = tag->id;
					s_testMark = i;
				}
				HostLog("painter %d sprayed mark %d of tag %d", owner[i], i, key);
			}
		}
		if (changed) {
			tag->backTagState2_MAYBE = tag->frontTagState;
			g_SaveData.SetTagState(tag->stageID, tag->tagIndex, 0, tag->frontTagState);
		}
	}
	s_seenTag = newest;
	TestSpray(me);
}
