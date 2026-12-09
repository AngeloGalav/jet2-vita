# Changelog

## v0.8.2 (2026-12-08)

- **HDR Peak:** set the brightest your display really shows, from 400 to 10000 nits, in Settings (**Auto** takes what Windows reports, which is often too much). While the row is selected a calibration pattern is drawn: lower the peak until the small square in the middle just shows, then raise it one step. Lights brighter than the peak are now rolled off smoothly with BT.2390's curve, so they keep their colour instead of being cut.
- **HDR Highlights:** how far the scene's bright parts go above white, 2x to 20x, or Off. It was a switch for 4x.
- **HDR HUD Brightness:** the HUD and the menus can have a white of their own, apart from the scene's.
- **HDR Colour:** Vivid shows the game's colours as DCI-P3, wider than the original's.
- **HDR10 metadata:** the picture now tells the display its peak, which a TV with HGIG off uses for its own tone mapping (D3D11, D3D12 and Vulkan).
- **Smoother HDR:** the picture is dithered, so dark gradients show less banding.
- HDR's rows in Settings are left out while HDR is off, and the page's spacing is tighter to fit them.

## v0.8.1 (2026-12-08)

- **Names over players:** online, each player's name floats over their head, seen through walls and fading with distance, so you can find each other.
- **Everyone shows up in a crowd:** the game has room for about 16 other skaters as full players. Everyone past that used to be invisible; now they are drawn skating, jumping and grinding as they do, and pass through you. The nearest players get the full, solid places first.
- **Fixed:** with a crowd online the game could crash, often when you went to another stage.

## v0.8.0 (2026-12-08)

- **Custom music:** put your own songs (`.mp3`, `.flac`, `.wav`) in a `custom/music` folder beside the game and they play on the radio. They are also listed on the Garage's music page. **Custom Music** in Settings and the launcher is Off, Mixed (the default, your songs join the game's) or Only (your songs alone). The first start converts them, and they are kept in `custom/music/.cache`.
- **Next song:** press **N** or click the right stick to skip to the next song on the radio.
- **Every graffiti online:** in the online world every graffiti is yours to choose in the Garage.
- **Longer chat:** a line of chat can be 160 characters.
- **Fixed:** the line you are typing no longer jumps between one row and two as its cursor blinks.
- **Fixed:** the graffiti menu's prompt sometimes showed an empty frame in place of the graffiti picked.
- **Fixed:** Windows Defender could take the launcher for a trojan. The launcher now downloads updates another way and carries a version, as other programs do.

## v0.7.2 (2026-12-08)

- **Chat wraps:** a long line of chat, and the line you are typing, wraps at its words instead of running across the screen.

## v0.7.1 (2026-12-08)

- **Fixed:** the game crashed in the graffiti menu when it loaded a graffiti's picture, online or off.
- **Fixed:** choosing Graffiti or another character in the Garage took you off the server. You now stay online through the Garage's menus.

## v0.7.0 (2026-12-08)

- **Online is one world on a dedicated server:** nobody hosts and there are no lobby codes. Choose **Online** on the title screen, type a name the first time, pick a character, and you are in with everyone else. Up to 64 players.
- **You begin where the players are:** the stage with the most players in it, or the Garage when nobody is on. You see the players of the stage you are in.
- **Players are solid:** you bump into each other, a boost knocks a player down, and a boost locks on to players, as in the game's versus mode. Nobody loses health.
- **Graffiti lasts:** what you spray is shown to everyone as the graffiti you chose, your own drawings included, and the server keeps it after you leave until someone sprays over it.
- **It reconnects by itself:** if the connection drops you keep skating and are put back when it returns.
- **Two copies on one PC:** the game ignores the controller while its window is not in front.
- **Gone:** Host, Join, lobby codes and the list of public games.
- **Update to play online:** older versions cannot connect. The launcher offers the update when you start it.

## v0.6.3 (2026-12-07)

- **Online is one shared world:** no more New Game or Load Game. **Host**, **Start**, and everyone plays in the same finished-story game with every stage and all 24 characters open. Your own saves are not used or touched.
- **You join on the host's map:** joining puts you at the entrance of the stage the host is in right now. If the host has not started yet, you start in the Garage straight away instead of waiting.
- **No cutscenes online:** story scenes are skipped while you host or are joined.
- **Return to Title:** press X on the pause screen in a story mission.
- **Clear sound effects:** effects sounded muffled, as they do on the Xbox, whose 3D sound filter (HRTF) dulls them. The filter is now off by default: effects are clear and still come from the right direction. **HRTF** in Settings or the launcher turns it back on; Classic mode always uses it.
- **Fixed:** the effect volume did nothing.
- **Fixed:** joining a host who had picked a character and gone to a stage put you in the Garage.
- **Fixed:** mystery tapes and graffiti souls showing as a black box.
- **Fixed:** a blank white wall across the Garage with the visibility list off.
- **Fixed:** Windows Defender removing the launcher. The launcher no longer writes the game's icon into the exes, so they keep a plain icon in Explorer; the windows still show the game's icon.
- **Update to play online:** multiplayer in this version only connects to other players on v0.6.3.

