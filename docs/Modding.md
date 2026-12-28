# Modding MonkeyWars

A mod replaces files of the installed game packs. It lives in `mods/<mod-id>/` in your user folder (`user/` beside the
program in a portable setup). A mod id holds only `a-z`, `0-9`, `_` and `-`.

## Choosing a mod

The mod is the saved `fs_game` setting, and an empty one turns mods off. `+set fs_game <mod-id>` picks a mod for one
run. **Options -> Mods** lists the additive packs and the active mod. It installs and switches nothing. **Refresh**
builds the packs of new ROMs in `roms/`, takes the packs added to `packs/` and reads the mod files again, with no
restart. A pack that was removed stays loaded until the game restarts.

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

## Additive packs

An additive pack is `packs/<pack>/<pack>.rompack` or `.modpak` in your user folder. It adds arenas and characters,
needs no selection and is listed under **Mods**. A `.rompack` is made from a cartridge of your own and must not be
passed on. A `.modpak` holds original work and may be shared. No other folder is read for them, and a pack in `mods/`
is refused. The archive is a stored (uncompressed) ZIP, alone in its folder. Folder, file name, `id` in
`data/<pack>/pack.json` and the second part of every archive path are the same word, as in
`levels/fixture/yard/level.json`.

Packs are read at start, in order of their id, and mounted over the game editions. **Refresh** reads those added
since and puts them after the ones already held. A pack is refused, with its
name, the file and the reason on stderr, when it holds a path that the game or another pack holds, or when `pack.json`
(`motech.pack/1`) or `data/<pack>/cues.json` is missing or wrong as a whole. One entry that does not fit is hidden
alone, with its reason on stderr: it is malformed, misses a file, shares its id or order with an earlier one, is not
answered for by the cue table or does not load. An unlock step skips a hidden entry, and a list whose open entries are
all hidden opens its first one. Arenas have no fixed limit. An arena is named `<pack>:<arena>`, such as `fixture:yard`.
[ArenaModes.md](ArenaModes.md) lists the modes it may play.

**Options -> Cheats** has a tab for Rage Wars and one for each additive pack with characters or weapons, where
[Unlock All](PackCharacters.md) turns for that pack alone and holds at once.

[ModPackStandard.md](ModPackStandard.md) is the full standard of the characters, weapons and levels of a pack.

### Arena geometry

Each node with a mesh in an arena's `level.glb` must name `extras.variation`: the number of the image its materials
show, or -1 to run through all. A node is placed by `matrix` alone, never by `translation`, `rotation` or `scale`, and
has at most one parent. A broken node tree hides the arena.

A metre is 50 game units. A fighter is 3.69 metres tall, 1.64 wide and steps up 0.61. Build doors, gaps and stairs for
that body.

### Ladders

A surface of `level.json` with `"climb": true` is a wall to climb: a fighter who walks into an upright face of it climbs,
and steps off over its top. The faces look at the climber, and the floor above ends flush with the top of the ladder.
`ladders` lists the ones that bots take, each with the floor before its foot and the floor behind its head in metres. Both
must lie on the navmesh, or the arena is refused.

```json
"surfaces": [{"solid": true}, {"solid": true, "climb": true}],
"ladders": [{"foot": [4, 0, 2], "head": [4, 6, -1]}]
```

### Teleporters and springs

`teleporters` and `springs` of `level.json` list the pads of an arena, at most 32 of each. The feet of a fighter trigger a
pad inside the box from `low` to `high`, so the box starts a little under the floor. Lengths are in metres and `yaw` is in
radians, as for a start.

```json
"teleporters": [{"low": [4, -0.5, 4], "high": [6, 1.5, 6], "destination": [25, 6, 5], "yaw": 1.57}],
"springs": [{"low": [4, -0.5, 14], "high": [6, 1.5, 16], "landing": [5, 6, 25], "rise": 0.5}]
```

A teleporter takes a fighter who enters its box to `destination`, looking along `yaw` and at the same speed. A fighter who
arrives or starts in a box has to leave it first, so two teleporters may lead onto each other. The level cue `portal` is
its sound, and an arena without that cue has the teleporter sound of the game.

A spring throws a fighter who stands in its box to `landing`. `rise` is how far the top of the flight stands over the
higher end of it, and is above zero. The game works out the throw from its own gravity, so a fighter who touches nothing on
the way lands there from any part of the box.

Bots take both. The floor under the middle of each box and the place a pad leads to must lie on the navmesh, and that place
lies outside the box, or the arena is refused.

### Camera tour

`camera-tour.json` flies the camera before the match. It ends after one pass, or on the click or the confirm that ends the
camera of a cartridge level. A stick or any other button does not end it. The log names its start, `showcase: intro started`.

### Music, characters and pickups

A pack may bring [music for its arenas](Modding/ArenaMusic.md), add [characters](PackCharacters.md) and dress the
[pickups](Modding/PickupAndItemStandard.md) of a match.

### Pack bosses

A pack may add bosses, each with its arena, the camera pan before it, weak points, attacks and phases.
[PackBosses.md](PackBosses.md) describes the file.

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

`examples/mods/Arcade` shows the folder and `mod.json`. Its asset files use an older layout that the game no longer
reads, so they replace nothing.
