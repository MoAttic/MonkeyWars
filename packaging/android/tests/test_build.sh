#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# packaging/android/build.sh and apk.cmake hand the APK to Shimmy: the repository holds no Java and no manifest, the
# build passes the MonkeyWars facts to shimmy_android_apk, and the flags are checked before any configure.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ANDROID_DIR=$(CDPATH= cd -- "$HERE/.." && pwd -P)
ROOT=$(CDPATH= cd -- "$ANDROID_DIR/../.." && pwd -P)
BUILD="$ANDROID_DIR/build.sh"
APK="$ANDROID_DIR/apk.cmake"

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# 1. Java free: no Java source and no Android manifest of the port's own.
if [ -n "$(git -C "$ROOT" ls-files '*.java')" ]; then
    echo "FAIL: the repository tracks Java sources:" >&2
    git -C "$ROOT" ls-files '*.java' >&2
    exit 1
fi
for f in AndroidManifest.xml InstallerManifest.xml; do
    [ ! -e "$ANDROID_DIR/$f" ] || { echo "FAIL: $f is Shimmy's template now" >&2; exit 1; }
done
if grep -Eq 'javac|d8|aapt2|apksigner|sed -i|sed .*Manifest' "$BUILD"; then
    echo "FAIL: build.sh runs its own Java or APK tooling" >&2
    exit 1
fi

# 2. The facts apk.cmake gives shimmy_android_apk for the single game APK with first-run setup.
for fact in 'GAME_ACTIVITY SDL' 'SDL_JAVA_DIR' 'EXTRACTOR_LIBRARY mwinstaller' 'EXTRACTOR_NATIVE_LIBS' 'MULTI_MEDIA' \
    'MEDIA_EXTENSIONS .z64 .n64 .v64 .zip' 'ACCENT_RGB 0xC76B12' 'android:glEsVersion=\"0x00030000\"' \
    'LOGO_PNG "${glow}"' 'ICON_PNG "${glow}"' 'PACKAGE_ID org.monkeywars.game' \
    'DATA_DIR game' 'DATA_MARKER_FILE packs/ROMS' 'TEST_KEY' \
    'SUPPORT_URL https://ko-fi.com/moalawi' 'KEYSTORE_PASSWORD_FILE' \
    '"${abi}=${work}/libs/${abi}/libmwinstaller.so"'; do
    grep -Fq -- "$fact" "$APK" || { echo "FAIL: apk.cmake misses $fact" >&2; exit 1; }
done
for removed in INSTALLER_PACKAGE_ID GAME_PACKAGE_ID GAME_ICON_PNG INSTALLER_ICON_PNG \
    GENERATED_APK_NAME SIGNING_NAME INSTALLER_NATIVE_LIBRARY GAME_TEMPLATE_OUTPUT GENERATED_KEY; do
    ! grep -Fq -- "$removed" "$APK" || { echo "FAIL: apk.cmake keeps removed $removed" >&2; exit 1; }
done
grep -Fq 'SHIMMY_ANDROID_EXTRACTOR(validate, extract)' "$ROOT/code/sys/android/android_installer_jni.c"
grep -Fq '%s/game/packs' "$ROOT/code/sys/android/android_game.c"
# The native library takes the one video body with the GLES3 device, the shared shader text and no ROM picker.
CMAKE_ANDROID="$ANDROID_DIR/android.cmake"
grep -Fq 'code/sys/android/android_entry.c' "$CMAKE_ANDROID"
for removed in sys_video_gles.c android_main.c rom_pick tests/iface RAGE_ANDROID_GAME; do
    ! grep -Fq -- "$removed" "$CMAKE_ANDROID" || { echo "FAIL: android.cmake keeps removed $removed" >&2; exit 1; }
done
[ ! -e "$ROOT/code/sys/android/sys_video_gles.c" ]
grep -Fq 'sys_gpu_gles3.c' "$ROOT/cmake/slices.cmake"
grep -Fq 'prologue_es3.glsl' "$ROOT/cmake/shaders.cmake"
! grep -Fq 'RomPick' "$ROOT/code/sys/android/android_game.c"
# No stage body names a platform's version: the prologue gives it.
for body in triangle.vert triangle.frag seal.vert seal.frag; do
    ! grep -Eq '^[[:space:]]*#version' "$ROOT/code/sys/shaders/$body" || { echo "FAIL: $body has a version line" >&2; exit 1; }
done

# 3. A fake cmake records the native builds and the packaging call.
fixture() {
    case_dir=$1
    mkdir -p "$case_dir/bin" "$case_dir/sdk/ndk/29.0.14206865" "$case_dir/sdl/android-project/app/src/main/java" \
        "$case_dir/shimmy/cmake" "$case_dir/shimmy/android" "$case_dir/shimmy/assets"
    printf 'Pkg.Revision = 29.0.14206865\n' > "$case_dir/sdk/ndk/29.0.14206865/source.properties"
    : > "$case_dir/sdl/android-project/app/src/main/java/SDLActivity.java"
    : > "$case_dir/shimmy/cmake/ShimmyAndroidApk.cmake"
    : > "$case_dir/shimmy/assets/kofi-badge-4x.png"
    cat > "$case_dir/bin/clang" <<'EOF'
#!/bin/sh
echo "clang version 23.0.0"
EOF
    chmod +x "$case_dir/bin/clang"
    cat > "$case_dir/bin/cmake" <<'EOF'
#!/bin/sh
set -eu
prev=
printf '%s\n' "$*" >> "$FIXTURE/cmake-args"
case "${1:-}" in
    --build) exit 0 ;;
