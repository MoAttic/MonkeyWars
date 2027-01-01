/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The asset catalog: every entry of every cartridge table has a row and every row its pack file.
 *
 * --unit builds a small synthetic cartridge in memory for each of the five editions and sweeps it: the whole pack is
 * accepted and a pack that lacks a text file of the edition is refused by name. The other files come from the same bytes
 * in every edition, so the first one alone shows that a pack lacking any one of them, or holding any one picture at
 * another size, is refused.
 * --real extracts each baserom.<id>.z64 of a folder and holds its catalog to the counts the cartridge's tables state.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../test_check.h"
#include "motech/pack_archive.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_catalog.h"
#include "packaging/native/inst_catalog_cart.h"
#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_level.h"
#include "packaging/native/inst_text.h"
#include "packaging/native/inst_world.h"
#include "packaging/native/tests/export_support.h"
#include "qcommon/com_format.h"

enum { SKIPPED = 77, CARTS = 5, COUNT_OF_LANGUAGES = 4 };

/** What the tables of one edition hold, read off the cartridges. */
typedef struct {
    const char *cart;
    size_t menu_languages, menu_strings, message_languages, hud_glyphs, models, animations;
    const char *second_string; /* row 1 of the first language's menu text */
} Edition;

static const Edition editions[CARTS] = {
    {"us", 1, 844, 1, 117, 347, 408, "qUIT"},    {"us-rev1", 1, 844, 1, 117, 347, 408, "qUIT"},
    {"eu", 1, 844, 4, 117, 347, 408, "qUIT"},    {"eu-x", 3, 885, 3, 117, 347, 408, "QUIT"},
    {"de", 1, 870, 1, 92, 343, 405, "BEENDEN"},
};

/** The tables every edition shares. */
static const struct {
    const char *name;
    size_t count;
} shared_tables[] = {
    {"menu/textures", 201}, {"menu/fonts", 3},    {"menu/font_palettes", 22}, {"menu/glyphs", 288}, {"menu/pages", 36},
    {"audio/samples", 251}, {"audio/instruments", 21}, {"audio/sounds", 245}, {"audio/presets", 3}, {"audio/songs", 9},
    {"world/groups", 24},   {"world/textures", 507}, {"world/sprites", 69},   {"world/levels", 37}, {"world/cinemas", 38},
    {"world/trials", 36},
};

/* ---- the synthetic cartridge ---- */

enum {
    MESSAGES_AT = 0x1100, STRINGS_AT = 0x1200, HUD_AT = 0x1400, GRAPHICS_AT = 0x2000, GRAPHICS_BYTES = 0x4000,
    AUDIO_AT = 0x6000, AUDIO_BYTES = 0x2000, WORLD_AT = 0x8000, WORLD_ROOM = 0x10000, CART_BYTES = WORLD_AT + WORLD_ROOM,
    MESSAGE_ROWS = 4, SCRATCH = 0x8000, FILES_MAX = 256
};

/** One menu texture of the sweep. */
typedef struct {
    unsigned bits, width, height;
} Shape;

static const Shape shapes[] = {{8, 284, 222}, {8, 4, 10}, {4, 3, 12}, {4, 35, 72}, {4, 16, 18}, {16, 8, 8}, {32, 5, 7}, {8, 1, 1}};
enum { SHAPES = sizeof shapes / sizeof *shapes };

/** One file the synthetic pack must hold. */
typedef struct {
    char path[INST_CATALOG_PATH];
    uint32_t width, height;
    bool text; /* a text file, the only kind whose name or content differs between editions */
} Wanted;

/** A synthetic cartridge and the pack it asks for. */
typedef struct {
    uint8_t *rom;
    InstTextFacts facts;
    InstPackSlice audio, graphics, world;
    Wanted files[FILES_MAX];
    size_t file_count;
} Cart;

/**
 * Stores a big endian halfword.
 * @param p Two writable bytes.
 * @param v The halfword.
 */
static void put_be16(uint8_t *p, unsigned v)
{
    p[0] = (uint8_t)(v >> 8U);
    p[1] = (uint8_t)v;
}

/**
 * Adds a file to the pack the cartridge asks for, once.
 * @param c The cartridge.
 * @param width The picture's width, 0 for a file that is no picture.
 * @param height Its height.
 * @param path The pack path.
 * @return The file's place in the list.
 */
static Wanted *want(Cart *c, uint32_t width, uint32_t height, const char *path)
{
    for (size_t i = 0; i < c->file_count; ++i)
        if (!strcmp(c->files[i].path, path)) return &c->files[i];
    Test_Check(c->file_count < FILES_MAX && strlen(path) < INST_CATALOG_PATH, "room for a wanted file");
    Wanted *w = &c->files[c->file_count++];
    memcpy(w->path, path, strlen(path) + 1);
    w->width = width;
    w->height = height;
    w->text = false;
    return w;
}

/**
 * Builds the resident text of a cartridge: four rows for each language, the last a list of two strings.
 * @param c The cartridge.
 */
