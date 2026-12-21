# Modding Jet2

Everything goes in the `mods` folder beside the launcher. The launcher's **Mods** page opens each folder.

**Android:** on the **Mods** page, **Add Files** puts a mod, graffiti or songs in, and **All Mods** opens the folder in the phone's Files app, where you can delete them.

| Folder | What goes in it | Format | Online |
|---|---|---|---|
| `mods/skins` | Your character's pictures, painted over | `.png` | Everyone sees them |
| `mods/characters` | Character mods | the game's `.dat` / `.bin` | Everyone sees them, if they fit (below) |
| `mods/graffiti` | Your own graffiti | `.png` | Everyone sees them |
| `mods/music` | Your own songs | `.mp3`, `.flac`, `.wav` | Only you |
| any other folder | Any game file, replaced | the game's own | Only you |

Restart the game after changing mods. Skins are the exception: they reload while you play.


## Finding the game's file names

The game's files are in the `game` folder beside the launcher. Everything you can replace is under `game/Media`:

| Folder | What's in it |
|---|---|
| `game/Media/Player` | The characters: `<Name>.dat` is the model and its pictures, `<Name>.bin` its moves |
| `game/Media/Sounds/SE` | Sound effects and voices: `pv_<name>.dat` is a character's voice |
| `game/Media` (the rest) | Stages, menus, graffiti, everything else |

A mod file replaces the game file with the same name. Upper or lower case doesn't matter.


## Characters and their files

| Character | Model | Moves | Voice | Skins folder |
|---|---|---|---|---|
| Beat | `Beat.dat` | `Beat.bin` | `pv_beat.dat` | `Beat` |
| Corn | `Corn.dat` | `Corn.bin` | `pv_corn.dat` | `Corn` |
| Gum | `Gum.dat` | `Gum.bin` | `pv_gum.dat` | `Gum` |
| Combo | `Combo.dat` | `Combo.bin` | `pv_combo.dat` | `Combo` |
| Rhyth | `Bis.dat` | `Bis.bin` | `pv_rhyth.dat` | `Rhyth` |
| Soda | `soda.dat` | `soda.bin` | `pv_soda.dat` | `Soda` |
| Yoyo | `Yoyo.dat` | `Yoyo.bin` | `pv_yoyo.dat` | `Yoyo` |
| NT-3000 | `YoyoB.dat` | `YoyoB.bin` | `pv_yoyob.dat` | `NT-3000` |
| Garam | `Galam.dat` | `Galam.bin` | `pv_garam.dat` | `Garam` |
| Boogie | `Sugar.dat` | `Sugar.bin` | `pv_boog.dat` | `Boogie` |
| Cube | `Cube.dat` | `Cube.bin` | `pv_cube.dat` | `Cube` |
| Love Shockers | `LShocker.dat` | `LShocker.bin` | `pv_shock.dat` | `Love Shockers` |
| Poison Jam | `PJam.dat` | `PJam.bin` | `pv_p_jam.dat` | `Poison Jam` |
| Noise Tanks | `NTank.dat` | `NTank.bin` | `pv_noise.dat` | `Noise Tank` |
| Immortals | `Immortal.dat` | `Immortal.bin` | `pv_immo.dat` | `Immortals` |
| Doom Riders | `HellMets.dat` | `HellMets.bin` | `pv_doom.dat` | `Doom Riders` |
| Rapid 99 | `rapid99.dat` | `rapid99.bin` | `pv_rapid.dat` | `Rapid 99` |
| Pots | `pots.dat` | `pots.bin` | `pv_pots.dat` | `Pots` |
| Gouji | `Gouji.dat` | `Gouji.bin` | `pv_gouji.dat` | `Gouji` |
| Roboy | `typea.dat` | `typea.bin` | `pv_roboy.dat` | `Roboy` |
| Clutch | `Clutch.dat` | `Clutch.bin` | `pv_clut.dat` | `Clutch` |
| Jazz | `Jazz.dat` | `Jazz.bin` | `pv_jazz.dat` | `Jazz` |
| A.KU.MU | `TypeB.dat` | `TypeB.bin` | `pv_akumu.dat` | `A.KU.MU` |
| Zero Beat | `ZeroBeat.dat` | `ZeroBeat.bin` | `pv_zbeat.dat` | `Zero Beat` |

