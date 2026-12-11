"""SDL3 for the Linux release, made on Linux: .local/sdl3-linux/libSDL3.so.0, which tools/package.py puts in it.

  python3 tools/sdl3_linux.py

SDL's own release, of the version the build's sysroot has (Ubuntu's, whose headers the game is compiled with), built
as SDL builds it by default: X11, Wayland, PulseAudio, PipeWire, ALSA, libdecor, udev and the rest are each loaded when
the system has them, so the library links nothing but the C library and runs on any desktop and on SteamOS. Ubuntu's
own links them all outright. host/posix/glibc_compat.h goes in front of every unit, as in the game's, so it needs no
glibc newer than 2.38. Each of SDL's parts is built only if its headers are here; on Ubuntu or Debian:

  sudo apt install build-essential cmake ninja-build libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev \
    libxfixes-dev libxss-dev libxtst-dev libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev \
    libpulse-dev libasound2-dev libpipewire-0.3-dev libdrm-dev libgbm-dev libegl-dev libudev-dev libdbus-1-dev
"""
import hashlib
import shutil
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path

PORT = Path(__file__).resolve().parent.parent
VERSION = '3.4.2'   # Ubuntu's libsdl3 3.4.2+ds-1ubuntu1, the sysroot's
URL = f'https://github.com/libsdl-org/SDL/releases/download/release-{VERSION}/SDL3-{VERSION}.tar.gz'
WORK = PORT / 'build/sdl3-linux'
OUT = PORT / '.local/sdl3-linux'
# What SDL must have found, or the library would not work on some systems: SDL_build_config.h's defines of the
# parts of it loaded at run time (cmake leaves a part out without a word when its headers are missing)
WANTED = ['SDL_VIDEO_DRIVER_X11', 'SDL_VIDEO_DRIVER_X11_DYNAMIC', 'SDL_VIDEO_DRIVER_WAYLAND',
          'SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC', 'SDL_VIDEO_DRIVER_KMSDRM', 'SDL_VIDEO_VULKAN',
          'SDL_AUDIO_DRIVER_PIPEWIRE', 'SDL_AUDIO_DRIVER_PULSEAUDIO', 'SDL_AUDIO_DRIVER_ALSA', 'SDL_JOYSTICK_HIDAPI']


def run(*args, **kw):
    print('+', ' '.join(map(str, args)))
    subprocess.run(args, check=True, **kw)


def main():
    if not sys.platform.startswith('linux'):
        sys.exit('this builds the Linux SDL3: run it on Linux')
    for tool in ('cmake', 'ninja', 'cc'):
        if not shutil.which(tool):
            sys.exit(f'no {tool}: see this file\'s first lines for what to install')
    WORK.mkdir(parents=True, exist_ok=True)
    archive = WORK / f'SDL3-{VERSION}.tar.gz'
    if not archive.exists():
        print('downloading', URL)
        urllib.request.urlretrieve(URL, archive)
    print(f'{archive.name} sha256 {hashlib.sha256(archive.read_bytes()).hexdigest()}')
    source = WORK / f'SDL3-{VERSION}'
    if not source.exists():
        with tarfile.open(archive) as t:
            t.extractall(WORK, filter='data')
    build = WORK / 'build'
    shutil.rmtree(build, ignore_errors=True)
    compat = PORT / 'host/posix/glibc_compat.h'
    run('cmake', '-S', source, '-B', build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
        '-DSDL_SHARED=ON', '-DSDL_STATIC=OFF', '-DSDL_TESTS=OFF', '-DSDL_TEST_LIBRARY=OFF', '-DSDL_EXAMPLES=OFF',
        '-DSDL_INSTALL=OFF', '-DSDL_DEPS_SHARED=ON', f'-DCMAKE_C_FLAGS=-include {compat}',
        '-DCMAKE_SHARED_LINKER_FLAGS=-Wl,--as-needed')
    config = '\n'.join(f.read_text() for f in build.rglob('SDL_build_config.h'))
    missing = [w for w in WANTED if f'#define {w} ' not in config]
    if missing:
        sys.exit(f'SDL left out {", ".join(missing)}: their headers are missing (see this file\'s first lines)')
    run('cmake', '--build', build)
    library = build / 'libSDL3.so.0'
    OUT.mkdir(parents=True, exist_ok=True)
    shutil.copy2(library.resolve(), OUT / 'libSDL3.so.0')
    sys.path.insert(0, str(PORT / 'tools'))
    from package import elf_needs, SYSTEM_LIBRARIES, GLIBC_FLOOR
    needed, newest = elf_needs(OUT / 'libSDL3.so.0')
    extra = [n for n in needed if n not in SYSTEM_LIBRARIES]
    print(f'{OUT / "libSDL3.so.0"}: links {", ".join(needed)}; glibc {newest[0]}.{newest[1]}')
    if extra or newest > GLIBC_FLOOR:
        sys.exit(f'not portable: links {extra}, glibc {newest}')


if __name__ == '__main__':
    main()
