/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Builds the Android game APK with the SDK/NDK only: cmake + ninja for the native libraries, then
 * Shimmy's packaging (packaging/android/apk.cmake over cmake/ShimmyAndroidApk.cmake) for the single
 * game APK. MonkeyWars carries no Java and no manifest: Shimmy owns the launcher, crash report and
 * SDL game Activities. libmain.so is the game, and it asks for the ROM on its first start.
 *
 *   android_build <checkout> [options]
 *
 *   ANDROID_HOME   SDK root (platforms;android-35, build-tools, ndk;29.0.14206865)   required
 *   The native libraries are built by Clang 23 and lld 23 (tools/ci/install-llvm.sh, first on PATH)
 *   against the NDK r29 sysroot (cmake/toolchains/android-ndk.cmake). The NDK's bundled Clang and
 *   the host GCC are never used.
 *   JOBS           the build width, required unless --package-only
 *   FETCHCONTENT_BASE_DIR
 *                  shared dependency sources (optional); the configure is then offline against them.
 *   --out DIR      output directory                                  default
 * <checkout>/build/android NATIVE_BASE    native build trees are <NATIVE_BASE>-<abi>        default
 * $OUT/native
 *   --abis LIST    the native builds the APK carries, default "arm64-v8a armeabi-v7a x86_64 x86"
 *   --profile      build with the profiler of MoTech (RelWithDebInfo). It needs --abis with 64 bit ABIs alone and never
 *                  signs a release. A run writes its files under profile in the app's folder of the shared storage
 *   --sign MODE    debug (default, a throwaway key) or release
 *   --version V    the package version, required for release
 *   --native-only  build libmain.so, libSDL3.so, monkeywars_glow_icon.png and
 *                  native-shadow-licenses for the requested ABIs, copy SDL's Java sources into
 *                  <native>-<abi>/sdl3-java and the pinned Shimmy cmake/ and android/ folders into
 *                  <native>-<abi>/shimmy, and exit
 *   --package-only skip cmake and ninja: package the APK from the native-<abi> directories
 *                  --native-only runs left
 *   RAGE_ANDROID_KEY_DIR  release only: a directory holding keystore.jks, alias, storepass, keypass
 *
 * A bad flag or a missing setting exits with 2 before any configure. */
#include "host_git.h"

#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

#define NDK_REVISION "29.0.14206865"
#define LLVM_MAJOR "23"

enum { PATH_ROOM = 4096, ABI_COUNT = 4, BAD_USE = 2 };

typedef enum { MODE_FULL, MODE_NATIVE, MODE_PACKAGE } Mode;

/** What one run builds. */
typedef struct {
    char root[PATH_ROOM];
    char out[PATH_ROOM];
    char native[PATH_ROOM];
    char ndk[PATH_ROOM];
    char llvm[PATH_ROOM];
    const char *abis[ABI_COUNT];
    size_t abi_count;
    const char *sign;
    const char *version;
    const char *key_dir;
    const char *jobs;
    bool profile;
    Mode mode;
} Build;

static const char usage[] = "usage: android_build <checkout> [--out DIR] [--abis LIST] "
                            "[--sign debug|release] [--version V] [--profile] "
                            "[--native-only|--package-only]\n";

static int refuse(const char *why) {
    (void)fprintf(stderr, "%s\n", why);
    return BAD_USE;
}

/** Formats a path, or stops the tool when it does not fit. */
#define PATH_OF(room, ...)                                                                         \
    Host_Require(Com_Format((room), sizeof(room), __VA_ARGS__), "the path fits its buffer")

static const char *setting(const char *name, const char *otherwise) {
    const char *value = getenv(name);
    return value != nullptr && *value != '\0' ? value : otherwise;
}

/** True for a word that turns a setting off. */
static bool is_off(const char *word) {
    static const char *const words[] = {"0", "OFF", "off", "false", "FALSE"};
    for (size_t i = 0; i < sizeof words / sizeof *words; i++)
        if (strcmp(word, words[i]) == 0)
            return true;
    return false;
}

static bool is_folder(const char *path) {
    struct stat found;
    return stat(path, &found) == 0 && S_ISDIR(found.st_mode);
}

static bool has_bytes(const char *path) {
    struct stat found;
    return stat(path, &found) == 0 && S_ISREG(found.st_mode) && found.st_size > 0;
}

static bool run(char *const arguments[]) {
    Host_Require(fflush(stdout) == 0, "the output is written");
    return Host_Run(arguments, stdout, nullptr);
}

