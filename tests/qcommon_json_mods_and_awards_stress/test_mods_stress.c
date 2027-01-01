/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The mod list (pack_mods.h): ordering of many folders, what a mod.json may say and the edges of
 * the user path. This file stands in for the MoTech file system, the MoTech mod name rule and the
 * SDL main thread call. */
#include "../test_text.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "qcommon/pack_mods.h"
#include "test_check.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    const char *json; /* NULL for a folder without mod.json */
    MoTechFsKind kind;
    bool json_is_dir;
} Folder;

static const Folder *folders;
static size_t folder_count;
static bool no_mods_dir;
static int list_status;
static SDL_MainThreadCallback queued;
static int queued_count;
static char saved[64];
static int saves;

/* The part of a path below "<user>/mods/", whatever the user directory is. */
static const char *below_mods(const char *path) {
    const char *mods = strstr(path, "/mods/");
    return mods ? mods + 6 : NULL;
}

static const Folder *folder_of(const char *path, bool *json) {
    const char *below = below_mods(path);
    for (size_t i = 0; below && i < folder_count; ++i) {
        const size_t length = strlen(folders[i].name);
        if (strncmp(below, folders[i].name, length) != 0)
            continue;
        *json = strcmp(below + length, "/mod.json") == 0;
        if (*json || !below[length])
            return &folders[i];
    }
    return NULL;
}

static MoTechFsKind fake_kind(void *self, const char *path) {
    (void)self;
    bool json = false;
    const Folder *folder = folder_of(path, &json);
    if (folder) {
        if (!json)
            return folder->kind;
        if (!folder->json)
            return MOTECH_FS_MISSING;
        return folder->json_is_dir ? MOTECH_FS_DIR : MOTECH_FS_FILE;
    }
    const size_t length = strlen(path);
    return !no_mods_dir && length >= 5 && !strcmp(path + length - 5, "/mods") ? MOTECH_FS_DIR
                                                                              : MOTECH_FS_MISSING;
}

static int fake_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    bool json = false;
    const Folder *folder = folder_of(path, &json);
    if (!folder || !json || !folder->json || folder->json_is_dir || strlen(folder->json) > max)
        return MOTECH_ERR_NOT_FOUND;
    *size = strlen(folder->json);
    *data = malloc(*size + 1);
    if (!*data)
        return MOTECH_ERR_NOMEM;
    memcpy(*data, folder->json, *size + 1);
    return MOTECH_OK;
}

static int fake_list(void *self, const char *dir, MoTechFsNameFn fn, void *user) {
    (void)self;
    (void)dir;
    for (size_t i = 0; i < folder_count; ++i) {
        const int status = fn(user, folders[i].name);
        if (status)
            return status;
    }
    return list_status;
}

const MoTechFs *motech_fs_host(void) {
    static const MoTechFs fs = {.kind = fake_kind, .read = fake_read, .list = fake_list};
    return &fs;
}

bool motech_pack_name_valid(const char *name) {
    return *name && strspn(name, "abcdefghijklmnopqrstuvwxyz0123456789_-") == strlen(name);
}

bool SDLCALL SDL_RunOnMainThread(SDL_MainThreadCallback callback, void *userdata,
                                 bool wait_complete) {
    (void)userdata;
    (void)wait_complete;
    queued = callback;
    ++queued_count;
    return true;
}

static bool save(const char *game) {
    if (strlen(game) >= sizeof saved)
        return false;
    memcpy(saved, game, strlen(game) + 1);
    ++saves;
    return true;
}

static void use(const Folder *list, size_t count) {
    folders = list;
    folder_count = count;
}

/* 600 folders listed in a scrambled order come out in byte order, and every one is selectable by
 * its id. */
static void many_mods(void) {
    enum { MODS = 600 };
    static char names[MODS][8];
    static Folder list[MODS];
    for (int i = 0; i < MODS; ++i) {
        Test_Text(names[i], sizeof names[i], "m%03d", (i * 367) % MODS);
        list[i] = (Folder){.name = names[i], .kind = MOTECH_FS_DIR};
    }
    use(list, MODS);
    Test_Check(Mods_Open("u", "m599", save) == MOTECH_OK && Mods_Count() == MODS + 1 &&
                   Mods_Current() == MODS,
               "every folder is listed past several growths of the list");
    for (int i = 1; i <= MODS; ++i) {
        char expected[16];
        Test_Text(expected, sizeof expected, "m%03d", i - 1);
        Test_Check(!strcmp(Mods_Id(i), expected) && !strcmp(Mods_Name(i), expected),
                   "ordered by id");
        Test_Check(Mods_Follow(expected) == MOTECH_OK && Mods_Current() == i, "followed by id");
    }
    Test_Check(Mods_Follow("m600") == MOTECH_ERR_NOT_FOUND &&
                   Mods_Follow("M000") == MOTECH_ERR_NOT_FOUND &&
                   Mods_Follow("Vanilla") == MOTECH_ERR_NOT_FOUND &&
                   Mods_Follow("m00") == MOTECH_ERR_NOT_FOUND && Mods_Current() == MODS,
               "a name that is not an id keeps the choice");
    Test_Check(Mods_Follow(NULL) == MOTECH_OK && Mods_Current() == 0, "no name is vanilla");
    Test_Check(!Mods_Id(MODS + 1) && !Mods_Name(2147483647) && !Mods_Id(-2147483647 - 1),
               "outside the list");
}

