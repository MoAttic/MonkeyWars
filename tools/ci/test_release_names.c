/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The release names of tags and asset sets. No program runs. Takes a work folder. */
#include "tool_test.h"

#define main release_names_main
#include "release_names.c"
#undef main

enum { ARGUMENTS = 16 };

/** Runs the tool on words ended by NULL, and checks its status and its output or refusal. */
static void expect(int status, const char *text, const char *const *words) {
    char *argv[ARGUMENTS] = {(char *)"release_names"};
    int argc = 1;
    while (words[argc - 1] != nullptr) {
        Test_Check(argc < ARGUMENTS - 1, text);
        argv[argc] = (char *)words[argc - 1];
        argc++;
    }
    char said[2048];
    int got = 0;
    tool_test_capture(release_names_main, argc, argv, "said",
                      status == EXIT_SUCCESS ? stdout : stderr, said, sizeof said, &got);
    Test_Check(got == status, text);
    Test_Check(status == EXIT_SUCCESS ? strcmp(said, text) == 0 : strstr(said, text) != nullptr,
               text);
}

#define EXPECT(status, text, ...)                                                                  \
    expect(status, text, (const char *const[]){__VA_ARGS__, nullptr})

static void tags(void) {
    static const char *const releases[] = {"v1.2.3", "v0.0.0", "v10.20.30-beta.1"};
    for (size_t i = 0; i < sizeof releases / sizeof *releases; i++) {
        EXPECT(0, "false\n", "prerelease", releases[i]);
    }
    EXPECT(0, "true\n", "prerelease", "nightly");
    EXPECT(0, "true\n", "prerelease", "nightly-20260101");
    EXPECT(0, "true\n", "prerelease", "nightly-20240229");
    EXPECT(0, "1.2.3-beta.1\n", "version", "v1.2.3-beta.1");
    EXPECT(0, "nightly\n", "version", "nightly");
    EXPECT(0, "MonkeyWars 1.2.3\n", "title", "v1.2.3");
    EXPECT(0, "MonkeyWars nightly-20260101\n", "title", "nightly-20260101");
    static const char *const refused[] = {"1.2.3",        "v1.2",         "v01.2.3",
                                          "v1.2.3-beta",  "v1.2.3-beta.0", "v1.2.3-Beta.1",
                                          "v1.2.3.4",     "nightly-2026",  "weekly"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; i++) {
        EXPECT(2, "is not a release tag", "version", refused[i]);
    }
    EXPECT(2, "names no real date", "prerelease", "nightly-20250229");
    EXPECT(2, "names no real date", "prerelease", "nightly-20261301");
    EXPECT(2, "usage:", "version");
    EXPECT(2, "usage:", "version", "v1.2.3", "v1.2.4");
    EXPECT(2, "usage:", "publish", "v1.2.3");
}

#define LINUX "MonkeyWars-1.0.0-linux-x86_64.tar.gz"
#define WINDOWS "MonkeyWars-1.0.0-windows-x64.zip"
#define ANDROID "MonkeyWars-1.0.0-android-universal.apk"

static void sets(void) {
    EXPECT(0,
           "android\tuniversal\t" ANDROID "\n"
           "linux\tx86_64\tMonkeyWars-1.0.0-linux-x86_64.AppImage\n"
           "linux\tx86_64\tMonkeyWars-1.0.0-linux-x86_64.run\n"
           "linux\tx86_64\t" LINUX "\n"
           "windows\tx64\t" WINDOWS "\n"
           "windows\tx86_64\tMonkeyWars-1.0.0-windows-x86_64.exe\n",
           "check-set", "1.0.0", WINDOWS, "MonkeyWars-1.0.0-windows-x86_64.exe", LINUX,
           "MonkeyWars-1.0.0-linux-x86_64.run", ANDROID, "MonkeyWars-1.0.0-linux-x86_64.AppImage");
    EXPECT(0,
           "android\tarm64\tMonkeyWars-1.0.0-beta.1-android-arm64.apk\n"
           "linux\tarmv7\tMonkeyWars-1.0.0-beta.1-linux-armv7.zip\n"
           "windows\ti686\tMonkeyWars-1.0.0-beta.1-windows-i686.msi\n",
           "check-set", "1.0.0-beta.1", "MonkeyWars-1.0.0-beta.1-linux-armv7.zip",
           "MonkeyWars-1.0.0-beta.1-windows-i686.msi", "MonkeyWars-1.0.0-beta.1-android-arm64.apk");
    EXPECT(2, "usage:", "check-set");
    EXPECT(2, "the linux installer is missing", "check-set", "1.0.0");
    EXPECT(2, "the windows installer is missing", "check-set", "1.0.0", LINUX, ANDROID);
    EXPECT(2, "the android installer is missing", "check-set", "1.0.0", LINUX, WINDOWS);
    EXPECT(2, "is not version 1.0.1", "check-set", "1.0.1", LINUX, WINDOWS, ANDROID);
    EXPECT(2, "two windows x86_64 zip assets", "check-set", "1.0.0", LINUX, WINDOWS, ANDROID,
           "MonkeyWars-1.0.0-windows-x86_64.zip");
    EXPECT(2, "two windows x86 standalone assets", "check-set", "1.0.0", LINUX, ANDROID,
           "MonkeyWars-1.0.0-windows-x86.exe", "MonkeyWars-1.0.0-windows-i386.msi");
    EXPECT(2, "the linux AppImage needs its tar.gz", "check-set", "1.0.0", WINDOWS, ANDROID,
           "MonkeyWars-1.0.0-linux-x86_64.AppImage");
    EXPECT(2, "android does not allow", "check-set", "1.0.0",
           "MonkeyWars-1.0.0-android-universal.zip");
    EXPECT(2, "linux does not allow", "check-set", "1.0.0", "MonkeyWars-1.0.0-linux-mips.zip");
    static const char *const strangers[] = {
        "Other-1.0.0-linux-x86_64.zip",     "MonkeyWars-linux-x86_64.zip",
        "MonkeyWars-1.0.0-macos-arm64.zip", "MonkeyWars-1.0.0-linux-X86.zip",
        "MonkeyWars-1.0.0-linux-x86_64",    "MonkeyWars-1.0.0-linux-x86_64.7z",
        "SHA256SUMS"};
    for (size_t i = 0; i < sizeof strangers / sizeof *strangers; i++) {
        EXPECT(2, "asset\n", "check-set", "1.0.0", strangers[i]);
    }
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    tags();
    sets();
    return 0;
}
