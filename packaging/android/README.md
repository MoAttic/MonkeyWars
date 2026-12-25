# Android package

Run `packaging/android/build.sh` with `ANDROID_HOME` pointing to an SDK containing
platform android-35, build tools and NDK 29.0.14206865. Clang 23 and lld 23
(`tools/ci/install-llvm.sh`) must be first on `PATH`. Java 11 or newer, CMake, Ninja
and the usual host compiler tools must be available. `JOBS` is required and sets the
native build width; `--out DIR` and `NATIVE_BASE` place all output in the caller's build
area. `RAGE_DEPS_DIR` reuses the repository's dependency source cache, and the configure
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

Install the APK on the selected test device.

```sh
adb -s "$ANDROID_SERIAL" install -r build/android/MonkeyWars-debug.apk
```

On its first start the game asks for a supported ROM or ZIP archive through the system
file picker, verifies the dump and unpacks it into the app's private storage.

Android input uses USB-C controllers (such as Razer Kishi) and Bluetooth
gamepads through SDL3 with no on-screen touch overlay. See `CONTROLS.md` for
input details.

Run the packager regressions with
`sh packaging/android/tests/run_tests.sh`.
`TMPDIR="$scratch" packaging/android/tests/run_android_game.sh` (SDL3 development
files required) runs the real launcher against a stand in game entry. It proves a fresh
install boots the engine, which then asks for a ROM.
