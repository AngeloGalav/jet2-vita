// Skins: mods/skins/<Character>/<n>.png replaces a character's texture n.
// Character textures are recognised by a hash of their first bytes. Our own skins come from the PNGs (reloaded when
// the file changes) or from a mod .dat that only repaints the character; other online players' come from
// host/online.cpp as 512x512 DXT. HostSkinOwner says whose skin to use for what is being drawn.
#include "xd3d.h"
#include "video.h"
#include <algorithm>
#include <wctype.h>
#include <string>
#include <unordered_map>
#include <vector>
#include "host.h"
#include "png.h"
#include "skin.h"
#include "netwire.h"
#include "modelcheck.h"

extern unsigned g_textureEpoch;   // host/textures.cpp
void HostEncodeBlocks(const std::vector<uint32_t> & pixels, UINT wide, UINT high, bool alpha, uint8_t * out);   // host/textures.cpp
extern "C" void * HostDiscFileWhole(const char * name, unsigned * size);   // host/files.cpp
extern "C" void HostDiscFileFree(void * block);
extern "C" int HostDiscFileModded(const char * name);
extern "C" void * HostDiscFileOriginal(const char * name, unsigned * size);
extern "C" bool HostNetSkinPicture(int ghost, int character, int index, const uint8_t ** bytes, int * kind, uint64_t * hash);
std::wstring HostModsFolder();   // host/files.cpp
std::wstring HostNetFolder();
extern "C" bool HostNetModel(int ghost, int character, const std::vector<uint8_t> ** dat, const std::vector<uint8_t> ** bin, uint64_t * hash);   // host/online.cpp
extern "C" void HostScreen(const char * format, ...);   // host/script.cpp

namespace {

using skin::CHARACTERS;
using skin::MOST;

std::wstring Widen(const char * s) {
	std::wstring w;
	for (; *s; s++) w += (wchar_t)(unsigned char)*s;
	return w;
}

const std::wstring & SkinsFolder() {
	static std::wstring folder = HostModsFolder() + L"skins\\";
	return folder;
}

std::string DatName(int character) { return std::string("D:\\Media\\Player\\") + skin::FILE_NAME[character] + ".dat"; }

uint64_t Sum(const uint8_t * data, size_t bytes, unsigned width, unsigned format) {
	uint64_t h = 0xCBF29CE484222325ull ^ width ^ (uint64_t)format << 32;
	for (size_t i = 0; i < bytes && i < 4096; i++) h = (h ^ data[i]) * 0x100000001B3ull;
	return h;
}

// hash -> character * MOST + texture number
const std::unordered_map<uint64_t, int> & Known() {
	static std::unordered_map<uint64_t, int> known = [] {
		std::unordered_map<uint64_t, int> map;
		for (int c = 0; c < CHARACTERS; c++) {
			unsigned size = 0;
			uint8_t * dat = (uint8_t *)HostDiscFileWhole(DatName(c).c_str(), &size);
			if (!dat) continue;
			std::vector<skin::Picture> pictures = skin::Pictures(dat, size);
			for (size_t n = 0; n < pictures.size(); n++)
				map[Sum(dat + pictures[n].at, pictures[n].bytes, pictures[n].width, pictures[n].format)] = c * MOST + (int)n;
			HostDiscFileFree(dat);
		}
		return map;
	}();
	return known;
}

// The character's folder in mods/skins; case, spaces and dots don't matter, and the file name works too (PJam)
std::wstring CharacterFolder(int character) {
	auto plain = [](const std::wstring & name) {
		std::wstring s;
		for (wchar_t c : name)
			if (iswalnum(c)) s += (wchar_t)towlower(c);
		return s;
	};
	std::wstring name = Widen(skin::NAME[character]), file = plain(Widen(skin::FILE_NAME[character])), want = plain(name);
	WIN32_FIND_DATAW found;
	HANDLE find = FindFirstFileW((SkinsFolder() + L"*").c_str(), &found);
	if (find == INVALID_HANDLE_VALUE) return name;
	do {
		std::wstring here = plain(found.cFileName);
		if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (here == want || here == file)) { name = found.cFileName; break; }
	} while (FindNextFileW(find, &found));
	FindClose(find);
	return name;
}

