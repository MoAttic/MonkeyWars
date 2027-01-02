/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Picks the capture scenes a change touches, so only those are recorded before and after it. Run it
 * in the checkout.
 *
 * Usage: scene_map scenes FROM TO   the scenes the changes between two commits touch, one a line
 *        scene_map files            the same for changed paths read from standard input, one a line
 *        scene_map plan FROM TO     one line a touched scene: NAME BEFORE, tab separated
 *
 * BEFORE is "before" when MW_REF holds clips/NAME.mp4 and "new" when it does not.
 *
 * Environment:
 *   MW_REF   the folder of the earlier captures (required by plan)
 *
 * A path under code/ that no rule names is an error, so a new source folder gets a rule before it
 * ships unrecorded. */
#include "host_checked.h"
#include "host_run.h"

#include <fnmatch.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define CORE "boot opt_player opt_av select_2p split_3p_centre"
#define SPLITS                                                                                     \
    "split_1p_1cam split_2p_horizontal split_2p_vertical split_3p_centre split_3p_quarters "       \
    "split_4p_quad"
#define OPTIONS "opt_player opt_av opt_bind opt_game opt_cheats pm_settings"
#define SELECT "select_2p select_3p select_4p ready_3p ready_4p"
#define PAUSE                                                                                      \
    "pm_bind pm_botconfig pm_devices pm_game pm_player pm_quit pm_quit_yes pm_results "            \
    "pm_settings pm_skip pm_skip_no"
#define TRIALS "trials_2p trials_create trials_pak"
#define WEAPONS "weapon_00_warhammer weapon_04_shotgun weapon_08_freeze_gun"

enum { MOST_PATTERNS = 4, MOST_SCENES = 128, NAME_ROOM = 64, PATH_ROOM = 4096, USAGE_EXIT = 2 };

typedef struct {
    const char *patterns[MOST_PATTERNS];
    const char *scenes;
} Rule;

/* The first rule that matches wins. A star also matches a slash. */
static const Rule rules[] = {
    {{"*/tests/*", "*.md", "*CMakeLists.txt", "*.cmake"}, ""},
    {{"code/ui/screens/title_*", "code/ui/ui_boot.*", "code/debug/*"}, "boot"},
    {{"code/ui/screens/options_*", "code/ui/screens/expansions_*", "code/ui/binding_menu.*"},
     OPTIONS},
    {{"code/ui/screens/select_*", "code/ui/screens/weapon_select.*"}, SELECT},
    {{"code/ui/screens/players_*", "code/ui/name_entry.*"}, "opt_player pm_player create"},
    {{"code/ui/screens/pak_*", "code/input/in_pak*", "code/input/in_cpak.*", "code/input/in_pfs.*"},
     "trials_pak trials_create stats"},
    {{"code/ui/screens/trial*"}, TRIALS},
    {{"code/ui/screens/results_*"}, "quickmatch_results pm_results"},
    {{"code/ui/screens/pause_*"}, PAUSE},
    {{"code/ui/screens/match_*"}, "quickmatch"},
    {{"code/ui/hud.h", "code/qcommon/com_split.*"}, SPLITS},
    {{"code/ui/*"}, "boot create opt_player opt_av select_2p pm_player"},
    {{"code/renderer/r_hud.*"}, SPLITS " quickmatch"},
    {{"code/renderer/r_lights.*"}, "weapon_09_flare_gun flyover_map08_prey"},
    {{"code/renderer/r_model.*"}, "weapon_00_warhammer flyover_map00_proving_grounds"},
    {{"code/renderer/*", "code/sys/*", "code/qcommon/*", "code/common/*"}, CORE},
    {{"code/audio/*"}, "boot quickmatch_results pm_quit_yes"},
    {{"code/assets/*"}, "boot opt_av"},
    /* These run only in modes, pack arenas, pack characters, Trials runs, network matches and the server, which
       no scene records yet. */
    {{"code/modes/*", "code/level/*", "code/fighter/*", "code/trials/*"}, ""},
    {{"code/net/*", "code/server/*"}, ""},
    /* No scene records the software device, and the game links none of the benchmark that draws on the processor. */
    {{"code/soft/*", "code/tiny/*"}, ""},
    /* The profile of the achievements draws nothing, and no scene records the pages of HONORS yet. */
    {{"code/client/cl_runner*", "code/client/cl_update*", "code/client/cl_capture.*"}, ""},
    {{"code/client/*"}, "quickmatch split_1p_1cam"},
    {{"code/input/*"}, "opt_bind select_2p"},
    {{"code/game/*WEAPON*"}, WEAPONS},
    {{"code/game/*FRONTEND*", "code/game/*MENU*"}, "boot opt_player select_2p quickmatch"},
    {{"code/game/*CAMERA*"}, "flyover_map00_proving_grounds split_3p_centre"},
    {{"code/game/*"}, "quickmatch split_3p_centre"},
};

