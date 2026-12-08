"""The x86 build, jsrf_x86.exe: the game as Jet2 builds it, for the launcher's Classic mode (and for telling what the
x64 port changes from what does not). Jet2's game, MUSASHI and CRI are compiled by the XDK's VC7 and MASM 6.15 with
the flags Jet2 gives each unit, as the Xbox's executable was, with none of the x64 port's rewrites (x64/): its tree
in build/x86/src is Jet2's with the few of the port's own files of src/ that a PC needs (authentic()) laid over it,
and the port's hooks (x64/edits.py HOOKS); its rcpss and rsqrtss give the Pentium III's (piii()). The host
layer is host/ compiled for x86, with host/x86's assembly. build.py calls build() after the x64 build."""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

# The port's own files of src/ the Classic build takes: only what the game needs to run on a PC at all. The CRI
# library's locks (the Xbox had one core: on several, ADX froze the game), the blend curve's alignment (VC7 lost it
# and VS mode crashed) and the glue the host reads the game through. Everything else of src/ (the tick rates above
# 60 Hz, the settings added to the menus, music shuffle, widescreen's HUD text, the x64 translations of MUSASHI's
# assembly) is the port's, and here Jet2's own file is built instead.
def authentic(rel):
    return rel.startswith('CRI/') or rel in ('JSRF/Stage/FallingStageObjectsExec.cpp', 'JSRF/Event/HostGlue.cpp')
SOURCE_SUFFIXES = {'.c', '.cpp', '.h', '.hpp', '.inl'}


def msvc_env(vcvars):
    out = subprocess.run(f'"{vcvars}" x86 >nul && set', shell=True, capture_output=True, text=True, cwd='C:/').stdout
    env = dict(l.split('=', 1) for l in out.splitlines() if '=' in l)
    for name in ('LINK', 'CL'):
        env.pop(name, None)
    return env


def run(env, args, **kw):
    path = next(v for k, v in env.items() if k.upper() == 'PATH')
    exe = shutil.which(args[0], path=path)
    return subprocess.run([exe, *args[1:]], env=env, capture_output=True, text=True, errors='replace', **kw)


# rcpss and rsqrtss of Jet2's assembly: the Pentium III's estimates, which the CPU's own differ from on an AMD. Each is
# a call of host/x86/piii.asm (tools/piii_tables.py) with the source's dword on the stack above the destination,
# saved whole, whose low lane it writes; lea moves esp and keeps the flags, as the instruction does.
PIII_INSTRUCTION = re.compile(r'^([ \t]*)(rcpss|rsqrtss)[ \t]+(xmm[0-7])[ \t]*,[ \t]*([^;\r\n]*?)[ \t]*(\r?)$', re.M)
PIII_DECLARATIONS = 'extern "C" void __cdecl PiiiRcpInplace(void); extern "C" void __cdecl PiiiRsqrtInplace(void);   // host/x86/piii.asm\n'


def piii(rel, text):
    asm = rel.endswith('.asm')

    def call(m):
        pad, op, dest, src, cr = m.groups()
        name = ('_' if asm else '') + ('PiiiRcpInplace' if op == 'rcpss' else 'PiiiRsqrtInplace')
        if re.fullmatch(r'xmm[0-7]', src):
            store = [f'movss dword ptr [esp], {src}']
        else:
            # esp is 24 lower when the source is read (the 20 below and eax pushed)
            src = re.sub(r'\[esp(?:\s*\+\s*(\w+))?\]',
                         lambda e: f'[esp+{int(e.group(1) or "0", 0) + 24}]', src)
            store = ['push eax', f'mov eax, {src}', 'mov [esp+4], eax', 'pop eax']
        lines = ['lea esp, [esp-20]', f'movups [esp+4], {dest}', *store, f'call {name}', f'movups {dest}, [esp+4]',
                 'lea esp, [esp+20]']
        return f'{cr}\n'.join(f'{pad}{l}' for l in lines) + cr

    out, n = PIII_INSTRUCTION.subn(call, text)
    if not n:
        return text
    if asm:
        return re.sub(r'^([ \t]*\.xmm[ \t]*\r?\n)', r'\1\textern _PiiiRcpInplace:near\n\textern _PiiiRsqrtInplace:near\n',
                      out, count=1, flags=re.M)
    return PIII_DECLARATIONS + out


def hooks(port):
    scope = {}
    exec(compile((port / 'x64/edits.py').read_text(encoding='utf-8'), 'x64/edits.py', 'exec'), scope)
    return scope.get('HOOKS', {})


