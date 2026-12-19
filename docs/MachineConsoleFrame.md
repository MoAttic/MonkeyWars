# Machine Console Frame

The Machine Console Frame is the metal console around Trials Level Select, Gauntlet, Character Select and Weapon
Loadout. This is its canonical name in code, comments and docs (Ruling 2390).

## Kinds

- Asymmetric: Trials Level Select and Gauntlet. The left console holds the portrait or text bay, the OPTIONS strap and
  the 3D preview bay (the arena or the skull). A narrow bar closes the right edge of the screen.
- Symmetric: Character Select and Weapon Loadout. The right console mirrors the left one about the centre column and
  the screen sits between them. The screen registry marks these with `N64C_NEEDS_WIDE_RIGHT_BAR`.

## Parts

- Frame: the whole metal, every console and the screen between.
- Left console and right console, or the right bar on an asymmetric frame.
- Screen: the columns between the consoles, where the rock screen and its map live.
- Upper bay, strap and lower bay of each console. The strap is the OPTIONS or SKINS bar and never leaves its console.
- Title band over the screen, such as TRIAL OF TUROK or GAUNTLET.
- Label band under the screen, such as PROVING GROUNDS or CROSSROADS. It ends a margin above the frame's bottom edge.

## Layout rules

- The frame lives on the cartridge's 284 column by 222 row menu grid. The grid covers one centred 4:3 rect of the
  window, the fit, whatever the window shape.
- Every box is a span of grid cells mapped to pixels by the fit alone. No fixed pixel size appears in the layout, so it
  holds from a 1 pixel window to a 100000 pixel one (Ruling 2409).
- Boxes that share a cell edge share the pixel edge. No gap and no overlap.
- Title and label text start four columns inside the screen's left edge.
- The cover is the rock behind the frame. It fills the window at one uniform scale and never moves a box.

## Code and tests

- `code/ui/n64c_console_frame.h` and `code/ui/n64c_console_frame.c` hold the layout.
- `n64c_console_frame_fit_rect` answers the fit as four floats for native placement code.
- `tests/test_console_frame.c` runs every part over 4:3, 16:9, 16:10, 20:9, 21:9, 32:9, square, portrait, odd shapes
  and windows up to 100000 pixels. It pins three regressions: a label clipped at the bottom edge, strap wings that ran
  past the console toward the window edge, and a bay that left its opening.

## Known gap

- The Fast3D menu cover still draws the frame art on screen. Ruling 2396 freezes it. The native renderer places the
  frame against this layout when it replaces that cover.
