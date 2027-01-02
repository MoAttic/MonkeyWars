# Engine quirks erased

Status `erased` means the port no longer shows the quirk. Status `open` means
the symbol is still in the source as shipped.

## Summary

| quirk | status | where |
| --- | --- | --- |
| Fast3D display list rendering | erased | `code/renderer/` |
| pinhole gaps at level T junctions | erased | `code/renderer/r_weld.h` |
| thin gaps between the parts of a weapon | erased | `code/renderer/r_lip.h` |
| fighters and weapons lit by one grid cell | erased | `code/game/src/ENGINE/SCENE/SCENE_REGISTERACTORINSCENELISTS.c` |
| fixed console command table | erased | the MoTech console |
| models loaded while placed actors build | erased | `code/game/src/OVLGAME/SCENE/SCENE_BUILDPLACEDACTORS.c` |
| frame step read from the host clock | erased | `code/game/include/COMMON/FIXED_STEP.H` |
| 32 bit pad offset overlay views on runtime owners | erased | `code/game/` |
| one random stream for draw and match code | erased | `code/qcommon/com_rng.c` |
| held weapons at full speed under Slow Time | erased | `code/game/include/COMMON/PLAYER_TIME_SCALE.H` |

## Fast3D display list rendering

- The tree carries no Fast3D interpreter. `code/renderer` draws the game
  through the MoTech renderer interface.
- `code/sys/shaders/triangle.frag` keeps the three point filter as a shader, see
  [Gameplay Quirks Preserved](Gameplay-Quirks-Preserved).

## Pinhole gaps at T junctions

- Level meshes miss the placement lattice by up to 0.19 units. The console hid the
  gaps with coverage anti aliasing, a GPU leaves thin lines of the fog colour.
- `R_WeldPlace` in `code/renderer/r_weld.h` puts each corner of a level piece that
  lies within `R_WELD_REACH` of the lattice exactly on it, so neighbours meet.

## Thin gaps between the parts of a weapon

- A weapon is several shells on several bones. The faces its player was not meant
  to see are left out, so a shell ends in an open rim. Where two such rims run along
  each other, a thin line of the world shows between them.
- `R_LipsFind` in `code/renderer/r_lip.c` finds those rims when the model is
  registered. Each one gets a strip that goes on in the plane of its face for
  `R_LIP_SHARE` of the size of the model and moves with the bone of the rim.
- A rim that ends in the open is outline and gets no strip.
- The body of a fighter is one closed shell, so it has no rims. A gap of one pixel
  between two folded limbs is open space and stays.

## Fighters and weapons lit by one grid cell

- A level lists its lamps by grid cell, and the boxes of two cells can overlap. Walls
  and props take the lamps of every cell that reaches them. A fighter and the weapon
  in its hand took those of the first cell in the list, ten at most, so the weapon
  could be black between lit walls.
- `Scene_SampleWorldLighting` now asks `Lighting_QueryWorldLightVolumes`, as the
  walls do.
- A fighter and its weapon are lit from one place. Where the lamps leave that place at
  the floor of every channel, as where none reaches it, they were black while the walls
  kept their own shading. Such a place now takes the light of the level.

## Held weapons at full speed under Slow Time

- The Nintendo 64 scaled the global `g_frameElapsedTime` by 0.25 while
  `Player_UpdateBodyMovementAndActions` ran and then put the full step back. The
  held weapon was stepped after that, by `Gobjinst_UpdateActorController`. A slowed
  player moved at a quarter of the pace and fired at the full one.
- Each player now has one clock, and `Player_WeaponFrameStep` gives the held weapon
  its step. Slow Time itself still ends on the time of the world.
- The player feels this fix, so a replay of the cartridge with Slow Time changes.
- Tests: `tests/player_time_scale`, `tests/weapon_trigger`.

## Fixed command table

- The port once sized its own command table. Commands now register on the
  MoTech console through `motech_console_register`.
- Game commands: see [Source Console and Loader](Source-Console-and-Loader).

## Models loaded while placed actors build

- `Scene_BuildPlacedActors` is a load callback, and building an actor asks the
  resource cache for its model.
- Every model is now prefetched and pinned first
  (`Gobjinst_PrefetchPlacedActor`), before
  `Gobjinst_InitializePlacedActor` runs.

## Frame step

- A game frame passes `GAME_FRAME_TIME_UNITS`, cinema sequences included. The
  step never reads the host clock. See
  [Movement and Feel Spec](Movement-and-Feel-Spec).

## 32 bit pad offset overlay views on runtime owners

- Cartridge code overlaid hand written 32 bit pad structs onto live runtime
  owners, assuming 4 byte pointers and fixed byte strides.
- Typed owner fields replaced those overlays.
- `tools/ci/runtime_overlay_lint.c` refuses new overlays in `code/game`.

## One random stream for draw and match code

- Draw code and match code shared one 32 bit stream, so what was drawn moved
  what the match rolled next.
- Match code now draws from the Shared layer. Sprite frames, ribbon frames and
  the noise alpha compare draw from Local generators, which never move it. See
  [Source Console and Loader](Source-Console-and-Loader).

## A mine that went off twice

- The cartridge let each player in reach set off an armed mine in the same step.
  The second one dealt the blast again, and its release ended the effect that had
  taken the free slot.
- `touch_players` in `code/game/src/ENGINE/PARTICLE/PARTICLE.c` ends at the first
  contact. The one blast still reaches every player in its radius.
