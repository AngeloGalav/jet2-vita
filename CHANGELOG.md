# Changelog

## v0.9.26 (2026-12-22)

- **Fixed:** a device you just linked could start online with an empty character. It now starts as the one with the most cash.
- **Fixed:** the game used more and more memory the more you changed stages.
- **Mods:** an archive with links in it is not unpacked.
- **Online:** fixes for pickups, mines and character mods.
- **Online needs 0.9.26.** Open the launcher to update.

## v0.9.25 (2026-12-21)

- **Fixed:** the speed meter did not show in online races and Tagger's Tag.
- 0.9.24 players can still play with you.

## v0.9.24 (2026-12-21)

- **Speed counter:** your speed in units a second, beside the speed meter.
- **Online needs 0.9.24.** Open the launcher to update.

## v0.9.23 (2026-12-21)

- **Fixed:** Discord did not show the game on Windows and Linux.
- **Online:** everyone has all three gangs from the start, each with its own cash and characters.
- 0.9.21 and 0.9.22 players can still play with you.

## v0.9.22 (2026-12-21)

- **Smoother online:** other players' tricks, grinds and movement no longer stall, skip or jump about.
- **Races and Tagger's Tag for up to 16 players.** Everyone starts at the start line, at Sky Dinosaurian Square too.
- **Mods on Android:** the launcher has the Mods page. Add character mods, graffiti and songs from your phone, and paint skins.
- **Android apps made with Make Android App update themselves.** Make the app once more with this version first.
- **Fixed:** custom music did not play on Android, Mac and Linux, and the Android launcher was black after coming back to it.
- 0.9.21 players can still play with you.

## v0.9.21 (2026-12-21)

- **Character mods online:** everyone online now sees your mod's own model, not just its repaints. Up to 12 different models show at once.
- **Fixed:** some character mods could crash the game, and so could the graffiti loading at startup.
- 0.9.20 players can still play with you. They see your normal character.

## v0.9.20 (2026-12-21)

- **New online netcode, the same in the world, races and Tagger's Tag.** Your game runs your skater, and everyone else is shown where they are right now, smoothly, from how they were moving. No more waiting on the slowest player, freezing or rewinding.
- **The players nearest you reach you the moment they move**, up to 120 times a second.
- **Hits, sprays and items land at once**, and still get through when the connection drops a packet.
- **Races start at the same moment on every screen**, and your place is worked out as you race.
- **Tagger's Tag:** a spray counts from as far behind a back as it does in the versus game.
- **Music:** songs no longer change by themselves every few seconds in races and Tagger's Tag, custom songs play to the end, Next song works on any song, and shuffle plays every custom song once before any repeats. New Game and Load Game start with your custom music.
- **Skins:** **Mods → Skins** in the launcher lets you paint over your character's pictures. Everyone online sees your skin.
- **Character mods:** put them in `mods/characters`, zipped or not. Everyone online sees repaints; new models only you see.
- This version and the ones before it cannot play online together: update to play.

## v0.9.19 (2026-12-21)

- **Fixed: Windows players' games freezing as an online race began** at Kibogaoka Hill and Sky Dinosaurian Square, and in Kibogaoka Hill's Tagger's Tag, which dropped everyone from the server.
- **Smoother online events on Windows:** the game keeps up with the others with a third of the work it took, and stops for a moment far less often.
- **Sound in online events:** effects no longer start over, or stop short, when the game puts a wrong guess right.
- **Your presses reach the others sooner**, and the others' games guess your turns better, so they put less right.
- **A game that falls behind catches up smoothly**, a frame at a time, and what each player can hit stays the same on every screen while it does.
- **A new logo**, on the game, the launcher and the app.
- This version and the ones before it cannot play online together: update to play.

## v0.9.18 (2026-12-20)

