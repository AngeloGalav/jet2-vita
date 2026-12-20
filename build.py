r"""Builds Jet Set Radio Future for Windows: the game, MUSASHI and CRI from Jet2's source (the Jet2Decomp submodule),
compiled by the XDK's VC7 and MASM 6.15 with the flags Jet2 gives each unit, and the host layer in host/ in place of the Xbox
libraries, linked with the current MSVC linker into Jet2.exe in the repository root. A library function the host does not define yet
gets a stub that reports its first call.

src/ holds the port's own versions of files of Jet2's src, at the same paths. Jet2's tree is copied to build/src with
them laid over it, and every unit is compiled there.

The first time it needs the two tools Jet2 builds with, which it copies to .local: the XDK 4361 and ml.exe of Macro
Assembler 6.15.8803 (the Visual C++ 6.0 Processor Pack).

    python build.py --xdk "C:\Program Files\Microsoft Xbox SDK" --masm C:\ml\ml.exe
    python build.py"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

PORT = Path(__file__).resolve().parent
JET2 = PORT / 'Jet2Decomp'
BUILD = PORT / 'build'
HOST = PORT / 'host'
VULKAN_HEADERS = PORT / '.local/vulkan-headers/include'
DXC = PORT / '.local/dxc'
DLSS = PORT / '.local/dlss'   # NVIDIA's DLSS SDK (github.com/NVIDIA/DLSS): DLAA on Windows
OVERLAY = PORT / 'src'
SHADOW = BUILD / 'src'
XDK = PORT / '.local/xdk'
VC7 = XDK / 'vc7'
XDK_INCLUDE = XDK / 'include'
ML = PORT / '.local/masm/ml.exe'
UNITS = ('JSRF/', 'MUSASHI/', 'CRI/', 'XDK/Uuid/')
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.M)
COMPILE_FLAGS = re.compile(r'^[ \t]*(?://|;)[ \t]*CompileFlags:[ \t]*(.+?)[ \t]*$', re.M)
VS = Path(r'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools')
VCVARS = VS / r'VC\Auxiliary\Build\vcvarsall.bat'


def msvc_env():
    out = subprocess.run(f'"{VCVARS}" x64 >nul && set', shell=True, capture_output=True, text=True, cwd='C:/').stdout
    env = dict(l.split('=', 1) for l in out.splitlines() if '=' in l)
    for name in ('LINK', 'CL'):
        env.pop(name, None)
    return env


def run(env, args, **kw):
    path = next(v for k, v in env.items() if k.upper() == 'PATH')
    exe = shutil.which(args[0], path=path)
    return subprocess.run([exe, *args[1:]], env=env, capture_output=True, text=True, errors='replace', **kw)


def setup_xdk(path):
    """Copies vc7 and include of the XDK 4361 to .local/xdk: from an installation (xbox\bin\vc7) or a folder holding
    vc7 and include. The compiler must be the build Jet2 pins."""
    path = Path(path)
    layout = {'vc7': 'xbox/bin/vc7', 'include': 'xbox/include'} if (path / 'xbox/bin/vc7').is_dir() else \
             {'vc7': 'vc7', 'include': 'include'}
    for part, rel in layout.items():
        if not (path / rel).is_dir():
            sys.exit(f'{path / rel} is missing: --xdk is the XDK 4361 installation')
        shutil.copytree(path / rel, XDK / part, dirs_exist_ok=True)


def setup_masm(path):
    path = Path(path)
    ML.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(path, ML)
    if path.with_name('ml.exe.manifest').exists():   # runs it without UAC file virtualization
        shutil.copy2(path.with_name('ml.exe.manifest'), ML.with_name('ml.exe.manifest'))


def check_tools():
    """The compiler and assembler are the builds Jet2 pins."""
    if not (XDK_INCLUDE / 'XTL.h').exists():
        sys.exit('The XDK 4361 is not set up: run python build.py --xdk "PATH OF YOUR XDK"')
    if not (VULKAN_HEADERS / 'vulkan/vulkan.h').exists() or not (DXC / 'inc/dxcapi.h').exists():
        sys.exit('Vulkan builds need Vulkan-Headers in .local/vulkan-headers and DirectXShaderCompiler in .local/dxc')
    if not (DXC / 'bin/x64/dxcompiler.dll').exists():
        sys.exit(f'{DXC / "bin/x64/dxcompiler.dll"} is missing from DirectXShaderCompiler')
    for part in ('include/nvsdk_ngx.h', 'lib/Windows_x86_64/x64/nvsdk_ngx_s.lib', 'lib/Windows_x86_64/rel/nvngx_dlss.dll'):
        if not (DLSS / part).exists():
            sys.exit(f"{DLSS / part} is missing: NVIDIA's DLSS SDK (github.com/NVIDIA/DLSS) goes in .local/dlss")


# The functions that write a pointer through an argument and are done with it when they return: a 32-bit member's
# address is passed to them through OUTP (ptr32.h). A function that keeps the address (FileManager::BeginReadFromPath)
# is not one of them; it takes a 32-bit pointer's address instead (x64/edits.py).
X64_OUT_FUNCTIONS = [
    'createChild', 'CreateEntryList', 'CreateBuffers', 'MakeNamedEvent', 'MakeCubicCurve', 'MakeLinearCurve',
    'CreatePixelShader', 'CreateQuadBuffer', 'LockVertices', 'Lock', 'OpenStream', 'OpenWave', 'GetFormat',
    'D3DDevice_GetBackBuffer', 'D3DDevice_GetDepthStencilSurface', 'CreateSurface', 'CreateManager',
    'CreateInputWrapperManager', 'StartAlertableThread', 'BuildTree', 'StageHitFromContacts', 'ContactSide',
    'RetainEffectBin', 'LoadEffects', 'NearestContact', 'FindFarthestContact', 'QueryInterface',
    'CreateVertexShader', 'CreateMemStreamFromBuffer', 'Direct3D_CreateDevice',
]
# The functions that keep the address to write through later: they take a `void * __ptr32 *` (x64/edits.py), and
# their arguments are passed through P32P (ptr32.h).
X64_KEEP_FUNCTIONS = ['BeginReadFromPath']
DOUBLE_CAST = re.compile(r'\(\s*((?:const\s+|unsigned\s+|struct\s+)?[A-Za-z_][\w:]*(?:\s*\*(?:\s*(?:const|volatile)\b)*){2,})\s*\)\s*&(?!&)')
SOURCE_SUFFIXES = {'.c', '.cpp', '.h', '.hpp', '.inl'}
# Mechanical changes to every source of build/src for x64, each (regex, replacement), where one rule says it for
# every file it fits: what is particular to one file is in src/.
X64_REWRITES = [
    # The matrix library's pointer variables, declared as a structure's pointers are (__ptr32, which is nothing:
    # x64/include/ptr32.h), as the host and MeshLists' functions translated from assembly declare them
    (re.compile(r'^((?:extern )?[\w ]+?)((?:\*\s*)+)(?=(?:g_lplpCurrentMatrix|s_lpSinCosTable|g_lpMMatrixLookAt|'
                r'g_lpMatrixStackBase|g_lpMatrixStackHead|g_lpMMatrix1Vector|g_currentMatrixSlot|g_sinCosTable)\b)', re.M),
     lambda m: m.group(1) + m.group(2).replace(' ', '').replace('*', '* __ptr32 ')),
    (re.compile(r'= \(float \* \*\)(?=lpState->m_lplpCurrentMatrix;)'), '= '),
    # a layout's size check holds for the x86 build: x64 widens the pointers of a structure the game alone makes
    (re.compile(r'^[ \t]*typedef char \w+\[.*\? 1 : -1\];.*$', re.M), r'/* x64: \g<0> */'),
    # an array of 32-bit pointers made with operator new is counted in four bytes each: in the wide build (no __ptr32)
    # a pointer is eight, so its size is the element's own
    (re.compile(r'(\((?P<T>[\w: ]+?(?:\s*\*\s*__ptr32)+)\s*\*\)operator new\()(?P<e>[^;]*?)\s*(?:\*\s*4|<<\s*2)\)'),
     lambda m: m.group(1) + m.group('e') + ' * sizeof(' + m.group('T') + '))'),
    # operator new takes a size_t, which x64 widens
    (re.compile(r'\boperator new\(unsigned(?: int)?\b'), r'operator new(size_t'),
    (re.compile(r'__asm nop\b'), r'__nop();'),
    # a second interface's vtable pointer follows the first: its this is a pointer further on
    (re.compile(r'\(char \*\)this - 4\)'), r'(char *)this - sizeof(void *))'),
    # a list iterator that was given no place yet: each library holds the node under another name, and all of them
    # compare such an iterator equal to another one made of nothing
    (re.compile(r'\b(\w+)\._Mynode\(\) != NULL'), r'\1 != decltype(\1)()'),
    # the sound library's own declaration of strtoul, with a long of 32 bits
    (re.compile(r'^extern unsigned long strtoul\(const char \*s, char \*\*endp, int base\);$', re.M), '#include <stdlib.h>'),
    # CRI declares the library's memory and string functions itself, with the x86's 32-bit sizes: here a size is
    # 64 bits, as the compilers know these functions
    (re.compile(r'^(extern [\w \*]*\b(?:memset|memcpy|memcmp|memmove|strncpy|strncat|strlen|strncmp)\([^;\n]*;)', re.M),
     lambda m: m.group(1).replace('unsigned int', 'P32_SIZE')),
    # Jet2 defines some functions inline in one unit that other units call. MSVC emits such a function where its own
    # unit calls it without inlining it; clang inlines every call and would emit none (INLINE_EMITTED, ptr32.h)
    (re.compile(r'^inline (?=[\w:~*& ]+\()', re.M), r'INLINE_EMITTED '),
    # main returns nothing in Jet2, which clang does not take
    (re.compile(r'^void main\(void\)', re.M), r'int main(void)'),
]
# The units whose tables hold strings in 32-bit `char *` members: their literals are cast (x64rewrite.py's
# literal_elements), which clang needs. A unit that is not here and needs it does not compile with clang.
X64_LITERAL_TABLES = {
    'JSRF/data_001CC118.cpp', 'JSRF/data_0021D5D0.cpp', 'JSRF/Files/EventFiles.cpp', 'JSRF/Files/TalkEventFiles.cpp',
    'JSRF/Graffiti/GraffitiEditor.cpp', 'JSRF/Menu/CharacterGridMenu.cpp', 'JSRF/Menu/VersusModeSelect.cpp',
    'JSRF/Menu/VersusTagSaves.cpp', 'JSRF/Sound/CTrtADXStreamManagerXbox.cpp',
}


X64_FUNCS = PORT / 'x64'
SIGNATURE = re.compile(r'^(?=[A-Za-z_])(?:__declspec\([^()]*\)|[^;(){}=\n#/])*?([A-Za-z_~][\w:~]*)\s*\((?:[^;{}()]|\([^;{}()]*\))*\)\s*'
                       r'(?:const\s*)?\{', re.M)


def functions(text):
    """The top-level function definitions of a C or C++ text: (name, start, end) of each, from its signature's line
    to its closing brace. Braces in comments, strings and characters are not counted."""
    out = []
    pos = 0
    while True:
        m = SIGNATURE.search(text, pos)
        if not m:
            return out
        depth, i = 0, m.end() - 1
        while i < len(text):
            c = text[i]
            if text.startswith('//', i):
                i = text.find('\n', i)
                continue
            if text.startswith('/*', i):
                i = text.find('*/', i) + 2
                continue
            if c in '"\'':
                j = i + 1
                while text[j] != c:
                    j += 2 if text[j] == '\\' else 1
                i = j + 1
                continue
            depth += {'{': 1, '}': -1}.get(c, 0)
            i += 1
            if depth == 0:
                break
        out.append((m.group(1), m.start(), i))
        pos = i


def replace_asm_functions(rel, text):
    """Each function of Jet2's text with x86 inline assembly in it is replaced by the function of the same name in
    x64/<rel>, the port's C for it: the rest of the file stays Jet2's."""
    if '__asm' not in text:
        return text
    port = X64_FUNCS / rel
    if not port.exists():
        return text
    own = port.read_text(encoding='latin-1')
    asm = [(name, start, end) for name, start, end in functions(text) if '__asm' in text[start:end]]
    wanted = {name for name, _, _ in asm}
    mine = {}
    prologue, last = [], 0
    for name, start, end in functions(own):
        if name in wanted:
            mine.setdefault(name, []).append(own[start:end])
            prologue.append(own[last:start])
            last = end
    # what else the port's file has (its includes and helpers) goes ahead of Jet2's first function
    prologue = ''.join(prologue) + own[last:]
    used = {}
    out, last = [], 0
    for name, start, end in asm:
        bodies = mine.get(name, [])
        k = used.get(name, 0)
        if k >= len(bodies):
            sys.exit(f'x64/{rel} has no {name} (#{k + 1}) for the assembly of Jet2\'s')
        used[name] = k + 1
        out += [text[last:start], bodies[k]]
        last = end
    out.append(text[last:])
    text = ''.join(out)
    m = SIGNATURE.search(text)
    at = text.rfind('\n', 0, m.start()) + 1 if m else len(text)
    return text[:at] + prologue + text[at:]


def x64_edits():
    """x64/edits.py's EDITS, for Jet2's files, and x64/ptr32_fixes.py's FIXES, for whichever of Jet2's and src/'s
    is built: ({path: [(old, new), ...]}, {path: [...]})."""
    scope = {}
    text = (X64_FUNCS / 'edits.py').read_text(encoding='utf-8')
    # a file named twice in one of the dicts would keep only its second list (a file may be in both)
    for part in re.split(r'^HOOKS = \{', text, flags=re.M):
        keys = re.findall(r"^    '([^']+)': \[", part, re.M)
        if len(keys) != len(set(keys)):
            sys.exit(f'x64/edits.py names a file twice: {sorted(k for k in keys if keys.count(k) > 1)}')
    exec(compile(text, 'x64/edits.py', 'exec'), scope)
    fixes = {}
    if (X64_FUNCS / 'ptr32_fixes.py').exists():
        exec(compile((X64_FUNCS / 'ptr32_fixes.py').read_text(encoding='utf-8'), 'x64/ptr32_fixes.py', 'exec'), fixes)
    edits = dict(scope['EDITS'])
    for rel, hooks in scope.get('HOOKS', {}).items():
        edits[rel] = [*edits.get(rel, ()), *hooks]
    fixes = dict(fixes.get('FIXES', {}))
    # x64/wide.py's WIDE: what was a pointer kept in a 32-bit integer, declared as the pointer it is (tools/widecheck.py)
    if (X64_FUNCS / 'wide.py').exists():
        wide = {}
        exec(compile((X64_FUNCS / 'wide.py').read_text(encoding='utf-8'), 'x64/wide.py', 'exec'), wide)
        for rel, changes in wide.get('WIDE', {}).items():
            fixes[rel] = [*fixes.get(rel, ()), *changes]
    return edits, fixes


sys.path.insert(0, str(PORT / 'tools'))
from x64rewrite import enum_int, ptr32_members, out_arguments, deref_casts, delete_operands, literal_elements, pointer_cast_operands


SECTION_PRAGMA = re.compile(r'^[ \t]*#[ \t]*pragma[ \t]+(?:code_seg|data_seg|const_seg|bss_seg)\b.*$', re.M)


def x64_rewrite(rel, text, edits, fixes={}):
    # the pairs are written with "\n": a file of src/ with Windows' line ends (src/MUSASHI/CInputDevice.cpp) is
    # rewritten as Jet2's copy would be
    text = text.replace('\r\n', '\n')
    for old, new in [*edits.get(rel, ()), *fixes.get(rel, ())]:
        n = text.count(old)
        if n != 1:
            sys.exit(f'x64/edits.py: {rel} has {n} of {old!r}, not one')
        text = text.replace(old, new)
    text = replace_asm_functions(rel, text)
    if rel.startswith(('JSRF/', 'MUSASHI/', 'CRI/')):
        text = ptr32_members(text)
        if not rel.endswith('.c'):
            text = enum_int(text)   # MSVC's int for every plain enum, on the Itanium ABI too
        if not rel.endswith(('.c', '.h')):
            text = deref_casts(text)
            # (T **)&x: checked, as a 32-bit member's address cannot be one (ptr32.h)
            text = DOUBLE_CAST.sub(r'PPCAST<\1>() * &', text)
            text = out_arguments(text, X64_OUT_FUNCTIONS)
            text = out_arguments(text, X64_KEEP_FUNCTIONS, keep=True)
            # what clang needs said of a 32-bit pointer, and MSVC takes too (x64rewrite.py)
            text = delete_operands(text)
            text = pointer_cast_operands(text)
            if rel in X64_LITERAL_TABLES:
                text = literal_elements(text)
    for pattern, replacement in X64_REWRITES:
        text = pattern.sub(replacement, text)
    if MAC:   # Mach-O's sections are named segment,section: the Xbox's are the default ones there
        text = SECTION_PRAGMA.sub('', text)
    return text


def online_defines(prefix='/D'):
    """The defines of the online world's server (host/online.cpp), from .local/online.txt's server= and serverkey=
    lines: every build has them, and none is made without the file. prefix: /D for cl and clang-cl, -D for clang (link_posix)."""
    path = PORT / '.local' / 'online.txt'
    if not path.exists():
        sys.exit('.local/online.txt is missing (server= and serverkey= of the online world): every build is online')
    lines = dict(l.strip().split('=', 1) for l in path.read_text().splitlines() if '=' in l)
    # (and discord=, the game's Application ID in Discord, for host/discord.cpp: without one a build has no presence there)
    return [f'{prefix}MOTHER_SERVER="{lines.get("server", "")}"', f'{prefix}MOTHER_KEY="{lines.get("serverkey", "")}"',
            f'{prefix}DISCORD_APP="{lines.get("discord", "")}"']


def sync_shadow():
    """build/src: Jet2's src with src/ over it. Returns the overlaid paths, relative."""
    if not (JET2 / 'src').is_dir():
        sys.exit('Jet2Decomp/ is empty: run git submodule update --init')
    overlaid = {p.relative_to(OVERLAY).as_posix() for p in OVERLAY.rglob('*') if p.is_file()} if OVERLAY.exists() else set()
    # PORT_SKIP=JSRF/Player/,...: leave those of src/ out, while they are being changed
    skip = [x for x in os.environ.get('PORT_SKIP', '').split(',') if x]
    overlaid = {rel for rel in overlaid if not any(rel.startswith(x) for x in skip)}
    wanted = set()
    edits, fixes = x64_edits()
    for base in (JET2 / 'src', OVERLAY):
        if not base.exists():
            continue
        for path in base.rglob('*'):
            if not path.is_file():
                continue
            rel = path.relative_to(base).as_posix()
            if base != OVERLAY and rel in overlaid or base == OVERLAY and rel not in overlaid:
                continue
            wanted.add(rel)
            to = SHADOW / rel
            data = path.read_bytes()
            if path.suffix in SOURCE_SUFFIXES:
                data = x64_rewrite(rel, data.decode('latin-1'), edits if base != OVERLAY else {}, fixes).encode('latin-1')
            if to.exists() and to.read_bytes() == data:
                continue
            to.parent.mkdir(parents=True, exist_ok=True)
            to.write_bytes(data)
    for path in list(SHADOW.rglob('*')):
        if path.is_file() and path.relative_to(SHADOW).as_posix() not in wanted:
            path.unlink()
    return overlaid


