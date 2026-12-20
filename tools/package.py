"""A release of the game for one system, from what build.py made in the repository root, with every library it needs
in it: the player unpacks it, adds the disc image and plays, and installs nothing.

  python tools/package.py windows --hd PATH   dist/Jet2-vV-windows.zip: launcher.exe, Jet2.exe (the game), the DLLs
  python tools/package.py linux --hd PATH     dist/Jet2-vV-linux.tar.gz: launcher, Jet2 (the game), libSDL3.so.0 and
                                              libdxcompiler.so beside it (both look beside themselves first),
                                              SDL3 the portable one tools/sdl3_linux.py builds; refused unless every
                                              file runs on glibc 2.38 and links only what every system has
  python3 tools/package.py macos --hd PATH    dist/Jet2-vV-macos.tar.gz: Jet2.app (the launcher, the game), SDL3 and
                                              libdxcompiler.dylib, their names made @rpath ones and every file
                                              signed again (ad hoc); refused unless every file runs on tools/fetch.py's
                                              DEPLOYMENT of macOS

PATH is the hd folder of the game's redrawn pictures (the launcher's font among them). Each also has README.md and
an empty mods/music. The Windows and Linux ones are made on Windows (the Linux build is made there, by build.py
--target x86_64-linux-gnu), the macOS one on the Mac.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fetch   # noqa: E402
import sdl3   # noqa: E402

PORT = Path(__file__).resolve().parent.parent
VERSION = (PORT / 'VERSION').read_text().strip()
DIST = PORT / 'dist'


def common(folder, hd):
    shutil.copytree(hd, folder / 'hd', dirs_exist_ok=True)
    (folder / 'mods/music').mkdir(parents=True, exist_ok=True)
    shutil.copy2(PORT / 'README.md', folder / 'README.md')
    # the Android app, for the launcher to put the player's game in (made on the Mac by tools/android.py)
    app = DIST / f'Jet2-v{VERSION}-android.apk'
    if not app.exists():
        sys.exit(f'no {app.relative_to(PORT)}: make it on the Mac with tools/android.py, and copy it here')
    shutil.copy2(app, folder / 'android.apk')


def fresh(name):
    folder = DIST / name
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    return folder


def windows(hd):
    name = f'Jet2-v{VERSION}-windows'
    folder = fresh(name)
    shutil.copy2(PORT / 'Jet2.exe', folder / 'Jet2.exe')
    shutil.copy2(PORT / 'launcher.exe', folder / 'launcher.exe')
    shutil.copy2(PORT / 'SDL3.dll', folder / 'SDL3.dll')
    for dll in ('dxcompiler.dll', 'dxil.dll'):
        if (PORT / dll).exists():
            shutil.copy2(PORT / dll, folder / dll)
    common(folder, hd)
    out = DIST / f'{name}.zip'
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for f in sorted(folder.rglob('*')):
            z.write(f, f.relative_to(folder))
    # the link's map of this Jet2.exe, kept beside the release (not in it): a crash log of this version has its
    # frames, and its blocks' makers, as offsets into the program, and tools/symbolize.py names them from the map
    maps = sorted(PORT.glob('build/**/jsrf.map'), key=lambda m: abs(m.stat().st_mtime - (PORT / 'Jet2.exe').stat().st_mtime))
    if maps:
        shutil.copy2(maps[0], DIST / f'{name}.map')
    return out


def linux(hd):
    name = f'Jet2-v{VERSION}-linux'
    folder = fresh(name) / 'Jet2'
    folder.mkdir()
    shutil.copy2(PORT / 'Jet2', folder / 'Jet2')
    shutil.copy2(PORT / 'launcher', folder / 'launcher')
    shutil.copy2(PORT / 'libdxcompiler.so', folder / 'libdxcompiler.so')
    # SDL3 as SDL builds it by default (tools/sdl3_linux.py), not Ubuntu's: Ubuntu's links X11, Wayland, PulseAudio,
    # ALSA, libdecor and a dozen more outright, and will not load where any one is missing (libXss on a stock Ubuntu
    # desktop); SDL's own loads each of them when it is there, and links nothing but the C library
    sdl = PORT / '.local/sdl3-linux/libSDL3.so.0'
    if not sdl.exists() or not sdl3.current(sdl.parent):
        sys.exit(f'no {sdl.relative_to(PORT)} of SDL {sdl3.VERSION}: build it on Linux with tools/sdl3_linux.py')
    shutil.copy2(sdl.resolve(), folder / 'libSDL3.so.0')
    portable(folder)
    common(folder, hd)
    out = DIST / f'{name}.tar.gz'

    def mode(info):
        # the programs runnable, whatever Windows' file system said of them
        info.mode = 0o755 if info.isdir() or info.name.split('/')[-1] in ('Jet2', 'launcher') else 0o644
        info.uid = info.gid = 0
        info.uname = info.gname = ''
        return info
    with tarfile.open(out, 'w:gz') as t:
        t.add(folder, 'Jet2', filter=mode)
    return out


# What a Linux release may link outside its own folder: the C library, and what every desktop and SteamOS has
# (libstdc++ and zlib for libdxcompiler.so, the Vulkan loader with the GPU's driver)
SYSTEM_LIBRARIES = {'libc.so.6', 'libm.so.6', 'libdl.so.2', 'libpthread.so.0', 'librt.so.1', 'ld-linux-x86-64.so.2',
                    'libgcc_s.so.1', 'libstdc++.so.6', 'libz.so.1', 'libvulkan.so.1'}
GLIBC_FLOOR = (2, 38)   # Ubuntu 24.04, Debian 13, Fedora 39, SteamOS: build.py's host/posix/glibc_compat.h keeps to it


def elf_needs(path):
    """A 64-bit ELF file's DT_NEEDED libraries and the newest GLIBC_ version it asks for; None if not ELF."""
    data = path.read_bytes()
    if data[:4] != b'\x7fELF' or data[4] != 2:
        return None
    shoff, = struct.unpack_from('<Q', data, 0x28)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', data, 0x3A)
    sections = [struct.unpack_from('<IIQQQQIIQQ', data, shoff + i * shentsize) for i in range(shnum)]
    needed, newest = [], (0, 0)
    for name, kind, _, _, offset, size, link, info, _, entsize in sections:
        strings = sections[link][4]

        def text(o):
            return data[strings + o:data.index(b'\0', strings + o)].decode()
        if kind == 6:   # SHT_DYNAMIC
            for i in range(0, size, 16):
                tag, value = struct.unpack_from('<qQ', data, offset + i)
                if tag == 0:
                    break
                if tag == 1:   # DT_NEEDED
                    needed.append(text(value))
        elif kind == 0x6ffffffe:   # SHT_GNU_verneed: the versions asked of each library
            o = offset
            for _ in range(info):
                _, count, _, aux, nxt = struct.unpack_from('<HHIII', data, o)
                a = o + aux
                for _ in range(count):
                    _, _, _, vname, anext = struct.unpack_from('<IHHII', data, a)
                    m = re.fullmatch(r'GLIBC_(\d+)\.(\d+)(?:\.\d+)?', text(vname))
                    if m:
                        newest = max(newest, (int(m[1]), int(m[2])))
                    a += anext
                o += nxt
    return needed, newest


