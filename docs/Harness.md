# Scenario harness

The scenario harness plays the game on four scripted pads and measures its frame times. It lives in
`code/sys/n64/harness` and builds into `ragewars_harness`, a test variant of the game that is never installed or
packaged. Every other program links `harness_off.c`, so a shipped game reads no harness option and starts no match on
its own.

## Running it

Configure with your own cartridge copy and run the harness tests one at a time:

```sh
cmake --preset linux-x86_64-release -DRAGE_DECOMP_ROM=/path/to/your/rom.z64
cmake --build --preset linux-x86_64-release
ctest --test-dir build/linux-x86_64-release -L harness --output-on-failure
```

One scenario by hand:

```sh
SDL_VIDEODRIVER=offscreen build/linux-x86_64-release/ragewars_harness --harness split-4p-hopeless \
  --harness-report split-4p-hopeless.json --harness-floors tests/harness/fps-floors.txt \
  --rom /path/to/your/rom.z64 --user-dir /tmp/harness-user --offscreen --no-dialog
```

Other commands:

- `--harness-list slice`, `--harness-list permutation` or `--harness-list all` names the scenarios of a test layer.
  A word after it keeps the ids that hold it, such as `--harness-list permutation 2p-hopeless`.
- Layer 2 `slice` is the default set. Layer 3 `permutation` is every player count with every level and both
  Quickplay kinds, ids like `match-2p-hopeless-bloodlust`. `ctest -L permutation -R match-2p` runs a piece of it.
- `--harness-catalog` prints the demo and scenario catalog as JSON.
- `--harness-summary <dir>` reads every `<scenario>.json` of a folder into one table and `summary.json`.
- `--harness-steps "<words>"` replaces a scenario's script with steps written as words, to explore a screen or
  author a new script without a rebuild. The words are listed in `harness_script.h`.
  `mark` keeps the game's screen size, `same` fails unless the size is the marked one again, and `shot=N` asks for a
  picture.
- `--harness-shots <dir>` writes each `shot=N` picture as `<dir>/shot-NNN.ppm`. The run logs every change of the
  game's screen size. Scenario `pause-4p` uses `mark` and `same` to catch a video mode that leaks past the tabbed
  options.
- `--harness-speed 0` runs a scenario unpaced, as fast as the host runs it.
- `--harness-hang <seconds>` sets the crash handler's hang watchdog for the run, 0 turns it off. The watchdog aborts a
  run that draws no frame and finishes no draw call in 30 seconds. A host that needs longer for one frame, such as a
  quarter of one core drawing at 1080p in software, names the seconds it needs and gets the frames measured.

## What a run does

- The intro is skipped, every character, arena and cheat option is unlocked, and the presentation is unlocked with no
  cap and no vsync.
- The script waits on what the game shows, the screen owner of `code/ui/n64c_screens.h` and whether a match runs, and
  never on a count of frames. A screen that does not come fails the run and names the step.
- Matches start where the cartridge starts its own idle demo (`Tsmos_UpdateFrontend`), with no idle wait. The attract
  demo seats its bots through `Random_SetupRandomTeams`. A split screen match is a Quickplay setup with a pinned level,
  characters and limits. A character of -1 is the cartridge's random pick.
- A round ends on request through the cartridge's own paths: the clock runs out (time up) or the first human reaches
  the score limit (win).
- Active combat pads run, turn, strafe, fire, jump and switch weapons, each pad on its own phase, and never pause.
- Every picture that reaches the window is timed while the script measures. The report holds the minimum and maximum
  FPS first, then the 1 percent low, 5 percent low, median and mean FPS, the 95th and 99th percentile and longest frame
  times, the peak resident memory and every screen the run showed. The run's last line and the summary table show the
  minimum and maximum FPS side by side.
- The report's `gbi` entry counts the guest display lists the run interpreted: the graphics tasks, the GBI commands in
  them and the commands per task. A draw that moves to native submission lowers the commands per task of its screens.