def closure(path, seen):
    """path and every file it includes by a quoted name, under the shadow tree."""
    if path in seen or not path.is_file():
        return seen
    seen.add(path)
    for name in INCLUDE.findall(path.read_text(encoding='utf-8', errors='replace')):
        closure((path.parent / name).resolve(), seen)
    return seen


# The XDK's headers know the x86 and IA64 only: x64 takes their 64-bit paths. Each is (file, old, new).
XDK64_PATCHES = [
    ('WinNT.h', r'#elif defined\(_M_IA64\)(\s*//\s*// IA64 has native 64-bit operations)',
     r'#elif defined(_M_IA64) || defined(_M_AMD64)\1'),
    # the Interlocked functions are the compiler's intrinsics, which x64 declares at volatile long
    ('WinBase.h', r'#ifndef _NTOS_(\s*WINBASEAPI\s*LONG\s*WINAPI\s*InterlockedIncrement)',
     r'#if defined(_M_AMD64)\n#include <intrin.h>\n#define InterlockedExchangePointer _InterlockedExchangePointer\n'
     r'#define InterlockedCompareExchangePointer _InterlockedCompareExchangePointer\n#elif !defined(_NTOS_)\1'),
]


def xdk64_headers():
    """build/wide/xdk64: the XDK's headers with XDK64_PATCHES applied. The standard C and C++ headers are the current
    compiler's, searched before these."""
    texts = {}
    for path in XDK_INCLUDE.iterdir():
        if path.is_file():
            texts[path.name] = path.read_bytes().decode('latin-1')
    for name, old, new in XDK64_PATCHES:
        texts[name], n = re.subn(old, new, texts[name], count=1)
        if not n:
            sys.exit(f'xdk64: {name} has no {old[:40]!r}')
    # D3DResource::Data is the address of the resource's memory (the offset of it until the resource is registered): as wide
    # as a pointer (host/xd3d.h's XResource is the host's twin)
    texts['D3D8.h'], n = re.subn(r'    DWORD Data;             // Offset to the data held by this resource', '    SIZE_T Data;            // Offset to the data held by this resource', texts['D3D8.h'], count=1)
    if not n:
        sys.exit('xdk64: D3D8.h has no D3DResource::Data')
    XDK64.mkdir(parents=True, exist_ok=True)
    for name, text in texts.items():
        to = XDK64 / name
        data = text.encode('latin-1')
        if not to.exists() or to.read_bytes() != data:
            to.write_bytes(data)


