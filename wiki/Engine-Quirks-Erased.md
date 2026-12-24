# Engine quirks erased

Baseline `6217116`. Status `erased` means the port no longer shows the quirk.
Status `open` means the symbol is still in the source as shipped.

## Summary

| quirk | status | where |
| --- | --- | --- |
| Fast3D 4:3 bezel and cover | erased | the retired port layer, `f3d_menu_cover.h` |
| 2x world target scaling | erased | the retired port layer |
| tile GPU invalidation | erased | the retired port layer |
| Mali GLSL redeclaration of `k` | erased | the retired port layer |
| unknown scissor state | erased | the retired port layer |
| VI coupled tick and frame unlock | erased | the retired port layer |
| nested `Cache_RequestResource` blocking | open | `code/game/src/OVLGAME/SCENE/SCENE_BUILDPLACEDACTORS.c` |
| empty weapon model skip | open | `code/game/src/AI/WEAPON/WEAPON.c` |
| fixed `COM_COMMANDS` limit | open | `code/qcommon/com_public.h` |
| 4 bit `LoadTile` crop and pitch | erased | the retired port layer |
| upfront soundbank decode stall | erased | the retired port layer |
| 32 bit pad offset overlay views on runtime owners | erased | `code/game/include/COMMON/`, `code/game/src/` |
| one random stream for draw and match code | erased | `code/qcommon/com_rng.c` |

## Fast3D 4:3 bezel and cover

- Fast3D divides every vertex clip x by `k = (target w / h) / (4 / 3)`, so the
  4:3 picture sits centred and a wide view shows more world (hor+).
- Viewports and scissors are stretched across the whole target instead. The
  port reconciles the two in `f3d_widescreen.h`.
- The cartridge rock fills only the centred 4:3 frame. `f3d_menu_cover.h`
  copies the rock layer and redraws it at one uniform scale, so pillars and
  VI margins are never bars.
- Commits: `c2a369f` keeps metal console menus black outside the bezel and
  clears the cover cache. `6217116` restores the console menu cover.

## 2x world target scaling

- `r_renderScale` draws each 3D view into the world target at that scale,
  seals it, and filters it back over its own clip (`docs/Runner.md`).
- A single view at 2X draws, seals and filters 4 times the pixels of native.
- Split screen views used to skip the scale. Commit `e64f79f` draws each view
  at the render scale. Commit `5310626` seals the world target before a region
  depth clear at any scale.

## Tile GPU invalidation

- `SealDiscardInvalidates` in `f3d_present_policy.h` allows
  `glInvalidateFramebuffer` only for a pass that writes every pixel.
- A partial seal that invalidated first returned stale tile memory, which
  flickered between presents on tile GPUs (Adreno, Mali, PowerVR, Apple).
- A `glClear` gives the skipped pixels a defined value at no tile cost.
- Test: the retired port layer. Commit `6217116`.

## Mali GLSL redeclaration of k

- The Mali-G78 of the S21 refused the world seal fragment shader with
  `S0022 Symbol 'k' redeclared`. `edge_cleared` declared a loop counter `k`
  and a local `k` in one body, so the seal program never built.
- Rule now enforced: no shader function declares a name twice, loop counters
  included. Test: `check_seal_shader_declares_each_name_once` in
  the retired port layer.

## Unknown scissor state

- `F3dMenuCoverState` in `f3d_menu_cover.h` carries the caller tracked
  scissor box, enable flag, viewport, program and bindings, so the cover
  restores state with no synchronous `glGet*` readback.
- Only when no tracked state is passed does the cover call
  `glGetIntegerv(GL_SCISSOR_BOX)` and `glIsEnabled(GL_SCISSOR_TEST)`.
- Commit `b54c6e5` takes a native scissor from the top on a game surface.

## VI coupled tick and frame unlock

