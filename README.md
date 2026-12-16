# Jet Set Radio Future for PC

### Not an emulator. Not a recompilation. A source port.

[Jet2Decomp](https://github.com/2Jet2Set/Jet2Decomp) is Jet Set Radio Future decompiled: all 7,735 functions, linking back into
the retail Xbox executable byte for byte. Jet2 compiles that source into a native 64-bit game for Windows, macOS
(Apple silicon) and Linux.

**[⬇ Download the latest release](https://github.com/2Jet2Set/Jet2/releases)** · bring your own ISO · press Play

https://github.com/user-attachments/assets/c224a427-4835-4aa4-8990-719c1f141d5b

*The original at 60 fps (left), Jet2 at 240 fps (right), 1/4 speed.*


## Features

- **480 Hz.** Game logic at 480 ticks a second. No interpolation, no frame generation.
- **Online.** One shared Tokyo-to on a dedicated server: 64 players, free roam, lasting graffiti, text chat.
- **The Xbox sound chip, emulated.** The game's own DSP effects program runs on a DSP56300 interpreter.
- **HDR**
- **DLAA** (DLSS 4), 8x MSAA, 200% supersampling
- **Vulkan** on Windows, Linux and Android, and **Metal** on macOS
- **20x object draw distance**, any resolution, widescreen
- **HD font, HUD and menus**, redrawn from the original pixels
- **Custom music.** Your own songs play on the radio.
- **Every disc.** USA, Europe, Japan, both Sega GT 2002 double packs.


## Play

1. Download the zip from [Releases](https://github.com/2Jet2Set/Jet2/releases) and unzip it.
2. Drop your Jet Set Radio Future ISO in the folder.
3. Run `launcher.exe`. Press **Play**.

**macOS** (Apple silicon, macOS 27 or newer): unpack the `macos` archive and open **launcher**. The first time, macOS says it
can't check Jet2 for malware: open **System Settings → Privacy & Security** and press **Open Anyway** beside Jet2. Then
drop your ISO on the window, or click it to pick the ISO.

**Linux and Steam Deck:** unpack the `linux` archive and run **launcher** in the `Jet2` folder (on the Deck, in Desktop Mode).
Everything it needs is in the folder; it needs glibc 2.38 or newer: SteamOS 3.5, Ubuntu 24.04, Debian 13, Fedora 39 or later.


**Android** (arm64, Android 13 or newer, a GPU with Vulkan 1.3): unpack your disc with the launcher on your computer, then press
**Make Android App**. It makes `Jet2-android.apk` (about 2.5 GB), with your game inside. Copy it to your phone and open it there to
install it. Nothing else is needed on the computer or the phone. The app holds your own copy of the game, so keep it to yourself.

- To update, make the app again with the new release and install it over the old one. Your saves stay. Keep `android.key`, beside the
  launcher: a phone only updates an app made with the same key.
- With only a phone: install the release's `android.apk`, open **Jet2** and pick an ISO that is on the phone.
- Touch controls are on the screen, and go away while a gamepad is connected. Saves and `jsrf.log` are in
  `Android/data/org.jet2set.jet2/files`.


## Custom music

Put songs (`.mp3`, `.flac` or `.wav`) in the `custom/music` folder beside the game. They play on the radio with the game's own. **N** or a click of the right stick skips a song.


## Multiplayer

**Online** on the title screen. Type a name the first time, pick a character, and you are in: one world for everyone, up to 64 players, every stage and character open. You begin where the most players are.

Each player's name floats over them, seen through walls, so you can find each other. In a big crowd the nearest players are solid, the rest are drawn as they skate but pass through you.

Graffiti you spray stays yours on the server after you leave, until someone sprays over it.

**Chat:** **T**.

## Reporting a problem

Send `jsrf.log` from beside the game (`Jet2.exe`, or `Jet2` on macOS and Linux). After a crash, send the `-crashed` log from the `logs` folder and the `.dmp` beside it.
