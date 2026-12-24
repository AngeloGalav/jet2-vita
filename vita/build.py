"""Builds Jet Set Radio Future for the PS Vita.

The Vita is a 32-bit machine: the Xbox's layouts are its own, so none of the x64 widening (x64/edits.py, ptr32_fixes,
wide.py, x64rewrite's pointer machinery) is needed or wanted. What the staging keeps from build.py is what every
non-Windows build needs: the src/ overlay, the C++ bodies of the units Smilebit wrote in x86 assembly (x64/MUSASHI,
met by sse2neon on the Vita's NEON), MSVC's int for plain enums, and X64_REWRITES' clang fixes.

The game's units are compiled by clang for armv7-a (the Vita's Cortex-A9, NEON, hard float) against vitasdk's
newlib, with vita/include/posix.h ahead of ptr32.h and the XDK's own headers last of all (-idirafter), unpatched:
their 32-bit x86 paths are the Vita's sizes. The host's units are the Linux build's, less the renderers, SDL's
window and pads, DXC and the x64 memory arena, plus vita/src's: vitaGL for the GPU, SceAudio for sound, SceCtrl
for the pad, and an SDL3-shaped shim over each where a host unit speaks SDL.

    python3 vita/build.py            stage, compile, link, pack the vpk
    python3 vita/build.py --stage    stage build/src and build/xdk only
    python3 vita/build.py --game     ... and compile the game's units
    python3 vita/build.py --host     ... and the host's and vita's
    python3 vita/build.py --link     ... and link
    python3 vita/build.py --vpk      ... and pack (the default does all)

Environment: VITASDK (default ~/vitasdk), CLANG, CLANGXX, JOBS, PARTIAL=1 (link what compiled).
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

VITA = Path(__file__).resolve().parent
PORT = VITA.parent
sys.path.insert(0, str(PORT))
import build as up   # noqa: E402  (build.py: the shadow's asm replacement, the enum rewrite, the aliases, unit flags)

SDK = Path(os.environ.get('VITASDK') or Path.home() / 'vitasdk')
CLANG = os.environ.get('CLANG', 'clang')
CLANGXX = os.environ.get('CLANGXX', 'clang++')
JOBS = int(os.environ.get('JOBS', os.cpu_count()))
UNDNAME = VITA / 'deps/bin/llvm-undname'
up.tool = lambda name: str(UNDNAME) if name == 'llvm-undname' else name   # alias_pairs undemangles MSVC names with it

BUILD = VITA / 'build'
SHADOW = BUILD / 'src'
XDK = BUILD / 'xdk'
OBJ = BUILD / 'obj'
HOST_OBJ = BUILD / 'host'
PORT_VERSION = (VITA / 'VERSION').read_text().strip()   # the port's own; Jet2's, which it is made from, is in ../VERSION
RELEASE = False   # --release: without the log, the tests' switches and the recordings (vita/src/memory_vita.cpp)
DEPS = VITA / 'deps'
VITA_SRC = VITA / 'src'
INCLUDE = VITA / 'include'
OUT = BUILD / 'out'
TITLE_ID = 'VJET2VITA'
EXE = OUT / 'eboot.elf'

up.SHADOW = SHADOW

ARCH = ['--target=armv7a-none-eabi', f'--sysroot={SDK / "arm-vita-eabi"}',
        '-mcpu=cortex-a9', '-mfpu=neon', '-mfloat-abi=hard',
        # The game's data is packed as the Xbox's processor lets it be: an animation's keys are floats at any even
        # address. The Vita's floating-point loads (vldr, ldrd, ldm) are a data abort at one that is no multiple of 4,
        # and the emulator's are not. So no pointer is trusted to be aligned: a float is loaded by ldr, which may be.
        '-fmax-type-align=1',
        # MSVC's char has a sign, and the game's code counts on it; this processor's has none unless it is asked for
        '-fsigned-char',
        # newlib's cdefs renames some C library names through this GCC macro (empty on ARM ELF), and clang has it not
        '-D__USER_LABEL_PREFIX__=']

# ---- staging: build/src and build/xdk --------------------------------------------------------------------------------

SOURCE_SUFFIXES = up.SOURCE_SUFFIXES


def sync_shadow():
    """build/src: Jet2's src with src/ over it, the asm units replaced by the port's C++ (x64/MUSASHI), MSVC's int
    for the enums, and X64_REWRITES' clang fixes. No widening: the Vita's pointers are the Xbox's."""
    if not (up.JET2 / 'src').is_dir():
        sys.exit('Jet2Decomp/ is empty: run git submodule update --init')
    overlaid = {p.relative_to(up.OVERLAY).as_posix() for p in up.OVERLAY.rglob('*') if p.is_file()}
    edits, _ = up.x64_edits()   # x64/edits.py's EDITS and HOOKS: the C library's names the game's own declarations
    wanted = set()              # clash with (CRI's cri_ext.h) are among them, and the rest are the Vita's no-ops
    # wide.py's WIDE too: the game keeps pointers in 32-bit integers under other names, and the decomp's sources are
    # written against the declarations that say so. On the Vita's 32-bit pointers those declarations are the Xbox's
    # own layout, so the edits carry over whole; the x64 build applies them the same way (build.py's x64_edits).
    wide = {}
    exec(compile((up.X64_FUNCS / 'wide.py').read_text(encoding='utf-8'), 'x64/wide.py', 'exec'), wide)
    fixes = wide.get('WIDE', {})
    for base in (up.JET2 / 'src', up.OVERLAY):
        if not base.exists():
            continue
        for path in base.rglob('*'):
            if not path.is_file():
                continue
            rel = path.relative_to(base).as_posix()
            if base != up.OVERLAY and rel in overlaid or base == up.OVERLAY and rel not in overlaid:
                continue
            wanted.add(rel)
            to = SHADOW / rel
            data = path.read_bytes()
            if path.suffix in SOURCE_SUFFIXES:
                text = data.decode('latin-1').replace('\r\n', '\n')
                if base != up.OVERLAY:
                    for old, new in edits.get(rel, ()):
                        n = text.count(old)
                        if n != 1:
                            sys.exit(f'edits.py: {rel} has {n} of {old!r}, not one')
                        text = text.replace(old, new)
                for old, new in fixes.get(rel, ()):
                    n = text.count(old)
                    if n == 0:      # (a pair of wide.py's for a line the Vita's own edits already changed)
                        continue
                    if n != 1:
                        sys.exit(f'wide.py: {rel} has {n} of {old!r}, not one')
                    text = text.replace(old, new)
                text = up.replace_asm_functions(rel, text)
                if rel.startswith(('JSRF/', 'MUSASHI/', 'CRI/')) and not rel.endswith('.c'):
                    text = up.enum_int(text)   # MSVC's int for every plain enum, on the Itanium ABI too
                for pattern, replacement in up.X64_REWRITES:
                    text = pattern.sub(replacement, text)
                data = text.encode('latin-1')
            if not to.exists() or to.read_bytes() != data:
                to.parent.mkdir(parents=True, exist_ok=True)
                to.write_bytes(data)
    for path in list(SHADOW.rglob('*')):
        if path.is_file() and path.relative_to(SHADOW).as_posix() not in wanted:
            path.unlink()
    return len(wanted)