- **Online races and Tagger's Tag stay together.** Everyone's game now plays the same tick on every screen, Mac, Windows, Linux and Android alike: a player pushed through a wall went one way on a Mac and another on Windows, and the games came apart.
- **Online events are up to four players, 60 times a second**, with no CPU racers. Several events can be on at once.
- **Smoother online play:** your presses are sent sooner on a good connection and a little earlier on a far one, and faster machines guess further ahead, so nobody waits.
- **When a player leaves an event, the others play on at full speed**, and if everyone else leaves you are the last player standing.
- **Tagger's Tag:** your tag's paint is shown at the top right, above your health, as it really is.
- **Bets:** `/bet MORE` raises the bet, and puts the clock back to 10 seconds if it was nearly up. `/bet` matches it. If nobody matches a raise, the bet falls back to the last one that was matched.
- **Online:** players' cash is over their heads beside their reputation. In events only names are shown.
- Fixed: the game crashing at the start of an event on Mac, Linux and Android, and on Windows on the way back from one; and having no control of your player after an event.
- This version and the ones before it cannot play online together: update to play.

## v0.9.17 (2026-12-20)

- **Online races and Tagger's Tag are one shared game now.** Everyone's game plays the same race, tick for tick, 120 times a second, with rollback: what you hit, and what hits you, is the same on every screen. Up to ten can race, at any frame rate from 60 to 480.
- **Online races:** under four racers, CPU racers fill the line. They are racers like any other: you can bump them and hit them with items.
- **Online Tagger's Tag** is played in the stage's own copy: nobody else is in it, there are no walkers or cars, and the cans are yours alone.
- **Online races:** Dogenzaka Hill and Kibogaoka Hill are three laps, and Kibogaoka Hill and Sky Dinosaurian Square have the story's cans.
- **Controllers** are read the same way on every system (SDL 3), the Steam Controller too.
- **Online:** the chat scrolls back with the mouse wheel or up and down while you type.
- DLSS and MetalFX are gone. macOS needs macOS 26.
- This version and the ones before it cannot play online together: update to play.

## v0.9.16 (2026-12-20)

- **Play on more than one device.** **Link** in the launcher: **Get a Code** on one device, type it on the other. Your story's saves and your online player are then the same on both, by themselves.
- **Discord shows your game:** the stage you are in, and online what you are doing and how many players the world has. A friend can press **Join** to come to you, or to watch the event you are in.
- **Online: your own graffiti from pictures.** Put pictures in `mods/graffiti`, one for each size, and they are what you spray online.
- **Online: the Rokkaku Expo Stadium site** has no fence across the corner of its yard, and the tower of the last fight stands there, with its rails to grind.
- **Online: `/color RED GREEN BLUE`** (each 0 to 255, or `/color random`) is the colour of your name: in the chat, over your head and on the map.
- **Online:** the pause screen's map shows the other players where they are now, and either trigger changes it for the map of the whole city, with everyone under the stage they are in.
- **Online:** a boost dash into another player knocks them down on macOS, Linux and Android too.
- **Online:** a backslash in the chat is a blank, where it drew the font's sheet across the screen.

## v0.9.15 (2026-12-19)

- **Android: touch controls made for the game.** Your left thumb only steers. Everything you do while skating is under your right thumb, around Jump: Boost, the two tricks, **Spray**, **Shuffle** and **Cam** (center camera). You can now shuffle while skating. The D-pad, free camera, next song, Back, Chat and Start are along the top.
- **Hide the HUD on a controller:** the right bumper does what **H** does, and Android has a **HUD** button. Set your own button under **Hide HUD** on the launcher's Controls page.
- The launcher's Controls page calls Slide **Shuffle**, as the game does.

## v0.9.14 (2026-12-19)

- **Online:** the Garage has only players in it: the gang no longer stands about.
- **Online:** `/who` says who is where, stage by stage, and `/help` is a short list of the commands.

## v0.9.13 (2026-12-19)

- **Online: /go STAGE** takes you to a stage of the world (`/go` lists them).
- **Online: /spectate** watches the event that is on, from behind its leader. A click or A is the next player, the free camera flies from there, and `/spectate` again takes you back.
- **Online:** nobody has a game over. With no health left you come back at the nearest start of the stage; in an event you are out of it.
- **Online:** you begin an event with all your health, no item and a fresh tag on your back.
- **Online:** a race begins from the track's own four places, shared when there are more racers, and nobody bumps into anyone until five seconds in. Bots are never in your way.
- **Online: Tagger's Tag** shows what your own tag has left, all the stage's cans are there when it begins, and a can taken is back in 15 seconds. `/tag STAGE` picks the stage; a game is ten minutes.
- **Online:** the map shows the other players of your stage, with their names.
- **Online:** an admin's `/goto` goes to a player in any stage. `/war` is gone: the game shows it all the time.

