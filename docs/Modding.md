# Modding MonkeyWars

A mod replaces files of the installed game packs. It lives in `mods/<mod-id>/` in your user folder (`user/` beside the
program in a portable setup). A mod id holds only `a-z`, `0-9`, `_` and `-`.

## Choosing a mod

The mod is the saved `fs_game` setting, and an empty one turns mods off. `+set fs_game <mod-id>` picks a mod for one
run.

**Options -> Content Options -> Content Packs** lists Rage Wars, which is always on, then the installed additive packs and mods,
each with **ON** or **OFF**. A press on a row opens a page with the number of characters, weapons and levels the pack brings. A
mod replaces files and brings none. A turn to the side takes effect at once, with no restart, and no file on the disk
changes. One mod is on at a time, any number of packs is. While a match plays the rows of the packs and mods are greyed.

**ADD CONTENT** under the list adds ROMs from any folder, with no restart. Mark the files, and each one is named: new, already
installed, another edition or revision, incomplete, damaged or not known. Every edition of Rage Wars adds to the one Rage Wars pack.
Your ROM files are only read. The music is silent while the installer is open. It works from the pause of a match too
(**Options -> Content Options**), and the new packs are loaded once the match or the run is over and a menu is up. A pack that was
installed before and is installed again is read at the next start.

A new ROM in `roms/` is installed at the next start, see [the ROM folder](Launchers.md#the-rom-folder). Packs added to `packs/` and
changed mod files are read at the next start too, or as soon as any pack or mod is turned on or off. A pack that was removed
stays loaded until the game restarts.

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

A material can [run through several images](Modding/AnimatedMaterials.md).

## Achievements

A mod and an additive pack may bring [achievements](Modding/Achievements.md) of their own.

## Additive packs

An additive pack is `packs/<pack>/<pack>.rompack` or `.modpak` in your user folder. It adds arenas and characters,
is on until you turn it off under **Content Packs**. A `.rompack` is made from a cartridge of your own and must not be
passed on. A `.modpak` holds original work and may be shared. No other folder is read for them, and a pack in `mods/`
is refused. The archive is a stored (uncompressed) ZIP, alone in its folder. Folder, file name, `id` in
`data/<pack>/pack.json` and the second part of every archive path are the same word, as in
`levels/fixture/yard/level.json`.

Packs are read at start, in order of their id, and mounted over the game editions. A turn of any pack or
mod reads those added since and puts them after the ones already held. A pack that is off is read too and keeps its
numbers, and no menu, random draw or console name reaches its arenas, characters and weapons. The choice is the saved setting `pack.<pack>`, 1 or 0,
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

The [Arcade mod](https://github.com/MoAttic/MoAExampleMods/tree/main/examples/mods/Arcade) in MoAExampleMods shows the
folder, `mod.json` and the two achievements of the mod with their badges. Copy that folder to `mods/Arcade`.
