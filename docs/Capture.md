# Comparison captures

A comparison run leaves pictures of exact game ticks, so two builds, or one build on two machines, can be compared
picture for picture.

## Stills on game ticks

```sh
monkeywars +set g_rngSeed 7 +set cl_shotDir /tmp/shots +set cl_flyoverShots 30,60,90 +set cl_matchShots 30,150,300
```

- `cl_flyoverShots` lists ticks of the arena flyover. A tick is the position of its camera, thirty a second.
- `cl_matchShots` lists ticks since play began, one for each frame the game builds, thirty a second.
- Each list is up to 64 rising numbers joined by commas.
- `cl_shotDir` is the folder of the stills, `flyover_000030.ppm` and `match_000150.ppm`. It must exist.

While a list is set the game runs in lockstep at normal speed: one tick a picture, and the flyover moves by the frame
time and not by the clock. The log names each still with its camera position and ends with one line:

```
capture: complete, 6 written, 0 failed, 0 missed
```

A still that could not be written or was never reached makes that line `INCOMPLETE` and the exit code 1. The settings are
read once at the start and are never saved. A list needs `r_smp 0`, the default.

## Seeded badges

`+set g_badgeSeed 7` fills every new player profile with the badges, medals, trials, character unlocks and statistics of
that seed. The Controller Pak screens read a card file, so the same players come as a card. The build writes the tool to
`host-tools/pak_fixture`:

```sh
pak_fixture 7 card.mpk
monkeywars +set in_pak1 /path/to/card.mpk
```

One seed gives the same bytes on every platform.

## Recording the scenes

`tools/capture/capture.sh` records one clip and its stills for each scene and only records again what changed. Its head
lists the settings. Encoding and the clip check run on an NVIDIA graphics card.

The script starts no recorder of its own. `MW_RECORD` is the shell command that records a scene, and it learns the scene
from the `REC_` variables. It ends by itself after `REC_SECONDS`, ends early on `TERM`, and leaves the whole clip at
`REC_DIR/clip.mkv`.

```sh
export MW_EXE=/usr/games/monkeywars MW_USER=/path/to/installed-user MW_OUT=/path/to/captures MW_JOBS=2
export MW_RECORD='/path/to/recorder "$REC_DIR" "$REC_SECONDS" "$REC_RUNTIME" "$REC_SINK"'
sh tools/capture/capture.sh record                 # every scene that changed
sh tools/capture/capture.sh record 'weapon_m1_*'   # the 22 weapons at g_weaponModels 1
sh tools/capture/capture.sh verify                 # H.264, AAC, faststart, black, sound and still sizes, with a manifest
```

`g_weaponModels` picks the weapon detail, so a scene pairs with the reference scene of the same value:

- 0 (high) always shows the detailed models.
- 1 (original) shows the detailed models with one camera only, as on the cartridge.
- 2 (low) always shows the simple models.

## Lighting walkthrough

`tools/capture/walkthrough.sh` starts a bot match on one arena with one camera and alternates Authentic and Dynamic light
every second (`g_lightingCycle 1`). Each switch posts `ORIGINAL LIGHTING` or `DYNAMIC LIGHTING` as a status line. It
records nothing. TestBench records the screen it runs on.

```sh
MW_EXE=/usr/games/monkeywars sh tools/capture/walkthrough.sh 27   # also 0, 8 and 12
```
