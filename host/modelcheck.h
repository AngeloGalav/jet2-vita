#pragma once
// Checks a character .dat from another player before the game loads it. The game's loaders trust every offset, count
// and size in it, so anything they would read or write out of bounds, or loop on, is refused here. Shared by the game
// and the server; no game headers.
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

namespace modelcheck {

const size_t MOST_DAT = 4u << 20;
const uint32_t MOST_TRIANGLES = 60000;   // of one model (the disc's have 2,500 at most, players' own 18,000)

struct Region { size_t at, size; };

class Checker {
public:
	Checker(const uint8_t * data, size_t size) : data(data), size(size) {}
	std::string error;

	bool Fail(const char * what, size_t at) {
		if (error.empty()) error = std::string(what) + " at " + std::to_string(at);
		return false;
	}
	bool Inside(size_t at, size_t bytes) const { return at <= size && bytes <= size - at; }
	uint32_t U32(size_t at) const { uint32_t v; memcpy(&v, data + at, 4); return v; }
	uint16_t U16(size_t at) const { uint16_t v; memcpy(&v, data + at, 2); return v; }

	// A section (FileSection: count at +4, entries {offset, next, size, unused} from +0x10, offsets from the section)
	// as the game walks it: the first `walked` entries. Every entry the game reads must be whole and inside `within`,
	// and their regions must lie inside it too and not overlap each other, so nothing is relocated twice.
	bool Section(Region within, size_t at, uint32_t most, std::vector<Region> & entries, uint32_t * count = nullptr) {
		entries.clear();
		if (at < within.at || !Inside(at, 0x10) || at + 0x10 > within.at + within.size) return Fail("section header outside", at);
		if (at % 4) return Fail("section not aligned", at);
		uint32_t n = U32(at + 4);
		if (count) *count = n;
		if (n > most || n > within.size / 0x10) return Fail("too many entries", at);   // (whole ones don't overlap)
		std::vector<Region> used = { { at, 0x10 } };   // headers and data, which mustn't overlap
		size_t entry = at + 0x10;
		for (uint32_t i = 0; i < n; i++) {
			if (entry < within.at || !Inside(entry, 0x10) || entry + 0x10 > within.at + within.size || entry % 4)
				return Fail("entry header outside", entry);
			used.push_back({ entry, 0x10 });
			uint32_t offset = U32(entry), next = U32(entry + 4), bytes = U32(entry + 8);
			if (bytes) {
				size_t from = at + offset;
				if (offset > size || !Inside(from, bytes) || from < within.at || from + bytes > within.at + within.size)
					return Fail("entry outside its section", entry);
				if (from % 4) return Fail("entry not aligned", entry);
				entries.push_back({ from, bytes });
				used.push_back({ from, bytes });
			} else {
				entries.push_back({ 0, 0 });
			}
			if (next > size) return Fail("bad next entry", entry);
			entry = at + next;
		}
		std::sort(used.begin(), used.end(), [](const Region & a, const Region & b) { return a.at < b.at; });
		for (size_t i = 1; i < used.size(); i++)
			if (used[i].at < used[i - 1].at + used[i - 1].size) return Fail("entries overlap", used[i].at);
		return true;
	}

	// A texture record (CTextureSlots::ParseTexture, CMGameGL::LoadTexture): key, desc at +0x10, pixels from +0x20.
	// Only what the disc's characters use: square DXT1/DXT3, width a power of two, no other flags.
	bool Texture(Region r) {
		if (r.size < 0x20) return Fail("texture too small", r.at);
		uint32_t key = U32(r.at), flags = U32(r.at + 0x18), levels = U32(r.at + 0x1C);
		uint32_t width = U16(r.at + 0x14), height = U16(r.at + 0x16);
		if (!key || (key >= 0x100 && key <= 0x103) || (key >= 0x10000 && key <= 0x100FF) || key == 0xFFFFFFFF)
			return Fail("reserved texture key", r.at);
		if (flags != 0x105 && flags != 0x106 && flags != 0x505 && flags != 0x506) return Fail("texture format", r.at);
		if (height || width < 4 || width > 1024 || (width & (width - 1))) return Fail("texture size", r.at);
		unsigned chain = 1;
		while ((width >> chain) >= 1) chain++;
		uint32_t used = 1;
		if (flags & 0x400) {
			// the game clamps the count itself (mods often keep a bigger texture's); what's left must fit the chain
			if (levels < 1 || levels > 31) return Fail("texture levels", r.at);
			used = levels;
			for (uint32_t level = used - 1; level >= 1; level--)
				if ((width >> level) >= 4) { used = level + 1; break; }
			if (used > chain) return Fail("texture levels", r.at);
		}
		size_t need = 0;
		for (uint32_t i = 0; i < used; i++) {
			size_t w = width >> i;
			need += w * w / 16 * ((flags & 0xF) == 6 ? 16 : 8);
		}
		if (need > r.size - 0x20) return Fail("texture data short", r.at);
		pixels += need;
		return true;
	}

