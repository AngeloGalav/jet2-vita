# Jet Set Radio Future for PC

### Not an emulator. Not a recompilation. A source port.

[Jet2](https://github.com/2Jet2Set/Jet2) is Jet Set Radio Future decompiled: all 7,735 functions, linking back into
the retail Xbox executable byte for byte. Jet2PC compiles that source into a native 64-bit Windows game.

**[⬇ Download the latest release](https://github.com/2Jet2Set/Jet2PC/releases)** · bring your own ISO · press Play

https://github.com/user-attachments/assets/c224a427-4835-4aa4-8990-719c1f141d5b

*The original at 60 fps (left), Jet2PC at 240 fps (right), 1/4 speed.*


## What it does

**480 Hz, for real.** The game simulates at 60, 120, 240 or 480 ticks a second. No interpolation, no frame
generation: the skater, the camera, traffic, enemies, physics and effects all run every tick. Same speed, same jump
height, same barrel hits at every rate. Switch it in the pause menu while you play.

**Online multiplayer.** Up to 8 players skating Tokyo together, dropping in and out, with text chat. Peer to peer,
no port forwarding, every link encrypted. Private games by code, public games from a list.

**The Xbox sound chip, rebuilt.** The game uploads its own reverb and mixing program to the console's DSP. Jet2PC
runs that program, instruction by instruction, on a DSP56300 interpreter, behind a voice mixer with the Xbox's own
3D audio and HRTF tables. It sounds like the console because it is doing what the console did.

**HDR.** Neon, flames, lights and sky go past white up to your display's peak. The HUD stays where you set it.

**DLAA.** DLSS 4's transformer model at native resolution. Or MSAA up to 8x, or 200% supersampling.

**DirectX 11, DirectX 12 and Vulkan.** Three renderers, your pick.

**See the whole city.** Draw distance up to 22,000 units against the original's 5,000, objects out to the same
distance, fog optional. Any resolution, real widescreen, HUD at the screen edges.

**The UI redrawn.** The font, HUD, menus and title text rebuilt shape by shape from the original pixels. Sharp at 4K.

**Classic mode.** A second executable: the untouched original code, built with the Xbox's 2002 compiler, 640x480,
60 Hz. Both builds reproduce the Xbox CPU's Pentium III math to the bit, on any processor.

**Every disc.** USA, Europe, Japan and both Sega GT 2002 double packs. Saves from a real Xbox or xemu load.

**Start anywhere.** The launcher lists all 174 story missions. Pick one and you are in it.

Also: freelook camera on the right stick, music shuffle across the whole soundtrack, hold Start to skip cutscenes,
key and button remapping, Xbox / PlayStation / Switch Pro pads, five languages, an updater in the launcher, and the
sun's glare no longer shines through walls (a bug in the original).


## Play

1. Download the `Jet2PC-…zip` from [Releases](https://github.com/2Jet2Set/Jet2PC/releases) (under **Assets**, not
   "Source code") and unzip it anywhere.
2. Drop your Jet Set Radio Future ISO into that folder.
3. Run `launcher.exe` and press **Play**.

The first launch unpacks the ISO into a `game` folder. After that you can delete the ISO. Saves go in `save/`.

Settings are in the launcher and in the game: **Y** on the title screen or pause screen, or **Save → Settings** in the
garage. **F11** or **Alt+Enter** toggles fullscreen. HDR needs "Use HDR" on in Windows; DLAA needs DirectX 12 and an
RTX card.


## Multiplayer

Everyone plays their own game on their own save and sees whoever is in the same mission of the same chapter. Your
cans, rivals and police are your own: you share the streets, not the story. Not in Classic mode.

**Private game**

1. Host: **Multiplayer** on the title screen, then **Host a private game**. A code lands on your clipboard. Send it.
2. Everyone else: copy the code, **Multiplayer**, **Join with a code**.
3. Press **B** and start or load your game.

If a join gets no answer, the joiner gets a *reply code* on their clipboard after a few seconds. Send it to the host,
who picks **Paste a friend's reply code**.

**Public game**

Run `python tools/lobbylist.py` on a machine the internet can reach and put `lobby=http://that.machine:52280` in
everyone's `jsrf.ini` (`lobbyname=` names your game). The menu gains **Host a public game** and **Find a public
game**. The list only introduces players; game traffic never passes through it.

**Chat:** **T** or **Enter** to type, **Enter** to send, **Esc** to cancel. The host kicks with `/kick 3`
(`/players` lists them) or from the Multiplayer menu. A kicked address stays out for that game.

**Security**

- Peer to peer: the host and each player see each other's IP address. Players do not see one another's. Use a VPN
  if that matters to you.
- Each player's link to the host has its own key (ECDH P-256, AES-256-GCM). Nobody can read, change, replay or fake
  anyone else's packets.
- Only positions, a character number, pose angles and chat text cross the wire. No files, saves or code. The worst
  a hostile player can do is stand in a stupid pose and say rude things until kicked.
- The host asks a public STUN server (Google's or Cloudflare's) for its internet address, once.


## Building

`build.py` needs the XDK 4361 and MASM 6.15, plus:

- Vulkan-Headers in `.local/vulkan-headers`
- DirectXShaderCompiler in `.local/dxc` (headers in `inc/`, runtime in `bin/x64/`)
- NVIDIA's [DLSS SDK](https://github.com/NVIDIA/DLSS) in `.local/dlss` (`include/`,
  `lib/Windows_x86_64/x64/nvsdk_ngx_s.lib`, `lib/Windows_x86_64/rel/nvngx_dlss.dll`)

It copies `dxcompiler.dll` and `nvngx_dlss.dll` beside the game. Vulkan needs 1.3 with push descriptors. The SDK's
`LICENSE.txt` has NVIDIA's terms for shipping the DLSS DLL.
