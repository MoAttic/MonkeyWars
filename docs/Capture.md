# Comparison captures

A comparison run leaves pictures of exact game ticks, so two builds, or one build on two machines, can be compared
picture for picture.

## Stills on game ticks

```sh
monkeywars +set g_rngSeed 7 +set cl_shotDir /tmp/shots +set cl_flyoverShots 30,60,90 +set cl_matchShots 30,150,300
```

- `cl_flyoverShots` lists ticks of the arena flyover, of a cartridge level or of a pack arena. A tick is the position of its camera, thirty a second.
- `cl_matchShots` lists ticks since play began, thirty a second.
- Both count thirty a second at any `sim_hz`. Compare two runs at the same `sim_hz`: the simulation steps differ at
  another one.
- Each list is up to 64 rising numbers joined by commas.
- `cl_shotDir` is the folder of the stills, `flyover_000030.ppm` and `match_000150.ppm`. It must exist.

While a list is set the game runs in lockstep at normal speed: one simulation step a picture, `sim_hz` a second, and the
flyover moves by the frame time and not by the clock. The log names each still with its camera position and ends with one line:

```
capture: complete, 6 written, 0 failed, 0 missed
```

A still that could not be written or was never reached makes that line `INCOMPLETE` and the exit code 1. The settings are
read once at the start and are never saved. The stills are the same at `r_smp` 0 and 1.

## Stills of a menu

A scenario of the runner ([Runner](Runner.md)) leaves a still of the picture on the screen with the step `shot=<number>`, as
`menu_000003.ppm` in `cl_shotDir`:

```sh
monkeywars_runner --runner menus --runner-steps "owner=3 press=DD press=DD press=A owner=20053 idle=60 shot=1" +set cl_shotDir /tmp/shots
```

## Seeded badges

`+set g_badgeSeed 7` fills every new player profile with the badges, medals, trials, character unlocks and statistics of
that seed. The Controller Pak screens read a card file, so the same players come as a card. The build writes the tool to
`host-tools/pak_fixture`:

```sh
pak_fixture 7 card.mpk
monkeywars +set in_pak1 /path/to/card.mpk
```

One seed gives the same bytes on every platform.

## Recording a clip

`tools/capture/capture.c` records one clip of MonkeyWars. Arcade starts the game in a session of its own, TestBench
records that session and Arcade ends it, also when the recording fails or the tool is stopped. The tool starts no
compositor and no recorder. MonkeyWars must be installed in that person's Arcade.

The tool names no command of its own: `MW_SESSION_CMD` is the Arcade command and `MW_RECORDER_CMD` the TestBench
command.

```sh
export MW_SESSION_CMD=<Arcade command> MW_RECORDER_CMD=<TestBench command>
export MW_PERSON=<person> MW_ADDRESS=<address of the Arcade guest> MW_INTO=<folder>
export MW_SECONDS=8 MW_WIDTH=1920 MW_HEIGHT=1080 MW_RATE=60 MW_SOUND=true
cmake --build build/unit --target capture walkthrough
build/unit/capture
```

`MW_INTO` must exist on the guest too and be writable there by that person. Arcade starts the game with no arguments of
the caller, so the clip shows the game as that person starts it. The stills above need a game you start yourself.

## Weapon detail

`g_weaponModels` picks the weapon detail, so a picture pairs with a reference picture of the same value:

- 0 (high) always shows the detailed models.
- 1 (original) shows the detailed models with one camera only, as on the cartridge.
- 2 (low) always shows the simple models.

## Lighting walkthrough

`tools/capture/walkthrough.c` starts a bot match on one arena with one camera and alternates Authentic and Dynamic light
every second (`g_lightingCycle 1`). Each switch posts `ORIGINAL LIGHTING` or `DYNAMIC LIGHTING` as a status line. It
records nothing. TestBench records the screen it runs on.

```sh
MW_EXE=/usr/games/monkeywars build/unit/walkthrough 27   # also 0, 8 and 12
```