def portable(folder):
    """Refuses a Linux release that would not start everywhere: one linking a library that is neither in it nor on
    every system (SYSTEM_LIBRARIES), or asking for a glibc newer than GLIBC_FLOOR."""
    own = {f.name for f in folder.iterdir()}
    wrong = []
    for f in sorted(folder.iterdir()):
        found = f.is_file() and elf_needs(f)
        if not found:
            continue
        needed, newest = found
        missing = [n for n in needed if n not in SYSTEM_LIBRARIES and n not in own]
        if missing:
            wrong.append(f'{f.name} links {", ".join(missing)}, which is neither in the release nor on every system')
        if newest > GLIBC_FLOOR:
            wrong.append(f'{f.name} needs glibc {newest[0]}.{newest[1]}, past {GLIBC_FLOOR[0]}.{GLIBC_FLOOR[1]} '
                         '(host/posix/glibc_compat.h names the old versions of what glibc versions anew)')
    if wrong:
        sys.exit('not portable:\n  ' + '\n  '.join(wrong))


def run(*args):
    r = subprocess.run(args, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f'{" ".join(map(str, args))}:\n{r.stderr}')
    return r.stdout


def libraries(binary):
    """The libraries a Mach-O file links that are not macOS's: (the name it has of each, the file)"""
    found = []
    for line in run('otool', '-L', str(binary)).splitlines()[1:]:
        path = line.strip().split(' (')[0]
        if not path.startswith(('/usr/lib/', '/System/', '@')):
            found.append((path, Path(path).resolve()))
    return found