/** Splits the list into the ABIs of the build. The list is cut up in place. */
static int read_abis(Build *build, char *list) {
    static const char *const known[ABI_COUNT] = {"arm64-v8a", "armeabi-v7a", "x86_64", "x86"};
    char *rest = nullptr;
    for (char *abi = strtok_r(list, " \t\n", &rest); abi != nullptr;
         abi = strtok_r(nullptr, " \t\n", &rest)) {
        size_t found = 0;
        while (found < ABI_COUNT && strcmp(abi, known[found]) != 0)
            found++;
        if (found == ABI_COUNT) {
            (void)fprintf(stderr, "Unsupported Android ABI: %s\n", abi);
            return BAD_USE;
        }
        for (size_t i = 0; i < build->abi_count; i++) {
            if (build->abis[i] == known[found]) {
                (void)fprintf(stderr, "Duplicate Android ABI: %s\n", abi);
                return BAD_USE;
            }
        }
        if (build->profile && strstr(known[found], "64") == nullptr) {
            (void)fprintf(stderr, "The profiler needs a 64 bit ABI: %s\n", abi);
            return BAD_USE;
        }
        build->abis[build->abi_count++] = known[found];
    }
    return build->abi_count > 0 ? 0 : refuse("ABIS must name at least one Android ABI");
}

/** Checks the signing mode and the version it needs. */
static int check_signing(const Build *build) {
    const bool release = strcmp(build->sign, "release") == 0;
    if (!release && strcmp(build->sign, "debug") != 0)
        return refuse(usage);
    if (release && *build->version == '\0')
        return refuse("--sign release needs --version");
    if (strpbrk(build->version, "/ ") != nullptr)
        return refuse("--version must be a plain version string");
    if (release && build->profile)
        return refuse("--profile builds no release");
    return 0;
}

/** Reads the command line into the build. */
static int read_options(Build *build, int argc, char **argv, char *abi_list, size_t room) {
    build->sign = "debug";
    build->version = "";
    const char *abis = "arm64-v8a armeabi-v7a x86_64 x86";
    for (int i = 2; i < argc;) {
        const bool native = strcmp(argv[i], "--native-only") == 0;
        if (native || strcmp(argv[i], "--package-only") == 0) {
            if (build->mode != MODE_FULL)
                return refuse(usage);
            build->mode = native ? MODE_NATIVE : MODE_PACKAGE;
            i++;
            continue;
        }
        if (strcmp(argv[i], "--profile") == 0) {
            build->profile = true;
            i++;
            continue;
        }
        if (i + 1 >= argc)
            return refuse(usage);
        if (strcmp(argv[i], "--out") == 0)
            PATH_OF(build->out, "%s", argv[i + 1]);
        else if (strcmp(argv[i], "--abis") == 0)
            abis = argv[i + 1];
        else if (strcmp(argv[i], "--sign") == 0)
            build->sign = argv[i + 1];
        else if (strcmp(argv[i], "--version") == 0)
            build->version = argv[i + 1];
        else
            return refuse(usage);
        i += 2;
    }
    const int status = check_signing(build);
    if (status != 0)
        return status;
    Host_Require(Com_Format(abi_list, room, "%s", abis), "the ABI list fits its buffer");
    return 0;
}

static int read_key(Build *build) {
    build->key_dir = "";
    if (strcmp(build->sign, "release") != 0)
        return 0;
    build->key_dir = setting("RAGE_ANDROID_KEY_DIR", nullptr);
    if (build->key_dir == nullptr)
        return refuse("--sign release needs RAGE_ANDROID_KEY_DIR (a directory fetched by "
                      "tools/ci/android_signing.c)");
    static const char *const files[] = {"keystore.jks", "alias", "storepass", "keypass"};
    for (size_t i = 0; i < sizeof files / sizeof *files; i++) {
        char path[PATH_ROOM];
        PATH_OF(path, "%s/%s", build->key_dir, files[i]);
        if (!has_bytes(path)) {
            (void)fprintf(stderr, "release key file missing or empty: %s\n", files[i]);
            return BAD_USE;
        }
    }
    return 0;
}

/** True when the NDK says it is the pinned revision. */
static bool pinned_ndk(const char *ndk) {
    char path[PATH_ROOM];
    PATH_OF(path, "%s/source.properties", ndk);
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return false;
    bool found = false;
    char line[256];
    while (!found && fgets(line, sizeof line, file) != nullptr) {
        line[strcspn(line, "\n")] = '\0';
        found = strcmp(line, "Pkg.Revision = " NDK_REVISION) == 0;
    }
    Host_Require(fclose(file) == 0, "the file closes");
    return found;
}