## v0.9.12 (2026-12-19)

- **Jet2 updates itself on macOS, Linux and Android**, as it does on Windows: when a new version is out, the launcher asks, installs it and starts again. Your saves and settings are kept. This version is the last you fetch yourself.
- **Android:** the first time, your phone asks you to let Jet2 install apps. An app you made with **Make Android App** is told of the new version: update Jet2 on your computer and make the app again.
- **Online:** the cans of a race are back 2 seconds after someone takes them, where it was two minutes.
- **Online:** a tag you finish for your gang pays you again after one minute, where it was thirty.

## v0.9.11 (2026-12-19)

- **Saves load again** on macOS, Linux and Android, where a save made in one session was not found in the next. Your save from an older version is found and kept.
- **One save folder on every system:** `save/JSRFDATA.SAV`. Custom music is in `mods/music` and saved graffiti in `mods/graffiti`; what you had is moved for you.
- **Sound effects are louder against the music**, as on an Xbox, and the whole mix has more headroom, so loud moments no longer press against the limiter. Turn your system's volume up a little.
- **European discs:** the subtitles of the scenes keep time with the picture.
- **Cutscene Bars:** a new setting in the launcher, to play the scenes without the black bars.
- **Touch Controls** (Android): a new setting in the launcher, to keep them off the screen while a gamepad is connected.
- **Xbox DSP:** a new setting in the launcher, 3D sound the way the Xbox did it.
- The launcher says what each setting does, at the bottom, as you change it.
- **Render Scale** above 100% is sharper: 200% was softer than it should be. It is 200%, 300% or 400% now.
- DLAA is out of the settings for now.
- A sound interface of many outputs gets stereo on Windows, where its side and rear outputs got sound nobody heard.
- **Online:** characters have new prices, and a gang's own character is its gang's alone.

## v0.9.10 (2026-12-18)

- **Sound Output:** a new setting, in the launcher and in Settings: Auto, Headphones, Stereo Speakers, 5.1 or 7.1. Auto goes by your sound device.
- **Headphones:** sound effects are placed all around you, ahead, behind and above, not only left to right.
- **5.1 and 7.1:** sound effects come from the speakers around you.
- **Italian**, with a European disc.
- A new game in French, German or Spanish no longer crashes.

## v0.9.9 (2026-12-18)

- **Online:** a bot that stands still does its own character's dance.

## v0.9.8 (2026-12-18)

- **Hide the HUD:** H hides the names over other players, a second press hides the HUD instead, a third hides both, and a fourth brings it all back.
- **Online:** other players are no longer locked on to outside an event, so the crosshair stays off them in the world.

## v0.9.7 (2026-12-18)

- **Widescreen HUD:** on any wide screen, 16:10 to 32:9, the HUD sits at the edges of the screen instead of where a 4:3 picture would end. This covers the boost gauge, cans, score, tricks, race place and lap, and the online chat, cash and gang lines.
- **Race places past 4th** are drawn properly (12th, 23rd), where they showed scrambled icons.
- **Keyboard keys in menus:** while you play on the keyboard, every menu shows a line with your own keys for select, back and move. The Online menu shows your keys instead of pad buttons.
- **Resolutions:** the list is the common sizes of 4:3, 3:2, 16:10, 16:9, 21:9 and 32:9 that fit your screen, each marked with its shape, and your desktop's own size last.
- **macOS:** the download is now **Jet2.app** (open it instead of launcher), and macOS treats it as a game, for Game Mode in full screen. Your game files, settings and saves stay in the folder beside it.
- **macOS:** on a MacBook with a notch, the desktop resolution is the screen under the notch, so full screen is no longer squashed.
- **macOS:** MetalFX is in the launcher's anti-aliasing list.
- **macOS:** with VSync off the game no longer slows down and stutters when the window cannot be shown as fast as the game runs.
- **Online races:** the two Jet Dash tracks are gone; they were parts of Highway and Dogenzaka. Nine tracks are left.
- **Online races:** CPU racers no longer boost off the start line.
- **Online events** start 30 seconds after they are called, not 60.
- **Bets:** the game says `/bet AMOUNT`, since any amount you have can be bet.
- **Online** no longer shows the server's address when it cannot connect.
- **The X of the combo counter** is sharp.

