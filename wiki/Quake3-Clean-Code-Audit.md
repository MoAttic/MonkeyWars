# Quake 3 clean code audit

The audit runs slowly, one slice at a time, whenever a change touches old
console game guts. The reference is the Quake 3 engine split: a small common
layer, a virtual file system, cvars and commands, a fixed tick simulation and a
client command channel.

## Method

- Pick the slice the change already touches. Do not audit by sweeping.
- Name each quirk with a file and a symbol.
- Classify it: erased, preserved or open (see [Home](Home)).
- Prove the class with a unit test or a runner run, not with a comment.
- Update this wiki, `docs/EngineQuirks.md` and the code comment in one change.

## Quake 3 style layer in the port

The engine core is MoTech, pinned in `cmake/motech.cmake`.

| Quake 3 idea | where |
| --- | --- |
| console and commands | MoTech console, `code/sys/sys_commands.c`, `code/qcommon/com_matchcmd.c` |
| cvars | MoTech cvars, `code/sys/sys_cvars.c` |
| virtual file system and packs | MoTech VFS, `code/assets/pack_plugin.h` |
| mod list | `code/qcommon/pack_mods.c` |
| fixed tick simulation | `code/game/include/COMMON/FIXED_STEP.H` |
| seeded match random numbers | `code/qcommon/com_rng.c` |
| interpolation | `code/renderer/r_interp.h` |

## Findings

| slice | result |
| --- | --- |
| renderer | Fast3D removed, the game draws through `code/renderer` |
| placed actors | models are pinned before the build |
| command table | commands register on the MoTech console |
| random numbers | draw code no longer moves the match stream |

See [Engine Quirks Erased](Engine-Quirks-Erased).

## Checks the audit relies on

- `tests/test_sim_tick.c` for the simulation step.
- `tests/test_world_seal.c` for the world seal rule.
- `code/input/tests/test_padproc.c` for stick processing.
- `tools/ci/runtime-overlay-lint.sh` for runtime records.
- `tools/ci/test_wiki.sh` for these wiki pages and their workflow.

## Style of a finding

- Lead with the measured condition, then the file and symbol.
- State the build or platform affected.
- Keep one finding per heading, one table row per fact.
