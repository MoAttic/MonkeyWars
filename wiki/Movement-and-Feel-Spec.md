# Movement and feel spec

These are the constants behind the preserved feel. None of them is a tuning
knob.

## Clock constants

| name | value | source |
| --- | --- | --- |
| `sim_hz` | simulation steps a second: 60 by default, 30 to 240 | `code/sys/sys_cvars.c` |
| `GAME_AUTHORED_HZ` | 30 authored frames a second, the frames of the cartridge | `FIXED_STEP.H` |
| `GAME_TIME_UNITS_PER_SECOND` | 15 | `FIXED_STEP.H` |
| `GAME_AUTHORED_STEP` | `15 / 30 = 0.5` units in one authored frame | `FIXED_STEP.H` |
| frame step | `15 / sim_hz` units: 0.5, 0.25, 0.125 and 0.0625 at 30, 60, 120 and 240 | `Game_StepUnits` |
| stick scale | 0.0125 per unit | `NATIVE_LOOK_STICK_FULL` is 80 |

`FIXED_STEP.H` is `code/game/include/COMMON/FIXED_STEP.H`.

## Step rule

- One engine tick is one simulation step and builds one game frame.
- `sim_hz` is read when the game starts and sets the tick rate of the engine. A
  change takes effect at the next start.
- The step is as long as the tick. `Game_IsTickLength` refuses only a tick of no
  length.
- The menus and the counters of the cartridge step on authored frames, 30 a second
  at any tick rate. `Game_AuthoredFrameDue` tells which built frames those are.
- A mode switch waits two authored frames of time and then builds two frames of an
  authored frame each, so it lasts as long at any tick rate.
- The double tap, the short hold and the repeat of a held button count time and not
  ticks.
- Nothing in the step reads a clock or a display rate, so the same ticks give
  the same simulation on any host.
- `UPDATEFRAMETIMING.c` sets `g_frameElapsedTime` to `Game_FrameStep` on every
  frame. Nothing else writes it.
- Slow motion (0.25), haste (1.33333337) and a stun scale the step of one
  player. `PLAYER_TIME_SCALE.H` computes that step, and it is passed on as a
  parameter. Slow motion also holds back the weapon and the shots of its player.
- Test: `tests/player_time_scale/test_player_time_scale.c`.
- Test: `tests/test_sim_tick.c`.
- Test: `tests/rate_parity` compares play at 30, 60, 120 and 240 steps a second.

## Render rate rule

- Every render presents a picture, so the simulation rate never caps the
  pictures (`code/sys/sys_frame.c`).
- With the unlock (`r_fpsUnlock`) the `r_fpsCap` choice decides the pace. Without
  it the display rate does.
- The defaults are unlock on, cap `max` and vsync on: the display alone sets the
  pace.
- The menus step with every tick by its length, and every render draws them at its own time.
- The renderer interpolates between ticks. `G_FramePhase` gives the fraction of
  the tick for the world and the fade, and `menu_lag_set` tells the menus how far
  behind the newest tick the render stands.
- The eye of a walking player, the fighters and the lifts glide between two built
  frames, while the mouse turns the view in every picture.
  Test: `tests/game_camera_split_aim_and_fov_determinism/test_walk_look.c`.
- The loop names the time between two pictures to the engine, which steps by whole
  ones, so an early or late wake up moves nothing on the screen
  (`motech/picture_clock.h`). A variable refresh display and an uncapped picture
  pass the measured time.
- The feet are set on the ground in one step, and the eye comes after them on a
  spring (`code/game/include/PORT/PLAYER_EYE.H`), so stairs and the facets of an
  arena do not shake the view. The body that others see is drawn as far off its
  feet, and what is shot at stays with the feet.
  Test: `tests/motion_smoothness/test_motion_smoothness.c`.
- The authored 30 Hz cadence is swept over many render rates in
  `tests/framerate/test_cadence.c`.

## Input rule

- A press of a pad button released before the next tick is latched and still
  read (`code/input/in_pad.c`). A wheel notch is held the same way.
- The renderer may add the mouse turn since the last tick to the camera, a late
  latch that leaves the simulation alone (`code/input/in_look.h`).

## Pad defaults

- Move and look dead zones default to 24 percent, radial
  (`IN_PadprocDefaults` in `code/input/in_padproc.h`).
- Move sensitivity 16 is a gain of 1.0.
