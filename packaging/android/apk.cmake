# SPDX-License-Identifier: GPL-3.0-or-later
# The MonkeyWars facts of Shimmy's Android packaging (cmake/ShimmyAndroidApk.cmake): one game APK with first-run setup,
# from the native build of every ABI. MonkeyWars carries no Java, no manifest and no APK tooling.
#
#   cmake -DNATIVE_BASE=<dir> -DABIS="arm64-v8a;x86_64" -DOUT=<game.apk> -DVERSION=<version>
#         -DSIGN=debug|release [-DKEY_DIR=<dir holding keystore.jks, alias, storepass, keypass>]
#         [-DSTRIP=<llvm-strip>] -P packaging/android/apk.cmake
#
# <NATIVE_BASE>-<abi> holds what packaging/android/build.sh --native-only leaves: libmain.so, libSDL3.so,
# libmwinstaller.so, fast3d-shaders.o2r, monkeywars_glow_icon.png, native-shadow-licenses/, sdl3-java/ and shimmy/
# (the pinned Shimmy cmake/, android/, and assets/ folders). The first ABI gives the files every ABI shares. ANDROID_HOME names
# the SDK.
cmake_minimum_required(VERSION 3.18)
foreach(var NATIVE_BASE ABIS OUT VERSION SIGN)
    if("${${var}}" STREQUAL "")
        message(FATAL_ERROR "apk.cmake: ${var} is required")
    endif()
endforeach()
list(GET ABIS 0 first)
set(shared "${NATIVE_BASE}-${first}")
include("${shared}/shimmy/cmake/ShimmyAndroidApk.cmake")

set(work "${NATIVE_BASE}-apk")
file(REMOVE_RECURSE "${work}/libs" "${work}/shaders")
file(MAKE_DIRECTORY "${work}/shaders")
# Native libraries load straight from stored entries, so they ship stripped.
set(extractor_libs "")
set(game_libs "")
foreach(abi IN LISTS ABIS)
    file(MAKE_DIRECTORY "${work}/libs/${abi}")
    foreach(lib libmwinstaller.so libmain.so libSDL3.so)
        file(COPY_FILE "${NATIVE_BASE}-${abi}/${lib}" "${work}/libs/${abi}/${lib}")
        if(STRIP)
            execute_process(COMMAND "${STRIP}" --strip-unneeded "${work}/libs/${abi}/${lib}" COMMAND_ERROR_IS_FATAL ANY)
        endif()
    endforeach()
    list(APPEND extractor_libs "${abi}=${work}/libs/${abi}/libmwinstaller.so")
    list(APPEND game_libs "${abi}=${work}/libs/${abi}/libmain.so" "${abi}=${work}/libs/${abi}/libSDL3.so")
endforeach()
# The game copies assets/shaders/fast3d-shaders.o2r beside its user tree (code/sys/android/android_game.c).
file(COPY_FILE "${shared}/fast3d-shaders.o2r" "${work}/shaders/fast3d-shaders.o2r")
set(asset_dirs "shaders=${work}/shaders")
if(IS_DIRECTORY "${shared}/native-shadow-licenses")
    list(APPEND asset_dirs "licenses=${shared}/native-shadow-licenses")
endif()

if(SIGN STREQUAL "release")
    if(NOT KEY_DIR)
        message(FATAL_ERROR "apk.cmake: SIGN release needs KEY_DIR")
    endif()
    file(READ "${KEY_DIR}/alias" alias)
    string(STRIP "${alias}" alias)
    set(signing KEYSTORE "${KEY_DIR}/keystore.jks" KEYSTORE_PASSWORD_FILE "${KEY_DIR}/storepass"
        KEY_ALIAS "${alias}" KEY_PASSWORD_FILE "${KEY_DIR}/keypass")
elseif(SIGN STREQUAL "debug")
    set(signing TEST_KEY)
else()
    message(FATAL_ERROR "apk.cmake: SIGN is debug or release, not ${SIGN}")
endif()
# Android versionName is SemVer: a Debian "~" prerelease reads as "-".
# Derive a monotonically increasing versionCode from MAJOR.MINOR.PATCH so updates install cleanly over older releases.
string(REPLACE "~" "-" version_name "${VERSION}")
set(version_code 1)
if(version_name MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)")
    math(EXPR version_code "${CMAKE_MATCH_1} * 10000 + ${CMAKE_MATCH_2} * 100 + ${CMAKE_MATCH_3}")
    if(version_code LESS 1)
        set(version_code 1)
    endif()
endif()
set(glow "${shared}/monkeywars_glow_icon.png")

shimmy_android_apk(
    WORK_DIR "${work}" OUTPUT "${OUT}"
    VERSION_NAME "${version_name}" VERSION_CODE "${version_code}"
    GAME_ID monkeywars TITLE MonkeyWars PACKAGE_ID org.monkeywars.game
    ACCENT_RGB 0xC76B12 MEDIA_LABEL "N64 ROM" MEDIA_EXTENSIONS .z64 .n64 .v64 .zip MULTI_MEDIA
    LOGO_PNG "${glow}" ICON_PNG "${glow}"
    ISSUE_URL https://github.com/MoAttic/MonkeyWars/issues/new SUPPORT_URL https://ko-fi.com/moalawi
    EXTRACTOR_LIBRARY mwinstaller EXTRACTOR_NATIVE_LIBS ${extractor_libs}
    GAME_ACTIVITY SDL GAME_NATIVE_LIBS ${game_libs} SDL_JAVA_DIR "${shared}/sdl3-java"
    DATA_DIR game DATA_MARKER_FILE packs/ROMS
    GAME_ASSET_DIRS ${asset_dirs}
    GAME_FEATURES_XML "<uses-feature android:glEsVersion=\"0x00030000\" android:required=\"true\" />
    <uses-feature android:name=\"android.hardware.touchscreen\" android:required=\"false\" />
    <uses-feature android:name=\"android.hardware.gamepad\" android:required=\"false\" />
    <uses-feature android:name=\"android.software.leanback\" android:required=\"false\" />"
    ${signing}
    ABI "${first}" MIN_SDK 26 TARGET_SDK 35)
