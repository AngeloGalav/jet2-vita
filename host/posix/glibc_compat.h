// Force-included in every unit built for Linux (build.py's target_flags), the launcher's included.
// The sysroot is Ubuntu's, glibc 2.43, which gave these libm functions new versions; a program linked against it
// takes those and will not start on an older glibc. Their old versions are in every glibc since x86-64's first
// (2.2.5) and compute the same, so the game names those: with them, nothing it links needs more than glibc 2.38
// (Ubuntu 24.04, Debian 13, Fedora 39, SteamOS 3.5 and newer). tools/package.py refuses a release that needs more.
// The same header is put in front of SDL3's units when tools/sdl3_linux.py builds it.
#pragma once
#if defined(__linux__) && defined(__x86_64__) && !defined(__ASSEMBLER__)
__asm__(".symver acosf,acosf@GLIBC_2.2.5");
__asm__(".symver asinf,asinf@GLIBC_2.2.5");
__asm__(".symver atan2f,atan2f@GLIBC_2.2.5");
__asm__(".symver log10f,log10f@GLIBC_2.2.5");
__asm__(".symver sqrtf,sqrtf@GLIBC_2.2.5");
#endif
