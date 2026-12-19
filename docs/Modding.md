# Modding MonkeyWars

MonkeyWars loads mods from `mods/<mod-id>/` inside your user folder (or `user/mods/<mod-id>/` in portable packages). Select an installed mod under **Options -> Game Options -> Mod** and restart, or pass `+set fs_game <mod-id>` on the command line for a single run. Choosing **Vanilla** disables mod overrides and returns to the base cartridge assets.

## Search order and archives

Assets can be placed directly in `mods/<mod-id>/` as loose files or packaged inside `.pk3` or `.zip` archives in that directory. Lookup order is:

1. Loose files in `mods/<mod-id>/`
2. Archives in `mods/<mod-id>/` in reverse filename order (`20.zip` overrides `10.pk3`)
3. Base extracted cartridge assets

Paths are case sensitive and must stay inside the mod root (no `..` segments or leading slashes). Missing or malformed mod files fall back cleanly to the base cartridge asset.

## Manifest (`mod.json`)

An optional `mod.json` at the root of the mod folder supplies the display name and optional asset mappings:

```json
{
  "name": "Arcade",
  "version": "1.0",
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

If `mod.json` is missing or invalid JSON, the selector falls back to the folder name and uses default asset paths.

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

MonkeyWars supports native Wavefront OBJ model overrides for first-person held weapons, third-person weapons, weapon pickups, in-match characters, and character select previews:

- Weapon models: `models/weapons/<id>/model.obj`
- Character models: `models/characters/<id>/model.obj`

`<id>` is the numeric `model.<id>` slot from `code/game/blobs.toml` (or a custom directory mapped under `mod.json` `"models"`).

### Optional `model.json` metadata

Place an optional `model.json` beside `model.obj`:

```json
{
  "scale": 1.0,
  "offset": [0.0, 0.0, 0.0],
  "rotation": [0.0, 0.0, 0.0],
  "color": [255, 220, 64, 255],
  "texture": "texture.bmp",
  "bone": 0,
  "fit_bounds": true,
  "double_sided": false
}
```

- `scale`: positive number or `[x, y, z]` array.
- `offset`: `[x, y, z]` translation in model space.
- `rotation`: `[rx, ry, rz]` Euler angles in degrees.
- `color`: `[r, g, b]` or `[r, g, b, a]` material tint (`0..255`).
- `texture`: relative BMP filename inside the model folder (or under `Textures/`). If omitted, `texture.bmp` beside `model.obj` is loaded automatically when present.
- `bone`: default skeleton bone index (`0..255`) for animated models.
- `fit_bounds`: when `true`, automatically scales and centers the OBJ mesh into the base cartridge model's vertex bounds before applying `scale` and `offset`.
- `double_sided`: when `true`, disables back-face culling for the mesh.

### Skeleton bone binding

Animated character and weapon models preserve the cartridge skeleton hierarchy. Assign OBJ faces to specific bones with `g bone_<N>` or `o bone_<N>` groups (for example `g bone_0`, `g bone_1`). If a mesh references a bone index outside the target skeleton, MonkeyWars logs a warning and falls back to the base cartridge model.

### Model validation limits

Mod models are validated at load time and rejected cleanly on failure:

- `model.obj`: up to 2 MiB, at least 3 vertices and 1 face, finite coordinates, valid 1-based or negative face indices, non-zero mesh extent, coordinates within N64 `[-32760, 32760]` range (when `fit_bounds` is false), up to 4096 expanded vertices and 4096 triangles.
- `texture.bmp`: valid BMP with power-of-two width and height (`1..64`) and at most 2048 texels (RGBA16, fits in 4 KiB N64 TMEM).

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

- `Crosshairs/default.json` with `{"texture":"Mint.bmp"}` and `Textures/Mint.bmp` (up to 128x128 BMP; pure magenta `#FF00FF` is transparent).
- Raw cartridge bundles (`levels/<id>/arena.bin`, `characters/<id>/model.bin`, `weapons/<id>/model.bin`) continue to be supported when byte size and cartridge layout match.

## Sample mod

See `examples/mods/Arcade` for a working mod demonstrating a custom crosshair, match music, menu music, a weapon model override, and a character model override.