## v0.9.6 (2026-12-17)

- **Cash:** everyone online starts with $0. Winning an event pays $100, plus $20 for every other player in it (CPU racers do not count), up to $300. Second place pays half of that when three or more players are in, and third about a quarter when four or more are. Everyone else who finishes a race against other players gets $20, and so does everyone in a Tagger's Tag but the first one out. Finishing a tag for your gang pays $1 per can it takes (the same tag pays you again after 30 minutes). `/cash` says what you have.
- **Characters and graffiti are bought:** everyone starts as their gang's own character (Poison Jam, Immortals or Noise Tank) with their gang's own graffiti. Every other character ($200 to $3500) is bought in the character select, every other graffiti ($25 to $260) in the Garage's graffiti menu. What you buy is yours in any gang.
- **Bets:** while an event is gathering, `/bet 200` bets on yourself and `/bet` matches the open bet. The best-placed bettor takes the pot.
- **Tagger's Tag:** `/tag` starts one in a random stage, `/tag dogenzaka` in that one. It plays as in VS mode: spray the tag on another player's back until it is full and they are out; the last one in wins. Nobody can leave the stage while they are in; whoever is tagged out goes straight back to the world and keeps their place, prize and bet.
- **Events use the VS mode's own HUD,** and City Rush is three laps on the six VS tracks, as in VS mode.
- **Reputation:** the number over every player's name. +10 for winning an event against another player, plus your gang's share of the world (38% is +38), plus 10 for every stage your gang holds completely.
- **Players are solid, as in VS mode:** every other skater, bots included, can be bumped into, and a boost dash knocks them down.
- **A new world:** the online world starts from zero with this version: no graffiti, no gangs, no players.
- **Characters:** Online now asks which of your characters to play, up to three, with **+ New character** under them. Each has its own gang, cash, reputation and unlocks.
- **What your gang starts as:** the Immortals corner and accelerate best but are the easiest to tag out; Poison Jam are the hardest to tag out in a Tagger's Tag; the Noise Tanks have the most health and lose the least speed uphill. Anyone can buy the others' skaters.
- **The Immortals' small graffiti** is their gold horn, not the orange face the disc gave them.
- **Your gang is for good:** a character picks its gang once, when it is made, and goes straight into the world as that gang's own skater. The skater select comes once you have bought another.
- **Blank walls:** a wall nobody has sprayed online is bare, without the story's rival graffiti on it. 
- **No saving online:** Save does nothing in the online world, so it cannot overwrite your story saves. Your cash, characters, graffiti and gang are kept by the server.
- **Fixed:** in an online City Rush, anyone in third place or lower got Invincibility from every item box. Each place now has its own mix of items, as in a four-player VS race.
- **Cans are shared:** a can someone picks up is gone for everyone until it comes back.
- **During an event** the world's graffiti cannot be sprayed and the gang war, cash and reputation are hidden.
- **Lock-on with free look** locks on to what you are looking at.
- **Nobody spawns inside another player.**
- **Fixed:** a crash a few seconds into an online race with about twenty or more skaters.
- **Removed:** the experimental Draw Whole Stage setting.
- **Crash logs** now name what wrote past its memory.

## v0.9.5 (2026-12-17)

- **Fixed:** online, your own graffiti showed as the plain default ones on your screen (everyone else saw the right ones) until you picked some in the Garage. You now see your gang's from the start.
- **Races start with no cans:** everyone on the start line of an online race has zero spray cans, whatever they were carrying.
- **Cleaner corner:** the gangs' scores online show only the colours, without the names; an arrow marks your own gang.
- **No tag counter online:** finishing a tag no longer shows the single-player count (like 42/42), which meant nothing in a shared world.

## v0.9.4 (2026-12-17)

