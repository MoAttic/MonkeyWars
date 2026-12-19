# Source console and loader

Baseline `6217116`. The Source style console and loader work follows the
Quake 3 style common layer already in `code/qcommon`.

## Console limits

| constant | value | file |
| --- | --- | --- |
| `COM_CVARS` | 128 | `code/qcommon/com_public.h` |
| `COM_NAME` | 64 | `code/qcommon/com_public.h` |
| `COM_VALUE` | 128 | `code/qcommon/com_public.h` |
| `COM_COMMAND_ARGS` | 16 | `code/qcommon/com_public.h` |
| `COM_COMMAND_TEXT` | 256 | `code/qcommon/com_public.h` |
| `COM_COMMAND_QUEUE` | 8192 | `code/qcommon/com_public.h` |
| `COM_COMMANDS` | 32 | `code/qcommon/com_public.h` |
| `COM_CONSOLE_LINES` | 32 | `code/qcommon/com_public.h` |

- `Com_CommandRegister` (`com_cmd.c`) returns `false` for an empty name, a
  name of `COM_NAME` characters or more, a null function, or a full table.
- Callers that register at runtime keep headroom. `framerate_settings.c`
  refuses to proceed when `commands.count > COM_COMMANDS - 2`.
- `tests/framerate/test_framerate.c` fills the table to `COM_COMMANDS - 1`
  to prove the guard.

## Cvars in use

- `r_fpsUnlock` (`CL_FPS_UNLOCK`) in `code/sys/n64/framerate_settings.h`,
  read with `CL_FramerateRead`. A failed readback reports that the effective
  unlock is unknown and requires a native readback.
- Cvar store: `Com_Cvar entries[COM_CVARS]` with `COM_NAME` and `COM_VALUE`
  bounded strings.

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
  (`shim/fast3d/f3d_menu_cover.h`, commits `c2a369f` and `6217116`).

## Open items

- The 32 entry command table is fixed at compile time.
- The resource request nests inside `Scene_BuildPlacedActors`.
- Both are listed as open in [Engine Quirks Erased](Engine-Quirks-Erased).