	// A block of texture keys a model draws with: a count, then that many keys
	bool Keys(Region r) {
		if (r.size < 4) return Fail("key block too small", r.at);
		uint32_t n = U32(r.at);
		if (n > (r.size - 4) / 4) return Fail("key block short", r.at);
		return true;
	}

	// A model (WideFiles.cpp's ModelNodes, then Progress/CLayered/CGiza/CSkin Create and their draws): a node count at
	// +4, then from +0x10 (the base of every offset inside) nodes of 0x80 bytes in an exact preorder tree.
	struct Model { bool present = false; uint32_t count = 0, matrices = 0; std::vector<int> child, sibling; };
	bool CheckModel(Region r, int section, Model & m) {
		const size_t base = r.at + 0x10, end = r.at + r.size;
		if (r.size < 0x10) return Fail("model too small", r.at);
		uint32_t count = U32(r.at + 4);
		if (count < 1 || count > 64 || 0x10 + (size_t)count * 0x80 > r.size) return Fail("model node count", r.at);
		auto within = [&](uint32_t offset, size_t bytes) { return base + offset >= base && base + offset <= end && bytes <= end - (base + offset); };
		m.present = true;
		m.count = count;
		m.child.assign(count, -1), m.sibling.assign(count, -1);
		for (uint32_t i = 0; i < count; i++) {
			size_t node = base + (size_t)i * 0x80;
			for (int link = 0; link < 2; link++) {
				uint32_t v = U32(node + (link ? 0x64 : 0x60));
				if (!v) continue;
				if (v % 0x80 || v / 0x80 >= count) return Fail("model node link", node);
				(link ? m.sibling : m.child)[i] = (int)(v / 0x80);
			}
		}
		// child first, then sibling, from node 0, must visit 0, 1, ..., count-1 once each: no loops, nothing shared
		{
			std::vector<int> stack = { 0 };
			uint32_t next = 0;
			while (!stack.empty()) {
				int n = stack.back();
				stack.pop_back();
				if ((uint32_t)n != next || next >= count) return Fail("model tree order", r.at);
				next++;
				if (m.sibling[n] >= 0) stack.push_back(m.sibling[n]);
				if (m.child[n] >= 0) stack.push_back(m.child[n]);
			}
			if (next != count) return Fail("model tree order", r.at);
		}
		// the last node's mesh decides how the model is drawn (ReadLastModelKind)
		uint32_t lastModel = U32(base + (size_t)(count - 1) * 0x80);
		if (!lastModel || !within(lastModel, 0x20)) return Fail("model has no last mesh", r.at);
		uint32_t lastFlags = U32(base + lastModel + 8);
		bool unlinked;
		if (section == 5) {
			if (lastFlags != 0x12) return Fail("skinned model kind", r.at);
			unlinked = false;
		} else {
			if ((lastFlags & 0x1008) != 0x1008) return Fail("model kind", r.at);
			unlinked = true;
		}
		if (unlinked) {
			// UnlinkLastSibling takes the last of the first sibling list down the child chain: it must be the last node
			if (m.child[count - 1] >= 0 || m.sibling[count - 1] >= 0) return Fail("model second mesh", r.at);
			int n = 0;
			while (n >= 0 && m.sibling[n] < 0) n = m.child[n];
			if (n >= 0)
				while (m.sibling[n] >= 0) n = m.sibling[n];
			if (count > 1 && (uint32_t)n != count - 1) return Fail("model second mesh", r.at);   // (one node: nothing unlinked)
		}
		m.matrices = unlinked ? count - 1 : count;
		if (m.matrices > 21) return Fail("model too many bones", r.at);
		if (section == 7 && (count < 2 || m.child[0] < 0)) return Fail("cloth model", r.at);
		uint32_t partsTotal = 0, skinVertices = 0, skinIndices = 0;
		uint64_t triangles = 0;
		std::vector<size_t> distinct;   // CollectTextures makes a handle per material address
		int skinKind = -1;
		for (uint32_t i = 0; i < count; i++) {
			size_t node = base + (size_t)i * 0x80;
			uint32_t mesh = U32(node), textures = U32(node + 4), textureCount = U32(node + 0x6C);
			uint32_t parts = U32(node + 0x70), partCount = U32(node + 0x74);
			// materials (CollectTextures, StoreMaterial)
			if (!textures != !textureCount || textureCount > 32) return Fail("model materials", node);
			if (textures && !within(textures, (size_t)textureCount * 0x14)) return Fail("model materials outside", node);
			for (uint32_t t = 0; t < (textures && !partCount ? 1 : textureCount); t++) distinct.push_back(textures + t * 0x14);
			for (uint32_t t = 0; t < textureCount; t++) {
				uint32_t spec = U32(base + textures + t * 0x14 + 4);
				if ((spec & 0xFFFFFF) != 0xFFFFFF && (spec & 0xFFFFFF) != 0xFF0000 && ((spec >> 16) & 7) != 7 && ((spec >> 20) & 0xF) > 6)
					return Fail("material blend", node);
			}
			if (!parts != !partCount || partCount > 1024) return Fail("model parts", node);
			if (parts && !within(parts, (size_t)partCount * 0x20)) return Fail("model parts outside", node);
			partsTotal += partCount;
			if (section == 5 && i < m.matrices && !mesh) return Fail("skinned node without mesh", node);
			if (!mesh) {
				if (partCount) return Fail("parts without mesh", node);
				continue;
			}
			if (!within(mesh, 0x20)) return Fail("mesh outside", node);
			size_t d = base + mesh;
			uint32_t vertices = U32(d), vertexCount = U32(d + 4), flags = U32(d + 8), stride = U32(d + 0xC);
			uint32_t indices = U32(d + 0x10), indexCount = U32(d + 0x14), kind = U32(d + 0x18);
			static const uint32_t LAYOUTS[][2] = { { 0x112, 0x20 }, { 0x192, 0x24 }, { 0x212, 0x28 }, { 0x1118, 0x28 },
			                                       { 0x1198, 0x2C }, { 0x1218, 0x30 }, { 0x12, 0x18 } };
			bool layout = false;
			for (auto & l : LAYOUTS) layout = layout || (l[0] == flags && l[1] == stride);
			if (!layout) return Fail("mesh vertex layout", d);
			if (vertexCount < 1 || vertexCount > 65535 || !within(vertices, (size_t)vertexCount * stride)) return Fail("mesh vertices", d);
			if (indexCount < 1 || indexCount > 196605 || !within(indices, (size_t)indexCount * 2) || (base + indices) % 2)
				return Fail("mesh indices", d);
			if (kind > 1 || (kind == 0 && indexCount % 3) || (kind == 1 && indexCount < 3)) return Fail("mesh primitive", d);
			for (uint32_t k = 0; k < indexCount; k++)
				if (U16(base + indices + 2 * k) >= vertexCount) return Fail("mesh index out of range", d);
			uint64_t drawn = 0;
			for (uint32_t k = 0; k < partCount; k++) {
				size_t part = base + parts + (size_t)k * 0x20;
				// (the material at +0x10 may be one the node lacks: CMGameGL gives that a spare slot)
				uint32_t some = U32(part), first = U32(part + 4), sphere = U32(part + 0x1C);
				uint64_t n = kind == 1 ? (uint64_t)some + 2 : (uint64_t)some * 3;
				if (!some || (uint64_t)first + n > indexCount) return Fail("mesh part range", part);
				if (sphere && sphere != 0xFFFFFFFF && sphere != 0xCDCDCDCD && !within(sphere, 16)) return Fail("mesh part sphere", part);
				drawn += n;
			}
			// (each part has triangles of its own: the same ones drawn by many would take a frame seconds)
			if (drawn > (uint64_t)indexCount + (kind == 1 ? 2 * (uint64_t)partCount : 0)) return Fail("mesh drawn more than once", d);
			triangles += kind == 1 ? indexCount - 2 : indexCount / 3;
			if (triangles > MOST_TRIANGLES) return Fail("model too many triangles", d);
			if (section == 5 && i < m.matrices) {
				if (skinKind < 0) skinKind = (int)kind;
				if ((int)kind != skinKind) return Fail("skinned mesh kinds differ", d);
				skinVertices += vertexCount, skinIndices += indexCount + 3;
			}
		}
		std::sort(distinct.begin(), distinct.end());
		uint32_t materialsHere = (uint32_t)(std::unique(distinct.begin(), distinct.end()) - distinct.begin());
		if (partsTotal > 4096 || materialsHere > 64) return Fail("model too big", r.at);
		if (skinVertices > 65535 || skinIndices > 196605) return Fail("skinned model too big", r.at);
		materials += materialsHere;
		return true;
	}

