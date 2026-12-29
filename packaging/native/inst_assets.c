/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game pack: the startup check (DESIGN 3) and the atomic extraction (DESIGN 5.2) of
 * <user>/games/<game_id>/<edition>.pk3 from a verified big-endian cartridge image. */
#define _XOPEN_SOURCE 700
#include "assets/pack_pk3.h"
#include "motech/pack.h"
#include "qcommon/com_sha256.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_import.h"
#include "packaging/native/inst_light.h"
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
    const InstPackSlice *layout;
    size_t count;
    const InitializerCopy *initializers;
    size_t initializer_count;
    size_t overlay_source, overlay_source_size;
    int32_t collision_pointer_delta;
    const MenuArchiveLayout *menu;
} RageWarsPackRecipe;

static const RageWarsPackRecipe ragewars_recipes[] = {
    {.cart = "us-rev1", .version = "ragewars-us-rev1-pack-10", .layout = us_rev1_layout,
     .count = sizeof us_rev1_layout / sizeof us_rev1_layout[0]},
    {.cart = "us", .version = "ragewars-us-private-trial-9", .layout = us_rev1_layout,
     .count = sizeof us_rev1_layout / sizeof us_rev1_layout[0], .initializers = us_initializers,
     .initializer_count = sizeof us_initializers / sizeof us_initializers[0],
     .overlay_source = 0x164000, .overlay_source_size = 0x51a50, .collision_pointer_delta = 0x6000},
    {.cart = "de", .version = "ragewars-de-private-trial-9", .layout = de_layout,
     .count = sizeof de_layout / sizeof de_layout[0], .initializers = de_initializers,
     .initializer_count = sizeof de_initializers / sizeof de_initializers[0],
     .overlay_source = 0x166000, .overlay_source_size = 0x518d0, .collision_pointer_delta = 0x4000,
     .menu = &de_menu},
    {.cart = "eu", .version = "ragewars-eu-private-trial-9", .layout = eu_layout,
     .count = sizeof eu_layout / sizeof eu_layout[0], .initializers = eu_initializers,
     .initializer_count = sizeof eu_initializers / sizeof eu_initializers[0],
     .overlay_source = 0x176000, .overlay_source_size = 0x52bf0, .collision_pointer_delta = -0xc000,
     .menu = &eu_menu},
    {.cart = "eu-x", .version = "ragewars-eu-x-private-trial-9", .layout = eu_x_layout,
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
    for (size_t i = 0; i < recipe->initializer_count; i++) {
        const InitializerCopy *row = &recipe->initializers[i];
        const bool from_fits = row->source <= rom->size && row->bytes <= rom->size - row->source;
        const bool to_fits = row->target <= rom->size && row->bytes <= rom->size - row->target;
        if (!from_fits || !to_fits) {
            free(image);
            errno = EINVAL;
            return NULL;
        }
        memcpy(image + row->target, rom->bytes + row->source, row->bytes);
    }
    if (!strcmp(recipe->cart, "us") && !map_us_weapon_fields(image, rom->bytes, rom->size)) {
        free(image);
        errno = EINVAL;
        return NULL;
    }
    if (!strcmp(recipe->cart, "eu-x")) {
        const bool mapped = map_eu_x_weapon_fields(image, rom->bytes, rom->size) &&
                            map_eu_x_catalogue_fields(image, rom->bytes, rom->size);
        if (!mapped) {
            free(image);
            errno = EINVAL;
            return NULL;
        }
    }
    for (size_t offset = 0; offset < collision_bytes; offset += 40) {
        uint8_t *field = image + collision_target + offset;
        uint32_t value = ((uint32_t)field[0] << 24) | ((uint32_t)field[1] << 16) |
                         ((uint32_t)field[2] << 8) | field[3];
        if (value) {
            value += (uint32_t)recipe->collision_pointer_delta;
            field[0] = value >> 24;
            field[1] = value >> 16;
            field[2] = value >> 8;
            field[3] = value;
        }
    }
    char digest[65];
    Com_SHA256(image + collision_target, collision_bytes, digest);
    if (strcmp(digest, "71a44544c4112713cadc86ab5eb595b9f24ef1eaeade6c44ea692d0481bb7154")) {
        free(image);
        errno = EINVAL;
        return NULL;
    }
    if (recipe->menu && !map_menu_widgets(image, rom->size, recipe->menu)) {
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

static const char *game_id_of(const InstGame *game) {
    if (game && game->game_id && game->game_id[0])
        return game->game_id;
    return game && game->game ? game->game : "ragewars";
}

/* Deletes a partial pack. One that stays is named, and the next startup check tries again. */
static void drop_partial(const char *path) {
    if (remove(path) && errno != ENOENT)
        fprintf(stderr, "installer: cannot delete %s: %s\n", path, strerror(errno));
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
        const char *tag = strstr(names[i], ".pk3.tmp.");
        const char *suffix = tag ? tag + strlen(".pk3.tmp.") : "";
        char *end = NULL;
        long pid = strtol(suffix, &end, 10);
        const bool numbered = end && *end == '\0' && pid > 0;
        if (numbered && pid != (long)getpid()) {
            const bool alive = !kill((pid_t)pid, 0) || errno == EPERM;
            if (alive)
                continue;
        }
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

static void manifest_for_pk3(InstManifest *m, const InstGame *game, const InstDump *dump, const char *order) {
    *m = (InstManifest){.format = INST_FORMAT, .file_count = 0};
    snprintf(m->game, sizeof m->game, "%s", game_id_of(game));
    snprintf(m->dump, sizeof m->dump, "%s", dump->id);
    snprintf(m->dump_sha256, sizeof m->dump_sha256, "%s", dump->sha256);
    snprintf(m->source_order, sizeof m->source_order, "%s", order);
    extracted_line(m->extracted, sizeof m->extracted, game, dump);
}

static InstAssetsStatus set(InstAssets *a, InstAssetsStatus status, const char *message) {
    a->status = status;
    snprintf(a->message, sizeof a->message, "%s", message);
    return status;
}

/* Required converted files inside a Rage Wars .pk3 archive. */
static bool pk3_media_complete(const Pack_Pk3 *pk3) {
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
    for (size_t i = 0; i < sizeof required / sizeof required[0]; ++i) {
        if (!Pack_Pk3Exists(pk3, required[i]))
            return false;
    }
    return true;
}

#define MEDIA_MISSING "the extracted game pack lacks its audio, music, fonts or textures. Re-select your ROM to extract it fresh"

/* Checks one .pk3 through its central directory and pack.json. payload_crc also reads every byte of every entry against
 * its CRC-32, which an import needs and a launch cannot afford on slow storage. */
static InstAssetsStatus check_pk3(const InstGame *game, const char *pk3_path, bool payload_crc,
                                  const InstDump **out_dump, char *err, size_t err_cap) {
    if (out_dump)
        *out_dump = NULL;
    char reason[256] = "";
    Pack_Pk3 *pk3 = Pack_Pk3Open(pk3_path, reason, sizeof reason);
    if (!pk3) {
        if (err && err_cap)
            snprintf(err, err_cap, "the pack %s is unreadable (%s)", pk3_path, reason);
        return INST_ASSETS_DAMAGED;
    }
    if (payload_crc && Pack_Pk3Verify(pk3, reason, sizeof reason) != MOTECH_OK) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap, "the pack %s is damaged (%s)", pk3_path, reason);
        return INST_ASSETS_DAMAGED;
    }
    if (Pack_Pk3Exists(pk3, INST_CART_FILE)) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap, "the pack %s must not contain %s", pk3_path, INST_CART_FILE);
        return INST_ASSETS_DAMAGED;
    }
    void *text = NULL;
    size_t text_size = 0;
    if (Pack_Pk3Read(pk3, INST_PACK_FILE, INST_MANIFEST_LIMIT, &text, &text_size) != MOTECH_OK) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap, "the pack %s is missing %s", pk3_path, INST_PACK_FILE);
        return INST_ASSETS_DAMAGED;
    }
    InstManifest m;
    const bool parsed = !memchr(text, 0, text_size) && !inst_manifest_parse((const char *)text, &m);
    free(text);
    if (!parsed) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap, "the pack index in %s is damaged", pk3_path);
        return INST_ASSETS_DAMAGED;
    }
    inst_manifest_release(&m);
    if (m.format > INST_FORMAT) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap, "the game pack was made by a newer version");
        return INST_ASSETS_NEWER;
    }
    if (m.format < INST_FORMAT) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap,
                     "the game pack was extracted by an older version. Supply your ROM again to extract it fresh");
        return INST_ASSETS_OLDER;
    }
    const char *gid = game_id_of(game);
    const InstDump *dump =
        (!strcmp(m.game, gid) || !strcmp(m.game, game->game)) ? inst_dump_by_id(game, m.dump) : NULL;
    if (!dump || !dump->supported || strcmp(dump->sha256, m.dump_sha256)) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap, "the game pack names a dump this version cannot run");
        return INST_ASSETS_DAMAGED;
    }
    const RageWarsPackRecipe *recipe = ragewars_recipe(dump->id);
    if (recipe && !pack_line_current(m.extracted, recipe)) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap,
                     "the game pack was extracted by an older version. Supply your ROM again to extract it fresh");
        return INST_ASSETS_OLDER;
    }
    if (recipe && !pk3_media_complete(pk3)) {
        Pack_Pk3Close(pk3);
        if (err && err_cap)
            snprintf(err, err_cap, "%s", MEDIA_MISSING);
        return INST_ASSETS_DAMAGED;
    }
    Pack_Pk3Close(pk3);
    if (out_dump)
        *out_dump = dump;
    if (err && err_cap)
        snprintf(err, err_cap, "verified");
    return INST_ASSETS_OK;
}