def made_for(binary):
    """The oldest macOS a Mach-O file says it runs on."""
    return tuple(int(n) for n in re.search(r'minos (\d+)\.(\d+)', run('vtool', '-show-build', str(binary))).groups())


def macos(hd):
    name = f'Jet2-v{VERSION}-macos'
    folder = fresh(name) / 'Jet2'
    folder.mkdir()
    # Jet2.app holds the programs and their libraries (its own is the launcher, which starts the game beside it); the
    # disc's files, the settings and the saves are beside Jet2.app (host/posix/kernel.cpp's GetModuleFileName)
    app = folder / 'Jet2.app/Contents'
    mac = app / 'MacOS'
    mac.mkdir(parents=True)
    shutil.copy2(PORT / 'Jet2', mac / 'Jet2')
    shutil.copy2(PORT / 'launcher', mac / 'launcher')
    shutil.copy2(PORT / 'libdxcompiler.dylib', mac / 'libdxcompiler.dylib')
    programs = [mac / 'Jet2', mac / 'launcher']
    # every library they link that is not macOS's, and those those link, beside Jet2, each by its @rpath name
    todo, have = list(programs), {}
    while todo:
        binary = todo.pop()
        for path, real in libraries(binary):
            base = Path(path).name
            if base not in have:
                have[base] = mac / base
                shutil.copy2(real, have[base])
                os.chmod(have[base], 0o755)
                run('install_name_tool', '-id', f'@rpath/{base}', str(have[base]))
                todo.append(have[base])
            run('install_name_tool', '-change', path, f'@rpath/{base}', str(binary))
    floor = tuple(int(n) for n in fetch.DEPLOYMENT.split('.'))
    newer = [f'{b.name} (macOS {".".join(map(str, made_for(b)))})' for b in [*programs, *have.values(), mac / 'libdxcompiler.dylib'] if made_for(b) > floor]
    if newer:
        sys.exit(f'not for macOS {fetch.DEPLOYMENT}: ' + ', '.join(newer))
    # each finds them beside itself
    for program in programs:
        if 'path @executable_path ' not in run('otool', '-l', str(program)):
            run('install_name_tool', '-add_rpath', '@executable_path', str(program))
    for lib in have.values():
        if '@loader_path' not in run('otool', '-l', str(lib)):
            run('install_name_tool', '-add_rpath', '@loader_path', str(lib))
    (app / 'Resources').mkdir()
    shutil.copy2(PORT / 'art/jet2.icns', app / 'Resources/jet2.icns')
    number = re.match(r'[\d.]+', VERSION).group(0)
    (app / 'Info.plist').write_text(f'''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleExecutable</key><string>launcher</string>
	<key>CFBundleIconFile</key><string>jet2</string>
	<key>CFBundleIdentifier</key><string>io.github.2jet2set.jet2</string>
	<key>CFBundleName</key><string>Jet2</string>
	<key>CFBundleDisplayName</key><string>Jet2</string>
	<key>CFBundlePackageType</key><string>APPL</string>
	<key>CFBundleShortVersionString</key><string>{number}</string>
	<key>CFBundleVersion</key><string>{VERSION}</string>
	<key>LSMinimumSystemVersion</key><string>{fetch.DEPLOYMENT}</string>
	<key>LSApplicationCategoryType</key><string>public.app-category.action-games</string>
	<key>LSSupportsGameMode</key><true/>
	<key>GCSupportsGameMode</key><true/>
	<key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
''')
    common(folder, hd)
    for binary in [*have.values(), mac / 'libdxcompiler.dylib', *programs]:
        run('codesign', '--force', '--sign', '-', str(binary))
    run('codesign', '--force', '--sign', '-', str(folder / 'Jet2.app'))
    # (not a zip: the Windows launcher updates itself from the first .zip of the latest release, which is Windows' alone)
    out = DIST / f'{name}.tar.gz'
    out.unlink(missing_ok=True)
    run('tar', '-czf', str(out), '-C', str(folder.parent), folder.name)
    return out


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('system', choices=('windows', 'linux', 'macos'))
    parser.add_argument('--hd', required=True, type=Path, help='the hd folder of redrawn pictures')
    args = parser.parse_args()
    if not (args.hd / '6fd1bba934f5c9ee_font0.png').exists():
        sys.exit(f'{args.hd} has no font pages: it is not the hd folder')
    print(globals()[args.system](args.hd))