def x64_flags(flags):
    """VC7's flags of a unit, for the current compiler."""
    out = []
    for f in flags:
        if f in ('/GX',):
            out.append('/EHsc')
        elif re.fullmatch(r'/O[gityb12]+', f):
            out.append('/O1' if '1' in f and 'b' not in f else '/O2')
            m = re.search(r'b(\d)', f)
            if m:
                out.append(f'/Ob{m.group(1)}')
        else:
            out.append(f)
    return out


# VC7's language for the current compiler: wchar_t a typedef, the old for scope, string literals as char *
X64_CL = ['/Zc:wchar_t-', '/Zc:forScope-', '/permissive', '/GS-', '/Zc:threadSafeInit-', '/Z7', '/D_CRT_SECURE_NO_WARNINGS',
          '/wd4311', '/wd4312', '/wd4302', '/wd4267', '/wd4244', '/wd4996']


# clang, for the builds of the other systems: the language as MSVC compiles it.
# The game's code was written for a compiler that takes it at its word: integers wrap, a pointer may be read as
# another type, a null pointer is tested after it was used, a function may end without returning its value. clang
# is told to do the same. Products are not fused into the sums after them, which an ARM would do and the Xbox's
# processor cannot. Loops are not vectorized, as VC7 did not.
CLANG = PORT / '.local/llvm/bin'
MAC = sys.platform == 'darwin'
if MAC:   # Homebrew's LLVM and lld (brew install llvm lld)
    CLANG = Path('/opt/homebrew/opt/llvm/bin')


def tool(name):
    """One of LLVM's programs: .local/llvm's on Windows, Homebrew's on a Mac (ld64.lld is lld's)."""
    if MAC:
        return str(Path('/opt/homebrew/opt/lld/bin') / name) if name.startswith('ld64') else str(CLANG / name)
    return str(CLANG / (name + '.exe'))


def compiler(target, name):
    """clang for a system: the NDK's own for Android."""
    return str(NDK / 'bin' / name) if target == ANDROID else tool(name)


CLANG_FLAGS = [
    '-fno-strict-aliasing', '-fwrapv', '-fno-delete-null-pointer-checks', '-fno-strict-return', '-ffp-contract=off',
    '-fno-vectorize', '-fno-slp-vectorize', '-Wno-c++11-narrowing', '-Wno-incompatible-pointer-types',
    '-Wno-implicit-function-declaration', '-Wno-int-conversion', '-w']
# --cover and --bounds (off Windows): the game's units with something more of clang's in them, in objects of their own,
# linked to Jet2_cover or Jet2_bounds beside Jet2; the host's units are the same as the normal build's. VARIANT is
# '-cover', '-bounds' or nothing.
#   cover   line coverage (tools/tour.py)
#   state   the game's data and code in sections of their own, apart from the host's, for host/rollback.cpp, which saves
#           the whole game and puts it back (JSRF_TEST_ROLLBACK)
#   bounds  a check of every index into a table, which says each that is past the table's end (host/bounds.cpp,
#           tools/bounds.py). On the Xbox such a read met whatever Jet2's table was followed by; here that is
#           wherever the linker put it, another place in every build
VARIANT = ''
VARIANT_FLAGS = {'': [], '-cover': ['-fprofile-instr-generate', '-fcoverage-mapping'],
                 '-bounds': ['-fsanitize=array-bounds', '-fno-sanitize-trap=all'],
                 '-state': ['-include', str(HOST / 'state.h')]}
OUT = BUILD / 'wide'   # the objects, the host's and what the link leaves
XDK64 = OUT / 'xdk64'
EXE = 'Jet2.exe'
JOBS = int(os.environ.get('JOBS', os.cpu_count()))   # compilers at a time
# The other systems, each by the name clang knows it by. A build for one of them is made here, on Windows, by the
# same clang: SYSROOTS has the system's headers and libraries (.local/sysroot-linux-x64 is a copy of Ubuntu's
# /usr/include and of the libraries the game links with).
SYSROOTS = {'x86_64-linux-gnu': PORT / '.local/sysroot-linux-x64'}
# macOS on Apple silicon, built on the Mac itself: the SDK is Xcode's, the libraries Homebrew's (SDL3, the Vulkan
# loader and MoltenVK, OpenSSL), and the SSE the game's math is written in is NEON by sse2neon (x64/arm64)
DARWIN = 'arm64-apple-macos14'
BREW = Path('/opt/homebrew')
# Android on ARM64, built on the Mac with Google's NDK: the game and the launcher are libraries of one app
# (tools/android.py packs them and makes the two libraries they load, SDL3 and the HLSL compiler)
ANDROID = 'aarch64-linux-android33'
ANDROID_SDK = Path(os.environ.get('ANDROID_HOME') or Path.home() / 'Library/Android/sdk')
ANDROID_WORK = PORT / '.local/android'
NDK = max((ANDROID_SDK / 'ndk').glob('*'), default=None, key=lambda p: [int(n) for n in re.findall(r'\d+', p.name)])
if MAC and NDK:
    NDK = NDK / 'toolchains/llvm/prebuilt/darwin-x86_64'
    SYSROOTS[ANDROID] = NDK / 'sysroot'
if MAC:
    SYSROOTS[DARWIN] = Path(subprocess.run(['xcrun', '--show-sdk-path'], capture_output=True, text=True).stdout.strip())


