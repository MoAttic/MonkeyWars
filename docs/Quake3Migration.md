# Quake 3 module migration

This plan takes the 615 tracked files of `code/game/src` to Quake 3 modules. [The directory map](Quake3DirectoryMap.md)
names a target for every file group. Counts were taken at `c4802211d`. Targets come from directory names, file names,
include searches and some module docblocks, not from reading every function. Each wave checks its targets first.

## Target structure

| Folder | Prefix | Holds |
|---|---|---|
| `code/game` | `g_`, `ai_`, `bg_` | Rules, entities, items, weapons, bots, movement |
| `code/cgame` | `cg_` | Camera, view, HUD, effects |
| `code/ui` | `ui_` | Menus and front end pages |
| `code/qcommon` | `com_`, `cm_`, `msg_` | Math, memory, collision, shared data |
| `code/renderer` | `r_` | Drawing, models, textures, lights |
| `code/server` | `sv_` | Match state that a network peer receives |
| `code/client` | `cl_`, `snd_` | Input, sound start, cinematics |

## What counts as migrated

The owner's standard, given on 2027-01-01, is a "clean code rewrite in the quake 3 shape that makes sense regarldess of
if the crufty code is decomp sourced or us being silly and coding decomp like". It binds every wave, and it binds code
written for the port too. A file has migrated when it was rewritten for its new module and the old file is gone. A plain
move does not count. Every wave does the rework that applies to its files:

- Split by side. Rules go to `g_`, drawing and sound to `cg_`, pages to `ui_`.
- Give each module one header and delete the local `extern` lines. `docs/changelogs/1.1-audit.md` counted 2996.
- Delete `#line` lines (2979), `include_asm.h` includes (265 files) and dead region branches (588 in 158 files).
- Delete functions with no caller and no test (251). These four counts are from 2026-12-28.
- Name functions for their module. Leave no forwarding header, wrapper or old name.
- Keep behavior. Existing tests pass before and after, and missing rules get a test first.

## Phases, lowest risk first

| Phase | Directories | Files | Main rework | Gate to start |
|---|---|---|---|---|
| 0 | Dead data and checks | 0 | Delete unused manifests, widen one check | None |
| 1 | AWARDS, PLAYERSTORE, TRIALS, NET | 12 | Rewrite AWARDS as rules, badge art and observer | Perf priority lifted |
| 2 | MENU, FRONTEND, ITEMMENU | 102 | Pages to `ui_`, team and trial rules out of pages | Phase 1 |
| 3 | ONSCRN, FX | 15 | Start `code/cgame`, separate layout from drawing | `rw_cgame` slice |
| 4 | ACHIEVE, OVLGAME, PICKUP, FIGHTER, ARMS, WEAPONS | 51 | One entity and item path for cartridge and pack content | Card `CFbcPAFjtcCk` settled |
| 5 | DATA | 37 | Each table gets its owner module | Phase 4 |
| 6 | AI, CAMERA | 165 | Break up long functions, split `bg_` movement from `ai_` | CPU and Android cards closed |
| 7 | ENGINE | 233 | Cut game, common and renderer apart | CPU, GPU and Tiny cards closed |

The phases sum to 615 files. Performance work has priority now, so no code wave is running.

The open performance cards are `XsTcii2Jqv7I` (CPU), `wnmbx9IGdV9z` (GPU), `culsojjnIFvX` (Android) and `n1FyuIFNxma5`
(Tiny). `CFbcPAFjtcCk` refactors weapons and pickups and overlaps phase 4.

## Phase 0

- Delete `code/game/blobs.toml` (107247 lines), `layout.json`, `config.toml` and `versions/`. A search found no build step
  that reads them. The 1.1 audit says the same.
- `cmake/tools/pointer_truncation.c` scans `code/game/src` alone. Point it at `code/game` before a file leaves `src`,
  or reworked files lose the check without a failure.
- `tools/ci/fatal_sites.txt` names files by path. Each wave updates its rows.
- `code/ui` builds under stricter warnings than `code/game`. A menu file must be clean before it enters `code/ui`.

## DF2K

DF2K card `ZSlOmwGMhksl` owns the DF2K inventory and slices. Both games use the folders and prefixes above. DF2K at
`cc0753cd` already has `client`, `game`, `level`, `qcommon`, `renderer`, `sys` and `ui`, and has no `cgame` or `server`.

## First wave state

No code has changed. The first wave is the clean rewrite of AWARDS, 4 files and 1566 lines, into `game/g_awards.c`,
`game/g_career.c`, `cgame/cg_awards.c` and `client/cl_observer.c`. Its headers in `code/game/include/PORT` are rewritten
with it: `ACHIEVEMENTS.H`, `CAREER.H`, `CARTRIDGE_MEMORY.H` and `OBSERVER.H`. No file in AI, CAMERA, ENGINE or the
renderer includes them. `code/cgame` needs its `rw_cgame` slice in this wave. The tests in `tests/awards` and
`tests/observer` must pass before and after.

ACHIEVE is not an isolated leaf, because `AI/PLAYERAI/PLAYERAI.c` and
`ENGINE/SCENE/SCENE_DRAWTRANSPARENTOBJECTS.c` call it. It stays in phase 4.
