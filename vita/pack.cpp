// Makes the disc's files small for the Vita's memory card (vita/src/squeeze.h; run by vita/pack.py).
// pack FROM TO: the files under FROM that become smaller into TO, by the same names; the others are not written.
// Each is unpacked again as the console does, and compared, before it is written.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "src/squeeze.h"

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

static uint32_t Four(const uint8_t * p) { uint32_t v; memcpy(&v, p, 4); return v; }

// LZ4's block format, with the longest match of all that begin alike, and a look at whether the next byte's is better
static void Encode(const uint8_t * data, size_t size, Bytes & out) {
	constexpr int BITS = 16, DEPTH = 512;
	std::vector<int> head(1 << BITS, -1), chain(size, -1);
	auto slot = [&](size_t i) { return Four(data + i) * 2654435761u >> (32 - BITS); };
	size_t known = 0;   // as far as the places are in the chains
	// (the last match begins twelve bytes before the end at the latest, and the last five bytes are literals)
	const size_t matchable = size >= 13 ? size - 12 : 0, matchEnd = size >= 5 ? size - 5 : 0;
	auto find = [&](size_t at, size_t & back) {
		for (; known <= at && known < matchable; known++) { int & h = head[slot(known)]; chain[known] = h; h = int(known); }
		size_t best = 0;
		int depth = DEPTH;
		for (int from = chain[at]; from >= 0 && at - from < 65536 && depth--; from = chain[from]) {
			if (best && (at + best >= matchEnd || data[from + best] != data[at + best])) continue;
			size_t n = 0;
			while (at + n < matchEnd && data[from + n] == data[at + n]) n++;
			if (n >= 4 && n > best) best = n, back = at - from;
		}
		return best;
	};
	auto put = [&](size_t from, size_t literals, size_t match, size_t back) {
		auto rest = [&](size_t n) { for (; n >= 255; n -= 255) out.push_back(255); out.push_back(uint8_t(n)); };
		size_t m = match ? match - 4 : 0;
		out.push_back(uint8_t(std::min<size_t>(literals, 15) << 4 | std::min<size_t>(m, 15)));
		if (literals >= 15) rest(literals - 15);
		out.insert(out.end(), data + from, data + from + literals);
		if (!match) return;
		out.push_back(uint8_t(back)), out.push_back(uint8_t(back >> 8));
		if (m >= 15) rest(m - 15);
	};
	size_t at = 0, done = 0;
	while (at < matchable) {
		size_t back = 0, length = find(at, back);
		if (!length) { at++; continue; }
		while (at + 1 < matchable) {
			size_t nextBack = 0, next = find(at + 1, nextBack);
			if (next <= length) break;
			at++, length = next, back = nextBack;
		}
		put(done, at - done, length, back);
		at += length, done = at;
	}
	put(done, size - done, 0, 0);
}

static Bytes Read(const fs::path & path) {
	std::ifstream file(path, std::ios::binary);
	return Bytes(std::istreambuf_iterator<char>(file), {});
}

static Bytes Pack(const Bytes & whole) {
	using namespace squeeze;
	const uint32_t size = uint32_t(whole.size()), blocks = Blocks(size);
	std::vector<uint32_t> places(blocks + 1);
	Bytes out(sizeof(Header) + places.size() * 4), block;
	for (uint32_t i = 0; i < blocks; i++) {
		const uint8_t * from = whole.data() + size_t(i) * BLOCK;
		const size_t n = std::min(size - i * BLOCK, BLOCK);
		block.clear();
		Encode(from, n, block);
		places[i] = uint32_t(out.size());
		if (block.size() < n) out.insert(out.end(), block.begin(), block.end());
		else out.insert(out.end(), from, from + n);   // (of its own size: as it was)
	}
	places[blocks] = uint32_t(out.size());
	const Header header = { MARK, size, blocks, 0 };
	memcpy(out.data(), &header, sizeof header);
	memcpy(out.data() + sizeof header, places.data(), places.size() * 4);
	return out;
}

static bool Same(const Bytes & packed, const Bytes & whole) {
	using namespace squeeze;
	Header header;
	memcpy(&header, packed.data(), sizeof header);
	std::vector<uint32_t> places(header.blocks + 1);
	memcpy(places.data(), packed.data() + sizeof header, places.size() * 4);
	Bytes back(header.size);
	for (uint32_t i = 0; i < header.blocks; i++) {
		const size_t n = std::min(header.size - i * BLOCK, BLOCK), bytes = places[i + 1] - places[i];
		uint8_t * to = back.data() + size_t(i) * BLOCK;
		if (bytes == n) memcpy(to, packed.data() + places[i], n);
		else if (!Decode(packed.data() + places[i], bytes, to, n)) return false;
	}
	return back == whole;
}

int main(int count, char ** arguments) {
	if (count != 3) return fprintf(stderr, "pack FROM TO\n"), 2;
	const fs::path from = arguments[1], to = arguments[2];
	std::vector<fs::path> files;
	for (const auto & entry : fs::recursive_directory_iterator(from)) {
		if (entry.is_regular_file()) files.push_back(fs::relative(entry.path(), from));
	}
	fs::create_directories(to);
	std::atomic<size_t> next{ 0 }, before{ 0 }, after{ 0 }, packed{ 0 };
	std::atomic<bool> failed{ false };
	auto work = [&] {
		for (size_t i; (i = next++) < files.size();) {
			const Bytes whole = Read(from / files[i]);
			std::string kind = files[i].extension().string();
			for (char & c : kind) c = char(tolower(c));
			// (music is packed already, and streamed; and a small file is one reading of the card either way)
			Bytes small;
			if (kind != ".adx" && whole.size() > 8192 && whole.size() < 0x7FFFFFFF) small = Pack(whole);
			const bool better = !small.empty() && small.size() < whole.size() / 10 * 9;
			if (better && !Same(small, whole)) {
				fprintf(stderr, "%s does not unpack to what it was\n", files[i].string().c_str());
				failed = true;
				continue;
			}
			if (!better) continue;
			std::error_code ignored;
			fs::create_directories((to / files[i]).parent_path(), ignored);
			std::ofstream file(to / files[i], std::ios::binary);
			file.write((const char *)small.data(), std::streamsize(small.size()));
			file.close();
			if (!file) fprintf(stderr, "%s could not be written\n", files[i].string().c_str()), failed = true;
			before += whole.size(), after += small.size(), packed++;
		}
	};
	std::vector<std::thread> threads;
	for (unsigned i = 0; i < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 16u); i++) threads.emplace_back(work);
	for (std::thread & t : threads) t.join();
	printf("%zu of %zu files made small: %zu MB, were %zu MB\n", packed.load(), files.size(), after >> 20, before >> 20);
	return failed;
}
