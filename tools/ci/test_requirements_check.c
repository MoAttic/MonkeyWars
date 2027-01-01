/* SPDX-License-Identifier: GPL-3.0-or-later */
/* requirements_check over written trees: a clean one passes, and each change to it is refused with
 * its own message. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#define main requirements_check_main
#include "requirements_check.c"
#undef main

#define SDL "7f3ae3d57459e59943a4ecfefc8f6277ec6bf540"
#define MOTECH "809cafe19ccdf3bbdb4506971f36aa99d5e10827"
#define BOOT                                                                                       \
    "    runs-on: x\n      apt-get install -y --no-install-recommends ca-certificates git\n"
#define ASK(args) "      packages=$(sh tools/ci/requirements.sh " args ")\n"
#define TAKE "      apt-get install -y --no-install-recommends $packages\n"

enum { TEXT_ROOM = 8192 };

typedef struct {
    const char *path;
    const char *text;
} File;

static const File clean[] = {
    {LIST, "# comment\n\n"
           "bootstrap apt ca-certificates\n"
           "bootstrap apt git\n"
           "llvm toolchain llvm=23\n"
           "llvm apt curl\n"
           "llvm llvm clang\n"
           "llvm llvm clang++\n"
           "ci llvm clang-tidy\n"
           "ci llvm libclang-rt\n"
           "build apt glslang-tools\n"
           "build apt zlib1g-dev\n"
           "build apt mesa-vulkan-drivers # why\n"
           "build apt g++-x\n"
           "build tool cmake\n"
           "build module gtk+-3.0\n"
           "linux-i386 apt mesa-vulkan-drivers:i386\n"
           "linux-i386 apt xvfb\n"
           "linux-arm64 apt libgles-dev:arm64\n"
           "linux-arm64 apt qemu-user\n"
           "smoke apt libc6-dev\n"
           "android toolchain android-ndk=29.0.14206865\n"
           "android toolchain android-platform=android-35\n"
           "android toolchain android-build-tools=35.0.0\n"
           "android apt unzip\n"
           "source dep SDL3=https://example.com/SDL.git@" SDL "\n"
           "source dep MoTech=https://example.com/MoTech.git@" MOTECH "\n"
           "source dep Mods=https://example.com/Mods.git@" SDL "\n"},
    {CI_WORKFLOW, "jobs:\n  test:\n" BOOT ASK("apt build") TAKE ASK("llvm ci") TAKE
     "  build-linux-arm64:\n" BOOT ASK("apt build linux-arm64") TAKE},
    {RELEASE_WORKFLOW, "jobs:\n"
                       "  build-linux:\n" BOOT ASK("apt build") TAKE
     "  build-linux-i386:\n" BOOT ASK("apt build linux-i386") TAKE
     "  build-windows:\n" BOOT ASK("apt build") TAKE "  build-windows-x86:\n" BOOT ASK("apt build")
         TAKE "  build-android:\n" BOOT ASK("apt android") TAKE
     "      ndk;29.0.14206865 platforms;android-35 build-tools;35.0.0\n"
     "      key: android-sdk-v1-p35-bt35.0.0-ndk29.0.14206865\n"},
    {WIKI_WORKFLOW, "jobs:\n  mirror:\n" BOOT},
    {"tools/ci/install-llvm.sh", "version=23\n"
                                 "# apt-get install -y commented-out\n"
                                 "fetch_packages=$(sh \"$here/requirements.sh\" apt llvm)\n"
                                 "apt-get install -y $fetch_packages\n"
                                 "packages=$(sh \"$here/requirements.sh\" llvm llvm)\n"
                                 "apt-get -q install -y $packages >&2; true\n"},
    {"tools/ci/install-smoke.sh", "packages=$(sh \"$here/tools/ci/requirements.sh\" apt smoke)\n"
                                  "apt-get install -y \\\n    $packages\n"
                                  "apt-get install -y \"$pkgs\"/monkeywars_*_amd64.deb\n"},
    {"tools/ci/require-llvm.sh", "RAGE_LLVM_MAJOR=23\n"},
    {"tools/ci/android.sh", "ndk/29.0.14206865 platforms/android-35 build-tools/35.0.0\n"},
    {"docs/Building.md", "apt install $(sh tools/ci/requirements.sh apt build linux-i386)\n"},
    {"CMakeLists.txt", "set(RAGE_REQUIRED_CLANG_MAJOR 23)\n"},
    {"cmake/deps.cmake", "rage_dep(SDL3 https://example.com/SDL.git " SDL ")\n"},
    {"cmake/sdl3.cmake", ""},
    {"cmake/install.cmake", ""},
    {"cmake/moa.cmake", "    rage_dep(Mods https://example.com/Mods.git " SDL "\n"
                        "    rage_dep(Mods \"${server}/Mods.git\" " MOTECH "\n"},
    {"cmake/shaders.cmake", "find_program(GLSLANG_VALIDATOR glslangValidator REQUIRED)\n"},
    {"cmake/motech.cmake", "set(MOTECH_GIT_URL \"https://example.com/MoTech.git\")\n"
                           "set(MOTECH_GIT_TAG \"" MOTECH "\")\n"},
    {"cmake/toolchains/android-ndk.cmake", "set(RAGE_ANDROID_LLVM_MAJOR 23)\n"
                                           "set(RAGE_ANDROID_NDK_REVISION 29.0.14206865)\n"},
    {"packaging/android/android_build.c",
     "#define LLVM_MAJOR \"23\"\n#define NDK_REVISION \"29.0.14206865\"\n"},
};

static const char *const folders[] = {
    ".github",   ".github/workflows", "tools", "tools/ci",   "docs", "cmake", "cmake/toolchains",
    "packaging", "packaging/android", "build", "transcripts"};

static char errors_path[PATH_ROOM];
static char root[PATH_ROOM];

static const char *at_root(const char *path) {
    static char full[PATH_ROOM];
    Test_Check(Com_Format(full, sizeof full, "%s/%s", root, path), path);
    return full;
}

static void write_tree(void) {
    for (size_t i = 0; i < COUNT(clean); i++)
        tool_test_text(at_root(clean[i].path), clean[i].text);
}

static const char *check(int *status) {
    char *argv[] = {(char *)"requirements_check", root, nullptr};
    return tool_test_errors(requirements_check_main, 2, argv, errors_path, status);
}

static void passes(const char *what) {
    int status = 0;
    const char *text = check(&status);
    if (status != EXIT_SUCCESS)
        (void)fputs(text, stderr);
    Test_Check(status == EXIT_SUCCESS && *text == '\0', what);
}

static void refused(const char *says) {
    int status = 0;
    const char *text = check(&status);
    if (strstr(text, says) == nullptr)
        (void)fputs(text, stderr);
    Test_Check(status == EXIT_FAILURE && strstr(text, says) != nullptr, says);
}

/** The clean tree with from of one file replaced by to, or to appended when from is null. */
static void changed(const char *path, const char *from, const char *to, const char *says) {
    const char *text = nullptr;
    for (size_t i = 0; i < COUNT(clean); i++)
        if (strcmp(clean[i].path, path) == 0)
            text = clean[i].text;
    Test_Check(text != nullptr, path);
    const char *at = from == nullptr ? text + strlen(text) : strstr(text, from);
    Test_Check(at != nullptr, says);
    char out[TEXT_ROOM];
    Test_Check(Com_Format(out, sizeof out, "%.*s%s%s", (int)(at - text), text, to,
                          at + (from == nullptr ? 0 : strlen(from))),
               says);
    tool_test_text(at_root(path), out);
    refused(says);
    tool_test_text(at_root(path), text);
}

