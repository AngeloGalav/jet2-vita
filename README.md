<h1 align="center">jet2-vita: Jet Set Radio Future for PlayStation Vita</h1>

<p align="center">
  A native PS Vita port of the Xbox game, built from its decompiled source.<br>
  Bring your own copy of the game.
</p>

<p align="center">
  <img alt="Platform: PS Vita" src="https://img.shields.io/badge/platform-PS%20Vita-2f5da8?style=flat-square">
  <img alt="Status: work in progress" src="https://img.shields.io/badge/status-work%20in%20progress-d08a1d?style=flat-square">
  <a href="LICENSE"><img alt="License: GPLv3" src="https://img.shields.io/badge/license-GPLv3-5b7083?style=flat-square"></a>
</p>

jet2-vita plays Jet Set Radio Future from the Xbox disc's own files, as native code on the Vita's CPU and GPU. It is based on [Jet2](https://github.com/2Jet2Set/Jet2), the source port for PC, and on [Jet2Decomp](https://github.com/2Jet2Set/Jet2Decomp), the decompilation under it: the game itself is their work. Here it runs on [vitaGL](https://github.com/Rinnegatamante/vitaGL), with a renderer, sound, controls and settings for the console.

**jet2-vita contains no game data.** You need your own copy of the game's disc.

> [!NOTE]
> This is a work in progress. It is tested on a real console, but only in parts: a full playthrough hasn't been done. See [what is open](#status).

## What it does

- The Xbox game itself, compiled for the Vita's processor: no emulation
- Runs at the display's 960 x 544, or at 480p or 408p, which can be changed while playing
- About 30 fps in most of the busy streets, less in [the heaviest](#status), and more elsewhere; it is capped at 30 unless the settings say otherwise
- The drawing spread over three of the processor's cores, and only the draws that need it blended or tested: both cost this chip dearly
- The game's own shaders, translated on the console and kept on the card
- Draw distances of the stage and of its objects, fog, the cans' glow, the number of pedestrians, texture quality and texture filtering in the settings
- The PlayStation's buttons in the game's prompts, both sticks, and a free camera on the right one
- Saves on the memory card, in `ux0:data/jet2/save`

## Install

You need:

- a PS Vita with custom firmware (HENkaku or Ensō), with unsafe homebrew enabled in HENkaku's settings, and enough room on `ux0:` for about 2.4 GB of game data
- `ur0:data/libshacccg.suprx`, the system's shader compiler, which the game compiles its shaders with
- your own Jet Set Radio Future disc for the Xbox, as an ISO (the USA disc is the one tested)
- on your computer: Python 3

1. Download `Jet2-vita.vpk` from the [latest release](https://github.com/AngeloGalav/jet2-vita/releases/latest) and install it with VitaShell.
2. Take the game's files out of your ISO:
   ```sh
   git clone https://github.com/AngeloGalav/jet2-vita && cd jet2-vita
   python3 vita/mkdata.py "/path/to/Jet Set Radio Future.iso" out
   ```
3. Copy `default.xbe` and the `Media` folder from `out/` to `ux0:data/jet2/` on the Vita (VitaShell's USB or FTP mode; about 2.4 GB).

The Vita then has `ux0:data/jet2/default.xbe` and `ux0:data/jet2/Media/`. If the game finds no data, the files most likely went one folder too deep.

The first time each shader is needed it is compiled and kept on the card, so the first run has some pauses, and each new place a few.

## Controls

| Button | In game | In menus |
| --- | --- | --- |
| Cross | Jump | Confirm |
| Circle | | Back |
| Square | Trick, in the air and on rails | |
| Triangle | Boost dash; trick, in the air and on rails | |
| L | Camera behind the player | |
| R | Spray graffiti; talk | |
| START | Pause menu | |
| Left stick | Move | Move the cursor |
| Right stick | Camera | |
| D-Pad | | Move the cursor |

## Settings

They are in the game's own settings, from the title or the pause menu. If the game is slow in a place, the draw distances are what helps most: in a full street it is mostly the processor that is waited for, so a lower resolution changes little.

| Setting | Choices |
| --- | --- |
| Screen Resolution | 544p (default), 480p, 408p |
| Frame Rate | Capped (30) (default), Capped (60 or 30), Uncapped |
| Draw Distance | 2000 to 5000 (the original's) |
| Object Draw Distance | 250 to 1000 (the original's is 500) |
| Texture Quality | High (original), Medium (half), Low (quarter) |
| Fog, Can Glow (the light around the spray cans) | On, Off |
| Pedestrians (how many people are in the streets) | All, Half, Few, None |

The title screen always keeps to 30 fps.

## Status

Playable, from the title through the first stages, with sound, the HUD and graffiti. What is open:

- No full playthrough has been done on the console
- Entering a mission stops the picture for some seconds while its files are read
- New shaders cause short pauses the first time they are needed
- 99th Street, the heaviest level, runs below 30 fps in places, with drops to about 20; other busy streets can drop below 30 too
- The game's reverb is off
- Jet2's online play, custom music and mods are not offered on the Vita

## Building and working on it

`python3 vita/build.py --vpk` stages the game's source, compiles it with clang and writes `Jet2-vita.vpk`. The build is not yet one command from a fresh clone. It needs:

- the submodule: `git submodule update --init`
- VitaSDK with clang and lld, which `vita/Dockerfile` puts together
- the built vitaGL, vitaShaRK and libshacccg, with their headers, in `vita/deps`
- the headers of the Xbox XDK 4361 in `.local/xdk`, which are not included here

| Doc | What's in it |
| --- | --- |
| [vita/README.md](vita/README.md) | The Vita build: how it is laid out, install, logs |
| [docs/JET2.md](docs/JET2.md) | Jet2's own README: the PC, Mac and Android versions |
| [docs/MODDING.md](docs/MODDING.md) | Jet2's modding guide |

`vita/console.sh` puts a build on the console over Wi-Fi and fetches its logs and crash dumps. `python3 vita/build.py --release` makes the package that is published: it has none of the tests' switches, menus, timing or logging. To report a problem, say what you were doing and where, and attach the newest `psp2core` file from `ux0:data/` if the game crashed.

## Thanks

- [Jet2 and Jet2Decomp](https://github.com/2Jet2Set) by 2Jet2Set, without which there would be nothing to port
- [JSRF-Decompilation](https://codeberg.org/KeybadeBlox/JSRF-Decompilation) by KeybadeBlox and contributors, whose research started the decompilation
- [vitaGL](https://github.com/Rinnegatamante/vitaGL) and vitaShaRK by Rinnegatamante, and the [VitaSDK](https://vitasdk.org/) team
- [sse2neon](https://github.com/DLTcollab/sse2neon), which the game's math runs through

## License

jet2-vita, the work of this port, is released under the [GNU General Public License v3.0](LICENSE): what is in `vita/`, and the changes made for the Vita elsewhere.

What it is built on stays its authors': [Jet2Decomp](https://github.com/2Jet2Set/Jet2Decomp/blob/main/LICENSE) is CC0 1.0, and Jet2 states no license of its own, so this one does not cover Jet2's code. Bundled third-party code keeps its own license.

This is a fan project, not affiliated with or endorsed by Sega, Microsoft or Sony. *Jet Set Radio Future* is a trademark of Sega and PlayStation Vita is a trademark of Sony Interactive Entertainment.

## AI disclosure

Much of this port's code, documentation and commit messages was written with AI coding agents, including Claude Code. A person directs the work, decides what goes in and tests the builds on a real console. Expect mistakes, and check the code against the original game before relying on it.