So a mod with `PJam.dat` in it is a Poison Jam mod, and one with `Bis.dat` is a Rhyth mod.


## Skins

1. **Mods → Skins** in the launcher. It writes every character's pictures to `mods/skins/<Skins folder>/1.png`, `2.png` and so on, using the folder names in the table above.
2. Open them in any image editor (Photoshop, GIMP, Krita, Paint.NET...) and paint over them. Keep the file name. Save as `.png`. Any size up to 4096 pixels a side works; the original size is safest, because the picture wraps around the model the same way.
3. Play. You see your skin straight away, even while playing. Other players get it at 512 by 512.

A picture you haven't changed is ignored. A character with a new model from `mods/characters` doesn't take skins; a repaint does.


## Character mods

### Installing one

Drop the mod in `mods/characters`, as it came: a `.zip`, `.7z` or `.rar` is unpacked by itself when the launcher starts and when you press **Play**. Folders inside don't matter; the game looks at the file names only.

A character mod is usually two or three files from the table above:

- `<Name>.dat`: the model and its pictures. This is the one that changes how the character looks.
- `<Name>.bin`: the moves. Only some mods have one.
- `pv_<name>.dat`: the voice. Only some mods have one.

Renamed files such as `VENOMpv_p_jam.dat` or `GOTHBis.dat` are matched by the end of their name.

If two mods replace the same file, the first one in alphabetical order of their paths wins and the other is left out, with its `.bin` too. `jsrf.log` says which.

### What other players see

- **A repaint** (the same model, new pictures): everyone online sees it, the same way they see a skin.
- **A new model**: everyone online sees it too, as long as all of these are true:
  - It keeps the character's skeleton: the same bones, in the same order. The other players' games move it with their own copy of the character's `.bin`, so only the `.dat` is sent.
  - It has every model piece the original has.
  - The `.dat` is 4 MB or less.
  - It passes the safety check. This refuses any file that could make the game read or write outside it, which protects every player who downloads it.

A model that fails any of these still works for you. Other players just see the normal character. `jsrf.log` says why, in a line starting `skins: ... can't be shown online:`.

Also:

- Up to 12 different players' models show at once. Anyone beyond that appears as their normal character until a slot frees up.
- Voices and `.bin` files are only for you.
- To be seen in a mod online you have to play that character online. New online players start as Poison Jam; Roboy in the Garage sells the others.
- Every GameBanana character model we tried (70 of them) fits.

### Making one

The `.dat` is the game's own Xbox format: the model, its bones and its pictures (DXT1 or DXT3) in one file. The GameBanana mods are made with the **JSRF ModTool**. Start from the original file in `game/Media/Player`, change it, and save it under the same name. Keep the bones as they are if you want other players to see it.

For new pictures only, a skin is easier: no tools, and it works on top of any repaint.


## Graffiti

Put any of these `.png` files in `mods/graffiti`. They are used in the story and online.

| File | Picture size |
|---|---|
| `ss.png` | 128 × 128 |
| `s.png` | 128 × 128 |
| `m.png` | 384 × 256 |
| `l.png` | 512 × 256 |
| `xl.png` | 1024 × 256 |

A picture of another size is scaled to fit, whole. Transparent parts stay transparent. Leave a file out to keep the game's graffiti for that size. Files over 8 MB or 4096 pixels a side are left out.


## Music

Put `.mp3`, `.flac` or `.wav` files in `mods/music`. **Game → Custom Music** in the launcher plays them alongside the game's songs, or on their own. **N** or a click of the right stick skips a song.


## Any other game file

Copy the file's name from `game/Media`, put your version in a folder of its own under `mods` (for example `mods/my stage/`), and it replaces the original. If the same name is in more than one folder of `game/Media`, copy the folders from `Media` on: `mods/my sounds/Media/Sounds/SE/pv_rapid.dat`. These only change your own game.


## When something doesn't work

Look in `jsrf.log`, beside the game:

- `mods: X in place of the disc's Y`: the mod file was used.
- `mods: X is left out`: another mod has that file already.
- `skins: ...`: what a skin or a character mod is, and why a model isn't shown online.
- `graffiti: ...`: which graffiti pictures were used, or why not.

A file that isn't named in a `mods:` line has a name the game doesn't have: check it against `game/Media`.