def target_flags(target):
    """clang's words for the system: its triple and where its headers and libraries are."""
    if target == ANDROID:   # (_FORTIFY_SOURCE: as macOS's below)
        return [f'--target={target}', f'--sysroot={SYSROOTS[target]}', '-U_FORTIFY_SOURCE', '-D_FORTIFY_SOURCE=0']
    if target == DARWIN:
        return [f'--target={target}', '-isysroot', str(SYSROOTS[target]), f'-I{X64_FUNCS / "darwin"}',
                # as MSVC, clang stops calling itself GCC, which the SDK's headers ask; and the SDK's checked memcpy
                # and the like are macros, which the game's own declarations of them cannot be
                '-fgnuc-version=4.2.1', '-D_FORTIFY_SOURCE=0']
    # Linux: the libm functions glibc 2.43 versioned anew are taken at their old versions (host/posix/glibc_compat.h),
    # so the game runs on glibc 2.38 and newer, not only on the sysroot's 2.43 (tools/package.py checks it)
    return [f'--target={target}', f'--sysroot={SYSROOTS[target]}', '-include', str(HOST / 'posix/glibc_compat.h')]


def arm64_includes(target):
    """On an ARM: Intel's vector headers are sse2neon's (x64/arm64), exact in their minimum, maximum, division and
    square root, as the game's SSE was, and its float-to-integer conversions x86's (x64/arm64/sse_x86.h)."""
    if not target.startswith(('arm64', 'aarch64')):
        return []
    # (its PRECISE_SQRT and PRECISE_DIV are for 32-bit ARM: on ARM64 they put estimates in place of the exact instructions)
    # (Android's: sse2neon.h alone of Homebrew's headers, which are macOS's)
    neon = ['-I' + str(ANDROID_WORK / 'include')] if target == ANDROID else [f'-I{BREW / "include"}']
    return [f'-I{X64_FUNCS / "arm64"}', *neon, '-DSSE2NEON_PRECISE_MINMAX=1']


def posix_command(target, suffix, flags):
    """clang's command for a unit of the game on another system: the language as MSVC compiles it,
    and VC7's flags of the unit (as x64_flags made them) in clang's words."""
    own = []
    for f in flags:
        own += {'/O2': ['-O2'], '/O1': ['-Os'], '/Ob0': ['-fno-inline'], '/Ob1': ['-finline-hint-functions'],
                '/Zp4': ['-fpack-struct=4']}.get(f, [])
    return [compiler(target, 'clang++' if suffix == '.cpp' else 'clang'), *target_flags(target),
            '-c', '-g', '-fPIC', *(['-std=gnu++17', '-stdlib=libc++'] if suffix == '.cpp' else ['-std=gnu99']),
            '-fms-extensions', '-fms-compatibility', '-fms-compatibility-version=19.40', '-fdeclspec', '-fshort-wchar',
            '-Xclang', '-fno-wchar', '-mms-bitfields', *CLANG_FLAGS, '-ferror-limit=30', *own, *os.environ.get('GAME_CFLAGS', '').split(),
            '-include', 'posix.h', '-include', 'ptr32.h', *arm64_includes(target), f'-I{X64_FUNCS / "posix"}', f'-I{X64_FUNCS / "include"}',
            *(android_includes() if target == ANDROID else []), '-idirafter', str(XDK64), *VARIANT_FLAGS[VARIANT]]


def android_includes():
    """For the game's units on Android, whose wchar_t is a name for unsigned short (x64/include/posix.h): the NDK's C++
    library says of both types what it may say of one, so wchar_t's lines are left out of copies of those headers."""
    own = OUT / 'ndk-libcxx'
    for name in ('__type_traits/is_integral.h', '__functional/hash.h'):
        text = (NDK / 'sysroot/usr/include/c++/v1' / name).read_text()
        text = text.replace('#if _LIBCPP_HAS_WIDE_CHARACTERS', '#if 0')
        to = own / name
        if not to.exists() or to.read_text() != text:
            to.parent.mkdir(parents=True, exist_ok=True)
            to.write_text(text)
    return [f'-I{own}', '-idirafter', str(X64_FUNCS / 'android')]


def size_externs():
    """build/src-bounds: the tables some header declares without a size (extern int table[];) get their definition's, or
    an index into them could not be checked. A table the units give two sizes is left as it is."""
    files = {p: p.read_text(encoding='latin-1') for p in SHADOW.rglob('*') if p.suffix in SOURCE_SUFFIXES}
    sizes = {}
    for text in files.values():
        for name, size in re.findall(r'^[A-Za-z_][^\n;=()]*?\b(\w+)\[(\w+)\](?:\[\w+\])*\s*[=;]', text, re.M):
            sizes.setdefault(name, set()).add(str(int(size, 0)) if size[0].isdigit() else size)

    def sized(m):
        known = sizes.get(m.group(2), ())
        return m.group(1) + (next(iter(known)) if len(known) == 1 else '')

    for path, text in files.items():
        new = re.sub(r'^(extern [^\n;()]*?\b(\w+)\[)(?=\])', sized, text, flags=re.M)
        if new != text:
            path.write_bytes(new.encode('latin-1'))


def compile_game(env, target=None):
    """Compiles every game, MUSASHI and CRI unit of build/src, each with its own flags: by the current MSVC for Windows,
    by clang for another system (target, of SYSROOTS). An object is kept while its unit, the files it includes and its
    flags are unchanged. Returns the objects, in the order of their paths."""
    out = OUT / (f'obj-{target}{VARIANT}' if target else 'obj')
    to = lambda path: ['-o', str(path)]
    out.mkdir(parents=True, exist_ok=True)
    xdk64_headers()
    include = [p for p in env.get('INCLUDE', '').split(';') if p and not re.search(r'[\\/](um|shared|winrt|cppwinrt)[\\/]?$', p)]
    # x64/include: the port's own headers for x64 (ptr32.h), searched first
    cl_env = dict(env, INCLUDE=';'.join([str(X64_FUNCS / 'include')] + include + [str(XDK64)]), TMP=str(out), TEMP=str(out))
    own_headers = b''.join(f.read_bytes() for f in sorted([*(X64_FUNCS / 'include').glob('*'), *(X64_FUNCS / 'posix').glob('*')]))
    CL = tool('clang-cl') if target else shutil.which('cl', path=next(v for k, v in env.items() if k.upper() == 'PATH'))
    COMPILER = json.loads((JET2 / 'config/project.json').read_text())['compiler']
    units = sorted(u for u in SHADOW.rglob('*') if u.suffix in ('.cpp', '.c')
                   and u.relative_to(SHADOW).as_posix().startswith(UNITS))

    def build(unit):
        rel = unit.relative_to(SHADOW).as_posix()
        text = unit.read_text(encoding='utf-8', errors='replace')
        m = COMPILE_FLAGS.search('\n'.join(text.splitlines()[:20]))
        default = {'.cpp': COMPILER['flags_cpp'], '.c': COMPILER['flags_c'], '.asm': '/c /coff /Cx'}[unit.suffix]
        flags = x64_flags((m.group(1) if m else default).split())
        # Jet2's game project packs its structures by 4 (flags_game), whatever the unit's own flags say. On x64 the
        # libraries are packed the same: their structures hold pointers, and the game's units and theirs share them
        flags += COMPILER['flags_game'].split()
        flags += ['/FIptr32.h']
        files = {unit.resolve()} if unit.suffix == '.asm' else closure(unit.resolve(), set())
        command = posix_command(target, unit.suffix, flags) if target else None
        # --state: CRI's library plays its streams on a thread of its own and is no part of what is saved and put back
        if command and VARIANT == '-state' and rel.startswith('CRI/'):
            at = command.index(str(HOST / 'state.h'))
            command = command[:at - 1] + command[at + 1:]
        digest = hashlib.sha256(json.dumps([CL, *flags, *(command or [])]).encode())
        digest.update(own_headers)
        if VARIANT == '-state': digest.update((HOST / 'state.h').read_bytes())
        for f in sorted(files):
            digest.update(str(f.relative_to(SHADOW.resolve())).encode()); digest.update(f.read_bytes())
        obj = out / (rel.replace('/', '__') + ('.o' if target else '.obj'))
        stamp = obj.with_suffix('.key')
        key = digest.hexdigest()
        if target:
            if obj.exists() and stamp.exists() and stamp.read_text() == key:
                return obj, False
            r = subprocess.run([*command, *to(obj), str(unit)], cwd=unit.parent, env=cl_env, capture_output=True, text=True, errors='replace')
            if r.returncode:
                obj.unlink(missing_ok=True)
                return f'{rel}:\n{(r.stdout + r.stderr)[-3000:]}', False
            stamp.write_text(key)
            return obj, True
        if obj.exists() and stamp.exists() and stamp.read_text() == key:
            return obj, False
        if unit.suffix == '.asm':
            r = subprocess.run([str(ML), '/nologo', *flags, f'/Fo{obj}', str(unit)], cwd=unit.parent,
                               env=dict(os.environ, TMP=str(out), TEMP=str(out)), capture_output=True, text=True,
                               errors='replace')
        else:
            r = subprocess.run([CL, '/nologo', '/c', '/W3', '/wd4103', *X64_CL, *flags, f'/Fo{obj}', str(unit)],
                               cwd=unit.parent, env=cl_env, capture_output=True, text=True, errors='replace')
        if r.returncode:
            obj.unlink(missing_ok=True)
            return f'{rel}:\n{(r.stdout + r.stderr)[-3000:]}', False
        stamp.write_text(key)
        return obj, True

    with ThreadPoolExecutor(JOBS) as pool:
        results = list(pool.map(build, units))
    failed = [r for r, _ in results if isinstance(r, str)]
    if failed:
        (BUILD / 'errors.txt').write_text('\n'.join(failed))
        sys.exit(f'{len(failed)} of {len(units)} units failed: build/errors.txt')
    built = sum(1 for _, b in results if b)
    print(f'{len(units)} units, {built} compiled')
    return [str(r) for r, _ in results]