## v0.6.2 (2026-12-07)

- **Fixed:** joining a host who loaded a save sat at "Waiting for the host to start playing..." forever. You now land in the host's game.
- **Fixed:** joining while the host was still on the title screen could start you in the wrong place. You now wait until the host is in the game.
- **Update to play online:** multiplayer in this version only connects to other players on v0.6.2.

## v0.6.1 (2026-12-07)

- **Fixed:** joining a game refused with "The host's game files are another release's." Players now join whatever disc each of them has.
- **Fixed:** B on the Online menu went back to Host instead of the title menu.
- **Update to play online:** multiplayer in this version only connects to other players on v0.6.1.

## v0.6.0 (2026-12-07)

- **Online, from inside the game:** pick **Online** on the title screen, host, and start a New Game or Load Game. Your lobby code is three words (it is on the Online menu and on your pause screen); friends type or paste it and land in the mission you are in.
- **No port forwarding:** the host's game opens its port in the router by itself. The second "reply code" is gone.
- **Keyboard and mouse:** full keyboard and mouse controls in Modern, with every key, mouse button and controller button set on the launcher's Controls page. Button hints name your keys when you play on the keyboard.
- **Mouse look:** the mouse turns the camera, **Free** or **Locked** (the skater turns with it), with a sensitivity you can type in. Freelook works on the right stick too.
- **Render scale from 50% to 400%**, for the 3D scene alone: the HUD, text and menus stay at your window's resolution.
- **Rails at 120, 240 and 480 Hz:** leaving a rail's end by a fence no longer throws you back onto it, and two cables side by side no longer pass you between them forever. Both now end as they do at 60 Hz.
- **Fixed:** the sun's glare flickering above 60 Hz.
- **Fixed:** the game not starting at all on a PC without DirectX 12 (older Windows, Wine). It falls back to another renderer.
- **Tighter launcher:** the empty space around and inside the window is gone, and the window is as tall as the page it shows. When the game can't start, it says why.
- **The title screen's strips** reach the sides of a wide window.
- **Update to play online:** multiplayer in this version only connects to other players on v0.6.0.

## v0.5.2 (2026-12-07)

- **Update to play online:** multiplayer in this version only connects to other players on v0.5.2. The launcher offers the update when you start it.
- **The Jet2 name everywhere:** the last places that still said Jet2PC.

## v0.5.1 (2026-12-07)

- **DLAA is much faster:** busy views that dropped to 60 fps with DLAA on now hold 240.
- **Object distance 5000 on a new install** (draw distance stays at the full 22000). Your own setting is kept.
- **A new name:** the port is now **Jet2** (it was Jet2PC), at github.com/2Jet2Set/Jet2. The launcher's updater follows it.

## v0.5.0 (2026-12-07)

- **Online multiplayer:** free roam for up to 8 players with text chat (**T**).
- **480 Hz:** the whole 3D world runs at the update rate you choose, up to 480 ticks a second, with no interpolation. Skating, jumps and traffic behave the same at every rate.
- **The Xbox's sound chip, emulated:** the game's own effects program (its reverb and mixing) runs as it did on the console, with 3D sound for headphones.
- **DirectX 12 and Vulkan renderers** beside DirectX 11.
- **DLAA** (NVIDIA RTX cards, DirectX 12), **MSAA up to 8x**, **render scale**, **VSync**.
- **HDR** on displays that support it, on every renderer.
- **HD font, HUD and menus**, redrawn from the original pixels.
- **More controllers:** DualShock 4, DualSense, Switch Pro and other pads, with key and button remapping.
- **Every disc:** USA, Europe (all six languages), Japan, and the Sega GT 2002 double packs.
- **New launcher:** pages for the game, graphics and controls, a start at any story mission, the language choice, and an updater that fetches new releases for you.
- **Better out of the box:** a new install starts fullscreen at your desktop's resolution, DirectX 12, 240 Hz, full draw distance and 4x MSAA.
- **Classic mode** is the new name for Authentic: the original code as the Xbox ran it.
- **Fixed:** a red half-screen in 99th Street's opening scene.
- **Fixed:** the sun's glare showing through things that should hide it.

## v0.3.8 (2026-12-06)

- **One settings menu, everywhere:** press **Y** on the title screen or the pause screen, or pick **Save → Settings** in the garage. Besides vibration, volumes and music shuffle it has fullscreen, resolution, update rate, anisotropic filtering, draw distance, object draw distance, visibility list and fog. Changes apply at once and are saved for the launcher too.
- **See what you're changing:** while a display or graphics setting is highlighted, the game shows through behind the menu.
- **Fixed:** a black frame when a boost starts.
- **Fixed:** a thin line above some letters of the text.
- **Fixed:** character select in widescreen: grey to the edges, and no black wedge in the top-right camera view.
- **Fixed:** in Skyscraper District the searchlight beams no longer hide the chain-link floor and buildings behind them.
- **Fixed:** going through many resolutions in the settings could run the graphics card out of memory and crash the game.
- **Fixed:** music shuffle now shuffles the first song after loading too.
- **Hold START to skip** sits right beside its ring, in widescreen too.
- Object draw distance option 2000 is now 2500.

