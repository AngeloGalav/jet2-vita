# Modding Jet2

Everything goes in the `mods` folder beside the launcher. The launcher's **Mods** page opens each folder. The Android app has no Mods page, but it still shows other players' skins, graffiti and models online.

| Folder | What goes in it | Online |
|---|---|---|
| `mods/skins` | Your character's pictures, painted over | Everyone sees them |
| `mods/characters` | Character mods (GameBanana etc.) | Everyone sees them, if they fit (below) |
| `mods/graffiti` | `ss.png`, `s.png`, `m.png`, `l.png`, `xl.png` | Everyone sees them |
| `mods/music` | `.mp3`, `.flac`, `.wav` | Only you |
| anything else | Any file that replaces the game's own | Only you |

Restart the game after changing mods. Skins are the exception: they reload while you play.


## Skins

1. **Mods → Skins** in the launcher. It writes every character's pictures to `mods/skins/<Character>/1.png`, `2.png` and so on.
2. Paint over them in any image editor and keep the same file names and size. Up to 4096 pixels a side works.
3. Play. Other players get your skin at 512 by 512.

A character with a new model from `mods/characters` doesn't take skins. A repaint does.


## Character mods

Drop the mod in `mods/characters`. A `.zip`, `.7z` or `.rar` is unpacked by itself when the launcher starts, and when you press **Play**. Folder names don't matter. Each file replaces the game file of the same name: `PJam.dat` replaces Poison Jam, `Beat.dat` replaces Beat. Renamed files such as `VENOMpv_p_jam.dat` are matched by the end of their name.

If two mods replace the same file, the first one in alphabetical order wins and the other is left out. `jsrf.log` says which.

There are two kinds of character mod:

- **Repaint:** the same model with new pictures. Everyone online sees it, the same way they see a skin.
- **New model:** everyone online sees it too, as long as all of these are true:
  - It keeps the character's skeleton: the same bones, in the same order. The other players' games animate it with their own copy of the character's animations, so only the `.dat` is sent, never the `.bin`.
  - It has every model piece the original has.
  - The `.dat` is 4 MB or less.
  - It passes the safety check. This refuses any file that could make the game read or write outside it, which protects every player who downloads it.

A model that fails any of these still works for you. Other players just see the normal character. `jsrf.log` says why, in a line starting `skins: ... can't be shown online:`.

Other limits:

- Up to 12 different players' models show at once. Anyone beyond that appears as their normal character until a slot frees up.
- Voice files (`pv_*.dat`) are only for you.
- Every GameBanana character model we tested (70 of them) fits.


## Graffiti

Put `ss.png`, `s.png`, `m.png`, `l.png` and `xl.png` in `mods/graffiti`. They are used in the story and online. Sizes:

| File | Size |
|---|---|
| `ss.png`, `s.png` | 128 × 128 |
| `m.png` | 384 × 256 |
| `l.png` | 512 × 256 |
| `xl.png` | 1024 × 256 |

A picture of another size is scaled to fit, whole. Leave a file out to keep the game's graffiti for that size. Files over 8 MB or 4096 pixels a side are left out.


## Music

Put songs in `mods/music`. **Game → Custom Music** in the launcher plays them alongside the game's songs, or on their own. **N** or a click of the right stick skips a song.


## Other files

Any other file under `mods` replaces the game file with the same name: stages, sounds, menus, anything on the disc. If a name is in more than one disc folder, give the path from `Media` on, for example `mods/x/Media/Sounds/SE/pv_rapid.dat`. These only change your own game.


## When something doesn't work

Look in `jsrf.log`, beside the game. Lines starting `mods:`, `skins:` and `graffiti:` say what was used, what was left out, and why.
