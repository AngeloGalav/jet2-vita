"""What a build on a Mac is made with beyond Xcode, each thing from its own project, at one version, in .local.

A build fetches what it finds missing here, the first time, and nothing is installed on the Mac: no package manager's
libraries are used, as those are made for the macOS of the Mac they are on, and a release's are for DEPLOYMENT and
newer. The programs are their projects' own builds; the libraries are made here from source.

  llvm()           .local/llvm          clang, lld and LLVM's tools, which compile and link the game
  cmake(), ninja() .local/cmake, ninja  for the libraries below, and SDL3 (tools/sdl3.py)
  jdk()            .local/jdk           for Android's app (tools/android.py)
  headers()        .local/headers       sse2neon's and Vulkan's
  spirv_cross()    .local/spirv-cross   the static libraries gpu_metal.mm makes Metal's shaders with
  dxc()            .local/dxc-src       libdxcompiler.dylib, in build/lib; Android's is made of the same source
  libarchive()     .local/android/archive   unpacks .zip, .7z and .rar mods in Android's launcher

To move one to another version: its version and SHA-256 here (a commit, for what is fetched with git).
"""
import hashlib
import os
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

PORT = Path(__file__).resolve().parent.parent
LOCAL = PORT / '.local'
WORK = PORT / 'build/fetch'
# The oldest macOS the game runs on: Metal 4 (host/gpu_metal.mm) came with it. Everything in a release is made for it
# (tools/package.py checks).
DEPLOYMENT = '26.0'

LLVM = '23.1.5'
LLVM_SHA256 = 'aba592b4a15e8f90c634c5367b51ec8418b8bcd2829865db331a17dc9418dcff'
CMAKE = '4.5.2'
CMAKE_SHA256 = '55d0cc30ab949dfa074a84cce5b90b45554ed035e032cd6470bc8dae09e86778'
NINJA = '1.13.2'
NINJA_SHA256 = 'c99048673aa765960a99cf10c6ddb9f1fad506099ff0a0e137ad8960a88f321b'
JDK = '25.0.5.1+2'
JDK_SHA256 = '248353ea41be39d5d2c1c67c7ce0ae4d1668966aacd0c5308464bc1be42f677b'
SSE2NEON = ('https://github.com/DLTcollab/sse2neon', '92f6de174717aef09033ad21568d5bb9e5470404')   # 1.9.1
VULKAN_HEADERS = ('https://github.com/KhronosGroup/Vulkan-Headers', '6802bb4733b63ed5efd3adb308a6c885ef180ea1')   # 1.4.363
SPIRV_CROSS = ('https://github.com/KhronosGroup/SPIRV-Cross', 'f11ba9f0b21ba8fc15153d50a2a1ae31ab1cf8f7')   # 1.4.363
DXC = ('https://github.com/microsoft/DirectXShaderCompiler', 'b106a961d09221b3c5bdb37be45b679257da08b8')
LIBARCHIVE = '3.8.11'
LIBARCHIVE_SHA256 = 'a3dc0872b1b39da34dc18ef1b944f0f11ffd37425d70ae04be679279f1cf43d2'
XZ = '5.8.5'
XZ_SHA256 = '753b33d20371fc0765e202763ef7771000b255fcb0b73951cf8c2baa86be47d2'
DXC_SOURCE = LOCAL / 'dxc-src'
HEADERS = LOCAL / 'headers/include'


def run(*args):
    # (the system's own programs alone: cmake takes what it finds on the PATH)
    env = {**os.environ, 'PATH': '/usr/bin:/bin:/usr/sbin:/sbin'}
    r = subprocess.run([str(a) for a in args], capture_output=True, text=True, errors='replace', env=env)
    if r.returncode:
        sys.exit(f'{" ".join(str(a) for a in args[:4])} failed:\n' + (r.stdout + r.stderr)[-4000:])
    return r.stdout


def archive(url, digest, folder=WORK):
    """A file of a project's release, in build/fetch, checked."""
    path = folder / url.rsplit('/', 1)[1]
    if not path.exists():
        folder.mkdir(parents=True, exist_ok=True)
        print('downloading', url, flush=True)
        partial = path.with_name(path.name + '.partial')
        urllib.request.urlretrieve(url, partial)
        partial.replace(path)
    sha = hashlib.sha256()
    with open(path, 'rb') as f:
        while block := f.read(1 << 22):
            sha.update(block)
    if sha.hexdigest() != digest:
        sys.exit(f'{path} is not the file it should be (its SHA-256 differs): delete it, and look at where its version is set')
    return path