/** One more file in the clean tree: refused with says, or passing when says is null. */
static void extra(const char *path, const char *text, const char *says) {
    tool_test_text(at_root(path), text);
    if (says == nullptr)
        passes(path);
    else
        refused(says);
    Test_Check(remove(at_root(path)) == 0, path);
}

static void check_schema(void) {
    static const char *const lines[][2] = {
        {"build apt", "expected role kind item"},
        {"build apt cmake extra", "expected role kind item"},
        {"build pip cmake", "unknown kind"},
        {"Build apt cmake", "bad role"},
        {"build apt Cmake", "bad package name"},
        {"build apt cmake:armhf", "bad package name"},
        {"build apt glslang-tools", "listed twice"},
        {"build apt cmake\r", "CR line ending"},
        {"build\tapt cmake", "a tab or a character outside ASCII"},
        {"build apt cm\xc3\xa9", "a tab or a character outside ASCII"},
        {"build llvm lldb", "unknown LLVM tool"},
        {"build toolchain llvm", "expected name=version"},
        {"build toolchain llvm=24", "pinned twice"},
        {"build dep SDL2=https://example.com/SDL.git@main", "expected name=repository@commit"},
        {"build dep SDL2=https://example.com/SDL.git@abc", "expected name=repository@commit"},
        {"build tool", "expected role kind item"},
        {"build tool cmake,ninja", "bad tool or module name"},
        {"build module a/b", "bad tool or module name"},
        {"build module zlib\nbuild module zlib", "listed twice"},
    };
    for (size_t i = 0; i < COUNT(lines); i++) {
        char line[ITEM_ROOM];
        Test_Check(Com_Format(line, sizeof line, "%s\n", lines[i][0]), lines[i][1]);
        changed(LIST, nullptr, line, lines[i][1]);
    }
    changed(LIST, "llvm toolchain llvm=23\n", "", "no llvm toolchain pin");
    changed(LIST, nullptr, "build apt cmake", "no line ending on the last line");
}

