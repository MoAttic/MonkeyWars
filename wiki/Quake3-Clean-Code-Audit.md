# Quake 3 clean code audit

Baseline `6217116`. The audit runs slowly, one slice at a time, whenever a
change touches old console game guts. The reference is the Quake 3 engine split:
a small common layer, a virtual file system, cvars and commands, a fixed
tick simulation and a client command channel.

## Method

- Pick the slice the change already touches. Do not audit by sweeping.
- Name each quirk with a file, a symbol and a commit.
- Classify it: erased, preserved or open (see [Home](Home)).
- Prove the class with a unit test or a runner run, not with a comment.
- Update this wiki, `docs/EngineQuirks.md` and the code comment in one change.

## Quake 3 style layer in the port

| Quake 3 idea | port file | commit |
| --- | --- | --- |
| common engine, cvars, commands | `code/qcommon/com_main.c`, `com_cvar.c`, `com_cmd.c` | `a7a82c5` |
| virtual file system, pk3 or zip packs | `code/qcommon/com_fs.c`, `com_fs_zip.c` | `a7a82c5` |
| fixed tick simulation | `code/qcommon/com_sim.c`, `com_tick.c` | `556780b` |
| client command per tick | `code/qcommon/com_cmdstream.c` | `52cc434` |
| rollback state history | `code/qcommon/com_rollback.c` | `4b9a47c` |
| delta snapshots, prediction | `code/qcommon/com_snapshot.c` | `f35de33` |
| engine interpolation | `shim/fast3d` | `16d1422` |

## Findings log

| date | slice | result | commit |
| --- | --- | --- | --- |
| 2026-12-18 | cache and interrupt pairs | no op interrupt pairs dropped from the cache functions | `777459f` to `f0326a0` |
| 2026-12-18 | audio decode | decode moved from bank load to first play | `9bb4b7d` |
| 2026-12-18 | 4 bit textures | crop and pitch unified | `4581d1a` |
| 2026-12-18 | tile GPUs | partial seals no longer invalidate | `6217116` |
| 2026-12-18 | Mali shader | duplicate `k` in `edge_cleared` removed | `6217116` |
| 2026-12-18 | scissor | native scissor taken from the top | `b54c6e5` |
| 2026-12-17 | frame loop | loop on the native tick clock arithmetic | `556780b` |

Open slices: nested `Cache_RequestResource` in `Scene_LoadGridCells`,
the `Weapon_DrawWeaponLookupModel` empty weapon skip, and the 32 entry
`COM_COMMANDS` table. See [Engine Quirks Erased](Engine-Quirks-Erased).

## Checks the audit relies on

- `shim/tests/test_physics_sacred.c` for preserved movement.
- `shim/tests/test_fps_decouple.c` and `test_tick_equivalence.c` for the tick.
- `shim/tests/test_f3d_s21_flicker.cpp` for tile GPU and Mali rules.
- `tools/ci/test_wiki.sh` for these wiki pages and their workflow.

## Style of a finding

- Lead with the measured condition, then the file and symbol.
- State the build or platform affected and the fix commit.
- Keep one finding per heading, one table row per fact.