static void build_boot(Cart *c)
{
    static const char text[] = "GO\0caf\xe9 \"5\\6\"\0\0ONE\0TWO"; /* at 0, 3, 14, 15 and 19 */
    static const size_t at[MESSAGE_ROWS] = {0, 3, 14, 64};
    const uint32_t base = 0x80000400u + (STRINGS_AT - 0x1000);
    memcpy(c->rom + STRINGS_AT, text, sizeof text);
    put_be32(c->rom + STRINGS_AT + 64, base + 15);
    put_be32(c->rom + STRINGS_AT + 68, base + 19);
    for (size_t r = 0; r < MESSAGE_ROWS; ++r)
        for (size_t l = 0; l < c->facts.languages; ++l)
            put_be32(c->rom + MESSAGES_AT + 4 * (r * c->facts.languages + l), base + (uint32_t)at[r]);
    for (size_t i = 0; i < c->facts.hud_pair_count; ++i) {
        c->rom[HUD_AT + 2 * i] = (uint8_t)(32 + i);
        c->rom[HUD_AT + 2 * i + 1] = (uint8_t)i;
    }
    want(c, 0, 0, INST_TEXT_HUD_FILE)->text = true;
    for (size_t l = 0; l < c->facts.languages; ++l) {
        char path[64];
        Test_Check(!inst_text_path(path, sizeof path, INST_TEXT_MESSAGES, inst_i18n_cart_code(c->facts.cart, l)), "a message file");
        want(c, 0, 0, path)->text = true;
    }
}

/**
 * Builds the menu archive: a texture of each shape, a font of two banks and one of a single bank, two pages and the text.
 * @param c The cartridge.
 * @param languages The languages of the text.
 */
static void build_menu(Cart *c, size_t languages)
{
    enum { TEXTURES = 84, FONTS = 0x200, PALETTES = 0x280, GLYPHS = 0x300, LANGUAGES = 0xa00, STRINGS = 0xa80, PAGES = 0xb00,
           PAGE_DATA = 0xb80, IMAGES = 0xc00, BITMAPS = 0xd00 };
    static const char words[] = "\0PLAY\0QUIT"; /* three strings, the first empty */
    uint8_t *a = c->rom + GRAPHICS_AT;
    const uint32_t blocks[10][2] = {{TEXTURES, 28 * SHAPES}, {FONTS, 64}, {PALETTES, 12}, {GLYPHS, 2 * 96 * 8},
                                    {LANGUAGES, (uint32_t)(8 * languages)}, {STRINGS, (uint32_t)(sizeof words * languages)},
                                    {PAGES, 24}, {PAGE_DATA, 48}, {IMAGES, 0x100}, {BITMAPS, 0x200}};
    char path[64];
    for (size_t i = 0; i < 10; ++i) put_be32(a + 8 * i, blocks[i][0]), put_be32(a + 8 * i + 4, blocks[i][1]);
    for (size_t i = 0; i < SHAPES; ++i) {
        uint8_t *r = a + TEXTURES + 28 * i;
        put_be16(r + 8, shapes[i].bits), put_be16(r + 10, shapes[i].width), put_be16(r + 12, shapes[i].height);
        put_be32(r + 20, (uint32_t)(8 * i));
        Com_Text(path, sizeof path, "textures/ui/%04zu.png", i);
        want(c, shapes[i].width, shapes[i].height, path);
    }
    for (unsigned f = 0; f < 2; ++f) {
        uint8_t *r = a + FONTS + (size_t)32 * f;
        put_be16(r + 8, 16), put_be16(r + 14, 2 - f), put_be32(r + 20, 768 * f);
        Test_Check(!inst_images_font_metrics_path(path, sizeof path, f), "a metrics file");
        want(c, 0, 0, path);
        for (unsigned b = 0; b < 2 - f; ++b) {
            Test_Check(!inst_images_font_path(path, sizeof path, f, b), "an atlas");
            want(c, 192, 72, path);
        }
        uint8_t *g = a + GLYPHS + (size_t)768 * f + (size_t)8 * ('P' - 32);
        g[4] = 7, g[5] = 6, g[6] = 8;
    }
    for (uint32_t p = 0; p < 3; ++p) put_be32(a + PALETTES + (size_t)4 * p, 32 * p);
    for (size_t l = 0; l < languages; ++l) {
        put_be32(a + LANGUAGES + 8 * l, (uint32_t)(l * sizeof words));
        put_be32(a + LANGUAGES + 8 * l + 4, 3);
        memcpy(a + STRINGS + l * sizeof words, words, sizeof words);
        Test_Check(!inst_text_path(path, sizeof path, INST_TEXT_MENU, inst_i18n_cart_code(c->facts.cart, l)), "a menu text file");
        want(c, 0, 0, path)->text = true;
    }
    fill_pattern(a + PAGE_DATA, 48, 5);
    for (uint32_t p = 0; p < 2; ++p) {
        put_be32(a + PAGES + (size_t)12 * p, 16 * p), put_be32(a + PAGES + (size_t)12 * p + 4, 16 + 16 * p);
        Test_Check(!inst_text_page_path(path, sizeof path, p), "a page file");
        want(c, 0, 0, path);
    }
}

/**
 * Builds the audio slice: one sample, one instrument, two sound variants with three voice records and two songs.
 * @param c The cartridge.
 */