def current(folder, version):
    """Whether a folder has this version (its file "version", written when all of it was there)."""
    stamp = folder / 'version'
    return stamp.exists() and stamp.read_text().strip() == version


def kept(folder, version, make):
    """The folder, made again by make(folder) when it is not of this version."""
    if not current(folder, version):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        make(folder)
        (folder / 'version').write_text(version + '\n')
    return folder


def unpack(path, folder, *members, strip=1):
    run('tar', '-xf', path, '-C', folder, '--strip-components', strip, *members)


def checkout(source, folder):
    """A project's source at a commit, its submodules with it."""
    url, commit = source
    run('git', 'init', '-q', folder)
    run('git', '-C', folder, 'fetch', '-q', '--depth', '1', url, commit)
    run('git', '-C', folder, 'checkout', '-q', '--detach', commit)
    run('git', '-C', folder, 'submodule', 'update', '-q', '--init', '--recursive', '--depth', '1')


def llvm():
    def make(folder):
        top = f'LLVM-{LLVM}-macOS-ARM64'
        # (what the build runs, of some 10 GB. Not its libc++ headers: the SDK's say which macOS has what)
        programs = ['clang', 'clang++', f'clang-{LLVM.split(".")[0]}', 'lld', 'ld64.lld', 'ld.lld', 'llvm-objcopy', 'llvm-nm', 'llvm-cxxfilt',
                    'llvm-undname', 'llvm-profdata', 'llvm-cov']
        path = archive(f'https://github.com/llvm/llvm-project/releases/download/llvmorg-{LLVM}/{top}.tar.xz', LLVM_SHA256)
        unpack(path, folder, *[f'{top}/bin/{p}' for p in programs], f'{top}/lib/clang')
        path.unlink()   # (1.5 GB)
    return kept(LOCAL / 'llvm', LLVM, make)


def cmake():
    def make(folder):
        unpack(archive(f'https://github.com/Kitware/CMake/releases/download/v{CMAKE}/cmake-{CMAKE}-macos-universal.tar.gz', CMAKE_SHA256), folder)
    return kept(LOCAL / 'cmake', CMAKE, make) / 'CMake.app/Contents/bin/cmake'


def ninja():
    def make(folder):
        with zipfile.ZipFile(archive(f'https://github.com/ninja-build/ninja/releases/download/v{NINJA}/ninja-mac.zip', NINJA_SHA256)) as z:
            z.extract('ninja', folder)
        (folder / 'ninja').chmod(0o755)
    return kept(LOCAL / 'ninja', NINJA, make) / 'ninja'


def jdk():
    """JAVA_HOME."""
    def make(folder):
        name = f'OpenJDK{JDK.split(".")[0]}U-jdk_aarch64_mac_hotspot_{JDK.replace("+", "_")}.tar.gz'
        unpack(archive(f'https://github.com/adoptium/temurin{JDK.split(".")[0]}-binaries/releases/download/jdk-{JDK.replace("+", "%2B")}/{name}', JDK_SHA256), folder)
    return kept(LOCAL / 'jdk', JDK, make) / 'Contents/Home'


def build(source, folder, *options, targets=()):
    """A project's cmake build, for release."""
    run(cmake(), '-S', source, '-B', folder, '-G', 'Ninja', f'-DCMAKE_MAKE_PROGRAM={ninja()}', '-DCMAKE_BUILD_TYPE=Release', *options)
    run(ninja(), '-C', folder, *targets)


def for_mac():
    """cmake's words for a library of the Mac release: made of Xcode's alone, where cmake would look in a package manager's folders too."""
    return [f'-DCMAKE_OSX_DEPLOYMENT_TARGET={DEPLOYMENT}', '-DCMAKE_OSX_ARCHITECTURES=arm64', '-DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew;/usr/local']


