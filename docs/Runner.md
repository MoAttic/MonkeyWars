# Scenario runner

The scenario runner plays the game on four scripted pads and measures its frame times. It lives in
`code/client` and builds into `monkeywars_runner`, a test variant of the game that is never installed or
packaged. Every program links `cl_runner.c`, which runs no scenario unless `--runner` asks for one.

## Running it

Configure with your own cartridge copy and run the runner tests one at a time:

```sh
cmake --preset linux-x86_64-release -DRAGE_DECOMP_ROM=/path/to/your/rom.z64 -DRAGE_RUN_ROOT=/path/to/run-root
cmake --build --preset linux-x86_64-release
ctest --test-dir build/linux-x86_64-release -L runner --output-on-failure
```

`ninja -C <build> e2e-menus` (or `e2e-gameplay`, `e2e-aspect`, `e2e-resolution`) builds the runner and runs a slice.

The run root keeps one read only copy of the packs. Each run links to it from its own folder under `runs/`, removed on
a pass and kept on a failure. For one scenario (several at once: `run_parallel_scenarios.sh`):

```sh
sh ci/runner/run_scenario.sh --run-root /path/to/root --runner build/linux-x86_64-release/monkeywars_runner \
  --rom /path/to/rom.z64 --name 4p --timeout 120 -- --runner 4p-splitscreen-hopeless
```

Other commands:

- `--runner-list slice`, `--runner-list permutation` or `--runner-list all` names the scenarios of a test layer.
  A word after it keeps the ids that hold it, such as `--runner-list permutation 2p-hopeless`.
- Layer 2 `slice` is the default set. Layer 3 `permutation` is every player count with every level and both
  Quickmatch kinds, ids like `match-2p-hopeless-bloodlust`. `ctest -L permutation -R match-2p` runs a piece of it.
- `--runner-catalog` prints the demo and scenario catalog as JSON.
- `--runner-summary <dir>` reads every `<scenario>.json` of a folder into one table and `summary.json`.
- `--runner-steps "<words>"` replaces a scenario's script with steps written as words, to explore a screen or
  author a new script without a rebuild. The words are listed in `cl_runner_script.h`.
  `mark` keeps the game's screen size and `same` fails unless the size is the marked one again.
- The run logs every change of the game's screen size. `pause-4p` uses `mark` and `same` to catch a
  video mode that leaks past the options.
- `--runner-mode last-stand` plays the match of a scenario in another mode, by any name the `mode` command takes.
- `--runner-speed 0` runs a scenario unpaced, as fast as the host runs it.
- A run opens no real gamepad and no seat vibrates, whatever `in_vibration` or a seat's own row says.
- `--runner-vibration-pad <pad>` turns vibration on for one virtual pad of a vibration test: its seat `1` to `4`, or
  its make `xbox`, `ps5` or `switch` (the first seated one). Real gamepads stay closed. Any other word is refused. The
  virtual pads need a build with `-DRAGE_DEBUG_SWITCHES=ON`, and each rumble they take is named on the log.
- `weapon-fire-0-3` to `weapon-fire-20-21` give four players one weapon id each and fire both modes supplied, empty, one
  round short and locked. A weapon that breaks its rules fails the run by name. Run them with `ctest -L e2e_weapon_fire`.

## Random seed

`+set g_rngSeed 7` pins the seed of a run. It is a 64 bit number, and 0, the default, draws a fresh one. Boot logs it
as `rng seed N`. A pinned seed restarts every random sequence at each match start. The value is saved in `config.cfg`.

`rng: step 600 <56 hex digits>` is the shared random record 600 fixed ticks after its seed. With a pinned seed each
match that reaches it prints it once. Unpinned, it counts from boot. Use it to compare two runs. See [Source Console and Loader](../wiki/Source-Console-and-Loader.md).

## What a run does

- The intro is skipped, every character, arena and cheat option is unlocked, and the presentation is unlocked with no
  cap and no vsync.
