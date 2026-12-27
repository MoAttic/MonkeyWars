# Modding MonkeyWars

A mod replaces files of the installed game packs. It lives in `mods/<mod-id>/` inside your user folder (the `user/`
folder beside the program in a portable setup). A mod id holds only `a-z`, `0-9`, `_` and `-`.

## Choosing a mod

**Options -> Mods** shows the active mod. Changing it remounts the packs at once, and **Rescan** reads the
`mods` folder again. **Vanilla** turns mods off. The choice is the saved `fs_game` setting, and
`+set fs_game <mod-id>` picks a mod for a single run.

## Search order

A mod file is named by the same path as the file it replaces. It can be a loose file in the mod folder or an entry of a
`.pk3` archive there. Archives must store their entries uncompressed (`zip -0`). The first match wins:

1. Loose files in `mods/<mod-id>/`
2. `.pk3` archives in `mods/<mod-id>/`, in reverse filename order (`20.pk3` overrides `10.pk3`)
3. Loose files in `overrides/ragewars/`, which apply with or without a mod
4. The additive packs in `packs/` and the game packs in `games/ragewars/`, which never hold the same path

## Paths

The game packs show the layout. Some of the paths a mod can replace:

| Path | Content |
|---|---|
| `models/NNNN.glb`, `models/NNNN_VV.glb` | a model and its variants |
| `textures/ui/<name>.png` | menu and HUD pictures |
| `textures/world/<frame>_<palette>.png` | world textures |
| `textures/world/<frame>_<palette>_normal.png` | the normal map of that texture, which the game packs may lack |
| `audio/sfx/<id>.wav` | sound effects, the id as eight hex digits |
| `levels/NNNN/` | the files of one level |

A replacement keeps the format of the file it replaces.

A normal map adds relief to a world texture. It is a PNG with the shape of the texture, in tangent space with green up the image,
and 128 128 255 is flat. It shows on level surfaces, items and menu models while level lighting is Dynamic and bump maps are
on, and never on the weapon in the hand.

## Additive packs

An additive pack is `packs/<pack>/<pack>.rompack` or `packs/<pack>/<pack>.modpak` in your user folder. It adds arenas and characters beside the game, needs no selection and is not listed under **Mods**. A `.rompack` is made from a cartridge of your own and must not be passed on. A `.modpak` holds original work and may be shared. No other folder is read for them, and a pack in `mods/` is refused with a line on stderr. The archive is a stored (uncompressed) ZIP and the folder holds nothing else. Folder, file name, `id` in `data/<pack>/pack.json` and the second part of every path in the archive are the same word, as in `levels/fixture/yard/level.json`.

All packs are read once at start, in order of their id, and mounted directly over the game editions. A new pack is there after the next start. A pack is refused with its name, the file and the reason on stderr when it holds a path that the game or another pack holds, or when `pack.json` (`motech.pack/2`) or `data/<pack>/cue-table.json` is missing or wrong as a whole. One entry that does not fit is hidden alone, with its reason on stderr, and the rest of the pack stays. That is an entry that is malformed, that misses a file, that shares its id or order with one before it, that the cue table does not answer for or that does not load. An unlock step skips a hidden entry, and a list whose open entries are all hidden opens its first one. The number of arenas has no fixed limit. An arena is named `<pack>:<arena>`, such as `fixture:yard`.

### Arena music

An arena entry of `pack.json` may bring its own music as `music`, a list of one or more tracks. Every match on the arena plays one of them in a loop. A list of one is always that track, and from a longer list each match start picks one at random. An arena without `music` plays the arena music of the game.

```json
"music": [
  {"path": "music/fixture/yard-1.mid", "gain": 0.5, "fade_ms": 1000},
  {"path": "music/fixture/yard-2.mid", "gain": 0.4, "fade_ms": 1000}
]
```

`gain` is the volume from 0 to 1, and `fade_ms` is how long the track fades out when another one follows. A track is a standard MIDI file. All tracks of a pack play on its own instruments: `data/<pack>/music.bin` holds them in the form of `data/music/bank.bin` of the game packs, and `audio/<pack>/music/<id>.wav` holds each sample they name, the id as eight hex digits. An arena whose music is malformed or misses the MIDI file or the instruments is hidden with its reason on stderr.

### Pack characters