static void byte_order(void) {
    static const Folder list[] = {
        {.name = "ab", .kind = MOTECH_FS_DIR},      {.name = "a_b", .kind = MOTECH_FS_DIR},
        {.name = "_a", .kind = MOTECH_FS_DIR},      {.name = "2", .kind = MOTECH_FS_DIR},
        {.name = "a", .kind = MOTECH_FS_DIR},       {.name = "10", .kind = MOTECH_FS_DIR},
        {.name = "-a", .kind = MOTECH_FS_DIR},      {.name = "a-b", .kind = MOTECH_FS_DIR},
        {.name = "vanilla", .kind = MOTECH_FS_DIR},
    };
    static const char *const order[] = {"",  "-a",  "10",  "2",  "_a",
                                        "a", "a-b", "a_b", "ab", "vanilla"};
    use(list, sizeof list / sizeof *list);
    Test_Check(Mods_Open("u", "", save) == MOTECH_OK &&
                   Mods_Count() == (int)(sizeof order / sizeof *order),
               "listed");
    for (int i = 0; i < Mods_Count(); ++i)
        Test_Check(!strcmp(Mods_Id(i), order[i]), "vanilla first, then strcmp order");
}

static void manifests(void) {
    static char oversize[65600];
    static char at_limit[65537];
    static const char head[] = "{\"version\":\"1.1\"}";
    memset(oversize, ' ', sizeof oversize - 1);
    memcpy(oversize, head, sizeof head - 1);
    memset(at_limit, ' ', sizeof at_limit - 1);
    memcpy(at_limit, head, sizeof head - 1);

    static const struct {
        const char *json;
        const char *name; /* NULL when the folder is left out */
    } cases[] = {
        {"{\"version\":\"1.1\"}", "m"},
        {"\xEF\xBB\xBF{\"version\":\"1.1\",\"name\":\"Marked\"}", "Marked"},
        {"{\"version\":\"1.0\",\"version\":\"1.1\"}", "m"},
        {"{\"version\":\"1.1\",\"name\":\"first\",\"name\":\"last\"}", "last"},
        {"{\"version\":\"1.1\",\"name\":\" \"}", " "},
        {"{\"version\":\"1.1\",\"name\":\"~!\\\"\\\\\"}", "~!\"\\"},
        {"{\"version\":\"1\\u002e1\",\"extra\":{\"name\":1}}", "m"},
        {"{\"version\":\"1.1\",\"Name\":7}", "m"},
        {"{\"version\":\"1.1\",\"version\":\"1.0\"}", NULL},
        {"{\"version\":\"1.10\"}", NULL},
        {"{\"version\":\"1.1 \"}", NULL},
        {"{\"version\":1.1}", NULL},
        {"{\"Version\":\"1.1\"}", NULL},
        {"{\"name\":\"no version\"}", NULL},
        {"{\"version\":\"1.1\",\"name\":null}", NULL},
        {"{\"version\":\"1.1\",\"name\":[\"a\"]}", NULL},
        {"{\"version\":\"1.1\",\"name\":\"\\u007f\"}", NULL},
        {"{\"version\":\"1.1\",\"name\":\"\\u001f\"}", NULL},
        {"{\"version\":\"1.1\",\"name\":\"a\\u0000b\"}", NULL},
        {"{\"version\":\"1.1\",\"name\":\"caf\\u00e9\"}", "caf\u00e9"},
        {"{\"version\":\"1.1\",\"name\":\"tab\\t\"}", NULL},
        {"{\"version\":\"1.1\",}", NULL},
        {"{\"version\":\"1.1\"} x", NULL},
        {"\"1.1\"", NULL},
        {"", NULL},
        {oversize, NULL},
        {at_limit, "m"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        const Folder one = {.name = "m", .json = cases[i].json, .kind = MOTECH_FS_DIR};
        use(&one, 1);
        Test_Check(Mods_Open("u", "", save) == MOTECH_OK, "a bad mod.json never fails the list");
        Test_Check(Mods_Count() == (cases[i].name ? 2 : 1), "listed or left out");
        Test_Check(!cases[i].name || !strcmp(Mods_Name(1), cases[i].name), "display name");
    }

    const Folder directory = {.name = "m", .json = "", .kind = MOTECH_FS_DIR, .json_is_dir = true};
    use(&directory, 1);
    Test_Check(Mods_Open("u", "", save) == MOTECH_OK && Mods_Count() == 1,
               "a mod.json that is a folder");
}

static void paths(void) {
    static const Folder list[] = {
        {.name = "good", .kind = MOTECH_FS_DIR},       {.name = "..", .kind = MOTECH_FS_DIR},
        {.name = "with space", .kind = MOTECH_FS_DIR}, {.name = "dot.pk", .kind = MOTECH_FS_DIR},
        {.name = "other", .kind = MOTECH_FS_FILE},     {.name = "gone", .kind = MOTECH_FS_MISSING},
    };
    use(list, sizeof list / sizeof *list);
    Test_Check(Mods_Open("u", "", save) == MOTECH_OK && Mods_Count() == 2 &&
                   !strcmp(Mods_Id(1), "good"),
               "only a folder with a mod name is a mod");
    Test_Check(Mods_Open("u", "gone", save) == MOTECH_ERR_NOT_FOUND && Mods_Count() == 0 &&
                   Mods_Current() == 0,
               "a setting that names no listed mod empties the list");

    list_status = MOTECH_ERR_INVALID;
    Test_Check(Mods_Open("u", "", save) == MOTECH_ERR_INVALID && Mods_Count() == 0,
               "a failed listing keeps nothing");
    list_status = MOTECH_OK;

    no_mods_dir = true;
    Test_Check(Mods_Open("u", "", save) == MOTECH_OK && Mods_Count() == 1 &&
                   !strcmp(Mods_Name(0), "Vanilla"),
               "no mods folder is vanilla alone");
    no_mods_dir = false;

    /* The buffer holds 4096 bytes: "<user>/mods" fits up to a user directory of 4090. */
    static char user[4200];
    memset(user, 'u', sizeof user - 1);
    user[4091] = '\0';
    Test_Check(Mods_Open(user, "", save) == MOTECH_ERR_INVALID && Mods_Count() == 0,
               "one byte past the limit");
    user[4090] = '\0';
    Test_Check(Mods_Open(user, "", save) == MOTECH_OK && Mods_Count() == 1,
               "entry paths past the limit are passed over");
}

static void choices_in_flight(void) {
    static const Folder list[] = {{.name = "a", .kind = MOTECH_FS_DIR},
                                  {.name = "b", .kind = MOTECH_FS_DIR}};
    use(list, 2);
    Test_Check(Mods_Open("u", "", NULL) == MOTECH_OK, "a list that cannot save");
    Mods_Select(1);
    Test_Check(!Mods_Saving() && queued_count == 0 && Mods_Current() == 0, "nothing is queued");

    Test_Check(Mods_Open("u", "", save) == MOTECH_OK, "open");
    Mods_Select(1);
    Mods_Select(2);
    Test_Check(Mods_Saving() && queued_count == 1, "one save at a time");
    queued(NULL);
    Test_Check(!Mods_Saving() && Mods_Current() == 1 && !strcmp(saved, "a") && saves == 1,
               "the first choice is stored");
    Mods_Select(0);
    queued(NULL);
    Test_Check(Mods_Current() == 0 && !strcmp(saved, "") && saves == 2,
               "vanilla stores an empty name");
    queued(NULL);
    Test_Check(saves == 2, "a second run of the same call saves nothing");

    Mods_Select(2);
    Test_Check(Mods_Open("u", "", save) == MOTECH_OK && !Mods_Saving(),
               "a new list drops the pending choice");
    queued(NULL);
    Test_Check(saves == 2 && Mods_Current() == 0, "the late call does nothing");

    Mods_Close();
    Mods_Close();
    Mods_Select(0);
    Test_Check(Mods_Count() == 0 && !Mods_Name(0) && !Mods_Id(0) && !Mods_Saving() &&
                   Mods_Follow("a") == MOTECH_ERR_NOT_FOUND,
               "a closed list holds nothing");
}

int main(void) {
    many_mods();
    byte_order();
    manifests();
    paths();
    choices_in_flight();
    Mods_Close();
    return 0;
}