/** Each package once, in list order, with the LLVM major in the carrier names. */
static void check_resolve(void) {
    Test_Check(chdir(root) == 0, "the tree opens");
    for (int i = 0; i < PATTERNS; i++)
        Test_Check(regcomp(&patterns[i], expressions[i], REG_EXTENDED) == 0, expressions[i]);
    entry_count = 0;
    Test_Check(parse_list(), "the clean list parses");
    static Set out;
    resolve("llvm", "llvm", &out);
    resolve("llvm", "ci", &out);
    Test_Check(out.count == 3 && strcmp(out.items[0], "clang-23") == 0 &&
                   strcmp(out.items[1], "clang-tidy-23") == 0 &&
                   strcmp(out.items[2], "libclang-rt-23-dev") == 0,
               "the LLVM packages are versioned and listed once");
    for (int i = 0; i < PATTERNS; i++)
        regfree(&patterns[i]);
}

static void check_installs_and_roles(void) {
    extra("tools/x.sh", "apt-get install -y cmake ninja-build\n",
          "tools/x.sh: inline package list: cmake ninja-build ");
    extra("tools/x.sh", "apt-get install -y \\\n    cmake\n", "inline package list: cmake ");
    extra("tools/x.sh", "apt-get install -y ca-certificates git\n", "inline package list");
    extra("packaging/x", "aptitude -y install cmake\n", "packaging/x: inline package list");
    extra("tools/x.sh", "packages=cmake\n", "a package list that does not come from");
    extra("tools/ci/test_x.sh", "apt-get install -y cmake\n", nullptr);
    extra("build/x.sh", "apt-get install -y cmake\n", nullptr);
    extra("transcripts/x.sh", "apt-get install -y cmake\n", nullptr);
    changed(WIKI_WORKFLOW, "--no-install-recommends ca-certificates git", "$packages",
            "1 jobs but 0 bootstrap installs");
    changed(CI_WORKFLOW, "llvm ci", "llvm ci nosuch", "asked for but not listed: llvm nosuch");
    changed(LIST, nullptr, "idle apt cmake\n", "listed but never installed: apt idle");
    changed("docs/Building.md", "linux-i386", "nosuch", "names an unknown role: apt nosuch");
    changed("docs/Building.md", "requirements.sh", "other.sh", "does not install from");
}

static void check_jobs_cruft_and_pins(void) {
    changed("cmake/shaders.cmake", "REQUIRED", "", "no longer needs glslangValidator");
    changed(LIST, "build apt glslang-tools\n", "build apt cmake\n",
            "job test does not install glslang-tools");
    changed(CI_WORKFLOW, "apt build", "apt build linux-i386",
            "job test installs mesa-vulkan-drivers:i386");
    changed(LIST, "linux-arm64 apt qemu-user\n", "linux-arm64 apt cmake\n",
            "job build-linux-arm64 does not install qemu-user");
    changed(LIST, "linux-i386 apt xvfb\n", "linux-i386 apt cmake\n",
            "job build-linux-i386 does not install xvfb");
    changed(LIST, nullptr, "build apt gcc\n", "gcc is cruft");
    changed("CMakeLists.txt", "23", "22", "does not say set(RAGE_REQUIRED_CLANG_MAJOR 23");
    changed("packaging/android/android_build.c", "29.0", "28.0",
            "does not say #define NDK_REVISION");
    changed("tools/ci/android.sh", "ndk/29", "ndk/28", "ndk is 28.0.14206865");
    changed("tools/ci/android.sh", "platforms/android-35", "", "names no platforms");
    changed(RELEASE_WORKFLOW, "p35-bt", "p34-bt", "does not say key: android-sdk-v1-p35");
    changed("cmake/deps.cmake", "7f3a", "0000", "CMake pins a source");
    changed("cmake/motech.cmake", "809c", "0000", "pins a source CMake does not: MoTech=");
    changed("cmake/moa.cmake", "7f3a", "0000", "pins a source CMake does not: Mods=");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(Com_Format(errors_path, sizeof errors_path, "%s/errors", argv[1]) &&
                   Com_Format(root, sizeof root, "%s/tree", argv[1]),
               "the text fits its buffer");
    tool_test_folder(root);
    for (size_t i = 0; i < COUNT(folders); i++)
        tool_test_folder(at_root(folders[i]));
    write_tree();
    passes("the clean tree passes");
    check_schema();
    check_resolve();
    check_installs_and_roles();
    check_jobs_cruft_and_pins();
    return EXIT_SUCCESS;
}