# The host's units that are Windows' alone: the other systems have host/posix's in their place.
WINDOWS_ONLY = {'lowmem.cpp', 'profile.cpp'}


def alias_pairs():
    """Jet2's JSRF/aliases.asm: (alias, target) of each, as MSVC's x86 names and as llvm-undname reads them."""
    text = (SHADOW / 'JSRF/aliases.asm').read_text(encoding='latin-1')
    pairs = re.findall(r'^ALIAS\s*<(\?[^>]+)>\s*=\s*<(\?[^>]+)>', text, re.M)   # the C++ names: the C ones are the host's
    names = [n for pair in pairs for n in pair]
    out = subprocess.run([tool('llvm-undname'), *names], capture_output=True, text=True).stdout
    read = [l.strip() for l in out.splitlines() if l.strip() and not l.startswith(('?', '_'))]
    if len(read) != len(names):
        sys.exit('llvm-undname did not read every name of JSRF/aliases.asm')
    return [(pairs[i], read[2 * i], read[2 * i + 1]) for i in range(len(pairs))]


def signature_key(text):
    """(qualified name, count of parameters) of a function as a demangler writes it."""
    depth, end = 0, text.rfind(')')
    if end < 0:
        return text, 0
    i = 0
    for i in range(end, -1, -1):
        depth += {')': 1, '(': -1}.get(text[i], 0)
        if depth == 0:
            break
    inside = text[i + 1:end].strip()
    count, depth = (0 if inside in ('', 'void') else 1), 0
    for c in inside:
        depth += {'<': 1, '(': 1, '>': -1, ')': -1}.get(c, 0)
        count += c == ',' and depth == 0
    return text[:i].split(' ')[-1], count


def virtual_aliases():
    """build/src/MUSASHI/VirtualAlias_CLASS.cpp, for the systems other than Windows. Jet2 leaves some functions
    undefined that the Xbox's linker folded into another class's of the same code, and names the other one for each
    (JSRF/aliases.asm). Where such a function is virtual and its class's first, these systems' compilers emit the
    class's table of virtual functions with that function's definition and nowhere else: each is defined here, in a
    unit of its own, as a call of the function it is an alias of. The other class is only named there, by a
    declaration of that one function: its header and the first class's do not always go together."""
    def header_of(name):
        for h in sorted(SHADOW.rglob('*.hpp')):
            if re.search(r'^(?:struct|class)\s+%s\b[^;{]*\{' % name, h.read_text(encoding='latin-1'), re.M):
                return h
        sys.exit(f'no header defines {name}, which JSRF/aliases.asm has a virtual function of')

    for _, alias, target in alias_pairs():
        m = re.fullmatch(r'public: virtual (.+?) __stdcall (\w+)::(\w+)\((.*)\)', alias)
        if not m:
            continue
        result, owner, method, parameters = m.groups()
        other = re.search(r'(\w+)::(\w+)\(', target).group(1)
        parameters = [] if parameters == 'void' else [x.strip() for x in parameters.split(',')]
        named = ', '.join(f'{kind} a{i}' for i, kind in enumerate(parameters))
        passed = ', '.join(f'a{i}' for i in range(len(parameters)))
        text = '\n'.join([
            '// Made by build.py (virtual_aliases) from JSRF/aliases.asm.',
            f'#include "{Path(os.path.relpath(header_of(owner), SHADOW / "MUSASHI")).as_posix()}"',
            f'struct {other} {{ {result} {method}({", ".join(parameters)}); }};',
            f'{result} {owner}::{method}({named}) {{ return (({other} *)this)->{method}({passed}); }}', ''])
        to = SHADOW / f'MUSASHI/VirtualAlias_{owner}.cpp'
        if not to.exists() or to.read_text() != text:
            to.write_text(text)


