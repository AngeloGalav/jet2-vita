// Every unit of the game is compiled with this in front of it. What the game itself
// keeps between two ticks is then in sections of its own, apart from the host's: its data, which host/rollback.cpp
// saves and puts back, and its code, by which the heap tells a block the game asked for from one the host did
// (host/crt.cpp).
#ifndef JET2_STATE
#define JET2_STATE 1   // (the host's units are given it by build.py)
#endif
#if defined(_MSC_VER) && !defined(__clang__)
#pragma bss_seg("gbss")
#pragma data_seg("gdata")
#pragma code_seg("gtext")
#elif defined(__APPLE__)
#pragma clang section bss="__DATA,__gbss" data="__DATA,__gdata" text="__TEXT,__gtext"
#else
#pragma clang section bss="gbss" data="gdata" text="gtext"
#endif