def stage_xdk():
    """build/xdk: the XDK 4361's headers as they are. Their 32-bit paths are the Vita's; vita/include's intrin.h and
    posix.h, searched first, are what the x86 ones would ask for and the Vita has no."""
    src = up.XDK_INCLUDE
    if not (src / 'XTL.h').exists():
        sys.exit(f'{src / "XTL.h"} is missing: the XDK headers (see README)')
    if not XDK.exists():
        shutil.copytree(src, XDK)
    # the game and the XDK's own headers include some of them under another case (<xtl.h> for XTL.h, PSHPACK1.H
    # for pshpack1.h): Windows' file system let that pass. Aliases to a fixed point, for the aliases include too.
    lower = {p.name.lower(): p.name for p in XDK.iterdir()}
    def alias(name):
        real = lower.get(name.lower())
        if real and real != name and not (XDK / name).exists():
            (XDK / name).write_bytes((XDK / real).read_bytes())
            return True
        return False
    again = True
    while again:
        again = False
        for base in (XDK, SHADOW):
            for path in base.rglob('*'):
                if path.suffix not in ('.c', '.cpp', '.h', '.hpp', '.inc'):
                    continue
                for name in re.findall(r'^[ \t]*#[ \t]*include[ \t]*[<"]([\w.]+\.[hH])[>"]',
                                       path.read_text(encoding='latin-1', errors='replace'), re.M):
                    again |= alias(name)
    # WinBase.h maps the Interlocked functions onto the compiler's intrinsics and declares them as the kernel32
    # exports they are; clang has its own of those names, at a long the Vita's int is not. Say intrin.h first (the
    # port's, whose macros win over the builtins) and drop the declarations the macros now stand in for.
    for name in ('WinBase.h', 'winbase.h'):
        p = XDK / name
        if not p.exists():
            continue
        text = p.read_text(encoding='latin-1')
        text = text.replace('#if !defined(_NTOS_)\n#define InterlockedCompareExchange _InterlockedCompareExchange',
                            '#if !defined(_NTOS_)\n#include <intrin.h>\n#define InterlockedCompareExchange _InterlockedCompareExchange')
        text = re.sub(r'WINBASEAPI\s+(?:LONG|ULONG)\s+WINAPI\s+Interlocked(?:Increment|Decrement|Exchange|ExchangeAdd|CompareExchange)\s*\([^)]*\)\s*;',
                      '/* vita: intrin.h\'s macros stand for it */', text)
        p.write_text(text, encoding='latin-1')
    # WinNT.h shifts 64-bit values with the Pentium III's shld/shrd; the C is the same and the Vita has 64-bit shifts.
    for name in ('WinNT.h', 'winnt.h'):
      p = XDK / name
      if p.exists():
        text = p.read_text(encoding='latin-1')
        if '__asm' not in text:
            continue   # already ported, by this script on an earlier run
        for fn, expr in (('Int64ShllMod32', 'return (LONGLONG)((ULONGLONG)Value << (ShiftCount & 31));'),
                         ('Int64ShraMod32', 'return (LONGLONG)Value >> (ShiftCount & 31);'),
                         ('Int64ShrlMod32', 'return (ULONGLONG)((ULONGLONG)Value >> (ShiftCount & 31));')):
            text, n = re.subn(r'(\b' + fn + r'\s*\([^)]*\)\s*\{)(?:[^{}]|\{[^{}]*\})*\}', r'\1 ' + expr + ' }', text)
            if not n:
                sys.exit(f'WinNT.h: no {fn} to port')
        p.write_text(text, encoding='latin-1')
    for name, old, new in (
        ('excpt.h', 'unsigned long __cdecl _exception_code(void);', '/* vita: clang has the builtin */'),
        ('Excpt.h', 'unsigned long __cdecl _exception_code(void);', '/* vita: clang has the builtin */'),
        ('CrtDbg.h', '#define _CrtDbgBreak() __asm { int 3 }', '#define _CrtDbgBreak() __builtin_trap()'),
        ('crtdbg.h', '#define _CrtDbgBreak() __asm { int 3 }', '#define _CrtDbgBreak() __builtin_trap()'),
    ):
        p = XDK / name
        if p.exists() and old in p.read_text(encoding='latin-1'):
            p.write_text(p.read_text(encoding='latin-1').replace(old, new), encoding='latin-1')


