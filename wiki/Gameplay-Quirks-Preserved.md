# Gameplay quirks preserved

Baseline `6217116`. Preserved means no port code scales, bends or replaces
the behavior. Each row names the file that locks it.

## Summary

| quirk | lock |
| --- | --- |
| movement, jump, swim, wade, gravity, drag, collision | `shim/tests/test_physics_sacred.c` |
| stick acceleration and deadzone feel | `shim/tests/test_physics_sacred.c`, `code/input/native_padproc.h` |
| turn and aim feel | `tests/turret_track/test_turret_track.c` |
| 15 unit game clock, VI paced ticks | `code/game/src/ENGINE/SETN64/SETN64_UPDATEFRAMETIMING.c` |
| fixed tick, display rate interpolation | `shim/tests/test_fps_decouple.c` |
| N64 three point texture filter | `shim/fast3d/n64c_f3d.cpp` |
| weapon behavior | `code/game/src/AI/WEAPON/WEAPON.c` |
| arena and Trials structure | `tests/trials_whoosh`, `docs/Runner.md` |
| canonical game font | `shim/fast3d/f3d_menu_font.h`, `SOURCES.md` |
| console framing aesthetic | `shim/fast3d/f3d_menu_cover.h` |

## Movement

- The movement, jump, swim, wade, gravity, drag and collision sources carry no
  port code. The numeric literals of each, in order, hash to recorded values.
- A physics constant or formula term cannot change without the test failing.
  Only a deliberate edit to the original sources may re-record the hashes.

## Acceleration, turn and aim

- The stick bytes are read at 0.0125 per unit, so the arena full deflection of
  80 is a forward speed of exactly 1 (`NATIVE_LOOK_STICK_FULL`).
- `native_padproc_move` keeps direction (dot product above 0.9999) and never
  exceeds magnitude 1 at any of 72 sampled angles.
- Turret tracking keeps the cartridge response: `tests/turret_track`.

## Simulation tick and interpolation

- `g_frameElapsedTime = (g_frameTimingTicks * 15) / refresh` in
  `SETN64_UPDATEFRAMETIMING.c`. The game clock moves 15 units a second.
- One tick is one VI retrace. For render rates from 24 to 1000 pictures a
  second, the guest receives the same whole number of ticks.
- The picture between ticks is interpolated by the renderer only. A picture
  that repeats the last one is not replayed (commit `493ebbd`).
- Detail: [Movement and Feel Spec](Movement-and-Feel-Spec).

## N64 three point texture filter

- `n64c_f3d.cpp` lists `Fast::FILTER_THREE_POINT`, `FILTER_LINEAR` and
  `FILTER_NONE` as the user choices. Three point is the cartridge look.
- `f3d_tmem.h` reads a single texel where the blend weights are 0 or 1, so
  2D rectangles stay sharp (commit `bb28cfd`).

## Weapon behavior

- Fire state callbacks, charge rate and the secondary action stay as shipped:
  `Weapon_InitializeFireStateCallbacks` and the `g_weaponInfoByType` charge
  scale in `WEAPON.c`.
- Optional dynamic weapon lighting is a render option and does not touch
  weapon logic (`shim/fast3d/f3d_dynamic_lights.h`).

## Arena and Trials structure

- Trials flow from Character Select through the trial catalog to a result.
  The `trials-1p-win` and `trials-1p-cathedral-preview` runner runs hold it
  (`docs/Runner.md`, `tests/trials_whoosh`).
- Arena, character and cheat unlocks follow the cartridge profile.

## Canonical game font and console framing

- Title wordmark uses the Pixel Sagas Turok font (`SOURCES.md`). Menu text is
  drawn with the cartridge font span `kMenuFontBegin` to `kMenuFontEnd`.
- Metal console framing stays: menus are black outside the bezel (`c2a369f`)
  and the rock cover keeps the console pane (`6217116`).