def headers():
    def make(folder):
        include = folder / 'include'   # (beside the file "version", which is a header's name too)
        include.mkdir()
        work = WORK / 'headers'
        shutil.rmtree(work, ignore_errors=True)
        checkout(SSE2NEON, work / 'sse2neon')
        checkout(VULKAN_HEADERS, work / 'vulkan')
        shutil.copy2(work / 'sse2neon/sse2neon.h', include)
        for name in ('vulkan', 'vk_video'):
            shutil.copytree(work / 'vulkan/include' / name, include / name)
    return kept(LOCAL / 'headers', f'{SSE2NEON[1]} {VULKAN_HEADERS[1]}', make)


def spirv_cross():
    def make(folder):
        work = WORK / 'spirv-cross'
        shutil.rmtree(work, ignore_errors=True)
        checkout(SPIRV_CROSS, work)
        build(work, work / 'build', *for_mac(), f'-DCMAKE_INSTALL_PREFIX={folder}', '-DSPIRV_CROSS_CLI=OFF', '-DSPIRV_CROSS_ENABLE_TESTS=OFF',
              '-DSPIRV_CROSS_SHARED=OFF', targets=('install',))
    return kept(LOCAL / 'spirv-cross', f'{SPIRV_CROSS[1]} {DEPLOYMENT}', make)


def libarchive(cross):
    """libarchive and the liblzma it reads .7z with, static, by cmake's words for the system."""
    def make(folder):
        work = WORK / 'libarchive'
        shutil.rmtree(work, ignore_errors=True)
        for name, url, digest in (('xz', f'https://github.com/tukaani-project/xz/releases/download/v{XZ}/xz-{XZ}.tar.xz', XZ_SHA256),
                                  ('libarchive', f'https://github.com/libarchive/libarchive/releases/download/v{LIBARCHIVE}/libarchive-{LIBARCHIVE}.tar.xz', LIBARCHIVE_SHA256)):
            (work / name).mkdir(parents=True)
            unpack(archive(url, digest), work / name)
        static = [*cross, '-DBUILD_SHARED_LIBS=OFF', f'-DCMAKE_INSTALL_PREFIX={folder}']
        build(work / 'xz', work / 'xz-build', *static, '-DBUILD_TESTING=OFF', '-DXZ_NLS=OFF', targets=('install',))
        off = ('TEST', 'TAR', 'CPIO', 'CAT', 'UNZIP', 'OPENSSL', 'MBEDTLS', 'NETTLE', 'LIBB2', 'LZ4', 'LZO', 'ZSTD', 'BZip2', 'LIBXML2', 'EXPAT',
               'PCREPOSIX', 'PCRE2POSIX', 'ICONV', 'ACL', 'XATTR', 'WERROR')
        build(work / 'libarchive', work / 'libarchive-build', *static, *[f'-DENABLE_{name}=OFF' for name in off],
              f'-DLIBLZMA_INCLUDE_DIR={folder / "include"}', f'-DLIBLZMA_LIBRARY={folder / "lib/liblzma.a"}', targets=('install',))
    return kept(LOCAL / 'android/archive', f'{LIBARCHIVE} {XZ}', make)


def dxc_source():
    if not (DXC_SOURCE / 'CMakeLists.txt').exists():
        print('fetching', DXC[0], flush=True)
        checkout(DXC, DXC_SOURCE)
    return DXC_SOURCE


# (LLVM 3.7 specializes a trait that newer libraries forbid, and asks for a cmake older than any there is)
DXC_OPTIONS = ['-C', DXC_SOURCE / 'cmake/caches/PredefinedParams.cmake', '-DHLSL_INCLUDE_TESTS=OFF', '-DSPIRV_BUILD_TESTS=OFF',
               '-DLLVM_INCLUDE_TESTS=OFF', '-DCLANG_INCLUDE_TESTS=OFF', '-DLLVM_DEFAULT_TARGET_TRIPLE=dxil-ms-dx',
               '-DCMAKE_POLICY_VERSION_MINIMUM=3.5', '-DCMAKE_CXX_FLAGS=-Wno-invalid-specialization']


def dxc():
    """Microsoft's HLSL compiler, which has no build of it for macOS. build/bin has the programs its cross build for Android runs."""
    def make(folder):
        print('building libdxcompiler.dylib', flush=True)
        build(DXC_SOURCE, folder, *DXC_OPTIONS, *for_mac(), targets=('dxcompiler', 'llvm-tblgen', 'clang-tblgen'))
    dxc_source()
    return kept(DXC_SOURCE / 'build', f'{DXC[1]} {DEPLOYMENT}', make) / 'lib/libdxcompiler.dylib'
