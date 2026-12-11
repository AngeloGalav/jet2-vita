"""A release of the game for one system, from what build.py made in the repository root, with every library it needs
in it: the player unpacks it, adds the disc image and plays, and installs nothing.

  python tools/package.py windows --hd PATH   dist/Jet2-vV-windows.zip: launcher.exe, jsrf.exe (the --wide build's
                                              jsrf_wide.exe, if there is one, else jsrf.exe), the DLLs
  python tools/package.py linux --hd PATH     dist/Jet2-vV-linux.tar.gz: Jet2 (the launcher), jsrf, libSDL3.so.0 and
                                              libdxcompiler.so beside it (jsrf and Jet2 look beside themselves first)
  python3 tools/package.py macos --hd PATH    dist/Jet2-vV-macos.zip: Jet2.app (the launcher), jsrf, and the
                                              libraries Homebrew gave the build (SDL3, libcrypto), libdxcompiler.dylib,
                                              their names made @rpath ones and every file signed again (ad hoc)

PATH is the hd folder of the game's redrawn pictures (the launcher's font among them). Each also has README.md and
an empty custom/music. The Windows and Linux ones are made on Windows (the Linux build is made there, by build.py
--target x86_64-linux-gnu), the macOS one on the Mac.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

PORT = Path(__file__).resolve().parent.parent
VERSION = (PORT / 'VERSION').read_text().strip()
DIST = PORT / 'dist'


def common(folder, hd):
    shutil.copytree(hd, folder / 'hd', dirs_exist_ok=True)
    (folder / 'custom/music').mkdir(parents=True, exist_ok=True)
    shutil.copy2(PORT / 'README.md', folder / 'README.md')


def fresh(name):
    folder = DIST / name
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    return folder


def windows(hd):
    name = f'Jet2-v{VERSION}-windows'
    folder = fresh(name)
    game = PORT / 'jsrf_wide.exe' if (PORT / 'jsrf_wide.exe').exists() else PORT / 'jsrf.exe'
    shutil.copy2(game, folder / 'jsrf.exe')
    shutil.copy2(PORT / 'launcher.exe', folder / 'launcher.exe')
    for dll in ('dxcompiler.dll', 'dxil.dll', 'nvngx_dlss.dll'):
        if (PORT / dll).exists():
            shutil.copy2(PORT / dll, folder / dll)
    common(folder, hd)
    out = DIST / f'{name}.zip'
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for f in sorted(folder.rglob('*')):
            z.write(f, f.relative_to(folder))
    return out


def linux(hd):
    name = f'Jet2-v{VERSION}-linux'
    folder = fresh(name) / 'Jet2'
    folder.mkdir()
    shutil.copy2(PORT / 'jsrf_wide', folder / 'jsrf')
    shutil.copy2(PORT / 'Jet2', folder / 'Jet2')
    shutil.copy2(PORT / 'libdxcompiler.so', folder / 'libdxcompiler.so')
    # SDL3 of the system the build is made with (Ubuntu's): every library it links SteamOS has too
    sdl = PORT / '.local/sysroot-linux-x64/usr/lib/x86_64-linux-gnu/libSDL3.so.0'
    shutil.copy2(sdl.resolve(), folder / 'libSDL3.so.0')
    common(folder, hd)
    out = DIST / f'{name}.tar.gz'

    def mode(info):
        # the programs runnable, whatever Windows' file system said of them
        info.mode = 0o755 if info.isdir() or info.name.split('/')[-1] in ('Jet2', 'jsrf') else 0o644
        info.uid = info.gid = 0
        info.uname = info.gname = ''
        return info
    with tarfile.open(out, 'w:gz') as t:
        t.add(folder, 'Jet2', filter=mode)
    return out


def run(*args):
    r = subprocess.run(args, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f'{" ".join(map(str, args))}:\n{r.stderr}')
    return r.stdout


def libraries(binary):
    """Homebrew's libraries a Mach-O file links: (the name it has of each, the file)"""
    found = []
    for line in run('otool', '-L', str(binary)).splitlines()[1:]:
        path = line.strip().split(' (')[0]
        if path.startswith('/opt/homebrew/'):
            found.append((path, Path(path).resolve()))
    return found


def macos(hd):
    name = f'Jet2-v{VERSION}-macos'
    folder = fresh(name) / 'Jet2'
    folder.mkdir()
    app = folder / 'Jet2.app/Contents'
    (app / 'MacOS').mkdir(parents=True)
    shutil.copy2(PORT / 'jsrf_wide', folder / 'jsrf')
    shutil.copy2(PORT / 'Jet2', app / 'MacOS/Jet2')
    shutil.copy2(PORT / 'libdxcompiler.dylib', folder / 'libdxcompiler.dylib')
    programs = [folder / 'jsrf', app / 'MacOS/Jet2']
    # every Homebrew library they link, and those those link, beside jsrf, each by its @rpath name
    todo, have = list(programs), {}
    while todo:
        binary = todo.pop()
        for path, real in libraries(binary):
            base = Path(path).name
            if base not in have:
                have[base] = folder / base
                shutil.copy2(real, have[base])
                os.chmod(have[base], 0o755)
                run('install_name_tool', '-id', f'@rpath/{base}', str(have[base]))
                todo.append(have[base])
            run('install_name_tool', '-change', path, f'@rpath/{base}', str(binary))
    for binary in [*programs, *have.values()]:
        rpaths = re.findall(r'cmd LC_RPATH\n\s+cmdsize \d+\n\s+path (\S+)', run('otool', '-l', str(binary)))
        for rpath in rpaths:
            if rpath.startswith('/opt/homebrew'):
                run('install_name_tool', '-delete_rpath', rpath, str(binary))
    # the launcher finds them three folders up, beside Jet2.app; jsrf and the libraries beside themselves
    launcher = app / 'MacOS/Jet2'
    if '@executable_path/../../..' not in run('otool', '-l', str(launcher)):
        run('install_name_tool', '-add_rpath', '@executable_path/../../..', str(launcher))
    for lib in have.values():
        if '@loader_path' not in run('otool', '-l', str(lib)):
            run('install_name_tool', '-add_rpath', '@loader_path', str(lib))
    (app / 'Info.plist').write_text(f'''<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleExecutable</key><string>Jet2</string>
	<key>CFBundleIdentifier</key><string>io.github.2jet2set.jet2</string>
	<key>CFBundleName</key><string>Jet2</string>
	<key>CFBundleDisplayName</key><string>Jet2</string>
	<key>CFBundlePackageType</key><string>APPL</string>
	<key>CFBundleShortVersionString</key><string>{re.match(r"[\d.]+", VERSION).group(0)}</string>
	<key>CFBundleVersion</key><string>{VERSION}</string>
	<key>LSMinimumSystemVersion</key><string>27.0</string>
	<key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
''')
    common(folder, hd)
    for binary in [*have.values(), folder / 'libdxcompiler.dylib', *programs]:
        run('codesign', '--force', '--sign', '-', str(binary))
    run('codesign', '--force', '--sign', '-', str(folder / 'Jet2.app'))
    out = DIST / f'{name}.zip'
    out.unlink(missing_ok=True)
    run('ditto', '-c', '-k', '--keepParent', str(folder), str(out))
    return out


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    parser.add_argument('system', choices=('windows', 'linux', 'macos'))
    parser.add_argument('--hd', required=True, type=Path, help='the hd folder of redrawn pictures')
    args = parser.parse_args()
    if not (args.hd / '6fd1bba934f5c9ee_font0.png').exists():
        sys.exit(f'{args.hd} has no font pages: it is not the hd folder')
    print(globals()[args.system](args.hd))