// A whole file, freed on scope exit
struct Whole {
	uint8_t * data = nullptr;
	unsigned size = 0;
	explicit Whole(const std::string & name, bool original = false) {
		data = (uint8_t *)(original ? HostDiscFileOriginal : HostDiscFileWhole)(name.c_str(), &size);
	}
	~Whole() { HostDiscFileFree(data); }
};

// What a mod did to a character. A repaint keeps the disc's model and texture layout, so its textures work as a
// skin on anyone's game; a new model doesn't, and gets no skins at all.
enum Mod { MOD_NONE, MOD_REPAINT, MOD_MODEL };
Mod ModOf(int character) {
	static int mod[CHARACTERS];   // 0 = not looked at yet, else Mod + 1
	if (mod[character]) return (Mod)(mod[character] - 1);
	Mod m = MOD_NONE;
	std::string dat = DatName(character), bin = dat.substr(0, dat.size() - 3) + "bin";
	if (HostDiscFileModded(dat.c_str())) {
		m = MOD_MODEL;
		Whole was(dat, true), is(dat);
		if (was.data && is.data && !HostDiscFileModded(bin.c_str())) {
			std::vector<skin::Picture> a = skin::Pictures(was.data, was.size), b = skin::Pictures(is.data, is.size);
			bool same = a.size() == b.size() && !a.empty();
			for (size_t i = 0; same && i < a.size(); i++) same = a[i].width == b[i].width && a[i].format == b[i].format;
			// the ModTool's saves change the model section a little
			double model = (double)skin::ModelBytes(is.data, is.size) / std::max<size_t>(skin::ModelBytes(was.data, was.size), 1);
			if (same && model > 0.96 && model < 1.04) m = MOD_REPAINT;
		}
		HostLog("skins: %s is a mod's %s", skin::NAME[character], m == MOD_REPAINT ? "repaint" : "model");
	}
	mod[character] = m + 1;
	return m;
}

// ---- this player's own ----
struct Own {
	double looked = -1;
	uint64_t stamp = 0;                 // file time and size
	gpu::Texture * texture = nullptr;
	std::vector<uint8_t> sent;          // 512x512 DXT1/DXT3 for online
	int kind = 0;
	uint64_t hash = 0;
};
Own s_own[CHARACTERS][MOST];

void ToSend(Own & own, const std::vector<uint32_t> & pixels, UINT width, UINT height);

// Box filter resize
std::vector<uint32_t> Scale(const std::vector<uint32_t> & from, UINT fromWide, UINT fromHigh, UINT wide, UINT high) {
	std::vector<uint32_t> to((size_t)wide * high);
	for (UINT y = 0; y < high; y++)
		for (UINT x = 0; x < wide; x++) {
			UINT x0 = (UINT)((uint64_t)x * fromWide / wide), x1 = std::max(x0 + 1, (UINT)((uint64_t)(x + 1) * fromWide / wide));
			UINT y0 = (UINT)((uint64_t)y * fromHigh / high), y1 = std::max(y0 + 1, (UINT)((uint64_t)(y + 1) * fromHigh / high));
			uint64_t sum[4] = {}, count = 0;
			for (UINT sy = y0; sy < y1 && sy < fromHigh; sy++)
				for (UINT sx = x0; sx < x1 && sx < fromWide; sx++, count++)
					for (int k = 0; k < 4; k++) sum[k] += from[(size_t)sy * fromWide + sx] >> k * 8 & 255;
			uint32_t p = 0;
			for (int k = 0; k < 4; k++) p |= (uint32_t)((sum[k] + count / 2) / std::max<uint64_t>(count, 1)) << k * 8;
			to[(size_t)y * wide + x] = p;
		}
	return to;
}

// Encode for the network: 512x512, DXT3 if there's any alpha, else DXT1
void ToSend(Own & own, const std::vector<uint32_t> & pixels, UINT width, UINT height) {
	bool alpha = false;
	for (uint32_t p : pixels) alpha = alpha || p >> 24 != 255;
	own.kind = alpha ? wire::SKIN_ALPHA : wire::SKIN_PLAIN;
	own.sent.resize(wire::PICTURE[own.kind]);
	HostEncodeBlocks(Scale(pixels, width, height, wire::SKIN_SIDE, wire::SKIN_SIDE), wire::SKIN_SIDE, wire::SKIN_SIDE, alpha, own.sent.data());
	own.hash = wire::PictureHash(own.sent.data(), own.sent.size());
}

