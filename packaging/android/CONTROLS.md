# Android gamepad controls

Android uses physical gamepads through SDL3 as its canonical input:

- Plugged-in USB-C controllers (such as Razer Kishi and Backbone).
- Paired Bluetooth gamepads (Xbox, PlayStation, Switch Pro, and standard HID controllers).

Android opens every gamepad through its own input devices, USB-C and Bluetooth alike. SDL's
HIDAPI driver stays off on Android: it claimed Xbox protocol USB pads such as the GameSir X5
Lite and then waited on a USB permission prompt, so the pad never opened and its buttons
arrived as keyboard keys. A keyboard counts as present only after a typing key (a letter, a
digit, Space, Tab, punctuation, a function key or a modifier), never from the arrow, Enter or
Escape keys a pad or a TV remote sends. With no physical keyboard and mouse, the first
gamepad plays Player 1. When it is unplugged, Player 1 has no controller until a pad returns.

On-screen touch overlays are not used. **Player Options -> SELECT PLAYERS** is player first:

- **PLAYER 1** to **PLAYER 4** at the top. PLAYER N can be chosen only while PLAYER N - 1 is
  plugged in.
- **PLUGGED IN** turns PLAYER 2 to 4 on and off. PLAYER 1 is always plugged in.
- **INPUT** chooses the connected input that plays the player, or reads NONE.
- **REFRESH INPUTS** rescans USB-C and Bluetooth controllers via SDL3.

**Player Options -> INPUT DEVICES -> TEST VIBRATION** rumbles the gamepad of the chosen player, so
each player can tell which pad is theirs. PLUGGED IN and INPUT hold still while a match runs.

The game's stderr goes to logcat under the tag `MonkeyWars`, including the `boot-gl`,
`boot-present` and gamepad lines.

SDL's Android event loop blocks during pause and restores audio and the EGL
context on resume. The shared game pacing loop still needs device verification
for catch-up after a long pause.

Focused launcher check on a host with SDL3 development files:

```
TMPDIR=/tmp packaging/android/tests/run_android_game.sh
```

Variadic game wrappers use standard `<stdarg.h>` and `va_list` directly. The
`varargs` CTest (the retired port layer) verifies native
varargs forwarding, promotions, alignment and `va_copy`, and can be cross-linked
with an Android NDK compiler (`-Wall -Wextra -Werror -shared -Wl,--no-undefined`).

The generated game reads bundled packs into `files/user/packs` and never reads a cartridge.
A start of the game Activity with no packs ends with a log line that says to run the first-run setup.

`build.sh` records configure/native/Java/APK CPU and wall times in `build/android/timing.tsv`. Repeated builds
reuse each ABI's configure (Ninja tracks CMake changes), dex and signed APK when their inputs are unchanged.
