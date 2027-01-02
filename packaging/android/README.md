# Android package

Compile `packaging/android/android_build.c` and run it on the checkout:

```sh
clang-23 -std=c23 -D_XOPEN_SOURCE=700 -I cmake/tools -I code packaging/android/android_build.c \
    cmake/tools/host_run.c -o /tmp/android_build
JOBS=8 /tmp/android_build .
```

`ANDROID_HOME` points to an SDK containing
platform android-35, build tools and NDK 29.0.14206865. Clang 23 and lld 23
(`tools/ci/install-llvm.sh`) must be first on `PATH`. Java 11 or newer, CMake, Ninja
and the usual host compiler tools must be available. `JOBS` is required and sets the
native build width; `--out DIR` and `NATIVE_BASE` place all output in the caller's build
area. `FETCHCONTENT_BASE_DIR` reuses the repository's dependency source cache, and the configure
then runs offline against it.

MonkeyWars carries no Java and no manifest. `packaging/android/apk.cmake` gives the
MonkeyWars facts to Shimmy's `shimmy_android_apk` at the pin `cmake/install.cmake`
declares. The installer kit owns the launcher, crash report and SDL game Activities,
renders the manifest and builds, aligns and signs the APK. The port supplies
`libmain.so` (the game) and the brand assets.

The default build carries arm64-v8a, armeabi-v7a, x86_64 and x86 in one universal APK.
A debug build signs with a throwaway key and writes `MonkeyWars-debug.apk`. `--sign release`
takes `--version` and the key folder in `RAGE_ANDROID_KEY_DIR`, and writes
`MonkeyWars-<version>-android-universal.apk`. The output folder is `build/android` unless
`--out` names another.

`--profile --abis arm64-v8a` builds the APK with the profiler of MoTech. It times every function of the game and the engine, so
no code needs a log to show where the time goes. `tools/android/phone.sh profile SECONDS` records the running
game on the phone, pulls `calls.txt`, `spans.jsonl`, `metrics.txt` and `trace.json`, prints the longest nested calls, and fails
when the run breaks the GPU or render budget. The timing of every function makes the frames slower, so take frame times from
a release APK. Set `com_perfLog 1`, play a match, and judge its log with
`awk -f tools/android/frame_budget.awk monkeywars.log`.

Install the APK on the selected test device.

```sh
adb -s "$ANDROID_SERIAL" install -r build/android/MonkeyWars-debug.apk
```

On its first start the game asks for a supported ROM or ZIP archive through the system
file picker, verifies the dump and unpacks it into the app's private storage.

A start can carry the game's command line in a string array extra, split at commas. This
one stops a running game, then starts a benchmark match of four bots:

```sh
adb -s "$ANDROID_SERIAL" shell am start -S -n org.monkeywars.game/io.shimmy.installer.ShimmyLaunchActivity \
    --esa io.shimmy.installer.ARGUMENTS +set,com_perfLog,1,+demo,4
```

The words are `+set`, `+exec`, `+demo` and `+quit`. The game refuses the whole start, with
the reason in logcat, for an unknown word, a `--` option or `-h`, more than 64 words or a
word over 255 bytes. A running game takes no new words, hence `-S`.

Android input uses USB-C controllers (such as Razer Kishi) and Bluetooth
gamepads through SDL3 with no on-screen touch overlay. See `CONTROLS.md` for
input details.

The CTest `ci_android_build` of a Linux build tests the builder on a faked SDK.
The CTest `sys_test_android_game` of a Linux build runs the real launcher against a stand in
game entry. It proves a fresh install boots the engine, which then asks for a ROM, that the
launch words reach the engine's parser unchanged and that a refused start runs nothing.
