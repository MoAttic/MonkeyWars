# Menu pictures

The menu draws from PNG files that it reads through the VFS.

## Layout

This directory holds the committed menu art:

- `textures/ui/`: the skins of the shared theme (`code/ui/mwui_theme.c`) and the menu cursors: the plasma
  sight chevron `cursor.png` and `cursor_hover.png` and the Tek Bow broadhead `cursor_tekbow.png` and
  `cursor_tekbow_hover.png`. A skin has the pixel size the theme table names. A cursor is 128 by 128 pixels with its tip at 8, 8 and is filtered
  down to the size on screen. A file of another size is refused at load.
- `models/mystic_qmark.glb` and `textures/ui/mystic_qmark.png`: the question mark that turns over the chain of the pack
  arenas, the house's own model, 300 units tall with Z up. The program carries both (`../builtin_art.h`), so no pack
  holds them unless a mod puts its own there.
- `textures/ui/unexcavated_2_veiled_totem.png`: the veiled totem, the house's own art, 256 by 256. The mode page draws it
  faint over three empty chains while there is no pack arena. The program carries it, as it does the question mark.
- `textures/ui/random_mark.png`: the flat question mark of a random arena on Level Select, the house's own art, 128 by 148. The program
  carries it. The ring around it is two arches of the menu archive of the cartridge.
- `textures/ui/weapons/`: the shapes that Weapon Select has cut into its steel tiles, the house's own art, 78 by 30: `<weapon>.png` for
  the 15 guns of the cartridge, and `base-warhammer.png` and `<pack>-<weapon>.png` for the melee weapons. A shape is white and its alpha
  is the cut. An ink of more than 34 lines is halved, so 30 lines is the finest that stays whole. The program carries them.
- `textures/gibs/`: what the cut of a split fighter shows, the house's own art, 128 by 128: `flesh.png`, `metal.png` and
  `ember.png`. Black shows the colour of the gib skin and white stays white ([Ragdolls](../../../docs/Ragdolls.md)). The
  program carries them.
- `data/awards/`: the achievement files of Rage Wars and of the port ([Modding](../../../docs/Modding.md#achievements)). The program
  carries them, and the badges, the metals and the two models below.
- `textures/awards/`: the badges, 32 by 32, the metals of the rims, and `blank.png` for an award with no picture.
- `models/award_plate.glb`: the octagon every award shares, 54 units wide with Z up as the medals of the cartridge. Its three materials
  are the rim, the enamel and the picture, and the program names their pictures as it loads it (`../award_art.h`).
  `models/award_crest.glb` is the winged crest of the Platinum Trophy.
- `models/award_coin.glb`: the round coin of a map medal, as wide and as thick as the plate and with its three materials. The rim
  is gold and the picture is the one of the medal from the menu archive. The coin loads it as a face (`../award_art.h`):
  clear texels take the colour of the nearest art, the clear surround turns opaque so the art reaches the rim, and the
  sampler clamps.
- `textures/ui/buttons/`: the steel cap pack (`atlas.png`, `font.png`, `cap-left.png`, `cap-middle.png`,
  `cap-right.png`). See [its README](textures/ui/buttons/README.md).
- `data/ui/buttons/atlas.json`: the index of the steel cap pack.
- `gen/`: the skin renderer.

The importer writes the game's pack. It renders the skins from the theme table with `gen/skin_pixels.c` and copies the
steel cap pack and the cursors from this directory.

It also writes the menu text atlas `fonts/menu_font.png` from Font 0 of the menu resource archive, with
`fonts/menu_font_1.png` and up for each further style bank (highlight, disabled). Each is a grid of 16 columns by 6 rows
holding the characters 32 to 127 row by row, every cell the same size. A glyph pixel is a palette entry of its bank,
clear or opaque by the entry's low bit. A character outside that range is an error. `data/ui_menu_font.bin` holds the
archive record: 96 signed widths, 96 signed baseline offsets, then the letter spacing, line height, vertical offset and
bank count as little endian 16 bit values. A missing file refuses to boot the menu. The HUD keeps `fonts/hud_font.png`.

## The skins

`gen/skin_gen.c` writes every skin of the theme as a PNG into one directory. Run it when the theme changes:

    clang-23 -std=c23 -Icode/ui -Icode/assets/ui/gen code/assets/ui/gen/skin_gen.c \
        code/assets/ui/gen/skin_pixels.c code/ui/mwui_theme.c -lm -o skin_gen
    ./skin_gen code/assets/ui/textures/ui

The run also writes `pause_backing.png`, which is not committed since the importer renders it.

A mod overrides a skin by shipping a PNG of the same name and size under `textures/ui/` in its own layer.