static void build_audio(Cart *c)
{
    enum { CONTROL = 0x40, CONTROL_BYTES = 0x100, SAMPLES = CONTROL + CONTROL_BYTES, BANK = SAMPLES + 0x40 };
    uint8_t *a = c->rom + AUDIO_AT, *k = a + CONTROL;
    const uint32_t head[8] = {CONTROL, SAMPLES, SAMPLES, BANK, BANK, AUDIO_BYTES, AUDIO_BYTES, AUDIO_BYTES};
    for (size_t i = 0; i < 8; ++i) put_be32(a + 4 * i, AUDIO_AT + head[i]);
    put_be32(k, 1), put_be32(k + 4, 0x20);           /* one bank file */
    put_be16(k + 0x22, 1), put_be32(k + 0x24, 0x30); /* of one bank */
    put_be16(k + 0x30, 1), put_be32(k + 0x3c, 0x40); /* of one instrument */
    put_be16(k + 0x4e, 1), put_be32(k + 0x50, 0x60); /* of one sound */
    put_be32(k + 0x60, 0x70), put_be32(k + 0x64, 0x80), put_be32(k + 0x68, 0x90);
    put_be32(k + 0x94, 36); /* four frames of samples */
    uint8_t voices[2][8 + 2 * 24] = {{0}}, variant[2][128], index[320], sounds[640], song_index[128], songs[256];
    const uint8_t variant_head[8] = {100, 100}, keys[16] = {0, 0, 0, 4, 0, 0, 0, 2, 0, 0, 0, 7, 0, 0, 0, 7}, presets[20] = {0, 0, 0, 12, 0, 0, 0, 1};
    const uint8_t song_keys[16] = {0, 0, 0, 4, 0, 0, 0, 2, 0, 0, 0, 50, 0, 0, 0, 52}, song[16] = {1};
    const uint8_t *variants[2] = {variant[0], variant[1]};
    size_t variant_sizes[2];
    for (uint32_t v = 0; v < 2; ++v) {
        put_be32(voices[v], 24), put_be32(voices[v] + 4, v + 1);
        const uint8_t *list[2] = {variant_head, voices[v]};
        const size_t sizes[2] = {sizeof variant_head, 8 + 24 * (size_t)(v + 1)};
        variant_sizes[v] = pack_build(variant[v], list, sizes, 2);
    }
    const uint8_t *sound_list[6] = {keys, keys, index, presets, presets, presets};
    const size_t sound_sizes[6] = {16, 16, pack_build(index, variants, variant_sizes, 2), 20, 20, 20};
    const uint8_t *part_list[4] = {song, song, song, song};
    const size_t part_sizes[4] = {8, 12, 8, 16};
    const uint8_t *song_list[2] = {song_keys, song_index};
    const size_t song_sizes[2] = {16, pack_build(song_index, part_list, part_sizes, 4)};
    const uint8_t *bank_list[2] = {sounds, songs};
    const size_t bank_sizes[2] = {pack_build(sounds, sound_list, sound_sizes, 6), pack_build(songs, song_list, song_sizes, 2)};
    (void)pack_build(a + BANK, bank_list, bank_sizes, 2);
    char path[96];
    Test_Check(!inst_cues_sample_path(path, sizeof path, SAMPLES), "a sample file");
    want(c, 0, 0, path);
    want(c, 0, 0, "data/music/bank.bin");
    want(c, 0, 0, INST_CUES_BANK_FILE);
    want(c, 0, 0, "audio/music/0050.mid"), want(c, 0, 0, "data/music/0050.json");
    want(c, 0, 0, "audio/music/0052.mid"), want(c, 0, 0, "data/music/0052.json");
}

/**
 * Builds a texture resource of two frames in two palettes and asks for each of its images.
 * @param c The cartridge.
 * @param out Receives the resource.
 * @param format The format, 0 to 5.
 * @return Its length.
 */
static size_t build_texture(Cart *c, uint8_t *out, unsigned format)
{
    static uint8_t frame[2][2048], frames[2 * 2048 + 16];
    const bool fixed = format == 4 || format == 5, paletted = inst_world_paletted(format) != 0;
    const uint8_t info[8] = {(uint8_t)format, 4, 1, 2};
    const size_t frame_size = fixed ? 2048 : inst_world_frame_bytes(info);
    uint8_t palette[2][32], palettes[96];
    for (unsigned i = 0; i < 2; ++i) {
        fill_pattern(frame[i], frame_size, 31 * format + 7 * i);
        fill_pattern(palette[i], sizeof palette[i], 11 + 3 * i);
    }
    const uint8_t *frame_list[2] = {frame[0], frame[1]}, *palette_list[2] = {palette[0], palette[1]};
    const size_t frame_sizes[2] = {frame_size, frame_size}, palette_sizes[2] = {32, 32};
    const uint8_t *parts[3] = {info, frames, palettes};
    const size_t sizes[3] = {8, pack_build(frames, frame_list, frame_sizes, 2),
                             paletted ? pack_build(palettes, palette_list, palette_sizes, 2) : dir_empty(palettes)};
    const size_t size = pack_build(out, parts, sizes, 3);
    InstWorldTexture shape;
    Test_Check(!inst_world_texture_shape(out, size, &shape) && shape.frames == 2, "a synthetic texture reads");
    for (size_t f = 0; f < 2; ++f)
        for (size_t p = 0; p < (paletted ? 2u : 1u); ++p)
            for (unsigned m = 0; m < inst_images_modes(format); ++m) {
                char name[48], path[INST_CATALOG_PATH];
                Test_Check(!inst_images_variation_name(out, size, f, p, m, name, sizeof name), "an image has a name");
                Com_Text(path, sizeof path, INST_IMAGES_DIR "/%s", name);
                want(c, shape.width, shape.height, path);
            }
    return size;
}

/**
 * Builds a sprite bundle and asks for its frames.
 * @param c The cartridge.
 * @param out Receives the bundle.
 * @param entry Its place in the sprite group.
 * @param id Its id.
 * @param frames Its frames, of growing size.
 * @return Its length.
 */