- An offscreen run mixes its sound and music on SDL's silent `dummy` device, unless `SDL_AUDIODRIVER` names another. A
  test fails when its log holds a refused menu frame, a refused music track or an audio device that did not open.
- The script waits on what the game shows, the screen owner of `code/ui/screens.h` and whether a match runs, and
  never on a count of frames. A screen that does not come fails the run and names the step.
- Matches start where the cartridge starts its own idle demo (`Tsmos_UpdateFrontend`), with no idle wait. The attract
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
- `r_renderScale` draws every 3D view, alone or in a split screen, into the world target at that scale and filters it
  back over its own clip. A scaled run costs the same per picture whatever the view count.

## The default set

The default set leads with the trouble level HOPELESS.

- `4bot-demo-hopeless`: the cartridge's own attract demo with four bots on HOPELESS, measured.
- `1p-hopeless`: one fullscreen view on HOPELESS, the bot AI playing the human among bots, measured.
- `2p-splitscreen-hopeless` to `4p-splitscreen-hopeless`: two to four views on HOPELESS in pad combat, measured.
- `4p-splitscreen-stronghold`: four views on STRONGHOLD in pad combat, measured.
- `menus`: every main menu entry and Options page and back.
- `charselect-4p-sweep`: four cursors sweeping Character Select, each move loading a preview model, measured.
- `arenaselect-1p-sweep`: one cursor flicking through every arena of Arena Select, then resting on each one until its live
  view shows, measured.
- `create-match-1p`: one player through Character Select, Weapon Select, Arena Select with its live view, Match Options
  and the Rumble Pak notice into a match with one bot, then Match Results and Continue back to Arena Select.
- `create-match-2p`: two players on Character Select and Weapon Select at once, each pad with its own cursor and confirm.
- `match-results-1p`: the clock runs out, then Match Results, Quit to the Main Menu and Player Stats.
- `trials-1p-win`: 1 Player Trials through the profile, Character Select and the trial catalog to a trial won through
  the score limit and its results.
- `trials-1p-cathedral-preview`: the CATHEDRAL trial (cell 5 of the trial map) won on a fresh profile, so its results open on the
  Results model preview with the reward model and badge. The preview stays up until it is left, which ends the match
  and opens the trial catalog.
- `trials-1p-boss-bastille`, `-mantid`, `-fight` and `-talset`: the boss trials on CATHEDRAL, WAREHOUSE, AMPHITHEATER
  and STARLIGHT (stage opponent kinds 12 to 15, placed by Stage_PlaceStageOpponents). Each waits for its kind, fights
  measured, wins and leaves the results. The report's `boss` entry lists the kinds placed.
- `pause-4p`: pause, resume, the pause tabbed options and the pause confirmation in a four player match.
- `pause-player-options`: Player Options and every page under it from the Pause Menu of a one player match.
- `cheats-4p-random`: every cartridge cheat code entered through its own code check, then four random characters in
  active combat. Its test draws at 320x240.

## The attract demo

The game starts the cartridge's demo after 20 seconds without a press on Press Any Button. It
seats 2 to 4 bots and no human in seats 4 to 7 (a console demo up to 6, more in 3 and 2, with 4 views at most), with
characters drawn from ids 0, 3, 8 and 5, on a level drawn from PROVING GROUNDS (0), GRIM RETREAT (3), HOPELESS (27) and
BASIC TRAINING (1), as an individual match (kind 2). It plays
no recorded input: the bots play themselves. A press returns to the menu, and the round timeout returns to the title
after 45 seconds. `--runner-catalog` lists all twelve demos the cartridge can draw.

## The FPS floor policy

`tests/e2e/runner/fps-floors.txt` holds a minimum FPS and a 1 percent low FPS for every gated scenario. A run under its
floor fails. Floors only move up: a change that raises the measured minimum raises the floor with it.
