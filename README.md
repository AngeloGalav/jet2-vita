# Jet Set Radio Future for PC

### Not an emulator. Not a recompilation. A source port.

[Jet2Decomp](https://github.com/2Jet2Set/Jet2Decomp) is Jet Set Radio Future decompiled: all 7,735 functions, linking back into
the retail Xbox executable byte for byte. Jet2 compiles that source into a native 64-bit Windows game.

**[⬇ Download the latest release](https://github.com/2Jet2Set/Jet2/releases)** · bring your own ISO · press Play

https://github.com/user-attachments/assets/c224a427-4835-4aa4-8990-719c1f141d5b

*The original at 60 fps (left), Jet2 at 240 fps (right), 1/4 speed.*


## Features

- **480 Hz.** Game logic at 480 ticks a second. No interpolation, no frame generation.
- **Online.** One shared Tokyo-to on a dedicated server: 64 players, free roam, lasting graffiti, text chat.
- **The Xbox sound chip, emulated.** The game's own DSP effects program runs on a DSP56300 interpreter.
- **HDR**
- **DLAA** (DLSS 4), 8x MSAA, 200% supersampling
- **DirectX 11, DirectX 12, Vulkan**
- **4x draw distance**, any resolution, widescreen
- **HD font, HUD and menus**, redrawn from the original pixels
- **Custom music.** Your own songs play on the radio.
- **Every disc.** USA, Europe, Japan, both Sega GT 2002 double packs.


## Play

1. Download the zip from [Releases](https://github.com/2Jet2Set/Jet2/releases) and unzip it.
2. Drop your Jet Set Radio Future ISO in the folder.
3. Run `launcher.exe`. Press **Play**.


## Custom music

Put songs (`.mp3`, `.flac` or `.wav`) in a `custom/music` folder beside `jsrf.exe`. They play on the radio with the game's own. **N** or a click of the right stick skips a song.


## Multiplayer

**Online** on the title screen. Type a name the first time, pick a character, and you are in: one world for everyone, up to 64 players, every stage and character open. You begin where the most players are.

Each player's name floats over them, seen through walls, so you can find each other. In a big crowd the nearest players are solid, the rest are drawn as they skate but pass through you.

Graffiti you spray stays yours on the server after you leave, until someone sprays over it.

**Chat:** **T**.

## Reporting a problem

Send `jsrf.log` from beside `jsrf.exe`. After a crash, send the `-crashed` log from the `logs` folder and the `.dmp` beside it.