static size_t build_sprite(Cart *c, uint8_t *out, size_t entry, unsigned id, unsigned frames)
{
    memset(out, 0, 8 + 16 * (size_t)frames);
    put_be16(out, frames), put_be16(out + 2, id);
    for (unsigned f = 0; f < frames; ++f) {
        const uint32_t grid = 8 + 8 * frames + 8 * f, width = 9 + 24 * f, height = 28 + f;
        char path[64];
        put_be32(out + 8 + (size_t)8 * f, grid);
        put_be16(out + grid + 4, width), put_be16(out + grid + 6, height);
        Test_Check(!inst_images_sprite_path(path, sizeof path, entry, id, f), "a sprite frame has a name");
        want(c, width, height, path);
    }
    return 8 + 16 * (size_t)frames;
}

/**
 * Builds the world slice of 24 groups and asks for its files.
 * @param c The cartridge.
 */
static void build_world(Cart *c)
{
    static uint8_t group[24][SCRATCH], block[6][SCRATCH / 4], small[4][256];
    const uint8_t word[4] = {1, 2, 3, 4};
    const uint8_t *list[24], *words[13];
    size_t sizes[24], word_sizes[13], group_sizes[24];
    char path[INST_CATALOG_PATH];
    for (size_t i = 0; i < 13; ++i) words[i] = word, word_sizes[i] = 4;
    for (size_t g = 0; g < 24; ++g) {
        memcpy(group[g], word, 4);
        group_sizes[g] = 4;
        Com_Text(path, sizeof path, "data/world/%s.bin", inst_level_root_name(g));
        want(c, 0, 0, path);
    }
    /* group 0: an object of two variants and one clip, and an object of one variant and none */
    for (size_t o = 0; o < 2; ++o) {
        uint8_t variants[64], clips[64];
        const uint8_t *parts[4] = {word, variants, clips, word};
        const size_t part_sizes[4] = {4, pack_build(variants, words, word_sizes, 2 - o),
                                      o ? dir_empty(clips) : pack_build(clips, words, word_sizes, 1), 4};
        list[o] = small[o];
        sizes[o] = pack_build(small[o], parts, part_sizes, 4);
    }
    group_sizes[0] = pack_build(group[0], list, sizes, 2);
    want(c, 0, 0, "models/0000.glb"), want(c, 0, 0, "models/0000_01.glb"), want(c, 0, 0, "models/0001.glb");
    for (unsigned f = 0; f < 6; ++f) list[f] = block[f], sizes[f] = build_texture(c, block[f], f);
    group_sizes[3] = pack_build(group[3], list, sizes, 6);
    uint8_t level[128];
    list[0] = level, sizes[0] = pack_build(level, words, word_sizes, 13);
    group_sizes[5] = pack_build(group[5], list, sizes, 1);
    for (size_t s = 0; s < 13; ++s) {
        Com_Text(path, sizeof path, "levels/0000/%s.bin", inst_level_section_name(s));
        want(c, 0, 0, path);
    }
    list[0] = small[2], sizes[0] = build_sprite(c, small[2], 0, 5, 3);
    list[1] = small[3], sizes[1] = build_sprite(c, small[3], 1, 103, 2);
    group_sizes[16] = pack_build(group[16], list, sizes, 2);
    group_sizes[18] = pack_build(group[18], words, word_sizes, 2);
    group_sizes[21] = pack_build(group[21], words, word_sizes, 3);
    size_t total = (size_t)4 * 26;
    for (size_t g = 0; g < 24; ++g) list[g] = group[g], total += group_sizes[g];
    Test_Check(total <= WORLD_ROOM, "the world fits its slice");
    c->world = (InstPackSlice){"world", WORLD_AT, pack_build(c->rom + WORLD_AT, list, group_sizes, 24)};
}

/**
 * Builds the synthetic cartridge of one edition.
 * @param c Receives it.
 * @param edition The edition.
 */
static void build_cart(Cart *c, const Edition *edition)
{
    const InstTextFacts *facts = inst_text_facts(edition->cart);
    uint8_t *const rom = calloc(1, CART_BYTES);
    Test_Check(rom != nullptr, edition->cart);
    *c = (Cart){.rom = rom, .graphics = {"graphics", GRAPHICS_AT, GRAPHICS_BYTES},
                .audio = {"audio", AUDIO_AT, AUDIO_BYTES}};
    Test_Check(facts && facts->languages == edition->message_languages && facts->hud_pair_count == edition->hud_glyphs &&
                   facts->message_rows == INST_TEXT_MESSAGE_ROWS,
               edition->cart);
    c->facts = *facts;
    c->facts.messages = MESSAGES_AT;
    c->facts.message_rows = MESSAGE_ROWS;
    c->facts.hud_pairs = HUD_AT;
    build_boot(c);
    build_menu(c, edition->menu_languages);
    build_audio(c);
    build_world(c);
}

/**
 * Walks the tables of a synthetic cartridge.
 * @param c The cartridge.
 * @param err Receives the defect.
 * @param err_cap Room in err.
 * @return The catalog, nullptr when the walk refuses the cartridge.
 */
static InstCatalog *walk(const Cart *c, char *err, size_t err_cap)
{
    const InstCatalogSource source = {.rom = c->rom, .cart = c->rom, .size = CART_BYTES, .audio = &c->audio,
                                      .graphics = &c->graphics, .world = &c->world, .facts = &c->facts};
    InstCatalog *catalog = inst_catalog_new(c->facts.cart);
    Test_Check(catalog != nullptr, "a catalog");
    if (!inst_catalog_cart(catalog, &source, err, err_cap)) return catalog;
    inst_catalog_free(catalog);
    return nullptr;
}

