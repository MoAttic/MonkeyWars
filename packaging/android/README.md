# Android package

Run `packaging/android/build.sh` with `ANDROID_HOME` pointing to an SDK containing
platform android-35, build tools and NDK 27 or newer. Java 11 or newer, CMake, Ninja
and the usual host compiler tools must be available. `JOBS` controls the
native build width; `--out DIR` and `NATIVE_BASE` place all output in the caller's build
area. `RAGE_DEPS_DIR` reuses the repository's dependency source cache, and the configure
then runs offline against it.

MonkeyWars carries no Java and no manifest. `packaging/android/apk.cmake` gives the
MonkeyWars facts to Shimmy's `shimmy_android_apk` at the pin `cmake/install.cmake`
declares. Shimmy owns the installer, uninstaller, crash report and SDL game Activities,
renders both manifests and builds, aligns and signs the APKs. The port supplies
`libmwinstaller.so` (the N64 ROM callbacks in `code/sys/android/android_installer_jni.c`
on `shimmy/android_jni.h`), `libmain.so` (the game) and the brand assets.

The default build carries arm64-v8a, armeabi-v7a, x86_64 and x86 in one universal installer APK.
A debug build signs with a throwaway key; `--sign release` takes the key folder in
`RAGE_ANDROID_KEY_DIR`.

Install the installer on the selected test device.

```sh
adb -s "$ANDROID_SERIAL" install -r "$OUT/MonkeyWarsInstaller-debug.apk"
```

Select one or more supported ROMs or ZIP archives. The installer verifies the dumps,
lays the packs under the game's assets, takes the Sprite 507 monkey face as the game
icon and signs a separate MonkeyWars.apk with its own local key.
Allow this installer to request app installs and accept the Android package prompt.
Launch MonkeyWars from its own icon. The game reads the bundled packs without a ROM picker.

Android input uses USB-C controllers (such as Razer Kishi) and Bluetooth
gamepads through SDL3 with no on-screen touch overlay. See `CONTROLS.md` for
input details.

Run the packager regressions with
`sh packaging/android/tests/run_tests.sh`.
`TMPDIR="$scratch" packaging/android/tests/run_android_game.sh` (SDL3 development
files required) runs the real launcher against a stand in game entry. It proves the
bundled pack link keeps saves, and that a start with no packs ends with code 1 and never
asks for a ROM.
