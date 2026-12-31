# Modding MonkeyWars

A mod replaces files of the installed game packs. It lives in `mods/<mod-id>/` in your user folder (`user/` beside the
program in a portable setup). A mod id holds only `a-z`, `0-9`, `_` and `-`.

## Choosing a mod

The mod is the saved `fs_game` setting, and an empty one turns mods off. `+set fs_game <mod-id>` picks a mod for one
run.

**Options -> Content Options -> Mods & Expansions** lists the installed additive packs and mods, each with **ON** or
**OFF**, and nothing that the game has built in. A turn takes effect at once, with no restart, and no file on the disk
changes. One mod is on at a time, any number of packs is. While a match plays the rows are greyed.

**Refresh** builds the packs of new ROMs in `roms/`, takes the packs added to `packs/` and reads the mod files again, with
no restart. A pack that was removed stays loaded until the game restarts.

## Progress

A mod that changes the rules keeps the progress of its players in the save files of MonkeyWars and never writes to a Controller
Pak. It starts from a copy of the player on the pak. A mod with cosmetic files alone plays on with that player. See
[Games on MonkeyWars](Games.md).

## Search order

A mod file has the path of the file it replaces. It is a loose file in the mod folder or an entry of a `.pk3` archive
there, stored uncompressed (`zip -0`). The first match wins:

1. Loose files in `mods/<mod-id>/`
2. `.pk3` archives there, in reverse filename order (`20.pk3` overrides `10.pk3`)
3. Loose files in `overrides/ragewars/`, with or without a mod
4. The additive packs in `packs/` and the game packs in `games/ragewars/`, which never hold the same path

## Paths

The game packs show the layout. Some paths a mod can replace, each in the format of the file it replaces:

| Path | Content |
|---|---|
| `models/NNNN.glb`, `models/NNNN_VV.glb` | a model and its variants |
| `textures/ui/<name>.png` | menu and HUD pictures |
| `textures/world/<frame>_<palette>.png` | world textures |
| `textures/world/<frame>_<palette>_normal.png` | the normal map of that texture, which the game packs may lack |
| `audio/sfx/<id>.wav` | sound effects, the id as eight hex digits |
| `levels/NNNN/` | the files of one level |

A normal map adds relief to a world texture: a PNG of the same shape, in tangent space with green up the image, where
128 128 255 is flat. It shows on level surfaces, items and menu models while level lighting is Dynamic and bump maps
are on, never on the weapon in the hand.

A material whose `extras.variations` lists several images shows each for `extras.frame_ticks` game frames when it runs
through them. Set `extras.interp` to say how one passes to the next:

| `interp` | Meaning |
|---|---|
| `"auto"`, or no member | follows **Texture Animation** in the video options (`r_texAnimInterp`) |
| `"blend"` | always fades into the next image: liquids, energy, organic skins |
| `"step"` | always shows one whole image at a time: counters, blinking lights, sprite flips |

Any other value is refused, and so is a mode on a material with no image. A draw that names one image shows it whole.

## Achievements

A mod and an additive pack may bring achievements of their own in `data/<id>/achievements.json`, with the mod id or the pack id. The
file is data alone, and `examples/mods/Arcade` holds one:

```json
{
  "game": "arcade",
  "achievements": [
    {"id": "arcade.first_win", "name": "INSERT COIN", "goal": "WIN A MATCH WITH THIS MOD",
     "badge": "textures/arcade/first_win.png", "metal": "bronze", "counter": "match.wins", "target": 1}
  ]
}
```

| Member | Meaning |
|---|---|
| `game` | the mod id or the pack id |
| `id` | that word, a dot and a name of your choice |
| `name`, `goal` | what the player reads. The menus show capitals |
| `badge` | the path of a PNG in the mod or pack, best `textures/<id>/<name>.png` and 32 by 32. The game puts it on a metal octagon. Clear parts show the enamel. It may be left out |
| `metal` | the rim: `bronze`, `steel` or `gold` |
| `model` | the path of a GLB, `models/<name>.glb`, in place of the octagon plate. It may be left out |
| `counter`, `target` | the counter that unlocks it, and the value it has to reach |

The game counts these for a mod while it is active, and for a pack when a match uses its arena or a fighter of it:

| Counter | Counts |
|---|---|
| `match.played`, `match.wins`, `match.kills` | the finished matches, the wins and the kills in them |
| `trials.floor` | the highest floor of a run through a Trials map of the pack |

No text holds a quote, a backslash or a control character. A file with one wrong entry is left out as a whole, with the reason on
stderr. The progress is kept in
`achievements/player-<NAME>.json` in the user folder, one file for each player, and stays there when the mod is gone. Nothing of it
goes to a Controller Pak. New awards show on the results screen, and all of them under **Honors**, **Player Awards**.

## Additive packs

