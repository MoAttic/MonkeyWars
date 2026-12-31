# Games on MonkeyWars

MonkeyWars is the engine and the port: the window, input, sound, renderer, menus, packs, mods, network play and save files. It
is no game by itself.

*Turok: Rage Wars* is a game on MonkeyWars. It stands beside *Turok 1*, *Turok 2* and *Turok 3* as an equal.
`code/qcommon/com_game.c` holds one row for each:

| Id | Game | Progress |
|---|---|---|
| `ragewars` | Turok: Rage Wars | Controller Pak |
| `turok1` | Turok: Dinosaur Hunter | save file |
| `turok2` | Turok 2: Seeds of Evil | save file |
| `turok3` | Turok 3: Shadow of Oblivion | save file |

The Trials list holds THE ARENA, the campaign of *Turok: Rage Wars*, and THE NETHERSCAPE. No other game, mod or pack adds an
entry. In 1.1 THE NETHERSCAPE is a greyed row that nobody can choose.

A new climb of The Netherscape opens with its intro, one sentence on the page of the match entry screen. Any button leads
on to character select. Continue and the Trials of The Arena never show it.

The match entry screen stands before a match that starts from Create Match or The Gauntlet. It reads ENTERING and the name of the
place: the arena, RANDOM ARENA or THE GAUNTLET. Any button starts the match. No option turns the screen off.

On the map page of Create Match the pointer or the cursor chooses an arena, and one press on it leads on. The arena shows at the
bottom left: its picture, its name, its mode and whether teams play, with how to win over it. RANDOM and GAUNTLET show the emblem
of the mode.

On a map of the Trials for one the stage under the pointer or the cursor shows at the bottom left: its arena, its name, its mode and its
goal. One press on a stage opens its matchup, with your side on the left and the rivals on the right. The match waits for ENTER MATCH,
and GO BACK leads to the map.

On a map for two each fighter has a window on the left. One press on a stage slides out the right console, with ENTER MATCH and GO BACK
at the top and the stage under them. GO BACK slides it in again.

A Quickmatch has no such screen: ENTER MATCH under its players starts it. Inside a Gauntlet or a run of random arenas, and after a
Quickmatch, NEXT MATCH on the results starts the next match at once.

One player or two who pick a saved player first choose between NEW GAME, CONTINUE and GO BACK, which leads to the main menu. A Trial
with a kept run says NEW RUN and CONTINUE RUN, and a new run asks before it takes the place of the kept one.

| Results after | Buttons |
|---|---|
| Create Match | REMATCH plays the same match again, ARENAS opens the map page, QUIT opens the main menu |
| The Gauntlet and random arenas | NEXT MATCH, ARENAS and QUIT. After the last arena of a Gauntlet, ARENAS and QUIT |
| Quickmatch | NEXT MATCH and QUIT |
| The Trials of the cartridge | CONTINUE opens the map and QUIT the main menu. For two players both open their map, as on the cartridge |
| The Netherscape | CONTINUE opens the map of the run |

The back button presses the last of them.

An id with no row is a mod or a pack, and its progress goes to the save file. The Netherscape belongs to MonkeyWars and uses the save
file too.

`code/game` is the game module of *Turok: Rage Wars*. The engine loads it through `code/game/g_public.h` as the plugin
`ragewars`, and every match runs on its rules. The plugins of the port are named `monkeywars.renderer` and `monkeywars.audio`. The files of its cartridge are in
`games/ragewars/`. The other games come as packs in `packs/<id>/`.

## Where progress goes

A player comes from a Controller Pak, which holds the name and the *Turok: Rage Wars* record. Player Select reads and makes
players there. `code/game/src/PLAYERSTORE/PLAYER_STORE.c` alone decides where the progress of that player goes afterwards. The game
saves by itself as a match ends. A Quickmatch saves nothing, and neither does a lost Trial of one player.

