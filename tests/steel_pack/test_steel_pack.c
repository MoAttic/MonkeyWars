/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The steel cap pack loader (code/ui/steel_pack.c): the committed pack loads, and a damaged atlas.json is refused with the
 * pack in use left alone, so no rectangle the renderer copies ever reaches outside a picture or a cap. */
#include "motech/fs.h"
#include "motech/pack.h"
#include "qcommon/com_format.h"
#include "ui/steel_caps.h"
#include "ui/steel_pack.h"
#include "../source_tree.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks;
static int g_failures;

static void check(bool cond, const char *msg)
{
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

/* The text atlas.json reads as, or NULL for the committed file. */
static const char *g_atlas;

static int lent_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    (void)self;
    static const char name[] = "data/ui/buttons/atlas.json";
    const size_t length = strlen(path);
    if (g_atlas && length >= sizeof name - 1 && strcmp(path + length - (sizeof name - 1), name) == 0) {
        char *copy = strdup(g_atlas);
        if (!copy)
            return MOTECH_ERR_NOMEM;
        *data = copy;
        *size = strlen(copy);
        return MOTECH_OK;
    }
    const MoTechFs *real = motech_fs_host();
    return real->read(real->self, path, max, data, size);
}

static int load(const char *atlas)
{
    MoTechFs lent = *motech_fs_host();
    lent.read = lent_read;
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, &lent);
    g_atlas = atlas;
    int status = vfs ? motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) : MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK)
        status = SteelPack_Load(vfs);
    motech_vfs_destroy(vfs);
    g_atlas = nullptr;
    return status;
}

/* The committed atlas.json with the first `from` replaced by `to`. */
static char *damaged(const char *atlas, const char *from, const char *to)
{
    const char *at = strstr(atlas, from);
    check(at != nullptr, from);
    if (!at)
        return nullptr;
    const size_t room = strlen(atlas) + strlen(to) + 1;
    char *out = calloc(room, 1);
    if (out)
        Com_Text(out, room, "%.*s%s%s", (int)(at - atlas), atlas, to, at + strlen(from));
    return out;
}

static void test_damaged_atlas(const char *atlas)
{
    static const struct {
        const char *from, *to, *what;
    } cases[] = {
        {"\"height\": 13", "\"height\": 12", "a cap height other than the 13 rows"},
        {"\"height\": 13", "\"height\": 99999999999", "a height past an int"},
        {"\"height\": 13", "\"height\": x", "a height that is no number"},
        {"[236,228,208]", "[300,228,208]", "a tone past a byte"},
        {"[236,228,208]", "[236,228]", "a tone short of a channel"},
        {"\"w\":13", "\"w\":49", "an icon wider than the widest cap"},
        {"\"w\":13", "\"w\":0", "an icon of no width"},
        {"\"h\":13", "\"h\":14", "an icon taller than a cap"},
        {"\"x\":0,", "\"x\":-1,", "an icon left of the atlas"},
        {"\"x\":0,", "\"x\":20000,", "an icon right of the atlas"},
        {"\"y\":0,", "\"y\":10984,", "an icon below the atlas"},
        {"\"y\":0,", "\"y\":2147483647,", "an icon whose edge would overflow"},
        {"\"'\":{\"x\":0,\"w\":1}", "\"'\":{\"x\":100000,\"w\":1}", "a glyph outside the font"},
        {"\"'\":{\"x\":0,\"w\":1}", "\"'\":{\"x\":0,\"w\":-3}", "a glyph of negative width"},
        {"\"icons\": {", "\"icons\": {}, \"old\": {", "no icon at all"},
        {"\"glyphs\"", "\"letters\"", "no glyph table"},
    };
    check(load(nullptr) == MOTECH_OK, "the committed pack loads");
    const SteelPack *good = SteelPack_Current();
    check(good && good->icon_count > 0 && good->glyph_count > 0 && good->cap_h == STEEL_CAP_H, "and holds its tables");
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        char *bad = damaged(atlas, cases[i].from, cases[i].to);
        check(bad && load(bad) == MOTECH_ERR_FORMAT, cases[i].what);
        check(SteelPack_Current() == good, "a refused load leaves the pack in use");
        free(bad);
    }
    char *cut = strndup(atlas, strlen(atlas) / 2);
    check(cut && load(cut) != MOTECH_OK && SteelPack_Current() == good, "a cut file is refused");
    free(cut);
    check(SteelPack_Load(nullptr) == MOTECH_ERR_INVALID && SteelPack_Current() == good, "no vfs is refused");
    check(load(nullptr) == MOTECH_OK && steel_icon_exists("kb_enter"), "a second load replaces the pack");
}

int main(void)
{
    const MoTechFs *fs = motech_fs_host();
    void *data = nullptr;
    size_t size = 0;
    if (fs->read(fs->self, Test_SourcePath("code/assets/ui/data/ui/buttons/atlas.json"), 1u << 20u, &data, &size) != MOTECH_OK) {
        (void)fprintf(stderr, "FAIL: the committed atlas.json does not read\n");
        return EXIT_FAILURE;
    }
    test_damaged_atlas(data);
    free(data);
    SteelPack_Unload();
    SteelPack_Unload();
    check(SteelPack_Current() == nullptr, "an unload leaves no pack, twice over");
    (void)printf("steel_pack: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
