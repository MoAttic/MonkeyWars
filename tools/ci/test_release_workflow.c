/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One LLVM major (23) and one Android NDK revision are named the same way everywhere, no GCC or
 * MSVC preset or install is left, and every workflow job that builds installs LLVM 23 first. The
 * test reads the files of the checkout given to it and runs nothing. */
#include "qcommon/com_format.h"
#include "qcommon/com_json.h"
#include "test_check.h"

#include <regex.h>
#include <string.h>
#include <unistd.h>

enum { TEXT_ROOM = 1 << 20, LINE_ROOM = 8192, NAME_ROOM = 64, JOB_ROOM = 64 };

#define NDK "29.0.14206865"
#define CI_WORKFLOW ".github/workflows/ci.yml"
#define RELEASE_WORKFLOW ".github/workflows/release.yml"
#define WIKI_WORKFLOW ".github/workflows/wiki.yml"
#define REQUIREMENTS "tools/ci/requirements.txt"
#define JOB_LINE "^  [a-z][a-z0-9-]*:$"

static int failures;

static void bad(const char *file, const char *what) {
    (void)fprintf(stderr, "release-workflow: %s: %s\n", file, what);
    failures++;
}

/** The text of a file of the checkout. It lasts until the next call for the same slot. */
static const char *read_file(const char *path, char *text) {
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, path);
    const size_t length = fread(text, 1, TEXT_ROOM - 1, file);
    Test_Check(!ferror(file) && length < TEXT_ROOM - 1 && fclose(file) == 0, path);
    text[length] = '\0';
    return text;
}

/** Copies the line at *at into line and steps past it. False at the end of the text. */
static bool next_line(const char **at, char line[LINE_ROOM]) {
    if (**at == '\0')
        return false;
    const size_t length = strcspn(*at, "\n");
    Test_Check(length < LINE_ROOM, "a line fits");
    memcpy(line, *at, length);
    line[length] = '\0';
    *at += length + ((*at)[length] == '\n' ? 1 : 0);
    return true;
}

static bool matches(const char *line, const char *pattern, regmatch_t *found) {
    regex_t compiled;
    Test_Check(regcomp(&compiled, pattern, REG_EXTENDED) == 0, pattern);
    const bool hit = regexec(&compiled, line, found == nullptr ? 0 : 1, found, 0) == 0;
    regfree(&compiled);
    return hit;
}

/** Whether a line of the text matches the pattern, as grep -E reads it. */
static bool holds(const char *text, const char *pattern) {
    char line[LINE_ROOM];
    while (next_line(&text, line))
        if (matches(line, pattern, nullptr))
            return true;
    return false;
}

static void need(const char *path, const char *pattern, const char *what) {
    static char text[TEXT_ROOM];
    if (!holds(read_file(path, text), pattern))
        bad(path, what);
}

static void refuse(const char *path, const char *pattern, const char *what) {
    static char text[TEXT_ROOM];
    if (holds(read_file(path, text), pattern))
        bad(path, what);
}

/** Fills block with the lines of one job of a workflow. */
static bool job_block(const char *text, const char *job, char *block) {
    char head[NAME_ROOM + 4];
    Test_Check(Com_Format(head, sizeof head, "  %s:", job), job);
    char line[LINE_ROOM];
    size_t used = 0;
    bool on = false;
    block[0] = '\0';
    while (next_line(&text, line)) {
        if (strcmp(line, head) == 0) {
            on = true;
        } else if (on && matches(line, JOB_LINE, nullptr)) {
            break;
        } else if (on) {
            Test_Check(Com_Format(block + used, TEXT_ROOM - used, "%s\n", line), job);
            used += strlen(block + used);
        }
    }
    return used > 0;
}