# ---- the game's units --------------------------------------------------------------------------------------------------

CLANG_FLAGS = [
    '-fno-strict-aliasing', '-fwrapv', '-fno-delete-null-pointer-checks', '-ffp-contract=off',
    '-ftrivial-auto-var-init=zero', '-fno-vectorize', '-fno-slp-vectorize',
    '-Wno-c++11-narrowing', '-Wno-incompatible-pointer-types', '-Wno-implicit-function-declaration',
    '-Wno-int-conversion', '-w']
GAME_LANG = ['-fms-extensions', '-fms-compatibility', '-fms-compatibility-version=19.40', '-fdeclspec',
             '-fshort-wchar', '-Xclang', '-fno-wchar', '-mms-bitfields',
             # as MSVC, clang stops calling itself GCC in MS mode — and newlib's headers, like macOS's, write their
             # attributes behind __GNUC__'s existence (macOS's build says the same: build.py's target_flags)
             '-fgnuc-version=4.2.1']
SSE_INCLUDES = [f'-I{PORT / "x64/arm64"}', f'-I{PORT / ".local/headers/sse2neon"}',
                '-DSSE2NEON_PRECISE_MINMAX=1', '-DSSE2NEON_PRECISE_SQRT=1', '-DSSE2NEON_PRECISE_DIV=1']

# vitasdk's C++ library is GCC 15's libstdc++; clang does not look for it on its own at this target
GCC_VER = next((d.name for d in (SDK / 'arm-vita-eabi/include/c++').iterdir() if d.is_dir()), None)
CXX_PATCH = BUILD / 'cxx'
CXX_BASE = ([f'-isystem', str(SDK / f'arm-vita-eabi/include/c++/{GCC_VER}'),
             f'-isystem', str(SDK / f'arm-vita-eabi/include/c++/{GCC_VER}/arm-vita-eabi')] if GCC_VER else [])
# the game's units, with wchar_t a name for unsigned short, want the patched copies; the host's, with wchar_t its own
# type as libstdc++ was built for, the system's own
CXX_INCLUDES = ([f'-isystem', str(CXX_PATCH)] if GCC_VER else []) + CXX_BASE