def sync_shadow(b, shadow):
    """build/x86/src: Jet2's src with the port's files over it and the hooks applied, written only where it changed."""
    jet2, overlay = b.JET2 / 'src', b.OVERLAY
    hook = hooks(b.PORT)
    wanted = set()
    for base in (jet2, overlay):
        for path in base.rglob('*'):
            if not path.is_file():
                continue
            rel = path.relative_to(base).as_posix()
            if base == jet2 and (overlay / rel).exists() and authentic(rel):
                continue
            if base == overlay and not authentic(rel):
                continue
            wanted.add(rel)
            data = path.read_bytes()
            if path.suffix in SOURCE_SUFFIXES and rel in hook and base == jet2:
                text = data.decode('latin-1')
                for old, new in hook[rel]:
                    if text.count(old) != 1:
                        sys.exit(f'x64/edits.py HOOKS: {rel} has {text.count(old)} of {old!r}, not one')
                    text = text.replace(old, new)
                data = text.encode('latin-1')
            if base == jet2 and path.suffix in ('.cpp', '.asm') and (b'rcpss' in data or b'rsqrtss' in data):
                data = piii(rel, data.decode('latin-1')).encode('latin-1')
            to = shadow / rel
            if to.exists() and to.read_bytes() == data:
                continue
            to.parent.mkdir(parents=True, exist_ok=True)
            to.write_bytes(data)
    for path in list(shadow.rglob('*')):
        if path.is_file() and path.relative_to(shadow).as_posix() not in wanted:
            path.unlink()


def compile_game(b, shadow, out):
    """Every game, MUSASHI and CRI unit, C and C++ by VC7 and assembly by MASM, with its own flags (as Jet2 and main's
    build.py build them). An object is kept while its unit, its includes and its flags are unchanged."""
    out.mkdir(parents=True, exist_ok=True)
    vc7_env = dict(os.environ, INCLUDE=str(b.XDK_INCLUDE), TMP=str(out), TEMP=str(out))
    for name in ('CL', '_CL_'):
        vc7_env.pop(name, None)
    compiler = json.loads((b.JET2 / 'config/project.json').read_text())['compiler']
    units = sorted(u for u in shadow.rglob('*') if u.suffix in ('.cpp', '.c', '.asm')
                   and u.relative_to(shadow).as_posix().startswith(b.UNITS))

    def closure(path, seen):
        if path in seen or not path.is_file():
            return seen
        seen.add(path)
        for name in b.INCLUDE.findall(path.read_text(encoding='utf-8', errors='replace')):
            closure((path.parent / name).resolve(), seen)
        return seen

    def build(unit):
        rel = unit.relative_to(shadow).as_posix()
        text = unit.read_text(encoding='utf-8', errors='replace')
        m = b.COMPILE_FLAGS.search('\n'.join(text.splitlines()[:20]))
        default = {'.cpp': compiler['flags_cpp'], '.c': compiler['flags_c'], '.asm': '/c /coff /Cx'}[unit.suffix]
        flags = (m.group(1) if m else default).split()
        # Jet2's game project packs its structures by 4 (flags_game), whatever the unit's own flags say
        if rel.startswith('JSRF/') and unit.suffix != '.asm':
            flags += compiler['flags_game'].split()
        files = {unit.resolve()} if unit.suffix == '.asm' else closure(unit.resolve(), set())
        digest = hashlib.sha256(json.dumps([str(b.ML if unit.suffix == '.asm' else b.VC7), *flags]).encode())
        for f in sorted(files):
            digest.update(str(f.relative_to(shadow.resolve())).encode())
            digest.update(f.read_bytes())
        obj = out / (rel.replace('/', '__') + '.obj')
        stamp = obj.with_suffix('.key')
        key = digest.hexdigest()
        if obj.exists() and stamp.exists() and stamp.read_text() == key:
            return obj, False
        if unit.suffix == '.asm':
            r = subprocess.run([str(b.ML), '/nologo', *flags, f'/Fo{obj}', str(unit)], cwd=unit.parent,
                               env=dict(os.environ, TMP=str(out), TEMP=str(out)), capture_output=True, text=True,
                               errors='replace')
        else:
            r = subprocess.run([str(b.VC7 / 'CL.Exe'), '/nologo', '/c', '/W3', '/wd4103', *flags, f'/Fo{obj}', str(unit)],
                               cwd=unit.parent, env=vc7_env, capture_output=True, text=True, errors='replace')
        if r.returncode:
            obj.unlink(missing_ok=True)
            return f'{rel}:\n{r.stdout[-3000:]}', False
        stamp.write_text(key)
        return obj, True

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        results = list(pool.map(build, units))
    failed = [r for r, _ in results if isinstance(r, str)]
    if failed:
        (out.parent / 'errors.txt').write_text('\n'.join(failed))
        sys.exit(f'x86: {len(failed)} of {len(units)} units failed: build/x86/errors.txt')
    print(f'x86: {len(units)} units, {sum(1 for _, c in results if c)} compiled')
    return [str(r) for r, _ in results]


def stub_args(name):
    """The bytes a stub pops: stdcall and fastcall names say it."""
    if name[0] in '_@':
        m = re.search(r'@(\d+)$', name)
        if m:
            n = int(m.group(1))
            return max(n - 8, 0) if name[0] == '@' else n
    return 0


def write_stubs(names, src):
    lines = ['.686', '.model flat', 'extern _HostStubCalled@4:near']
    data, code = [], []
    for i, n in enumerate(sorted(names)):
        raw = n.encode() + b'\0'
        for k in range(0, len(raw), 16):
            data.append((f's{i} ' if k == 0 else '    ') + 'db ' + ','.join(f'0{x:x}h' for x in raw[k:k + 16]))
        code += [f'public {n}', f'{n} label near', f' push offset s{i}', ' call _HostStubCalled@4', ' xor eax, eax',
                 f' ret {stub_args(n)}']
    src.write_text('\n'.join(lines + ['.data'] + data + ['.code'] + code + ['end']) + '\n')