static void pinned_versions(void) {
    static const struct {
        const char *path, *pattern, *what;
    } needs[] = {
        {"CMakeLists.txt", "set\\(RAGE_REQUIRED_CLANG_MAJOR 23\\)", "RAGE_REQUIRED_CLANG_MAJOR 23"},
        {"CMakeLists.txt", "FATAL_ERROR \"MonkeyWars builds only with Clang",
         "the fatal error for another compiler"},
        {"CMakeLists.txt", "rage_compiler_id STREQUAL \"Clang\"", "the Clang identity check"},
        {"CMakeLists.txt", "rage_compiler_major STREQUAL RAGE_REQUIRED_CLANG_MAJOR",
         "the major version check"},
        {"tools/ci/install-llvm.sh", "^version=23$", "version=23"},
        {"tools/ci/require-llvm.sh", "^RAGE_LLVM_MAJOR=23$", "RAGE_LLVM_MAJOR=23"},
        {REQUIREMENTS, "^llvm toolchain llvm=23$", "llvm toolchain llvm=23"},
        {"tools/ci/ci.sh", "require-llvm\\.sh", "the require-llvm.sh check"},
        {"tools/ci/android.sh", "require-llvm\\.sh", "the require-llvm.sh check"},
        {"packaging/android/android_build.c", "^#define LLVM_MAJOR \"23\"$", "LLVM_MAJOR 23"},
        {"cmake/toolchains/android-ndk.cmake", "set\\(RAGE_ANDROID_LLVM_MAJOR 23\\)",
         "RAGE_ANDROID_LLVM_MAJOR 23"},
        {"packaging/android/android_build.c", "^#define NDK_REVISION \"" NDK "\"$",
         "NDK_REVISION " NDK},
        {"cmake/toolchains/android-ndk.cmake", "set\\(RAGE_ANDROID_NDK_REVISION " NDK "\\)",
         "RAGE_ANDROID_NDK_REVISION " NDK},
        {REQUIREMENTS, "^android toolchain android-ndk=" NDK "$",
         "android toolchain android-ndk=" NDK},
        {"cmake/toolchains/android-ndk.cmake", "-Qunused-arguments", "the unused argument guard"},
    };
    for (size_t i = 0; i < sizeof needs / sizeof *needs; i++)
        need(needs[i].path, needs[i].pattern, needs[i].what);
}

/** Every NDK revision a file names is the pinned one. */
static void one_ndk(const char *path) {
    static char text[TEXT_ROOM];
    const char *at = read_file(path, text);
    char line[LINE_ROOM];
    while (next_line(&at, line)) {
        regmatch_t found;
        for (const char *rest = line; matches(rest, "ndk[;/][0-9]+\\.[0-9]+\\.[0-9]+", &found);
             rest += found.rm_eo) {
            const char *revision = rest + found.rm_so + 4;
            const size_t length = (size_t)(found.rm_eo - found.rm_so - 4);
            if (length != strlen(NDK) || strncmp(revision, NDK, length) != 0)
                bad(path, "another NDK revision");
        }
    }
}

static const char *string_of(const Com_Json *value) {
    size_t length = 0;
    return Com_JsonGetString(value, &length);
}

static void presets(void) {
    static char text[TEXT_ROOM];
    const char *path = "CMakePresets.json";
    refuse(path, "gcc|msvc|\"cl\"|macos", "a GCC, MSVC or macOS preset");
    read_file(path, text);
    Com_Json *document = Com_JsonParse(text, strlen(text));
    Test_Check(document != nullptr, "CMakePresets.json parses");
    const Com_Json *list = Com_JsonMember(document, "configurePresets");
    static const char *const names[] = {
        "linux-x86_64-release",   "linux-i386-release",   "android-arm64-release",
        "linux-arm64-tiny-release",
        "android-armv7-release",  "android-x86_64-release", "android-x86-release",
        "windows-x86_64-release", "windows-i686-release"};
    bool named[sizeof names / sizeof *names] = {false};
    size_t clang = 0;
    for (size_t i = 0; i < Com_JsonSize(list); i++) {
        const Com_Json *preset = Com_JsonAt(list, i);
        const char *name = string_of(Com_JsonMember(preset, "name"));
        for (size_t n = 0; name != nullptr && n < sizeof names / sizeof *names; n++)
            named[n] = named[n] || strcmp(name, names[n]) == 0;
        const char *compiler = string_of(
            Com_JsonMember(Com_JsonMember(preset, "cacheVariables"), "CMAKE_C_COMPILER"));
        if (compiler != nullptr && strcmp(compiler, "clang") != 0)
            bad(path, "a C compiler other than clang");
        clang += compiler != nullptr ? 1 : 0;
    }
    if (clang == 0)
        bad(path, "no preset names its C compiler");
    for (size_t n = 0; n < sizeof names / sizeof *names; n++)
        if (!named[n])
            bad(path, names[n]);
    Com_JsonFree(document);
}