def patch_cxx():
    """libstdc++ headers as the build sees them: with wchar_t a name for unsigned short (-fno-wchar), every
    specialization libstdc++ writes for both is one written twice. These three carry them; the copies drop the
    wchar_t one and are searched first. (Android's build does the same trick to libc++: build.py's android_includes.)"""
    if not GCC_VER:
        return
    src = SDK / 'arm-vita-eabi/include/c++' / GCC_VER
    def drop_wchar_specialization(text, marker):
        """Delete the `template<> struct marker<wchar_t> ... };` block: with wchar_t a name for unsigned short,
        libstdc++ would write that specialization twice. Braces are counted, not searched: the bodies hold
        `enum { __value = 1 };` of their own."""
        i = text.find(marker)
        if i < 0:
            sys.exit(f'libstdc++: no {marker}')
        start = text.rfind('template<>', 0, i)
        j = text.find('{', i)
        depth = 0
        while True:
            c = text[j]
            depth += {'{': 1, '}': -1}.get(c, 0)
            j += 1
            if depth == 0:
                break
        if text[j] == ';':
            j += 1
        return text[:start] + text[j:]
    for name in ('cstddef', 'limits', 'type_traits', 'bits/cpp_type_traits.h', 'bits/functional_hash.h'):
        text = (src / name).read_text(encoding='utf-8')
        if name == 'cstddef':
            text = text.replace('  template<> struct __byte_operand<wchar_t> { using __type = byte; };\n', '')
        elif name == 'limits':
            text = re.sub(r'  /// numeric_limits<wchar_t> specialization\.\n(?:.|\n)*?\n    \};\n', '', text, count=1)
        elif name == 'bits/functional_hash.h':
            text = text.replace('  /// Explicit specialization for wchar_t.\n  _Cxx_hashtable_define_trivial_hash(wchar_t)\n', '')
        elif name == 'type_traits':
            for m in ('struct __is_integral_helper<wchar_t>', 'struct __make_unsigned<wchar_t>', 'struct __make_signed<wchar_t>'):
                text = drop_wchar_specialization(text, m)
        elif name == 'bits/cpp_type_traits.h':
            for m in ('struct __is_integer<wchar_t>', 'struct __is_char<wchar_t>'):
                text = drop_wchar_specialization(text, m)
        to = CXX_PATCH / name
        to.parent.mkdir(parents=True, exist_ok=True)
        if not to.exists() or to.read_text(encoding='utf-8') != text:
            to.write_text(text, encoding='utf-8')


def game_command(unit, flags):
    own = []
    for f in flags:
        own += {'/O2': ['-O2'], '/O1': ['-O2'], '/Ob0': ['-fno-inline'], '/Ob1': ['-finline-hint-functions'],
                '/Zp4': ['-fpack-struct=4']}.get(f, [])
    c = unit.suffix == '.c'
    return [CLANGXX if not c else CLANG, *ARCH, '-c', '-g',
            *( ['-std=gnu++17'] if not c else ['-std=gnu99']),
            *GAME_LANG, *CLANG_FLAGS, '-ferror-limit=30', *own,
            '-include', str(INCLUDE / 'posix.h'), '-include', str(PORT / 'x64/include/ptr32.h'),
            f'-I{INCLUDE}', f'-I{PORT / "x64/include"}', f'-I{PORT / "x64/posix"}', *SSE_INCLUDES, *CXX_INCLUDES,
            '-idirafter', str(XDK)]


def compile_game():
    compiler = json.loads((up.JET2 / 'config/project.json').read_text())['compiler']
    units = sorted(u for u in SHADOW.rglob('*') if u.suffix in ('.cpp', '.c')
                   and u.relative_to(SHADOW).as_posix().startswith(up.UNITS))
    own_headers = b''.join(f.read_bytes() for f in sorted([*INCLUDE.glob('*'), *(PORT / 'x64/include').glob('*')]) if f.is_file())

    def build(unit):
        rel = unit.relative_to(SHADOW).as_posix()
        text = unit.read_text(encoding='utf-8', errors='replace')
        m = up.COMPILE_FLAGS.search('\n'.join(text.splitlines()[:20]))
        default = {'.cpp': compiler['flags_cpp'], '.c': compiler['flags_c']}[unit.suffix]
        flags = up.x64_flags((m.group(1) if m else default).split()) + compiler['flags_game'].split()
        command = game_command(unit, flags)
        files = up.closure(unit.resolve(), set())
        # the test builds' menu (src/JSRF/Menu/DevMenu.cpp), which a release is without
        if not RELEASE and 'PORT_DEV' in text: command.append('-DPORT_DEV=1')
        digest = hashlib.sha256(json.dumps([*command]).encode())
        digest.update(own_headers)
        for f in sorted(files):
            digest.update(str(f.relative_to(SHADOW.resolve())).encode()); digest.update(f.read_bytes())
        obj = OBJ / (rel.replace('/', '__') + '.o')
        stamp = obj.with_suffix('.key')
        key = digest.hexdigest()
        if obj.exists() and stamp.exists() and stamp.read_text() == key:
            return obj, False
        r = subprocess.run([*command, '-o', str(obj), str(unit)], cwd=unit.parent, capture_output=True, text=True, errors='replace')
        if r.returncode:
            obj.unlink(missing_ok=True)
            return f'{rel}:\n{(r.stdout + r.stderr)[-3000:]}', False
        obj.parent.mkdir(parents=True, exist_ok=True)
        stamp.write_text(key)
        return obj, True

    OBJ.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(JOBS) as pool:
        results = list(pool.map(build, units))
    failed = [r for r, _ in results if isinstance(r, str)]
    if failed:
        (BUILD / 'errors-game.txt').write_text('\n'.join(failed))
        if not os.environ.get('PARTIAL'):
            sys.exit(f'{len(failed)} of {len(units)} game units failed: build/errors-game.txt')
        print(f'{len(failed)} game units failed (PARTIAL): see build/errors-game.txt')
    built = sum(1 for _, b in results if b)
    print(f'game: {len(units)} units, {built} compiled')
    return [str(r) for r, _ in results if not isinstance(r, str)]