/**
 * Records a file with a PNG header of a given size.
 * @param catalog The catalog.
 * @param path The pack path.
 * @param width The width, 0 for a file that is no picture.
 * @param height The height.
 */
static void give(InstCatalog *catalog, const char *path, uint32_t width, uint32_t height)
{
    uint8_t bytes[24] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
    put_be32(bytes + 16, width), put_be32(bytes + 20, height);
    Test_Check(!inst_catalog_file(catalog, path, bytes, width ? sizeof bytes : 4), path);
}

/**
 * Finishes a catalog over the wanted files, one of which may be left out or have another size.
 * @param c The cartridge.
 * @param left_out The file to leave out, SIZE_MAX for none.
 * @param resized The file whose picture is one pixel wider, SIZE_MAX for none.
 * @param json Receives the text of a whole catalog.
 * @param size Receives its length.
 * @param err Receives the defect.
 * @param err_cap Room in err.
 * @return What inst_catalog_finish returns.
 */
static int finish(const Cart *c, size_t left_out, size_t resized, char **json, size_t *size, char *err, size_t err_cap)
{
    InstCatalog *catalog = walk(c, err, err_cap);
    Test_Check(catalog != nullptr, err);
    for (size_t i = 0; i < c->file_count; ++i)
        if (i != left_out) give(catalog, c->files[i].path, c->files[i].width + (i == resized), c->files[i].height);
    /* A skin the installer writes itself is a file no table of the cartridge names. */
    give(catalog, "textures/ui/button.png", 48, 24);
    const int result = inst_catalog_finish(catalog, json, size, err, err_cap);
    inst_catalog_free(catalog);
    return result;
}

/**
 * Checks that a catalog states the count of a table.
 * @param json The catalog.
 * @param name The table.
 * @param count The count.
 */
static void has_table(const char *json, const char *name, size_t count)
{
    char text[128];
    Com_Text(text, sizeof text, "{\"name\":\"%s\",\"count\":%zu}", name, count);
    Test_Check(strstr(json, text) != nullptr, text);
}

/**
 * Sweeps the synthetic cartridge of one edition.
 * @param edition The edition.
 * @param every_file True to leave out and resize every file, false to leave out the text files alone.
 */
static void sweep(const Edition *edition, bool every_file)
{
    static Cart c;
    char *json = nullptr, err[256] = "", text[256];
    size_t size = 0;
    build_cart(&c, edition);
    Test_Check(!finish(&c, SIZE_MAX, SIZE_MAX, &json, &size, err, sizeof err), err);
    Test_Check(motech_pack_validate_data(MOTECH_ASSET_DATA, json, size) == MOTECH_OK, "the catalog is JSON");
    static const struct {
        const char *name;
        size_t count;
    } tables[] = {{"menu/textures", SHAPES}, {"menu/fonts", 2}, {"menu/font_palettes", 3}, {"menu/glyphs", 192}, {"menu/pages", 2},
                  {"audio/samples", 1}, {"audio/instruments", 1}, {"audio/sounds", 2}, {"audio/presets", 3}, {"audio/songs", 2},
                  {"world/groups", 24}, {"world/models", 2}, {"world/animations", 1}, {"world/textures", 6}, {"world/sprites", 2},
                  {"world/levels", 1}, {"world/cinemas", 2}, {"world/trials", 3}, {INST_CATALOG_INSTALLER, 1}};
    for (size_t i = 0; i < sizeof tables / sizeof *tables; ++i) has_table(json, tables[i].name, tables[i].count);
    has_table(json, "boot/hud_glyphs", edition->hud_glyphs);
    for (size_t l = 0; l < COUNT_OF_LANGUAGES; ++l) {
        const char *code = inst_i18n_cart_code(edition->cart, l);
        if (l < edition->menu_languages) snprintf(text, sizeof text, "menu/text/%s", code), has_table(json, text, 3);
        if (l < edition->message_languages) snprintf(text, sizeof text, "boot/messages/%s", code), has_table(json, text, MESSAGE_ROWS);
    }
    for (size_t i = 0; i < SHAPES; ++i) {
        Com_Text(text, sizeof text, "\"width\":%u,\"height\":%u,\"path\":\"textures/ui/%04zu.png\"}", shapes[i].width,
                 shapes[i].height, i);
        Test_Check(strstr(json, text) != nullptr, text);
    }
    free(json);
    size_t texts = 0, left_out = 0, pictures = 0;
    for (size_t i = 0; i < c.file_count; ++i) {
        texts += c.files[i].text;
        if (!every_file && !c.files[i].text) continue;
        ++left_out;
        Test_Check(finish(&c, i, SIZE_MAX, &json, &size, err, sizeof err) == -1 && errno == EILSEQ && strstr(err, c.files[i].path),
                   c.files[i].path);
        if (!c.files[i].width || strstr(c.files[i].path, "font")) continue; /* an atlas has the size the exporter gives it */
        Test_Check(finish(&c, SIZE_MAX, i, &json, &size, err, sizeof err) == -1 && errno == EILSEQ && strstr(err, c.files[i].path),
                   c.files[i].path);
        ++pictures;
    }
    Test_Check(texts == 1 + edition->menu_languages + edition->message_languages, "the HUD pairs and a file for each language");
    printf("catalog %s: %zu of %zu files and %zu pictures swept\n", edition->cart, left_out, c.file_count, pictures);
    free(c.rom);
}

