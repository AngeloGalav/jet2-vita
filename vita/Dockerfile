# The Vita build of Jet2: the official vitasdk image (GCC 15.2, vitaGL, vitashark, libshacccg, SDL2) with LLVM's
# clang added: the game's units are compiled by clang, as on every other system (build.py), because the port's
# portability layer (x64/include/posix.h) speaks MSVC: __declspec, wchar_t as a typedef, -mms-bitfields layouts.
# clang targets armv7-a directly (--target=armv7a-none-eabi) against the image's own sysroot; the GCC driver links,
# for vita's crt0 and the Sce stubs' specs.
#
#   docker build -t jet2vita-sdk:local -f vita/Dockerfile vita
#
FROM vitasdk/vitasdk:latest

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        clang lld python3 xz-utils ca-certificates git \
    && rm -rf /var/lib/apt/lists/*

ENV VITASDK=/usr/local/vitasdk
ENV PATH=${VITASDK}/bin:${PATH}

WORKDIR /work
CMD ["bash"]