/** The first clang on PATH, which must be the pinned release, and the folder of its tools. */
static int find_clang(Build *build) {
    char folders[PATH_ROOM * 2];
    Host_Require(Com_Format(folders, sizeof folders, "%s", setting("PATH", "")), "PATH fits");
    char clang[PATH_ROOM] = "";
    char *rest = nullptr;
    for (char *folder = strtok_r(folders, ":", &rest); folder != nullptr && *clang == '\0';
         folder = strtok_r(nullptr, ":", &rest)) {
        char candidate[PATH_ROOM];
        PATH_OF(candidate, "%s/clang", folder);
        if (access(candidate, X_OK) == 0 && !is_folder(candidate))
            PATH_OF(clang, "%s", candidate);
    }
    if (*clang == '\0')
        return refuse("clang " LLVM_MAJOR " is not on PATH: run tools/ci/install-llvm.sh");
    char resolved[PATH_MAX];
    Host_Require(realpath(clang, resolved) != nullptr, "the path of clang resolves");
    *strrchr(resolved, '/') = '\0';
    PATH_OF(build->llvm, "%s", resolved);
    char *const version[] = {clang, (char *)"--version", nullptr};
    size_t length = 0;
    char *text = Host_Output(version, nullptr, &length);
    const bool pinned = text != nullptr && strstr(text, "clang version " LLVM_MAJOR ".") != nullptr;
    free(text);
    if (!pinned) {
        (void)fprintf(stderr, "Android builds need clang " LLVM_MAJOR ": %s is another release\n",
                      clang);
        return BAD_USE;
    }
    return 0;
}

/** Checks every setting the build needs, before anything is configured. */
static int read_toolchain(Build *build) {
    const char *sdk = setting("ANDROID_HOME", nullptr);
    if (sdk == nullptr)
        return refuse("set ANDROID_HOME to the Android SDK root");
    char fallback[PATH_ROOM];
    PATH_OF(fallback, "%s/ndk/" NDK_REVISION, sdk);
    PATH_OF(build->ndk, "%s", setting("ANDROID_NDK_HOME", fallback));
    Host_Require(setenv("ANDROID_NDK_HOME", build->ndk, 1) == 0, "the NDK is named");
    if (!pinned_ndk(build->ndk)) {
        (void)fprintf(
            stderr, "Android builds need NDK " NDK_REVISION ": %s is another revision or missing\n",
            build->ndk);
        return BAD_USE;
    }
    return find_clang(build);
}

/** The first line of a file the configure left in the native tree. */
static bool read_line(const char *path, char line[PATH_ROOM]) {
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return false;
    const bool read = fgets(line, PATH_ROOM, file) != nullptr;
    Host_Require(fclose(file) == 0, "the file closes");
    if (read)
        line[strcspn(line, "\n")] = '\0';
    return read;
}

static bool configure(const Build *build, const char *abi, const char *tree) {
    char toolchain[PATH_ROOM];
    char ndk[PATH_ROOM];
    char llvm[PATH_ROOM];
    char target[64];
    char deps[PATH_ROOM];
    const char *shared = setting("FETCHCONTENT_BASE_DIR", "");
    PATH_OF(toolchain, "-DCMAKE_TOOLCHAIN_FILE=%s/cmake/toolchains/android-ndk.cmake", build->root);
    PATH_OF(ndk, "-DANDROID_NDK=%s", build->ndk);
    PATH_OF(llvm, "-DRAGE_LLVM_BIN_DIR=%s", build->llvm);
    PATH_OF(target, "-DANDROID_ABI=%s", abi);
    PATH_OF(deps, "-DFETCHCONTENT_BASE_DIR=%s", shared);
    char *arguments[32] = {(char *)"cmake",
                           (char *)"-S",
                           (char *)build->root,
                           (char *)"-B",
                           (char *)tree,
                           (char *)"-G",
                           (char *)"Ninja",
                           build->profile ? (char *)"-DCMAKE_BUILD_TYPE=RelWithDebInfo"
                                          : (char *)"-DCMAKE_BUILD_TYPE=Release",
                           (char *)"-DBUILD_TESTING=OFF",
                           (char *)"-DRAGE_ANDROID=ON",
                           (char *)"-DRAGE_LINKER=lld",
                           (char *)"-DRAGE_THIN_LTO=ON",
                           toolchain,
                           ndk,
                           llvm,
                           target,
                           (char *)"-DRAGE_DEBUG_SWITCHES=OFF",
                           (char *)"-DRAGE_INSTALL_TEST=OFF",
                           (char *)"-DRAGE_DECOMP_ROM="};
    size_t used = 0;
    while (arguments[used] != nullptr)
        used++;
    if (*shared != '\0') {
        arguments[used++] = deps;
        const char *offline = setting("RAGE_DEPS_OFFLINE", "1");
        if (is_off(offline)) {
            arguments[used++] = (char *)"-DRAGE_DEPS_OFFLINE=OFF";
        } else {
            arguments[used++] = (char *)"-DRAGE_DEPS_OFFLINE=ON";
            arguments[used++] = (char *)"-DFETCHCONTENT_FULLY_DISCONNECTED=ON";
        }
    }
    return run(arguments);
}