InstAssetsStatus inst_assets_verify_pk3(const InstGame *game, const char *pk3_path, const InstDump **out_dump,
                                        char *err, size_t err_cap) {
    return check_pk3(game, pk3_path, true, out_dump, err, err_cap);
}

InstAssetsStatus inst_assets_look_pk3(const InstGame *game, const char *pk3_path, const InstDump **out_dump, char *err,
                                      size_t err_cap) {
    return check_pk3(game, pk3_path, false, out_dump, err, err_cap);
}

bool inst_assets_pack_kept(const InstGame *game, const char *user, const char *edition_id) {
    char pk3[INST_PATH];
    if (snprintf(pk3, sizeof pk3, "%s/games/%s/%s.pk3", user, game_id_of(game), edition_id) >= (int)sizeof pk3)
        return false;
    struct stat st;
    if (stat(pk3, &st) != 0 || !S_ISREG(st.st_mode))
        return false;
    const InstAssetsStatus status = check_pk3(game, pk3, false, NULL, NULL, 0);
    return status == INST_ASSETS_OK || status == INST_ASSETS_NEWER;
}

/* The pack of the baked light, which stands beside the editions and is none. */
#define LIGHT_FILE "ragewars-light.pk3"

int inst_assets_light(const InstGame *game, const char *user, InstExtractProgressFn cb, void *cb_ctx, char *err, size_t capacity) {
    char games_dir[INST_PATH], pack[INST_PATH], light[INST_PATH], partial[INST_PATH];
    const InstDump *edition = NULL;
    if (snprintf(games_dir, sizeof games_dir, "%s/games/%s", user, game_id_of(game)) >= (int)sizeof games_dir ||
        join(light, sizeof light, games_dir, LIGHT_FILE) ||
        snprintf(partial, sizeof partial, "%s/." LIGHT_FILE ".tmp.%ld", games_dir, (long)getpid()) >= (int)sizeof partial) {
        snprintf(err, capacity, "path too long");
        return -1;
    }
    const size_t dumps = inst_light_file_count ? game->dump_count : 0;
    for (size_t i = 0; i < dumps && !edition; ++i) {
        const InstDump *dump = &game->dumps[i];
        if (!ragewars_recipe(dump->id) || snprintf(pack, sizeof pack, "%s/%s.pk3", games_dir, dump->id) >= (int)sizeof pack)
            continue;
        if (!access(pack, F_OK) && check_pk3(game, pack, false, NULL, NULL, 0) == INST_ASSETS_OK)
            edition = dump;
    }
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

/* Checks <root>/games/<game_id>/ .pk3 packs in catalog order (then any stray .pk3) and stops at the first usable one. A
 * newer pack met before it ends the check too, so it is never extracted over. */
static InstAssetsStatus check_games_root(InstAssets *a, const InstGame *game, const char *root) {
    *a = (InstAssets){0};
    char games_dir[INST_PATH];
    const char *gid = game_id_of(game);
    if (snprintf(games_dir, sizeof games_dir, "%s/games/%s", root, gid) >= (int)sizeof games_dir)
        return set(a, INST_ASSETS_IO, "path too long");
    snprintf(a->dir, sizeof a->dir, "%s", games_dir);
    clean_games_dir(games_dir);

    if (!is_dir(games_dir))
        return set(a, INST_ASSETS_MISSING, "no extracted game packs");

    InstAssetsStatus worst_non_ok = INST_ASSETS_MISSING;
    char worst_msg[512] = "no extracted game packs";

    /* Check catalog editions first in priority order. */
    for (size_t i = 0; i < game->dump_count; ++i) {
        const InstDump *d = &game->dumps[i];
        char pk3[INST_PATH];
        if (snprintf(pk3, sizeof pk3, "%s/%s.pk3", games_dir, d->id) >= (int)sizeof pk3)
            continue;
        struct stat st;
        if (stat(pk3, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        const InstDump *found = NULL;
        char msg[512] = "";
        const InstAssetsStatus st_pk3 = check_pk3(game, pk3, false, &found, msg, sizeof msg);
        if (st_pk3 == INST_ASSETS_OK) {
            take_pack(a, pk3, found);
            return set(a, INST_ASSETS_OK, "verified");
        }
        if (st_pk3 == INST_ASSETS_NEWER)
            return set(a, st_pk3, msg);
        if (st_pk3 == INST_ASSETS_OLDER || worst_non_ok == INST_ASSETS_MISSING) {
            worst_non_ok = st_pk3;
            snprintf(worst_msg, sizeof worst_msg, "%s", msg);
        }
    }

    /* Check if any non-catalog .pk3 exists in games_dir. */
    DIR *dir = opendir(games_dir);
    if (dir) {
        for (struct dirent *e; (e = readdir(dir));) {
            const size_t n = strlen(e->d_name);
            if (e->d_name[0] == '.' || n < 5 || strcmp(e->d_name + n - 4, ".pk3") != 0)
                continue;
            if (!strcmp(e->d_name, LIGHT_FILE))
                continue;
            char pk3[INST_PATH];
            if (join(pk3, sizeof pk3, games_dir, e->d_name))
                continue;
            const InstDump *found = NULL;
            char msg[512] = "";
            const InstAssetsStatus st_pk3 = check_pk3(game, pk3, false, &found, msg, sizeof msg);
            if (st_pk3 == INST_ASSETS_OK) {
                take_pack(a, pk3, found);
                worst_non_ok = INST_ASSETS_OK;
                snprintf(worst_msg, sizeof worst_msg, "verified");
                break;
            }
            if (worst_non_ok == INST_ASSETS_MISSING) {
                worst_non_ok = st_pk3;
                snprintf(worst_msg, sizeof worst_msg, "%s", msg);
                if (st_pk3 == INST_ASSETS_NEWER)
                    break;
            }
        }
        closedir(dir);
    }
    return set(a, worst_non_ok, worst_msg);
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

/* Shows one step of an extraction in its part of the whole. */
typedef struct {
    InstExtractProgressFn cb;
    void *ctx;
    float from, width;
} Span;

static void span_progress(float fraction, const char *stage, void *ctx) {
    const Span *span = ctx;
    if (span->cb)
        span->cb(span->from + span->width * fraction, stage, span->ctx);
}

int inst_assets_extract_pk3(const InstGame *game, const char *user, const InstRom *rom, InstProgress *progress,
                            InstExtractProgressFn cb, void *cb_ctx, char *out_pk3_path, size_t out_pk3_cap,
                            char *err, size_t capacity) {
    if (!rom || rom->kind != INST_ROM_SUPPORTED || !rom->dump) {
        snprintf(err, capacity, "only a supported dump can be extracted");
        return -1;
    }
    const char *gid = game_id_of(game);
    if (inst_user_prepare_game(user, gid) != 0) {
        snprintf(err, capacity, "cannot prepare %s/games/%s: %s", user, gid, strerror(errno));
        return -1;
    }
    char games_dir[INST_PATH], tmp_pk3[INST_PATH], final_pk3[INST_PATH];
    if (snprintf(games_dir, sizeof games_dir, "%s/games/%s", user, gid) >= (int)sizeof games_dir ||
        snprintf(tmp_pk3, sizeof tmp_pk3, "%s/.%s.pk3.tmp.%ld", games_dir, rom->dump->id, (long)getpid()) >=
            (int)sizeof tmp_pk3 ||
        snprintf(final_pk3, sizeof final_pk3, "%s/%s.pk3", games_dir, rom->dump->id) >= (int)sizeof final_pk3) {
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

    InstManifest m;
    manifest_for_pk3(&m, game, rom->dump, inst_order_name(rom->order));
    size_t manifest_len = 0;
    char *manifest_text = inst_manifest_text(&m, &manifest_len);
    if (!manifest_text || !manifest_len) {
        free(manifest_text);
        snprintf(err, capacity, "cannot format pack.json");
        return -1;
    }

    const RageWarsPackRecipe *recipe = ragewars_recipe(rom->dump->id);
    const float import_part = inst_light_file_count ? 0.8f : 1.0f; /* the light takes the rest */
    Span import = {cb, cb_ctx, 0.0f, import_part}, light = {cb, cb_ctx, import_part, 1.0f - import_part};
    int rc = 0;
    if (recipe) {
        InstRom normalized = *rom;
        if (recipe->initializer_count) {
            normalized.bytes = normalize_initializers(rom, recipe);
            if (!normalized.bytes) {
                free(manifest_text);
                snprintf(err, capacity, "cannot normalize ROM initializers");
                return -1;
            }
        }
        fail_point("bytes", rom->size / 2);
        rc = inst_import_media_pk3(&normalized, rom->bytes, recipe->layout, recipe->count, manifest_text, manifest_len, tmp_pk3,
                                   cb ? span_progress : NULL, &import, NULL, err, capacity);
        if (normalized.bytes != rom->bytes)
            free(normalized.bytes);
    } else {
        /* Synthetic test dump without a Rage Wars slice recipe: write clean metadata-only STORE .pk3 (no rom.z64). */
        char zerr[256] = "";
        InstZipWriter *w = inst_zip_writer_create(tmp_pk3, zerr, sizeof zerr);
        if (!w) {
            rc = -1;
            snprintf(err, capacity, "cannot create %s: %s", tmp_pk3, zerr);
        } else {
            char meta[256];
            int mn = snprintf(meta, sizeof meta, "{\"dump\":\"%s\",\"sha256\":\"%s\",\"size\":%u}\n", rom->dump->id,
                              rom->sha256, (unsigned)rom->size);
            if (cb)
                cb(0.3f, "Writing pack metadata...", cb_ctx);
            fail_point("bytes", rom->size / 2);
            if (mn <= 0 || inst_zip_writer_add(w, "data/cart_meta.json", meta, (size_t)mn) != 0) {
                rc = -1;
                snprintf(err, capacity, "cannot add cart metadata to pk3");
                inst_zip_writer_abort(w);
            } else {
                fail_point("manifest", 0);
                if (inst_zip_writer_add(w, INST_PACK_FILE, manifest_text, manifest_len) != 0) {
                    rc = -1;
                    snprintf(err, capacity, "cannot add pack.json to pk3");
                    inst_zip_writer_abort(w);
                } else if (inst_zip_writer_finish(w, zerr, sizeof zerr) != 0) {
                    rc = -1;
                    snprintf(err, capacity, "cannot finalize pk3: %s", zerr);
                } else if (cb) {
                    cb(0.95f, "Verifying pack...", cb_ctx);
                }
            }
        }
    }
    free(manifest_text);
    if (rc) {
        drop_partial(tmp_pk3);
        return rc > 0 ? 1 : -1;
    }
    if (progress && atomic_load(&progress->cancel)) {
        drop_partial(tmp_pk3);
        return 1;
    }
    if (progress)
        atomic_store(&progress->done, (uint_fast64_t)rom->size);

    /* Verify completed .pk3 BEFORE atomic rename into place. The import has read every byte of its pack back already. */
    const InstDump *checked = NULL;
    char vmsg[512] = "";
    if (check_pk3(game, tmp_pk3, !recipe, &checked, vmsg, sizeof vmsg) != INST_ASSETS_OK ||
        checked != rom->dump) {
        drop_partial(tmp_pk3);
        snprintf(err, capacity, "extracted pack failed verification: %s", vmsg);
        return -1;
    }
    fail_point("manifest", 0);
    fail_point("rename", 0);
#ifdef _WIN32
    drop_partial(final_pk3);
#endif
    if (rename(tmp_pk3, final_pk3) != 0) {
        snprintf(err, capacity, "cannot install %s: %s", final_pk3, strerror(errno));
        drop_partial(tmp_pk3);
        return -1;
    }
    if (sync_dir(games_dir))
        fprintf(stderr, "installer: %s is installed, but %s cannot be flushed: %s\n", final_pk3, games_dir,
                strerror(errno));
    if (out_pk3_path && out_pk3_cap)
        snprintf(out_pk3_path, out_pk3_cap, "%s", final_pk3);
    if (inst_assets_light(game, user, span_progress, &light, err, capacity))
        return -1;
    if (cb)
        cb(1.0f, "Pack installed.", cb_ctx);
    return 0;
}