## v0.3.7 (2026-12-06)

- **HD text font:** the dialogue, subtitle and menu font redrawn by hand at 8x the original resolution.
- **Boosting at full frame rate:** on the Xbox, boosting dropped the game to 30 fps. Now it doesn't drop at all.
- **16x anisotropic filtering:** ground and walls stay sharp at a distance.

## v0.3.6 (2026-12-06)

- **Boosting looks right:** no white wash over the screen, no black patch under bridges, and the smoke and sparks behind you as on the Xbox. In widescreen the effect covers the whole screen.
- **Character select:** no more black boxes beside the stage pictures.
- **Sharp 2D removed:** text and icons are drawn as the game draws them again.
- **120/240 Hz:** you pick up speed skating and grinding as fast as on the Xbox.

## v0.3.5 (2026-12-06)

- **Loading a save works again:** Load Game on the title screen crashed at character select.

## v0.3.4 (2026-12-06)

- **120 Hz and 240 Hz:** the player no longer drops through the floor for a moment at the start of a mission.

## v0.3.3 (2026-12-06)

- **Built on the latest decompilation:** more of the game's code reads the way the original was written. Nothing looks or plays differently.
- The fix for the **damaged disc screen** on multi-core PCs was redone for the new code.

## v0.3.2 (2026-12-06)

- **Built on the latest decompilation**, with the game's real data types in many places the port used to patch around.
- **Fixed:** a graffiti tag or versus save that was cut short being loaded as if it came from an Xbox.

## v0.3.1 (2026-12-06)

- **New launcher settings:** Draw distance, Object draw distance, No fog and Use visibility list, each doing one thing.
- **Authentic in the launcher** shows the settings it really runs with, greyed out.
- **Same maths as the Xbox on any CPU:** two estimate instructions that differ on AMD processors are computed exactly as the Xbox's Pentium III does.
- **NT 3000 has his own voice again.**
- **Saves from an Xbox or xemu** are accepted.
- **Fixed:** the first frame of a jump or an animation blend snapping somewhere wild.
- **Fixed:** a freeze where a background thread was stopped while holding the memory lock.
- **Fixed:** the damaged disc screen appearing during music streaming on multi-core PCs.
- **Fixed:** the fourth controller reading garbage input.

## v0.3.0 (2026-12-05)

- **Authentic mode:** the game exactly as the Xbox ran it, at 640x480, 4:3 and 60 Hz. **Modern** is the PC port with all its extras.
- **Draw distance:** from the original's up to everything on the map.
- **Sharp text and icons** at any resolution.
- **Hold Start to skip cutscenes**, seen or not.
- **Start in:** the intros, the title screen, or any stage.
- **Fixed:** the player glitching when grinding into the side of a rail at 120 and 240 Hz.
- **Update rate** is 60, 120 or 240 (180 is gone).

## v0.2.0 (2026-12-05)

- **Much faster:** 240 Hz holds a steady 240 fps on the final level (it dropped as low as 145 before).
- **Fixed white glitches:** car shadows drawn as white blobs, white skies, and screens that went fully white.
- **Settings everywhere:** vibration, volumes, music shuffle, resolution and fullscreen on the title screen, in the garage and on the pause screen (press **Y**).
- **Music shuffle:** the chapter's music or all of it.
- **Fullscreen** is borderless and switches instantly.
- **Smooth motion is gone:** pick an update rate instead. The game runs at the same speed at every rate.

## v0.1.4 (2026-11-30)

- Boosting looks sharp: the effect is drawn at your resolution and fills the widescreen view.
- Fixed the freeze in play that v0.1.3 still had.

## v0.1.3 (2026-11-30)

- The game keeps its normal speed when your frame rate is below the update rate.
- Widescreen: the score, health, cans and boost meter stay at the edges without flickering.
- Fixed a freeze in play, caused by the sound library's lock on multi-core CPUs.

## v0.1.2 (2026-11-30)

- Cutscene animations play at normal speed with the update rate above 60.
- Press **F12** when something looks wrong: a screenshot and a report go to the `reports` folder.

## v0.1.1 (2026-11-30)

- VS mode no longer crashes on entering it.
- Unticking Widescreen no longer closes the launcher, and changing the resolution no longer starts the game.
- Widescreen keeps menus 4:3 with their backgrounds extended to the screen edges.
- The zip extracts to a single folder.

## v0.1.0 (2026-11-30)

- The first release: resolution, widescreen, fullscreen and a frame limit, set in the launcher.
- Update rate of 60, 120, 180 or 240 a second (experimental).
- Start straight into any stage as any character, or skip the intro.
