"""Jet2 for Android: one app (arm64, Android 13 or newer, Vulkan 1.1) of the game and the launcher, made on a Mac.

  python3 tools/android.py                 dist/Jet2-vV-android.apk, for a release: it asks for the player's ISO
  python3 tools/android.py --install       and onto the device adb has

The same file is left as android.apk in the repository root, as it is in every desktop release (tools/package.py): the
launcher's Make Android App puts the player's unpacked game in a copy of it (launch/apk.h), on any system, with nothing
of the below.

It needs Google's SDK in ~/Library/Android/sdk (or ANDROID_HOME): an ndk, build-tools and a platform (sdkmanager
"ndk;29.0.14206865" "platforms;android-36" "build-tools;36.0.0"), and nothing else: the rest
(a JDK, cmake, ninja, the headers) is tools/fetch.py's.

The first time it fetches SDL3, DirectXShaderCompiler's source and libarchive and builds them in .local/android, the second with
the Mac's own build of it (its llvm-tblgen runs in the cross build). build.py --target makes the game and
the launcher, libraries here; android/ has the activities that load them, which are SDL's, and the manifest. No Gradle.
The key that signs the app is .local/android/jet2.keystore, made the first time: Android updates an installed app only
with one signed by the same key, so it is to be kept.
"""
import argparse
import os
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

PORT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PORT))
from build import ANDROID, ANDROID_SDK, ANDROID_WORK, NDK, OUT   # noqa: E402
import fetch   # noqa: E402  (tools/, which build.py puts in reach)
import sdl3   # noqa: E402


def run(*args, **kw):
    r = subprocess.run([str(a) for a in args], text=True, **kw)
    if r.returncode:
        sys.exit(f'{Path(str(args[0])).name} failed' + (':\n' + (r.stdout or '')[-4000:] + (r.stderr or '')[-4000:] if kw.get('capture_output') else ''))
    return r.stdout


def newest(folder):
    found = [p for p in folder.glob('*') if re.search(r'\d', p.name) and 'rc' not in p.name and 'beta' not in p.name]
    if not found:
        sys.exit(f'{folder} is empty: install it with sdkmanager (see tools/android.py)')
    return max(found, key=lambda p: [int(n) for n in re.findall(r'\d+', p.name)])


def libraries():
    """SDL3, the HLSL compiler and libarchive for Android."""
    sdl = ANDROID_WORK / 'sdl'
    if not sdl3.current(sdl):
        shutil.rmtree(sdl, ignore_errors=True)
        shutil.rmtree(ANDROID_WORK / 'sdl-build', ignore_errors=True)
        sdl3.source(ANDROID_WORK).rename(sdl)
        sdl3.done(sdl)
    cross = [f'-DCMAKE_TOOLCHAIN_FILE={NDK.parents[3] / "build/cmake/android.toolchain.cmake"}', '-DANDROID_ABI=arm64-v8a',
             '-DANDROID_PLATFORM=android-33']
    fetch.libarchive(cross)
    if not (ANDROID_WORK / 'sdl-build/libSDL3.so').exists():
        fetch.build(sdl, ANDROID_WORK / 'sdl-build', *cross, '-DSDL_SHARED=ON', '-DSDL_STATIC=OFF', '-DSDL_TESTS=OFF', '-DSDL_EXAMPLES=OFF')
    if not (ANDROID_WORK / 'dxc-build/lib/libdxcompiler.so').exists():
        tools = fetch.dxc().parents[1] / 'bin'
        fetch.build(fetch.DXC_SOURCE, ANDROID_WORK / 'dxc-build', *fetch.DXC_OPTIONS, *cross, '-DANDROID_STL=c++_static',
                    f'-DLLVM_TABLEGEN={tools / "llvm-tblgen"}', f'-DCLANG_TABLEGEN={tools / "clang-tblgen"}',
                    '-DLLVM_HOST_TRIPLE=aarch64-linux-android33', targets=('dxcompiler',))