def build(b):
    """b: the build module (its paths and the XDK's and MASM's places)."""
    root = b.BUILD / 'x86'
    shadow = root / 'src'
    shadow.mkdir(parents=True, exist_ok=True)
    env = msvc_env(b.VCVARS)
    sync_shadow(b, shadow)
    objs = compile_game(b, shadow, root / 'obj')
    hosts = []
    headers = max([p.stat().st_mtime for p in b.HOST.glob('*.h')] + [(b.PORT / 'VERSION').stat().st_mtime])   # (the version is compiled in)
    host_includes = [f'/I{b.VULKAN_HEADERS}', f'/I{b.DXC / "inc"}', f'/DJET2_VERSION="{(b.PORT / "VERSION").read_text().strip()}"', *b.online_defines()]
    for src in sorted(b.HOST.glob('*.cpp')):
        obj = root / (src.stem + '.obj')
        if not obj.exists() or obj.stat().st_mtime < max(src.stat().st_mtime, headers):
            r = run(env, ['cl', '/nologo', '/c', '/O2', '/MT', '/EHsc', '/W3', '/Zi', '/std:c++20', '/arch:SSE2',
                          '/DWIN32_LEAN_AND_MEAN', '/DNOMINMAX', '/D_CRT_SECURE_NO_WARNINGS', *host_includes, f'/Fo{obj}',
                          f'/Fd{root / "host.pdb"}', str(src)])
            if r.returncode:
                print(r.stdout[-4000:])
                obj.unlink(missing_ok=True)
                sys.exit('x86: the host failed')
        hosts.append(str(obj))
    for src in sorted((b.HOST / 'x86').glob('*.asm')):
        obj = root / (src.stem + '_asm.obj')
        r = run(env, ['ml', '/nologo', '/c', '/coff', '/Cx', f'/Fo{obj}', str(src)], cwd=root)
        if r.returncode:
            sys.exit(r.stdout[-3000:])
        hosts.append(str(obj))
    libs = ['libcmt.lib', 'libcpmt.lib', 'libvcruntime.lib', 'libucrt.lib', 'legacy_stdio_definitions.lib',
            'kernel32.lib', 'user32.lib', 'gdi32.lib', 'ole32.lib', 'winmm.lib', 'd3d11.lib', 'dxgi.lib',
            'd3dcompiler.lib', 'ntdll.lib', 'xaudio2.lib', 'dbghelp.lib', 'advapi32.lib', 'windowscodecs.lib',
            'ws2_32.lib', 'bcrypt.lib', 'winhttp.lib']   # host/net.cpp's (Classic has no multiplayer, but nothing of it is a stub)
    exe = b.PORT / 'jsrf_x86.exe'
    args = ['/nologo', '/machine:x86', '/subsystem:windows', '/entry:mainCRTStartup', '/safeseh:no', '/incremental:no',
            '/force:multiple', '/largeaddressaware', '/dynamicbase:no', '/debug',
            *[f'/nodefaultlib:{n}' for n in ('libc.lib', 'libcp.lib', 'xapilib.lib', 'xboxkrnl.lib', 'd3d8.lib',
                                              'd3dx8.lib', 'dsound.lib', 'xgraphics.lib', 'xbdm.lib', 'uuid.lib',
                                              'oldnames.lib')],
            '/ignore:4006,4088,4075,4099,4217,4286', '/nxcompat:no', f'/out:{exe}',
            f'/pdb:{b.PORT / "jsrf_x86.pdb"}', f'/map:{root / "jsrf.map"}', *hosts, *objs, *libs]

    def link(extra):
        rsp = root / 'link.rsp'
        rsp.write_text('\n'.join(subprocess.list2cmdline([a]) for a in args + extra))
        return run(env, ['link', '@' + str(rsp)], cwd=root)

    r = link([])
    missing = set()
    for line in r.stdout.splitlines():
        m = re.search(r'unresolved external symbol (?:"[^"]*" \((\S+?)\)|(\S+))(?: referenced|$)', line)
        if m:
            missing.add(m.group(1) or m.group(2))
    if missing:
        src = root / 'autostubs.asm'
        write_stubs(missing, src)
        stubs = root / 'autostubs.obj'
        a = run(env, ['ml', '/nologo', '/c', '/coff', '/Cx', f'/Fo{stubs}', str(src)], cwd=root)
        if a.returncode:
            sys.exit(a.stdout[-3000:])
        r = link([str(stubs)])
    (root / 'link.log').write_text(r.stdout)
    (root / 'stubbed.txt').write_text('\n'.join(sorted(missing)))
    if r.returncode:
        print('\n'.join(r.stdout.splitlines()[-40:]))
        sys.exit('x86: the link failed')
    print(f'x86: linked {exe.name}, {len(missing)} stubbed')