| What was played | Store |
|---|---|
| A trial of the cartridge | the record on the Controller Pak |
| A match on a cartridge arena, in a cartridge match type, with a cartridge fighter and cartridge weapons | the record on the Controller Pak |
| A match on a pack arena, or with a pack fighter or a pack weapon in the hands of the player | the counts of those packs in the save file |
| A Trials run on the map of a pack or in The Netherscape | the run, the bosses and the scores in the save file |
| Anything while a mod that changes the rules is active | a record of that mod in the save file |

What decides is what the player used. A bot with a pack fighter does not move a cartridge match to the save file. A match of the
second group changes nothing in the record on the pak, also in memory, so a later save cannot carry it there.

A mod changes the rules when it holds a file that is not
[cosmetic](ContentAndNetplayContract.md#the-two-digests-of-a-pack). The first time a player joins such a mod, the mod copies the
record from the pak. The two are apart from then on. Loose files in `overrides/ragewars/` are changes to *Turok: Rage Wars*
itself and do not move its progress. When a mod is switched, every player goes back to Player Select.

## The save file

`saves/<pak>.<identity>.save.json` belongs to one player. The identity is eight hex digits that the player's record on the pak
holds, in bytes that the cartridge does not use. A new player gets one, and a player who has none, such as one made by the
cartridge, gets one when seated for the first time. A renamed player keeps the file. A new player in the place of a deleted one
starts with an empty one, and the file of the deleted player stays on disk.

| Member | Content |
|---|---|
| `packs.<pack>` | `matches`, `wins`, `frags` and the finished unlock `steps` |
| `modes.<mode>` | `matches`, `wins` and `frags` of a registered mode. MonkeyWars registers none |
| `mods.<mod>.record` | the record of a player in a mod, two hex digits for each byte |
| `trials.<map>` | the kept `run`, the beaten `bosses`, the `scores` and `done` |

A guest has neither store.

## Awards and career

`achievements/player1.json` holds what **Honors** shows of Player 1: the medals of the cartridge, the awards of MonkeyWars, the games
and the mods with the time each was earned, and the career counters, with the KILLS and DEATHS of **Career Stats** and the matches, wins, kills and deaths in each
mode, which the mode page of Create Match shows. `code/game/src/AWARDS` writes it after each match and
never writes a Controller Pak. The medals of *Turok: Rage Wars* are read from its record, and not while a mod that changes the rules is
active.

Only the player at the first seat has badges and a career. The others play every match and bring nothing to the file, and no other
Controller Pak is read for it. The file stays with the first seat, so a new name keeps the badges. When there is no such file yet, the
game copies the `player-<NAME>.json` that Player 1 had in an earlier version once and reads the old files no more.

**Player Awards** always opens with the 50 medals of *Turok: Rage Wars*. The button on the strap slides the other awards in and out.

## Who writes a Controller Pak

The test `controller_pak_writers` fails on any other caller.

| Function | Caller |
|---|---|
| `Pak_PlayerSave` | `PLAYER_STORE.c`, for the record of *Turok: Rage Wars* |
| `Pak_PlayerCreate` | `player_select.c` and `content_screen.c`, for a new player |
| `Pak_PlayerRename` and `Pak_PlayerDelete` | `content_screen.c`, for a saved player of the Controller Pak tab |
| `Pak_CardWrite` and `Pak_PlayersWrite` | `pak_card.c`, inside those above. `content_screen.c` writes a picked pak over the loaded one |
| `IN_PakWrite` | `pak_card.c` |
| `IN_PakImage` and `IN_PakCommit` | `in_pak.c` and `in_pfs.c`, the device itself |
| `IN_PfsAllocateFile`, `IN_PfsReadWriteFile` and `IN_PfsDeleteFile` | nobody |

The device formats a pak file that does not exist yet, and **Import Pak** reads a file that the player picked and writes its card over the loaded pak once the player says so.

## Every other file

Settings go to `config/config.cfg`. `config/boot_count` counts the starts of the game, and the third one shows the support screen
once. A run with no window and a run with `SHIMMY_TESTBENCH` set neither count nor show it. Caches, logs, crash reports, captures and the packs built from ROMs go to their own folders.
None of them holds progress and none touches a Controller Pak.
