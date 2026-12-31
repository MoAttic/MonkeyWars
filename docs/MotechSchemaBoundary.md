# MoTech schema boundary

Measured on MonkeyWars `f5fbcf8d2701`, MoAExampleMods `1f4f3cfa3237` and the pinned MoTech `4ba210c969cb`.
MoTech `main` is 16 commits past the pin. None of them changes a schema file or one of the headers audited here.

## Decision

`motech.select-exit/1` stays in MoTech. MoTech implements it as an optional module: it has a header
(`include/motech/select_exit.h`), a reader (`src/pack/select_exit.c`), a schema file and a test, and `docs/Genres.md` of
MoTech lists it for any title with a roster of characters. It names no weapon and no MonkeyWars rule.

The four headers below stay in MoTech.

## Classification

The test used: the engine owns a `motech.` id when MoTech reads or writes it.

| Schema | Reader or writer | Class | Action |
| --- | --- | --- | --- |
| `pack`, `rig`, `clips`, `cues`, `ragdoll` | MoTech, with schema file | Engine | Keep |
| `achievements`, `light-style` | MoTech, no schema file | Engine | Keep |
| `select-exit` | MoTech, with schema file | Engine, optional module | Keep (see above) |
| `weapon` | MonkeyWars `pack_weapon.c`, MoAExampleMods `weapon.c` | Game | `monkeywars.` |
| `pickup` | MonkeyWars `pack_pickup`, MoAExampleMods `pickup.c` | Game | `monkeywars.` |
| `gibs` | MonkeyWars `pack_fighter.c`, MoAExampleMods `gibs.c` | Game | `monkeywars.` |
| `atmosphere`, `lights`, `light-profile`, `baked-light`, `sky` | MonkeyWars asset readers | Title-owned, generic in content | Open |
| `level`, `spawns`, `waypoints`, `camera-tour` | MonkeyWars level and arena code | Title-owned, generic in content | Open |
| `skins` | MoAExampleMods writes it, no MonkeyWars reader found | Title-owned | Open |

The last three rows are outside the four audited names. MoTech at the pin does not mention any of those ids, so they carry the
engine prefix without an engine owner. Each needs one of two follow-ups: move its reader into MoTech, or rename it.

## Headers MonkeyWars consumes

| Header | Verdict | Evidence | MonkeyWars users |
| --- | --- | --- | --- |
| `debris.h` | Generic engine | Throws and culls free bodies of any Physics plugin. No body, gore or weapon term. | `fighter/gore.h`, one test header |
| `death_handoff.h` | Generic, optional module for limbed bodies | A clip is a number of the game and the marks are game content. | `fighter/death_takes.h`, `fighter/fighter_doll.h` |
| `ragdoll_anatomy.h` | Generic, optional module for human joints | Joint ranges and binding for a humanoid with a tail. | `assets/pack_doll.c`, `assets/pack_fighter.h`, `fighter/` |
| `character_doll.h` | Generic, optional module for a character roster | Reads the engine schema `motech.ragdoll/1`. | `assets/pack_fighter.c` |

None of the four is game cruft. One tuning value sits in the engine: `MOTECH_DEATH_RELEASE_SECONDS 0.4`. It is only the
default for a clip without a mark, and its comment says the owner set it for every game.

The audit confirms that MoTech has no weapon, pickup or gib code. A word search of `src`, `include` and `plugins`
finds comments and one toy field in `conformance_toy`.

`motech.pack/1` holds `schema`, `id`, `kind`, `title` and `content`. MoTech reads `content.characters` and the game names every
other list (`arenas`, `weapons`, `ammo_pools`, `unlocks`, `earned_only` for MonkeyWars), so the envelope requires no list that a
genre does not have. MonkeyWars itself requires `characters`, `arenas`, `weapons` and `ammo_pools`.

## Game schemas

The game owns `monkeywars.weapon/1`, `monkeywars.pickup/1` and `monkeywars.gibs/1`. The prefix matches `monkeywars.trials/1`.
No reader accepts another name for these documents. MonkeyWars reads them and MoAExampleMods writes them, so both change
together. An installed pack that holds `weapon.json`, `pickups.json` or `gibs.json` under another schema is refused and has to
be built and installed again.