/* The touched scenes, each once, in the order first touched. */
typedef struct {
    char names[MOST_SCENES][NAME_ROOM];
    int count;
} Scenes;

static bool add_scene(Scenes *touched, const char *name, size_t length) {
    for (int i = 0; i < touched->count; i++)
        if (strncmp(touched->names[i], name, length) == 0 && touched->names[i][length] == '\0')
            return true;
    if (touched->count == MOST_SCENES || length >= NAME_ROOM)
        return false;
    memcpy(touched->names[touched->count], name, length);
    touched->names[touched->count++][length] = '\0';
    return true;
}

static const Rule *rule_of(const char *path) {
    for (size_t i = 0; i < sizeof rules / sizeof rules[0]; i++)
        for (int p = 0; p < MOST_PATTERNS && rules[i].patterns[p] != nullptr; p++)
            if (fnmatch(rules[i].patterns[p], path, 0) == 0)
                return &rules[i];
    return nullptr;
}

/** Adds the scenes of one changed path. False for a path under code/ that no rule names. */
static bool map_path(const char *path, Scenes *touched) {
    const Rule *rule = rule_of(path);
    if (rule == nullptr) {
        if (strncmp(path, "code/", strlen("code/")) != 0)
            return true;
        (void)fprintf(stderr, "scene_map: no rule names %s\n", path);
        return false;
    }
    for (const char *name = rule->scenes; *name != '\0';) {
        const size_t length = strcspn(name, " ");
        if (!add_scene(touched, name, length)) {
            (void)fprintf(stderr, "scene_map: too many scenes\n");
            return false;
        }
        name += length + strspn(name + length, " ");
    }
    return true;
}

static bool map_paths(FILE *paths, Scenes *touched) {
    char path[PATH_ROOM];
    while (fgets(path, sizeof path, paths) != nullptr) {
        path[strcspn(path, "\n")] = '\0';
        if (!map_path(path, touched))
            return false;
    }
    return ferror(paths) == 0;
}

static bool map_changes(char *from, char *to, Scenes *touched) {
    FILE *paths = tmpfile();
    if (paths == nullptr)
        return false;
    char *const arguments[] = {(char *)"git",          (char *)"diff", (char *)"--name-only",
                               (char *)"--no-renames", from,           to,
                               (char *)"--",           nullptr};
    bool mapped = Host_Run(arguments, paths, nullptr);
    if (!mapped)
        (void)fprintf(stderr, "scene_map: git cannot compare %s and %s\n", from, to);
    mapped = mapped && fseek(paths, 0, SEEK_SET) == 0 && map_paths(paths, touched);
    return fclose(paths) == 0 && mapped;
}

static bool has_clips(const char *reference) {
    char path[PATH_ROOM];
    struct stat found;
    if (reference == nullptr || *reference == '\0')
        return false;
    Host_Require(Com_Format(path, sizeof path, "%s/clips", reference), "the text fits its buffer");
    return stat(path, &found) == 0 && S_ISDIR(found.st_mode);
}

static void print_scene(const char *name, const char *reference) {
    if (reference == nullptr) {
        (void)puts(name);
        return;
    }
    char path[PATH_ROOM];
    struct stat found;
    Host_Require(Com_Format(path, sizeof path, "%s/clips/%s.mp4", reference, name),
                 "the text fits its buffer");
    (void)printf("%s\t%s\n", name, stat(path, &found) == 0 && found.st_size > 0 ? "before" : "new");
}

int main(int argc, char **argv) {
    static Scenes touched;
    touched.count = 0;
    const char *command = argc > 1 ? argv[1] : "";
    const char *reference = nullptr;
    bool mapped = false;
    if (strcmp(command, "files") == 0 && argc == 2) {
        mapped = map_paths(stdin, &touched);
    } else if (strcmp(command, "scenes") == 0 && argc == 4) {
        mapped = map_changes(argv[2], argv[3], &touched);
    } else if (strcmp(command, "plan") == 0 && argc == 4) {
        reference = getenv("MW_REF");
        if (!has_clips(reference)) {
            (void)fprintf(stderr, "scene_map: MW_REF is no folder of earlier captures\n");
            return USAGE_EXIT;
        }
        mapped = map_changes(argv[2], argv[3], &touched);
    } else {
        (void)fprintf(stderr, "usage: scene_map scenes FROM TO | files | plan FROM TO\n");
        return USAGE_EXIT;
    }
    if (!mapped)
        return USAGE_EXIT;
    for (int i = 0; i < touched.count; i++)
        print_scene(touched.names[i], reference);
    return fflush(stdout) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