def classes(work, tools, platform):
    """classes.dex of SDL's activity and the port's (android/java)."""
    java = work / 'java'
    shutil.rmtree(java, ignore_errors=True)
    shutil.copytree(ANDROID_WORK / 'sdl/android-project/app/src/main/java', java)
    shutil.copytree(PORT / 'android/java', java, dirs_exist_ok=True)
    # the game runs on SDL's thread, as it does on the first thread of a program: with a stack as large as one's
    activity = java / 'org/libsdl/app/SDLActivity.java'
    text = activity.read_text()
    old = 'new Thread(new SDLMain(), "SDLThread")'
    if text.count(old) != 1:
        sys.exit('SDLActivity.java does not start its thread as it did')
    activity.write_text(text.replace(old, 'new Thread(null, new SDLMain(), "SDLThread", 16 << 20)'))
    out = work / 'classes'
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir()
    run('javac', '-nowarn', '--release', '17', '-cp', platform / 'android.jar', '-d', out, *java.rglob('*.java'), capture_output=True)
    run(tools / 'd8', '--release', '--min-api', '33', '--lib', platform / 'android.jar', '--output', work, *out.rglob('*.class'), capture_output=True)
    return work / 'classes.dex'


def pack(hd):
    tools, platform = newest(ANDROID_SDK / 'build-tools'), newest(ANDROID_SDK / 'platforms')
    version = (PORT / 'VERSION').read_text().strip()
    numbers = ([int(n) for n in re.findall(r'\d+', version)] + [0, 0, 0])[:3]
    work = OUT / 'apk'
    work.mkdir(parents=True, exist_ok=True)
    run(tools / 'aapt2', 'compile', '--dir', PORT / 'android/res', '-o', work / 'res.zip')
    base = work / 'base.apk'
    run(tools / 'aapt2', 'link', '-o', base, '-I', platform / 'android.jar', '--manifest', PORT / 'android/AndroidManifest.xml',
        '--version-code', numbers[0] * 10000 + numbers[1] * 100 + numbers[2], '--version-name', version, work / 'res.zip')
    dex = classes(work, tools, platform)
    built = OUT / f'host-{ANDROID}'
    with zipfile.ZipFile(base, 'a', zipfile.ZIP_DEFLATED) as apk:
        apk.write(dex, 'classes.dex')
        for path in sorted(hd.glob('*.png')):
            apk.write(path, f'assets/hd/{path.name}', zipfile.ZIP_STORED)
        for lib in (built / 'libJet2.so', built / 'liblauncher.so', ANDROID_WORK / 'sdl-build/libSDL3.so', ANDROID_WORK / 'dxc-build/lib/libdxcompiler.so'):
            stripped = work / lib.name
            run(NDK / 'bin/llvm-strip', '--strip-unneeded', '-o', stripped, lib)
            apk.write(stripped, f'lib/arm64-v8a/{lib.name}', zipfile.ZIP_STORED)   # (mapped from the package, at a page's start: -P 16)
    key = ANDROID_WORK / 'jet2.keystore'
    if not key.exists():
        run('keytool', '-genkeypair', '-keystore', key, '-storepass', 'jet2jet2', '-alias', 'jet2', '-keyalg', 'RSA', '-keysize', '3072',
            '-validity', '20000', '-dname', 'CN=Jet2', capture_output=True)
    dist = PORT / 'dist'
    dist.mkdir(exist_ok=True)
    apk = dist / f'Jet2-v{version}-android.apk'
    run(tools / 'zipalign', '-f', '-P', '16', '4', base, apk)
    run(tools / 'apksigner', 'sign', '--ks', key, '--ks-pass', 'pass:jet2jet2', apk)
    (dist / (apk.name + '.idsig')).unlink(missing_ok=True)
    shutil.copy2(apk, PORT / 'android.apk')
    print(f'{apk} ({apk.stat().st_size / 1e6:.1f} MB)')
    return apk


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--hd', type=Path, default=PORT / 'hd', help='the hd folder of redrawn pictures')
    parser.add_argument('--install', action='store_true', help='install it on the device adb has')
    args = parser.parse_args()
    if not NDK:
        sys.exit('There is no NDK in the Android SDK (see tools/android.py)')
    if not (args.hd / '6fd1bba934f5c9ee_font0.png').exists():
        sys.exit(f'{args.hd} has no font pages: it is not the hd folder')
    os.environ['JAVA_HOME'] = str(fetch.jdk())
    os.environ['PATH'] = f'{fetch.jdk() / "bin"}:{os.environ["PATH"]}'
    libraries()
    run(sys.executable, PORT / 'build.py', '--target', ANDROID)
    apk = pack(args.hd)
    if args.install:
        adb = ANDROID_SDK / 'platform-tools/adb'
        run(adb, 'install', '-r', apk)


if __name__ == '__main__':
    main()
