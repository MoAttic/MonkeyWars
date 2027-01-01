/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Android APK build over a faked runner: the Host_Run linked here answers for clang, cmake and
 * the file commands, so no SDK is needed and no program runs. It also reads the checkout: the
 * repository holds no Java and no manifest, and apk.cmake hands the APK to Shimmy. Takes a work
 * folder and the checkout. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#include <ftw.h>
#include <stdlib.h>

#define main android_build_main
#include "android_build.c"
#undef main

enum { LOG_ROOM = 65536, TEXT_ROOM = 262144 };

/* Every command the build ran, one a line. */
static char ran[LOG_ROOM];
static const char *clang_says = "clang version 23.0.0";
static const char *failing;
static char work[PATH_ROOM];

static void make_folders(const char *path) {
    char part[PATH_ROOM];
    Test_Check(Com_Format(part, sizeof part, "%s", path), "a path");
    for (char *slash = strchr(part + 1, '/'); slash != nullptr; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        tool_test_folder(part);
        *slash = '/';
    }
    tool_test_folder(part);
}

/** Writes a file below the work folder, with the folders it needs. */
static void put(const char *name, const char *text) {
    char path[PATH_ROOM];
    Test_Check(Com_Format(path, sizeof path, "%s/%s", work, name), "a path");
    char *slash = strrchr(path, '/');
    *slash = '\0';
    make_folders(path);
    *slash = '/';
    tool_test_text(path, text);
}

/** What a configure leaves in its native tree. */
static void fake_configure(const char *tree) {
    char path[PATH_ROOM];
    make_folders(tree);
    static const char *const names[] = {"sdl", "shimmy"};
    static const char *const files[] = {"sdl3-source-dir.txt", "shimmy-source-dir.txt"};
    for (size_t i = 0; i < 2; i++) {
        char source[PATH_ROOM];
        Test_Check(Com_Format(path, sizeof path, "%s/%s", tree, files[i]) &&
                       Com_Format(source, sizeof source, "%s/%s", work, names[i]),
                   "a path");
        tool_test_text(path, source);
    }
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    const char *tree = nullptr;
    const char *apk = nullptr;
    for (size_t i = 0; arguments[i] != nullptr; i++) {
        const size_t used = strlen(ran);
        Test_Check(
            Com_Format(ran + used, sizeof ran - used, "%s%s", i > 0 ? " " : "", arguments[i]),
            "the log holds the command");
        if (i > 0 && strcmp(arguments[i - 1], "-B") == 0)
            tree = arguments[i];
        if (strncmp(arguments[i], "-DOUT=", 6) == 0)
            apk = arguments[i] + 6;
    }
    Test_Check(strlen(ran) + 1 < sizeof ran, "the log holds the line");
    ran[strlen(ran) + 1] = '\0';
    ran[strlen(ran)] = '\n';
    if (failing != nullptr && strcmp(arguments[0], failing) == 0)
        return false;
    if (strstr(arguments[0], "/clang") != nullptr)
        return fprintf(out, "%s\n", clang_says) > 0;
    if (strcmp(arguments[0], "mkdir") == 0)
        make_folders(arguments[2]);
    else if (strcmp(arguments[0], "find") == 0)
        return fprintf(out, "%s/sdl3-build/libSDL3.so\n", arguments[1]) > 0;
    else if (tree != nullptr)
        fake_configure(tree);
    else if (apk != nullptr)
        tool_test_text(apk, "apk");
    return true;
}

static size_t times(const char *text) {
    size_t found = 0;
    for (const char *at = strstr(ran, text); at != nullptr; at = strstr(at + 1, text))
        found++;
    return found;
}

static void has(const char *text) {
    Test_Check(strstr(ran, text) != nullptr, text);
}

