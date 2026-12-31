/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The steel cap pack loader (code/ui/steel_pack.c): the committed pack loads, and a damaged atlas.json is refused with the
 * pack in use left alone, so no rectangle the renderer copies ever reaches outside a picture or a cap. The same holds for
 * cap-metrics.json. */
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

/* The two tables of the pack, and the text one of them reads as, or NULL for the committed file. */
typedef enum { ATLAS, METRICS, TABLES } Table;
static const char *const k_tables[TABLES] = {"data/ui/buttons/atlas.json", "data/ui/buttons/cap-metrics.json"};
static const char *g_lent;
static Table g_table;

static int lent_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    (void)self;
    const char *name = k_tables[g_table];
    const size_t length = strlen(path), tail = strlen(name);
    if (g_lent && length >= tail && strcmp(path + length - tail, name) == 0) {
        char *copy = strdup(g_lent);
        if (!copy)
            return MOTECH_ERR_NOMEM;
        *data = copy;
        *size = strlen(copy);
        return MOTECH_OK;
    }
    const MoTechFs *real = motech_fs_host();
    return real->read(real->self, path, max, data, size);
}

static int load(Table table, const char *text)
{
    MoTechFs lent = *motech_fs_host();
    lent.read = lent_read;
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, &lent);
    g_table = table;
    g_lent = text;
    int status = vfs ? motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) : MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK)
        status = SteelPack_Load(vfs);
    motech_vfs_destroy(vfs);
    g_lent = nullptr;
    return status;
}

/* A committed table with the first `from` after `after` replaced by `to`. */
static char *damaged(const char *table, const char *after, const char *from, const char *to)
{
    const char *start = strstr(table, after);
    const char *at = start ? strstr(start, from) : nullptr;
    check(at != nullptr, from);
    if (!at)
        return nullptr;
    const size_t room = strlen(table) + strlen(to) + 1;
    char *out = calloc(room, 1);
    if (out)
        Com_Text(out, room, "%.*s%s%s", (int)(at - table), table, to, at + strlen(from));
    return out;
}

typedef struct Damage {
    const char *after, *from, *to, *what;
} Damage;

static void refuses(Table table, const char *text, const Damage *cases, size_t count)
{
    const SteelPack *good = SteelPack_Current();
    for (size_t i = 0; i < count; ++i) {
        char *bad = damaged(text, cases[i].after, cases[i].from, cases[i].to);
        check(bad && load(table, bad) == MOTECH_ERR_FORMAT, cases[i].what);
        check(SteelPack_Current() == good, "a refused load leaves the pack in use");
        free(bad);
    }
    char *cut = strndup(text, strlen(text) / 2);
    check(cut && load(table, cut) == MOTECH_ERR_FORMAT && SteelPack_Current() == good, "a cut table is refused");
    free(cut);
}

static void test_damaged_atlas(const char *atlas)
{
    static const Damage cases[] = {
        {"{", "\"height\": 13", "\"height\": 12", "a cap height other than the 13 rows"},
        {"{", "\"height\": 13", "\"height\": 99999999999", "a height past an int"},
        {"{", "\"height\": 13", "\"height\": x", "a height that is no number"},
        {"{", "\"height\": 13,", "", "no height"},
        {"\"legacy_a\"", "\"w\": 13", "\"w\": 57", "an icon wider than the widest cap"},
        {"\"legacy_a\"", "\"w\": 13", "\"w\": 0", "an icon of no width"},
        {"\"legacy_a\"", "\"h\": 13", "\"h\": 14", "an icon taller than a cap"},
        {"\"legacy_a\"", "\"h\": 13", "\"h\": 12", "an icon shorter than a cap"},
        {"\"legacy_a\"", "\"x\": 0", "\"x\": -1", "an icon left of the atlas"},
        {"\"legacy_a\"", "\"x\": 0", "\"x\": 20000", "an icon right of the atlas"},
        {"\"legacy_a\"", "\"y\": 0", "\"y\": 10984", "an icon below the atlas"},
        {"\"legacy_a\"", "\"y\": 0", "\"y\": 2147483647", "an icon whose edge would overflow"},
        {"\"legacy_a\"", "\"y\": 0", "\"y\": 0.5", "a row that is no whole number"},
        {"{", "\"icons\"", "\"pictures\"", "no icon table"},
        {"{", "\"legacy_a\"", "\"kb_a\"", "a key with a stored picture in the place of a button"},
        {"{", "\"icons\": {", "\"icons\": {\"kb_a\": {\"x\": 0, \"y\": 0, \"w\": 13, \"h\": 13},", "a stored key beside every button"},
        {"{", "\"icons\": {", "\"icons\": {\"mouse_4\": {\"x\": 0, \"y\": 0, \"w\": 13, \"h\": 13},", "a stored picture of a drawn icon"},
        {"{", "\"pad_dpad_up\"", "\"pad_dpad_top\"", "no picture for an icon that shares it"},
    };
    refuses(ATLAS, atlas, cases, sizeof cases / sizeof cases[0]);
}

