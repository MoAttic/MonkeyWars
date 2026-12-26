# Source console and loader

The console, cvars and virtual file system come from the MoTech engine. The
game registers its own commands and settings on them.

## Console

- `code/ui/ui_console.c` (`UI_ConsoleEmit`) draws the drop down drawer: the
  newest log lines and the input line with its caret. History, the log ring and
  the line editor live in MoTech.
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
- Examples: `r_renderScale`, `r_fpsUnlock`, `r_fpsCap`, `r_vsync`,
  `r_renderer`, `s_device`, `fs_game`, `com_workerThreads`.

## Match seed

- `Com_MatchSpec` (`code/qcommon/com_matchspec.h`) names a match: arena 0 to
  35, mode, players, bots, difficulty, characters and weapons. The scenario
  runner and the console commands seed a match through it.
- `trial <0-35> [character]` and `boss <bastille|mantid|symbiont|talset>
  [character]` launch a one player trial from the main menu or Press Any Button.
  The cvars `g_trial` and `g_boss` do the same when set, also by `+set`. They
  are never saved and empty themselves. A launched player writes no card.

## Control bindings

- `bind <key> "<statement>; <statement>"` binds a keyboard key, `mouse1` to
  `mouse8` or a pad button, `pad0` to `pad25`. A `+` statement holds a game or
  menu target. Any other statement is a console command, which runs once when
  the key goes down. A pad button runs it for the pad of every player.
- `bind pad4 "view_next"` follows the next bot from the Back button.
  `bind f3 "toggle r_showFps"` flips a cvar. `bind f4 "r_fog 2"` sets one.
- `view_next` and `view_prev` move the camera of a bot match to the next or the
  previous bot. `view_slot <1-8>` moves it to the bot of one player slot. A bot
  another camera follows is no choice. `g_viewCycle N` does `view_next` every N
  seconds.
- Game Bindings lists the view commands and two cvar toggles on its Commands
  tab. The `bind` command takes every other command.
- A key does one thing in the game: a new game target or command from Game
  Bindings takes the place of the old one. The menu target of the key stays.
- The factory binds go in first and `config.cfg` runs over them, so a saved
  bind and a saved unbind both hold on the next start.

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
  and the special pickup. No seed changes it.
- Local has one generator each for Quickmatch, the noise alpha compare,
  particle sprite frames and ribbon frames. A Local draw never moves Shared and
  is not saved.
- The snapshot is the Shared record as 28 bytes (`COM_RNG_SNAPSHOT_BYTES`).

## Loader

- `Pack_Mount` (`code/assets/pack_plugin.h`) builds the MoTech virtual file
  system. Highest priority wins:
  1. loose files in the active mod folder under `mods/`
  2. `.pk3` archives in that folder, later names override earlier ones
  3. loose files in `overrides/ragewars/`
  4. the game packs in `games/ragewars/`
- `fs_game` names the active mod. Empty means the base game.
- `code/qcommon/pack_mods.h` lists the installed mods.
- Mod formats are documented in `docs/Modding.md`.
- Resource cache entry point: `Cache_RequestResource` in
  `code/game/include/SCENE/CACHE_REQUESTRESOURCE.H`.