# ---- the host's units and vita's ---------------------------------------------------------------------------------------

# The renderers, SDL's window and pads, DXC and the x64 arena are the systems' own; vita/src replaces them.
# Discord's presence talks over a unix socket, which the Vita has no way to open.
HOST_SKIP = {'gpu_vulkan.cpp', 'dxc.cpp', 'sdlwindow.cpp', 'pads.cpp', 'png.cpp', 'lowmem.cpp', 'profile.cpp',
             'cover.cpp', 'bounds.cpp', 'discord.cpp'}

# newlib headers as the build sees them, generated once per SDK.
SHIM = BUILD / 'shim'


def patch_newlib():
    SHIM.mkdir(parents=True, exist_ok=True)
    # netdb.h writes bare `restrict`, which is no C++ keyword; and malloc.h re-declares the allocator without the
    # noexcept stdlib.h gives it, so the two cannot both be read. sys/ioctl.h: winsock2.h asks, newlib has it not.
    (SHIM / 'netdb.h').write_text('#pragma once\n#ifdef __cplusplus\n#define restrict __restrict__\n#endif\n#include_next <netdb.h>\n')
    (SHIM / 'sys').mkdir(exist_ok=True)
    (SHIM / 'sys' / 'ioctl.h').write_text('#pragma once\n#define FIONBIO 0x8004667e\n')
    text = (SDK / 'arm-vita-eabi/include/malloc.h').read_text(encoding='latin-1')
    text = re.sub(r'^extern void ?\*? ?_?(?:malloc|free|realloc|calloc)(?:_r)?\s*\([^)]*\);\n', '', text, flags=re.M)
    text = text.replace('#ifndef _MALLOC_H_', '#include <stdlib.h>\n#ifndef _MALLOC_H_', 1)
    to = SHIM / 'malloc.h'
    if not to.exists() or to.read_text(encoding='latin-1') != text:
        to.write_text(text, encoding='latin-1')
    # newlib has no ioctl: the one thing winsock2.h asks of it is FIONBIO, which is O_NONBLOCK under fcntl. And no
    # getrandom: bcrypt.h's BCryptGenRandom is the only caller, and the Vita has no online vault to guard anyway.
    (SHIM / 'sys' / 'ioctl.h').write_text('''#pragma once
#include <fcntl.h>
#define FIONBIO 0x8004667e
static inline int ioctl(int fd, unsigned long request, void * argp) {
\tif (request != FIONBIO) return -1;
\tint flags = fcntl(fd, F_GETFL, 0);
\treturn fcntl(fd, F_SETFL, *(int *)argp ? flags | O_NONBLOCK : flags & ~O_NONBLOCK);
}
''')
    (SHIM / 'sys' / 'random.h').write_text('''#pragma once
#include <sys/time.h>
#include <sys/types.h>
static inline ssize_t getrandom(void * buf, size_t len, unsigned) {
\tstatic unsigned long long state;
\tstruct timeval tv;
\tgettimeofday(&tv, 0);
\tif (!state) state = ((unsigned long long)tv.tv_sec << 32) ^ tv.tv_usec ^ (unsigned long long)(size_t)buf | 1;
\tunsigned char * p = (unsigned char *)buf;
\tfor (size_t i = 0; i < len; i++) {   // xorshift64: the clock and the stack address seed it
\t\tstate ^= state << 13; state ^= state >> 7; state ^= state << 17;
\t\tp[i] = (unsigned char)(state >> 26);
\t}
\treturn (ssize_t)len;
}
''')
POSIX_SKIP = {'memory.cpp'}   # the x64 arena: vita/src/memory_vita.cpp is the Vita's


ALIGNED = {'atomic_vita', 'gpu_vita', 'audio_vita', 'device', 'textures', 'sound', 'spatial'}
# Their functions' statics are first come to on the game's thread (or are a setting read twice, at worst): without the
# guard, which is a memory barrier at every one of them, some twenty a draw.
UNGUARDED = {'device', 'textures', 'gpu_thread'}