esac
bdir=""
for a in "$@"; do
    case "$prev" in -B) bdir=$a ;; esac
    case "$a" in -DOUT=*) printf 'apk' > "${a#-DOUT=}" ;; esac
    prev=$a
done
if [ -n "$bdir" ]; then
    mkdir -p "$bdir/sdl3-build"
    printf '%s' "$FIXTURE/sdl" > "$bdir/sdl3-source-dir.txt"
    printf '%s' "$FIXTURE/shimmy" > "$bdir/shimmy-source-dir.txt"
    printf 'sdl' > "$bdir/sdl3-build/libSDL3.so"
fi
EOF
    chmod +x "$case_dir/bin/cmake"
}
run_build() {
    case_dir=$1
    shift
    env -u NATIVE_BASE -u RAGE_PROFILE ANDROID_HOME="$case_dir/sdk" ANDROID_NDK_HOME="$case_dir/sdk/ndk/29.0.14206865" \
        FIXTURE="$case_dir" PATH="$case_dir/bin:$PATH" bash "$BUILD" --out "$case_dir/out" "$@"
}

c1="$tmp/c1"
fixture "$c1"
JOBS=1 run_build "$c1" --native-only
grep -Fq -- '-DANDROID_ABI=arm64-v8a' "$c1/cmake-args"
grep -Fq -- '-DANDROID_ABI=armeabi-v7a' "$c1/cmake-args"
grep -Fq -- '-DANDROID_ABI=x86_64' "$c1/cmake-args"
grep -Fq -- '-DANDROID_ABI=x86' "$c1/cmake-args"
grep -Fq -- '--target main mwinstaller' "$c1/cmake-args"
[ -f "$c1/out/native-arm64-v8a/sdl3-java/SDLActivity.java" ]
[ -f "$c1/out/native-arm64-v8a/shimmy/cmake/ShimmyAndroidApk.cmake" ]
[ -f "$c1/out/native-arm64-v8a/shimmy/assets/kofi-badge-4x.png" ]
[ -f "$c1/out/native-arm64-v8a/libSDL3.so" ]
[ -f "$c1/out/native-armeabi-v7a/libSDL3.so" ]
[ -f "$c1/out/native-x86_64/libSDL3.so" ]
[ -f "$c1/out/native-x86/libSDL3.so" ]
! grep -Fq 'apk.cmake' "$c1/cmake-args"

# 4. --package-only release: one cmake -P call with all four ABIs and the key folder, no configure.
mkdir -p "$c1/key"
for k in keystore.jks alias storepass keypass; do printf 'fixture' > "$c1/key/$k"; done
: > "$c1/cmake-args"
RAGE_ANDROID_KEY_DIR="$c1/key" run_build "$c1" --package-only --sign release --version '1.1.0~beta.2'
[ "$(grep -c . "$c1/cmake-args")" -eq 1 ]
grep -Fq -- "-DNATIVE_BASE=$c1/out/native -DABIS=arm64-v8a;armeabi-v7a;x86_64;x86" "$c1/cmake-args"
grep -Fq -- "-DOUT=$c1/out/MonkeyWars-1.1.0~beta.2-android-universal.apk" "$c1/cmake-args"
grep -Fq -- "-DSIGN=release -DKEY_DIR=$c1/key" "$c1/cmake-args"
grep -Fq -- "-P $ANDROID_DIR/apk.cmake" "$c1/cmake-args"
! grep -Fq -- "-DTEMPLATE_OUT=" "$c1/cmake-args"

: > "$c1/cmake-args"
run_build "$c1" --package-only --sign debug
[ "$(grep -c . "$c1/cmake-args")" -eq 1 ]
grep -Fq -- "-DOUT=$c1/out/MonkeyWars-debug.apk" "$c1/cmake-args"
grep -Fq -- "-DSIGN=debug" "$c1/cmake-args"
! grep -Fq -- "-DTEMPLATE_OUT=" "$c1/cmake-args"

# 5. Bad flags stop before any configure with exit 2.
c2="$tmp/c2"
fixture "$c2"
for args in "--native-only --package-only" "--sign unsigned --version 1.0.0" "--sign release" "--abis mips" \
    "--abis x86 --abis" "--abis x86_64x86_64"; do
    rc=0
    # shellcheck disable=SC2086
    JOBS=1 run_build "$c2" $args >/dev/null 2>&1 || rc=$?
    [ "$rc" -eq 2 ] || { echo "FAIL: build.sh $args exited $rc, want 2" >&2; exit 1; }
done
rc=0
JOBS=1 run_build "$c2" --abis "x86 x86" >/dev/null 2>&1 || rc=$?
[ "$rc" -eq 2 ]
[ ! -e "$c2/cmake-args" ]

echo "test_build: ok"