static bool copy(const char *flag, const char *from, const char *to) {
    char *const arguments[] = {(char *)"cp", (char *)flag, (char *)from, (char *)to, nullptr};
    return run(arguments);
}

/** Copies the folders of Shimmy that the packaging reads. The assets are optional. */
static bool copy_kit(const char *shimmy, const char *kit) {
    static const char *const folders[] = {"cmake", "android"};
    char path[PATH_ROOM];
    for (size_t i = 0; i < sizeof folders / sizeof *folders; i++) {
        PATH_OF(path, "%s/%s", shimmy, folders[i]);
        if (!copy("-R", path, kit))
            return false;
    }
    PATH_OF(path, "%s/assets", shimmy);
    return !is_folder(path) || copy("-R", path, kit);
}

/** Puts what --package-only needs on another machine into the native tree. */
static bool carry(const char *tree) {
    char path[PATH_ROOM];
    char sdl[PATH_ROOM];
    char shimmy[PATH_ROOM];
    PATH_OF(path, "%s/sdl3-source-dir.txt", tree);
    if (!read_line(path, sdl))
        sdl[0] = '\0';
    PATH_OF(path, "%s/shimmy-source-dir.txt", tree);
    if (!read_line(path, shimmy))
        shimmy[0] = '\0';
    PATH_OF(path, "%s/android-project/app/src/main/java", sdl);
    if (!is_folder(path)) {
        (void)fprintf(stderr, "SDL3 sources not found (%s)\n", sdl);
        return false;
    }
    PATH_OF(path, "%s/cmake/ShimmyAndroidApk.cmake", shimmy);
    if (access(path, F_OK) != 0) {
        (void)fprintf(stderr, "Shimmy not found (%s)\n", shimmy);
        return false;
    }
    char java[PATH_ROOM];
    char kit[PATH_ROOM];
    PATH_OF(java, "%s/sdl3-java/", tree);
    PATH_OF(kit, "%s/shimmy/", tree);
    char *const clear[] = {(char *)"rm", (char *)"-rf", java, kit, nullptr};
    char *const make[] = {(char *)"mkdir", (char *)"-p", java, kit, nullptr};
    if (!run(clear) || !run(make))
        return false;
    PATH_OF(path, "%s/android-project/app/src/main/java/.", sdl);
    if (!copy("-R", path, java) || !copy_kit(shimmy, kit))
        return false;
    char library[PATH_ROOM];
    PATH_OF(library, "%s/libSDL3.so", tree);
    char *const find[] = {(char *)"find", (char *)tree,    (char *)"-name", (char *)"libSDL3.so",
                          (char *)"-not", (char *)"-path", library,         nullptr};
    size_t length = 0;
    char *found = Host_Output(find, nullptr, &length);
    if (found != nullptr)
        found[strcspn(found, "\n")] = '\0';
    const bool copied = found != nullptr && *found != '\0' && copy("--", found, library);
    free(found);
    if (!copied)
        (void)fprintf(stderr, "libSDL3.so not found under %s\n", tree);
    return copied;
}

static bool build_native(const Build *build) {
    for (size_t i = 0; i < build->abi_count; i++) {
        char tree[PATH_ROOM];
        char width[64];
        PATH_OF(tree, "%s-%s", build->native, build->abis[i]);
        PATH_OF(width, "-j%s", build->jobs);
        char *const compile[] = {(char *)"nice", (char *)"cmake",    (char *)"--build", tree,
                                 width,          (char *)"--target", (char *)"main",    nullptr};
        if (!configure(build, build->abis[i], tree) || !run(compile) || !carry(tree))
            return false;
    }
    return true;
}

