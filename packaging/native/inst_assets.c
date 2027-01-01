/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game pack: the startup check (DESIGN 3) and the atomic extraction (DESIGN 5.2) of
 * <user>/games/<game_id>/<edition>.pk3 from a verified big-endian cartridge image. */
#define _XOPEN_SOURCE 700
#include "assets/pack_pk3.h"
#include "motech/pack.h"
#include "qcommon/com_sha256.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_import.h"
#include "packaging/native/inst_light.h"
#include "packaging/native/inst_record.h"
#include "packaging/native/inst_zip.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* The verified cartridge image name that must NEVER appear inside an installed .pk3 pack. */
#define INST_CART_FILE "rom.z64"
/* The largest pack.json read from a .pk3: a world descriptor makes it some tens of KiB. */
#define INST_MANIFEST_LIMIT (8u << 20)

static int join(char *out, size_t capacity, const char *a, const char *b) {
    int n = snprintf(out, capacity, "%s/%s", a, b);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

static bool is_dir(const char *path) {
    struct stat st;
    return !stat(path, &st) && S_ISDIR(st.st_mode);
}

static int remove_entry(const char *path, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st, (void)flag, (void)ftw;
    return remove(path);
}

/* Deletes a directory tree of ours (never follows links out of it). */
static int remove_tree(const char *path) {
    if (access(path, F_OK))
        return 0;
    return nftw(path, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
}

static int sync_dir(const char *path) {
#ifdef _WIN32
    (void)path;
    return 0;
#else
    int fd = open(path, O_RDONLY | O_DIRECTORY);
    if (fd < 0)
        return -1;
    int rc = fsync(fd);
    close(fd);
    return rc;
#endif
}

/* US v1.1 offsets from decomp 49455eea config.toml and the port manifest.
 * The boot product includes the exact IPL3 copy. The two debug regions and
 * the terminal fill begin at 0x101000, 0x1c0860 and 0x7a0ae8 respectively. */
static const InstPackSlice us_rev1_layout[] = {
    {"boot", 0, 0x101000},
    {"frontend-overlay", 0x16e000, 0x1c0860 - 0x16e000},
    {"graphics", 0x200000, 0x28b244 - 0x200000},
    {"audio", 0x28b244, 0x50f768 - 0x28b244},
    {"world", 0x50f768, 0x7a0ae8 - 0x50f768},
};
static const InstPackSlice de_layout[] = {
    {"boot", 0, 0x101000},
    {"frontend-overlay", 0x16e000, 0x52860},
    {"graphics", 0x200000, 0x28bb00 - 0x200000},
    {"audio", 0x28bb00, 0x510024 - 0x28bb00},
    {"world", 0x510024, 0x79e97c - 0x510024},
};
static const InstPackSlice eu_layout[] = {
    {"boot", 0, 0x101000},
    {"frontend-overlay", 0x16e000, 0x52bf0},
    {"graphics", 0x200000, 0x28b244 - 0x200000},
    {"audio", 0x28b244, 0x50f768 - 0x28b244},
    {"world", 0x50f768, 0x7a0b00 - 0x50f768},
};
static const InstPackSlice eu_x_layout[] = {
    {"boot", 0, 0x101000},
    {"frontend-overlay", 0x16e000, 0x52f5c},
    {"graphics", 0x200000, 0x290384 - 0x200000},
    {"audio", 0x290384, 0x5148a8 - 0x290384},
    {"world", 0x5148a8, 0x7a5c30 - 0x5148a8},
};
typedef struct {
    size_t target, source, bytes;
} InitializerCopy;

static const InitializerCopy us_initializers[] = {
#include "inst_us_trial.inc"
};
static const InitializerCopy de_initializers[] = {
#include "inst_de_trial.inc"
};
static const InitializerCopy eu_initializers[] = {
#include "inst_eu_trial.inc"
};
static const InitializerCopy eu_x_initializers[] = {
#include "inst_eu_x_trial.inc"
};

typedef struct {
    size_t record;
    uint16_t page, from, to, kind;
} WidgetIdMap;

static const WidgetIdMap de_widgets[] = {
#include "inst_de_widgets.inc"
};
static const WidgetIdMap eu_x_widgets[] = {
#include "inst_eu_x_widgets.inc"
};

typedef struct {
    const char *cart;
    size_t directory, data, end;
    const WidgetIdMap *widgets;
    size_t count;
} MenuArchiveLayout;

static const MenuArchiveLayout de_menu = {
    "de", 0x203b8c, 0x203d3c, 0x23bca0, de_widgets, sizeof de_widgets / sizeof de_widgets[0],
};
static const MenuArchiveLayout eu_menu = {"eu", 0x203898, 0x203a48, 0x23bc3c, NULL, 0};
static const MenuArchiveLayout eu_x_menu = {
    "eu-x", 0x2071a4, 0x207354, 0x240524, eu_x_widgets, sizeof eu_x_widgets / sizeof eu_x_widgets[0],
};

static uint16_t widget_word(const uint8_t *data) {
    return (uint16_t)((uint16_t)data[0] << 8 | data[1]);
}

static uint32_t widget_dword(const uint8_t *data) {
    return (uint32_t)widget_word(data) << 16 | widget_word(data + 2);
}

static bool map_menu_widgets(uint8_t *image, size_t bytes, const MenuArchiveLayout *layout) {
    enum { PAGE_COUNT = 36 };
    if (bytes < layout->end)
        return false;
    size_t starts[PAGE_COUNT], ends[PAGE_COUNT];
    size_t next = layout->data;
    for (size_t page = 0; page < PAGE_COUNT; page++) {
        const uint8_t *entry = image + layout->directory + page * 12;
        const size_t offset = widget_dword(entry), size = widget_dword(entry + 4);
        if (offset != next - layout->data || !size || size > layout->end - next) {
            fprintf(stderr, "installer: %s page %zu has invalid archive bounds\n", layout->cart, page);
            return false;
        }
        starts[page] = next;
        next += size;
        ends[page] = next;
    }
    if (next != layout->end)
        return false;
    for (size_t i = 0; i < layout->count; i++) {
        const WidgetIdMap *widget = &layout->widgets[i];
        bool inside = widget->page < PAGE_COUNT;
        if (inside) {
            const size_t start = starts[widget->page], end = ends[widget->page];
            const bool begins = widget->record >= start && widget->record <= end;
            inside = begins && end - widget->record >= 16;
        }
        /* the record's words are read only once it is known to lie in its page */
        const bool expected = inside && widget_word(image + widget->record + 12) == widget->from &&
                              widget_word(image + widget->record + 14) == widget->kind;
        if (!expected) {
            fprintf(stderr, "installer: %s page %u widget %u at 0x%zx has a different layout\n",
                    layout->cart, (unsigned)widget->page, (unsigned)widget->from, widget->record);
            return false;
        }
    }
    for (size_t i = 0; i < layout->count; i++) {
        const WidgetIdMap *widget = &layout->widgets[i];
        uint8_t *id = image + widget->record + 12;
        id[0] = (uint8_t)(widget->to >> 8);
        id[1] = (uint8_t)widget->to;
    }
    return true;
}

typedef struct {
    const char *cart;
    const char *version;
    const char *superseded_by; /* the later revision of the same cartridge, which leaves this one nothing to add */
    const InstPackSlice *layout;
    size_t count;
    const InitializerCopy *initializers;
    size_t initializer_count;
    size_t overlay_source, overlay_source_size;
    int32_t collision_pointer_delta;
    const MenuArchiveLayout *menu;
} RageWarsPackRecipe;

static const RageWarsPackRecipe ragewars_recipes[] = {
    {.cart = "us-rev1", .version = "ragewars-us-rev1-recipe-4", .layout = us_rev1_layout,
     .count = sizeof us_rev1_layout / sizeof us_rev1_layout[0]},
    {.cart = "us", .version = "ragewars-us-recipe-4", .superseded_by = "us-rev1", .layout = us_rev1_layout,
     .count = sizeof us_rev1_layout / sizeof us_rev1_layout[0], .initializers = us_initializers,
     .initializer_count = sizeof us_initializers / sizeof us_initializers[0],
     .overlay_source = 0x164000, .overlay_source_size = 0x51a50, .collision_pointer_delta = 0x6000},
    {.cart = "de", .version = "ragewars-de-recipe-4", .layout = de_layout,
     .count = sizeof de_layout / sizeof de_layout[0], .initializers = de_initializers,
     .initializer_count = sizeof de_initializers / sizeof de_initializers[0],
     .overlay_source = 0x166000, .overlay_source_size = 0x518d0, .collision_pointer_delta = 0x4000,
     .menu = &de_menu},
    {.cart = "eu", .version = "ragewars-eu-recipe-4", .layout = eu_layout,
     .count = sizeof eu_layout / sizeof eu_layout[0], .initializers = eu_initializers,
     .initializer_count = sizeof eu_initializers / sizeof eu_initializers[0],
     .overlay_source = 0x176000, .overlay_source_size = 0x52bf0, .collision_pointer_delta = -0xc000,
     .menu = &eu_menu},
    {.cart = "eu-x", .version = "ragewars-eu-x-recipe-4", .layout = eu_x_layout,
     .count = sizeof eu_x_layout / sizeof eu_x_layout[0], .initializers = eu_x_initializers,
     .initializer_count = sizeof eu_x_initializers / sizeof eu_x_initializers[0],
     .overlay_source = 0xf0000, .overlay_source_size = 0x52f5c, .collision_pointer_delta = -0x6000,
     .menu = &eu_x_menu},
};

static const RageWarsPackRecipe *ragewars_recipe(const char *cart) {
    for (size_t i = 0; i < sizeof ragewars_recipes / sizeof ragewars_recipes[0]; i++) {
        if (!strcmp(cart, ragewars_recipes[i].cart))
            return &ragewars_recipes[i];
    }
    return NULL;
}

/* The recipe that makes the packs of a version, NULL when this build has none. */
static const RageWarsPackRecipe *recipe_of_version(const char *version) {
    for (size_t i = 0; i < sizeof ragewars_recipes / sizeof ragewars_recipes[0]; i++) {
        if (!strcmp(version, ragewars_recipes[i].version))
            return &ragewars_recipes[i];
    }
    return NULL;
}

unsigned inst_assets_recipe_number(const char *edition_id) {
    const RageWarsPackRecipe *recipe = ragewars_recipe(edition_id);
    const char *dash = recipe ? strrchr(recipe->version, '-') : NULL;
    return dash ? (unsigned)strtoul(dash + 1, NULL, 10) : 1u;
}

static bool map_weapon_fields(uint8_t *image, const uint8_t *source, size_t bytes,
                              size_t source_records) {
    enum {
        target_records = 0x0d08ec, record_count = 22, stride = 0x60,
        charge = 0x18, end_links = 0x38, untyped_link_records = 3,
    };
    const size_t span = record_count * stride;
    const bool source_fits = source_records <= bytes && span <= bytes - source_records;
    const bool target_fits = target_records <= bytes && span <= bytes - target_records;
    if (!source_fits || !target_fits)
        return false;
    /* Non-rev1 cartridges preserve the rev1 weapon record order. The first three
     * records also need the zeroed class and AI links absent from the native
     * resident image. These spans hold identical words across the verified carts. */
    for (size_t i = 0; i < record_count; ++i) {
        const size_t offset = i * stride + charge;
        const size_t count = i < untyped_link_records ? end_links - charge : sizeof(uint32_t);
        memcpy(image + target_records + offset, source + source_records + offset, count);
    }
    return true;
}

static bool map_us_weapon_fields(uint8_t *image, const uint8_t *source, size_t bytes) {
    return map_weapon_fields(image, source, bytes, 0x0cb5bc);
}

static bool map_eu_x_weapon_fields(uint8_t *image, const uint8_t *source, size_t bytes) {
    return map_weapon_fields(image, source, bytes, 0x0ccc5c);
}

static bool map_eu_x_catalogue_fields(uint8_t *image, const uint8_t *source, size_t bytes) {
    static const struct {
        size_t source, target, count, stride, id_words;
    } tables[] = {
        /* g_ResultsRefreshtrialcataloguewidgetsWords1 (36 x 7 words, word 0 is a widget id) */
        {0x0eca94, 0x0e5294, 36, 28, 1},
        /* g_arenaCompatibilityTable (64 x 3 words, all 3 words are widget ids) */
        {0x0ece84, 0x0e5684, 64, 12, 3},
        /* g_catalogueArenaRecordWords (40 x 4 words, words 0 and 1 are widget ids or -1) */
        {0x0ed364, 0x0e5b64, 40, 16, 2},
    };
    const uint32_t id_shift = 4u, sentinel = 0xffffffffu;
    for (size_t t = 0; t < sizeof tables / sizeof tables[0]; ++t) {
        const size_t span = tables[t].count * tables[t].stride;
        const bool source_fits = tables[t].source <= bytes && span <= bytes - tables[t].source;
        const bool target_fits = tables[t].target <= bytes && span <= bytes - tables[t].target;
        if (!source_fits || !target_fits)
            return false;
        for (size_t i = 0; i < tables[t].count; ++i) {
            const uint8_t *row = source + tables[t].source + i * tables[t].stride;
            for (size_t w = 0; w < tables[t].id_words; ++w) {
                const uint32_t value = widget_dword(row + w * 4);
                if (value != sentinel && value < id_shift)
                    return false;
            }
        }
    }
    for (size_t t = 0; t < sizeof tables / sizeof tables[0]; ++t) {
        for (size_t i = 0; i < tables[t].count; ++i) {
            const uint8_t *src = source + tables[t].source + i * tables[t].stride;
            uint8_t *dst = image + tables[t].target + i * tables[t].stride;
            memcpy(dst, src, tables[t].stride);
            for (size_t w = 0; w < tables[t].id_words; ++w) {
                uint32_t value = widget_dword(src + w * 4);
                if (value != sentinel) {
                    value -= id_shift;
                    dst[w * 4] = (uint8_t)(value >> 24);
                    dst[w * 4 + 1] = (uint8_t)(value >> 16);
                    dst[w * 4 + 2] = (uint8_t)(value >> 8);
                    dst[w * 4 + 3] = (uint8_t)value;
                }
            }
        }
    }
    return true;
}

/* Copies every initializer of the recipe into the image. False for one outside the cartridge. */
static bool copy_initializers(uint8_t *image, const InstRom *rom, const RageWarsPackRecipe *recipe) {
    for (size_t i = 0; i < recipe->initializer_count; i++) {
        const InitializerCopy *row = &recipe->initializers[i];
        const bool from_fits = row->source <= rom->size && row->bytes <= rom->size - row->source;
        const bool to_fits = row->target <= rom->size && row->bytes <= rom->size - row->target;
        if (!from_fits || !to_fits)
            return false;
        memcpy(image + row->target, rom->bytes + row->source, row->bytes);
    }
    return true;
}

/* Maps the fields one edition lays out differently. */
static bool map_edition_fields(uint8_t *image, const InstRom *rom, const char *cart) {
    if (!strcmp(cart, "us"))
        return map_us_weapon_fields(image, rom->bytes, rom->size);
    if (!strcmp(cart, "eu-x"))
        return map_eu_x_weapon_fields(image, rom->bytes, rom->size) &&
               map_eu_x_catalogue_fields(image, rom->bytes, rom->size);
    return true;
}

/* Moves the pointers of the collision table and checks that the table is the expected one. */
static bool shift_collision_pointers(uint8_t *table, size_t bytes, const RageWarsPackRecipe *recipe) {
    for (size_t offset = 0; offset < bytes; offset += 40) {
        uint8_t *field = table + offset;
        uint32_t value = ((uint32_t)field[0] << 24) | ((uint32_t)field[1] << 16) |
                         ((uint32_t)field[2] << 8) | field[3];
        if (value) {
            value += (uint32_t)recipe->collision_pointer_delta;
            field[0] = (uint8_t)(value >> 24);
            field[1] = (uint8_t)(value >> 16);
            field[2] = (uint8_t)(value >> 8);
            field[3] = (uint8_t)value;
        }
    }
    char digest[65];
    Com_SHA256(table, bytes, digest);
    return !strcmp(digest, "71a44544c4112713cadc86ab5eb595b9f24ef1eaeade6c44ea692d0481bb7154");
}

static uint8_t *normalize_initializers(const InstRom *rom, const RageWarsPackRecipe *recipe) {
    enum { overlay_target = 0x16e000, collision_target = 0x1b94a0, collision_bytes = 1440 };
    const size_t overlay_size = recipe->layout[1].size;
    const bool source_fits = recipe->overlay_source <= rom->size &&
                             recipe->overlay_source_size <= rom->size - recipe->overlay_source;
    const bool sized = rom->size == 0x800000 && recipe->overlay_source_size <= overlay_size;
    if (!sized || !source_fits) {
        errno = EINVAL;
        return NULL;
    }
    uint8_t *image = malloc(rom->size);
    if (!image)
        return NULL;
    memcpy(image, rom->bytes, rom->size);
    memset(image + overlay_target, 0, overlay_size);
    memcpy(image + overlay_target, rom->bytes + recipe->overlay_source, recipe->overlay_source_size);
    bool ok = copy_initializers(image, rom, recipe);
    ok = ok && map_edition_fields(image, rom, recipe->cart);
    ok = ok && shift_collision_pointers(image + collision_target, collision_bytes, recipe);
    if (ok && recipe->menu)
        ok = map_menu_widgets(image, rom->size, recipe->menu);
    if (!ok) {
        free(image);
        errno = EINVAL;
        return NULL;
    }
    return image;
}

#ifdef RAGE_INSTALL_TEST
/* RAGE_INSTALL_FAIL_AFTER: the test suite's crash points inside an extraction. */
static void fail_point(const char *point, uint64_t written) {
    const char *at = getenv("RAGE_INSTALL_FAIL_AFTER");
    if (!at || !*at)
        return;
    char *end;
    unsigned long long bytes = strtoull(at, &end, 10);
    bool numeric = !*end && end != at;
    const bool reached = numeric && !strcmp(point, "bytes") && written >= bytes;
    const bool named = !numeric && !strcmp(at, point);
    if (reached || named)
        _exit(9);
}
#else
#define fail_point(point, written) ((void)0)
#endif

const char *inst_game_id(const InstGame *game) {
    if (game && game->game_id && game->game_id[0])
        return game->game_id;
    return game && game->game ? game->game : "ragewars";
}

/* Deletes a partial pack. One that stays is named, and the next startup check tries again. */
static void drop_partial(const char *path) {
    if (remove(path) && errno != ENOENT)
        fprintf(stderr, "installer: cannot delete %s: %s\n", path, strerror(errno));
}

/* True when the process that made a partial pack is another one and still runs. */
static bool partial_owner_alive(const char *name) {
    const char *tag = strstr(name, ".pk3.tmp.");
    const char *suffix = tag ? tag + strlen(".pk3.tmp.") : "";
    char *end = NULL;
    long pid = strtol(suffix, &end, 10);
    const bool numbered = end && *end == '\0' && pid > 0;
    if (!numbered || pid == (long)getpid())
        return false;
    return !kill((pid_t)pid, 0) || errno == EPERM;
}

/* Cleans stale .*.pk3.tmp.<pid> files from dead processes under <user>/games/<game_id>/. */
static void clean_games_dir(const char *games_dir) {
    DIR *dir = opendir(games_dir);
    if (!dir)
        return;
    char names[64][256];
    size_t count = 0;
    for (struct dirent *e; (e = readdir(dir)) && count < 64;) {
        if (e->d_name[0] != '.' || !strstr(e->d_name, ".pk3.tmp."))
            continue;
        if (strlen(e->d_name) < sizeof names[0])
            memcpy(names[count++], e->d_name, strlen(e->d_name) + 1);
    }
    closedir(dir);
    for (size_t i = 0; i < count; i++) {
        if (partial_owner_alive(names[i]))
            continue;
        char path[INST_PATH];
        if (!join(path, sizeof path, games_dir, names[i]) && remove_tree(path))
            fprintf(stderr, "installer: cannot delete %s: %s\n", path, strerror(errno));
    }
}

/* The pack line starts with the recipe's pack version, which inst_assets_verify_pk3 requires: a .pk3 of an older version
 * holds products this build reads wrongly. A dump with no recipe has no pack version. */
static void extracted_line(char *out, size_t capacity, const InstGame *game, const InstDump *dump) {
    const RageWarsPackRecipe *recipe = ragewars_recipe(dump->id);
    char when[32] = "unknown";
    time_t now = time(NULL);
    struct tm tm;
    if (gmtime_r(&now, &tm))
        strftime(when, sizeof when, "%Y-%m-%dT%H:%M:%SZ", &tm);
    const char *version = recipe ? recipe->version : "";
    snprintf(out, capacity, "%s%s%s %s", version, recipe ? " " : "", when, game->version);
}

/* True when the pack line names the recipe's current pack version. */
static bool pack_line_current(const char *line, const RageWarsPackRecipe *recipe) {
    const size_t length = strlen(recipe->version);
    return !strncmp(line, recipe->version, length) && line[length] == ' ';
}

static void manifest_for_pk3(InstManifest *m, const InstGame *game, const InstRom *rom, const RageWarsPackRecipe *beside) {
    const InstDump *dump = rom->dump;
    *m = (InstManifest){.format = INST_FORMAT, .file_count = 0};
    snprintf(m->game, sizeof m->game, "%s", inst_game_id(game));
    snprintf(m->dump, sizeof m->dump, "%s", dump->id);
    snprintf(m->dump_sha256, sizeof m->dump_sha256, "%s", dump->sha256);
    snprintf(m->source_order, sizeof m->source_order, "%s", inst_order_name(rom->order));
    extracted_line(m->extracted, sizeof m->extracted, game, dump);
    if (beside)
        snprintf(m->beside, sizeof m->beside, "%s", beside->version);
}

static InstAssetsStatus set(InstAssets *a, InstAssetsStatus status, const char *message) {
    a->status = status;
    snprintf(a->message, sizeof a->message, "%s", message);
    return status;
}

/* Required converted files inside a Rage Wars .pk3 archive. */
const char *const *inst_assets_required(size_t *count) {
    static const char *const required[] = {
        "data/catalog.json",
        "data/audio/cues.json",
        "audio/music/0052.mid",
        "data/music/0052.json",
        "textures/ui/0000.png",
        "fonts/menu_font.png",
        "fonts/prompt_font.png",
        "fonts/hud_font.png",
        "data/ui/buttons/atlas.json",
        "data/ui/buttons/cap-metrics.json",
        "data/ui_menu_font.bin",
        "data/ui_prompt_font.bin",
        "data/ui_hud_font_widths.bin",
        "textures/ui/focus_bar.png",
        "textures/ui/cursor.png",
        "textures/ui/cursor_hover.png",
        "textures/ui/cursor_tekbow.png",
        "textures/ui/cursor_tekbow_hover.png",
        "textures/ui/logo.png",
        "textures/ui/rock.png",
        "textures/ui/rock_inset.png",
        "textures/ui/whoosh_00.png",
        "textures/world/index.txt",
        "levels/0000/level.json",
    };
    *count = sizeof required / sizeof required[0];
    return required;
}

static bool pk3_media_complete(const Pack_Pk3 *pk3) {
    size_t count = 0;
    const char *const *required = inst_assets_required(&count);
    for (size_t i = 0; i < count; ++i) {
        if (!Pack_Pk3Exists(pk3, required[i]))
            return false;
    }
    return true;
}

#define MEDIA_MISSING "the extracted game pack lacks its audio, music, fonts or textures. Re-select your ROM to extract it fresh"

#define PACK_OLDER "the game pack was extracted by an older version. Supply your ROM again to extract it fresh"

/* What a check found in a sound pack. */
typedef struct {
    const InstDump *dump;
    const char *beside; /* the edition whose whole pack this one stands beside, NULL for a whole pack */
    bool lacking;       /* sound but for a file that the game asks for, which makes the pack INST_ASSETS_DAMAGED */
} PackFound;

/* Checks the entries of an open pack: their CRC-32 when asked, and that no cartridge image is among them. */
static InstAssetsStatus check_entries(const Pack_Pk3 *pk3, const char *pk3_path, bool payload_crc, char *err,
                                      size_t err_cap) {
    char reason[256] = "";
    if (payload_crc && Pack_Pk3Verify(pk3, reason, sizeof reason) != MOTECH_OK) {
        if (err && err_cap)
            snprintf(err, err_cap, "the pack %s is damaged (%s)", pk3_path, reason);
        return INST_ASSETS_DAMAGED;
    }
    if (Pack_Pk3Exists(pk3, INST_CART_FILE)) {
        if (err && err_cap)
            snprintf(err, err_cap, "the pack %s must not contain %s", pk3_path, INST_CART_FILE);
        return INST_ASSETS_DAMAGED;
    }
    return INST_ASSETS_OK;
}

/* Reads pack.json of an open pack. */
static InstAssetsStatus read_pack_index(const Pack_Pk3 *pk3, const char *pk3_path, InstManifest *m, char *err,
                                        size_t err_cap) {
    void *text = NULL;
    size_t text_size = 0;
    if (Pack_Pk3Read(pk3, INST_PACK_FILE, INST_MANIFEST_LIMIT, &text, &text_size) != MOTECH_OK) {
        if (err && err_cap)
            snprintf(err, err_cap, "the pack %s is missing %s", pk3_path, INST_PACK_FILE);
        return INST_ASSETS_DAMAGED;
    }
    const bool parsed = !memchr(text, 0, text_size) && !inst_manifest_parse((const char *)text, m);
    free(text);
    if (!parsed) {
        if (err && err_cap)
            snprintf(err, err_cap, "the pack index in %s is damaged", pk3_path);
        return INST_ASSETS_DAMAGED;
    }
    inst_manifest_release(m);
    if (m->format != INST_FORMAT) {
        if (err && err_cap)
            snprintf(err, err_cap, "the game pack has the format of another version. Supply your ROM again to extract it fresh");
        return INST_ASSETS_OLDER;
    }
    return INST_ASSETS_OK;
}

/* The dump a pack index names, when this version can run it. */
static const InstDump *index_dump(const InstGame *game, const InstManifest *m) {
    const char *gid = inst_game_id(game);
    const InstDump *dump =
        (!strcmp(m->game, gid) || !strcmp(m->game, game->game)) ? inst_dump_by_id(game, m->dump) : NULL;
    if (!dump || !dump->supported || strcmp(dump->sha256, m->dump_sha256))
        return NULL;
    return dump;
}

/* True for a pack of an older version, or one that stands beside a pack of another version. */
static bool pack_outdated(const InstManifest *m, const RageWarsPackRecipe *recipe, const RageWarsPackRecipe *beside) {
    const bool stale = recipe && !pack_line_current(m->extracted, recipe);
    const bool stranded = m->beside[0] && !beside;
    return stale || stranded;
}

/* Judges what the pack index names against this version and the files the pack holds. */
static InstAssetsStatus judge_index(const InstGame *game, const Pack_Pk3 *pk3, const InstManifest *m, PackFound *seen,
                                    char *err, size_t err_cap) {
    const InstDump *dump = index_dump(game, m);
    if (!dump) {
        if (err && err_cap)
            snprintf(err, err_cap, "the game pack names a dump this version cannot run");
        return INST_ASSETS_DAMAGED;
    }
    const RageWarsPackRecipe *recipe = ragewars_recipe(dump->id);
    const RageWarsPackRecipe *beside = m->beside[0] ? recipe_of_version(m->beside) : NULL;
    if (pack_outdated(m, recipe, beside)) {
        if (err && err_cap)
            snprintf(err, err_cap, "%s", PACK_OLDER);
        return INST_ASSETS_OLDER;
    }
    if (recipe && !beside && !pk3_media_complete(pk3)) {
        if (err && err_cap)
            snprintf(err, err_cap, "%s", MEDIA_MISSING);
        *seen = (PackFound){.dump = dump, .lacking = true};
        return INST_ASSETS_DAMAGED;
    }
    *seen = (PackFound){.dump = dump, .beside = beside ? beside->cart : NULL};
    return INST_ASSETS_OK;
}

InstAssetsStatus inst_assets_pack_index(const InstGame *game, const Pack_Pk3 *pk3, InstPackIndex *out) {
    *out = (InstPackIndex){0};
    if (!Pack_Pk3Exists(pk3, INST_PACK_FILE))
        return INST_ASSETS_MISSING;
    InstManifest m;
    InstAssetsStatus status = check_entries(pk3, "", false, NULL, 0);
    if (status == INST_ASSETS_OK)
        status = read_pack_index(pk3, "", &m, NULL, 0);
    if (status != INST_ASSETS_OK)
        return status;
    const InstDump *dump = index_dump(game, &m);
    if (!dump)
        return INST_ASSETS_DAMAGED;
    const RageWarsPackRecipe *recipe = ragewars_recipe(dump->id);
    const RageWarsPackRecipe *beside = m.beside[0] ? recipe_of_version(m.beside) : NULL;
    const bool older = pack_outdated(&m, recipe, beside);
    snprintf(out->stamp, sizeof out->stamp, "%s", m.extracted);
    out->media = recipe && !older && !beside;
    return older ? INST_ASSETS_OLDER : INST_ASSETS_OK;
}

/* Checks one .pk3 through its central directory and pack.json. payload_crc also reads every byte of every entry against
 * its CRC-32, which an import needs and a launch cannot afford on slow storage. */
static InstAssetsStatus check_pk3(const InstGame *game, const char *pk3_path, bool payload_crc,
                                  PackFound *found, char *err, size_t err_cap) {
    if (found)
        *found = (PackFound){0};
    char reason[256] = "";
    Pack_Pk3 *pk3 = Pack_Pk3Open(pk3_path, reason, sizeof reason);
    if (!pk3) {
        if (err && err_cap)
            snprintf(err, err_cap, "the pack %s is unreadable (%s)", pk3_path, reason);
        return INST_ASSETS_DAMAGED;
    }
    InstManifest m;
    PackFound seen = {0};
    InstAssetsStatus status = check_entries(pk3, pk3_path, payload_crc, err, err_cap);
    if (status == INST_ASSETS_OK)
        status = read_pack_index(pk3, pk3_path, &m, err, err_cap);
    if (status == INST_ASSETS_OK)
        status = judge_index(game, pk3, &m, &seen, err, err_cap);
    Pack_Pk3Close(pk3);
    if (found)
        *found = seen;
    if (status != INST_ASSETS_OK)
        return status;
    if (err && err_cap)
        snprintf(err, err_cap, "verified");
    return seen.beside ? INST_ASSETS_BESIDE : INST_ASSETS_OK;
}

InstAssetsStatus inst_assets_verify_pk3(const InstGame *game, const char *pk3_path, const InstDump **out_dump,
                                        char *err, size_t err_cap) {
    PackFound found;
    const InstAssetsStatus status = check_pk3(game, pk3_path, true, &found, err, err_cap);
    if (out_dump)
        *out_dump = found.lacking ? NULL : found.dump;
    return status;
}

/* Checks the installed pack of an edition without its payload. */
static InstAssetsStatus check_edition(const InstGame *game, const char *user, const char *edition_id, PackFound *found) {
    char pk3[INST_PATH];
    struct stat st;
    if (snprintf(pk3, sizeof pk3, "%s/games/%s/%s.pk3", user, inst_game_id(game), edition_id) >= (int)sizeof pk3)
        return INST_ASSETS_IO;
    if (stat(pk3, &st) != 0 || !S_ISREG(st.st_mode))
        return INST_ASSETS_MISSING;
    return check_pk3(game, pk3, false, found, NULL, 0);
}

/* True when an edition has a pack that plays on its own. */
static bool edition_whole(const InstGame *game, const char *user, const char *edition_id) {
    return check_edition(game, user, edition_id, NULL) == INST_ASSETS_OK;
}

bool inst_assets_pack_kept(const InstGame *game, const char *user, const char *edition_id) {
    PackFound found = {0};
    const InstAssetsStatus status = check_edition(game, user, edition_id, &found);
    if (status == INST_ASSETS_OK)
        return inst_edition_whole(game, user, edition_id);
    if (status == INST_ASSETS_BESIDE)
        return edition_whole(game, user, found.beside) && inst_edition_whole(game, user, edition_id);
    if (status != INST_ASSETS_MISSING)
        return false; /* an installed pack is mounted, so a stale or damaged one is always made again */
    const RageWarsPackRecipe *recipe = ragewars_recipe(edition_id);
    return recipe && recipe->superseded_by && edition_whole(game, user, recipe->superseded_by);
}

/* The pack of the baked light, which stands beside the editions and is none. */
#define LIGHT_FILE "ragewars-light.pk3"

/* The first edition with a sound whole pack to bake the light from. Fills that pack's path. */
static const InstDump *lit_edition(const InstGame *game, const char *games_dir, char *pack, size_t capacity) {
    const size_t dumps = inst_light_file_count ? game->dump_count : 0;
    for (size_t i = 0; i < dumps; ++i) {
        const InstDump *dump = &game->dumps[i];
        if (!ragewars_recipe(dump->id) || snprintf(pack, capacity, "%s/%s.pk3", games_dir, dump->id) >= (int)capacity)
            continue;
        if (!access(pack, F_OK) && check_pk3(game, pack, false, NULL, NULL, 0) == INST_ASSETS_OK)
            return dump;
    }
    return NULL;
}

int inst_assets_light(const InstGame *game, const char *user, InstExtractProgressFn cb, void *cb_ctx, char *err, size_t capacity) {
    char games_dir[INST_PATH], pack[INST_PATH], light[INST_PATH], partial[INST_PATH];
    if (snprintf(games_dir, sizeof games_dir, "%s/games/%s", user, inst_game_id(game)) >= (int)sizeof games_dir ||
        join(light, sizeof light, games_dir, LIGHT_FILE) ||
        snprintf(partial, sizeof partial, "%s/." LIGHT_FILE ".tmp.%ld", games_dir, (long)getpid()) >= (int)sizeof partial) {
        snprintf(err, capacity, "path too long");
        return -1;
    }
    const InstDump *edition = lit_edition(game, games_dir, pack, sizeof pack);
    if (!edition)
        return 0;
    if (!access(light, F_OK) && inst_light_current(light, edition->id))
        return 0;
    if (inst_light_build(pack, edition->id, partial, cb, cb_ctx, err, capacity))
        return -1;
#ifdef _WIN32
    drop_partial(light);
#endif
    if (rename(partial, light) != 0) {
        snprintf(err, capacity, "cannot install %s: %s", light, strerror(errno));
        drop_partial(partial);
        return -1;
    }
    if (sync_dir(games_dir))
        fprintf(stderr, "installer: %s is installed, but %s cannot be flushed: %s\n", light, games_dir, strerror(errno));
    return 0;
}

/* Names the pack the game starts from. */
static void take_pack(InstAssets *a, const char *pk3, const InstDump *dump) {
    a->dump = dump;
    snprintf(a->cart, sizeof a->cart, "%s", pk3);
}

/* The finding reported when no pack is usable. */
typedef struct {
    InstAssetsStatus status;
    char message[512];
} Worst;

/* Checks the catalog editions in priority order. True when one plays. */
static bool check_catalog(InstAssets *a, const InstGame *game, const char *games_dir, Worst *worst) {
    for (size_t i = 0; i < game->dump_count; ++i) {
        const InstDump *d = &game->dumps[i];
        char pk3[INST_PATH];
        if (snprintf(pk3, sizeof pk3, "%s/%s.pk3", games_dir, d->id) >= (int)sizeof pk3)
            continue;
        struct stat st;
        if (stat(pk3, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        PackFound found;
        char msg[512] = "";
        const InstAssetsStatus st_pk3 = check_pk3(game, pk3, false, &found, msg, sizeof msg);
        if (st_pk3 == INST_ASSETS_OK) {
            take_pack(a, pk3, found.dump);
            return true;
        }
        if (st_pk3 == INST_ASSETS_BESIDE)
            continue; /* it adds to the pack it stands beside and never plays alone */
        if (st_pk3 == INST_ASSETS_OLDER || worst->status == INST_ASSETS_MISSING) {
            worst->status = st_pk3;
            snprintf(worst->message, sizeof worst->message, "%s", msg);
        }
    }
    return false;
}

InstAssetsStatus inst_assets_check_covered(InstAssets *assets, const InstGame *game, const char *user) {
    for (size_t i = 0; i < game->dump_count; ++i) {
        char pk3[INST_PATH];
        PackFound found = {0};
        if (snprintf(pk3, sizeof pk3, "%s/games/%s/%s.pk3", user, inst_game_id(game), game->dumps[i].id) >= (int)sizeof pk3)
            continue;
        if (access(pk3, F_OK) || check_pk3(game, pk3, false, &found, NULL, 0) != INST_ASSETS_DAMAGED || !found.lacking)
            continue;
        take_pack(assets, pk3, found.dump);
        return set(assets, INST_ASSETS_OK, "verified");
    }
    return assets->status;
}

/* Checks for a .pk3 in the games folder that the catalog does not name. */
static void check_strays(InstAssets *a, const InstGame *game, const char *games_dir, Worst *worst) {
    DIR *dir = opendir(games_dir);
    if (!dir)
        return;
    for (struct dirent *e; (e = readdir(dir));) {
        const size_t n = strlen(e->d_name);
        if (e->d_name[0] == '.' || n < 5 || strcmp(e->d_name + n - 4, ".pk3") != 0)
            continue;
        if (!strcmp(e->d_name, LIGHT_FILE))
            continue;
        char pk3[INST_PATH];
        if (join(pk3, sizeof pk3, games_dir, e->d_name))
            continue;
        PackFound found;
        char msg[512] = "";
        const InstAssetsStatus st_pk3 = check_pk3(game, pk3, false, &found, msg, sizeof msg);
        if (st_pk3 == INST_ASSETS_OK) {
            take_pack(a, pk3, found.dump);
            worst->status = INST_ASSETS_OK;
            snprintf(worst->message, sizeof worst->message, "verified");
            break;
        }
        if (st_pk3 != INST_ASSETS_BESIDE && worst->status == INST_ASSETS_MISSING) {
            worst->status = st_pk3;
            snprintf(worst->message, sizeof worst->message, "%s", msg);
        }
    }
    closedir(dir);
}

/* Checks <root>/games/<game_id>/ .pk3 packs in catalog order (then any stray .pk3) and stops at the first usable one. */
static InstAssetsStatus check_games_root(InstAssets *a, const InstGame *game, const char *root) {
    *a = (InstAssets){0};
    char games_dir[INST_PATH];
    const char *gid = inst_game_id(game);
    if (snprintf(games_dir, sizeof games_dir, "%s/games/%s", root, gid) >= (int)sizeof games_dir)
        return set(a, INST_ASSETS_IO, "path too long");
    snprintf(a->dir, sizeof a->dir, "%s", games_dir);
    clean_games_dir(games_dir);

    if (!is_dir(games_dir))
        return set(a, INST_ASSETS_MISSING, "no extracted game packs");

    Worst worst = {.status = INST_ASSETS_MISSING, .message = "no extracted game packs"};
    if (check_catalog(a, game, games_dir, &worst))
        return set(a, INST_ASSETS_OK, "verified");
    check_strays(a, game, games_dir, &worst);
    return set(a, worst.status, worst.message);
}

InstAssetsStatus inst_assets_check(InstAssets *assets, const InstGame *game, const char *user,
                                   const char *prog) {
    InstAssetsStatus status = check_games_root(assets, game, user);
    if (status == INST_ASSETS_OK) {
        return status;
    }
    if (status == INST_ASSETS_MISSING && prog && *prog) {
        InstAssets shipped;
        if (check_games_root(&shipped, game, prog) == INST_ASSETS_OK) {
            shipped.predistributed = true;
            *assets = shipped;
            return INST_ASSETS_OK;
        }
    }
    /* Detect retired legacy <user>/base/ tree so players get a clear upgrade notice. */
    if (status == INST_ASSETS_MISSING) {
        char old_base[INST_PATH];
        if (!join(old_base, sizeof old_base, user, MOTECH_PACK_BASE_DIR) && is_dir(old_base)) {
            char old_pack[INST_PATH], old_man[INST_PATH];
            const bool indexed = !join(old_pack, sizeof old_pack, old_base, INST_PACK_FILE) && !access(old_pack, F_OK);
            const bool listed = !join(old_man, sizeof old_man, old_base, "MANIFEST") && !access(old_man, F_OK);
            if (indexed || listed) {
                return set(assets, INST_ASSETS_OLDER,
                           "the game data was extracted by an older version. Supply your ROM again to extract it fresh");
            }
        }
    }
    return status;
}

/* The whole pack of the first edition before this one in catalog order, beside which a new pack stands. Fills its path. NULL
 * when the new pack must be whole. */
static const RageWarsPackRecipe *pack_beside(const InstGame *game, const char *user, const char *edition_id, char *path,
                                             size_t capacity) {
    for (size_t i = 0; i < game->dump_count && strcmp(game->dumps[i].id, edition_id) != 0; ++i) {
        const RageWarsPackRecipe *recipe = ragewars_recipe(game->dumps[i].id);
        if (!recipe || check_edition(game, user, recipe->cart, NULL) != INST_ASSETS_OK)
            continue;
        const int n = snprintf(path, capacity, "%s/games/%s/%s.pk3", user, inst_game_id(game), recipe->cart);
        return n > 0 && (size_t)n < capacity ? recipe : NULL;
    }
    return NULL;
}

/* One extraction, from the ROM to the pack that is not in its place yet. */
typedef struct {
    const InstGame *game;
    const InstRom *rom;
    const char *pk3; /* the partial pack */
    InstImportManifest manifest;
    InstExtractProgressFn cb;
    void *cb_ctx;
    char *err;
    size_t capacity;
} Extraction;

/* Imports the cartridge by its recipe. The import reads every byte of its pack back, which is the one verification. */
static int extract_recipe(const Extraction *x, const RageWarsPackRecipe *recipe) {
    InstRom normalized = *x->rom;
    if (recipe->initializer_count) {
        normalized.bytes = normalize_initializers(x->rom, recipe);
        if (!normalized.bytes) {
            snprintf(x->err, x->capacity, "cannot normalize ROM initializers");
            return -1;
        }
    }
    fail_point("bytes", x->rom->size / 2);
    const int rc = inst_import_media_pk3(&normalized, x->rom->bytes, recipe->layout, recipe->count, &x->manifest, x->pk3,
                                         x->cb, x->cb_ctx, NULL, x->err, x->capacity);
    if (normalized.bytes != x->rom->bytes)
        free(normalized.bytes);
    return rc;
}

int inst_assets_hud_font(const InstRom *rom, uint8_t **rgba, uint32_t *width, uint32_t *height, uint8_t widths[96]) {
    const bool supported = rom && rom->kind == INST_ROM_SUPPORTED;
    if (!supported || !rom->dump || !rom->bytes) {
        errno = EINVAL;
        return -1;
    }
    const RageWarsPackRecipe *recipe = ragewars_recipe(rom->dump->id);
    const InstPackSlice *world = NULL;
    for (size_t i = 0; recipe && i < recipe->count; ++i)
        if (!strcmp(recipe->layout[i].name, "world"))
            world = &recipe->layout[i];
    if (!world) {
        errno = ENOENT;
        return -1;
    }
    if (world->offset > rom->size || world->size > rom->size - world->offset) {
        errno = EINVAL;
        return -1;
    }
    uint8_t *normalized = recipe->initializer_count ? normalize_initializers(rom, recipe) : NULL;
    if (recipe->initializer_count && !normalized)
        return -1;
    const uint8_t *bytes = normalized ? normalized : rom->bytes;
    const int rc = inst_images_build_font(bytes + world->offset, world->size, rgba, width, height, widths);
    const int saved = errno;
    free(normalized);
    errno = saved;
    return rc;
}

/* Fills the pack of a dump without a recipe: its metadata and pack.json. */
static int add_metadata(const Extraction *x, InstZipWriter *w) {
    char meta[256];
    const int n = snprintf(meta, sizeof meta, "{\"dump\":\"%s\",\"sha256\":\"%s\",\"size\":%u}\n", x->rom->dump->id,
                           x->rom->sha256, (unsigned)x->rom->size);
    if (x->cb)
        x->cb(0.3f, "Writing pack metadata...", x->cb_ctx);
    fail_point("bytes", x->rom->size / 2);
    if (n <= 0 || inst_zip_writer_add(w, "data/cart_meta.json", meta, (size_t)n) != 0) {
        snprintf(x->err, x->capacity, "cannot add cart metadata to pk3");
        return -1;
    }
    fail_point("manifest", 0);
    if (inst_zip_writer_add(w, INST_PACK_FILE, x->manifest.text, x->manifest.size) != 0) {
        snprintf(x->err, x->capacity, "cannot add pack.json to pk3");
        return -1;
    }
    return 0;
}

/* Writes and verifies the pack of a synthetic test dump without a Rage Wars recipe: a clean metadata-only STORE .pk3 (no
 * rom.z64). */
static int extract_metadata(const Extraction *x) {
    char why[512] = "";
    InstZipWriter *w = inst_zip_writer_create(x->pk3, why, sizeof why);
    if (!w) {
        snprintf(x->err, x->capacity, "cannot create %s: %s", x->pk3, why);
        return -1;
    }
    if (add_metadata(x, w)) {
        inst_zip_writer_abort(w);
        return -1;
    }
    if (inst_zip_writer_finish(w, why, sizeof why) != 0) {
        snprintf(x->err, x->capacity, "cannot finalize pk3: %s", why);
        return -1;
    }
    if (x->cb)
        x->cb(0.95f, "Verifying pack...", x->cb_ctx);
    PackFound found;
    if (check_pk3(x->game, x->pk3, true, &found, why, sizeof why) == INST_ASSETS_OK && found.dump == x->rom->dump)
        return 0;
    snprintf(x->err, x->capacity, "extracted pack failed verification: %s", why);
    return -1;
}

/* Puts a verified pack into its place. */
static int install_pack(const char *partial, const char *final, const char *games_dir, char *err, size_t capacity) {
    fail_point("manifest", 0);
    fail_point("rename", 0);
#ifdef _WIN32
    drop_partial(final);
#endif
    if (rename(partial, final) != 0) {
        snprintf(err, capacity, "cannot install %s: %s", final, strerror(errno));
        return -1;
    }
    if (sync_dir(games_dir))
        fprintf(stderr, "installer: %s is installed, but %s cannot be flushed: %s\n", final, games_dir, strerror(errno));
    return 0;
}

/* Writes the partial pack, by the recipe of the dump or as metadata only. */
static int extract_partial(const Extraction *x, const RageWarsPackRecipe *recipe) {
    return recipe ? extract_recipe(x, recipe) : extract_metadata(x);
}

/* Names the games folder, the partial pack and the pack of one extraction. False when a path does not fit. */
static bool pack_paths(const char *user, const char *gid, const char *edition, char games_dir[INST_PATH],
                       char partial[INST_PATH], char final[INST_PATH]) {
    if (snprintf(games_dir, INST_PATH, "%s/games/%s", user, gid) >= INST_PATH)
        return false;
    if (snprintf(partial, INST_PATH, "%s/.%s.pk3.tmp.%ld", games_dir, edition, (long)getpid()) >= INST_PATH)
        return false;
    return snprintf(final, INST_PATH, "%s/%s.pk3", games_dir, edition) < INST_PATH;
}

/* The pack.json text of a new pack, or NULL. */
static char *new_pack_index(const InstGame *game, const InstRom *rom, const RageWarsPackRecipe *beside, size_t *length) {
    InstManifest m;
    manifest_for_pk3(&m, game, rom, beside);
    char *text = inst_manifest_text(&m, length);
    if (!text || !*length) {
        free(text);
        return NULL;
    }
    return text;
}

/* Puts the extracted partial pack into its place, or deletes it after a failure or a cancel. */
static int finish_extraction(int rc, InstProgress *progress, size_t rom_size, const char *partial, const char *final,
                             const char *games_dir, char *err, size_t capacity) {
    if (!rc && progress && atomic_load(&progress->cancel))
        rc = 1;
    if (!rc && progress)
        atomic_store(&progress->done, (uint_fast64_t)rom_size);
    if (!rc)
        rc = install_pack(partial, final, games_dir, err, capacity);
    if (rc)
        drop_partial(partial);
    return rc;
}

/* Writes the partial pack beside the installed one that it goes with, if there is any. */
static int extract_beside(Extraction *x, const char *user, const InstProgress *progress) {
    char beside_pk3[INST_PATH];
    const char *edition = x->rom->dump->id;
    const RageWarsPackRecipe *recipe = ragewars_recipe(edition);
    const RageWarsPackRecipe *beside = recipe ? pack_beside(x->game, user, edition, beside_pk3, sizeof beside_pk3) : NULL;
    size_t length = 0;
    char *index = new_pack_index(x->game, x->rom, beside, &length);
    if (!index) {
        snprintf(x->err, x->capacity, "cannot format pack.json");
        return -1;
    }
    x->manifest = (InstImportManifest){.text = index, .size = length, .beside_path = beside ? beside_pk3 : NULL,
                                       .cancel = progress ? &progress->cancel : NULL};
    const int rc = extract_partial(x, recipe);
    const int saved = errno;
    free(index);
    errno = saved;
    return rc;
}

int inst_assets_extract_stage(const InstGame *game, const char *user, const InstRom *rom, InstProgress *progress,
                              InstExtractProgressFn cb, void *cb_ctx, const char *stage, char *err, size_t capacity) {
    if (!rom || rom->kind != INST_ROM_SUPPORTED || !rom->dump) {
        snprintf(err, capacity, "only a supported dump can be extracted");
        errno = EINVAL;
        return -1;
    }
    char pk3[INST_PATH];
    if (snprintf(pk3, sizeof pk3, "%s/%s.pk3", stage, rom->dump->id) >= (int)sizeof pk3) {
        snprintf(err, capacity, "path too long");
        errno = ENAMETOOLONG;
        return -1;
    }
    Extraction x = {.game = game, .rom = rom, .pk3 = pk3, .cb = cb, .cb_ctx = cb_ctx, .err = err, .capacity = capacity};
    const int rc = extract_beside(&x, user, progress);
    return progress && atomic_load(&progress->cancel) ? 1 : rc;
}

int inst_assets_extract_pk3(const InstGame *game, const char *user, const InstRom *rom, InstProgress *progress,
                            InstExtractProgressFn cb, void *cb_ctx, char *out_pk3_path, size_t out_pk3_cap,
                            char *err, size_t capacity) {
    if (!rom || rom->kind != INST_ROM_SUPPORTED || !rom->dump) {
        snprintf(err, capacity, "only a supported dump can be extracted");
        return -1;
    }
    const char *gid = inst_game_id(game), *edition = rom->dump->id;
    if (inst_user_prepare_game(user, gid) != 0) {
        snprintf(err, capacity, "cannot prepare %s/games/%s: %s", user, gid, strerror(errno));
        return -1;
    }
    char games_dir[INST_PATH], tmp_pk3[INST_PATH], final_pk3[INST_PATH];
    if (!pack_paths(user, gid, edition, games_dir, tmp_pk3, final_pk3)) {
        snprintf(err, capacity, "path too long");
        return -1;
    }
    if (progress) {
        atomic_store(&progress->total, (uint_fast64_t)rom->size);
        atomic_store(&progress->done, 0);
        if (atomic_load(&progress->cancel))
            return 1;
    }
    drop_partial(tmp_pk3);
    fail_point("bytes", 0);

    Extraction x = {.game = game, .rom = rom, .pk3 = tmp_pk3, .cb = cb, .cb_ctx = cb_ctx, .err = err, .capacity = capacity};
    int rc = extract_beside(&x, user, progress);
    rc = finish_extraction(rc, progress, rom->size, tmp_pk3, final_pk3, games_dir, err, capacity);
    if (rc)
        return rc;
    inst_edition_renew(game, user, edition);
    if (out_pk3_path && out_pk3_cap)
        snprintf(out_pk3_path, out_pk3_cap, "%s", final_pk3);
    if (cb)
        cb(1.0f, "Pack installed.", cb_ctx);
    return 0;
}
