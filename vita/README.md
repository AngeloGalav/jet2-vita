# Jet2 on the PS Vita

`python3 vita/build.py` stages the game, compiles it and the host for the Vita (armv7-a, Cortex-A9), links and packs
`Jet2-vita.vpk` in the repository root.

The game is built as the Xbox built it: 32-bit, pointers four bytes wide — none of the x64 widening is needed, though
`x64/edits.py`'s EDITS and `x64/wide.py`'s WIDE are applied, since the decompilation's sources are written against
the declarations they make. `vita/build.py` reuses `build.py` itself for the staging, the per-unit flags and the
aliases, the way the x64 build does.

What the Vita does differently lives here:

* `include/posix.h` — the portability header forced into every game unit: it plays the XDK's `_M_IX86` world on a
  32-bit ARM, with SSE over sse2neon.
* `include/SDL3/SDL.h` and `src/audio_vita.cpp` — the audio surface sound.cpp asks for, over SceAudioOut.
* `src/memory_vita.cpp` — the game's arena (its VirtualAlloc, its heap, its threads' stacks) over Vita memory
  blocks, and the program's start.
* `src/window_vita.cpp` — the one 960x544 screen, vitaGL's; the window's and the absent keyboard's calls.
* `src/pads_vita.cpp` — the Vita's pad into pads::State.
* `src/gpu_vita.cpp` — the device's shape over vitaGL.
* `src/draw_queue.h` — the game's draws done by a thread of their own on the third core, within a frame (`host/device.cpp`);
  not with `JSRF_DRAWTHREAD=0`. `JSRF_UNIFORMS=1` gives vitaGL the constants by its own calls, to compare.
* `src/png_vita.cpp` — PNG over libpng.
* `shaders.list` — the shaders compiled at the first start (`src/shader_list.h`). A test build run with
  `JSRF_RECORDSHADERS=1` in `ux0:data/jet2/env.txt` adds what it draws with to `shaders.rec`, which `shaderlist.py`
  merges into the list.

A build without `--release` is a test build: it logs, reads `env.txt`, and has a menu on SELECT that begins any mission
or cutscene (`src/JSRF/Menu/DevMenu.cpp`; its list is `devlist.py`'s).

The toolchain is the Docker image (`docker build -t jet2vita-sdk:local vita/`): vitasdk with clang and lld, and
vitaGL, vitashark and libshaccg, whose built libraries and headers `vita/deps` holds (extract it from the image;
the host's vitasdk lacks them). The XDK headers, as everywhere else, come from `.local/xdk`.

The bubble's icon, the LiveArea and the loading picture are in `sce_sys`, all PNGs of 8 bits with a palette: the Vita
refuses to install a package with any other. `build.py --vpk` packs what is there.

## Installing

* `Jet2-vita.vpk`, installed with VitaShell (unsafe homebrew enabled in HENkaku's settings).
* The disc's `default.xbe` and `Media` folder (2.4 GB) in `ux0:data/jet2/`.
* Optional, for shorter loading: `python3 vita/pack.py Media Media-small` makes most of those files small, and what is in
  `Media-small` is copied over `ux0:data/jet2/Media`. The game reads either.
* Sony's shader compiler, `libshacccg.suprx`, in `ur0:data/`: the game compiles its shaders on the console and keeps
  them in `ux0:data/jet2/shaders`, so what is drawn for the first time takes a while.

Saves are in `ux0:data/jet2/save`, the log is `ux0:data/jet2/jsrf.log`.

`console.sh` sends a build to the console over Wi-Fi and brings its logs and crash dumps back.