gpu::Texture * MakeTexture(const std::vector<uint32_t> & pixels, UINT width, UINT height) {
	gpu::TextureDesc desc;
	desc.width = width;
	desc.height = height;
	desc.generateMips = true;
	gpu::SubData initial = { pixels.data(), width * 4, width * height * 4 };
	return g_gpu->CreateTexture(desc, &initial);
}

Own & OwnPicture(int character, int index) {
	Own & own = s_own[character][index];
	double now = HostSeconds();
	if (own.looked >= 0 && now - own.looked < 3) return own;
	own.looked = now;
	wchar_t number[16];
	swprintf(number, 16, L"%d.png", index + 1);
	std::wstring path = SkinsFolder() + CharacterFolder(character) + L"\\" + number;
	WIN32_FILE_ATTRIBUTE_DATA data;
	uint64_t stamp = 0;
	if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) && !(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
		stamp = ((uint64_t)data.ftLastWriteTime.dwHighDateTime << 32 | data.ftLastWriteTime.dwLowDateTime) ^ (uint64_t)data.nFileSizeLow << 7;
	if (stamp == own.stamp) return own;
	own.stamp = stamp;
	if (own.texture) g_gpu->Release(own.texture);
	own.texture = nullptr;
	own.sent.clear();
	own.hash = 0;
	g_textureEpoch++;
	if (!stamp) return own;
	std::vector<uint32_t> pixels;
	UINT width = 0, height = 0;
	if (data.nFileSizeHigh || data.nFileSizeLow > 32u << 20 || !HostPngLoad(path.c_str(), pixels, width, height) || !width || !height ||
	    width > 4096 || height > 4096) {
		HostLog("skins: %ls is not a picture of 4096 pixels a side or less that this reads", path.c_str());
		return own;
	}
	// an untouched copy of the original (as the launcher exports it) isn't a skin
	Whole dat(DatName(character), true);
	if (dat.data) {
		std::vector<skin::Picture> pictures = skin::Pictures(dat.data, dat.size);
		if (index < (int)pictures.size() && pictures[index].width == width && pictures[index].width == height &&
		    skin::Decode(dat.data + pictures[index].at, width, pictures[index].format) == pixels)
			return own;
	}
	own.texture = MakeTexture(pixels, width, height);
	ToSend(own, pixels, width, height);
	HostLog("skins: %s's picture %d is mods/skins' (%ux%u)", skin::NAME[character], index + 1, width, height);
	return own;
}

// A repaint mod's texture, to send online when it differs from the disc's
const Own & RepaintPicture(int character, int index) {
	static Own repaint[CHARACTERS][MOST];
	Own & r = repaint[character][index];
	if (r.looked >= 0) return r;
	r.looked = 0;
	Whole was(DatName(character), true), is(DatName(character));
	if (!was.data || !is.data) return r;
	std::vector<skin::Picture> a = skin::Pictures(was.data, was.size), b = skin::Pictures(is.data, is.size);
	if (index >= (int)a.size() || index >= (int)b.size()) return r;
	const skin::Picture & p = b[index];
	if (!memcmp(was.data + a[index].at, is.data + p.at, std::min(a[index].bytes, p.bytes))) return r;
	if (p.width == (unsigned)wire::SKIN_SIDE) {   // already the size sent: as it is
		r.kind = p.format == 0x0C ? wire::SKIN_PLAIN : wire::SKIN_ALPHA;
		r.sent.assign(is.data + p.at, is.data + p.at + p.bytes);
		r.hash = wire::PictureHash(r.sent.data(), r.sent.size());
	} else {
		ToSend(r, skin::Decode(is.data + p.at, p.width, p.format), p.width, p.width);
	}
	return r;
}

// The disc's own texture, for another player with no skin when our mod repaints that character
gpu::Texture * OriginalPicture(int character, int index) {
	static gpu::Texture * original[CHARACTERS][MOST];
	static bool looked[CHARACTERS][MOST];
	if (looked[character][index]) return original[character][index];
	looked[character][index] = true;
	Whole was(DatName(character), true);
	std::vector<skin::Picture> a = was.data ? skin::Pictures(was.data, was.size) : std::vector<skin::Picture>();
	if (index < (int)a.size())
		original[character][index] = MakeTexture(skin::Decode(was.data + a[index].at, a[index].width, a[index].format), a[index].width, a[index].width);
	return original[character][index];
}

