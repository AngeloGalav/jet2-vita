// <openssl/evp.h> for Android, which has no OpenSSL for its apps: SHA-256 and its HMAC under the names host/net.cpp
// asks for them by, the one thing asked of it. (FIPS 180-4, RFC 2104)
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct EVP_MD_CTX { uint32_t h[8]; uint64_t bytes; uint8_t block[64]; };
struct EVP_MD {};
inline const EVP_MD * EVP_sha256() { static const EVP_MD md; return &md; }
inline EVP_MD_CTX * EVP_MD_CTX_new() { return new EVP_MD_CTX; }
inline void EVP_MD_CTX_free(EVP_MD_CTX * c) { delete c; }

inline int EVP_DigestInit_ex(EVP_MD_CTX * c, const EVP_MD *, void *) {
	static const uint32_t first[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	memcpy(c->h, first, sizeof first);
	c->bytes = 0;
	return 1;
}

inline void Sha256Block(uint32_t h[8], const uint8_t * p) {
	static const uint32_t k[64] = {
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
		0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
		0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
		0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
		0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
		0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
	auto r = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
	uint32_t w[64], s[8];
	for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | p[4 * i + 1] << 16 | p[4 * i + 2] << 8 | p[4 * i + 3];
	for (int i = 16; i < 64; i++)
		w[i] = w[i - 16] + (r(w[i - 15], 7) ^ r(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (r(w[i - 2], 17) ^ r(w[i - 2], 19) ^ w[i - 2] >> 10);
	memcpy(s, h, sizeof s);
	for (int i = 0; i < 64; i++) {
		uint32_t a = s[7] + (r(s[4], 6) ^ r(s[4], 11) ^ r(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
		uint32_t b = (r(s[0], 2) ^ r(s[0], 13) ^ r(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
		memmove(s + 1, s, 28);
		s[4] += a;
		s[0] = a + b;
	}
	for (int i = 0; i < 8; i++) h[i] += s[i];
}

inline int EVP_DigestUpdate(EVP_MD_CTX * c, const void * data, size_t n) {
	const uint8_t * p = (const uint8_t *)data;
	for (size_t i = 0; i < n; i++) {
		c->block[c->bytes++ % 64] = p[i];
		if (c->bytes % 64 == 0) Sha256Block(c->h, c->block);
	}
	return 1;
}

inline int EVP_DigestFinal_ex(EVP_MD_CTX * c, uint8_t * out, unsigned * size) {
	uint64_t bits = c->bytes * 8;
	uint8_t pad = 0x80, length[8];
	EVP_DigestUpdate(c, &pad, 1);
	for (pad = 0; c->bytes % 64 != 56;) EVP_DigestUpdate(c, &pad, 1);
	for (int i = 0; i < 8; i++) length[i] = (uint8_t)(bits >> (56 - 8 * i));
	EVP_DigestUpdate(c, length, 8);
	for (int i = 0; i < 32; i++) out[i] = (uint8_t)(c->h[i / 4] >> (24 - 8 * (i % 4)));
	if (size) *size = 32;
	return 1;
}
