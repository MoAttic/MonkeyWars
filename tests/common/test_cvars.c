/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "../test_check.h"
#include <stdio.h>
#include <string.h>

int main(void) {
    Com_Cvars vars = {0};
    Com_Cvar *volume = Com_CvarRegister(&vars, "volume", "0.25", COM_CVAR_ARCHIVE);
    Test_Check(volume && Com_CvarNumber(&vars, "volume") == 0.25f, "register numeric variable");
    Test_Check(Com_CvarRegister(&vars, "volume", "1", COM_CVAR_NONE) == volume &&
                   strcmp(volume->value, "0.25") == 0,
               "registration preserves existing value");
    Test_Check(Com_CvarSet(&vars, "volume", "0.5") && Com_CvarNumber(&vars, "volume") == 0.5f,
               "set value");
    Test_Check(Com_CvarRegister(&vars, "fixed", "60", COM_CVAR_READONLY) &&
                   !Com_CvarSet(&vars, "fixed", "30"),
               "read-only variable");
    Test_Check(!Com_CvarRegister(&vars, "bad name", "1", 0) && !Com_CvarRegister(&vars, "", "1", 0),
               "reject malformed names");
    char large[COM_VALUE + 1];
    memset(large, 'x', sizeof(large) - 1);
    large[sizeof(large) - 1] = '\0';
    Test_Check(!Com_CvarSet(&vars, "volume", large) && strcmp(volume->value, "0.5") == 0,
               "oversize set is atomic");
    const char *bad[] = {"nan", "inf", "1junk", "", "1e999"};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        Test_Check(Com_CvarSet(&vars, "volume", bad[i]), "store text");
        Test_Check(Com_CvarNumber(&vars, "volume") == 0,
                   "malformed and nonfinite numbers normalize to zero");
    }
    Test_Check(!Com_CvarSet(&vars, "missing", "1") && !Com_CvarFind(&vars, "missing"),
               "missing variable");
    Com_Cvars archive = {0};
    Com_CvarRegister(&archive, "volume", "0.5", COM_CVAR_ARCHIVE);
    Com_CvarRegister(&archive, "fixed", "60", COM_CVAR_READONLY);
    Com_CvarRegister(&archive, "fs_game", "", COM_CVAR_ARCHIVE);
    char config[128], tiny[8];
    const char *expect = "seta volume \"0.5\"\nseta fs_game \"\"\n";
    Test_Check(Com_CvarWriteArchive(&archive, config, sizeof(config)) == strlen(expect) &&
                   strcmp(config, expect) == 0,
               "archive writes only archived variables as seta lines");
    Test_Check(Com_CvarWriteArchive(&archive, tiny, sizeof(tiny)) == 0 && tiny[0] == '\0',
               "archive that does not fit writes nothing");
    for (size_t i = vars.count; i < COM_CVARS; ++i) {
        char name[COM_NAME];
        snprintf(name, sizeof(name), "var_%zu", i);
        Test_Check(Com_CvarRegister(&vars, name, "value", 0), "fill table");
    }
    Test_Check(!Com_CvarRegister(&vars, "overflow", "value", 0), "table exhaustion");
    return 0;
}
