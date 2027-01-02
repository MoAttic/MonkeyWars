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

- 4:3 bezel and cover: the retired port layer, `f3d_menu_cover.h`.
- 2x world target scaling: the retired port layer.
- Tile GPU invalidation: `SealDiscardInvalidates` in
  the retired port layer.
- Mali GLSL redeclaration of `k` in `edge_cleared`:
  the retired port layer keeps it from returning.
- Unknown scissor state: `F3dMenuCoverState` tracks it, so there is no readback.
- VI coupled tick and frame unlock: the retired port layer.
- 4 bit `LoadTile` crop and pitch: `ComputeLoadTileMetrics` in
  the retired port layer.
- Upfront soundbank decode: the retired port layer.
- Slow Time left held weapons at full speed. The Nintendo 64 scaled the global
  `g_frameElapsedTime` by 0.25 in `Player_UpdateBodyMovementAndActions` and put
  the full step back before `Gobjinst_UpdateActorController` ran the held
  weapon. The body slowed and the firing animation did not. Each player now has
  one clock, `code/game/include/COMMON/PLAYER_TIME_SCALE.H`, and the weapon takes
  `Player_WeaponFrameStep`. The player feels this one, so a replay with Slow Time
  changes. Tests: `tests/player_time_scale`, `tests/weapon_trigger`.

## Open

- Nested `Cache_RequestResource` from `Scene_BuildPlacedActors`
  (`code/game/src/OVLGAME/SCENE/SCENE_BUILDPLACEDACTORS.c`).

## Preserved

- Movement, acceleration, turn and aim: the retired port layer.
- Game clock of 15 units a second, VI paced ticks:
  `code/game/src/ENGINE/GAMEFLOW/UPDATEFRAMETIMING.c`.
- Display rate interpolation between ticks: the retired port layer.
- Three point texture filter: `R_TEXFILTER_THREE_POINT` in
  `code/renderer/r_public.h`.
- Weapon behavior: `code/game/src/AI/WEAPON/WEAPON.c`.
- `Weapon_DrawWeaponLookupModel` skips the model when `selectedWeapon >= 18`
  and `Playerai_GetWeaponAmmo` is 0 or less (same file).
- Arena and Trials structure: `docs/Runner.md`.
- Canonical game font and console framing: `SOURCES.md`,
  the retired port layer.

## Adding a quirk

- Name a file, a symbol and a commit. Skip any quirk without all three.
- Classify it as erased, preserved or open.
- Add a unit test that locks the class.
- Update the matching wiki page in the same change.
- The `ci_wiki` test (`tools/ci/test_wiki.c`) checks page bounds and the mirror workflow.