/** A damaged table is refused by the name of the table. */
static void damaged(void)
{
    static const struct {
        size_t at;
        uint32_t value;
        const char *what;
    } cases[] = {
        {GRAPHICS_AT + 4, 29, "menu textures"},            /* a part of a record */
        {GRAPHICS_AT + 84 + 28 + 20, 0, "menu textures"},  /* two records at one place */
        {GRAPHICS_AT + 20, 16, "menu fonts"},              /* a palette no font has */
        {GRAPHICS_AT + 44, 5, "menu text"},                /* strings cut short */
        {GRAPHICS_AT + 0xb00 + 4, 0x1000, "menu pages"},   /* a page past the page block */
        {MESSAGES_AT, 0x70000000u, "game messages"},       /* no resident address */
        {AUDIO_AT + 0x40, 0, "samples"},                   /* no bank file */
        {AUDIO_AT + 12, AUDIO_AT + AUDIO_BYTES, "samples"}, /* no room for a sound bank */
        {WORLD_AT, 0, "world groups"},                     /* no groups */
    };
    static Cart c;
    char err[256];
    build_cart(&c, &editions[0]);
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        uint8_t kept[4];
        memcpy(kept, c.rom + cases[i].at, 4);
        put_be32(c.rom + cases[i].at, cases[i].value);
        err[0] = 0;
        Test_Check(!walk(&c, err, sizeof err) && errno == EILSEQ && strstr(err, cases[i].what), cases[i].what);
        memcpy(c.rom + cases[i].at, kept, 4);
    }
    free(c.rom);
}

/** The catalog refuses an entry with no row, a path written twice and a row that does not fit its table. */
static void store_rules(void)
{
    char *json = nullptr, err[256] = "";
    size_t size = 0;
    InstCatalog *c = inst_catalog_new("us");
    const int table = c ? inst_catalog_table(c, "menu/things", 2) : -1;
    Test_Check(table == 0 && inst_catalog_table(c, "menu/things", 1) == -1 && errno == EEXIST, "a table is declared once");
    Test_Check(inst_catalog_table(c, INST_CATALOG_INSTALLER, 1) == -1 && errno == EINVAL, "the installer's table is the catalog's own");
    Test_Check(!inst_catalog_add(c, table, &(InstCatalogRow){.index = 1, .kind = "thing", .path = "data/a.bin"}), "a row");
    Test_Check(inst_catalog_add(c, table, &(InstCatalogRow){.index = 2, .kind = "thing", .path = "data/a.bin"}) == -1 && errno == EINVAL,
               "a row past its table is refused");
    give(c, "data/a.bin", 0, 0);
    Test_Check(inst_catalog_finish(c, &json, &size, err, sizeof err) == -1 && errno == EILSEQ &&
                   !strcmp(err, "menu/things entry 0 of 2 was not extracted"),
               "an entry with no row is refused by its number");
    Test_Check(!inst_catalog_add(c, table, &(InstCatalogRow){.index = 0, .kind = "thing", .path = "data/a.bin"}) &&
                   !inst_catalog_finish(c, &json, &size, err, sizeof err),
               "a whole catalog finishes");
    free(json);
    give(c, "data/a.bin", 0, 0);
    Test_Check(inst_catalog_finish(c, &json, &size, err, sizeof err) == -1 && strstr(err, "written twice"), "a path written twice is refused");
    inst_catalog_free(c);
    Test_Check(!inst_catalog_new("a cart") && !inst_catalog_new(nullptr), "a cart id with a space is refused");
}

/**
 * The text export of each edition writes every language, the HUD pairs and the pages with the cartridge's own bytes.
 * @param edition The edition.
 */
static void text_export(const Edition *edition)
{
    static Cart c;
    build_cart(&c, edition);
    capture_reset();
    Test_Check(!inst_text_export("stage", &c.facts, c.rom, CART_BYTES, c.rom + GRAPHICS_AT, GRAPHICS_BYTES, capture_write), edition->cart);
    Test_Check(captured_count == edition->menu_languages + edition->message_languages + 1 + 2, "one file for each language, table and page");
    for (size_t i = 0; i < captured_count; ++i)
        if (strstr(captured[i].path, ".json"))
            Test_Check(motech_pack_validate_data(MOTECH_ASSET_DATA, captured[i].bytes, captured[i].size) == MOTECH_OK, captured[i].path);
    char path[64], text[256];
    for (size_t l = 0; l < edition->message_languages; ++l) {
        const char *code = inst_i18n_cart_code(edition->cart, l);
        Test_Check(!inst_text_path(path, sizeof path, INST_TEXT_MESSAGES, code), "a path");
        const CapturedFile *f = capture_find(path);
        Com_Text(text, sizeof text,
                 "{\"language\":\"%s\",\"strings\":[\n\"GO\",\n\"caf\xc3\xa9 \\\"5\\\\6\\\"\",\n\"\",\n[\"ONE\",\"TWO\"]\n]}\n", code);
        Test_Check(f && f->size == strlen(text) && !memcmp(f->bytes, text, f->size), "the messages are the cartridge's, as UTF-8");
    }
    const CapturedFile *page = capture_find("/data/ui/pages/01.bin");
    Test_Check(page && page->size == 32 && !memcmp(page->bytes, c.rom + GRAPHICS_AT + 0xb80 + 16, 32), "a page is byte for byte");
    capture_reset();
    free(c.rom);
}