def link_posix(env, target, objs):
    """The host's units for another system and the link: Jet2 in the repository root."""
    sysroot = SYSROOTS[target]
    out = OUT / f'host-{target}{VARIANT}'
    out.mkdir(parents=True, exist_ok=True)
    clang = [compiler(target, 'clang++'), *target_flags(target), '-stdlib=libc++']
    common = [*clang, '-c', '-g', '-O2', '-fPIC', '-std=c++20', '-fms-extensions', '-fdeclspec', '-ffp-contract=off', '-w',
              '-ferror-limit=40', *([f'-DJET2_{VARIANT[1:].upper()}'] if VARIANT else []), '-DNOMINMAX', f'-DJET2_VERSION="{(PORT / "VERSION").read_text().strip()}"',
              *online_defines('-D'), *arm64_includes(target), f'-I{HOST / "posix"}', f'-I{HOST}',
              *([f'-I{BREW / "include"}', f'-I{BREW / "opt/openssl@3/include"}'] if target == DARWIN else []),
              *([f'-I{HOST / "android"}', f'-I{ANDROID_WORK / "sdl/include"}'] if target == ANDROID else [])]
    headers = max(p.stat().st_mtime for p in [*HOST.glob('*.h'), *(HOST / 'posix').glob('*.h'), PORT / 'build.py', PORT / 'VERSION'])   # (the version is compiled in)
    sources = [s for s in sorted(HOST.glob('*.cpp')) if s.name not in WINDOWS_ONLY] + sorted((HOST / 'posix').glob('*.cpp'))
    if target == DARWIN:   # Metal 4 (gpu_metal.mm) is macOS's renderer, in place of Vulkan
        sources = sources + sorted(HOST.glob('*.mm'))   # (gpu_vulkan.cpp loads Vulkan itself, through SDL: JSRF_RENDERER=vulkan)

    def host_unit(src):
        # host/posix has units of the same names as host's (window.cpp), so its objects are named apart
        obj = out / (('posix_' if src.parent.name == 'posix' else '') + src.stem + '.o')
        if obj.exists() and obj.stat().st_mtime >= max(src.stat().st_mtime, headers):
            return obj
        if src.suffix == '.mm':
            # Objective-C++, with ARC, by Xcode's clang: Homebrew's sends class messages through stubs (objc_msgSendClass$)
            # that only Apple's linker makes
            r = subprocess.run(['xcrun', 'clang++', *common[1:], '-x', 'objective-c++', '-fobjc-arc', '-o', str(obj), str(src)],
                               capture_output=True, text=True, errors='replace')
        else:
            r = subprocess.run([*common, '-o', str(obj), str(src)], capture_output=True, text=True, errors='replace')
        if r.returncode:
            obj.unlink(missing_ok=True)
            return src.name + ':\n' + (r.stdout + r.stderr)[-12000:]
        return obj

    with ThreadPoolExecutor(JOBS) as pool:
        results = list(pool.map(host_unit, sources))
    failed = [r for r in results if isinstance(r, str)]
    if failed:
        (BUILD / 'errors.txt').write_text('\n'.join(failed))
        if not os.environ.get('PARTIAL'):   # PARTIAL=1: link what compiled, to see what else is missing
            sys.exit(f'{len(failed)} of {len(sources)} host units failed: build/errors.txt')
        print(f'{len(failed)} host units failed and are left out: ' + ' '.join(f.split(':')[0] for f in failed))
    hosts = [str(r) for r in results if not isinstance(r, str)]

    # CRI's commons, as commons_obj has them for Windows
    text = (SHADOW / 'CRI/data_00269A40.asm').read_text(encoding='latin-1')
    lines = [f'__attribute__((aligned(16))) char {name}[{int(size) * 2}];' for name, size in re.findall(r'^COMM\s+NEAR\s+_(\w+):BYTE:(\d+)', text, re.M)]
    (out / 'commons.c').write_text('\n'.join(lines) + '\n')
    r = subprocess.run([compiler(target, 'clang'), f'--target={target}', '-c', '-fPIC', '-o', str(out / 'commons.o'), str(out / 'commons.c')],
                       capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stderr[-3000:])

    # The first definition of a name is the one linked, and the host's units come first: the host has its own of
    # some functions the game defines. malloc and free are the host's (crt.cpp) for the program's own objects, and
    # the C library's for the system's libraries.
    exe = PORT / f'Jet2{VARIANT.replace("-", "_")}'
    mac = target == DARWIN
    if mac:
        # ld64 has neither --allow-multiple-definition nor --wrap. The game's objects are copies with every name they
        # define weak, so the host's definitions come first as they do there; in every object of the program, malloc,
        # free, calloc and realloc are named __wrap_ as --wrap would (crt.cpp's), and real.c is the __real_ ones.
        (out / 'real.c').write_text('#include <stdlib.h>\n' + ''.join(
            f'{r} __real_{n}{a} {{ {"return " if r != "void" else ""}{n}{c}; }}\n' for r, n, a, c in (
                ('void *', 'malloc', '(size_t n)', '(n)'), ('void', 'free', '(void * p)', '(p)'),
                ('void *', 'calloc', '(size_t c, size_t n)', '(c, n)'), ('void *', 'realloc', '(void * p, size_t n)', '(p, n)'))))
        r = subprocess.run([tool('clang'), *target_flags(target), '-c', '-O2', '-o', str(out / 'real.o'), str(out / 'real.c')], capture_output=True, text=True)
        if r.returncode:
            sys.exit(r.stderr[-3000:])
        wrap = [f'--redefine-sym=_{n}=___wrap_{n}' for n in ('malloc', 'free', 'calloc', 'realloc')]
        (out / 'weak').mkdir(exist_ok=True)

        def prepared(obj, weak):
            to = out / 'weak' / (('g_' if weak else 'h_') + Path(obj).name)
            if not to.exists() or to.stat().st_mtime < Path(obj).stat().st_mtime:
                r = subprocess.run([tool('llvm-objcopy'), *(['--weaken'] if weak else []), *wrap, str(obj), str(to)], capture_output=True, text=True)
                if r.returncode:
                    sys.exit(f'{obj}: {r.stderr}')
            return str(to)

        with ThreadPoolExecutor(JOBS) as pool:
            hosts = list(pool.map(lambda o: prepared(o, False), hosts))
            objs = list(pool.map(lambda o: prepared(o, True), objs))
        commons = prepared(out / 'commons.o', True)
        # macOS's Game Mode (the game first on the performance cores and the GPU, Bluetooth pads and AirPods polled
        # faster, while it is full screen) is for what Launch Services knows as a game: by its Info.plist, which a
        # program that is not in a bundle has as a section of itself
        (out / 'Info.plist').write_text(f'''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleExecutable</key><string>Jet2</string>
	<key>CFBundleIdentifier</key><string>io.github.2jet2set.jet2</string>
	<key>CFBundleName</key><string>Jet2</string>
	<key>CFBundleVersion</key><string>{(PORT / "VERSION").read_text().strip()}</string>
	<key>LSApplicationCategoryType</key><string>public.app-category.action-games</string>
	<key>LSSupportsGameMode</key><true/>
	<key>GCSupportsGameMode</key><true/>
	<key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
''')
        link = [*clang, f'-Wl,-sectcreate,__TEXT,__info_plist,{out / "Info.plist"}', f'--ld-path={tool("ld64.lld")}', *os.environ.get('GAME_LDFLAGS', '').split(), *(['-fprofile-instr-generate'] if VARIANT == '-cover' else []), '-o', str(exe), '-Wl,--error-limit=0', '-Wl,-dead_strip_dylibs',
                f'-L{BREW / "lib"}', f'-L{BREW / "opt/openssl@3/lib"}', f'-Wl,-rpath,{BREW / "lib"}', '-Wl,-rpath,@executable_path']
        spirv = BREW / 'opt/spirv-cross/lib'
        libs = ['-lSDL3', '-lssl', '-lcrypto', '-lm', *[str(spirv / f'libspirv-cross-{p}.a') for p in ('c', 'msl', 'hlsl', 'cpp', 'reflect', 'glsl', 'util', 'core')],
                *[a for f in ('Metal', 'MetalFX', 'QuartzCore', 'Foundation') for a in ('-framework', f)]]
        inputs = [*hosts, str(out / 'real.o'), commons, *objs]
        defsym = lambda name, to: f'-Wl,-alias,{to},{name}'
    elif target == ANDROID:
        # a library SDL's activity loads, which gives it SDL_main and nothing else: every other name is its own (-Bsymbolic
        # and the version script), or the game's names would meet the system's
        exe = out / 'libJet2.so'
        (out / 'exports.txt').write_text('{ global: SDL_main; Java_*; local: *; };\n')
        link = [*clang, '-shared', '-fuse-ld=lld', '-static-libstdc++', '-o', str(exe), '-Wl,-soname,libJet2.so', '-Wl,-z,defs', '-Wl,-Bsymbolic',
                '-Wl,-z,max-page-size=16384', '-Wl,--build-id', '-Wl,--allow-multiple-definition', '-Wl,--error-limit=0', '-Wl,--no-demangle',
                *[f'-Wl,--wrap={n}' for n in ('malloc', 'free', 'calloc', 'realloc')]]
        libs = [f'-Wl,--version-script={out / "exports.txt"}', f'-L{ANDROID_WORK / "sdl-build"}', '-lSDL3', '-llog', '-landroid', '-lm', '-ldl']
        inputs = [*hosts, str(out / 'commons.o'), *objs]
        defsym = lambda name, to: f'-Wl,--defsym={name}={to}'
    else:
        # (the libraries a release has beside the program, SDL3, are found there first: -rpath $ORIGIN)
        link = [*clang, '-fuse-ld=lld', '-static-libstdc++', '-o', str(exe), '-Wl,-rpath,$ORIGIN', '-Wl,--allow-multiple-definition', '-Wl,--error-limit=0', '-Wl,--no-demangle',
                *[f'-Wl,--wrap={n}' for n in ('malloc', 'free', 'calloc', 'realloc')]]
        libs = ['-lSDL3', '-lvulkan', '-lssl', '-lcrypto', '-lm']
        inputs = [*hosts, str(out / 'commons.o'), *objs]
        defsym = lambda name, to: f'-Wl,--defsym={name}={to}'

    def run_link(extra):
        rsp = out / 'link.rsp'
        rsp.write_text('\n'.join('"' + a.replace('\\', '/') + '"' for a in [*inputs, *extra]))
        return subprocess.run([*link, f'@{rsp}', *libs], capture_output=True, text=True, errors='replace')

    def undefined(r):
        if not mac:
            return sorted(set(re.findall(r'undefined symbol: (\S+)', r.stderr)))
        # ld64.lld names them demangled: the objects' own undefined names, as written, that read as one of those
        said = set(re.findall(r'undefined symbol: (.+)$', r.stderr, re.M))
        if not said:
            return []
        (out / 'objects.rsp').write_text('\n'.join('"' + a + '"' for a in inputs))
        names = sorted({l.split()[-1] for l in subprocess.run([tool('llvm-nm'), '-u', '-j', f'@{out / "objects.rsp"}'], capture_output=True,
                        text=True).stdout.splitlines() if l.strip() and not l.endswith(':')})
        read = subprocess.run([tool('llvm-cxxfilt'), '--strip-underscore'], input='\n'.join(names), capture_output=True, text=True).stdout.splitlines()
        return sorted({n for n, d in zip(names, read) if d in said or n.lstrip('_') in said})

    r = run_link([])
    missing = undefined(r)
    extra = []
    if missing:
        # the aliases: each name the link misses that Jet2 gives another function for is that function
        nm = subprocess.run([tool('llvm-nm'), '--defined-only', '-g', '-j', f'@{out / "link.rsp"}'], capture_output=True, text=True).stdout
        defined = sorted({l.strip() for l in nm.splitlines() if l.strip() and not l.endswith(':')})
        filt = lambda names: subprocess.run([tool('llvm-cxxfilt'), *(['--strip-underscore'] if mac else [])], input='\n'.join(names), capture_output=True, text=True).stdout.splitlines()
        by_key = {}
        for name, text in zip(defined, filt(defined)):
            if '(' in text:
                by_key.setdefault(signature_key(text), name)
        aliases = {signature_key(alias): signature_key(to) for _, alias, to in alias_pairs()}
        # A constructor or destructor has two names here, for the whole object and for it as a base, and an inline
        # one that Jet2 defines in one unit for the others (INLINE_EMITTED) is emitted under the second alone
        for name in missing:
            other = name.replace('C1E', 'C2E').replace('D1E', 'D2E')
            if other != name and other in defined:
                extra.append(defsym(name, other))
        # a C name that is another name of a C++ function (NoOp)
        text = (SHADOW / 'JSRF/aliases.asm').read_text(encoding='latin-1')
        for c_name, to in re.findall(r'^ALIAS\s*<_(\w+)>\s*=\s*<(\?[^>]+)>', text, re.M):
            read = subprocess.run([tool('llvm-undname'), to], capture_output=True, text=True).stdout.splitlines()
            key = signature_key([l.strip() for l in read if l.strip() and not l.startswith('?')][0])
            c_name = '_' + c_name if mac else c_name   # (Mach-O's C names begin with _)
            if c_name in missing and key in by_key:
                extra.append(defsym(c_name, by_key[key]))
        for name, text in zip(missing, filt(missing)):
            if '(' in text and signature_key(text) in aliases and aliases[signature_key(text)] in by_key:
                extra.append(defsym(name, by_key[aliases[signature_key(text)]]))
        r = run_link(extra)
        missing = undefined(r)
    if missing:
        # what is still missing reports its first call and returns 0 (host/stubs.cpp)
        lines = ['void HostStubCalled(const char * name);']
        for i, name in enumerate(missing):
            lines.append(f'long stub{i}(void) __asm__("{name}");\nlong stub{i}(void) {{ HostStubCalled("{name}"); return 0; }}')
        (out / 'missing.c').write_text('\n'.join(lines) + '\n')
        s = subprocess.run([compiler(target, 'clang'), f'--target={target}', '-c', '-fPIC', '-o', str(out / 'missing.o'), str(out / 'missing.c')],
                           capture_output=True, text=True)
        if s.returncode:
            sys.exit(s.stderr[-3000:])
        r = run_link([*extra, str(out / 'missing.o')])
    (out / f'link-{target}.log').write_text(r.stderr)
    (out / f'stubbed-{target}.txt').write_text('\n'.join(missing))
    if r.returncode:
        print('\n'.join(r.stderr.splitlines()[-40:]))
        sys.exit(1)
    # the HLSL compiler the Vulkan renderer loads, beside the program
    if mac:   # built from DirectXShaderCompiler's source (.local/dxc-src), as Microsoft has no build of it for macOS
        shutil.copy2(PORT / '.local/dxc-src/build/lib/libdxcompiler.dylib', PORT / 'libdxcompiler.dylib')
    elif target != ANDROID:   # (tools/android.py packs Android's)
        shutil.copy2(PORT / '.local/dxc-linux/lib/libdxcompiler.so', PORT / 'libdxcompiler.so')
    print(f'linked {exe.name}, {len(extra)} aliases, {len(missing)} stubbed')
    if not VARIANT:
        build_posix_launcher(target, out, clang)


