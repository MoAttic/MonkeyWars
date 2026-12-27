/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The compile launcher over a faked exec. The Host_Replace linked here keeps what it was given, so no
 * program starts. */
#include "tool_test.h"

#define main build_env_main
#include "build_env.c"
#undef main

static char *given[16];
static int count;

void Host_Replace(char *const arguments[]) {
    for (count = 0; arguments[count] != nullptr; count++)
        given[count] = arguments[count];
}

static void became(const char *const want[], int expected, const char *what) {
    Test_Check(count == expected, what);
    for (int i = 0; i < expected; i++)
        Test_Check(strcmp(given[i], want[i]) == 0, what);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    Test_Check(!setenv("LC_ALL", "C", 1) && !setenv("LC_FUTURE", "arbitrary", 1) &&
                   !setenv("LANGUAGE", "fr", 1) && !setenv("LANG", "C", 1) &&
                   !setenv("CCACHE_DIR", "cache", 1),
               "environment");

    char *plain[] = {(char *)"build_env", (char *)"cc", (char *)"/s/a.c", nullptr};
    int status = 0;
    (void)tool_test_errors(build_env_main, 3, plain, "said", &status);
    became((const char *const[]){"cc", "/s/a.c"}, 2, "without a view the command is unchanged");
    Test_Check(status == 127, "an exec that returns is a failure");
    Test_Check(!getenv("LC_ALL") && !getenv("LC_FUTURE") && !getenv("LANGUAGE"),
               "the locale is dropped");
    Test_Check(strcmp(getenv("LANG"), "en_US.UTF-8") == 0 &&
                   strcmp(getenv("CCACHE_DIR"), "cache") == 0,
               "the language is pinned and the rest stays");

    char *view[] = {(char *)"build_env", (char *)"--source-view", (char *)"/s",   (char *)"/s/b",
                    (char *)"cc",        (char *)"/s/a.c",        (char *)"-I/s", (char *)"-I/s/inc",
                    (char *)"/s/b/g.c",  (char *)"-I/s/b",        (char *)"/sx/a.c",
                    (char *)"/s",        (char *)"-DA=/s/x",      nullptr};
    (void)tool_test_errors(build_env_main, 13, view, "said", &status);
    became((const char *const[]){"cc", "/s/b/.src/a.c", "-I/s/b/.src", "-I/s/b/.src/inc", "/s/b/g.c",
                                 "-I/s/b", "/sx/a.c", "/s", "-DA=/s/x"},
           9, "source paths go through the link and build paths stay");

    char *none[] = {(char *)"build_env", (char *)"--source-view", (char *)"/s", (char *)"/b", nullptr};
    count = 0;
    const char *said = tool_test_errors(build_env_main, 4, none, "said", &status);
    Test_Check(status == 2 && strstr(said, "usage") != nullptr && count == 0, "a program is needed");
    return 0;
}
