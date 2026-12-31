# Button prompts

The buttons of pads and the mouse as pictures, and what the game needs to draw a key while it runs. The look comes from the A
and C buttons of the cartridge.

## Files

- `atlas.png`: 75 pictures in one RGBA image, 13 rows each. `atlas.json` in
  [data/ui/buttons](../../../data/ui/buttons/atlas.json) gives x, y, w and h of each name.
- `cap-left.png`, `cap-middle.png`, `cap-right.png`: the steel key in three slices.
- `pill-red-*.png` and `pill-black-*.png`: the same three slices for START of the classic pad and the Xbox button.
- `font.png`: the letters, 13 rows each with the letter on its row of the cap. The dark edge is part of the picture.
- [cap-metrics.json](../../../data/ui/buttons/cap-metrics.json): the width of each slice, the narrowest cap, the padding, the
  space, and the column and width of each letter.

## Names

- Mouse: `mouse_left`, `mouse_right`, `mouse_middle`, `mouse_wheel_up`, `mouse_wheel_down`, and `mouse_look_up`, `_down`,
  `_left`, `_right`.
- Classic pad: `legacy_a`, `legacy_b`, `legacy_z`, `legacy_l`, `legacy_r`, `legacy_c_up`, `_down`, `_left`, `_right`, `legacy_stick`,
  and `legacy_stick_up`, `_down`, `_left`, `_right`.
- Xbox: `xbox_a`, `xbox_b`, `xbox_x`, `xbox_y`, `xbox_lb`, `xbox_rb`, `xbox_lt`, `xbox_rt`, `xbox_view`, `xbox_menu`,
  `xbox_share`.
- PlayStation: `ps_cross`, `ps_circle`, `ps_square`, `ps_triangle`, `ps_l1`, `ps_r1`, `ps_l2`, `ps_r2`, `ps_create`,
  `ps_options`, `ps_touchpad`, `ps_home`.
- Switch: `switch_a`, `switch_b`, `switch_x`, `switch_y`, `switch_l`, `switch_r`, `switch_zl`, `switch_zr`, `switch_minus`,
  `switch_plus`, `switch_capture`, `switch_home`.
- Any pad: `pad_stick_l`, `pad_stick_r`, each with `_click`, `_up`, `_down`, `_left`, `_right`, and `pad_dpad` with `_up`,
  `_down`, `_left`, `_right`.

Nine more names have no picture here. `code/ui/steel_pack.c` draws `mouse_4`, `mouse_5`, `legacy_start` and `xbox_guide` from
slices, and `legacy_dpad` with its four ways shows the picture of `pad_dpad`.

The load stops when a name is missing, when there is one the game does not use, when a slice is not as wide as its table says,
or when a key has a letter the font lacks. New art with the same names and tables needs no change of code.

## Keys and odd labels

1. Write the word in capitals. A character the font lacks becomes `?`. Keep 9 characters, or as many as fit a cap 56 wide.
2. The text width is the sum of the letter widths less 1. A space is 4 wide.
3. The cap is the text width plus the padding on both sides, and at least 13.
4. Draw the left slice, repeat the middle one from its first column, and draw the right slice.
5. Centre the text, rounded to the left. Lay each letter over the cap by its opacity and step by its width.

`steel_cap_blank()` and `steel_cap_render()` in `code/ui/steel_caps.c` do this. The word of each key is in the same file.

## Size on screen

One pixel here is one pixel of the 240 line picture: 4.5 screen pixels at 1080 rows. The pixels stay hard, as those of the small
buttons in the cartridge.
