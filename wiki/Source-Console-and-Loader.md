# Source console and loader

Baseline `6217116`. The Source style console and loader work follows the
Quake 3 style common layer already in `code/qcommon`.

## Limits that remain and limits erased

| constant | value | meaning now |
| --- | --- | --- |
| `COM_CVARS` | 128 | cvar store, still fixed |
| `COM_NAME` | 64 | cvar name size, still fixed |
| `COM_VALUE` | 128 | cvar value size, still fixed |
| `COM_COMMAND_TEXT` | 256 | one console message or error line buffer, no longer a command limit |
| `COM_COMMAND_QUEUE` | 8192 | scratch buffer size for archives and tests, no longer the queue size |
| `COM_CONSOLE_LINES` | 32 | the startup log ring, the console keeps its own scrollback |

Erased (old console limits): `COM_COMMANDS` (32 commands), `COM_COMMAND_ARGS`
(16 arguments), the 255 byte argument, the 63 byte command name, the 8 KiB
command queue and the 8191 byte `exec` file.

- `Com_CommandRegister`, `Com_CommandRegisterHelp` and
  `Com_CommandUnregister` (`com_cmd.c`) grow and shrink the registry with no
  count limit. Names and help text are copied.
- `Com_CommandUnregisterContext` takes every command of one context off, which
  is how a Quake III style plugin unloads.
- `Com_CommandComplete*` and `Com_CommandHelp` give prefix completion and help.
- `Com_ParseCommand` allocates exactly what a command needs. Release it with
  `Com_CommandRelease`.

## Match seed and loader

- `Com_MatchSpec` (`code/qcommon/com_matchspec.h`) names a match: arena 0 to
  35, mode, players, bots, difficulty, characters and weapons. One parser, one
  validator and one text form serve the runner and the console.
- Console commands: `map`, `mode`, `players`, `bots`, `weapons`, `views`,
  `skill`, `timelimit`, `fraglimit`, `taglimit`, `characters`, `demo`,
  `matchspec`. `map` and `demo` hand the spec to the game.
- `trial <0-35> [character]` and `boss <bastille|mantid|symbiont|talset>
  [character]` launch a one player trial from the main menu or Press Any Button.
  The cvars `g_trial` and `g_boss` do the same when set, also by `+set`. They
  are never saved and empty themselves. A launched player writes no card.
- `code/sys/n64/match_bridge.c` turns the spec into the game's match request.
  `Frontend_RunRunnerRequest` takes a console request after the runner one,
  from the Main Menu (a demo also from Press Any Button).
- A match cannot be loaded from inside a running match yet.

## Random numbers

- `g_rngSeed` is an unsigned 64 bit decimal number, and any other text is
  refused. At 0, the default, each boot draws a fresh seed. Boot logs the seed
  as `rng seed N`, so setting `g_rngSeed` to N replays that run. The value is
  archived in `config.cfg`.
- `rng_reset` restarts every random sequence from the seed. A change of
  `g_rngSeed` does the same at once. A match start does it too when the seed is
  not 0.
- `code/qcommon/com_rng.h` holds two layers over the MoTech generator.
- Shared decides the match: the seed, a step that advances once per fixed tick
  and one authority stream for match code. It also gives keyed draws for
  predicted code, which nothing uses yet.
- Shared also holds the event generator, the second generator of the original
  game. It picks the Frag Tag skin at each level load, the ammo a death drops,
  the death reaction and the special pickup. No seed changes it, so every
  pinned match starts with the same skin.
- Local has one generator each for Quickmatch, the noise alpha compare,
  particle sprite frames and ribbon frames. A Local draw never moves Shared and
  is not saved.
- The snapshot is the Shared record as 28 bytes: seed, step, authority state
  and event state, each lowest byte first. `Com_RngSharedWrite` writes it and
  `Com_RngSharedRead` restores it. It holds no other match state.

## Profiles, cheats and settings