def build_posix_launcher(target, out, clang):
    """launcher, in the repository root: launch/launcher.cpp as SDL's window, over host/posix's kernel (its threads and
    files), pads and PNG files, as the game's host has them."""
    mac = target == DARWIN
    flags = [*clang, '-c', '-g', '-O2', '-fPIC', '-std=c++20', '-fms-extensions', '-fdeclspec', '-w', '-DNOMINMAX', '-DUNICODE',
             f'-DJET2_VERSION="{(PORT / "VERSION").read_text().strip()}"', *online_defines('-D'), *arm64_includes(target), f'-I{HOST / "posix"}',
             f'-I{HOST}', *([f'-I{BREW / "include"}'] if mac else []),
             *([f'-I{HOST / "android"}', f'-I{ANDROID_WORK / "sdl/include"}'] if target == ANDROID else [])]
    objs = []
    for src in [PORT / 'launch/launcher.cpp', HOST / 'posix/kernel.cpp', HOST / 'posix/pads.cpp', HOST / 'posix/png.cpp', HOST / 'monocypher.cpp']:   # (monocypher: the Link page's talk with the server, host/vault.h)
        obj = out / f'launcher_{src.stem}.o'
        r = subprocess.run([*flags, '-o', str(obj), str(src)], capture_output=True, text=True, errors='replace')
        if r.returncode:
            sys.exit(f'{src.name}:\n' + (r.stdout + r.stderr)[-6000:])
        objs.append(str(obj))
    if mac:
        link = [*clang, f'--ld-path={tool("ld64.lld")}', '-o', str(PORT / 'launcher'), *objs, f'-L{BREW / "lib"}',
                f'-Wl,-rpath,{BREW / "lib"}', '-Wl,-rpath,@executable_path', '-Wl,-rpath,@executable_path/../Frameworks', '-lSDL3',
                '-framework', 'CoreFoundation']
    elif target == ANDROID:
        link = [*clang, '-shared', '-fuse-ld=lld', '-static-libstdc++', '-o', str(out / 'liblauncher.so'), '-Wl,-soname,liblauncher.so', '-Wl,-z,defs',
                '-Wl,-Bsymbolic', '-Wl,-z,max-page-size=16384', *objs, f'-Wl,--version-script={out / "exports.txt"}',
                f'-L{ANDROID_WORK / "sdl-build"}', '-lSDL3', '-llog', '-landroid', '-lm']
    else:
        link = [*clang, '-fuse-ld=lld', '-static-libstdc++', '-o', str(PORT / 'launcher'), *objs, "-Wl,-rpath,$ORIGIN", '-lSDL3', '-lpthread']
    r = subprocess.run(link, capture_output=True, text=True, errors='replace')
    if r.returncode:
        sys.exit('launcher:\n' + r.stderr[-6000:])
    print('linked launcher')


def stub_args(name):
    """The bytes a stub pops: stdcall and fastcall names say it."""
    if name[0] in '_@':
        m = re.search(r'@(\d+)$', name)
        if m:
            n = int(m.group(1))
            return max(n - 8, 0) if name[0] == '@' else n
    return 0


def undecorate(name):
    """The signature a decorated name stands for, without calling conventions and x64's __ptr64: the same
    function's x86 and x64 names give the same text."""
    import ctypes
    buf = ctypes.create_string_buffer(2048)
    if not ctypes.windll.dbghelp.UnDecorateSymbolName(name.encode(), buf, 2048, 0):
        return name
    text = buf.value.decode()
    text = re.sub(r'\b(__cdecl|__stdcall|__fastcall|__thiscall|__ptr64)\b', '', text)
    return re.sub(r'\s+', ' ', text).replace(' ,', ',').replace(' )', ')').strip()


def x64_aliases(missing):
    """Jet2's JSRF/aliases.asm names one function body by several x86 names. Each name x64 misses is given, by
    /alternatename, the x64 name of the body its alias names: the two matched by their undecorated signatures,
    the body's found in the names the objects define (the link map's)."""
    text = (SHADOW / 'JSRF/aliases.asm').read_text(encoding='latin-1')
    pairs = re.findall(r'^ALIAS\s*<([^>]+)>\s*=\s*<([^>]+)>', text, re.M)
    by_sig = {undecorate(m): m for m in missing}
    defined = {}
    mapfile = OUT / 'jsrf.map'
    if mapfile.exists():
        for m in re.finditer(r'^\s*[0-9a-f]{4}:[0-9a-f]+\s+(\S+)', mapfile.read_text(errors='replace'), re.M):
            defined.setdefault(undecorate(m.group(1)), m.group(1))
    out = []
    for alias, target in pairs:
        # a C name loses x86's underscore
        sig_a = alias[1:] if alias.startswith('_') else undecorate(alias)
        sig_t = undecorate(target)
        a = by_sig.get(sig_a)
        t = defined.get(sig_t)
        if a and t:
            out.append((a, t))
    return out


def commons_obj(env):
    """CRI's commons, defined in Jet2 by data_00269A40.asm for the x86 layout: here C arrays of twice the size,
    room for the pointers x64 widens. The C units only declare them."""
    text = (SHADOW / 'CRI/data_00269A40.asm').read_text(encoding='latin-1')
    lines = ['/* CRI\'s commons (Jet2\'s CRI/data_00269A40.asm), at twice their x86 size for the pointers x64 widens */']
    for name, size in re.findall(r'^COMM\s+NEAR\s+_(\w+):BYTE:(\d+)', text, re.M):
        lines.append(f'__declspec(align(16)) char {name}[{int(size) * 2}];')
    src = OUT / 'commons.c'
    src.write_text('\n'.join(lines) + '\n')
    obj = OUT / 'commons.obj'
    r = run(env, ['cl', '/nologo', '/c', f'/Fo{obj}', str(src)])
    if r.returncode:
        sys.exit(r.stdout[-3000:])
    return obj


def write_stubs(names):
    """autostubs.asm (ml64): each missing function reports its first call and returns 0."""
    lines = ['extern HostStubCalled:proc']
    data, code = [], []
    for i, n in enumerate(sorted(names)):
        raw = n.encode() + b'\0'
        for k in range(0, len(raw), 16):
            data.append((f's{i} ' if k == 0 else '    ') + 'db ' + ','.join(f'0{b:x}h' for b in raw[k:k + 16]))
        code += [f'public {n}', f'{n} proc', ' sub rsp, 40', f' lea rcx, s{i}', ' call HostStubCalled', ' add rsp, 40',
                 ' xor eax, eax', ' ret', f'{n} endp']
    src = OUT / 'autostubs.asm'
    src.write_text('\n'.join(lines + ['.data'] + data + ['.code'] + code + ['end']) + '\n')
    return src