/** Runs the build of the faked checkout with up to eight options. */
static int build(const char *const options[]) {
    char checkout[PATH_ROOM];
    char out[PATH_ROOM];
    Test_Check(Com_Format(checkout, sizeof checkout, "%s/checkout", work) &&
                   Com_Format(out, sizeof out, "%s/out", work),
               "a path");
    char *argv[16] = {(char *)"android_build", checkout, (char *)"--out", out};
    int argc = 4;
    for (size_t i = 0; options[i] != nullptr; i++) {
        Test_Check(argc + 1 < 16, "the options fit");
        argv[argc++] = (char *)options[i];
    }
    ran[0] = '\0';
    char said[PATH_ROOM];
    Test_Check(Com_Format(said, sizeof said, "%s/said", work), "a path");
    int status = 0;
    char text[8192];
    tool_test_capture(android_build_main, argc, argv, said, stderr, text, sizeof text, &status);
    return status;
}

#define BUILD(...) build((const char *const[]){__VA_ARGS__ __VA_OPT__(, ) nullptr})

static void set(const char *name, const char *value) {
    Test_Check((value == nullptr ? unsetenv(name) : setenv(name, value, 1)) == 0, name);
}

static void set_below(const char *name, const char *below) {
    char path[PATH_ROOM];
    Test_Check(Com_Format(path, sizeof path, "%s/%s", work, below), "a path");
    set(name, path);
}

static void fixture(void) {
    put("checkout/CMakeLists.txt", "cmake_minimum_required(VERSION 3.28)\n"
                                   "project(MonkeyWars VERSION 1.2.3 LANGUAGES C)\n");
    put("sdk/ndk/29.0.14206865/source.properties", "Pkg.Revision = 29.0.14206865\n");
    put("sdl/android-project/app/src/main/java/SDLActivity.java", "");
    put("shimmy/cmake/ShimmyAndroidApk.cmake", "");
    put("shimmy/assets/kofi-badge-4x.png", "");
    put("bin/clang", "");
    char clang[PATH_ROOM];
    Test_Check(Com_Format(clang, sizeof clang, "%s/bin/clang", work), "a path");
    Test_Check(chmod(clang, 0700) == 0, "clang is a program");
    set_below("PATH", "bin");
    set_below("ANDROID_HOME", "sdk");
    set("ANDROID_NDK_HOME", nullptr);
    set("NATIVE_BASE", nullptr);
    set("FETCHCONTENT_BASE_DIR", nullptr);
    set("RAGE_DEPS_OFFLINE", nullptr);
    set("RAGE_ANDROID_KEY_DIR", nullptr);
    set("JOBS", "3");
}