- `badge`, `medal`, `icon` and `unlock` (`code/qcommon/com_award.h`) edit the
  four profiles: `list`, `grant <n|all>`, `revoke <n|all>`, `mask <hex>`,
  `all` and `none`, each with an optional profile 0 to 3 or `all`. A mask sets
  the whole bank, bit n is award n, so any combination is one line.
- `cheat` (`code/qcommon/com_cheatcmd.h`) runs `list`, `on`, `off`, `toggle`
  and `unlock` over the Cheats screen calls in `PORT/CHEATS.H`.
- `settings [group]` lists video, sound, player, game, match or system settings with
  value, range and default. `settingreset <group|all|variable>` restores
  defaults and `toggle <variable> [value ...]` flips or steps a variable
  (`code/qcommon/com_settings.h`). `set` writes any value, and each
  variable's own check refuses one out of range.
- `cvarlist [prefix]`, `find <text>`, `reset <variable>` and `vstr <variable>`
  (`code/qcommon/com_cvarcmd.h`) add the Quake III variable commands. `reset`
  puts back the value a variable registered with. `set`, `seta`, `exec`,
  `writeconfig` and `quit` are the base set, `cmdlist` and `help` the
  console's.
- `bind <player> <device> <action> [control [slot]]`, `unbind`, `unbindall` and
  `bindlist` (`code/qcommon/com_bindcmd.h`, host side `code/client/in_bindcmd.c`)
  edit the per player bindings through the controls host, which writes the
  config. Controls read as SDL names them: `w`, `space`, `south`, `leftx+`,
  `mouse1`, `wheelup`, `lookx-`.

## In game console

- `code/ui/console.c` is the model: command line with caret editing,
  unlimited history, tab completion of commands and variables with help,
  page scrolling, wrapping, and the `con_scrollback` variable (default 4096,
  0 keeps everything).
- The grave key opens and closes it, Escape closes it. While it is open it
  takes key downs and typed text before the game does.
- It draws through the frame overlay text in the game's own font, which has
  capitals only.
- Layer 3 runner scenarios `console-quickmatch-2p-hopeless`,
  `console-quickmatch-3p-cathedral` and `console-demo-3bot-stronghold` type
  the commands as window key events and require the game to seat the match
  they ask for.

## Cvars in use

- `r_fpsUnlock` (`CL_FPS_UNLOCK`) in `code/sys/n64/framerate_settings.h`,
  read with `CL_FramerateRead`. A failed readback reports that the effective
  unlock is unknown and requires a native readback.
- `con_scrollback` (archived) bounds the console output.
- `g_rngSeed` (archived) pins the random seed, see Random numbers above.

## Loader

- Virtual file system search order (`code/qcommon/com_fs.h`): loose mod files,
  mod packs (`.pk3`, `.zip`, the name that sorts last wins), then the base pack
  the installer unpacked from the user cartridge.
- `fs_game` empty means no mod mounts, so the game reads exactly the verified
  cartridge bytes. Names are relative with no `..`, `.` or empty component.
- Mod docs: `docs/Modding.md`. Raw bundles (`arena.bin`, `model.bin`) stay
  supported when byte size and cartridge layout match.
- Resource cache entry point: `Cache_RequestResource` in
  `code/game/include/SCENE/CACHE_REQUESTRESOURCE.H`, with 9 parameters
  including a `direct` flag. Nested requests are an open quirk.

## Console framing

- The console look is a metal frame with a rock cover. Menus are black outside
  the bezel and the cover paints the console lower left pane
  (the retired port layer, commits `c2a369f` and `6217116`).

## Open items

- The cvar store is still a fixed 128 entry table.
- The resource request nests inside `Scene_BuildPlacedActors`.
- `execute_commands` (`game_entry.c`) puts every player back on the Modern
  scheme on each pass. Console commands run in their own pass to avoid it.
- See [Engine Quirks Erased](Engine-Quirks-Erased).