static void no_other_compiler(void) {
    refuse("cmake/game.cmake", "RAGE_ANDROID_UNIT_GCC|RAGE_HOST_GCC", "a host GCC variable");
    refuse("cmake/game.cmake", "find_program\\([A-Za-z_]+ gcc", "a find_program for gcc");
    refuse("cmake/host_tool.cmake", "NAMES[^)]*(^| )(cc|gcc)( |$)", "a cc or gcc host tool compiler");
    refuse("cmake/tools/release_audit.c", "\"--defined-only\", \"--\"",
           "a \"--\" before the path (llvm-nm 23 rejects it)");
    refuse("cmake/toolchains/android-ndk.cmake", "toolchains/llvm/prebuilt/[^\"]*/bin/clang",
           "the NDK bundled clang");
    refuse("packaging/android/android_build.c", "prebuilt/linux-x86_64/bin",
           "a tool taken from the NDK");
    static const char *const installers[] = {CI_WORKFLOW, RELEASE_WORKFLOW, REQUIREMENTS,
                                             "tools/ci/install-smoke.sh"};
    for (size_t i = 0; i < sizeof installers / sizeof *installers; i++) {
        refuse(installers[i],
               "(^|[ ])(gcc|g\\+\\+|gcc-multilib|g\\+\\+-multilib|build-essential)([ \\]|$)",
               "a GCC compiler install");
        refuse(installers[i], "need=\"\\$need g(cc|\\+\\+)\"", "a GCC compiler install");
    }
    static const char *const debian[] = {"tools/ci/install-llvm.sh", "tools/ci/install-smoke.sh",
                                         "tools/ci/windows-i686.sh", "tools/ci/windows-x64.sh",
                                         "tools/ci/android-sdk.sh",  REQUIREMENTS,
                                         "tools/ci/requirements.sh", "docs/Building.md"};
    for (size_t i = 0; i < sizeof debian / sizeof *debian; i++)
        refuse(debian[i], "[Uu]buntu", "an Ubuntu reference");
}

/** Only the mingw-w64 runtime packages (64-bit and 32-bit) may carry a gcc name. */
static void mingw_packages(void) {
    static const char *const allowed[] = {"g++-mingw-w64-i686", "g++-mingw-w64-x86-64",
                                          "gcc-mingw-w64-i686", "gcc-mingw-w64-x86-64"};
    static char text[TEXT_ROOM];
    const char *at = read_file(REQUIREMENTS, text);
    bool seen[4] = {false};
    char line[LINE_ROOM];
    while (next_line(&at, line)) {
        regmatch_t found;
        for (const char *rest = line; matches(rest, "(gcc|g\\+\\+)-mingw-w64[a-z0-9-]*", &found);
             rest += found.rm_eo) {
            const size_t length = (size_t)(found.rm_eo - found.rm_so);
            size_t i = 0;
            while (i < 4 && (strlen(allowed[i]) != length ||
                             strncmp(rest + found.rm_so, allowed[i], length) != 0))
                i++;
            if (i == 4)
                bad(REQUIREMENTS, "another mingw-w64 package");
            else
                seen[i] = true;
        }
    }
    if (!seen[0] || !seen[1] || !seen[2] || !seen[3])
        bad(REQUIREMENTS, "a mingw-w64 package is missing");
}

static void release_jobs(void) {
    static char text[TEXT_ROOM], block[TEXT_ROOM];
    read_file(RELEASE_WORKFLOW, text);
    /* Every job that builds installs LLVM 23 through the one script, before it builds. */
    need(CI_WORKFLOW, "sh tools/ci/install-llvm\\.sh$", "install-llvm.sh in ci.yml");
    static const char *const builds[] = {"build-linux",       "build-linux-i386", "build-windows",
                                         "build-windows-x86", "build-android-abi", "package-android"};
    for (size_t i = 0; i < sizeof builds / sizeof *builds; i++)
        if (!job_block(text, builds[i], block) ||
            !holds(block, "sh tools/ci/install-llvm\\.sh$"))
            bad(builds[i], "the job does not run tools/ci/install-llvm.sh");
    refuse(RELEASE_WORKFLOW, "LLVM_VERSION|install-llvm\\.sh +[0-9]",
           "an LLVM version other than the pin");
    /* The unit tests of the 64-bit Linux job run clang-tidy. */
    if (!job_block(text, "build-linux", block) || !holds(block, "requirements\\.sh llvm ci"))
        bad("build-linux", "the job does not install clang-tidy");
    /* Releases run on GitHub. Another server has no runner for these jobs and must skip them. */
    if (!job_block(text, "prepare", block) ||
        !holds(block, "^    if: github\\.server_url == 'https://github\\.com'$"))
        bad("prepare", "the job is not limited to github.com");
    /* Only the pinned, checksummed GitHub CLI verifies and publishes. */
    static const char *const publish[] = {"GH_CLI_SHA256: [0-9a-f]{64}$",
                                          "sha256sum --strict -c -$",
                                          "gh attestation verify --help"};
    Test_Check(job_block(text, "release", block), "release.yml has a release job");
    for (size_t i = 0; i < sizeof publish / sizeof *publish; i++)
        if (!holds(block, publish[i]))
            bad("release", publish[i]);
}