- **Fixed:** changing character from the pause menu at a save point could crash the game, online and off.
- **Eleven races online:** **/race** now has every race in the game, not two. The six City Rush tracks (**expo**, **sewage**, **stadium**, **chuo**, **bottom**, **highway**), the story's race down Dogenzaka Hill (**dogenzaka**) and the Test Runs' Jet Dashes (**dogenzakadash**, **kibogaoka**, **dino**, **highwaydash**): each is one lap, or once from start to finish. **/race** alone takes any of them.
- **The game's own racers:** a race with fewer than four players is filled with the game's own CPU racers, the ones its versus races are run against. **/race 20**, or **/race chuo 20**, makes it twenty racers instead of four (up to 29). They are real players in the game: they take the route the game made for them, pick up items, throw bombs and go down when hit. One racer's game runs them (the one with the best connection; another takes over if that player leaves) and everyone in the race sees the same ones. They replace the recorded bots in races.
- **Items work in online races:** an item or a can that one player takes is gone for the others too, a mine one player lays is there for everyone, and a bomb or a mine that goes off at another player knocks that player down.
- **Smoother players:** other players and the bots of the world are now drawn where they were when they moved, not when the news of it happened to arrive, and the bots move between the recorded steps of their paths. The stutter of the free roam bots is gone.
- **Your graffiti, by gang:** the first time you go online in a gang you get a random graffiti of that gang for each size, so the walls aren't all the same one. What you pick after that is kept for that gang, and each gang remembers its own.
- **Save points are yours:** online, another player can no longer spray over your save point.
- **Fixed:** the gangs' scores in the corner no longer lie over the health gauge and the cans, and past the fence to Tsuzura Park in the Garage, turning left no longer drops you out of the world.
- **A crash log has everything:** the `-crashed` log now holds what the game and the player were doing in the seconds before, and the whole run's recording, so one file is enough to play a crash again.

## v0.9.3 (2026-12-16)

- **Fixed:** going from one area to another could crash the game or leave it loading forever. It happened mostly online, going into the parks and to the race tracks.
- **Race the bots:** if you'd be the only player in an online **/race**, up to three bots race you. They make room when another player joins.

## v0.9.2 (2026-12-16)

- **Graffiti Wars:** the online world is now fought over by three gangs, Poison Jam, the Immortals and the Noise Tanks, nonstop. Pick yours as you go online. Each has its own third of the graffiti of every size, and the others' are locked. Spray over the others' marks to take their territory.
- The upper right corner shows how much of the world, and of your stage, each gang holds. Players' names are in their gang's colour, and **/war** in the chat gives the score.
- Your gang and the graffiti you chose are kept on the server, so you come back to them.
- On the keyboard, the arrows and WASD work in the menu where you pick graffiti.
- **City Rush online:** type **/race** in the chat (or **/race expo**, **/race sewage**) to start a race for everyone. The others get a minute to join with **J** or **D-pad down**. It's two laps, and then you're back where you were.
- **The three parks are part of the online world:** Showa, Raden and Tsuzura Park each have a way in from the Garage, where the barriers and fences used to be, and a doorway of their own to skate out of.
- The pause screen tells players and bots apart: **ONLINE: 5 players, 30 bots**.
- The online world starts again from empty walls.
- **Update to play online:** older versions cannot connect.
- **Android:** the same native game and launcher as one app, for arm64 devices with Android 13 or newer and Vulkan 1.3, with touch controls and gamepads. **Make Android App** in the launcher makes it with your game inside: one file to copy to your phone.

## v0.9.1 (2026-12-16)

- **Free camera:** press **F9** or the left bumper to fly around the stage, and again to come back. Set your own button under **Free Camera** on the launcher's Controls page.
- **Missing buildings:** buildings you could see but the game left out are now drawn, on 12 stages.
- **Draw distance** and **Object Draw Distance** start at the original game's, and go up to 10000. **Draw Whole Stage** is off unless you turn it on, and marked experimental.
- **Fixed:** the top of a turnaround combo fell from 16x to 7x.
- **Vulkan** no longer drops to half the display's refresh rate when a frame is a little late.
- **Vulkan is the one renderer on Windows**, as on Linux: DirectX 11 and 12 are gone, with the launcher's Renderer setting. A graphics card with Vulkan 1.3 is needed. **DLAA** works on Vulkan now.
- **HDR** no longer has highlights: nothing is brighter than the game's normal white. HDR Peak, which was only for them, is gone from the settings.
- **Fixed:** the first X or Y trick on a rail could be the wrong one, such as an X trick when you pressed Y. It affected 17 of the 24 characters, Beat, Combo and Yoyo among them.
- **Fixed:** getting hit by rivals, cops and cars ignored how fast the hit was, so the wrong knockback could play, and you could keep skating through a hit or stop for no reason.
- **Fixed:** a rare crash as the music changed or stopped.
- **Fixed:** the trails of the skates and the ball, the throwing enemy's animations and a flickering light effect used the wrong data.
- **Fixed:** riding a wall or a half-pipe could, rarely, snap you to the wrong place or direction.

