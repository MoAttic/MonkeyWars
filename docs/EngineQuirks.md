# Engine quirks

This port erases the quirks of the 1999 engine that only cost frame time,
memory or stability, and preserves the quirks the player feels. The spec level
record lives in the repository `wiki/` folder and is mirrored to the
[GitHub Wiki](https://github.com/MoAttic/MonkeyWars/wiki) by
`.github/workflows/wiki.yml` on every push to `main` that touches `wiki/**`.

Baseline for this page: `6217116`.

## Spec pages

- `wiki/Home.md`: the boundary and the rules of the record.
- `wiki/Engine-Quirks-Erased.md`: each erased or open engine quirk.
- `wiki/Gameplay-Quirks-Preserved.md`: each preserved feel quirk.
- `wiki/Movement-and-Feel-Spec.md`: clock, tick and input constants.
- `wiki/Quake3-Clean-Code-Audit.md`: audit method and findings log.
- `wiki/Source-Console-and-Loader.md`: console limits and the loader.

## The boundary

- Erased: it exists only because of 1999 hardware, the Fast3D 4:3 assumption
  or a driver bug. Removing it never changes a replay of the cartridge.
- Preserved: the player feels it. Removing it changes a replay.
- Open: still present in the source as shipped, and tracked.

## Erased

- 4:3 bezel and cover: `shim/fast3d/f3d_widescreen.h`, `f3d_menu_cover.h`.
- 2x world target scaling: `shim/fast3d/f3d_world_target.h`.
- Tile GPU invalidation: `SealDiscardInvalidates` in
  `shim/fast3d/f3d_present_policy.h`.
- Mali GLSL redeclaration of `k` in `edge_cleared`:
  `shim/tests/test_f3d_s21_flicker.cpp` keeps it from returning.
- Unknown scissor state: `F3dMenuCoverState` tracks it, so there is no readback.
- VI coupled tick and frame unlock: `shim/boot/loop_clock.h`.
- 4 bit `LoadTile` crop and pitch: `ComputeLoadTileMetrics` in
  `shim/fast3d/f3d_tmem.h`.
- Upfront soundbank decode: `code/audio/s_bank.c` decodes on first play.

## Open

- Nested `Cache_RequestResource` from `Scene_BuildPlacedActors`
  (`code/game/src/OVLGAME/SCENE/SCENE_BUILDPLACEDACTORS.c`).
- `Weapon_DrawWeaponLookupModel` skips the model when `selectedAction >= 18`
  and `Playerai_GetWeaponAmmo` is 0 or less (`code/game/src/AI/WEAPON/WEAPON.c`).
- `COM_COMMANDS` is 32 (`code/qcommon/com_public.h`).

## Preserved

- Movement, acceleration, turn and aim: `shim/tests/test_physics_sacred.c`.
- Game clock of 15 units a second, VI paced ticks:
  `code/game/src/ENGINE/SETN64/SETN64_UPDATEFRAMETIMING.c`.
- Display rate interpolation between ticks: `shim/tests/test_fps_decouple.c`.
- Three point texture filter: `Fast::FILTER_THREE_POINT` in the Fast3D glue
  under `shim/fast3d`.
- Weapon behavior: `code/game/src/AI/WEAPON/WEAPON.c`.
- Arena and Trials structure: `docs/Runner.md`.
- Canonical game font and console framing: `SOURCES.md`,
  `shim/fast3d/f3d_menu_cover.h`.

## Adding a quirk

- Name a file, a symbol and a commit. Skip any quirk without all three.
- Classify it as erased, preserved or open.
- Add a unit test that locks the class.
- Update the matching wiki page in the same change.
- `sh tools/ci/test_wiki.sh` checks page bounds and the mirror workflow.
