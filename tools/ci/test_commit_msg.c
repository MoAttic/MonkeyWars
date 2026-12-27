/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The commit message rules, run in the test process over message files. Takes a work folder. */
#include "tool_test.h"

#include <stdlib.h>

#define main commit_msg_main
#include "commit_msg.c"
#undef main

/** Checks the status of one message, and a part of what a refusal says. */
static void expect(const char *name, const char *message, int status, const char *text) {
    tool_test_text("msg", message);
    char *argv[] = {"commit_msg", "msg", NULL};
    int got = 0;
    const char *said = tool_test_errors(commit_msg_main, 2, argv, "said", &got);
    Test_Check(got == status, name);
    Test_Check(strstr(said, text) != NULL, name);
}

static void accepts(const char *name, const char *message) {
    expect(name, message, 0, "");
}

static void refuses(const char *name, const char *message, const char *text) {
    expect(name, message, 1, text);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    static const char *const fields[] = {"GIT_AUTHOR_NAME", "GIT_AUTHOR_EMAIL",
                                         "GIT_COMMITTER_NAME", "GIT_COMMITTER_EMAIL"};
    for (size_t at = 0; at < 4; at++)
        Test_Check(unsetenv(fields[at]) == 0, "the author variables are unset");

    accepts("plain subject", "fix(options): keep Cheats Back button responsive\n");
    accepts("trailing blank lines", "feat(audio): enable stereo balance control\n\n\n");
    accepts("inline Fixes", "fix(fast3d): clear fullscreen depth buffer, Fixes #123\n");
    accepts("inline Closes", "fix(linux): link against GLVND OpenGL, Closes #42\n");
    accepts("inline Resolves", "perf(render): cache static room geometry, Resolves #7\n");
    accepts("comments and scissors",
            "fix(input): restore analog deadzone clamp\n"
            "# Please enter the commit message for your changes.\n"
            "# ------------------------ >8 ------------------------\n"
            "diff --git a/foo.c b/foo.c\n+a long diff body that must be ignored after scissor\n");
    accepts("CRLF", "fix(settings): flush save file atomically, Fixes #88\r\n");

    refuses("empty", "\n", "empty commit message");
    refuses("comments only", "# just a comment\n", "empty commit message");
    refuses("missing scope", "fix: missing scope\n", "must match");
    refuses("uppercase type", "Fix(ui): wrong case\n", "must match");
    refuses("two sentences", "fix(ui): fix button. Also fix menu\n", "single short sentence");
    refuses("long subject",
            "fix(options): this commit subject line is intentionally written to exceed the one "
            "hundred character limit\n",
            "exceeds 100 characters");
    refuses("paragraph body",
            "fix(options): unwrap button widget\n\nSmpButton wraps the rows.\n",
            "multi-line commit bodies are blocked");
    refuses("two paragraphs", "fix(options): unwrap button widget\n\nFirst.\n\nSecond.\n",
            "multi-line commit bodies are blocked");
    refuses("wrapped line", "fix(options): unwrap button widget\nand continue\n",
            "multi-line commit bodies are blocked");
    refuses("trailer line", "fix(options): unwrap button widget\n\nFixes #123\n",
            "multi-line commit bodies are blocked");
    refuses("trailer unspaced", "fix(options): unwrap button widget\nFixes #123\n",
            "multi-line commit bodies are blocked");
    refuses("non-closing trailer",
            "fix(options): unwrap button widget\n\nSigned-off-by: Example <e@example.com>\n",
            "multi-line commit bodies are blocked");
    refuses("co-author",
            "fix(options): unwrap button widget\n\nCo-authored-by: Other <o@example.com>\n",
            "co-author");
    refuses("AI credit", "fix(options): unwrap button widget\n\nGenerated with Copilot\n",
            "AI credits");

    int status = 0;
    char *none[] = {"commit_msg", NULL};
    Test_Check(strstr(tool_test_errors(commit_msg_main, 1, none, "said", &status),
                      "missing commit message file") != NULL &&
                   status == 1,
               "no file is named");

    Test_Check(setenv("GIT_AUTHOR_NAME", "mo", 1) == 0 &&
                   setenv("GIT_AUTHOR_EMAIL", "me@itsmo.me", 1) == 0,
               "one author is set");
    accepts("one human author", "fix(audio): avoid click on pause\n");
    Test_Check(setenv("GIT_AUTHOR_NAME", "mo, other", 1) == 0, "two authors are set");
    refuses("two authors", "fix(audio): avoid click on pause\n", "single human author only");
    return 0;
}
