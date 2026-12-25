# Modding MonkeyWars

MonkeyWars loads mods from `mods/<mod-id>/` inside your user folder (or `user/mods/<mod-id>/` in portable packages). Select an installed mod under **Options -> Game Options -> Mod** and restart, or pass `+set fs_game <mod-id>` on the command line for a single run. Choosing **Vanilla** disables mod overrides and returns to the base cartridge assets.

## Search order and archives

Assets can be placed directly in `mods/<mod-id>/` as loose files or packaged inside `.pk3` or `.zip` archives in that directory. Lookup order is:

1. Loose files in `mods/<mod-id>/`
2. Archives in `mods/<mod-id>/` in reverse filename order (`20.zip` overrides `10.pk3`)
3. Base extracted cartridge assets

Paths are case sensitive and must stay inside the mod root (no `..` segments or leading slashes). Missing or malformed mod files fall back cleanly to the base cartridge asset.

## Additive packs

A folder that holds `mods/<pack>/<pack>.rompack` or `mods/<pack>/<pack>.modpak` is an additive pack. It adds arenas and characters beside the game, needs no selection and is not listed under **Mod**. The archive is a stored (uncompressed) ZIP and the folder holds nothing else. Folder, file name, `id` in `data/<pack>/pack.json` and the second part of every path in the archive are the same word, as in `levels/fixture/yard/level.json`.

All packs are read once at start, in order of their id, and mounted directly over the game editions. A new pack is there after the next start. A pack is taken whole or refused whole, with its name, the file and the reason on stderr. It is refused when it holds a path that the game or another pack holds, when `pack.json` (`motech.pack/2`) or `data/<pack>/cue-table.json` is missing or wrong, or when its arenas do not fit: all packs together hold 32. An arena is named `<pack>:<arena>`, such as `fixture:yard`.

### Pack characters

A character is named `<pack>:<character>`, such as `fixture:scout`. All packs together hold 60. It is a look on base character 1: speed, health, hit boxes and weapons are those of that character. It is offered in matches set up by hand, by the console, the demo and the bot page. Trials, Quickmatch, the random draw and the attract demo keep to the base characters.

`pack.json` gives each character a title, its place in the menu (`order`), a model and the names of its moves. A portrait picture is optional. A pack may also list weapons and unlock steps. A step names what to count (wins, frags or matches) and the entries of its own pack that it opens. A pack without steps is open as a whole. Beside the model the character has a rig (`motech.rig/1`), clips (`motech.clips/1`) and a ragdoll (`motech.ragdoll/1`). The named moves are these: `portrait`, `idle_breath`, `run`, `run_back`, `strafe_left`, `strafe_right`, `jump`, `climb`, `swim_idle`, `swim_forward`, `shoot`, `pain`, `death`. A source move without a name is `move-` and four digits. A character may lack any named move and then holds its first one. The rig has the tags `tag_weapon`, `tag_muzzle`, `tag_head`, `tag_chest` and `tag_flag`. A pack with a character that does not fit is refused.

## Manifest (`mod.json`)

An optional `mod.json` at the root of the mod folder supplies the display name and optional asset mappings:

```json
{
  "name": "Arcade",
  "version": "1.1",
  "music": {
    "menu": "menu.wav",
    "title": "title.wav",
    "results": "results.wav",
    "50": "50.wav"
  },
  "models": {
    "weapons": {
      "188": "models/weapons/188"
    },
    "characters": {
      "129": "models/characters/129"
    }
  }
}
```

`version` must be the string `"1.1"`. If `mod.json` is missing, is invalid JSON or names another version, the selector falls back to the folder name and uses default asset paths.

## Music overrides (menu and match)

Audio files must be WAV or Ogg Vorbis (mono or stereo, up to 64 MiB decoded). They are decoded to interleaved stereo float at the active mixer rate.

- Exact cartridge track ID: `music/<id>.wav` or `music/<id>.ogg` (for example `music/50.wav` for match track 50 or `music/52.wav` for menu track 52).
- Named frontend/menu aliases:
  - `music/menu.wav` or `music/menu.ogg`: main menu, options, and character select (track `52`; also fallback for track `16` when `title` is absent).
  - `music/title.wav` or `music/title.ogg`: title/intro backdrop (track `16`).
  - `music/results.wav` or `music/results.ogg`: post-match results themes (tracks `56` through `59`).
- Optional `mod.json` `"music"` entries map either a track ID string or alias name to a file under `music/`.

Within the same VFS layer, `.wav` takes precedence over `.ogg`. Exact track IDs take precedence over named aliases.

## Gun and character model overrides

MonkeyWars supports binary glTF (`.glb`) model overrides for first-person held weapons, third-person weapons, weapon pickups, in-match characters, and character select previews:

- Weapon models: `models/weapons/<id>/model.glb`
- Character models: `models/characters/<id>/model.glb`

`<id>` is the numeric `model.<id>` slot from `code/game/blobs.toml` (or a custom directory mapped under `mod.json` `"models"`).

### Optional `model.json` metadata

Place an optional `model.json` beside `model.glb`:

```json
{
  "scale": 1.0,
  "offset": [0.0, 0.0, 0.0],
  "rotation": [0.0, 0.0, 0.0],
  "color": [255, 220, 64, 255],
  "texture": "texture.png",
  "bone": 0,
  "fit_bounds": true,
  "double_sided": false
}
```

- `scale`: positive number or `[x, y, z]` array.
- `offset`: `[x, y, z]` translation in model space.
- `rotation`: `[rx, ry, rz]` Euler angles in degrees.
- `color`: `[r, g, b]` or `[r, g, b, a]` material tint (`0..255`).
- `texture`: relative PNG filename inside the model folder (or under `Textures/`). If omitted, `texture.png` beside `model.glb` is loaded automatically when present.
- `bone`: default skeleton bone index (`0..255`) for animated models.
- `fit_bounds`: when `true`, automatically scales and centers the glb mesh into the base cartridge model's vertex bounds before applying `scale` and `offset`.
- `double_sided`: when `true`, disables back-face culling for the mesh.

### Skeleton bone binding

Animated character and weapon models preserve the cartridge skeleton hierarchy. Assign meshes to specific bones by naming the glTF node that holds each mesh `bone_<N>` (for example `bone_0`, `bone_1`). If a mesh references a bone index outside the target skeleton, MonkeyWars logs a warning and falls back to the base cartridge model.

### Model validation limits

Mod models are validated at load time and rejected cleanly on failure:

- `model.glb`: binary glTF 2 up to 2 MiB with one embedded buffer. Each primitive is a triangle list with a `POSITION` accessor (float `VEC3`) and optional `NORMAL`, `TEXCOORD_0` and index accessors. Node transforms (`matrix`, `translation`, `rotation`, `scale`) are refused, so apply them in the editor. Coordinates must be finite and within `[-32760, 32760]` (when `fit_bounds` is false), the mesh needs a non-zero extent, and the model may hold up to 4096 expanded vertices and 4096 triangles.
- `texture.png`: valid PNG with power-of-two width and height (`1..64`) and at most 2048 texels (RGBA16, fits in 4 KiB of texture memory).

## Languages

The menu text lives in one editable file per language, `i18n/<bcp47>.json`, in the extracted game folder. Setup writes it from every cartridge you supply (US and US Rev 1 give `en.json`, EU Multi gives `en.json`, `fr.json` and `it.json`, the plain EU cart `en.json`, the German cart gives `de.json`) and never overwrites a string you edited. English is the default. **Options -> Game Options -> Language** lists every file found and switches the menu text at once. The choice is the `language` setting, a BCP-47 tag such as `en` or `pt-BR`.

A mod adds a language or overrides strings with its own `mods/<mod-id>/i18n/<bcp47>.json`:

```json
{
  "language": "pt-BR",
  "name": "PORTUGUES",
  "strings": {
    "START": "COMECAR"
  }
}
```

Each string is named by the English text of the cartridge that holds it. A key a language lacks falls back to English, then to the cartridge's own text. The optional `marks` member keeps the button prompt spans setup found with a string. A file whose name is not a language tag, or that is not valid JSON, is skipped with a note in the log.

## Crosshairs and raw cartridge overrides

- `Crosshairs/default.json` with `{"texture":"Mint.png"}` and `Textures/Mint.png` (up to 128x128 PNG; pure magenta `#FF00FF` is transparent).
- Raw cartridge bundles (`levels/<id>/arena.bin`, `characters/<id>/model.bin`, `weapons/<id>/model.bin`) continue to be supported when byte size and cartridge layout match.

## Level lighting overlays

Level Lighting set to Dynamic lights an arena by `levels/NNNN/lights.json` and `levels/NNNN/atmosphere.json`. The game holds a pair for each of the 36 arenas in `code/assets/overlays/levels`, and a mod file of the same path takes its place. Ship both files or neither. `code/assets/overlays/schemas` states the two formats. Lengths are in metres, at 50 world units a metre. The rig never lights a textured surface below its baked shade, so only a body's shadow takes it under that, and a surface baked near black takes less of the rig. A self lit surface, one whose colour has no shade term, takes only the atmosphere.

## Sample mod

See `examples/mods/Arcade` for a working mod demonstrating a custom crosshair, match music, menu music, a weapon model override, and a character model override.