static void release_triggers(void) {
    /* One release runs at a time. A newer push waits behind it and never cancels it or one waiting.
     * A push to main publishes the next patch of the project version as the latest release, and a
     * push with no product commit since the previous release publishes nothing. */
    static const char *const lines[] = {
        "^    branches: \\[main\\]$",
        "^    tags: \\['v\\*'\\]$",
        "^  workflow_dispatch:$",
        "^  group: release-main$",
        "^  cancel-in-progress: false$",
        "^  queue: max$",
        "release_tag=\"v\\$\\{base\\}\\.\\$\\(\\(patch \\+ 1\\)\\)\"",
        "release_tag=\"v\\$\\{base\\}\\.0\"",
        "gh release list --exclude-pre-releases --limit 1 ",
        "range=\"\\$\\{prev_tag\\}\\.\\.HEAD\"",
        "gh release create \"\\$RELEASE_TAG\" --target \"\\$GITHUB_SHA\" --latest ",
        "^  GIT_CONFIG_KEY_0: safe\\.directory$",
    };
    for (size_t i = 0; i < sizeof lines / sizeof *lines; i++)
        need(RELEASE_WORKFLOW, lines[i], lines[i]);
    refuse(RELEASE_WORKFLOW, "[Nn]ightly", "a rolling nightly release");
    refuse(RELEASE_WORKFLOW, "--prerelease|PRERELEASE|outputs\\.prerelease", "a prerelease path");
    refuse(REQUIREMENTS, "^publish apt gh( |$)", "the Debian gh in the publish role");
}

/** The names of the jobs below jobs: of a workflow. */
static size_t job_names(const char *text, char names[JOB_ROOM][NAME_ROOM]) {
    char line[LINE_ROOM];
    bool on = false;
    size_t count = 0;
    while (next_line(&text, line)) {
        if (strcmp(line, "jobs:") == 0) {
            on = true;
        } else if (on && matches(line, JOB_LINE, nullptr)) {
            Test_Check(count < JOB_ROOM && Com_Format(names[count], NAME_ROOM, "%.*s",
                                                      (int)(strlen(line) - 3), line + 2),
                       line);
            count++;
        }
    }
    return count;
}

static void ci_triggers(void) {
    static char text[TEXT_ROOM], block[TEXT_ROOM];
    static char names[JOB_ROOM][NAME_ROOM];
    /* Every push to main runs the gate, and a newer push never cancels the one that runs. */
    static const char *const lines[] = {
        "^  push:$",
        "^    branches: \\[main\\]$",
        "^  cancel-in-progress: \\$\\{\\{ github\\.event_name == 'pull_request' \\}\\}$",
        "^  GIT_CONFIG_KEY_0: safe\\.directory$",
    };
    for (size_t i = 0; i < sizeof lines / sizeof *lines; i++)
        need(CI_WORKFLOW, lines[i], lines[i]);
    /* Another server mirrors main and has no runner for these jobs, so it must skip each one. */
    read_file(CI_WORKFLOW, text);
    const size_t jobs = job_names(text, names);
    for (size_t i = 0; i < jobs; i++)
        if (!job_block(text, names[i], block) ||
            !holds(block, "^    if: github\\.server_url == 'https://github\\.com'$"))
            bad(names[i], "the job is not limited to github.com");
}

/** Whether the container of a job is Debian trixie. */
static bool trixie_container(const char *block) {
    char line[LINE_ROOM];
    bool container = false;
    while (next_line(&block, line)) {
        if (strcmp(line, "    container:") == 0)
            container = true;
        else if (container && strncmp(line, "      image:", 12) == 0)
            return strcmp(line, "      image: debian:trixie") == 0;
        else if (container && strncmp(line, "      ", 6) != 0)
            container = false;
    }
    return false;
}

/** Every job of a workflow runs in a debian:trixie container, with no Ubuntu image and no sudo. */
static void debian_only(const char *path) {
    static char text[TEXT_ROOM], block[TEXT_ROOM];
    static char names[JOB_ROOM][NAME_ROOM];
    read_file(path, text);
    const size_t jobs = job_names(text, names);
    if (jobs == 0)
        bad(path, "no jobs");
    for (size_t i = 0; i < jobs; i++)
        if (!job_block(text, names[i], block) || !trixie_container(block))
            bad(path, names[i]);
    size_t containers = 0;
    char line[LINE_ROOM];
    for (const char *at = text; next_line(&at, line);)
        containers += strcmp(line, "      image: debian:trixie") == 0 ? 1 : 0;
    if (containers != jobs)
        bad(path, "the debian:trixie containers do not count the jobs");
    refuse(path, "(image|container):[[:space:]]*ubuntu|ubuntu:[0-9]", "an Ubuntu container");
    refuse(path, "(^|[^a-z-])sudo ", "sudo (the jobs run as root in the container)");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2 && chdir(argv[1]) == 0, "the checkout is given");
    pinned_versions();
    one_ndk("tools/ci/android.sh");
    one_ndk(RELEASE_WORKFLOW);
    presets();
    no_other_compiler();
    mingw_packages();
    release_jobs();
    release_triggers();
    ci_triggers();
    debian_only(CI_WORKFLOW);
    debian_only(RELEASE_WORKFLOW);
    debian_only(WIKI_WORKFLOW);
    Test_Check(failures == 0, "the workflows name one toolchain");
    return 0;
}
