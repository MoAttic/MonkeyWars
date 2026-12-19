/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst.h"
#include "../../../tests/test_check.h"
#include <stdio.h>
#include <string.h>

#define SHA "5dfbae59e4a3860b740ccbb28f33aad624315e30bfca6d60abd62d12a89e0089"

/**
 * Runs the pack manifest format checks.
 *
 * @return 0 when every check holds, the process exits at the first failure otherwise.
 */
int main(void)
{
    char text[1024];
    InstManifest manifest;

    /* the one format this build reads parses in full and writes back the same bytes */
    snprintf(text, sizeof text, "monkeywars-assets %d\ngame monkeywars\ndump us-rev1 " SHA "\nfile rom.z64 8388608 " SHA "\n",
             INST_FORMAT);
    Test_Check(!inst_manifest_parse(text, &manifest) && manifest.format == INST_FORMAT && manifest.file_count == 1,
               "the current format parses");
    char again[1024];
    Test_Check(inst_manifest_format(&manifest, again, sizeof again) && !strcmp(again, text), "and round trips");

    /* any other format reports its number only: nothing else is read, so nothing is converted */
    for (int other = 1; other <= INST_FORMAT + 3; ++other) {
        if (other == INST_FORMAT)
            continue;
        snprintf(text, sizeof text, "monkeywars-assets %d\ngame monkeywars\ndump us-rev1 " SHA "\nfile rom.z64 1 " SHA "\n",
                 other);
        Test_Check(!inst_manifest_parse(text, &manifest) && manifest.format == other && manifest.file_count == 0 &&
                       !manifest.game[0],
                   "another format is reported and not parsed");
    }

    static const char *const malformed[] = {"", "monkeywars-assets\n", "monkeywars-assets x\n", "monkeywars-assets 0\n",
                                            "monkeywars-assets -2\n", "game monkeywars\n"};
    for (size_t i = 0; i < sizeof malformed / sizeof *malformed; ++i)
        Test_Check(inst_manifest_parse(malformed[i], &manifest) == -1, "a malformed first line is refused");
    Test_Check(inst_manifest_parse(NULL, &manifest) == -1, "no text is refused");
    return 0;
}
