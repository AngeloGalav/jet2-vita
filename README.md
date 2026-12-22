# Jet2: Jet Set Radio Future

![Online in 99th Street](docs/jet2.jpg)

### Not an emulator. Not a recompilation. A source port.

Jet2 is a Jet Set Radio Future source port for Windows, macOS, Linux and Android, based on [Jet2Decomp](https://github.com/2Jet2Set/Jet2Decomp).

**[⬇ Download the latest release](https://github.com/2Jet2Set/Jet2/releases)** · bring your own ISO · press Play

https://github.com/user-attachments/assets/05224739-4bc6-4676-8ae0-cd2356d2ade7

*The original at 60 Hz (left), Jet2 at 480 Hz (right), 1/4 speed.*


## Features

- **480 Hz.** Game logic at 480 ticks a second. No interpolation, no frame generation.
- **Online.** 64 players in a constant gang war for territory, with races, Tagger's Tag, cash and bets.
- 8x MSAA, 400% supersampling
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
Or install the release's `android.apk` and pick an ISO that is on the phone. Both update themselves. Keep `android.key`: you need it to make the app again.


## Custom music

Put `.mp3`, `.flac` or `.wav` files in `mods/music`. **N** or a click of the right stick skips a song.


## Skins

**Mods → Skins** in the launcher, then paint over your character's pictures. Everyone online sees your skin.


## Character mods

Put character mods (from GameBanana or anywhere, zipped or not) in `mods/characters`: **Mods → Custom Characters** opens it. Everyone online sees them.

**Android:** **Mods → Custom Characters** picks the mod's file.

The [modding guide](https://github.com/2Jet2Set/Jet2/blob/main/docs/MODDING.md) covers skins, character mods, graffiti and what shows online.


## More than one device

**Link** in the launcher: **Get a Code** on the device that has your progress, type it on the other. Your saves and your online player are then the same on both.


## Online

**Online** on the title screen. **T** opens the chat.

- **/race** or **/race highway**: a race. **/tag**: a Tagger's Tag where you stand. **J** or **D-pad down** joins.
- **/bet AMOUNT** before an event starts (any amount you have), **/bet** to match. Best bettor takes the pot.
- Cash buys characters and graffiti.
- **Discord** shows your friends the stage you are in. **Join** on your profile brings a friend who is online to you, or to watch the event you are in.


## Reporting a problem

Send `jsrf.log` from beside the game. After a crash, send the `-crashed` log from the `logs` folder.
