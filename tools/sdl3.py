"""SDL3, the one version of it every system's Jet2 has, fetched from SDL's own release the first time a build wants it.

Windows has SDL's own build of it (.local/sdl3-windows), macOS one made here (.local/sdl3-macos), Android one
tools/android.py makes, and Linux one tools/sdl3_linux.py makes on Linux. A release has it beside the programs.
To move to another version: VERSION and the two archives' SHA-256, which GitHub's page of the release says.
"""
import shutil
import subprocess
import zipfile
from pathlib import Path

import fetch

PORT = Path(__file__).resolve().parent.parent
VERSION = '3.4.22'
SOURCE_SHA256 = '60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427'
WINDOWS_SHA256 = '8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b'
WINDOWS = PORT / '.local/sdl3-windows'
MACOS = PORT / '.local/sdl3-macos'


def archive(name, digest):
    """One of the release's files, in build/sdl3, checked."""
    return fetch.archive(f'https://github.com/libsdl-org/SDL/releases/download/release-{VERSION}/{name}', digest, PORT / 'build/sdl3')


def source(folder):
    """SDL's source, unpacked in a folder: the folder it is then in."""
    to = folder / f'SDL3-{VERSION}'
    if not to.exists():
        folder.mkdir(parents=True, exist_ok=True)
        fetch.unpack(archive(f'SDL3-{VERSION}.tar.gz', SOURCE_SHA256), folder, strip=0)
    return to


def current(folder):
    return fetch.current(folder, VERSION)


def done(folder):
    (folder / 'version').write_text(VERSION + '\n')


def windows():
    """SDL's own build for Visual C++: include, SDL3.dll and its SDL3.lib."""
    if not current(WINDOWS):
        shutil.rmtree(WINDOWS, ignore_errors=True)
        WINDOWS.mkdir(parents=True)
        top = f'SDL3-{VERSION}/'
        with zipfile.ZipFile(archive(f'SDL3-devel-{VERSION}-VC.zip', WINDOWS_SHA256)) as z:
            for name in z.namelist():
                part = name[len(top):]
                if name.endswith('/') or not (part.startswith('include/') or part in ('lib/x64/SDL3.dll', 'lib/x64/SDL3.lib')):
                    continue
                to = WINDOWS / (part if part.startswith('include/') else Path(part).name)
                to.parent.mkdir(parents=True, exist_ok=True)
                to.write_bytes(z.read(name))
        done(WINDOWS)
    return WINDOWS


def macos():
    """Made here from SDL's source: include and libSDL3.0.dylib, which is named by where it is until a release has it."""
    def make(folder):
        work = PORT / 'build/sdl3'
        tree, build = source(work), work / f'macos-{VERSION}'
        fetch.build(tree, build, *fetch.for_mac(), '-DSDL_SHARED=ON', '-DSDL_STATIC=OFF', '-DSDL_TESTS=OFF', '-DSDL_TEST_LIBRARY=OFF',
                    '-DSDL_EXAMPLES=OFF', '-DSDL_INSTALL=OFF')
        shutil.copytree(tree / 'include', folder / 'include')
        library = folder / 'libSDL3.0.dylib'
        shutil.copy2((build / 'libSDL3.0.dylib').resolve(), library)
        (folder / 'libSDL3.dylib').symlink_to(library.name)
        subprocess.run(['install_name_tool', '-id', str(library), str(library)], check=True, capture_output=True)
        subprocess.run(['codesign', '--force', '--sign', '-', str(library)], check=True, capture_output=True)
    return fetch.kept(MACOS, f'{VERSION} {fetch.DEPLOYMENT}', make)