An additive pack is `packs/<pack>/<pack>.rompack` or `.modpak` in your user folder. It adds arenas and characters,
is on until you turn it off under **Mods & Expansions**. A `.rompack` is made from a cartridge of your own and must not be
passed on. A `.modpak` holds original work and may be shared. No other folder is read for them, and a pack in `mods/`
is refused. The archive is a stored (uncompressed) ZIP, alone in its folder. Folder, file name, `id` in
`data/<pack>/pack.json` and the second part of every archive path are the same word, as in
`levels/fixture/yard/level.json`.

Packs are read at start, in order of their id, and mounted over the game editions. **Refresh** reads those added
since and puts them after the ones already held. A pack that is off is read too and keeps its numbers, and no menu, random
draw or console name reaches its arenas, characters and weapons. The choice is the saved setting `pack.<pack>`, 1 or 0,
with a dot for each `-` of the id. A pack is refused, with its
name, the file and the reason on stderr, when it holds a path that the game or another pack holds, or when `pack.json`
(`motech.pack/1`) or `data/<pack>/cues.json` is missing or wrong as a whole. One entry that does not fit is hidden
alone, with its reason on stderr: it is malformed, misses a file, shares its id or order with an earlier one, is not
answered for by the cue table or does not load. An unlock step skips a hidden entry, and a list whose open entries are
all hidden opens its first one. Arenas have no fixed limit. An arena is named `<pack>:<arena>`, such as `fixture:yard`.
[ArenaModes.md](ArenaModes.md) lists the modes it may play.

**Options -> Cheats** has a tab for Rage Wars and one for each additive pack with characters or weapons, where
[Unlock All](PackCharacters.md) turns for that pack alone and holds at once.

[ModPackStandard.md](ModPackStandard.md) is the full standard of the characters, weapons and levels of a pack.

### Pack arenas

[PackArenas.md](PackArenas.md) says how an arena is measured, what a static arena holds and how it names its camera tour.

### Music, characters and pickups

A pack may bring [music for its arenas](Modding/ArenaMusic.md), add [characters](PackCharacters.md) and dress the
[pickups](Modding/PickupAndItemStandard.md) of a match.

## Gameplay and cosmetic files

Players of one match need the same gameplay files. Textures, images, fonts, sounds, music, interface data and a level's
light and sky are cosmetic. Everything else is gameplay: levels, collision, navigation, models, weapons and rules. Keep
pictures and sounds of your own in `overrides/ragewars/`, where a normal server accepts them. A gameplay file there
keeps you out of every match that lacks it. The console command `content` prints one digest of each part for every
mounted pack. [ContentAndNetplayContract.md](ContentAndNetplayContract.md) states the rules in full.

## Manifest (`mod.json`)

An optional `mod.json` at the root of the mod folder names the mod in the menu:

```json
{
  "name": "Arcade",
  "version": "1.1"
}
```

`version` must be the string `"1.1"` and `name`, when present, printable text. Without `mod.json` the menu shows the
folder name. A mod whose `mod.json` is not valid is left out of the menu, and the log says why.

## Level lighting overlays

Level Lighting set to Dynamic lights an arena by `levels/NNNN/lights.json` and `atmosphere.json` beside it. The game
holds a pair for each of the 36 arenas in `code/assets/overlays/levels`, and a mod file of the same path takes its
place. Ship both files or neither. `code/assets/schemas` states the formats. Lengths are in metres, at 50 world
units a metre.

The shipped pairs hold a sun and a fill and no lamp. A lamp of yours should stand at a source that the level shows. The
brightness comes from these files alone. A textured surface keeps the hue of its original light, and takes less
`ambient` where the original was dark. The game balances every rig: `ambient` counts up to 0.28 brightness, and no
surface shows more than 0.82. Under a dull, nearly colourless sky a directional light turns weak and takes the hue of
the sky, and a lamp shines 12 metres at most. A self lit surface, whose colour has no shade term, takes only the
atmosphere.

A level with a light profile and baked light takes these in place of `lights.json`: `levels/ragewars-light/NNNN/` holds
`light-profile.json`, `baked-light.json`, `baked-light.bin` and `light-probes.bin`, and `textures/ragewars-light/` the
images they name. The bake belongs to one profile by its sha256, and a level whose two files do not fit stops the game
at load. No lamp is drawn.

The ROM import writes the light of the 36 levels to `games/ragewars/ragewars-light.pk3`, from the files in `code/assets/light` and
the walls of your own cartridge. It stands below every other layer, so files of the same paths in an override, a mod or a pack win.
Do not edit that pack: the game makes it again after an update.

## Sample mod

`examples/mods/Arcade` shows the folder, `mod.json` and the two achievements of the mod with their badges. Its other files use an
older layout that the game no longer reads, so they replace nothing.