def main():
    parser = argparse.ArgumentParser(description='Builds Jet2.exe (the game) and launcher.exe in the repository root, beside game, as in a release; on a Mac, Jet2 and launcher.')
    parser.add_argument('--xdk', help='the XDK 4361 installation, copied to .local/xdk the first time')
    parser.add_argument('--masm', help='ml.exe of MASM 6.15.8803, copied to .local/masm the first time')
    parser.add_argument('--target', choices=sorted(SYSROOTS), help='build for another system, with clang (on a Mac, the Mac itself unless told)')
    parser.add_argument('--cover', action='store_true', help='not for Windows: Jet2_cover, the game with line coverage for tools/tour.py (LLVM_PROFILE_FILE)')
    parser.add_argument('--state', action='store_true', help='not for Windows: Jet2_state, the game with its data apart from the host\'s, for host/rollback.cpp (JSRF_TEST_ROLLBACK)')
    parser.add_argument('--bounds', action='store_true', help='not for Windows: Jet2_bounds, the game saying each index past the end of a table, for tools/bounds.py')
    parser.add_argument('--exe', help='link the game to this name in the repository root (Jet2_music.exe) and build nothing else: a test build beside a Jet2.exe that is running')
    args = parser.parse_args()
    if MAC and not args.target:
        args.target = DARWIN
    global EXE, VARIANT, SHADOW
    OUT.mkdir(parents=True, exist_ok=True)
    if args.exe:
        EXE = args.exe
    if args.cover and args.bounds:
        sys.exit('--cover or --bounds, one at a time')
    if (args.cover or args.bounds) and not args.target:
        sys.exit('--cover and --bounds are clang\'s, for the other systems (on Windows host/cover.cpp measures Jet2.exe as it is)')
    VARIANT = '-cover' if args.cover else '-bounds' if args.bounds else '-state' if args.state else ''
    if args.bounds:
        SHADOW = BUILD / 'src-bounds'   # (its declarations are changed: size_externs)
    if args.xdk:
        setup_xdk(args.xdk)
    if args.masm:
        setup_masm(args.masm)
    if MAC:
        if args.target not in (DARWIN, ANDROID):
            sys.exit(f'On a Mac the builds are the ones for {DARWIN} and {ANDROID}')
        if not (XDK_INCLUDE / 'XTL.h').exists():
            sys.exit('The XDK 4361 is not set up: its include folder goes in .local/xdk/include')
        env = dict(os.environ)
    else:
        check_tools()
        env = msvc_env()
    BUILD.mkdir(exist_ok=True)
    (BUILD / 'errors.txt').unlink(missing_ok=True)
    overlaid = sync_shadow()
    if overlaid:
        print(f'{len(overlaid)} files of src/')
    if args.bounds:
        size_externs()
    if args.target:
        virtual_aliases()
    objs = compile_game(env, args.target)
    if args.target:
        return link_posix(env, args.target, objs)
    hosts = []
    headers = max([p.stat().st_mtime for p in HOST.glob('*.h')] + [(PORT / 'VERSION').stat().st_mtime])   # (the version is compiled in)
    host_includes = [f'/I{VULKAN_HEADERS}', f'/I{DXC / "inc"}', f'/I{DLSS / "include"}',
                     f'/DJET2_VERSION="{(PORT / "VERSION").read_text().strip()}"', *online_defines()]
    host_cl = ['cl', '/Zi', f'/Fd{OUT / "host.pdb"}']

    def host_unit(src):
        obj = OUT / (src.stem + '.obj')
        if not obj.exists() or obj.stat().st_mtime < max(src.stat().st_mtime, headers):
            common = [*host_cl, '/nologo', '/c', '/O2', '/MT', '/EHsc', '/W3', '/std:c++20',
                      '/DWIN32_LEAN_AND_MEAN', '/DNOMINMAX', '/D_CRT_SECURE_NO_WARNINGS', *host_includes]
            r = run(env, [*common, f'/Fo{obj}', str(src)])
            if r.returncode:
                obj.unlink(missing_ok=True)
                return src.name + ':\n' + '\n'.join(l for l in (r.stdout + r.stderr).splitlines() if ' warning ' not in l)[-6000:]
        return obj

    results = [host_unit(src) for src in sorted(HOST.glob('*.cpp'))]   # one at a time: they share one host.pdb
    failed = [r for r in results if isinstance(r, str)]
    if failed:
        print('\n'.join(failed))
        sys.exit(1)
    hosts += [str(r) for r in results]
    for src in sorted(HOST.glob('*.asm')):
        obj = OUT / (src.stem + '_asm.obj')
        r = run(env, ['ml64', '/nologo', '/c', '/Cx', f'/Fo{obj}', str(src)], cwd=OUT)
        if r.returncode:
            sys.exit(r.stdout[-3000:])
        hosts.append(str(obj))
    libs = ['libcmt.lib', 'libcpmt.lib', 'libvcruntime.lib', 'libucrt.lib', 'legacy_stdio_definitions.lib',
            'kernel32.lib', 'user32.lib', 'gdi32.lib', 'ole32.lib', 'winmm.lib', 'dxgi.lib',
            'ntdll.lib', 'xaudio2.lib', 'dbghelp.lib', 'advapi32.lib', 'windowscodecs.lib',
            'ws2_32.lib', 'bcrypt.lib', 'winhttp.lib', 'iphlpapi.lib', str(DLSS / 'lib/Windows_x86_64/x64/nvsdk_ngx_s.lib')]
    # The game has no console (/subsystem:windows):
    # its log is jsrf.log and redirected output.
    args = ['/nologo', '/machine:x64', '/subsystem:windows', '/entry:mainCRTStartup', '/incremental:no', '/force:multiple',
            '/largeaddressaware', '/highentropyva', '/dynamicbase', '/base:0x140000000', '/debug', *[f'/nodefaultlib:{n}' for n in ('libc.lib', 'libcp.lib', 'xapilib.lib', 'xboxkrnl.lib',
            'd3d8.lib', 'd3dx8.lib', 'dsound.lib', 'xgraphics.lib', 'xbdm.lib', 'uuid.lib', 'oldnames.lib')], '/ignore:4006,4088,4075,4099,4217,4286', '/nxcompat:no',
            f'/out:{PORT / EXE}', f'/pdb:{(PORT / EXE).with_suffix(".pdb")}', f'/map:{OUT / "jsrf.map"}', *hosts, *objs, *libs]

    def link(extra):
        rsp = OUT / 'link.rsp'
        rsp.write_text('\n'.join(subprocess.list2cmdline([a]) for a in args + extra))
        return run(env, ['link', '@' + str(rsp)], cwd=OUT)

    stubs_obj = OUT / 'autostubs.obj'

    def unresolved(r):
        missing = set()
        for line in r.stdout.splitlines():
            m = re.search(r'unresolved external symbol (?:"[^"]*" \((\S+?)\)|(\S+))(?: referenced|$)', line)
            if m:
                missing.add(m.group(1) or m.group(2))
        return missing

    args.append(str(commons_obj(env)))
    # the icon
    r = run(env, ['rc', '/nologo', f'/fo{OUT / "jet2.res"}', str(HOST / 'jet2.rc')])
    if r.returncode:
        sys.exit(r.stdout[-3000:])
    args.append(str(OUT / 'jet2.res'))
    # a first link writes the map the aliases are found in, whatever it misses
    r = link(['/force:unresolved'])
    missing = unresolved(r)
    alternates = x64_aliases(missing)
    if alternates:
        args.extend(f'/alternatename:{a}={b}' for a, b in alternates)
        r = link([])
        missing = unresolved(r)
    if missing:
        src = write_stubs(missing)
        a = run(env, ['ml64', '/nologo', '/c', '/Cx', f'/Fo{stubs_obj}', str(src)], cwd=OUT)
        if a.returncode:
            sys.exit(a.stdout[-3000:])
        r = link([str(stubs_obj)])
    (OUT / 'link.log').write_text(r.stdout)
    (OUT / 'stubbed.txt').write_text('\n'.join(sorted(missing)))
    if r.returncode:
        print('\n'.join(r.stdout.splitlines()[-40:]))
        sys.exit(1)
    print(f'linked, {len(missing)} stubbed')
    if EXE != 'Jet2.exe':
        return   # (no launcher, server or DLLs: the build's own)
    version = (PORT / 'VERSION').read_text().strip()
    numbers = (re.findall(r'\d+', version) + ['0', '0', '0'])[:3]
    r = run(env, ['rc', '/nologo', *[f'/dV{i + 1}={n}' for i, n in enumerate(numbers)], f'/dVS="{version}"',
                  f'/fo{BUILD / "launcher.res"}', str(PORT / 'launch/launcher.rc')])
    if r.returncode:
        sys.exit(r.stdout[-3000:])
    (BUILD / 'launcher').mkdir(exist_ok=True)   # (its objects: the launcher's own and monocypher's, for the Link page)
    r = run(env, ['cl', '/nologo', '/O2', '/MT', '/EHsc', '/W3', '/std:c++20', '/DUNICODE', f'/DJET2_VERSION="{version}"', *online_defines(), f'/Fo{BUILD / "launcher"}\\',
                  f'/Fe{PORT / "launcher.exe"}', str(PORT / 'launch/launcher.cpp'), str(HOST / 'monocypher.cpp'), str(BUILD / 'launcher.res'), '/link', '/subsystem:windows',
                  '/manifest:embed', 'user32.lib', 'gdi32.lib', 'wininet.lib'])
    if r.returncode:
        sys.exit(r.stdout[-3000:])
    # jet2-server.exe: the online world's server (server/server.cpp), here to test with (tools/nettest.py --roam); on
    # Linux, server/setup.sh builds it from the same files
    (BUILD / 'server').mkdir(exist_ok=True)
    r = run(env, ['cl', '/nologo', '/O2', '/MT', '/EHsc', '/W3', '/std:c++20', f'/Fo{BUILD / "server"}\\', f'/Fe{PORT / "jet2-server.exe"}',
                  str(PORT / 'server/server.cpp'), str(HOST / 'monocypher.cpp')])
    if r.returncode:
        sys.exit(r.stdout[-3000:])
    # Vulkan's runtime HLSL compiler (Microsoft's DXC, HLSL to SPIR-V), loaded beside Jet2.exe
    shutil.copy2(DXC / 'bin/x64/dxcompiler.dll', PORT / 'dxcompiler.dll')
    # DLAA's network (NVIDIA's DLSS), loaded beside Jet2.exe by the library linked into it
    shutil.copy2(DLSS / 'lib/Windows_x86_64/rel/nvngx_dlss.dll', PORT / 'nvngx_dlss.dll')


if __name__ == '__main__':
    main()
