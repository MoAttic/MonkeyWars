# Gameplay quirks preserved

Preserved means the port keeps the behavior the player feels. Each row names
where it lives.

## Summary

| quirk | where |
| --- | --- |
| stick scale and dead zone feel | `code/input/in_look.h`, `code/input/in_padproc.h` |
| 15 unit game clock, 30 authored frames a second | `code/game/include/COMMON/FIXED_STEP.H` |
| display rate interpolation between steps | `code/renderer/r_interp.h` |
| three point texture filter | `code/sys/shaders/triangle.frag` |
| empty high weapons show no first person model | `code/game/src/AI/WEAPON/WEAPON.c` |
| weapon behavior | `code/game/src/AI/WEAPON/WEAPON.c` |
| arena and Trials structure | `tests/trials_whoosh`, `docs/Runner.md` |
| canonical game font | `SOURCES.md` |

## Stick input

- A full deflection is `NATIVE_LOOK_STICK_FULL` (80). The game reads 0.0125 per
  unit, so 80 is a value of exactly 1.
- `IN_PadprocMove` applies the dead zones to the whole stick vector in the
  radial shape, so direction is kept, and clamps the magnitude to 1.
- Tests: `code/input/tests/test_padproc.c`.

## Simulation step and interpolation

- One game frame is built every simulation step. Detail:
  [Movement and Feel Spec](Movement-and-Feel-Spec).
- Pictures between steps are interpolated by the renderer only.

## Three point texture filter

- `SYS_TEXTURE_FILTER_THREE_POINT` selects the cartridge look. The GPU backends
  run it in the shader over a point sample.
- Hardware and point filtering are the other choices (`Sys_TextureFilter`).

## Empty weapon model

- `Weapon_DrawWeaponLookupModel` draws no first person model for weapons 18 and
  up while their ammunition slot is empty.
- The source marks it as a gameplay feel quirk that stays.

## Weapon behavior

- Fire state callbacks, charge rate and the secondary action stay as shipped:
  `Weapon_InitializeFireStateCallbacks` and the `g_weaponInfoByType` charge
  scale in the game source.

## Arena and Trials structure

- Trials flow from Character Select through the trial catalog to a result.
  See `docs/Runner.md` and `tests/trials_whoosh`.
- Arena, character and cheat unlocks follow the cartridge profile, with one change:
  the four starters (Turok, Mantid Drone, Adon and Elite Guard) are open in every
  play mode. The cartridge hid the Mantid Drone in the one player Trial until a
  ladder was finished with Adon.

## Canonical game font

- The title wordmark uses the Pixel Sagas Turok font (`SOURCES.md`).