A character is named `<pack>:<character>`, such as `fixture:scout`. The number of characters has no fixed limit, and character select shows them in pages of 24. A character is read when it is first shown or played, so many characters do not slow the start. It is a look on base character 1: speed, health, hit boxes and weapons are those of that character. It is offered in matches set up by hand, by the console, the demo and the bot page. Trials, Quickmatch, the random draw and the attract demo keep to the base characters.

`pack.json` gives each character a title, its place in the menu (`order`), a model and the names of its moves. A portrait picture is optional. So is `preview`, which adjusts the 3D view of the character on character select. The game crops each character to its head and chest by itself. `yaw` turns it by -180 to 180 degrees, and more turns the face to the right of the picture. `zoom` is 1 for the crop of the game, from 0.5 to 3, and more comes closer while the top of the character stays in place. `right` and `up` move it by a share of the width and height of the view, from -0.5 to 0.5. Each value may be left out, as in `"preview": {"yaw": -10, "zoom": 1.2}`. The view plays the move `portrait`. A pack may also list weapons and unlock steps. A step names what to count (wins, frags or matches) and the entries of its own pack that it opens. A pack without steps is open as a whole. Beside the model the character has a rig (`motech.rig/1`), clips (`motech.clips/1`) and a ragdoll (`motech.ragdoll/2`). The game gives each ragdoll bone a box around the skin it carries. [Ragdolls](Ragdolls.md) says how a body falls. The named moves are these: `portrait`, `idle_breath`, `run`, `run_back`, `strafe_left`, `strafe_right`, `jump`, `climb`, `swim_idle`, `swim_forward`, `shoot`, `pain`, `death`. A source move without a name is `move-` and four digits. A character may lack any named move and then holds its first one. All of these files are right handed with y up, as glTF is: the character faces +z and its left hand is at +x. The rig has the tags `tag_weapon`, `tag_muzzle`, `tag_head`, `tag_chest` and `tag_flag`. Each has the axes of the character in the first frame of `idle_breath`. `tag_weapon` lies in the right palm: the game puts the grip of every gun there, with the barrel along +z of the tag and its top along +y. The clips hold that tag level and facing +z, and the game leans the chest to aim it up and down. `run`, `run_back`, `strafe_left` and `strafe_right` play in one stride, so all four lift the left foot in the same part of the clip. A character that does not load is hidden, and a player who already has it plays on in the base body.

## Gameplay and cosmetic files

Players of one match need the same gameplay files. Textures, images, fonts, sounds, music, interface data and the light and sky of a level are cosmetic, and everything else is gameplay: levels, collision, navigation, models, weapons and rules. Keep pictures and sounds of your own in `overrides/ragewars/`, where a normal server accepts them. A gameplay file there keeps you out of every match that lacks it. The console command `content` prints one digest of each part for every mounted pack. [ContentAndNetplayContract.md](ContentAndNetplayContract.md) states the rules in full.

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

Level Lighting set to Dynamic lights an arena by `levels/NNNN/lights.json` and `levels/NNNN/atmosphere.json`. The game holds a pair for each of the 36 arenas in `code/assets/overlays/levels`, and a mod file of the same path takes its place. These hold a sun and a fill and no lamp. A lamp of yours should stand at a source that the level shows, or its light seems to come from nowhere. Ship both files or neither. `code/assets/overlays/schemas` states the two formats. Lengths are in metres, at 50 world units a metre. The brightness comes from these files alone. A textured surface keeps the hue of the light that the original gave it, and takes less of `ambient` where the original was dark. The game brings every rig into balance: `ambient` counts up to a brightness of 0.28, and no surface shows more than 0.82. Under an overcast sky, where `sky` is dull and has little colour, a directional light turns weak and takes the hue of the sky, and a lamp shines 12 metres at most. A self lit surface, one whose colour has no shade term, takes only the atmosphere.

A level with a light profile and baked light takes these in place of `lights.json`: `levels/ragewars-light/NNNN/` holds `light_profile.json`, `baked_light.json`, `baked_light.bin` and `light_probes.bin`, and `textures/ragewars-light/` the images they name. The bake belongs to one profile by its sha256, and the game stops at the load of a level whose two files do not fit. No lamp is drawn, so a lamp should stand at a source that the level shows.

## Sample mod

`examples/mods/Arcade` shows the folder and `mod.json`. Its asset files use an older layout that the game no longer
reads, so they replace nothing.
