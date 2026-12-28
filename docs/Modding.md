# Modding MonkeyWars

A mod replaces files of the installed game packs. It lives in `mods/<mod-id>/` in your user folder (`user/` beside the
program in a portable setup). A mod id holds only `a-z`, `0-9`, `_` and `-`.

## Choosing a mod

**Options -> Mods** shows the active mod. Changing it remounts the packs at once, **Rescan** reads `mods` again and
**Vanilla** turns mods off. The choice is the saved `fs_game` setting. `+set fs_game <mod-id>` picks a mod for one run.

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

## Additive packs

An additive pack is `packs/<pack>/<pack>.rompack` or `.modpak` in your user folder. It adds arenas and characters,
needs no selection and is not listed under **Mods**. A `.rompack` is made from a cartridge of your own and must not be
passed on. A `.modpak` holds original work and may be shared. No other folder is read for them, and a pack in `mods/`
is refused. The archive is a stored (uncompressed) ZIP, alone in its folder. Folder, file name, `id` in
`data/<pack>/pack.json` and the second part of every archive path are the same word, as in
`levels/fixture/yard/level.json`.

Packs are read once at start, in order of their id, and mounted over the game editions. A pack is refused, with its
name, the file and the reason on stderr, when it holds a path that the game or another pack holds, or when `pack.json`
(`motech.pack/2`) or `data/<pack>/cue-table.json` is missing or wrong as a whole. One entry that does not fit is hidden
alone, with its reason on stderr: it is malformed, misses a file, shares its id or order with an earlier one, is not
answered for by the cue table or does not load. An unlock step skips a hidden entry, and a list whose open entries are
all hidden opens its first one. Arenas have no fixed limit. An arena is named `<pack>:<arena>`, such as `fixture:yard`.

### Arena geometry

Each drawn node (one with a mesh) of an arena's `level.glb` must name `extras.variation`: the number of the image its
materials show, or -1 to run through all. There is no default. A node is placed by `matrix` alone, never by
`translation`, `rotation` or `scale`, and has at most one parent. A broken node tree hides the arena, and the log line
says why.

### Arena music

An arena entry of `pack.json` may list its own tracks as `music`. Each match start picks one at random and plays it in
a loop. An arena without `music` plays the arena music of the game.

```json
"music": [
  {"path": "music/fixture/yard-1.mid", "gain": 0.5, "fade_ms": 1000},
  {"path": "music/fixture/yard-2.mid", "gain": 0.4, "fade_ms": 1000}
]
```

`gain` is the volume from 0 to 1, and `fade_ms` is how long the track fades out when another follows. A track is a
standard MIDI file. All tracks of a pack play on its own instruments: `data/<pack>/music.bin` holds them in the form of
`data/music/bank.bin` of the game packs, and `audio/<pack>/music/<id>.wav` holds each sample they name, the id as eight
hex digits. An arena with malformed music, or without the MIDI file or instruments, is hidden with its reason.

### Pack characters

A character is named `<pack>:<character>`, such as `fixture:scout`. Their number has no fixed limit, and character
select shows 24 a page. A character is read when first shown or played. It is a look on base character 1, whose speed,
health, hit boxes and weapons it has. Quickmatch, the console, the demo, the bot page and matches set up by hand offer
it. Trials, the random draw and the attract demo keep to the base characters. Quickmatch also draws every pack arena.

`pack.json` gives each character a title, its menu place (`order`), a model and the names of its moves. A portrait
picture is optional, and so is `preview`, which adjusts the 3D view on character select, cropped to head and chest.
`yaw` turns it -180 to 180 degrees (more faces right), `zoom` from 0.5 to 3 scales that crop (1 is the game's) with the
top in place, and `right` and `up` move it -0.5 to 0.5 of the view, as in `"preview": {"yaw": -10, "zoom": 1.2}`.

A pack may list weapons and unlock steps. A step names what to count (wins, frags or matches) and the entries of its
own pack that it opens. A pack without steps is open as a whole.

Beside the model a character has a rig (`motech.rig/1`), clips (`motech.clips/1`) and a ragdoll (`motech.ragdoll/2`).
Each ragdoll bone gets a box around the skin it carries. [Ragdolls](Ragdolls.md) says how a body falls. The named
moves are `portrait`, `idle_breath`, `run`, `run_back`, `strafe_left`, `strafe_right`, `jump`, `climb`, `swim_idle`,
`swim_forward`, `shoot`, `pain` and `death`. `portrait` is the preview's move. A source move without a name is `move-`
and four digits. A character that lacks a named move holds its first one.

All files are right handed with y up, as glTF is: the character faces +z, its left hand at +x. The rig has the tags
`tag_weapon`, `tag_muzzle`, `tag_head`, `tag_chest` and `tag_flag`, each with the character's axes in the first frame
of `idle_breath`. `tag_weapon` lies in the right palm: every gun's grip goes there, barrel along +z of the tag and top
along +y. The clips hold that tag level and facing +z, and the game leans the chest to aim up and down. `run`,
`run_back`, `strafe_left` and `strafe_right` share one stride, so all lift the left foot in the same part of the clip.
A character that does not load is hidden, and a player who already has it plays on in the base body.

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
place. Ship both files or neither. `code/assets/overlays/schemas` states the formats. Lengths are in metres, at 50 world
units a metre.

The shipped pairs hold a sun and a fill and no lamp. A lamp of yours should stand at a source that the level shows. The
brightness comes from these files alone. A textured surface keeps the hue of its original light, and takes less
`ambient` where the original was dark. The game balances every rig: `ambient` counts up to 0.28 brightness, and no
surface shows more than 0.82. Under a dull, nearly colourless sky a directional light turns weak and takes the hue of
the sky, and a lamp shines 12 metres at most. A self lit surface, whose colour has no shade term, takes only the
atmosphere.

A level with a light profile and baked light takes these in place of `lights.json`: `levels/ragewars-light/NNNN/` holds
`light_profile.json`, `baked_light.json`, `baked_light.bin` and `light_probes.bin`, and `textures/ragewars-light/` the
images they name. The bake belongs to one profile by its sha256, and a level whose two files do not fit stops the game
at load. No lamp is drawn.

## Sample mod

`examples/mods/Arcade` shows the folder and `mod.json`. Its asset files use an older layout that the game no longer
reads, so they replace nothing.
