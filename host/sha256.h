// SHA-256 and its HMAC (FIPS 180-4, RFC 2104), the same code on every system: the key and the tag of a session's packets
// (host/net.cpp), the signature of the Android app (launch/apk.h) and the check of a downloaded update (launch/launcher.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>
#include <array>

typedef std::array<uint8_t, 32> Sha256Hash;

struct Sha256 {
	uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	uint8_t block[64];
	size_t used = 0;
	uint64_t total = 0;

	static uint32_t Turn(uint32_t x, int n) { return x >> n | x << (32 - n); }
	void Block(const uint8_t * p) {
		static const uint32_t k[64] = {
			0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
			0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
			0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
			0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
			0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
			0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
		uint32_t w[64], v[8];
		for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
		for (int i = 16; i < 64; i++)
			w[i] = w[i - 16] + (Turn(w[i - 15], 7) ^ Turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (Turn(w[i - 2], 17) ^ Turn(w[i - 2], 19) ^ w[i - 2] >> 10);
		memcpy(v, h, sizeof v);
		for (int i = 0; i < 64; i++) {
			uint32_t a = v[7] + (Turn(v[4], 6) ^ Turn(v[4], 11) ^ Turn(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
			uint32_t b = (Turn(v[0], 2) ^ Turn(v[0], 13) ^ Turn(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
			v[7] = v[6], v[6] = v[5], v[5] = v[4], v[4] = v[3] + a, v[3] = v[2], v[2] = v[1], v[1] = v[0], v[0] = a + b;
		}
		for (int i = 0; i < 8; i++) h[i] += v[i];
	}
	void Add(const void * data, size_t bytes) {
		const uint8_t * p = (const uint8_t *)data;
		total += bytes;
		while (bytes) {
			if (!used && bytes >= 64) {
				Block(p), p += 64, bytes -= 64;
				continue;
			}
			size_t n = (std::min)(bytes, 64 - used);
			memcpy(block + used, p, n);
			used += n, p += n, bytes -= n;
			if (used == 64) Block(block), used = 0;
		}
	}
	Sha256Hash End() {
		uint64_t bits = total * 8;
		uint8_t pad[72] = { 0x80 };
		size_t n = (used < 56 ? 56 : 120) - used;
		for (int i = 0; i < 8; i++) pad[n + i] = (uint8_t)(bits >> (56 - 8 * i));
		Add(pad, n + 8);
		Sha256Hash out;
		for (int i = 0; i < 32; i++) out[i] = (uint8_t)(h[i / 4] >> (24 - 8 * (i % 4)));
		return out;
	}
};

inline Sha256Hash HmacSha256(const uint8_t (&key)[32], const void * data, size_t bytes) {
	uint8_t inner[64], outer[64];
	for (int i = 0; i < 64; i++) {
		uint8_t k = i < 32 ? key[i] : 0;
		inner[i] = k ^ 0x36, outer[i] = k ^ 0x5c;
	}
	Sha256 first, second;
	first.Add(inner, 64), first.Add(data, bytes);
	Sha256Hash hash = first.End();
	second.Add(outer, 64), second.Add(hash.data(), hash.size());
	return second.End();
}