// ---- the others' ----
struct Theirs { gpu::Texture * texture; unsigned used; };
std::unordered_map<uint64_t, Theirs> s_theirs;   // by the picture's hash
unsigned s_frame;

gpu::Texture * TheirPicture(int ghost, int character, int index) {
	const uint8_t * bytes = nullptr;
	int kind = 0;
	uint64_t hash = 0;
	if (!HostNetSkinPicture(ghost, character, index, &bytes, &kind, &hash)) return nullptr;
	auto it = s_theirs.find(hash);
	if (it != s_theirs.end()) {
		it->second.used = ++s_frame;
		return it->second.texture;
	}
	while (s_theirs.size() >= 32) {   // drop the least recently used
		auto oldest = s_theirs.begin();
		for (auto i = s_theirs.begin(); i != s_theirs.end(); ++i)
			if (i->second.used < oldest->second.used) oldest = i;
		g_gpu->Release(oldest->second.texture);
		s_theirs.erase(oldest);
	}
	std::vector<uint32_t> pixels = skin::Decode(bytes, wire::SKIN_SIDE, kind == wire::SKIN_ALPHA ? 0x0E : 0x0C);
	gpu::Texture * texture = MakeTexture(pixels, wire::SKIN_SIDE, wire::SKIN_SIDE);
	s_theirs[hash] = { texture, ++s_frame };
	return texture;
}

int s_owner = -1;   // ghost index being drawn, -1 for us

}   // namespace

// Which character texture this is, or -1 (called by textures.cpp when it creates a texture)
int HostSkinPictureOf(const uint8_t * data, size_t bytes, unsigned width, unsigned height, unsigned format) {
	if (width != height || width < 64 || (format != 0x0C && format != 0x0E)) return -1;
	auto it = Known().find(Sum(data, bytes, width, format));
	return it == Known().end() ? -1 : it->second;
}

// The skin texture for the current owner, or null
gpu::Texture * HostSkinTexture(int picture) {
	int character = picture / MOST, index = picture % MOST;
	if (character < 0 || character >= CHARACTERS || ModOf(character) == MOD_MODEL) return nullptr;
	gpu::Texture * texture = s_owner >= 0 ? TheirPicture(s_owner, character, index) : OwnPicture(character, index).texture;
	if (!texture && s_owner >= 0 && ModOf(character) == MOD_REPAINT) return OriginalPicture(character, index);
	if (texture) HostScreen("skin %s character=%d picture=%d", s_owner >= 0 ? "theirs" : "mine", character, index + 1);   // for flows
	return texture;
}

// Set by NetGhost.cpp/PlayerHelpers.cpp around drawing another player
void HostSettleDraws();   // host/device.cpp
extern "C" void HostSkinOwner(int ghost) {
	if (ghost == s_owner) return;
	HostSettleDraws();   // (those before are still the other's)
	s_owner = ghost;
	g_textureEpoch++;   // make the device look textures up again
}

// Our custom model of a character, for online.cpp to send: the .dat, and the .bin when the mod has one
// A model fits online if it passes the checker and keeps the disc character's skeleton and models. Only the .dat
// is sent: the disc's .bin animates it.
static bool ModelFits(int character, const uint8_t * data, size_t size, std::string * why) {
	modelcheck::Models mine, disc;
	if (!modelcheck::CheckDat(data, size, why, &mine)) return false;
	Whole original(DatName(character), true);
	if (!original.data || !modelcheck::CheckDat(original.data, original.size, nullptr, &disc)) {
		*why = "the disc's model can't be read";
		return false;
	}
	return modelcheck::Fits(mine, disc, why);
}

bool HostModelMine(int character, const std::vector<uint8_t> * files[2]) {
	static std::vector<uint8_t> dat[CHARACTERS];
	static int state[CHARACTERS];   // 0 not looked at, 1 none, 2 ok
	if (!wire::MODELS_ONLINE || character < 0 || character >= CHARACTERS) return false;
	if (!state[character]) {
		state[character] = 1;
		if (ModOf(character) == MOD_MODEL) {
			Whole d(DatName(character));
			std::string why;
			if (d.data && ModelFits(character, d.data, d.size, &why)) {
				dat[character].assign(d.data, d.data + d.size);
				state[character] = 2;
			} else {
				HostLog("skins: %s's model can't be shown online: %s", skin::NAME[character], why.c_str());
			}
		}
	}
	if (state[character] != 2) return false;
	files[0] = &dat[character];
	files[1] = nullptr;
	return true;
}