static void native_builds(void) {
    Test_Check(BUILD("--native-only") == 0, "the native libraries build");
    static const char *const abis[] = {"arm64-v8a", "armeabi-v7a", "x86_64", "x86"};
    for (size_t i = 0; i < 4; i++) {
        char text[PATH_ROOM * 2];
        Test_Check(Com_Format(text, sizeof text, "-DANDROID_ABI=%s ", abis[i]), "a text");
        has(text);
        Test_Check(
            Com_Format(text, sizeof text,
                       "cp -- %s/out/native-%s/sdl3-build/libSDL3.so %s/out/native-%s/libSDL3.so",
                       work, abis[i], work, abis[i]),
            "a text");
        has(text);
    }
    Test_Check(times("-j3 --target main\n") == 4, "each build takes the width of JOBS");
    Test_Check(times("/sdl/android-project/app/src/main/java/. ") == 4,
               "SDL's Java sources travel");
    Test_Check(times("/shimmy/cmake ") == 4 && times("/shimmy/android ") == 4 &&
                   times("/shimmy/assets ") == 4,
               "Shimmy travels");
    has("-DRAGE_DEBUG_SWITCHES=OFF -DRAGE_INSTALL_TEST=OFF -DRAGE_DECOMP_ROM=\n");
    Test_Check(strstr(ran, "-DFETCHCONTENT_BASE_DIR=") == nullptr, "no folder is named for CMake");
    Test_Check(strstr(ran, "apk.cmake") == nullptr, "a native run packages nothing");

    set("FETCHCONTENT_BASE_DIR", "deps");
    Test_Check(BUILD("--native-only", "--abis", "x86") == 0, "one ABI builds alone");
    has("-DFETCHCONTENT_BASE_DIR=deps -DRAGE_DEPS_OFFLINE=ON "
        "-DFETCHCONTENT_FULLY_DISCONNECTED=ON\n");
    Test_Check(times("-DANDROID_ABI=") == 1, "only the asked ABI");
    Test_Check(times("-DCMAKE_BUILD_TYPE=Release ") == 1, "a build without --profile is a release build");
    Test_Check(BUILD("--native-only", "--profile", "--abis", "arm64-v8a") == 0, "a profile build");
    has("-DCMAKE_BUILD_TYPE=RelWithDebInfo ");
    set("RAGE_DEPS_OFFLINE", "0");
    Test_Check(BUILD("--native-only", "--abis", "x86") == 0, "an online configure");
    has("-DRAGE_DEPS_OFFLINE=OFF\n");
    set("FETCHCONTENT_BASE_DIR", nullptr);
    set("RAGE_DEPS_OFFLINE", nullptr);

    failing = "nice";
    Test_Check(BUILD("--native-only") == 1, "a failed build stops the run");
    Test_Check(times("-DANDROID_ABI=") == 1, "no later ABI is configured");
    failing = nullptr;
}

static void packaging(void) {
    put("key/keystore.jks", "fixture");
    put("key/alias", "fixture");
    put("key/storepass", "fixture");
    put("key/keypass", "fixture");
    set_below("RAGE_ANDROID_KEY_DIR", "key");
    set("JOBS", nullptr);
    Test_Check(BUILD("--package-only", "--sign", "release", "--version", "1.1.0~beta.2") == 0,
               "a release is packaged");
    Test_Check(times("-DCMAKE_BUILD_TYPE") == 0 && times("apk.cmake\n") == 1,
               "one packaging call and no configure");
    char text[PATH_ROOM * 2];
    Test_Check(Com_Format(text, sizeof text,
                          "cmake -DNATIVE_BASE=%s/out/native "
                          "-DABIS=arm64-v8a;armeabi-v7a;x86_64;x86 "
                          "-DOUT=%s/out/MonkeyWars-1.1.0~beta.2-android-universal.apk "
                          "-DVERSION=1.1.0~beta.2 -DSIGN=release -DKEY_DIR=%s/key -DSTRIP=",
                          work, work, work),
               "a text");
    has(text);
    Test_Check(BUILD("--package-only", "--sign", "debug") == 0, "a debug APK is packaged");
    Test_Check(times("\n") == 3, "clang, the folder and the packaging");
    has("/out/MonkeyWars-debug.apk -DVERSION=1.2.3 -DSIGN=debug -DKEY_DIR= -DSTRIP=");
    has("/packaging/android/apk.cmake\n");
    has("llvm-strip -DNAMES=OFF -P ");
    Test_Check(BUILD("--package-only", "--profile", "--abis", "arm64-v8a") == 0, "a profile APK is packaged");
    has("llvm-strip -DNAMES=ON -P ");
    Test_Check(BUILD("--package-only", "--abis", "x86_64 x86") == 0, "two ABIs are packaged");
    has("-DABIS=x86_64;x86 ");
    set("JOBS", "1");
}

/** Every refusal comes before the first configure. */
static void refused(const char *const options[], const char *why) {
    Test_Check(build(options) == 2, why);
    Test_Check(strstr(ran, "cmake ") == nullptr, why);
}

#define REFUSED(why, ...) refused((const char *const[]){__VA_ARGS__, nullptr}, why)