def host_command(src, obj):
    # (atomic_vita.cpp is what the other units' atomics call, being without the processor's: it has them)
    # The units that do the most work go without it: a float loaded by ldr and moved across costs several times a
    # vldr, and what these read of the game's is aligned (vertices, textures and samples as the Xbox's chips want them).
    arch = [a for a in ARCH if src.stem not in ALIGNED or not a.startswith('-fmax-type-align')]
    if src.stem in UNGUARDED: arch.append('-fno-threadsafe-statics')
    return [CLANGXX, *arch, '-c', '-g', '-O2', '-std=c++20', '-fms-extensions', '-fdeclspec', '-ffp-contract=off',
            '-w', '-ferror-limit=40', '-DNOMINMAX', '-D__vita__', '-DJET2_VITA=1',
            f'-DJET2_VERSION="{(PORT / "VERSION").read_text().strip()}"',
            f'-DPORT_VERSION="{PORT_VERSION}"', *(['-DPORT_RELEASE=1', '-include', str(VITA_SRC / 'release.h')] if RELEASE else ['-DPORT_DEV=1']), *up.online_defines('-D'),
            f'-I{INCLUDE}', f'-I{SHIM}', f'-I{DEPS / "vita/include"}', f'-I{PORT / "host/posix"}', f'-I{PORT / "host"}',
            f'-I{VITA_SRC}', *SSE_INCLUDES, *CXX_BASE, '-idirafter', str(XDK),
            '-idirafter', str(SDK / 'arm-vita-eabi/include')]


def compile_host():
    sources = [s for s in sorted((PORT / 'host').glob('*.cpp')) if s.name not in HOST_SKIP]
    sources += [s for s in sorted((PORT / 'host/posix').glob('*.cpp')) if s.name not in POSIX_SKIP]
    sources += sorted(VITA_SRC.glob('*.cpp'))
    headers = max(p.stat().st_mtime for p in [*PORT.glob('host/*.h'), *(PORT / 'host/posix').glob('*.h'),
                                              *INCLUDE.glob('*'), *VITA_SRC.glob('*.h'), VITA / 'build.py', VITA / 'VERSION'] if p.is_file())

    def build(src):
        name = ('posix_' if src.parent.name == 'posix' else 'vita_' if src.parent.name == 'src' else '') + src.stem + '.o'
        obj = HOST_OBJ / name
        if obj.exists() and obj.stat().st_mtime >= max(src.stat().st_mtime, headers):
            return obj, False
        r = subprocess.run([*host_command(src, obj), '-o', str(obj), str(src)], capture_output=True, text=True, errors='replace')
        if r.returncode:
            obj.unlink(missing_ok=True)
            return src.name + ':\n' + (r.stdout + r.stderr)[-6000:], False
        return obj, True

    HOST_OBJ.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(JOBS) as pool:
        results = list(pool.map(build, sources))
    failed = [r for r, _ in results if isinstance(r, str)]
    if failed:
        (BUILD / 'errors-host.txt').write_text('\n'.join(failed))
        if not os.environ.get('PARTIAL'):
            sys.exit(f'{len(failed)} of {len(sources)} host units failed: build/errors-host.txt')
        print(f'{len(failed)} host units failed (PARTIAL): see build/errors-host.txt')
    objs = [str(r) for r, _ in results if not isinstance(r, str)]
    print(f'host: {len(sources)} units, {sum(1 for _, b in results if b)} compiled')
    return objs


def commons_obj():
    """CRI's commons, as build.py's link_posix makes them: COMM declarations from the asm unit, as C."""
    text = (SHADOW / 'CRI/data_00269A40.asm').read_text(encoding='latin-1')
    lines = [f'__attribute__((aligned(16))) char {name}[{int(size) * 2}];'
             for name, size in re.findall(r'^COMM\s+NEAR\s*_(\w+):BYTE:(\d+)', text, re.M)]
    (HOST_OBJ / 'commons.c').write_text('\n'.join(lines) + '\n')
    obj = HOST_OBJ / 'commons.o'
    r = subprocess.run([CLANG, *ARCH, '-c', '-O2', '-o', str(obj), str(HOST_OBJ / 'commons.c')],
                       capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stderr[-3000:])
    return str(obj)


# ---- the link and the vpk -----------------------------------------------------------------------------------------------

VITA_LIBS = ['-L' + str(DEPS / 'vita/lib'), '-lvitaGL', '-lvitashark', '-lSceShaccCgExt',
             '-lSceShaccCg_stub', '-lSceGxm_stub', '-lSceDisplay_stub', '-lSceCtrl_stub', '-lSceTouch_stub',
             '-lSceAudio_stub', '-lSceAppMgr_stub', '-lSceAppUtil_stub', '-lSceCommonDialog_stub',
             '-lSceSysmodule_stub', '-lScePower_stub', '-lSceRtc_stub', '-lSceIme_stub',
             '-lSceNet_stub', '-lSceNetCtl_stub', '-lSceKernelDmacMgr_stub',
             '-lpng', '-lz', '-lm', '-lpthread']


