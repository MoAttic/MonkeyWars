/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scene rules of scene_map: what a change picks, the refusals, the plan against earlier
 * captures, and that every file under code/ has a rule. The Host_Run linked here answers for git.
 * Takes a work folder and the source folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#include <ftw.h>
#include <unistd.h>

#define main scene_map_main
#include "scene_map.c"
#undef main

enum { TEXT_ROOM = 8192, OPEN_FOLDERS = 16 };

static FILE *found_files;
static int found_count;

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "git") == 0 && strcmp(arguments[1], "diff") == 0 &&
                   strcmp(arguments[2], "--name-only") == 0 &&
                   strcmp(arguments[3], "--no-renames") == 0 && strcmp(arguments[6], "--") == 0 &&
                   arguments[7] == nullptr,
               "git names the changed paths");
    if (strcmp(arguments[4], "no_such_commit") == 0)
        return false;
    if (strcmp(arguments[4], "HEAD~1") != 0)
        return true;
    return fputs("code/ui/screens/select_screens.c\ncode/ui/screens/title_screens.c\n", out) >= 0 &&
           fflush(out) == 0;
}

/** Runs the tool with its standard output in the file "out" and returns that text. */
static const char *output_of(int *status, const char *first, const char *second,
                             const char *third) {
    static char text[TEXT_ROOM];
    char *argv[] = {(char *)"scene_map", (char *)first, (char *)second, (char *)third, nullptr};
    const int argc = third != nullptr ? 4 : second != nullptr ? 3 : 2;
    Test_Check(freopen("out", "w", stdout) != nullptr, "the output file opens");
    *status = scene_map_main(argc, argv);
    Test_Check(fflush(stdout) == 0, "the output is written");
    FILE *out = fopen("out", "r");
    Test_Check(out != nullptr, "the output reads");
    text[fread(text, 1, sizeof text - 1, out)] = '\0';
    Test_Check(fclose(out) == 0, "the output closes");
    return text;
}

/** The paths, one a line, pick exactly the expected scenes, one a line. */
static void picks(const char *expected, const char *paths) {
    int status = 0;
    tool_test_text("in", paths);
    Test_Check(freopen("in", "r", stdin) != nullptr, "the path list opens");
    Test_Check(strcmp(output_of(&status, "files", nullptr, nullptr), expected) == 0 && status == 0,
               paths);
}

static void refuses(const char *first, const char *second, const char *third) {
    int status = 0;
    Test_Check(*output_of(&status, first, second, third) == '\0' && status == USAGE_EXIT, first);
}

static void check_rules(void) {
    picks("select_2p\nselect_3p\nselect_4p\nready_3p\nready_4p\n",
          "code/ui/screens/select_screens.c\n");
    picks("opt_player\nopt_av\nopt_bind\nopt_game\nopt_cheats\npm_settings\n",
          "code/ui/screens/options_screens.c\n");
    picks("split_1p_1cam\nsplit_2p_horizontal\nsplit_2p_vertical\nsplit_3p_centre\nsplit_3p_"
          "quarters\nsplit_4p_quad\n",
          "code/qcommon/com_split.c\n");
    picks("boot\n", "code/ui/screens/title_screens.c\ncode/ui/screens/title_whoosh.c\n");
    picks("weapon_00_warhammer\nweapon_04_shotgun\nweapon_08_freeze_gun\n",
          "code/game/src/WEAPONS/a.c\n");
    picks("",
          "code/ui/tests/test_ui_text.c\ndocs/Building.md\ntools/capture/capture.c\nREADME.md\n");
    tool_test_text("in", "code/unmapped/a.c\n");
    Test_Check(freopen("in", "r", stdin) != nullptr, "the path list opens");
    refuses("files", nullptr, nullptr);
}

static void check_commands(void) {
    int status = 0;
    Test_Check(unsetenv("MW_REF") == 0, "MW_REF is unset");
    refuses("plan", "HEAD", "HEAD");
    refuses("scenes", "HEAD", nullptr);
    refuses("scenes", "no_such_commit", "HEAD");
    tool_test_folder("ref");
    tool_test_folder("ref/clips");
    tool_test_text("ref/clips/boot.mp4", "clip");
    Test_Check(setenv("MW_REF", "ref", 1) == 0, "MW_REF is set");
    const char *plan = output_of(&status, "plan", "HEAD~1", "HEAD");
    Test_Check(status == 0 && strstr(plan, "boot\tbefore\n") != nullptr,
               "a scene with an earlier clip is before");
    Test_Check(strstr(plan, "select_2p\tnew\n") != nullptr,
               "a scene without an earlier clip is new");
    Test_Check(*output_of(&status, "scenes", "HEAD", "HEAD") == '\0' && status == 0,
               "no change picks no scene");
}

static int keep_file(const char *path, const struct stat *found, int kind, struct FTW *walk) {
    (void)found;
    (void)walk;
    if (kind == FTW_F) {
        found_count++;
        return fprintf(found_files, "%s\n", path) < 0;
    }
    return 0;
}

static bool known_scene(const char *name) {
    static const char known[] = " boot create stats quickmatch quickmatch_results " SPLITS
                                " flyover_map00_proving_grounds flyover_map08_prey "
                                "opt_player opt_av opt_bind opt_game opt_cheats " PAUSE
                                " pm_settings " SELECT " " TRIALS " "
        /* The weapon scenes of the earlier captures carry no detail level in their names. */
        WEAPONS " weapon_09_flare_gun ";
    char spaced[NAME_ROOM + 2];
    Test_Check(Com_Format(spaced, sizeof spaced, " %s ", name), "the text fits its buffer");
    return strstr(known, spaced) != nullptr;
}

/* Runs in the source folder. The list is written to the work folder. */
static void check_every_source_file(const char *list) {
    found_files = fopen(list, "w");
    Test_Check(found_files != nullptr, "the file list opens");
    Test_Check(nftw("code", keep_file, OPEN_FOLDERS, FTW_PHYS) == 0 && fclose(found_files) == 0,
               "code/ is read");
    Test_Check(found_count > 0, "code/ holds files");
    Test_Check(freopen(list, "r", stdin) != nullptr, "the file list reads");
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "a work folder and the source folder are given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    char work[PATH_ROOM];
    char list[PATH_ROOM + 8];
    Test_Check(getcwd(work, sizeof work) != nullptr, "the work folder is named");
    Test_Check(Com_Format(list, sizeof list, "%s/tracked", work), "the text fits its buffer");
    check_rules();
    check_commands();
    Test_Check(chdir(argv[2]) == 0, "the source folder opens");
    check_every_source_file(list);
    Test_Check(chdir(work) == 0, "the work folder opens again");
    int status = 0;
    const char *all = output_of(&status, "files", nullptr, nullptr);
    Test_Check(status == 0, "every file under code/ has a rule");
    for (const char *line = all; *line != '\0'; line += strcspn(line, "\n") + 1) {
        char name[NAME_ROOM];
        Test_Check(Com_Format(name, sizeof name, "%.*s", (int)strcspn(line, "\n"), line),
                   "the text fits its buffer");
        Test_Check(known_scene(name), name);
    }
    return EXIT_SUCCESS;
}