/** Runs the synthetic checks. */
static void run_unit(void)
{
    const clock_t start = clock();
    store_rules();
    for (size_t i = 0; i < CARTS; ++i) sweep(&editions[i], i == 0), text_export(&editions[i]);
    damaged();
    printf("catalog unit: ok, %.1f ms\n", 1000.0 * (double)(clock() - start) / CLOCKS_PER_SEC);
}

/* ---- the real cartridges ---- */

/**
 * Reads a text file of a pack.
 * @param pk3 The pack.
 * @param path The pack path.
 * @param size Receives its length.
 * @return The NUL terminated text, freed by the caller.
 */
static char *pack_text(const MoTechArchive *pk3, const char *path, size_t *size)
{
    void *bytes = nullptr;
    Test_Check(motech_archive_read_unchecked(pk3, path, 64U << 20U, &bytes, size) == MOTECH_OK, path);
    char *text = malloc(*size + 1);
    Test_Check(text != nullptr, "memory");
    memcpy(text, bytes, *size);
    text[*size] = 0;
    free(bytes);
    return text;
}

/**
 * Orders two paths.
 * @param a The first path.
 * @param b The second path.
 * @return Below 0, 0 or above 0.
 */
static int by_name(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/**
 * Checks that the rows and the files of a pack name each other.
 * @param pk3 The pack.
 * @param json The catalog, cut up here.
 * @return The number of rows.
 */
static size_t check_rows(const MoTechArchive *pk3, char *json)
{
    size_t rows = 0, capacity = 0;
    char **paths = nullptr;
    char *assets = strstr(json, "\"assets\":[");
    char *found = assets ? strstr(assets, "\"path\":\"") : nullptr;
    while (found) {
        char *at = found + 8;
        char *end = strchr(at, '"');
        Test_Check(end != nullptr, "a path ends");
        *end = 0;
        Test_Check(motech_archive_holds(pk3, at), at);
        if (rows == capacity) {
            capacity = capacity ? 2 * capacity : 4096;
            char **grown = (char **)realloc((void *)paths, capacity * sizeof *paths);
            Test_Check(grown != nullptr, "memory");
            paths = grown;
        }
        paths[rows++] = at;
        found = strstr(end + 1, "\"path\":\"");
    }
    Test_Check(rows > 0, "the catalog has rows");
    qsort((void *)paths, rows,sizeof *paths, by_name);
    for (size_t i = 0; i < motech_archive_count(pk3); ++i) {
        const char *name = motech_archive_name(pk3, i);
        if (!strcmp(name, INST_PACK_FILE) || !strcmp(name, INST_CATALOG_FILE)) continue;
        Test_Check(bsearch((const void *)&name, (const void *)paths, rows, sizeof *paths, by_name) != nullptr, name);
    }
    free((void *)paths);
    return rows;
}

/**
 * Tells whether a table of a pack has a row of a sound id.
 * @param json The table.
 * @param id The sound id.
 * @return True when it has.
 */
static bool has_sound(const char *json, unsigned id)
{
    char row[32];
    Com_Text(row, sizeof row, "{\"id\":%u,", id);
    return strstr(json, row) != nullptr;
}

/**
 * Holds the cue table and the whole sound bank to the ids the cartridge has. The game asks for the loops 2220 of the Razor
 * Wind and 1840 of the Cerebral Bore. Every bank has the first and none the second, so the cartridge's Bore flies without
 * a loop. The import must not make one up or borrow a neighbour, which are 1820 and 1850. The same holds for every other id
 * the game asks for and no bank has. S_CuesAbsent lists them.
 * @param pk3 The pack.
 */
static void sound_ids(const MoTechArchive *pk3)
{
    static const char *const tables[] = {INST_CUES_FILE, INST_CUES_BANK_FILE};
    static const unsigned absent[] = {0,    1,    350,  351,  352,  353,  354,  355,  356,
                                      357,  358,  359,  360,  361,  362,  416,  420,  454,
                                      513,  540,  552,  810,  905,  1032, 1120, 1610, 1622,
                                      1840, 1930, 2423, 2510, 2524, 2622, 2960, 2995, 3120, 3130};
    static const unsigned near[] = {256,  530,  560,  748,  820,  900,  1000,
                                    2422, 2424, 2500, 2520, 2523, 2530, 2620,
                                    2630, 2920, 2980, 2990, 3100, 3135, 3140};
    for (size_t i = 0; i < sizeof tables / sizeof *tables; ++i) {
        size_t size = 0;
        char *json = pack_text(pk3, tables[i], &size);
        Test_Check(has_sound(json, 1820) && has_sound(json, 1850) && has_sound(json, 2220), "the bank's own ids are written");
        Test_Check(has_sound(json, 1600) && has_sound(json, 1620) && has_sound(json, 1621) && has_sound(json, 1623),
                   "the bank's ids around the absent ones are written");
        for (size_t k = 0; k < sizeof near / sizeof *near; ++k)
            Test_Check(has_sound(json, near[k]), "the bank's ids around the absent ones are written");
        for (size_t k = 0; k < sizeof absent / sizeof *absent; ++k)
            Test_Check(!has_sound(json, absent[k]), "an id no cartridge bank holds is not made up");
        free(json);
    }
}

/**
 * Extracts one ROM and holds its catalog and text to the cartridge.
 * @param edition The edition.
 * @param path The ROM.
 * @param work The work folder.
 */
static void real_cart(const Edition *edition, const char *path, const char *work)
{
    char user[INST_PATH], pack[INST_PATH], err[512] = "", text[256];
    InstRom rom;
    size_t size = 0;
    Com_Text(user, sizeof user, "%s/user-%s", work, edition->cart);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK && !inst_user_prepare(user), "a clean user tree");
    Test_Check(inst_rom_load(&rom, &inst_game, path) == INST_ROM_SUPPORTED && !strcmp(rom.dump->id, edition->cart), edition->cart);
    Test_Check(!inst_assets_extract_pk3(&inst_game, user, &rom, nullptr, nullptr, nullptr, pack, sizeof pack, err, sizeof err), err);
    inst_rom_free(&rom);
    MoTechArchive *pk3 = nullptr;
    Test_Check(motech_archive_open_file(pack, true, &pk3) == MOTECH_OK, pack);
    char *json = pack_text(pk3, INST_CATALOG_FILE, &size);
    for (size_t i = 0; i < sizeof shared_tables / sizeof *shared_tables; ++i) has_table(json, shared_tables[i].name, shared_tables[i].count);
    has_table(json, "world/models", edition->models);
    has_table(json, "world/animations", edition->animations);
    has_table(json, "boot/hud_glyphs", edition->hud_glyphs);
    for (size_t l = 0; l < COUNT_OF_LANGUAGES; ++l) {
        const char *code = inst_i18n_cart_code(edition->cart, l);
        if (l < edition->menu_languages) snprintf(text, sizeof text, "menu/text/%s", code), has_table(json, text, edition->menu_strings);
        if (l < edition->message_languages)
            snprintf(text, sizeof text, "boot/messages/%s", code), has_table(json, text, INST_TEXT_MESSAGE_ROWS);
    }
    const size_t rows = check_rows(pk3, json);
    free(json);
    sound_ids(pk3);
    char name[64];
    Test_Check(!inst_text_path(name, sizeof name, INST_TEXT_MENU, inst_i18n_cart_code(edition->cart, 0)), "the first language");
    char *menu = pack_text(pk3, name, &size);
    char *second = strstr(menu, ",\n");
    Com_Text(text, sizeof text, ",\n\"%s\",", edition->second_string);
    Test_Check(second && !strncmp(second, text, strlen(text)), "the menu text is in table order");
    free(menu);
    for (size_t l = 0; l < edition->message_languages; ++l) {
        Test_Check(!inst_text_path(name, sizeof name, INST_TEXT_MESSAGES, inst_i18n_cart_code(edition->cart, l)), "a language");
        char *messages = pack_text(pk3, name, &size);
        Test_Check(strstr(messages, "RAGE WARS") && strstr(messages, "MARK PACINI") && strstr(messages, "WWW.ACCLAIM.NET\"]\n]}"),
                   "the last message row is the credits");
        free(messages);
    }
    /* the HUD atlas draws exactly the characters 33 to 127 the cartridge's own table names, but for the ampersand and the
     * underscore, whose glyphs are blank in every cartridge, and with the percent sign the importer adds */
    char *pairs = pack_text(pk3, INST_TEXT_HUD_FILE, &size);
    void *widths = nullptr;
    Test_Check(motech_archive_read_unchecked(pk3, INST_IMAGES_HUD_FONT_WIDTHS, 96, &widths, &size) == MOTECH_OK && size == 96, "the HUD font widths");
    for (unsigned ch = 33; ch < 128; ++ch) {
        Com_Text(text, sizeof text, "[%u,", ch);
        const bool named = (strstr(pairs, text) && ch != '&' && ch != '_') || ch == '%', drawn = ((const uint8_t *)widths)[ch - 32] != 0;
        Com_Text(text, sizeof text, "%s: HUD character %u", edition->cart, ch);
        Test_Check(named == drawn, text);
    }
    free(widths);
    free(pairs);
    printf("catalog %s: %zu rows, %zu files\n", edition->cart, rows, motech_archive_count(pk3));
    motech_archive_close(pk3);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "the user tree is removed");
}

