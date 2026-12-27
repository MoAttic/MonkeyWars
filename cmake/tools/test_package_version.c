/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The package version rule over a faked git: the Host_Run linked here answers for the checkout, so
 * no repository is made and no program runs. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#include <stdlib.h>

#define main package_version_main
#include "package_version.c"
#undef main

/* The faked checkout. A null answer is a git that fails. */
static const char *shallow;
static const char *tags;
static const char *count;
static const char *described;
static int commands;

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    commands++;
    Test_Check(strcmp(arguments[0], "git") == 0 && strcmp(arguments[1], "-C") == 0 &&
                   strcmp(arguments[2], "checkout") == 0,
               "git reads the checkout");
    const char *answer = nullptr;
    if (strcmp(arguments[3], "tag") == 0) {
        Test_Check(strcmp(arguments[4], "--merged") == 0 && strcmp(arguments[5], "HEAD") == 0 &&
                       strcmp(arguments[7], "v[0-9]*") == 0,
                   "only the release tags HEAD contains count");
        answer = tags;
    } else if (strcmp(arguments[3], "describe") == 0) {
        Test_Check(strcmp(arguments[8], "v[0-9]*") == 0, "a release tag describes HEAD");
        answer = described;
    } else if (strcmp(arguments[3], "rev-list") == 0) {
        answer = count;
    } else if (strcmp(arguments[4], "--is-shallow-repository") == 0) {
        answer = shallow;
    } else {
        Test_Check(strcmp(arguments[4], "--short=7") == 0, "the short commit of HEAD is read");
        answer = "abc1234";
    }
    if (answer == nullptr)
        return false;
    return *answer == '\0' || fprintf(out, "%s\n", answer) > 0;
}

static void reset(void) {
    shallow = "false";
    tags = "v1.0.0-beta.1";
    count = "7";
    described = "v1.0.0-beta.1-3-gabc1234";
    commands = 0;
}

/** Runs the rule, and checks the two lines it prints or the text of its refusal. */
static void expect(const char *base, const char *override, int status, const char *text) {
    char *argv[] = {(char *)"package_version", (char *)"checkout", (char *)base, (char *) override,
                    nullptr};
    char said[1024];
    int got = 0;
    tool_test_capture(package_version_main, 4, argv, "said",
                      status == EXIT_SUCCESS ? stdout : stderr, said, sizeof said, &got);
    Test_Check(got == status, text);
    Test_Check(status == EXIT_SUCCESS ? strcmp(said, text) == 0 : strstr(said, text) != nullptr,
               text);
}

static void counted_from_git(void) {
    reset();
    tags = "";
    count = "2";
    expect("1.0.0-beta.1", "", EXIT_SUCCESS,
           "version=1.0.0-beta.1+2.gabc1234\ndeb=1.0.0~beta.1+2.gabc1234\n");
    reset();
    expect("1.0.0-beta.1", "", EXIT_SUCCESS,
           "version=1.0.0-beta.1+3.gabc1234\ndeb=1.0.0~beta.1+3.gabc1234\n");
    described = "v1.0.0-0-gabc1234";
    expect("1.0.0-beta.1", "", EXIT_SUCCESS, "version=1.0.0\ndeb=1.0.0\n");
    described = "v1.0.0-1-gabc1234";
    expect("1.0.0", "", EXIT_SUCCESS, "version=1.0.0+1.gabc1234\ndeb=1.0.0+1.gabc1234\n");
}

static void override_wins(void) {
    reset();
    expect("1.0.0-beta.1", "1.0.0", EXIT_SUCCESS, "version=1.0.0\ndeb=1.0.0\n");
    expect("1.0.0", "2.3.4-rc.1", EXIT_SUCCESS, "version=2.3.4-rc.1\ndeb=2.3.4~rc.1\n");
    Test_Check(commands == 0, "an override asks git nothing");
    expect("1.0.0", "v1.0.0", EXIT_FAILURE, "override 'v1.0.0' is not");
    expect("1.0.0", "1.0", EXIT_FAILURE, "override '1.0' is not");
}

static void refusals(void) {
    reset();
    shallow = "true";
    expect("1.0.0", "", EXIT_FAILURE, "is a shallow clone");
    shallow = nullptr;
    expect("1.0.0", "", EXIT_FAILURE, "is not a git checkout");
    reset();
    tags = nullptr;
    expect("1.0.0", "", EXIT_FAILURE, "cannot read the release tags");
    reset();
    tags = "";
    count = nullptr;
    expect("1.0.0", "", EXIT_FAILURE, "cannot count the commits");
    reset();
    described = "v1.0.0";
    expect("1.0.0", "", EXIT_FAILURE, "cannot describe HEAD");
    described = nullptr;
    expect("1.0.0", "", EXIT_FAILURE, "cannot describe HEAD");
    char *argv[] = {(char *)"package_version", nullptr};
    int status = 0;
    Test_Check(strstr(tool_test_errors(package_version_main, 1, argv, "said", &status), "usage:") !=
                       nullptr &&
                   status == 2,
               "a call without its arguments is refused");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    counted_from_git();
    override_wins();
    refusals();
    return EXIT_SUCCESS;
}
