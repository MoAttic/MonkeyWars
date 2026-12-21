# Movement and feel spec

Baseline `6217116`. These are the measured constants and tests behind the
preserved feel. None of them is a tuning knob.

## Clock constants

| name | value | source |
| --- | --- | --- |
| `OS_VI_GUEST_HZ` | 60 | `shim/vi_rate.h` |
| NTSC wall rate | 60000/1001 Hz | `OS_VI_NTSC_HZ_NUM` and `OS_VI_NTSC_HZ_DEN` in `shim/n64c_os.h` |
| game clock | 15 units per second | `SETN64_UPDATEFRAMETIMING.c`, `g_frameTimingTicks * 15` |
| tick step at 2 retraces | `2 * 15 / 60 = 0.5` | `shim/tests/test_physics_sacred.c` |
| stick scale | 0.0125 per unit | `NATIVE_LOOK_STICK_FULL` is 80 |

## Tick rule

- The simulation tick is one VI retrace of the guest virtual clock
  (`shim/core/n64c_vi.c`). The wall clock paces retraces at 60000/1001 Hz,
  never at 60.
- `Com_TickClock` (`code/qcommon/com_tick_core.h`) is the accumulator.
  `shim/boot/loop_clock.h` wraps it with anchoring, a stall clamp and a
  step budget (`NATIVE_SIM_MAX_STEPS_DEFAULT`).
- A 5 second stall yields at most `NATIVE_SIM_MAX_STEPS_DEFAULT` (8) ticks and
  `elapsed_ns == N64C_SIM_MAX_ELAPSED_NS` (250000000). Time never runs
  backwards into extra ticks.
- `shim/tests/test_tick_equivalence.c` holds the loop clock and the native
  `Com_TickClock` bit identical.

## Render rate rule

- Render rates tested: 24, 30, 50, 59.94, 60, 75, 90, 100, 120, 144, 165,
  240, 360, 500 and 1000 per second, with jittered frame deltas.
- Every rate gets the same whole number of ticks. Audio task and sample
  cadence stay locked to 1.0x real time within 0.5 percent
  (`shim/tests/test_fps_decouple.c`).
- The renderer interpolates between ticks. It does not replay an interpolated
  picture identical to the last one (`493ebbd`).

## Input rule

- `code/qcommon/com_inputlatch.c` keeps every input sample since the last
  tick, oldest first, and folds them into one command per tick. A press and
  release inside one tick are both seen.
- `native_padproc_move` output has magnitude 1 at 72 angles within 1e-4 and
  keeps direction (dot above 0.9999). Port tuning never exceeds the cartridge
  stick range.
- Commit `52cc434` adds the latch. Commit `b0ed297` moves the press latch out
  of the pad code and counts game frames.

## Sacred sources

The test hashes the numeric literals of the movement, jump, swim, wade,
gravity, drag and collision sources, and fails if port code appears in them
(any `n64c_` call except guest pointer helpers, or any field of view or
widescreen name). Recording a new hash is allowed only for a deliberate change
to the original sources.

## Camera

- Widescreen is hor+: the vertical field of view is kept and more world shows
  left and right (`shim/fast3d/f3d_widescreen.h`).
- Camera split tests: `tests/camera_split`. Sky host view:
  `tests/sky_host_view_guest64`.
