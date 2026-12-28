# Movement and feel spec

These are the constants behind the preserved feel. None of them is a tuning
knob.

## Clock constants

| name | value | source |
| --- | --- | --- |
| `GAME_TICK_HZ` | 60 simulation steps a second | `FIXED_STEP.H` |
| `GAME_TICKS_PER_FRAME` | 2, so 30 game frames a second | `FIXED_STEP.H` |
| `GAME_TIME_UNITS_PER_SECOND` | 15 | `FIXED_STEP.H` |
| `GAME_FRAME_TIME_UNITS` | `2 * 15 / 60 = 0.5` | `FIXED_STEP.H` |
| `SYS_ENGINE_TICK_RATE` | 60 ticks a second | `code/sys/sys_public.h` |
| stick scale | 0.0125 per unit | `NATIVE_LOOK_STICK_FULL` is 80 |

`FIXED_STEP.H` is `code/game/include/COMMON/FIXED_STEP.H`.

## Step rule

- One engine tick is one simulation step. `Game_StepFrame` builds a game frame
  every second step.
- `Game_IsFixedStep` accepts only a tick of 1/60 of a second.
- Nothing in the step reads a clock or a display rate, so the same ticks give
  the same simulation on any host.
- `UPDATEFRAMETIMING.c` sets `g_frameElapsedTime` to
  `GAME_FRAME_TIME_UNITS` on every frame. Nothing else writes it.
- Slow motion (0.25), haste (1.33333337) and a stun scale the step of one
  player. `PLAYER_TIME_SCALE.H` computes that step, and it is passed on as a
  parameter. Slow motion also holds back the weapon and the shots of its player.
- Test: `tests/player_time_scale/test_player_time_scale.c`.
- Test: `tests/test_sim_tick.c`.

## Render rate rule

- Every render presents a picture, so the simulation rate never caps the
  pictures (`code/sys/sys_frame.c`).
- With the unlock (`r_fpsUnlock`) the `r_fpsCap` choice decides the pace. Without
  it the display rate does.
- The defaults are unlock on, cap `max` and vsync on: the display alone sets the
  pace.
- The menus step 30 times a second and every render draws them between two steps.
- The renderer interpolates between ticks. `Game_FramePhase` gives the fraction
  the menus and prompts use.
- The eye of a walking player, the fighters and the lifts glide between two built
  frames, while the mouse turns the view in every picture.
  Test: `tests/game_camera_split_aim_and_fov_determinism/test_walk_look.c`.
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
