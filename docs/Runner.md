# Scenario runner

The scenario runner plays the game on up to eight scripted pads and measures its frame times. It lives in
`code/client` and builds into `monkeywars_runner`, a test variant of the game that is never installed or
packaged. Every program links `cl_runner.c`, which runs no scenario unless `--runner` asks for one.

## Running it

The runner is run by hand, with your own cartridge copy. No CTest entry plays the game. The screen and match rules of
its scenarios are unit tests in `tests/runner_flows`.

The run root keeps one read only copy of the packs. Each run links to it from its own folder under `runs/`, removed on
a pass and kept on a failure. The tool is `run_scenarios` (`ci/runner/run_scenarios.c`), which every test build
holds. Its first argument is the checkout. For one scenario:

```sh
build/linux-x86_64-release/run_scenarios . one --run-root /path/to/root \
  --runner build/linux-x86_64-release/monkeywars_runner \
  --rom /path/to/rom.z64 --name 4p --timeout 120 -- --runner 4p-splitscreen-hopeless
```

Several at once, with a summary in `<work>/parallel-summary.json`:

```sh
build/linux-x86_64-release/run_scenarios . parallel --run-root /path/to/root \
  --runner build/linux-x86_64-release/monkeywars_runner --rom /path/to/rom.z64 --work /path/to/work \
  --scenarios menus 4p-splitscreen-hopeless
```

With no `--scenarios` it plays a standard set, which holds the smoke of the chickens: matches with `g_chickens 8` on
levels 2, 4 and 27 and the way to Character Select. A crash, a missing chicken, two on one spot or one behind the menus
fails it. After a change of the chickens or of what a level load runs, play the four alone, with the setting on from the
first level that loads:

```sh
build/linux-x86_64-release/run_scenarios . parallel --run-root /path/to/root \
  --runner build/linux-x86_64-release/monkeywars_runner --rom /path/to/rom.z64 --work /path/to/work --timeout 900 \
  --scenarios chickens-crossroads chickens-cathedral chickens-hopeless chickens-character-select \
  --extra +set g_chickens 8
```

Other commands:

- `--runner-list slice`, `--runner-list permutation` or `--runner-list all` names the scenarios of a test layer.
  A word after it keeps the ids that hold it, such as `--runner-list permutation 2p-hopeless`.
- Layer 2 `slice` is the default set. Layer 3 `permutation` is every player count with every level and both
  Quickmatch kinds, ids like `match-2p-hopeless-bloodlust`.
- `--runner-catalog` prints the demo and scenario catalog as JSON.
- `--runner-summary <dir>` reads every `<scenario>.json` of a folder into one table and `summary.json`.
- `--runner-steps "<words>"` replaces a scenario's script with steps written as words, to explore a screen or
  author a new script without a rebuild. The words are listed in `cl_runner_script.h`.
  `mark` keeps the game's screen size and `same` fails unless the size is the marked one again.
- The word `chickens=8` fails unless the level holds that many living chickens, each on a place of its own.
- The run logs every change of the game's screen size, which `mark` and `same` check.
- `--runner-mode last-stand` plays the match of a scenario in another mode, by any name the `mode` command takes.
- `--runner-speed 0` runs a scenario unpaced, as fast as the host runs it.
- A run opens no real gamepad and no seat vibrates, whatever `in_vibration` or a seat's own row says.
- `--runner-vibration-pad <pad>` turns vibration on for one virtual pad of a vibration test: its seat `1` to `8`, or
  its make `xbox`, `ps5` or `switch` (the first seated one). Real gamepads stay closed. Any other word is refused. The
  virtual pads need a build with `-DRAGE_DEBUG_SWITCHES=ON`, and each rumble they take is named on the log.
- `weapon-fire-0-3` to `weapon-fire-20-21` give four players one weapon id each and fire both modes supplied, empty, one
  round short and locked. A weapon that breaks its rules fails the run by name. `--runner-loadouts fixture:zapper` puts a
  pack weapon in the check, whose second mode no trial locks.

## Random seed

`+set g_rngSeed 7` pins the seed of a run. It is a 64 bit number, and 0, the default, draws a fresh one. Boot logs it
as `rng seed N`. A pinned seed restarts every random sequence at each match start. The value is saved in `config.cfg`.
The clock of the authored frames starts over with every match too, and the round goes on from the random streams its start
left, so the time spent in the menu changes no match.

`rng: step 600 <56 hex digits>` is the shared random record 600 fixed ticks after its seed. With a pinned seed each
match that reaches it prints it once. Unpinned, it counts from boot. Use it to compare two runs. See [Source Console and Loader](../wiki/Source-Console-and-Loader.md).

## What a run does

- The intro is skipped, every character, arena and cheat option is unlocked, and the presentation is unlocked with no
  cap and no vsync.
- An offscreen run mixes its sound and music on SDL's silent `dummy` device, unless `SDL_AUDIODRIVER` names another. A
  test fails when its log holds a refused menu frame, a refused music track or an audio device that did not open.
- The script waits on what the game shows, the screen owner of `code/ui/screens.h` and whether a match runs, and
  never on a count of frames. A screen that does not come fails the run and names the step.
- Matches start where the cartridge starts its own idle demo (`Tsmos_UpdateFrontend`), with no idle wait. A runner
  demo seats its bots through `Random_SetupRandomTeams`. A split screen match is a Quickmatch setup with a pinned level,
  characters and limits. A character of -1 is the cartridge's random pick. A `characters` list also takes pack
  characters by name, such as `0,fixture:scout,-`.
- A round ends on request through the cartridge's own paths: the clock runs out (time up) or the first human reaches
  the score limit (win).
- Active combat pads run, turn, strafe, fire, jump and switch weapons, each pad on its own phase, and never pause.
- Every picture that reaches the window is timed while the script measures. The report holds the minimum and maximum
  FPS first, then the 1 percent low, 5 percent low, median and mean FPS, the 95th and 99th percentile and longest frame
  times, the peak resident memory and every screen the run showed.
- The report's `render` entry sums the items, fills, texture rectangles, draws, passes and skipped draws of the
  measured window, read through `cl_runner_render.h`.
- `r_renderLines` draws the picture at that many lines, alone or in a split screen, and filters it to the window. 0 draws at
  the size of the window.

## The default set

The default set leads with one player on the trouble level HOPELESS.

- `1p-hopeless`: one fullscreen view on HOPELESS, the bot AI playing the human among bots, measured.
- `2p-splitscreen-hopeless` to `4p-splitscreen-hopeless`: two to four views on HOPELESS in pad combat, measured.
- `4p-splitscreen-stronghold`: four views on STRONGHOLD in pad combat, measured.
- `8p-splitscreen-hopeless`: eight people on one machine and eight bots, eight views on HOPELESS in pad combat, measured.
- `menus`: every main menu entry and Options page and back.
- `charselect-4p-sweep`: four cursors sweeping Character Select, each move loading a preview model, measured.
- `character-previews` and `arena-previews`: one cursor over every 3D preview of Character Select and of Level Select,
  packs included, measured. Each flicks over all of them, shows each until its picture stands, and does both again. The
  report lists the four steps under `windows`: frame times, longest picture, textures, pipelines and models made, texture
  bytes, memory and the longest wait. The two repeats should make nothing.
- `create-match-2p`: two players on Character Select and Weapon Select at once, each with a cursor and confirm.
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
