# Scenario runner

The scenario runner plays the game on four scripted pads and measures its frame times. It lives in
`code/client` and builds into `monkeywars_runner`, a test variant of the game that is never installed or
packaged. Every other program links `cl_runner_off.c`, so a shipped game reads no runner option and starts no match on
its own.

## Running it

Configure with your own cartridge copy and run the runner tests one at a time:

```sh
cmake --preset linux-x86_64-release -DRAGE_DECOMP_ROM=/path/to/your/rom.z64
cmake --build --preset linux-x86_64-release
ctest --test-dir build/linux-x86_64-release -L runner --output-on-failure
```

A slice without the full gate: `ninja -C <build> e2e-menus` builds only `monkeywars_runner`, then runs the menu
scenarios. Also `e2e-gameplay`, `e2e-aspect` and `e2e-resolution`.

One scenario by hand:

```sh
SDL_VIDEODRIVER=offscreen build/linux-x86_64-release/monkeywars_runner --runner 4p-splitscreen-hopeless \
  --runner-report 4p-splitscreen-hopeless.json --runner-floors tests/e2e/runner/fps-floors.txt \
  --rom /path/to/your/rom.z64 --user-dir /tmp/runner-user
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
- The run logs every change of the game's screen size. Scenario `pause-4p` uses `mark` and `same` to catch a video
  mode that leaks past the tabbed options.
- `--runner-speed 0` runs a scenario unpaced, as fast as the host runs it.
- `weapon-fire-0-3` to `weapon-fire-20-21` give four players one weapon id each and fire both modes supplied, empty, one
  round short and locked. A weapon that breaks its rules fails the run by name. Run them with `ctest -L e2e_weapon_fire`.

## Random seed

`+set g_rngSeed 7` pins the seed of a run. It is a 64 bit number, and 0, the default, draws a fresh one. Boot logs it
as `rng seed N`. A pinned seed restarts every random sequence at each match start. The value is saved in `config.cfg`,
so give the runner a scratch `--user-dir`, or set 0 again afterwards.

`rng: step 600 <56 hex digits>` is the shared random record 600 fixed ticks after its seed. With a pinned seed each
match that reaches it prints it once. Unpinned, it counts from boot. Use it to compare two runs. See [Source Console and Loader](../wiki/Source-Console-and-Loader.md).

## What a run does

- The intro is skipped, every character, arena and cheat option is unlocked, and the presentation is unlocked with no
  cap and no vsync.
- The script waits on what the game shows, the screen owner of `code/ui/screens.h` and whether a match runs, and
  never on a count of frames. A screen that does not come fails the run and names the step.
- Matches start where the cartridge starts its own idle demo (`Tsmos_UpdateFrontend`), with no idle wait. The attract
  demo seats its bots through `Random_SetupRandomTeams`. A split screen match is a Quickmatch setup with a pinned level,
  characters and limits. A character of -1 is the cartridge's random pick.
- A round ends on request through the cartridge's own paths: the clock runs out (time up) or the first human reaches
  the score limit (win).
- Active combat pads run, turn, strafe, fire, jump and switch weapons, each pad on its own phase, and never pause.
- Every picture that reaches the window is timed while the script measures. The report holds the minimum and maximum
  FPS first, then the 1 percent low, 5 percent low, median and mean FPS, the 95th and 99th percentile and longest frame
  times, the peak resident memory and every screen the run showed. The run's last line and the summary table show the
  minimum and maximum FPS side by side.
- The report's `render` entry sums what the renderer drew over the measured window, from the diagnostics of each
  picture shown: items, fills, texture rectangles, draws, passes and the draws it skipped. It is read through the
  runner's render hooks (`cl_runner_render.h`).
- `r_renderScale` applies to every 3D view the same way: at a scale other than native each view, alone or in a split
  screen, is drawn into the world target at that scale, sealed there and filtered back over its own clip. A single
  view at 2X draws, seals and filters four times the pixels of the native picture, and so does each view of a split
  screen, which is why a scaled run costs the same per picture whatever the view count.

## The default set

The default set is short enough to run whole in a few minutes and leads with the trouble level HOPELESS.

- `4bot-demo-hopeless`: the cartridge's own attract demo with four bots on HOPELESS, measured.
- `1p-hopeless`: one fullscreen view on HOPELESS with the human pad in active combat and bots in the other seats,
  measured.
- `2p-splitscreen-hopeless` to `4p-splitscreen-hopeless`: two to four split screen views on HOPELESS with every
  human pad in active combat and bots in the other seats, measured.
- `4p-splitscreen-stronghold`: four views on STRONGHOLD in active combat, measured.
- `menus`: every main menu entry and Options page and back.
- `charselect-4p-sweep`: four cursors sweeping Character Select, each move loading a preview model, measured.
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

The cartridge starts its demo after an idle wait on Press Any Button (20 seconds) or on the main menu (300 seconds). It
seats 2 to 4 bots and no human in seats 4 to 7, with characters drawn from ids 0, 3, 8 and 5, on a level drawn from
PROVING GROUNDS (0), GRIM RETREAT (3), HOPELESS (27) and BASIC TRAINING (1), as an individual match (kind 2). It plays
no recorded input: the bots play themselves. A press returns to the menu, and the round timeout returns to the title
after 45 seconds. `--runner-catalog` lists all twelve demos the cartridge can draw.

## The FPS floor policy

`tests/e2e/runner/fps-floors.txt` holds a minimum FPS and a 1 percent low FPS for every gated scenario. A run under its
floor fails. Floors only move up: a change that raises the measured minimum raises the floor with it.
