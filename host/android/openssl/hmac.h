// <openssl/hmac.h> for Android: see evp.h. The key is no longer than a block (host/net.cpp's is 32 bytes).
#pragma once
#include "evp.h"
inline uint8_t * HMAC(const EVP_MD * md, const void * key, int keyBytes, const uint8_t * data, size_t n, uint8_t * out, unsigned * size) {
	uint8_t inner[64] = {}, outer[64], hash[32];
	if (keyBytes > 64) return nullptr;
	memcpy(inner, key, keyBytes);
	for (int i = 0; i < 64; i++) outer[i] = inner[i] ^ 0x5c, inner[i] ^= 0x36;
	EVP_MD_CTX c;
	EVP_DigestInit_ex(&c, md, nullptr);
	EVP_DigestUpdate(&c, inner, 64);
	EVP_DigestUpdate(&c, data, n);
	EVP_DigestFinal_ex(&c, hash, nullptr);
	EVP_DigestInit_ex(&c, md, nullptr);
	EVP_DigestUpdate(&c, outer, 64);
	EVP_DigestUpdate(&c, hash, 32);
	EVP_DigestFinal_ex(&c, out, size);
	return out;
}