/**
 * Runs every ROM of a folder.
 * @param roms The folder.
 * @param work The work folder.
 * @return 0 on success, 77 when the folder holds no ROM.
 */
static int run_real(const char *roms, const char *work)
{
    size_t ran = 0;
    for (size_t i = 0; i < CARTS; ++i) {
        char path[INST_PATH];
        Com_Text(path, sizeof path, "%s/baserom.%s.z64", roms, editions[i].cart);
        FILE *f = fopen(path, "rb");
        if (!f) {
            printf("catalog %s: no ROM, skipped\n", editions[i].cart);
            continue;
        }
        Test_Check(fclose(f) == 0, "the file closes");
        real_cart(&editions[i], path, work);
        ++ran;
    }
    printf("catalog real: %zu of %d cartridges checked\n", ran, CARTS);
    return ran ? 0 : SKIPPED;
}

/**
 * Runs one mode.
 * @param argc The argument count.
 * @param argv --unit, or --real with the ROM folder and the work folder.
 * @return 0 on success, 77 when there is no ROM to check.
 */
int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--unit")) {
        run_unit();
        return 0;
    }
    Test_Check(argc == 4 && !strcmp(argv[1], "--real"), "usage: test_catalog (--unit | --real ROM_DIR WORK)");
    return run_real(argv[2], argv[3]);
}