static void bad_flags(void) {
    REFUSED("two modes", "--native-only", "--package-only");
    REFUSED("an unknown signing", "--sign", "unsigned", "--version", "1.0.0");
    REFUSED("a release without a version", "--sign", "release");
    REFUSED("a version with a path", "--version", "../1.0.0");
    REFUSED("an unknown ABI", "--abis", "mips");
    REFUSED("an option without a value", "--abis", "x86", "--abis");
    REFUSED("a run together ABI", "--abis", "x86_64x86_64");
    REFUSED("a repeated ABI", "--abis", "x86 x86");
    REFUSED("no ABI", "--abis", " ");
    REFUSED("an unknown option", "--fast", "1");
    set("RAGE_ANDROID_KEY_DIR", nullptr);
    REFUSED("a release without a key folder", "--sign", "release", "--version", "1.0.0");
    set_below("RAGE_ANDROID_KEY_DIR", "sdk");
    REFUSED("a release without the key files", "--sign", "release", "--version", "1.0.0");
    set("RAGE_ANDROID_KEY_DIR", nullptr);
    set("JOBS", nullptr);
    REFUSED("no build width", "--native-only");
    set("JOBS", "1");
    REFUSED("a profile of a 32 bit ABI", "--native-only", "--profile", "--abis", "arm64-v8a x86");
    REFUSED("a profile of the ABIs of a release", "--native-only", "--profile");
    REFUSED("a release with the profiler", "--profile", "--sign", "release", "--version", "1.0.0");
    clang_says = "clang version 22.1.0";
    REFUSED("another clang", "--native-only");
    clang_says = "clang version 23.0.0";
    set("PATH", "");
    REFUSED("no clang", "--native-only");
    set_below("PATH", "bin");
    set_below("ANDROID_NDK_HOME", "key");
    REFUSED("another NDK", "--native-only");
    set("ANDROID_NDK_HOME", nullptr);
    set("ANDROID_HOME", nullptr);
    REFUSED("no SDK", "--native-only");
}

/* The checkout itself. */

static const char *checkout;

/** The text of a file of the checkout. It lasts until the next call. */
static const char *source(const char *name) {
    static char text[TEXT_ROOM];
    char path[PATH_ROOM];
    Test_Check(Com_Format(path, sizeof path, "%s/%s", checkout, name), "a path");
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, name);
    const size_t length = fread(text, 1, sizeof text - 1, file);
    text[length] = '\0';
    Test_Check(length < sizeof text - 1 && fclose(file) == 0, name);
    return text;
}

static bool absent(const char *name) {
    char path[PATH_ROOM];
    Test_Check(Com_Format(path, sizeof path, "%s/%s", checkout, name), "a path");
    struct stat found;
    return stat(path, &found) != 0;
}

static int no_java(const char *path, const struct stat *found, int type, struct FTW *walk) {
    (void)found;
    (void)walk;
    const size_t length = strlen(path);
    if (type == FTW_F && length > 5 && strcmp(path + length - 5, ".java") == 0) {
        (void)fprintf(stderr, "Java source: %s\n", path);
        return 1;
    }
    return 0;
}

static void java_free(void) {
    static const char *const folders[] = {"code", "packaging", "tools", "cmake", "tests"};
    for (size_t i = 0; i < sizeof folders / sizeof *folders; i++) {
        char path[PATH_ROOM];
        Test_Check(Com_Format(path, sizeof path, "%s/%s", checkout, folders[i]), "a path");
        Test_Check(nftw(path, no_java, 16, FTW_PHYS) == 0, "the repository holds no Java source");
    }
    Test_Check(absent("packaging/android/AndroidManifest.xml") &&
                   absent("packaging/android/InstallerManifest.xml"),
               "the manifests are Shimmy's templates");
    const char *build_tool = source("packaging/android/android_build.c");
    static const char *const tooling[] = {"\"javac\"", "\"d8\"", "\"aapt2\"", "\"apksigner\"",
                                          "Manifest.xml"};
    for (size_t i = 0; i < sizeof tooling / sizeof *tooling; i++)
        Test_Check(strstr(build_tool, tooling[i]) == nullptr,
                   "the build runs no Java or APK tooling of its own");
}

