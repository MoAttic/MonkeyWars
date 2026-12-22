# Menu pictures

The menu draws only from PNG files that it reads through the VFS. Nothing is drawn from code.

## Layout

This directory is one VFS layer. Its `images/ui` folder holds:

- The 14 skins of the shared theme (`code/ui/mwui_theme.c`): `frame.png`, `button.png`, `button_focus.png`,
  `slider_track.png`, `slider_fill.png`, `scroll_track.png`, `tab.png`, `console.png`, `console_grip.png`,
  `frame_inset.png`, `socket.png`, `sidebar.png`, `backdrop.png` and `scanlines.png`. Each has the pixel size the
  theme table names. A file of another size is refused at load.
- `images/ui/buttons/`: the steel cap pack (`atlas.png`, `font.png`, `cap-left.png`, `cap-middle.png`,
  `cap-right.png`) and `data/ui/buttons/atlas.json`, its index. See `images/ui/buttons/README.md`.
- `font.png`: the text atlas, written by the importer from the game font. It is a grid of 16 columns by 6 rows holding
  the characters 32 to 127 row by row, every cell the same size and cropped to the ink of the font, so a cell is not
  square. A character outside that range is an error.

## The skins

`gen/skin_gen.c` renders the skins with `gen/skin_pixels.c` and writes the PNG files. Run it when the theme changes:

    gcc -std=c2x -Icode/ui -Icode/assets/ui/gen code/assets/ui/gen/skin_gen.c \
        code/assets/ui/gen/skin_pixels.c code/ui/mwui_theme.c -o skin_gen
    ./skin_gen code/assets/ui/images/ui

A mod overrides a skin by shipping a PNG of the same name and size in its own layer.