def link(hosts, objs):
    OUT.mkdir(parents=True, exist_ok=True)
    inputs = [*hosts, commons_obj(), *objs]
    link_cmd = [str(SDK / 'bin/arm-vita-eabi-g++'), '-Wl,-q', '-static-libstdc++', '-o', str(EXE),
                '-Wl,--allow-multiple-definition', '-Wl,--no-demangle',
                '-Wl,-z,max-page-size=4096',
                *[f'-Wl,--wrap={n}' for n in ('abort', 'malloc', 'free', 'calloc', 'realloc',
                                              'sceClibMspaceCreate', 'sceClibMspaceRealloc', 'sceClibMspaceMalloc',
                                              'sceClibMspaceCalloc', 'sceClibMspaceFree', 'sceClibMspaceMemalign',
                                              'vgl_malloc', 'vgl_calloc', 'vgl_memalign', 'vgl_realloc', 'vgl_free',
                                              'vgl_malloc_usable_size', 'sceDisplaySetFrameBuf')]]
    rsp = OUT / 'link.rsp'
    rsp.write_text('\n'.join('"' + a + '"' for a in [*inputs, *VITA_LIBS]))
    r = subprocess.run([*link_cmd, f'@{rsp}'], capture_output=True, text=True, errors='replace')
    # lld says "undefined symbol: X", GNU ld "undefined reference to `X'"
    undef = lambda text: sorted(set(re.findall(r'undefined symbol: (\S+)', text)) |
                                 set(re.findall(r"undefined reference to `([^']+)'", text)))
    missing = undef(r.stderr)
    extra = []
    if missing:
        # the aliases: each name the link misses that Jet2 gives another function for is that function (build.py)
        nm = subprocess.run([str(SDK / 'bin/arm-vita-eabi-nm'), '--defined-only', '-g', '-j', *inputs],
                            capture_output=True, text=True).stdout
        defined = sorted({l.strip() for l in nm.splitlines() if l.strip() and not l.endswith(':')})
        filt = lambda names: subprocess.run([str(SDK / 'bin/arm-vita-eabi-c++filt')], input='\n'.join(names),
                                            capture_output=True, text=True).stdout.splitlines()
        by_key = {}
        for name, text in zip(defined, filt(defined)):
            if '(' in text:
                by_key.setdefault(up.signature_key(text), name)
        aliases = {up.signature_key(alias): up.signature_key(to) for _, alias, to in up.alias_pairs()}
        for name in missing:
            other = name.replace('C1E', 'C2E').replace('D1E', 'D2E')
            if other != name and other in defined:
                extra.append(f'-Wl,--defsym={name}={other}')
        text = (SHADOW / 'JSRF/aliases.asm').read_text(encoding='latin-1')
        for c_name, to in re.findall(r'^ALIAS\s*<_(\w+)>\s*=\s*<(\?[^>]+)>', text, re.M):
            read = subprocess.run([str(UNDNAME), to], capture_output=True, text=True).stdout.splitlines()
            key = up.signature_key([l.strip() for l in read if l.strip() and not l.startswith('?')][0])
            if c_name in missing and key in by_key:
                extra.append(f'-Wl,--defsym={c_name}={by_key[key]}')
        for name, text in zip(missing, filt(missing)):
            if '(' in text and up.signature_key(text) in aliases and aliases[up.signature_key(text)] in by_key:
                extra.append(f'-Wl,--defsym={name}={by_key[aliases[up.signature_key(text)]]}')
        rsp.write_text('\n'.join('"' + a + '"' for a in [*inputs, *extra, *VITA_LIBS]))
        r = subprocess.run([*link_cmd, f'@{rsp}'], capture_output=True, text=True, errors='replace')
        missing = undef(r.stderr)
    if missing:
        # what is still missing reports its first call and returns 0 (host/stubs.cpp)
        lines = ['void HostStubCalled(const char * name);']
        for i, name in enumerate(missing):
            lines.append(f'long stub{i}(void) __asm__("{name}");\nlong stub{i}(void) {{ HostStubCalled("{name}"); return 0; }}')
        (OUT / 'missing.c').write_text('\n'.join(lines) + '\n')
        s = subprocess.run([CLANG, *ARCH, '-c', '-o', str(OUT / 'missing.o'), str(OUT / 'missing.c')],
                           capture_output=True, text=True)
        if s.returncode:
            sys.exit(s.stderr[-3000:])
        rsp.write_text('\n'.join('"' + a + '"' for a in [*inputs, *extra, str(OUT / 'missing.o'), *VITA_LIBS]))
        r = subprocess.run([*link_cmd, f'@{rsp}'], capture_output=True, text=True, errors='replace')
    (OUT / 'link.log').write_text(r.stderr)
    if helpers := [n for n in missing if n.startswith(('__atomic', '__sync', '__aeabi'))]:   # (the compiler's own: never nothing)
        sys.exit(f'the link has no {", ".join(helpers)}')
    (OUT / 'stubbed.txt').write_text('\n'.join(missing))
    if r.returncode:
        print('\n'.join(r.stderr.splitlines()[-60:]))
        sys.exit('link failed')
    print(f'linked {EXE.name}, {len(extra)} aliases, {len(missing)} stubbed')