// Our skin for a character, for online.cpp to send (hash 0 = no skin for that texture)
int HostSkinMine(int character, int kinds[MOST], uint64_t hashes[MOST], const uint8_t * bytes[MOST]) {
	int n = 0;
	for (int i = 0; i < MOST; i++) {
		kinds[i] = 0, hashes[i] = 0, bytes[i] = nullptr;
		if (character < 0 || character >= CHARACTERS || ModOf(character) == MOD_MODEL) continue;
		const Own * own = &OwnPicture(character, i);
		if (own->sent.empty() && ModOf(character) == MOD_REPAINT) own = &RepaintPicture(character, i);
		if (own->sent.empty()) continue;
		kinds[i] = own->kind, hashes[i] = own->hash, bytes[i] = own->sent.data();
		n++;
	}
	return n;
}

// ---- other players' models ----
// A downloaded model loads as character | k << 16 from cache/net/<k>, with its texture keys renamed so it never
// shares textures with the disc's model.
namespace {
struct Variant { bool used, held; int character; uint64_t hash; double asked; };   // held: the game has it loaded
Variant s_variant[256];

bool WriteWhole(const std::wstring & path, const std::vector<uint8_t> & bytes) {
	HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
	if (file == INVALID_HANDLE_VALUE) return false;
	DWORD done = 0;
	bool ok = WriteFile(file, bytes.data(), (DWORD)bytes.size(), &done, nullptr) && done == bytes.size();
	CloseHandle(file);
	return ok;
}

// Keys of the textures the file defines (sections 8, 9) become ones of this variant, in the key blocks too
void OwnKeys(std::vector<uint8_t> & dat, unsigned k) {
	modelcheck::Checker c(dat.data(), dat.size());
	std::vector<modelcheck::Region> root, entries;
	if (!c.Section({ 0, dat.size() }, 0, 10, root)) return;
	std::vector<std::pair<uint32_t, uint32_t>> renamed;
	for (size_t i = 8; i < root.size() && i <= 9; i++) {
		if (!root[i].size || !c.Section(root[i], root[i].at, 0xFFFFFFFF, entries)) continue;
		for (const modelcheck::Region & e : entries) {
			if (e.size < 4) continue;
			uint32_t key = c.U32(e.at), fresh = 0x4A000000u | k << 8 | (uint32_t)renamed.size();
			renamed.push_back({ key, fresh });
			memcpy(&dat[e.at], &fresh, 4);
		}
	}
	for (size_t i = 0; i < root.size() && i <= 6; i += 2) {
		if (!root[i].size || !c.Section(root[i], root[i].at, 0xFFFFFFFF, entries)) continue;
		for (const modelcheck::Region & e : entries) {
			if (e.size < 4) continue;
			uint32_t n = c.U32(e.at);
			for (uint32_t j = 0; j < n && 4 + 4 * (size_t)(j + 1) <= e.size; j++) {
				uint32_t key = c.U32(e.at + 4 + 4 * j);
				for (auto & r : renamed)
					if (r.first == key) memcpy(&dat[e.at + 4 + 4 * j], &r.second, 4);
			}
		}
	}
}

void ClearVariant(unsigned k) {
	std::wstring folder = HostNetFolder() + std::to_wstring(k);
	DeleteFileW((folder + L"\\model.dat").c_str());
	DeleteFileW((folder + L"\\model.bin").c_str());
	s_variant[k] = {};
}
}   // namespace