## v0.9.0 (2026-12-12)

- **Native 64-bit game** on Windows, and new **macOS** (Apple silicon, Metal) and **Linux / Steam Deck** builds, each its own download.
- **Fixed:** distant doors, windows and signs flickering between two looks as you move. Glass and window reflections far away now show as they should.
- **Fixed (macOS):** holding a key no longer brings up the accent picker and stalls the game.
- The launcher is one fixed size with larger text, and its Game page has **Music Volume**, **Effect Volume** and **Music Shuffle**. They are the same settings as in the game's menus.
- **F10** saves the next 90 frames to the `reports` folder, for problems that only show in motion. F12 reports list more about each texture.
- The game's maths no longer copies the Xbox CPU's rough reciprocals and square roots.
- The game is now `Jet2.exe` (`Jet2` on macOS and Linux) and the launcher is `launcher` everywhere. Updating on Windows removes the old `jsrf.exe`.
- Every build has Online.

## v0.8.7 (2026-12-09)

- **Clearer sound effects:** they're panned straight to your speakers or headphones, left to right, instead of going through the Xbox's filters that muffled everything. The HRTF setting is gone.
- Your character's voice and trick sounds move with you instead of staying behind.
- The echo in the sewers dies away as it should instead of ringing on for seconds.
- Classic mode is removed.

## v0.8.6 (2026-12-09)

- **Custom music:** fixed a buzz on songs that aren't 44.1 kHz, and songs are now converted without loss, so they sound like the original. The launcher converts new songs as soon as it opens, with the progress shown on the Play button.
- **Custom music Only** plays only your songs, with no game music in between, and plays nothing until you add one.
- Cleaner sound effects: less harsh hiss and fizz.
- Loud moments no longer distort.

## v0.8.5 (2026-12-09)

- **Freelook** choices are now **Off**, **On** (recenters, the default) and **On (No Recentering)**.
- **Fixed:** with HDR on, lowering HDR HUD Brightness darkened the whole picture behind the pause menu.

## v0.8.4 (2026-12-09)

- **Freelook** is one setting: Off, On, or On w/ Recentering (the default). On keeps the camera where you point it, on rails and walls too. Recentering waits half a second, then swings back behind you in half a second. Camera Mode is gone.
- **Stick Sensitivity** and **Stick Dead Zone** settings. The dead zone is round and covers both sticks.
- The settings menu is grouped into Controls, Audio, Display and Graphics and uses the whole screen. Only Display and Graphics settings show the game behind the menu.
- **HDR Brightness** goes from 50 to 500 in steps of 10 (default 200). **HDR Peak** is Auto or 400 to 10000 nits in steps of 100. Its test square sits at the right edge and shows for 4 seconds after a change. HDR Highlights and HDR Colour are removed.
- Custom music sounds cleaner, and converting songs no longer slows the game. Your songs are converted again on the first start.
- Steadier sound when the PC is busy or the game is behind another window.
- **Fixed:** a light line over the black bars in cutscenes.
- **Fixed:** the game could stay frozen after alt-tabbing.
- **Crash reports:** a crash leaves a `-crashed` log and a crash dump in the `logs` folder, and no log is written over. Each run also records your input there (`.jsrfinput`), so a bug can be played back. If the game crashes, please send all three.

## v0.8.3 (2026-12-08)

- **Logs are kept:** each start moves the last `jsrf.log` into a `logs` folder (the newest 50 are kept).

## v0.8.2 (2026-12-08)

- **HDR Peak** setting with a calibration screen: lower it until the small square in the middle just shows, then raise it one step.
- **HDR Highlights:** 2x to 20x, or Off.
- **HDR HUD Brightness:** a separate brightness for the HUD and menus.
- **HDR Colour:** Vivid uses a wider colour range.
- Bright lights roll off smoothly instead of clipping, and dark gradients band less.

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