/** The version of the project() line of the checkout. */
static bool project_version(const char *root, char version[64]) {
    char path[PATH_ROOM];
    PATH_OF(path, "%s/CMakeLists.txt", root);
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return false;
    bool found = false;
    char line[512];
    while (!found && fgets(line, sizeof line, file) != nullptr) {
        const char *word = strncmp(line, "project(", 8) == 0 ? strstr(line, " VERSION ") : nullptr;
        if (word == nullptr)
            continue;
        word += strlen(" VERSION ");
        const size_t length = strspn(word, "0123456789.");
        found = length > 0 && Com_Format(version, 64, "%.*s", (int)length, word);
    }
    Host_Require(fclose(file) == 0, "the file closes");
    return found;
}

static int package(const Build *build) {
    char apk[PATH_ROOM];
    if (strcmp(build->sign, "release") == 0)
        PATH_OF(apk, "%s/MonkeyWars-%s-android-universal.apk", build->out, build->version);
    else
        PATH_OF(apk, "%s/MonkeyWars-debug.apk", build->out);
    char project[64];
    const char *version = build->version;
    if (*version == '\0') {
        if (!project_version(build->root, project)) {
            (void)fprintf(stderr, "no project version in %s/CMakeLists.txt\n", build->root);
            return EXIT_FAILURE;
        }
        version = project;
    }
    char native[PATH_ROOM];
    char abis[128];
    char out[PATH_ROOM];
    char named[128];
    char sign[32];
    char key[PATH_ROOM];
    char strip[PATH_ROOM];
    char script[PATH_ROOM];
    PATH_OF(native, "-DNATIVE_BASE=%s", build->native);
    PATH_OF(abis, "-DABIS=%s", build->abis[0]);
    for (size_t i = 1; i < build->abi_count; i++) {
        const size_t used = strlen(abis);
        Host_Require(Com_Format(abis + used, sizeof abis - used, ";%s", build->abis[i]),
                     "the ABI list fits");
    }
    PATH_OF(out, "-DOUT=%s", apk);
    PATH_OF(named, "-DVERSION=%s", version);
    PATH_OF(sign, "-DSIGN=%s", build->sign);
    PATH_OF(key, "-DKEY_DIR=%s", build->key_dir);
    PATH_OF(strip, "-DSTRIP=%s/llvm-strip", build->llvm);
    PATH_OF(script, "%s/packaging/android/apk.cmake", build->root);
    char *const arguments[] = {(char *)"cmake", native,       abis,   out,    named, sign, key,
                               strip,           build->profile ? (char *)"-DNAMES=ON" : (char *)"-DNAMES=OFF",
                               (char *)"-P",    script,       nullptr};
    if (!run(arguments))
        return EXIT_FAILURE;
    struct stat made;
    if (stat(apk, &made) != 0) {
        (void)fprintf(stderr, "no APK at %s\n", apk);
        return EXIT_FAILURE;
    }
    Host_Require(printf("%s %lld bytes\n", apk, (long long)made.st_size) > 0, "the APK is named");
    return EXIT_SUCCESS;
}

/** Reads the settings of the environment: the build width and the native build trees. */
static int read_settings(Build *build) {
    if (build->mode != MODE_PACKAGE) {
        build->jobs = setting("JOBS", nullptr);
        if (build->jobs == nullptr)
            return refuse("JOBS is unset: set JOBS to the build width every build here takes");
    }
    const char *base = setting("NATIVE_BASE", nullptr);
    if (base != nullptr)
        PATH_OF(build->native, "%s", base);
    else
        PATH_OF(build->native, "%s/native", build->out);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2)
        return refuse(usage);
    Build build = {.mode = MODE_FULL};
    char resolved[PATH_MAX];
    if (realpath(argv[1], resolved) == nullptr)
        return refuse(usage);
    PATH_OF(build.root, "%s", resolved);
    PATH_OF(build.out, "%s/build/android", build.root);
    char list[256];
    int status = read_options(&build, argc, argv, list, sizeof list);
    if (status == 0)
        status = read_key(&build);
    if (status == 0)
        status = read_toolchain(&build);
    if (status == 0)
        status = read_abis(&build, list);
    if (status != 0)
        return status;
    status = read_settings(&build);
    if (status != 0)
        return status;
    char *const make[] = {(char *)"mkdir", (char *)"-p", build.out, nullptr};
    if (!run(make))
        return EXIT_FAILURE;
    if (build.mode != MODE_PACKAGE && !build_native(&build))
        return EXIT_FAILURE;
    return build.mode == MODE_NATIVE ? EXIT_SUCCESS : package(&build);
}