// A model as a variant id for the game to load: character | k << 16, or the plain character if it's refused or there
// is no room
static UINT MakeVariant(int character, const std::vector<uint8_t> & dat, uint64_t hash) {
	static bool cleared = [] { for (unsigned k = 1; k < 256; k++) ClearVariant(k); return true; }();
	(void)cleared;
	static std::vector<uint64_t> refused;
	if (std::find(refused.begin(), refused.end(), hash) != refused.end()) return (UINT)character;
	double now = HostSeconds();
	for (unsigned k = 1; k < 256; k++) {
		Variant & v = s_variant[k];
		if (v.used && v.hash == hash && v.character == character) { v.asked = now; return (UINT)character | k << 16; }
	}
	// one the game never loaded and nobody asked for in a minute is dropped; at most 12 at once, for the texture slots
	unsigned loaded = 0, free = 0;
	for (unsigned k = 1; k < 256; k++) {
		Variant & v = s_variant[k];
		if (v.used && !v.held && now - v.asked > 60) ClearVariant(k);
		loaded += v.used;
		if (!v.used && !free) free = k;
	}
	if (!free || loaded >= 12) return (UINT)character;
	std::vector<uint8_t> mine = dat;
	OwnKeys(mine, free);
	std::string why;
	if (!ModelFits(character, mine.data(), mine.size(), &why)) {
		HostLog("skins: a player's model is refused: %s", why.c_str());
		if (refused.size() > 1000) refused.clear();
		refused.push_back(hash);
		return (UINT)character;
	}
	std::wstring folder = HostNetFolder() + std::to_wstring(free);
	CreateDirectoryW(folder.c_str(), nullptr);
	ClearVariant(free);
	if (!WriteWhole(folder + L"\\model.dat", mine)) {
		ClearVariant(free);
		return (UINT)character;
	}
	s_variant[free] = { true, false, character, hash, now };
	HostLog("skins: a player's own model of %s is here (%zu KB)", skin::NAME[character], mine.size() / 1024);
	return (UINT)character | free << 16;
}

// JSRF_MODEL_TEST=<folder>: every other player is shown in each .dat of the folder in turn, a second each
static UINT TestModel(int character, const char * folder) {
	static std::vector<std::wstring> files;
	static size_t at = 0, refused = 0;
	static double since = -1;
	static bool listed = false;
	if (!listed) {
		listed = true;
		std::wstring base = Widen(folder) + L"\\";
		WIN32_FIND_DATAW found;
		HANDLE find = FindFirstFileW((base + L"*.dat").c_str(), &found);
		if (find != INVALID_HANDLE_VALUE) {
			do files.push_back(base + found.cFileName); while (FindNextFileW(find, &found));
			FindClose(find);
		}
		std::sort(files.begin(), files.end());
		HostLog("model test: %zu files", files.size());
	}
	double now = HostSeconds();
	if (since < 0) since = now;
	if (now - since > 1.0 && at < files.size()) {
		since = now;
		if (++at == files.size()) HostScreen("modeltest done files=%zu refused=%zu", files.size(), refused);
	}
	if (at >= files.size()) return (UINT)character;
	static std::vector<uint8_t> dat;
	static size_t read = (size_t)-1;
	if (read != at) {
		read = at;
		dat.clear();
		HANDLE file = CreateFileW(files[at].c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
		if (file != INVALID_HANDLE_VALUE) {
			dat.resize(GetFileSize(file, nullptr));
			DWORD got = 0;
			if (!ReadFile(file, dat.data(), (DWORD)dat.size(), &got, nullptr) || got != dat.size()) dat.clear();
			CloseHandle(file);
		}
		HostLog("model test: %zu %ls", at, files[at].c_str());
	}
	UINT id = dat.empty() ? (UINT)character : MakeVariant(character, dat, 0x7E57000000000000ull + at);
	static size_t counted = (size_t)-1;
	if (!(id >> 16) && counted != at) counted = at, refused++;
	return id;
}

// The id another player's stand-in loads: their character, or a variant with their own model once it's here
extern "C" UINT HostNetModelId(int ghost, int character) {
	if (character < 0 || character >= CHARACTERS) return (UINT)character;
	if (const char * test = getenv("JSRF_MODEL_TEST")) return TestModel(character, test);
	if (!wire::MODELS_ONLINE) return (UINT)character;
	const std::vector<uint8_t> * dat = nullptr, * bin = nullptr;
	uint64_t hash = 0;
	if (!HostNetModel(ghost, character, &dat, &bin, &hash)) return (UINT)character;
	return MakeVariant(character, *dat, hash);
}

// The game loads a variant, and later frees it (src/JSRF/Player/NetGhost.cpp)
extern "C" void HostNetModelHeld(UINT id) {
	unsigned k = id >> 16;
	if (k && k < 256) s_variant[k].held = true;
}
extern "C" void HostNetModelFreed(UINT id) {
	unsigned k = id >> 16;
	if (k && k < 256) ClearVariant(k);
}
