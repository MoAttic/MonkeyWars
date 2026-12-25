# Menu pictures

The menu draws only from PNG files that it reads through the VFS. Nothing is drawn from code.

## Layout

This directory is one VFS layer. Its `images/ui` folder holds:

- The 13 skins of the shared theme (`code/ui/mwui_theme.c`): `button.png`, `button_focus.png`, `focus_bar.png`,
  `pause_backing.png`, `slider_track.png`, `slider_fill.png`, `scroll_track.png`, `console.png`, `console_grip.png`,
  `frame_inset.png`, `socket.png`, `sidebar.png` and `backdrop.png`. Each has the pixel size the theme table names.
  A file of another size is refused at load.
- `images/ui/buttons/`: the steel cap pack (`atlas.png`, `font.png`, `cap-left.png`, `cap-middle.png`,
  `cap-right.png`) and `data/ui/buttons/atlas.json`, its index. See `images/ui/buttons/README.md`.
- `fonts/menu_font.png`: the menu text atlas, written by the importer from Font 0 of the menu resource archive, with
  `fonts/menu_font_1.png` and up for each further style bank (highlight, disabled). Each is a grid of 16 columns by 6
  rows holding the characters 32 to 127 row by row, every cell the same size. A glyph pixel is a palette entry of its
  bank, clear or opaque by the entry's low bit. A character outside that range is an error. `data/ui_menu_font.bin` holds the archive record: 96 signed widths, 96 signed baseline offsets, then the
  letter spacing, line height, vertical offset and bank count as little endian 16 bit values. A missing file refuses to
  boot the menu. The HUD keeps `fonts/hud_font.png`.

## The skins

`gen/skin_gen.c` renders the skins with `gen/skin_pixels.c` and writes the PNG files. Run it when the theme changes:

    gcc -std=c2x -Icode/ui -Icode/assets/ui/gen code/assets/ui/gen/skin_gen.c \
        code/assets/ui/gen/skin_pixels.c code/ui/mwui_theme.c -o skin_gen
    ./skin_gen code/assets/ui/images/ui

A mod overrides a skin by shipping a PNG of the same name and size in its own layer.
