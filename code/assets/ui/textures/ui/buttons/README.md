# Button icons: steel caps in the game's tones

Steel cap icon set in the game's palette. Generated from the icon pack assets.

## What is here

- `atlas.png`: 193 icons in one RGBA picture. Every icon is 13 rows tall on the 320x240 grid. Widths differ.
- `atlas.json`, under [data/ui/buttons](../../../data/ui/buttons/atlas.json): `icons.<name>` gives x, y, w, h.
- `font.png`: the cap font, 5 rows tall, cream on clear. `atlas.json` gives each glyph's column and width under `font.glyphs`.
- `cap-left.png` (4 columns), `cap-middle.png` (1 column), `cap-right.png` (4 columns): the blank cap in three slices.

## Names

- Keyboard: `kb_a` to `kb_z`, `kb_0` to `kb_9`, `kb_f1` to `kb_f12`, `kb_escape`, `kb_tab`, `kb_capslock`,
  `kb_shift`, `kb_lshift`, `kb_rshift`, `kb_ctrl`, `kb_lctrl`, `kb_rctrl`, `kb_alt`, `kb_lalt`, `kb_ralt`,
  `kb_super`, `kb_menu`, `kb_space`, `kb_enter`, `kb_backspace`, `kb_insert`, `kb_delete`, `kb_home`, `kb_end`,
  `kb_pageup`, `kb_pagedown`, `kb_printscreen`, `kb_scrolllock`, `kb_pause`, `kb_numlock`, `kb_up`, `kb_down`,
  `kb_left`, `kb_right`, the punctuation keys (`kb_minus`, `kb_equals`, `kb_leftbracket`, `kb_rightbracket`,
  `kb_backslash`, `kb_slash`, `kb_semicolon`, `kb_apostrophe`, `kb_comma`, `kb_period`, `kb_grave`) and the keypad
  (`kb_kp_0` to `kb_kp_9`, `kb_kp_divide`, `kb_kp_multiply`, `kb_kp_minus`, `kb_kp_plus`, `kb_kp_period`, `kb_kp_enter`).
- Mouse: `mouse_left`, `mouse_right`, `mouse_middle`, `mouse_wheel_up`, `mouse_wheel_down`, `mouse_4`, `mouse_5`.
- Xbox: `xbox_a`, `xbox_b`, `xbox_x`, `xbox_y`, `xbox_lb`, `xbox_rb`, `xbox_lt`, `xbox_rt`, `xbox_view`, `xbox_menu`, `xbox_guide`.
- PlayStation: `ps_cross`, `ps_circle`, `ps_square`, `ps_triangle`, `ps_l1`, `ps_r1`, `ps_l2`, `ps_r2`, `ps_create`,
  `ps_options`, `ps_touchpad`, `ps_home`.
- Switch: `switch_a`, `switch_b`, `switch_x`, `switch_y`, `switch_l`, `switch_r`, `switch_zl`, `switch_zr`,
  `switch_minus`, `switch_plus`, `switch_capture`, `switch_home`.
- Any pad: `pad_stick_l`, `pad_stick_r`, `pad_stick_l_click`, `pad_stick_r_click`, `pad_dpad`, `pad_dpad_up`,
  `pad_dpad_down`, `pad_dpad_left`, `pad_dpad_right`.
- Additional binding icons: `pad_stick_l_up`, `_down`, `_left`, `_right` and the same four for
  `pad_stick_r` (the rim is lit gold on the pushed side), `mouse_look_up`, `_down`, `_left`, `_right` (an arrow on
  the mouse's body), `kb_f13` to `kb_f24` and `kb_kp_equals`.
- Classic: `legacy_a`, `legacy_b`, `legacy_z`, `legacy_start`, `legacy_c_up`, `legacy_c_down`, `legacy_c_left`, `legacy_c_right`, `legacy_l`, `legacy_r`, `legacy_stick`.

## An input with no icon

Fallback rule: use the steel cap with a label of the input, at most 9 characters.

1. Write the label in capitals. A character the font lacks becomes `?`. Keep the first 9 characters, or as many as
   fit a cap 48 wide. A space is a glyph of two clear columns.
2. Text width is the sum of the glyph widths plus one clear column between glyphs.
3. Cap width is the text width plus 8. Draw `cap-left`, then `cap-middle` repeated, then `cap-right`.
4. Lay the text centred, its top on row 3 of the 13. First lay it one row lower in the shade tone (30, 27, 24),
   then in the ink tone (236, 228, 208).

`steel_cap_blank()` and `steel_cap_render()` in `code/ui/steel_caps.c` implement this rule.

## Size on screen

One icon pixel is one pixel of the 240 line picture: 4.5 screen pixels at 1080 rows. Draw icons through the same
smoothing as the game's own textures.

## Tones, sampled from Character Select

- Face: (110, 102, 90) at the top to (62, 58, 51) at the bottom, the warm gunmetal of the handle band and the SKINS knob.
- Top line: (172, 142, 58), the gold trim of the windows and the handle, lit.
- Lip: (40, 36, 32). Rim: (18, 15, 12). Letters: (236, 228, 208), the cream of the SKINS label.
