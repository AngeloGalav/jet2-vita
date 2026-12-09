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
- **Classic mode.** The original code, built with the Xbox's 2002 compiler.
- **Every disc.** USA, Europe, Japan, both Sega GT 2002 double packs.


## Play

1. Download the zip from [Releases](https://github.com/2Jet2Set/Jet2/releases) and unzip it.
2. Drop your Jet Set Radio Future ISO in the folder.
3. Run `launcher.exe`. Press **Play**.


## HDR

Turn on **Use HDR** in Windows' display settings, then switch **HDR** on in the launcher or in Settings (press **Y** on the pause screen). The game draws in HDR10 (BT.2020 colours, the PQ curve), with the game's white at the brightness you choose and its lights, flames, neon and sky going up into the range above it. Classic mode has no HDR. The rows below appear in Settings while HDR is on, and every change takes effect at once. The names in brackets are the keys of `jsrf.ini`.

- **HDR Brightness** (`paperwhite`, 50 to 500 nits, 200 by default): how bright the game's white is, which is what sets the picture's overall brightness. About 200 to 300 suits a dim room; a bright room wants more.
- **HDR Peak** (`hdrpeak`): the brightest your display really shows. **Auto** takes what Windows says the display reports, which is often far more than it shows (a TV can report 8600 nits and clip at 1500). Otherwise 400 to 10000 nits. Lights brighter than the peak are rolled off smoothly into it (the ITU's BT.2390 curve) instead of being cut off, with their colour kept.
- **HDR HUD Brightness** (`hdruiwhite`): the white of the HUD and the menus, in nits. **Same as white** keeps it the same as the scene's, the default. Set it lower if the HUD glares next to a bright scene.

**Setting the peak.** When you change **HDR Peak** the game draws a calibration pattern by the right edge of the picture for four seconds: a large square at 10000 nits with a smaller square in its middle at the peak you have chosen. Where the display shows less than the peak the two squares look the same. Lower the peak with the left arrow until the inner square just shows against the outer one, then raise it one step. Each press shows the pattern for another four seconds. Windows' own HDR Calibration app, from the Microsoft Store, gives the same number.

**A TV such as an OLED (for example Samsung's S95H).** Switch on Game Mode and HGIG in the TV's picture settings. HGIG makes the TV show the picture as sent, up to its limit, and leave the mapping to the game, so set the peak with the pattern as above. With HGIG off the TV maps the picture itself, from the peak the game reports in HDR10's metadata (which follows **HDR Peak**), so a high peak such as 4000 is a real choice there: the TV compresses the range to what it can show. Try both and keep the one you like.


## Camera

**Freelook** in Settings and on the launcher's Game page picks how the camera works:

- **Off**: the Xbox's camera. It follows behind you; the right stick looks around in first person while you stand still.
- **On** (the default): the right stick and the mouse turn the camera around you. Half a second after you let go it swings back behind you, taking another half second, on the ground, rails and walls alike.
- **On (No Recentering)**: the same, but the camera stays where you put it, rails and walls included, until you turn it again.

Either way cutscenes and other places where the game takes the camera still move it. In `jsrf.ini` this is `freelook` and `camerarecenter`. With freelook on, these also apply:

- **Mouse Sensitivity** (`mousesens`).
- **Stick Sensitivity** (`sticksens`): how fast the right stick turns the camera, 10% to 400%, 100% by default.

**Stick Dead Zone** (`stickdead`, in Settings and on the launcher's Game page) is how far either stick must tilt before the game reads it, 0% to 60%, 20% by default. Past it the stick works from its smallest movement, in any direction.

## Custom music

Put songs (`.mp3`, `.flac` or `.wav`) in a `custom/music` folder beside `jsrf.exe`. Folders inside it work too. They play on the radio in the stages and in the Garage, and the Garage's music page lists them after the game's songs. **N** or a click of the right stick skips to the next song.

**Custom Music** in Settings or the launcher has three values: **Off** (the game's songs only), **Mixed** (your songs join the game's in the shuffle, the default) and **Only** (your songs only). A change takes effect from the next song. Classic mode always plays the game's songs.

The launcher converts new songs as soon as it opens, filling the Play button as it goes, and keeps them in `custom/music/.cache` (about 10 MB a minute of music). Pressing Play before it finishes starts the game when it does. Later starts reuse the cache. A song the launcher has not converted, such as one added while the game is running, does not play until the next start through the launcher. A file that cannot be read is skipped.


## Multiplayer

**Online** on the title screen. Type a name the first time, pick a character, and you are in: one world for everyone, up to 64 players, every stage and character open. You begin where the most players are.

Each player's name floats over them, seen through walls, so you can find each other. In a big crowd the nearest players are solid, the rest are drawn as they skate but pass through you.

Graffiti you spray stays yours on the server after you leave, until someone sprays over it.

**Chat:** **T**.

## Reporting a problem

The game writes what happens to `jsrf.log` beside `jsrf.exe`. Each start moves the last run's log into the `logs` folder, named by when it was last written, so nothing is lost when you start the game again. A run that crashed or was cut short gets `-crashed` in its name, and the new `jsrf.log` says on its first line which file that is. A crash also leaves a `jsrf-crash-<time>.dmp` beside it.

The game also records your input to `logs\session-<time>.jsrfinput`, so the run can be played again to find the bug. The last 20 are kept. Your server key is never written to either file.

After a crash, send that `-crashed` log, the `.dmp` and the `.jsrfinput` of the same time. For anything else, send `jsrf.log` from the run it happened in (or the log in `logs` from that time) and its `.jsrfinput`.
