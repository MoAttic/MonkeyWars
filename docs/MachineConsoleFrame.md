# Machine Console Frame

The Machine Console Frame is the metal console around Trials Level Select, Gauntlet, Character Select and Weapon
Loadout. This is its canonical name in code, comments and docs.

## Kinds

- Asymmetric: Trials Level Select and Gauntlet. The left console holds the portrait or text bay, the OPTIONS strap and
  the 3D preview bay (the skull) or dark glass. A narrow bar closes the right edge of the screen.
- Drawer: the maps of the Trials. The right console of the cartridge slides out over the map when a stage is tapped, and slides in on
  back. Its strap is off, so one plain plate of steel stands between its bays. On the mission tree its upper bay says the name and the
  goal of the stage and its lower bay shows the arena. In The Netherscape its upper bay has the arena over the name, the mode and the goal
  of the room, and its lower bay always lists INVENTORY, LOADOUT and OPTIONS.
- While the drawer is away its edge closes the page in place of the bar: the inner rail of the right console, 15 cells, joined to its outer
  trim, 12 cells. It ends where the drawer ends, so the margin of 2 cells at the edge of the page stays black with the drawer in and out.
- Symmetric: Character Select and Weapon Loadout. The right console mirrors the left one about the centre column and
  the screen sits between them. The screen registry marks these with `NEEDS_WIDE_RIGHT_BAR`.

## Parts

- Frame: the whole metal, every console and the screen between.
- Left console and right console, or the right bar on an asymmetric frame.
- Screen: the columns between the consoles, where the rock screen and its map live.
- Upper bay, strap and lower bay of each console. The strap is the OPTIONS bar and never leaves its console. In The Netherscape it says
  LOADOUT while the drawer is away and HIDE while it is out, and moves the drawer.
- Title band over the screen, such as TRIAL OF TUROK or GAUNTLET.
- Label band under the screen, such as CROSSROADS.

## Layout rules

- The frame lives on the cartridge's 284 column by 222 row menu grid. The grid covers the whole page, so it stretches
  with a wide window.
- Every box is a span of grid cells mapped to pixels by `mwui_page_box`. No fixed pixel size appears in the layout.
- Boxes that share a cell edge share the pixel edge. No gap and no overlap.
- The rock behind the frame fills the window and never moves a box.
- The upper and the lower bay of the left console are its side windows. What a page writes or shows there keeps five cells of glass to
  the steel on every side, stands in the middle and shrinks when it is wider than that room.
- A bay beside a weapon rack widens with the window. The bays of two fighters, of every map of the Trials and of the options over a
  paused match are narrow: they keep the width of the cartridge in every window.
- In The Netherscape a fighter has no rack and fills the whole window of the steel, 66 by 79 cells, on the map and on the options and the
  notice over it. Its number stands in the upper inner corner. The lower inner corner stays free for badges of what a player uses, which
  stack upward from there.
- From back to front a map of the Trials has its glass, the map, the left console, the edge, the arena and the drawer. The map keeps its
  size. It glides under the left console until the chosen stage stands five cells clear of the drawer, and back when the drawer is in. In a
  window of 4:3 or slimmer it also glides a few cells for a chosen stage of the last column, which the edge of the drawer would cover.
- The drawer slides 102 cells, out in 12 ticks and in in 10. The arena shows only while the drawer stands, so its picture never moves.

## Code and tests

- `code/ui/screens/console_page.h` holds the parts every console page shares, as cells of the grid.
- `code/ui/screens/side_window.c` holds the two side windows: their glass, the shutter with its four dots, the window on the arena,
  lines of words, lists of numbers and captions.
- `code/ui/screens/console_frame.c` puts the console around an options page opened over a match or the Trials tree.
- `code/ui/screens/select_rack.c` holds the two consoles, the bays and the racks of character select, weapon select and the items
  of a Trials run. `select_screens.c` and `weapon_select.c` fill them.
- `code/ui/screens/trials_screens.c` and `match_screens.c` place the consoles of their pages.
- `code/ui/screens/trial_drawer.c` holds how far the drawer is out and how far the map glides. `trial_drawer_page.c` draws it.
- `code/ui/screens/console_steel.c` cuts the steel around the bays and builds the edge of a drawer that is away. `console_strap.c` builds the
  straps, paints them out for a plain plate and makes their warm steel. `seat_badge.h` builds the number of a fighter.
- `code/ui/tests/test_netherscape_page.c` reads the map of The Netherscape by its words and pixels in every window shape.
- `code/ui/screens/bay_view.c` turns the box of a bay into pixels, for the page and for the 3D the game draws in it.
- `code/ui/screens/wire_line.c` draws the lines of a map and the wire from a weapon icon to its model.
- `code/ui/mwui_menu.c` maps cells to pixels.
- `code/ui/tests/test_arena_page.c` checks that every word of a side window keeps its room in every mode and window shape.
- `code/ui/tests/test_create_match.c` checks the consoles on wide, odd and tall windows up to 20000x10984.
