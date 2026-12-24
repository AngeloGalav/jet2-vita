// Read before everything else by the host's units of a released build (vita/build.py --release): the tests' switches
// (getenv("JSRF_...")) are answered here, none of them being on, so that the compiler leaves out what they turn on.
#pragma once
#include <stdlib.h>
#include <string.h>
#ifdef __cplusplus
#include <cstdlib>
#endif
static inline __attribute__((always_inline)) char * HostNoSwitch(const char * name) {
	if (__builtin_strncmp(name, "JSRF_", 5)) return getenv(name);
	if (!__builtin_strcmp(name, "JSRF_SAVE")) return getenv(name);      // (no test's here: main says where the saves are)
	if (!__builtin_strcmp(name, "JSRF_INPUTLOG")) return (char *)"0";   // (the pads are recorded unless it is 0)
	return nullptr;
}
#define getenv HostNoSwitch
