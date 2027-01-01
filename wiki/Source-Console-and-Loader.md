# Source console and loader

The console, cvars and virtual file system come from the MoTech engine. The
game registers its own commands and settings on them.

## Console

- `code/ui/ui_console.c` (`UI_ConsoleEmit`) is the one view of the console. It
  draws the drop down drawer: the log, a scroll bar and the input line with its
  caret. History, the log ring, the scrollback and the line editor live in
  MoTech.
- `code/input/in_sdl.c` hands the keys to the open console. Up and Down recall
  submitted lines and give back what was typed before. Left, Right, Home, End,
  Backspace and Delete edit the line. Page Up, Page Down and the wheel scroll the
  log.
- Enter prints the command above its output and returns to the newest line. While
  the log is scrolled back the prompt row counts the newer lines.
- Runner scenarios `console-quickmatch-2p-hopeless`,
  `console-quickmatch-3p-cathedral` and `console-demo-3bot-stronghold` type
  commands as window key events.

## Game commands

- Match (`code/qcommon/com_matchcmd.c`): `map`, `mode`, `players`, `bots`,
  `weapons`, `views`, `skill`, `timelimit`, `fraglimit`, `taglimit`,
  `characters`, `demo`, `matchspec` and `endmatch`.
- Profiles (`code/qcommon/com_award.c`): `badge`, `medal`, `icon` and `unlock`
  edit the four player profiles.
- `cheat <list|on|off|toggle|unlock> [n|all]` and `quit`
  (`code/sys/sys_commands.c`).
- `vid_apply` applies the display cvars, `fps_apply` applies `r_fpsUnlock` and
  `fps_settings` prints the frame rate settings (`code/client`).

## Cvars

- `code/sys/sys_cvars.h` names the settings the player archives. They are saved
  in `config.cfg` under the user folder.
- Examples: `r_renderLines`, `r_fpsUnlock`, `r_fpsCap`, `r_vsync`,
  `r_renderer`, `s_device`, `fs_game`, `com_workerThreads`.

## Match seed

- `Com_MatchSpec` (`code/qcommon/com_matchspec.h`) names a match: arena 0 to
  35, mode, players, bots, difficulty, characters and weapons. The scenario
  runner and the console commands seed a match through it.
- `trial <0-35> [character]` and `boss <bastille|mantid|symbiont|talset>
  [character]` launch a one player trial from the main menu or Press Any Button.
  The cvars `g_trial` and `g_boss` do the same when set, also by `+set`. They
  are never saved and empty themselves. A launched player writes no card.

## Random numbers

- `g_rngSeed` is an unsigned 64 bit decimal number. At 0, the default, each boot
  draws a fresh seed. Boot logs it as `rng seed N`, so setting `g_rngSeed` to N
  replays that run. The value is saved in `config.cfg`.
- `rng_reset` restarts every random sequence from the seed.
- `code/qcommon/com_rng.h` holds two layers over the MoTech generator.
- Shared decides the match: the seed, a step that advances once per fixed tick
  and one authority stream for match code. Keyed draws serve predicted code.
- Shared also holds the event generator, the second generator of the original
  game. It picks the Frag Tag skin, the ammo a death drops, the death reaction
  and the special pickup. The seed of the run starts it, so a pinned seed repeats
  its draws and an unpinned boot draws new ones.
- Local has one generator each for Quickmatch, the noise alpha compare,
  particle sprite frames and ribbon frames. A Local draw never moves Shared and
  is not saved.
- A room of a Trials run restarts the numbers of its match from the seed of the
  run. The Quickmatch draw goes on with the seed of the boot.
- The snapshot is the Shared record as 28 bytes (`COM_RNG_SNAPSHOT_BYTES`).

## Loader

- `Pack_MountGame` (`code/assets/pack_plugin.h`) builds the MoTech virtual file
  system. Highest priority wins:
  1. loose files in the active mod folder under `mods/`
  2. `.pk3` archives in that folder, later names override earlier ones
  3. loose files in `overrides/ragewars/`
  4. the additive packs in `packs/`
  5. the game packs in `games/ragewars/`
- `fs_game` names the active mod. Empty means the base game.
- `code/qcommon/pack_mods.h` lists the installed mods.
- `content` prints the versions of the build and the digests of the mounted
  packs. `docs/ContentAndNetplayContract.md` says what they decide.
- Mod formats are documented in `docs/Modding.md`.
- Resource cache entry point: `Cache_RequestResource` in
  `code/game/include/SCENE/CACHE_REQUESTRESOURCE.H`.