/** Every one of the texts is in the file, or none of them. */
static void file_holds(const char *name, const char *const texts[], bool wanted) {
    const char *text = source(name);
    for (size_t i = 0; texts[i] != nullptr; i++)
        Test_Check((strstr(text, texts[i]) != nullptr) == wanted, texts[i]);
}

#define HOLDS(name, ...) file_holds(name, (const char *const[]){__VA_ARGS__, nullptr}, true)
#define LACKS(name, ...) file_holds(name, (const char *const[]){__VA_ARGS__, nullptr}, false)

/** True when a line of the stage body starts with a #version directive. */
static bool version_line(const char *body) {
    char name[PATH_ROOM];
    Test_Check(Com_Format(name, sizeof name, "code/sys/shaders/%s", body), "a path");
    for (const char *line = source(name); line != nullptr; line = strchr(line, '\n')) {
        line += strspn(line, " \t\n");
        if (strncmp(line, "#version", 8) == 0)
            return true;
    }
    return false;
}

static void shimmy_gets_the_facts(void) {
    /* The one game APK, and the native library with the one video body, the GLES3 device, the
     * shared shader text and no ROM picker. */
    HOLDS("packaging/android/apk.cmake", "GAME_ACTIVITY SDL", "SDL_JAVA_DIR", "ACCENT_RGB 0xC76B12",
          "android:glEsVersion=\\\"0x00030000\\\"", "ICON_PNG \"${glow}\"",
          "PACKAGE_ID org.monkeywars.game", "TEST_KEY", "KEYSTORE_PASSWORD_FILE");
    LACKS("packaging/android/apk.cmake", "INSTALLER_PACKAGE_ID", "GAME_PACKAGE_ID", "GAME_ICON_PNG",
          "INSTALLER_ICON_PNG", "GENERATED_APK_NAME", "SIGNING_NAME", "INSTALLER_NATIVE_LIBRARY",
          "GAME_TEMPLATE_OUTPUT", "GENERATED_KEY", "MEDIA_LABEL", "MEDIA_EXTENSIONS", "MULTI_MEDIA",
          "EXTRACTOR_", "DATA_DIR", "DATA_MARKER_FILE", "LOGO_PNG", "SUPPORT_URL");
    HOLDS("packaging/android/android.cmake", "code/sys/android/android_entry.c");
    LACKS("packaging/android/android.cmake", "sys_video_gles.c", "android_main.c", "rom_pick",
          "RAGE_ANDROID_GAME");
    Test_Check(absent("code/sys/android/sys_video_gles.c"), "one video body");
    HOLDS("cmake/slices.cmake", "sys_gpu_gles3.c");
    HOLDS("cmake/shaders.cmake", "prologue_es3.glsl");
    LACKS("code/sys/android/android_game.c", "RomPick");
    /* No stage body names a platform's version: the prologue gives it. */
    static const char *const bodies[] = {"triangle.vert", "triangle.frag", "shadow.vert",
                                         "shadow.frag"};
    for (size_t i = 0; i < sizeof bodies / sizeof *bodies; i++)
        Test_Check(!version_line(bodies[i]), bodies[i]);
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "a work folder and the checkout are given");
    tool_test_folder(argv[1]);
    char resolved[PATH_MAX];
    Test_Check(realpath(argv[1], resolved) != nullptr, "the work folder resolves");
    Test_Check(Com_Format(work, sizeof work, "%s", resolved), "a path");
    checkout = argv[2];
    fixture();
    native_builds();
    packaging();
    bad_flags();
    java_free();
    shimmy_gets_the_facts();
    return EXIT_SUCCESS;
}