- The report's `passes` entry times the renderer's passes (the task, the world seal, the depth clear, the area filter,
  the present, the menu cover and the replay) with GPU timestamp queries, which the harness turns on. A played game
  takes no GPU stamp and times its passes on the CPU clock alone, unless it runs with `RAGE_PASS_TIMER=1`.
- `r_renderScale` applies to every 3D view the same way: at a scale other than native each view, alone or in a split
  screen, is drawn into the world target at that scale, sealed there and filtered back over its own clip. A single
  view at 2X draws, seals and filters four times the pixels of the native picture, and so does each view of a split
  screen, which is why a scaled run costs the same per picture whatever the view count.

## The default set

The default set is short enough to run whole in a few minutes and leads with the trouble level HOPELESS.

- `demo-4bot-hopeless`: the cartridge's own attract demo with four bots on HOPELESS, measured.
- `split-1p-hopeless` to `split-4p-hopeless`: one to four split screen views on HOPELESS with every human pad in
  active combat and bots in the other seats, measured.
- `split-4p-stronghold`: four views on STRONGHOLD in active combat, measured.
- `menus`: every main menu entry and Options page and back.
- `charselect-4p-sweep`: four cursors sweeping Character Select, each move loading a preview model, measured.
- `match-results-1p`: the clock runs out, then Match Results and Player Stats.
- `trials-1p-win`: 1 Player Trials through the profile, Character Select and the trial catalog to a trial won through
  the score limit and its results.
- `trials-1p-cathedral-preview`: the CATHEDRAL trial (catalog row 4) won on a fresh profile, so its results open on the
  Results model preview with the reward model and badge. The match ends under the preview, the frontend keeps drawing
  it, and the results are left for the trial catalog.
- `trials-1p-boss-bastille`, `-mantid`, `-fight` and `-talset`: the boss trials on CATHEDRAL, WAREHOUSE, AMPHITHEATER
  and STARLIGHT (stage opponent kinds 12 to 15, placed by Stage_PlaceStageOpponents). Each waits for its kind, fights
  measured, wins and leaves the results. The report's `boss` entry lists the kinds placed.
- `pause-4p`: pause, resume, the pause tabbed options and the pause confirmation in a four player match.
- `cheats-4p-random`: every cartridge cheat code entered through its own code check, then four random characters in
  active combat.

## Draws by cause

With `N64C_OPCODE_TIMING` set, the report counts every draw the renderer submitted by the state change that forced it.
`draw_causes` counts all commands, `texrect_draw_causes` only texture rectangles. The causes are other, texture_import,
sampler, shader, blend, depth, decal, viewport, scissor, dynamic_light, draw_2d_state, marker, framebuffer_texture,
fill, buffer_full, combiner and frame_end. The counts run from the start of the process, so a cause's share of
`draws_per_picture` is its count over their sum. `texture_switches` splits the texture import draws of slot 0: all
switches, those to equal bytes under another name, those to a name already drawn in the task, and the names a task
drew summed over tasks. `cover_tasks` and `draws_before_cover` count the tasks that drew a menu cover and the draws
they submitted before its marker. `rocks_held_back` counts the covers that took the kept copy of the rock instead of
the rock's draws, and `rocks_played_again` the ones whose copy did not match, so the rock drew after all.

## The attract demo

The cartridge starts its demo after an idle wait on Press Any Button (20 seconds) or on the main menu (300 seconds). It
seats 2 to 4 bots and no human in seats 4 to 7, with characters drawn from ids 0, 3, 8 and 5, on a level drawn from
PROVING GROUNDS (0), GRIM RETREAT (3), HOPELESS (27) and BASIC TRAINING (1), as an individual match (kind 2). It plays
no recorded input: the bots play themselves. A press returns to the menu, and the round timeout returns to the title
after 45 seconds. `--harness-catalog` lists all twelve demos the cartridge can draw.

## The FPS floor policy

`tests/harness/fps-floors.txt` holds a minimum FPS and a 1 percent low FPS for every gated scenario. A run under its
floor fails. Floors only move up: a change that raises the measured minimum raises the floor with it.
