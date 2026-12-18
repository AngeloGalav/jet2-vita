# Jet Set Radio Future for PC

### Not an emulator. Not a recompilation. A source port.

[Jet2Decomp](https://github.com/2Jet2Set/Jet2Decomp) is Jet Set Radio Future decompiled: all 7,735 functions, linking back into
the retail Xbox executable byte for byte. Jet2 compiles that source into a native game for Windows, macOS, Linux and Android.

**[⬇ Download the latest release](https://github.com/2Jet2Set/Jet2/releases)** · bring your own ISO · press Play

https://github.com/user-attachments/assets/c224a427-4835-4aa4-8990-719c1f141d5b

*The original at 60 fps (left), Jet2 at 240 fps (right), 1/4 speed.*


## Features

- **480 Hz.** Game logic at 480 ticks a second. No interpolation, no frame generation.
- **Online.** 64 players in a constant gang war for territory, with races, Tagger's Tag, cash and bets.
- **DLAA**, 8x MSAA, 200% supersampling
- **Vulkan** and **Metal**
- **20x object draw distance**, any resolution, widescreen
- **HD font, HUD and menus**
- **Custom music.** Your own songs play on the radio.
- **Every disc.** USA, Europe, Japan, both Sega GT 2002 double packs.


## Play

1. Download your system's archive from [Releases](https://github.com/2Jet2Set/Jet2/releases) and unpack it.
2. Open **launcher** (**Jet2** on a Mac) and give it your Jet Set Radio Future ISO.
3. Press **Play**.

**macOS:** the first time, open **System Settings → Privacy & Security** and press **Open Anyway** beside Jet2.

**Steam Deck:** run the launcher in Desktop Mode.

**Android:** press **Make Android App** in the launcher on your computer and install the `Jet2-android.apk` it makes on your phone.
Or install the release's `android.apk` and pick an ISO that is on the phone. Keep `android.key`: updates need it.


## Custom music

Put `.mp3`, `.flac` or `.wav` files in `custom/music`. **N** or a click of the right stick skips a song.


## Online

**Online** on the title screen. **T** opens the chat.

- **/race** or **/race highway**: a race. **/tag**: a Tagger's Tag where you stand. **J** or **D-pad down** joins.
- **/bet AMOUNT** before an event starts (any amount you have), **/bet** to match. Best bettor takes the pot.
- Cash buys characters and graffiti.


## Reporting a problem

Send `jsrf.log` from beside the game. After a crash, send the `-crashed` log from the `logs` folder.
