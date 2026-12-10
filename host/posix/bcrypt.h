// <bcrypt.h> for the systems that are not Windows: the system's random bytes, the one thing asked of it.
#pragma once
#include <windows.h>
#include <stdlib.h>
#ifndef __APPLE__
#include <sys/random.h>
#endif
#define BCRYPT_USE_SYSTEM_PREFERRED_RNG 2
static inline LONG BCryptGenRandom(void *, unsigned char * out, ULONG bytes, ULONG) {
#ifdef __APPLE__
	arc4random_buf(out, bytes);
#else
	for (ULONG got = 0; got < bytes;) { ssize_t n = getrandom(out + got, bytes - got, 0); if (n > 0) got += (ULONG)n; }
#endif
	return 0;
}
