// The disc's files made small (vita/pack.py): the Xbox read them as they are from a hard disk; a Vita's memory card gives
// some 13 MB a second, and entering a mission reads 20 MB. Most are pictures and models that take a fifth of the room.
//
// A file is a header, where each block of 128 KB lies, and the blocks, each LZ4's block format or, where that saves
// nothing, as it was. Blocks stand alone, so a file is read from any place. The name stays the disc's: a file that begins
// with the mark is one of these, any other is read as it is.
#pragma once
#include <stdint.h>
#include <string.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

namespace squeeze {

constexpr uint32_t MARK = 0x315A534A;   // "JSZ1"
constexpr uint32_t BLOCK = 128 << 10;
struct Header { uint32_t mark, size, blocks, zero; };   // then blocks + 1 places in the file, the last its end

inline uint32_t Blocks(uint32_t size) { return size / BLOCK + (size % BLOCK != 0); }

inline void Copy16(uint8_t * to, const uint8_t * from) {
#ifdef __ARM_NEON
	vst1q_u8(to, vld1q_u8(from));
#else
	memcpy(to, from, 16);
#endif
}

// A block of LZ4's into exactly size bytes; false when it is not one, and nothing outside the two is ever touched
inline bool Decode(const uint8_t * in, size_t bytes, uint8_t * out, size_t size) {
	const uint8_t * const inEnd = in + bytes;
	uint8_t * const start = out, * const end = out + size;
	auto more = [&](size_t & length) {
		uint8_t b;
		do {
			if (in >= inEnd) return false;
			length += b = *in++;
		} while (b == 255);
		return true;
	};
	while (in < inEnd) {
		const unsigned token = *in++;
		size_t length = token >> 4;
		if (length < 15 && inEnd - in >= 16 && end - out >= 16) {
			Copy16(out, in);
		} else {
			if (length == 15 && !more(length)) return false;
			if (length > size_t(inEnd - in) || length > size_t(end - out)) return false;
			memcpy(out, in, length);
		}
		in += length, out += length;
		if (in == inEnd) return out == end;   // (the last have no match)
		if (inEnd - in < 2) return false;
		const size_t back = in[0] | in[1] << 8;
		in += 2;
		if (!back || back > size_t(out - start)) return false;
		length = token & 15;
		if (length == 15 && !more(length)) return false;
		length += 4;
		if (length > size_t(end - out)) return false;
		const uint8_t * from = out - back;
		uint8_t * const stop = out + length;
		if (size_t(end - out) >= length + 16) {   // room to write past the match's end: what follows writes over it
			if (back >= 16) {
				do Copy16(out, from), out += 16, from += 16; while (out < stop);
			} else {
				// (a short pattern: laid down once by bytes, then by its multiple of 16 bytes or more)
				size_t step = back;
				while (step < 16) step += back;
				uint8_t * p = out, * const first = out + (length < step ? length : step);
				while (p < first) *p++ = *from++;
				for (from = p - step; p < stop; p += 16, from += 16) Copy16(p, from);
			}
			out = stop;
		} else {
			while (out < stop) *out++ = *from++;
		}
	}
	return false;
}

}  // namespace squeeze