	const uint8_t * data;
	size_t size;
	size_t pixels = 0;      // texture bytes the game will upload
	uint32_t materials = 0;
};

// The models of a .dat, by section (1, 3, 5, 7) and entry, for comparing with the disc's
struct Models { std::vector<Checker::Model> slot[8]; };

// A character .dat: ten sections (FileManager::ParsePlayerDat)
inline bool CheckDat(const uint8_t * data, size_t size, std::string * why = nullptr, Models * out = nullptr) {
	Checker c(data, size);
	auto done = [&](bool ok) { if (why) *why = c.error; return ok; };
	if (size > MOST_DAT) return done(c.Fail("file too big", 0));
	Models models;
	std::vector<Region> root, entries;
	if (!c.Section({ 0, size }, 0, 10, root)) return done(false);
	for (size_t i = 0; i < root.size(); i++) {
		if (!root[i].size) continue;
		static const uint32_t MOST[10] = { 13, 13, 1, 1, 1, 1, 10, 10, 4, 1 };
		uint32_t count = 0;
		if (!c.Section(root[i], root[i].at, i == 8 ? MOST[i] : 0xFFFFFFFF, entries, &count)) return done(false);
		if (i >= 8)   // (every texture's key is read, those the game does not get to as well: host/skins.cpp)
			for (const Region & e : entries)
				if (e.size && e.size < 0x20) return done(c.Fail("texture too small", e.at));
		if (entries.size() > MOST[i] && i != 8) entries.resize(MOST[i]);   // the game stops there
		if (i < 8 && i % 2) models.slot[i].resize(entries.size());
		for (size_t j = 0; j < entries.size(); j++) {
			const Region & e = entries[j];
			if (!e.size) continue;
			bool ok = i == 8 || i == 9 ? c.Texture(e) : i % 2 == 0 ? c.Keys(e) : c.CheckModel(e, (int)i, models.slot[i][j]);
			if (!ok) return done(false);
		}
	}
	// models[0] and the section 3 model are drawn without a check; every model is drawn at models[0]'s bones
	auto & body = models.slot[1];
	if (body.empty() || !body[0].present) return done(c.Fail("no body model", 0));
	if (models.slot[3].empty() || !models.slot[3][0].present) return done(c.Fail("no section 3 model", 0));
	for (int i = 1; i <= 5; i += 2)   // (section 7 is cloth, drawn at its own bones)
		for (auto & m : models.slot[i])
			if (m.present && m.matrices > body[0].matrices) return done(c.Fail("model has more bones than the body", 0));
	if (c.materials > 400) return done(c.Fail("too many materials", 0));
	if (out) *out = std::move(models);
	return done(true);
}

// A downloaded .dat must have the disc character's skeleton and its models where the disc has them: the disc's .bin
// animates it, and the game draws models by slot without checking they exist
inline bool Fits(const Models & mine, const Models & disc, std::string * why = nullptr) {
	auto no = [&](const char * what) { if (why) *why = what; return false; };
	for (int i = 1; i <= 5; i += 2)
		for (size_t j = 0; j < disc.slot[i].size(); j++)
			if (disc.slot[i][j].present && (j >= mine.slot[i].size() || !mine.slot[i][j].present)) return no("a model the character has is missing");
	const Checker::Model & a = mine.slot[1][0], & b = disc.slot[1][0];
	if (a.count != b.count || a.child != b.child || a.sibling != b.sibling) return no("a different skeleton");
	return true;
}

// A character .bin is never taken: a model must fit the disc's (Fits)
inline bool CheckBin(const uint8_t *, size_t, std::string * why = nullptr) {
	if (why) *why = "a .bin isn't sent";
	return false;
}

}   // namespace modelcheck