static void test_damaged_metrics(const char *metrics)
{
    static const Damage cases[] = {
        {"{", "\"height\": 13", "\"height\": 26", "slices of another height"},
        {"\"key\"", "\"left\": 6", "\"left\": 7", "a left slice of another width"},
        {"\"key\"", "\"middle\": 16", "\"middle\": 1", "a middle slice of another width"},
        {"\"key\"", "\"middle\": 16", "\"middle\": 0", "a middle slice of no width"},
        {"\"key\"", "\"right\": 6", "\"right\": 5", "a right slice of another width"},
        {"\"key\"", "\"least\": 13", "\"least\": 11", "a narrowest key its two ends do not fit"},
        {"\"key\"", "\"least\": 13", "\"least\": 57", "a narrowest key wider than the widest cap"},
        {"\"key\"", "\"pad\": 3", "\"pad\": -3", "a negative padding"},
        {"\"key\"", "\"pad\": 3", "\"pad\": 20", "a padding that leaves no room for the longest key"},
        {"{", "\"pill-red\"", "\"pill-blue\"", "no slices for START"},
        {"\"font\"", "\"top\": 0", "\"top\": 1", "a font that does not fill the cap"},
        {"\"font\"", "\"space\": 4", "\"space\": 0", "a space of no width"},
        {"\"glyphs\"", "\"A\"", "\"AB\"", "a letter of two characters"},
        {"\"glyphs\"", "\"A\"", "\"\"", "a letter of no character"},
        {"\"glyphs\"", "\"A\"", "\"a\"", "no letter for the A key"},
        {"\"glyphs\"", "\"\u2191\"", "\"\u21D1\"", "no arrow for the Up key"},
        {"\"glyphs\"", "\"?\"", "\"~\"", "no question mark for what the font lacks"},
        {"\"glyphs\"", "\"x\": 0", "\"x\": 100000", "a letter outside the font"},
        {"\"glyphs\"", "\"w\": 7", "\"w\": -3", "a letter of negative width"},
        {"\"font\"", "\"glyphs\"", "\"letters\"", "no letters"},
    };
    refuses(METRICS, metrics, cases, sizeof cases / sizeof cases[0]);
}

/** Reads a committed table as text. */
static char *read_table(Table table)
{
    char path[128];
    Com_Text(path, sizeof path, "code/assets/ui/%s", k_tables[table]);
    const MoTechFs *fs = motech_fs_host();
    void *data = nullptr;
    size_t size = 0;
    if (fs->read(fs->self, Test_SourcePath(path), 1u << 20u, &data, &size) != MOTECH_OK) {
        (void)fprintf(stderr, "FAIL: %s does not read\n", path);
        exit(EXIT_FAILURE);
    }
    char *text = strndup(data, size);
    free(data);
    if (!text)
        exit(EXIT_FAILURE);
    return text;
}

int main(void)
{
    char *atlas = read_table(ATLAS), *metrics = read_table(METRICS);
    check(load(ATLAS, nullptr) == MOTECH_OK, "the committed pack loads");
    const SteelPack *good = SteelPack_Current();
    check(good && good->icon_count == 84 && good->glyph_count > 0, "and holds its tables");
    test_damaged_atlas(atlas);
    test_damaged_metrics(metrics);
    check(SteelPack_Load(nullptr) == MOTECH_ERR_INVALID && SteelPack_Current() == good, "no vfs is refused");
    check(load(ATLAS, nullptr) == MOTECH_OK && steel_icon_exists("legacy_start"), "a second load replaces the pack");
    free(atlas);
    free(metrics);
    SteelPack_Unload();
    SteelPack_Unload();
    check(SteelPack_Current() == nullptr, "an unload leaves no pack, twice over");
    (void)printf("steel_pack: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