- The cartridge counts time in VI retraces. The port clock
  (the retired port layer, `OS_VI_GUEST_HZ 60` in the retired port layer) runs the
  simulation at the NTSC rate times speed, 60000/1001 Hz.
- Display refresh, fast vsync swaps and triple buffered swaps never advance
  the clock faster than 1.0x. Pictures are free, ticks are not.
- Test: the retired port layer at 30, 60, 90, 120, 144 and 240 Hz
  holds ticks within 0.5 percent of real time. Commit `556780b`.
- Default `r_fpsUnlock` on: `80865c0` (`code/sys/n64/framerate_settings.h`).

## Nested Cache_RequestResource blocking

- `Scene_LoadGridCells` requests each cell block with
  `Cache_RequestResource(0, key, key, size, 4, ..., g_scene_BuildPlacedInstancesEntry,
  s_gridSectionText, 1)` (`SCENE_BUILDPLACEDACTORS.c:353`, last argument 1).
- `Scene_BuildPlacedActors` calls `Gobjinst_InitializePlacedActor` per object
  (line 178) while it holds the block `handle`. Texture requests in
  `code/game/include/COMMON/TEXTURE_REQUEST.H` call `Cache_RequestResource`
  again, so one request nests inside another and the caller waits on both.
- Status `open`. The no op interrupt pairs around the cache calls were removed
  in `777459f` through `f0326a0`. The nesting itself is untouched.

## Empty weapon model skip

- `Weapon_DrawWeaponLookupModel` (`WEAPON.c`) returns before
  `Geometry_DrawModelResource` when `selectedAction >= 18` and
  `Playerai_GetWeaponAmmo(actor, state) <= 0`.
- The guard has no upper bound in source. The card scope names weapons 18 to 21.
- Status `open`. The weapon model of an empty weapon is dropped, not drawn.

## Fixed COM_COMMANDS limit

- `COM_COMMANDS = 32` in `code/qcommon/com_public.h` sizes
  `Com_CommandEntry entries[]`. `Com_CommandRegister` returns `false` at 32.
- `code/sys/n64/framerate_settings.c` guards with `count > COM_COMMANDS - 2`
  and `tests/framerate/test_framerate.c` fills the table to prove it.
- Companion limits: `COM_CVARS 128`, `COM_COMMAND_QUEUE 8192`. See
  [Source Console and Loader](Source-Console-and-Loader).

## 4 bit LoadTile crop and pitch

- `ComputeLoadTileMetrics` in `f3d_tmem.h` keeps the source image stride
  (pitch) for `LoadTile` and crops by the load rectangle. 4 bit texels pack
  2 per byte, so I4 and IA4 crops are computed in nibbles.
- Tests: the retired port layer, `test_f3d_tex_import.cpp`.
  Commit `4581d1a`.

## Upfront soundbank decode

- A bank used to decode every wave at load. the retired port layer now
  decodes a wave the first time it plays through `MixerLazy.ready`.
- Test: `code/audio/tests/test_mixer_adpcm.c`. Commit `9bb4b7d`.

## 32 bit pad offset overlay views on runtime owners

- Cartridge code overlaid hand written 32 bit pad structs onto live runtime
  owners (`Shared_World`, `SharedPlayer`, `GameplayCamera`, `EffectSystem`,
  and `ControllerProfile`), assuming 4 byte pointers and fixed byte strides.
- Native 64 bit owner cutover replaced those overlays with typed owner fields,
  fixed 64 bit pointer truncation in pool and cinema handles, and guarded
  `g_controllerProfiles` indexing against byte stride overruns.
- Verified by unit tests and real ROM runner scenarios across menus, pause,
  attract demos, and 1P to 4P split screen combat.

## One random stream for draw and match code

- Draw code and match code shared one 32 bit stream, so what was drawn moved
  what the match rolled next.
- Match code now draws from the Shared layer. Sprite frames, ribbon frames and
  the noise alpha compare draw from Local generators, which never move it. See
  [Source Console and Loader](Source-Console-and-Loader).
