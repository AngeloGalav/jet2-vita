// Reads a file vita/pack.py made small (squeeze.h) as if it were the disc's own: any part of it, from any place.
#pragma once
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>

#include <algorithm>
#include <new>

#include "squeeze.h"

namespace squeeze {

class File {
public:
	uint32_t size = 0;      // the disc's
	uint64_t read = 0;      // the bytes the card gave

	// The file in fd if it is one of these, or null, and then fd reads from its beginning as it did
	static File * Open(int fd) {
		Header header;
		if (!All(fd, &header, sizeof header, 0) || header.mark != MARK || header.blocks != Blocks(header.size) || !header.blocks) return nullptr;
		File * file = new (std::nothrow) File;
		if (!file) return nullptr;
		const size_t bytes = (size_t(header.blocks) + 1) * 4;
		file->fd = fd, file->size = header.size, file->blocks = header.blocks;
		file->places = (uint32_t *)malloc(bytes);
		bool good = file->places && All(fd, file->places, bytes, sizeof header);
		for (uint32_t i = 0; good && i < header.blocks; i++) {
			const uint32_t from = file->places[i], to = file->places[i + 1];
			good = to > from && to - from <= file->Of(i);
		}
		if (good) return file;
		delete file;
		return nullptr;
	}
	~File() { free(places), free(block), pthread_mutex_destroy(&lock); }

	// bytes of the disc's file from the place at; how many there were, or -1 with errno
	ssize_t Read(void * buffer, size_t bytes, uint64_t at) {
		if (at >= size) return 0;
		bytes = std::min<uint64_t>(bytes, size - at);
		pthread_mutex_lock(&lock);
		uint8_t * to = (uint8_t *)buffer;
		size_t left = bytes;
		uint8_t * packed = nullptr;   // what the card gave of the blocks [first, last)
		uint32_t first = 0, last = 0;
		bool good = true;
		while (good && left) {
			const uint32_t i = uint32_t(at / BLOCK), within = uint32_t(at % BLOCK), whole = Of(i);
			const size_t some = std::min<size_t>(left, whole - within);
			if (some < whole && held == i) {
				memcpy(to, block + within, some);
			} else {
				if (i >= last || !packed) {   // as many blocks at once as are wanted, to half a megabyte: the card is slow to begin
					first = i, last = i + 1;
					const uint32_t end = uint32_t((at + left - 1) / BLOCK) + 1;
					while (last < end && places[last + 1] - places[first] <= PIECE) last++;
					if (!packed) packed = (uint8_t *)malloc(std::max(PIECE, BLOCK));
					if (!packed) errno = ENOMEM, good = false;
					else good = All(fd, packed, places[last] - places[first], places[first]), read += places[last] - places[first];
					if (!good) break;
				}
				const uint8_t * from = packed + (places[i] - places[first]);
				const size_t small = places[i + 1] - places[i];
				uint8_t * out = to;
				if (some < whole) {   // a part of a block: the block is kept, as the next part is mostly asked for next
					if (!block) block = (uint8_t *)malloc(BLOCK);
					held = ~0u, out = block;
					if (!out) { errno = ENOMEM, good = false; break; }
				}
				if (small == whole) memcpy(out, from, whole);
				else good = Decode(from, small, out, whole);
				if (!good) { errno = EIO; break; }
				if (out == block) held = i, memcpy(to, block + within, some);
			}
			to += some, at += some, left -= some;
		}
		free(packed);
		pthread_mutex_unlock(&lock);
		return good ? ssize_t(bytes) : -1;
	}

private:
	static constexpr uint32_t PIECE = 512 << 10;
	int fd = -1;
	uint32_t blocks = 0, held = ~0u;
	uint32_t * places = nullptr;
	uint8_t * block = nullptr;   // the block held
	pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

	uint32_t Of(uint32_t i) const { return std::min(size - i * BLOCK, BLOCK); }
	static bool All(int fd, void * to, size_t bytes, uint64_t at) {
		for (size_t got = 0; got < bytes;) {
			ssize_t n = pread(fd, (char *)to + got, bytes - got, off_t(at + got));
			if (n < 0 && errno == EINTR) continue;
			if (n <= 0) { if (!n) errno = EIO; return false; }
			got += n;
		}
		return true;
	}
};

}  // namespace squeeze
