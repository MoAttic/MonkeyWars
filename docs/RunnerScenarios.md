# Runner scenarios and demos

What the scenarios of the [scenario runner](Runner.md) play.

## The default set

The default set leads with one player on the trouble level HOPELESS.

- `1p-hopeless`: one fullscreen view on HOPELESS, the bot AI playing the human among bots, measured.
- `2p-splitscreen-hopeless` to `4p-splitscreen-hopeless`: two to four views on HOPELESS in pad combat, measured.
- `4p-splitscreen-stronghold`: four views on STRONGHOLD in pad combat, measured.
- `8p-splitscreen-hopeless`: eight people on one machine and eight bots, eight views on HOPELESS in pad combat, measured.
- `menus`: every main menu entry and Options page and back. `tests/runner_flows/test_menu_scenarios.c` plays the same
  script on the real menus.
- `charselect-4p-sweep`: four cursors sweeping Character Select, each move loading a preview model, measured.
- `character-previews` and `arena-previews`: one cursor over every 3D preview of Character Select and of Level Select,
  packs included, measured. Each flicks over all of them, shows each until its picture stands, and does both again. The
  report lists the four steps under `windows`: frame times, longest picture, textures, pipelines and models made, texture
  bytes, memory and the longest wait. The two repeats should make nothing.
- `create-match-2p`: two players on one Create Match, each on the own pad. Both choose on Character Select at once, then
  one after the other on Weapon Select. `tests/runner_flows/test_menu_scenarios.c` plays the same script on the real
  menus.
- `cheats-4p-random`: every cartridge cheat code entered through its own code check, then four random fighters.

`4bot-demo-hopeless` is a runner demo with four bots on HOPELESS, measured.

## The attract demo

The game starts a demo after 20 seconds without a press on Press Any Button. It seats bots and no human, with one or
two views. Each demo draws these choices, and none repeats the demo before:

- A match type: Blood Lust, Team Blood Lust, Capture the Flag or Frag Tag.
- A level the type may play, as by hand. Every type also takes the pack arenas that [list it](ArenaModes.md).
- Its fighters from the Quickmatch pool, pack characters included. A team type seats two against two, any other
  type seats 2 to 4 bots.
- A set of multiplayer weapon switches with at least four on.

The player's own match options return when the demo ends. The draw follows the seed of the run, so a pinned
`g_rngSeed` repeats the same demos in the same order. It plays no recorded input: the bots play themselves. A press
returns to the menu, and the round timeout returns to the title after 45 seconds.

## The runner demo

A scenario or the console `demo` command starts the cartridge's own demo. It seats 2 to 4 bots in seats 4 to 7 (a
console demo up to 6, more in 3 and 2, with 4 views at most), with characters drawn from ids 0, 3, 8 and 5, on a level
drawn from PROVING GROUNDS (0), GRIM RETREAT (3), HOPELESS (27) and BASIC TRAINING (1), as an individual match (kind 2).
`--runner-catalog` lists all twelve demos the cartridge can draw.

## The FPS floor policy

`tests/e2e/runner/fps-floors.txt` holds a minimum FPS and a 1 percent low FPS for every gated scenario. A run given
`--runner-floors` fails under its floor. Floors only move up: a change that raises the measured minimum raises the floor with it.