def keep_conditional_calls(velf):
    """A call under a condition (blne, bleq: some forty in the program) has the relocation of a jump, R_ARM_JUMP24, and
    the Vita's loader appears to write it back as one, without the link: the function called then returns to where its
    caller was to, on its caller's stack (a crash dump of CommitAll and Commit3d in host/sound.cpp showed it; the
    emulator's loader keeps the call). The distance between two places of the code is the same wherever it is loaded, so
    there is nothing to relocate: these are made R_ARM_NONE."""
    data = bytearray(velf.read_bytes())
    phoff, = struct.unpack_from('<I', data, 28)
    size, count = struct.unpack_from('<HH', data, 42)
    headers = [struct.unpack_from('<8I', data, phoff + i * size) for i in range(count)]
    kept = 0
    for kind, start, _, _, length, *_ in headers:
        if kind != 0x60000000:   # (the SCE relocations: psp2 headers' two forms, of 8 bytes and of 12)
            continue
        at = start
        while at < start + length:
            first, second = struct.unpack_from('<2I', data, at)
            short = first & 0xF
            place = first >> 20 | (second & 0xFFFFF) << 12 if short else struct.unpack_from('<I', data, at + 8)[0]
            to, segment = headers[first >> 4 & 0xF], headers[first >> 16 & 0xF]
            if first >> 8 & 0xFF == 29 and to[1] == segment[1]:
                word, = struct.unpack_from('<I', data, segment[1] + place)
                if word >> 24 & 0xF == 0xB and word >> 28 < 0xE:
                    struct.pack_into('<I', data, at, first & ~0xFF00)
                    kept += 1
            at += 8 if short else 12
    velf.write_bytes(data)
    print(f'{kept} conditional calls kept as calls')


def make_vpk():
    velf = OUT / 'eboot.velf'
    fself = OUT / 'eboot.bin'
    subprocess.run([str(SDK / 'bin/vita-elf-create'), str(EXE), str(velf)], check=True)
    keep_conditional_calls(velf)
    subprocess.run([str(SDK / 'bin/vita-make-fself'), '-c', str(velf), str(fself)], check=True)
    sfo = OUT / 'param.sfo'
    # The Vita wants a version of two digits, a point and two more, and refuses to install a package with any other: of
    # 0.1.0 it is told 00.10, of 0.1.1 00.11 and of 1.2.3 01.23, so that each is above the last.
    major, minor, patch = map(int, PORT_VERSION.split('.'))
    assert minor < 10 and patch < 10, 'param.sfo has one digit for each'
    # (ATTRIBUTE2=12 asks for the larger memory of the games that need it, 365 MB in place of 256)
    subprocess.run([str(SDK / 'bin/vita-mksfoex'), '-s', f'TITLE_ID={TITLE_ID}',
                    '-s', f'APP_VER={major:02}.{minor}{patch}', '-d', 'ATTRIBUTE2=12', 'JSRF', str(sfo)], check=True)
    vpk = PORT / 'Jet2-vita.vpk'
    pack = [str(SDK / 'bin/vita-pack-vpk'), '-s', str(sfo), '-b', str(fself)]
    sce = VITA / 'sce_sys'
    for p in sorted(sce.rglob('*')):   # the icon, the loading picture and the LiveArea
        if p.is_file():
            pack += ['-a', f'{p}=sce_sys/{p.relative_to(sce).as_posix()}']
    shaders = VITA / 'shaders.list'   # what the first start compiles (vita/shaderlist.py)
    if shaders.exists():
        pack += ['-a', f'{shaders}=shaders.list']
    else:
        print('no shaders.list: the game will compile each shader when it is first drawn with')
    subprocess.run(pack + [str(vpk)], check=True)
    print(f'packed {vpk.name}')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--stage', action='store_true')
    ap.add_argument('--game', action='store_true')
    ap.add_argument('--host', action='store_true')
    ap.add_argument('--link', action='store_true')
    ap.add_argument('--vpk', action='store_true')
    ap.add_argument('--release', action='store_true', help='the package to publish')
    a = ap.parse_args()
    if a.release:
        global RELEASE, HOST_OBJ
        RELEASE, HOST_OBJ, a.vpk = True, BUILD / 'host-release', True
    everything = not (a.stage or a.game or a.host or a.link or a.vpk)
    print(f'staging {SHADOW}')
    sync_shadow()
    stage_xdk()
    patch_cxx()
    patch_newlib()
    up.virtual_aliases()   # build/src/MUSASHI/VirtualAlias_*.cpp, as every non-Windows build has them
    if a.stage and not (a.game or a.host or a.link or a.vpk):
        return
    objs = compile_game()
    hosts = compile_host()
    if everything or a.link or a.vpk:
        link(hosts, objs)
    if everything or a.vpk:
        make_vpk()


if __name__ == '__main__':
    main()
