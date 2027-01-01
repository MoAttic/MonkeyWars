/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The mod list over a real throwaway tree with hostile folder names and mod.json files. */
#include "qcommon/pack_mods.h"

#include <ftw.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../test_text.h"
#include "deep_check.h"
#include "motech/pack.h"

static char root[] = "deep_mods_XXXXXX";

static void make_mod(const char *id, const char *json, size_t size) {
    char path[512];
    Test_Text(path, sizeof path, "%s/" MOTECH_PACK_MODS_DIR "/%s", root, id);
    if (mkdir(path, 0700) != 0)
        exit(2);
    if (!json)
        return;
    Test_Text(path, sizeof path, "%s/" MOTECH_PACK_MODS_DIR "/%s/mod.json", root, id);
    FILE *f = fopen(path, "wb");
    if (!f || (size && fwrite(json, 1, size, f) != size) || fclose(f) != 0)
        exit(2);
}

static void text_mod(const char *id, const char *json) {
    make_mod(id, json, strlen(json));
}

static int remove_entry(const char *path, const struct stat *info, int flag, struct FTW *walk) {
    return remove(path);
}

static int find(const char *id) {
    for (int i = 0; i < Mods_Count(); ++i)
        if (strcmp(Mods_Id(i), id) == 0)
            return i;
    return -1;
}

static char saved[64];
static bool save_ok = true;

static bool save(const char *game) {
    Test_Text(saved, sizeof saved, "%s", game);
    return save_ok;
}

int main(void) {
    if (!mkdtemp(root))
        return 2;
    char path[512];
    Test_Text(path, sizeof path, "%s/" MOTECH_PACK_MODS_DIR, root);
    if (mkdir(path, 0700) != 0)
        return 2;

    make_mod("plain", NULL, 0);
    text_mod("good", "{\"version\":\"1.1\",\"name\":\"Good Mod\"}");
    text_mod("nameless", "{\"version\":\"1.1\"}");
    text_mod("dupkey", "{\"version\":\"9\",\"version\":\"1.1\",\"name\":\"a\",\"name\":\"Last\"}");
    text_mod("zero", "");
    text_mod("cut", "{\"version\":\"1.1\",\"name\":\"Cu");
    text_mod("array", "[\"1.1\"]");
    text_mod("number", "{\"version\":1.1}");
    text_mod("nulver", "{\"version\":\"1.1\\u0000\"}");
    text_mod("nulname", "{\"version\":\"1.1\",\"name\":\"a\\u0000b\"}");
    text_mod("ctrl", "{\"version\":\"1.1\",\"name\":\"a\\u001bb\"}");
    text_mod("delete", "{\"version\":\"1.1\",\"name\":\"a\\u007f\"}");
    text_mod("unicode", "{\"version\":\"1.1\",\"name\":\"\\u00e9\"}");
    text_mod("emptyname", "{\"version\":\"1.1\",\"name\":\"\"}");
    text_mod("nullname", "{\"version\":\"1.1\",\"name\":null}");
    enum { BIG = 70000 };
    char *big = malloc(BIG);
    if (!big)
        return 2;
    memset(big, ' ', BIG);
    static const char head[] = "{\"version\":\"1.1\"}";
    for (size_t i = 0; head[i]; ++i)
        big[i] = head[i];
    make_mod("oversize", big, BIG);
    memset(big, '[', 60000);
    make_mod("deepjson", big, 60000);
    free(big);
    make_mod("Bad.Name", NULL, 0);

    EXPECT(Mods_Open(NULL, NULL, NULL) == MOTECH_ERR_INVALID);
    EXPECT(Mods_Open("", "good", NULL) == MOTECH_ERR_INVALID);
    EXPECT(Mods_Count() == 0 && Mods_Name(0) == NULL && Mods_Id(0) == NULL);
    EXPECT(Mods_Open(root, "absent", save) == MOTECH_ERR_NOT_FOUND && Mods_Count() == 0);
    EXPECT(Mods_Open(root, "cut", save) == MOTECH_ERR_NOT_FOUND);
    EXPECT(Mods_Open(root, "../mods", save) == MOTECH_ERR_NOT_FOUND);

    EXPECT(Mods_Open(root, "good", save) == MOTECH_OK);
    EXPECT(Mods_Count() == 6);
    EXPECT(find("") == 0 && find("dupkey") > 0 && find("good") > 0 && find("nameless") > 0 &&
           find("plain") > 0);
    EXPECT(Mods_Current() == find("good"));
    EXPECT(strcmp(Mods_Name(find("dupkey")), "Last") == 0);
    EXPECT(strcmp(Mods_Name(find("unicode")), "\u00e9") == 0);
    EXPECT(strcmp(Mods_Name(find("nameless")), "nameless") == 0);
    EXPECT(Mods_Name(-1) == NULL && Mods_Name(INT_MAX) == NULL && Mods_Id(INT_MIN) == NULL);

    Mods_Select(-1);
    Mods_Select(INT_MAX);
    Mods_Select(Mods_Current());
    EXPECT(saved[0] == '\0' && !Mods_Saving());
    save_ok = false;
    Mods_Select(find("plain"));
    EXPECT(strcmp(saved, "plain") == 0 && Mods_Current() == find("good") && !Mods_Saving());
    save_ok = true;
    Mods_Select(find("plain"));
    EXPECT(Mods_Current() == find("plain") && !Mods_Saving());
    EXPECT(Mods_Follow("zero") == MOTECH_ERR_NOT_FOUND && Mods_Current() == find("plain"));
    EXPECT(Mods_Follow(NULL) == MOTECH_OK && Mods_Current() == 0);
    Mods_Close();
    Mods_Close();

    char huge[8192];
    memset(huge, 'u', sizeof huge - 1u);
    huge[sizeof huge - 1u] = '\0';
    EXPECT(Mods_Open(huge, NULL, NULL) == MOTECH_ERR_INVALID && Mods_Count() == 0);
    EXPECT(Mods_Open("deep_mods_absent", "", NULL) == MOTECH_OK && Mods_Count() == 1);
    Mods_Select(0);
    Mods_Close();

    (void)nftw(root, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
    return deep_failures ? 1 : 0;
}
