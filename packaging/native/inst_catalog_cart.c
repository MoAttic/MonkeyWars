/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The walk over the cartridge tables of inst_catalog_cart.h. */
#include "packaging/native/inst_catalog_cart.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_audio.h"
#include "packaging/native/inst_cart_convert.h"
#include "packaging/native/inst_cues.h"
#include "packaging/native/inst_images.h"
#include "packaging/native/inst_level.h"
#include "packaging/native/inst_model.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_world.h"

/* The words of the menu archive's header that name a block, each with its length in the next word. */
enum { TEXTURE_WORD = 0, FONT_WORD = 2, PALETTE_WORD = 4, GLYPH_WORD = 6, IMAGE_WORD = 16, BITMAP_WORD = 18 };
enum { ARCHIVE_HEADER = 84, TEXTURE_BYTES = 28, FONT_BYTES = 32, PALETTE_BYTES = 4, GLYPH_BYTES = 8, FONT_GLYPHS = 96 };

/** The walk's state. */
typedef struct {
    InstCatalog *catalog;
    const InstCatalogSource *source;
} Walk;

/** One table of the cartridge, for the message of a table that does not read. */
typedef struct {
    const char *name;
    int (*add)(const Walk *w);
} Step;

/** Reads a big endian word. @param p Four readable bytes. @return The word. */
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/** Reads a big endian halfword. @param p Two readable bytes. @return The halfword. */
static unsigned be16(const uint8_t *p)
{
    return (unsigned)p[0] << 8 | p[1];
}

/** Refuses the cartridge. @return -1 with errno EILSEQ. */
static int refuse(void)
{
    errno = EILSEQ;
    return -1;
}

/**
 * Gives the ROM offset of a byte of the normalised image.
 * @param w The walk.
 * @param p A pointer into the image.
 * @return Its offset.
 */
static size_t rom_at(const Walk *w, const uint8_t *p)
{
    return (size_t)(p - w->source->rom);
}

/**
 * Finds a block of the menu archive.
 * @param w The walk.
 * @param word The header word of its offset.
 * @param bytes Receives the block.
 * @param length Receives its length.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int menu_block(const Walk *w, unsigned word, const uint8_t **bytes, size_t *length)
{
    const InstPackSlice *g = w->source->graphics;
    const uint8_t *archive = w->source->rom + g->offset;
    if (g->size < ARCHIVE_HEADER) return refuse();
    const size_t at = be32(archive + 4 * (size_t)word);
    *length = be32(archive + 4 * (size_t)word + 4);
    *bytes = archive + at;
    return at < ARCHIVE_HEADER || at > g->size || *length > g->size - at ? refuse() : 0;
}

/** Adds the texture records of the menu archive. @param w The walk. @return 0 on success, -1 with errno set. */
static int menu_textures(const Walk *w)
{
    const uint8_t *records, *images;
    size_t length, extent, previous = 0;
    if (menu_block(w, TEXTURE_WORD, &records, &length) || menu_block(w, IMAGE_WORD, &images, &extent)) return -1;
    if (!length || length % TEXTURE_BYTES) return refuse();
    const size_t count = length / TEXTURE_BYTES;
    const int table = inst_catalog_table(w->catalog, "menu/textures", count);
    if (table < 0) return -1;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *r = records + i * TEXTURE_BYTES;
        const unsigned bits = be16(r + 8), width = be16(r + 10), height = be16(r + 12);
        const size_t at = be32(r + 20);
        /* the files are numbered in the order of the pixels, so a record is its own number only when they ascend */
        const bool out_of_order = i && at <= previous;
        const bool flat = !width || !height;
        if (at >= extent || out_of_order || flat) return refuse();
        previous = at;
        char path[64];
        snprintf(path, sizeof path, INST_IMAGES_UI_DIR "/%04zu.png", i);
        if (inst_catalog_add(w->catalog, table,
                             &(InstCatalogRow){.index = i, .kind = "image", .rom = rom_at(w, images) + at,
                                               .size = inst_texture_pixel_bytes(bits, width, height), .width = width,
                                               .height = height, .path = path}))
            return -1;
    }
    return 0;
}

/** The font blocks of the menu archive and their catalog tables. */
typedef struct {
    const uint8_t *records, *palettes, *glyphs, *bitmaps;
    size_t records_size, palettes_size, glyphs_size, bitmaps_size;
    size_t palette_count, glyph_count;
    int font_table, palette_table, glyph_table;
} Fonts;

/** Finds the four font blocks. @param w The walk. @param b Receives them. @return 0, or -1 with errno set. */
static int font_blocks(const Walk *w, Fonts *b)
{
    if (menu_block(w, FONT_WORD, &b->records, &b->records_size)) return -1;
    if (menu_block(w, PALETTE_WORD, &b->palettes, &b->palettes_size)) return -1;
    if (menu_block(w, GLYPH_WORD, &b->glyphs, &b->glyphs_size)) return -1;
    return menu_block(w, BITMAP_WORD, &b->bitmaps, &b->bitmaps_size);
}

/**
 * Adds the palettes of one font.
 * @param w The walk.
 * @param b The font blocks.
 * @param r The font record.
 * @param f The font.
 * @param palette The next palette, which advances.
 * @return 0, or -1 with errno set.
 */
static int font_palettes(const Walk *w, const Fonts *b, const uint8_t *r, size_t f, size_t *palette)
{
    const size_t banks = be16(r + 14);
    char path[64];
    for (size_t k = 0; k < banks; ++k, ++*palette) {
        const size_t at = be32(b->palettes + *palette * PALETTE_BYTES), size = 2 * (size_t)be16(r + 8);
        if (at > b->bitmaps_size || size > b->bitmaps_size - at ||
            inst_images_font_path(path, sizeof path, (unsigned)f, (unsigned)k))
            return refuse();
        if (inst_catalog_add(w->catalog, b->palette_table,
                             &(InstCatalogRow){.index = *palette, .kind = "font_atlas", .rom = rom_at(w, b->bitmaps) + at,
                                               .size = size, .path = path}))
            return -1;
    }
    return 0;
}

/**
 * Adds the glyphs of one font.
 * @param w The walk.
 * @param b The font blocks.
 * @param first The font's first glyph.
 * @param path The font's first atlas.
 * @return 0, or -1 with errno set.
 */
static int font_glyphs(const Walk *w, const Fonts *b, size_t first, const char *path)
{
    for (size_t k = 0; k < FONT_GLYPHS; ++k) {
        const uint8_t *g = b->glyphs + (first + k) * GLYPH_BYTES;
        const bool inked = (int8_t)g[4] > 0 && (int8_t)g[5] > 0;
        const size_t bytes = inked ? (size_t)g[5] * (g[6] / 2u) : 0;
        const unsigned width = inked ? g[4] : 0;
        if (inst_catalog_add(w->catalog, b->glyph_table,
                             &(InstCatalogRow){.index = first + k, .kind = "glyph", .rom = rom_at(w, b->bitmaps) + be32(g),
                                               .size = bytes, .width = width,
                                               .height = inked ? g[5] : 0, .within = true, .path = path}))
            return -1;
    }
    return 0;
}

/**
 * Adds one font, its palettes and glyphs.
 * @param w The walk.
 * @param b The font blocks.
 * @param f The font.
 * @param palette The next palette, which advances.
 * @return 0, or -1 with errno set.
 */
static int add_font(const Walk *w, const Fonts *b, size_t f, size_t *palette)
{
    const uint8_t *r = b->records + f * FONT_BYTES;
    const size_t banks = be16(r + 14), first = be32(r + 20) / GLYPH_BYTES;
    char path[64];
    const bool glyphs_inside =
        !(be32(r + 20) % GLYPH_BYTES) && first <= b->glyph_count && FONT_GLYPHS <= b->glyph_count - first;
    if (!glyphs_inside || banks > b->palette_count - *palette ||
        inst_images_font_metrics_path(path, sizeof path, (unsigned)f))
        return refuse();
    if (inst_catalog_add(w->catalog, b->font_table,
                         &(InstCatalogRow){.index = f, .kind = "font", .rom = rom_at(w, r), .size = FONT_BYTES, .path = path}))
        return -1;
    if (font_palettes(w, b, r, f, palette)) return -1;
    if (inst_images_font_path(path, sizeof path, (unsigned)f, 0)) return refuse();
    return font_glyphs(w, b, first, path);
}

/** Adds the fonts of the menu archive, their palettes and glyphs. @param w The walk. @return 0, or -1 with errno set. */
static int menu_fonts(const Walk *w)
{
    Fonts b;
    size_t palette = 0;
    if (font_blocks(w, &b)) return -1;
    const bool records_ok = b.records_size && !(b.records_size % FONT_BYTES);
    if (!records_ok || b.palettes_size % PALETTE_BYTES || b.glyphs_size % GLYPH_BYTES) return refuse();
    const size_t fonts = b.records_size / FONT_BYTES;
    b.palette_count = b.palettes_size / PALETTE_BYTES;
    b.glyph_count = b.glyphs_size / GLYPH_BYTES;
    b.font_table = inst_catalog_table(w->catalog, "menu/fonts", fonts);
    b.palette_table = inst_catalog_table(w->catalog, "menu/font_palettes", b.palette_count);
    b.glyph_table = inst_catalog_table(w->catalog, "menu/glyphs", b.glyph_count);
    if (b.font_table < 0 || b.palette_table < 0 || b.glyph_table < 0) return -1;
    for (size_t f = 0; f < fonts; ++f)
        if (add_font(w, &b, f, &palette)) return -1;
    return palette == b.palette_count ? 0 : refuse();
}

/**
 * Adds the rows of one text table.
 * @param w The walk.
 * @param prefix The table's name before the language.
 * @param kind The file's kind.
 * @param language The language code, nullptr for a language the cartridge should not have.
 * @param text The table, released here.
 * @param base The ROM offset the strings count from.
 * @return 0 on success, -1 with errno set.
 */
static int text_rows(const Walk *w, const char *prefix, InstTextKind kind, const char *language, InstTextTable *text, size_t base)
{
    char name[48], path[64];
    int result = -1;
    if (!language || snprintf(name, sizeof name, "%s/%s", prefix, language) >= (int)sizeof name ||
        inst_text_path(path, sizeof path, kind, language)) {
        refuse();
        goto done;
    }
    const int table = inst_catalog_table(w->catalog, name, text->row_count);
    if (table < 0) goto done;
    for (size_t i = 0; i < text->row_count; ++i) {
        const InstTextRow *row = &text->rows[i];
        size_t size = 0;
        for (size_t k = 0; k < row->count; ++k) size += text->strings[row->first + k].size;
        const char *form = row->list ? "strings" : "string";
        if (inst_catalog_add(w->catalog, table,
                             &(InstCatalogRow){.index = i, .kind = form,
                                               .rom = row->count ? base + text->strings[row->first].at : 0, .size = size,
                                               .path = path}))
            goto done;
    }
    result = 0;
done:
    inst_text_free(text);
    return result;
}

/** Adds the text of the menu archive. @param w The walk. @return 0 on success, -1 with errno set. */
static int menu_text(const Walk *w)
{
    const InstPackSlice *g = w->source->graphics;
    const uint8_t *archive = w->source->rom + g->offset;
    size_t languages;
    if (inst_text_menu_languages(archive, g->size, &languages)) return -1;
    for (size_t l = 0; l < languages; ++l) {
        InstTextTable text;
        if (inst_text_menu_read(archive, g->size, l, &text) ||
            text_rows(w, "menu/text", INST_TEXT_MENU, inst_i18n_cart_code(w->source->facts->cart, l), &text, g->offset))
            return -1;
    }
    return 0;
}

/** Adds the menu pages. @param w The walk. @return 0 on success, -1 with errno set. */
static int menu_pages(const Walk *w)
{
    const InstPackSlice *g = w->source->graphics;
    const uint8_t *archive = w->source->rom + g->offset;
    size_t count;
    if (inst_text_page_count(archive, g->size, &count)) return -1;
    const int table = inst_catalog_table(w->catalog, "menu/pages", count);
    if (table < 0) return -1;
    for (size_t i = 0; i < count; ++i) {
        InstMenuPage page;
        char path[64];
        if (inst_text_page(archive, g->size, i, &page) || inst_text_page_path(path, sizeof path, i)) return refuse();
        if (inst_catalog_add(w->catalog, table,
                             &(InstCatalogRow){.index = i, .kind = "page", .rom = g->offset + page.at, .size = page.size, .path = path}))
            return -1;
    }
    return 0;
}

/** Adds the resident messages and the HUD font pairs. @param w The walk. @return 0 on success, -1 with errno set. */
static int boot_text(const Walk *w)
{
    const InstTextFacts *facts = w->source->facts;
    for (size_t l = 0; l < facts->languages; ++l) {
        InstTextTable text;
        if (inst_text_messages_read(w->source->cart, w->source->size, facts, l, &text) ||
            text_rows(w, "boot/messages", INST_TEXT_MESSAGES, inst_i18n_cart_code(facts->cart, l), &text, 0))
            return -1;
    }
    const int table = inst_catalog_table(w->catalog, "boot/hud_glyphs", facts->hud_pair_count);
    if (table < 0) return -1;
    for (size_t i = 0; i < facts->hud_pair_count; ++i)
        if (inst_catalog_add(w->catalog, table,
                             &(InstCatalogRow){.index = i, .kind = "character", .rom = facts->hud_pairs + 2 * i, .size = 2,
                                               .path = INST_TEXT_HUD_FILE}))
            return -1;
    return 0;
}

/**
 * Finds the parts of the audio slice its first words name.
 * @param w The walk.
 * @param control Receives the ROM offset of the control container.
 * @param samples Receives the ROM offset of the sample table, where the container ends.
 * @param bank Receives the ROM offset of the sound bank, where the sample table ends.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int audio_parts(const Walk *w, size_t *control, size_t *samples, size_t *bank)
{
    const InstPackSlice *a = w->source->audio;
    const uint8_t *head = w->source->rom + a->offset;
    if (a->size < 32) return refuse();
    *control = be32(head);
    *samples = be32(head + 8);
    *bank = be32(head + 12);
    const bool ordered = *control < *samples && *samples < *bank;
    const bool inside = *control >= a->offset + 32 && *bank < a->offset + a->size;
    return !ordered || !inside || *samples - *control > INT32_MAX ? refuse() : 0;
}

/** Adds the samples and the music instruments. @param w The walk. @return 0 on success, -1 with errno set. */
static int audio_samples(const Walk *w)
{
    size_t control, samples, bank;
    if (audio_parts(w, &control, &samples, &bank)) return -1;
    const uint8_t *container = w->source->rom + control;
    const int32_t length = (int32_t)(samples - control), count = inst_al_waves(container, length, nullptr, 0);
    if (count <= 0) return refuse();
    InstAlWave *waves = calloc((size_t)count, sizeof *waves);
    if (!waves) return -1;
    int result = -1;
    const int table = inst_catalog_table(w->catalog, "audio/samples", (size_t)count);
    if (table < 0) goto done;
    if (inst_al_waves(container, length, waves, count) != count) {
        refuse();
        goto done;
    }
    for (int32_t i = 0; i < count; ++i) {
        char path[96];
        const size_t at = samples + waves[i].base;
        if (at >= bank || waves[i].len > bank - at || inst_cues_sample_path(path, sizeof path, at - w->source->audio->offset)) {
            refuse();
            goto done;
        }
        if (inst_catalog_add(w->catalog, table,
                             &(InstCatalogRow){.index = (size_t)i, .kind = "sample", .rom = at, .size = waves[i].len, .path = path}))
            goto done;
    }
    int32_t instruments = 0;
    if (inst_al_sounds(container, length, 0, 0, &instruments, nullptr, 0) <= 0) {
        refuse();
        goto done;
    }
    const int instrument_table = inst_catalog_table(w->catalog, "audio/instruments", (size_t)instruments);
    if (instrument_table < 0) goto done;
    for (int32_t i = 0; i < instruments; ++i)
        if (inst_catalog_add(w->catalog, instrument_table,
                             &(InstCatalogRow){.index = (size_t)i, .kind = "instrument", .rom = control,
                                               .size = samples - control, .path = "data/music/bank.bin"}))
            goto done;
    result = 0;
done:
    free(waves);
    return result;
}

/** The sections of the sound bank. */
enum { VARIANT_SECTION = 2, FIRST_PRESET = 3, PRESET_TABLES = 3 };

/** The parts of the sound bank the catalog lists. */
typedef struct {
    const uint8_t *sounds, *songs, *variants, *keys, *index;
    size_t sounds_size, songs_size, variants_size, keys_size, index_size;
} SoundBank;

/**
 * Finds the parts of the sound bank.
 * @param bank The bank.
 * @param bank_size Its length.
 * @param s Receives the parts.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int bank_sections(const uint8_t *bank, size_t bank_size, SoundBank *s)
{
    if (inst_world_pack_section(bank, bank_size, 0, &s->sounds, &s->sounds_size)) return refuse();
    if (inst_world_pack_section(bank, bank_size, 1, &s->songs, &s->songs_size)) return refuse();
    if (inst_world_pack_section(s->sounds, s->sounds_size, VARIANT_SECTION, &s->variants, &s->variants_size))
        return refuse();
    if (inst_world_pack_section(s->songs, s->songs_size, 0, &s->keys, &s->keys_size)) return refuse();
    return inst_world_pack_section(s->songs, s->songs_size, 1, &s->index, &s->index_size) ? refuse() : 0;
}

/**
 * Adds the voices of the sound variants.
 * @param w The walk.
 * @param s The bank's parts.
 * @param variant_count The number of variants.
 * @return 0 on success, -1 with errno set.
 */
static int sound_voices(const Walk *w, const SoundBank *s, size_t variant_count)
{
    const int variant_table = inst_catalog_table(w->catalog, "audio/sounds", variant_count);
    if (variant_table < 0) return -1;
    for (size_t i = 0; i < variant_count; ++i) {
        const uint8_t *variant, *group;
        size_t variant_size, group_size;
        if (inst_world_pack_section(s->variants, s->variants_size, i, &variant, &variant_size) ||
            inst_world_pack_section(variant, variant_size, 1, &group, &group_size) || group_size < 8)
            return refuse();
        const size_t stride = be32(group), records = be32(group + 4);
        if (!stride || !records || records > (group_size - 8) / stride) return refuse();
        for (size_t k = 0; k < records; ++k)
            if (inst_catalog_add(w->catalog, variant_table,
                                 &(InstCatalogRow){.index = i, .part = {(unsigned)k}, .part_count = 1, .kind = "voice",
                                                   .rom = rom_at(w, group) + 8 + k * stride, .size = stride,
                                                   .path = INST_CUES_BANK_FILE}))
                return -1;
    }
    return 0;
}

/** Adds the preset tables. @param w The walk. @param s The bank's parts. @return 0 on success, -1 with errno set. */
static int sound_presets(const Walk *w, const SoundBank *s)
{
    const int preset_table = inst_catalog_table(w->catalog, "audio/presets", PRESET_TABLES);
    if (preset_table < 0) return -1;
    for (size_t i = 0; i < PRESET_TABLES; ++i) {
        const uint8_t *presets;
        size_t size;
        if (inst_world_pack_section(s->sounds, s->sounds_size, FIRST_PRESET + i, &presets, &size)) return refuse();
        if (inst_catalog_add(w->catalog, preset_table,
                             &(InstCatalogRow){.index = i, .kind = "presets", .rom = rom_at(w, presets), .size = size,
                                               .path = INST_CUES_BANK_FILE}))
            return -1;
    }
    return 0;
}

/**
 * Adds the songs, a header and a sequence each.
 * @param w The walk.
 * @param s The bank's parts.
 * @param song_parts The number of parts.
 * @return 0 on success, -1 with errno set.
 */
static int sound_songs(const Walk *w, const SoundBank *s, size_t song_parts)
{
    const int song_table = inst_catalog_table(w->catalog, "audio/songs", song_parts / 2);
    if (song_table < 0) return -1;
    for (size_t i = 0; i < song_parts; ++i) {
        const uint8_t *part;
        size_t size;
        char path[96];
        const uint32_t id = be32(s->keys + 8 + 4 * (i / 2));
        if (inst_world_pack_section(s->index, s->index_size, i, &part, &size) ||
            (i % 2 ? inst_cues_track_path(path, sizeof path, id) : inst_cues_track_meta_path(path, sizeof path, id)))
            return refuse();
        if (inst_catalog_add(w->catalog, song_table,
                             &(InstCatalogRow){.index = i / 2, .part = {(unsigned)(i % 2)}, .part_count = 1,
                                               .kind = i % 2 ? "sequence" : "song", .rom = rom_at(w, part), .size = size,
                                               .path = path}))
            return -1;
    }
    return 0;
}

/** Adds the sound variants, presets and songs. @param w The walk. @return 0 on success, -1 with errno set. */
static int audio_bank(const Walk *w)
{
    size_t control, samples, at;
    SoundBank s;
    if (audio_parts(w, &control, &samples, &at)) return -1;
    const uint8_t *bank = w->source->rom + at;
    const size_t bank_size = w->source->audio->offset + w->source->audio->size - at;
    if (bank_sections(bank, bank_size, &s)) return -1;
    const size_t variant_count = inst_world_pack_count(s.variants, s.variants_size);
    const size_t song_parts = inst_world_pack_count(s.index, s.index_size);
    const bool paired = song_parts && !(song_parts % 2) && s.keys_size >= 8;
    if (!variant_count || !paired) return refuse();
    if (be32(s.keys + 4) != song_parts / 2 || song_parts / 2 > (s.keys_size - 8) / 4) return refuse();
    if (sound_voices(w, &s, variant_count)) return -1;
    if (sound_presets(w, &s)) return -1;
    return sound_songs(w, &s, song_parts);
}

/**
 * Finds a root group of the world.
 * @param w The walk.
 * @param group The group.
 * @param bytes Receives its stored bytes.
 * @param size Receives their length.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int world_group(const Walk *w, size_t group, const uint8_t **bytes, size_t *size)
{
    const InstPackSlice *s = w->source->world;
    return inst_world_pack_section(w->source->rom + s->offset, s->size, group, bytes, size) ? refuse() : 0;
}

/**
 * Names the pack file of a converted root group.
 * @param out Receives the path.
 * @param capacity Room in out.
 * @param group The group.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int group_path(char *out, size_t capacity, size_t group)
{
    const char *name = inst_level_root_name(group);
    return !name || snprintf(out, capacity, "data/world/%s.bin", name) >= (int)capacity ? refuse() : 0;
}

/** Adds the root groups. @param w The walk. @return 0 on success, -1 with errno set. */
static int world_groups(const Walk *w)
{
    const InstPackSlice *s = w->source->world;
    const size_t count = inst_world_pack_count(w->source->rom + s->offset, s->size);
    if (!count) return refuse();
    const int table = inst_catalog_table(w->catalog, "world/groups", count);
    if (table < 0) return -1;
    for (size_t g = 0; g < count; ++g) {
        const uint8_t *bytes;
        size_t size;
        char path[64];
        if (world_group(w, g, &bytes, &size) || group_path(path, sizeof path, g) ||
            inst_catalog_add(w->catalog, table,
                             &(InstCatalogRow){.index = g, .kind = "data", .rom = rom_at(w, bytes), .size = size, .path = path}))
            return -1;
    }
    return 0;
}

/**
 * Adds a table whose entries lie whole in the file of their root group.
 * @param w The walk.
 * @param name The table's name.
 * @param kind The rows' kind.
 * @param group The root group.
 * @return 0 on success, -1 with errno set.
 */
static int group_entries(const Walk *w, const char *name, const char *kind, size_t group)
{
    const uint8_t *directory;
    size_t size;
    char path[64];
    if (world_group(w, group, &directory, &size) || group_path(path, sizeof path, group)) return -1;
    const size_t count = inst_world_pack_count(directory, size);
    if (!count) return refuse();
    const int table = inst_catalog_table(w->catalog, name, count);
    if (table < 0) return -1;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *entry;
        size_t length;
        if (inst_world_pack_section(directory, size, i, &entry, &length)) return refuse();
        if (inst_catalog_add(w->catalog, table,
                             &(InstCatalogRow){.index = i, .kind = kind, .rom = rom_at(w, entry), .size = length, .path = path}))
            return -1;
    }
    return 0;
}

/** The sections of a model object. */
enum { VARIANTS = 1, ANIMATIONS = 2 };

/** The catalog tables of the models and the animation clips. */
typedef struct {
    int models, animations;
    const char *clip_path;
    size_t clips; /**< The next clip. */
} Models;

/**
 * Adds the variants and animations of one model object.
 * @param w The walk.
 * @param m The tables.
 * @param object The object.
 * @param object_size Its length.
 * @param i Its number.
 * @return 0 on success, -1 with errno set.
 */
static int object_parts(const Walk *w, Models *m, const uint8_t *object, size_t object_size, size_t i)
{
    for (unsigned section = VARIANTS; section <= ANIMATIONS; ++section) {
        const uint8_t *list, *part;
        size_t list_size, part_size;
        if (inst_world_pack_section(object, object_size, section, &list, &list_size)) return refuse();
        const size_t parts = inst_world_pack_count(list, list_size);
        for (size_t p = 0; p < parts; ++p) {
            char path[64];
            if (inst_world_pack_section(list, list_size, p, &part, &part_size) || inst_model_path(path, sizeof path, i, p))
                return refuse();
            const bool model = section == VARIANTS;
            const size_t index = model ? i : m->clips++;
            const char *kind = model ? "model" : "animation";
            InstCatalogRow row = {.index = index, .part = {(unsigned)p}, .part_count = 1,
                                  .kind = kind, .rom = rom_at(w, part), .size = part_size,
                                  .path = model ? path : m->clip_path};
            if (!model) row.part[0] = (unsigned)i, row.part[1] = (unsigned)p, row.part_count = 2;
            if (inst_catalog_add(w->catalog, model ? m->models : m->animations, &row)) return -1;
        }
    }
    return 0;
}

/** Adds the models and their animations. @param w The walk. @return 0 on success, -1 with errno set. */
static int world_models(const Walk *w)
{
    const uint8_t *directory;
    size_t size, clips = 0;
    char clip_path[64];
    if (world_group(w, INST_MODEL_GROUP, &directory, &size) || group_path(clip_path, sizeof clip_path, INST_MODEL_GROUP)) return -1;
    const size_t count = inst_world_pack_count(directory, size);
    if (!count) return refuse();
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *object, *list;
        size_t object_size, list_size;
        if (inst_world_pack_section(directory, size, i, &object, &object_size) ||
            inst_world_pack_section(object, object_size, ANIMATIONS, &list, &list_size))
            return refuse();
        clips += inst_world_pack_count(list, list_size);
    }
    Models m = {.models = inst_catalog_table(w->catalog, "world/models", count),
                .animations = inst_catalog_table(w->catalog, "world/animations", clips),
                .clip_path = clip_path};
    if (m.models < 0 || m.animations < 0) return -1;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *object;
        size_t object_size;
        if (inst_world_pack_section(directory, size, i, &object, &object_size)) return refuse();
        if (object_parts(w, &m, object, object_size, i)) return -1;
    }
    return 0;
}

/**
 * Adds every variation of one world texture.
 * @param w The walk.
 * @param table The catalog table.
 * @param i The texture.
 * @param row The row of the texture, complete but for its part and path.
 * @param block The texture block.
 * @param block_size Its length.
 * @param shape Its shape.
 * @return 0 on success, -1 with errno set.
 */
static int texture_variations(const Walk *w, int table, size_t i, InstCatalogRow row, const uint8_t *block,
                              size_t block_size, const InstWorldTexture *shape)
{
    const size_t palettes = inst_world_paletted(shape->format) ? shape->palettes : 1;
    const size_t variations = shape->frames * palettes * inst_images_modes(shape->format);
    const size_t modes = inst_images_modes(shape->format);
    for (size_t v = 0; v < variations; ++v) {
        const size_t mode = v % modes, palette = v / modes % palettes, frame = v / modes / palettes;
        char name[48], path[96];
        if (inst_images_variation_name(block, block_size, frame, palette, (unsigned)mode, name, sizeof name) ||
            snprintf(path, sizeof path, INST_IMAGES_DIR "/%s", name) >= (int)sizeof path)
            return refuse();
        row.index = i;
        row.part[0] = (unsigned)frame;
        row.part[1] = (unsigned)palette;
        row.part[2] = (unsigned)mode;
        row.path = path;
        if (inst_catalog_add(w->catalog, table, &row)) return -1;
    }
    return 0;
}

/** Adds the world textures. @param w The walk. @return 0 on success, -1 with errno set. */
static int world_textures(const Walk *w)
{
    const InstPackSlice *s = w->source->world;
    const uint8_t *world = w->source->rom + s->offset, *directory;
    size_t size;
    if (world_group(w, INST_WORLD_GROUP_TEXTURES, &directory, &size)) return -1;
    const size_t count = inst_world_pack_count(directory, size);
    if (!count) return refuse();
    const int table = inst_catalog_table(w->catalog, "world/textures", count);
    if (table < 0) return -1;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *entry = nullptr, *block = nullptr;
        size_t entry_size = 0, block_size = 0;
        uint8_t *owned = nullptr;
        InstWorldTexture shape;
        int bad = inst_world_pack_section(directory, size, i, &entry, &entry_size) ||
                          inst_world_texture_block(world, s->size, i, &owned, &block, &block_size) ||
                          inst_world_texture_shape(block, block_size, &shape)
                      ? refuse()
                      : 0;
        if (!bad)
            bad = texture_variations(w, table, i,
                                     (InstCatalogRow){.part_count = 3, .kind = "texture", .rom = rom_at(w, entry),
                                                      .size = entry_size, .width = shape.width, .height = shape.height},
                                     block, block_size, &shape);
        free(owned);
        if (bad) return -1;
    }
    return 0;
}

/**
 * Adds every frame of one sprite bundle.
 * @param w The walk.
 * @param table The catalog table.
 * @param i The sprite.
 * @param row The row of the sprite, complete but for its part, size on screen and path.
 * @param bundle The bundle.
 * @param bundle_size Its length.
 * @return 0 on success, -1 with errno set.
 */
static int sprite_frames(const Walk *w, int table, size_t i, InstCatalogRow row, const uint8_t *bundle,
                         size_t bundle_size)
{
    if (bundle_size < 8 || !be16(bundle) || be16(bundle) > (bundle_size - 8) / 8) return refuse();
    const size_t frames = be16(bundle);
    for (size_t f = 0; f < frames; ++f) {
        /* a frame's grid opens with its columns, rows, width and height */
        const size_t grid = be32(bundle + 8 + 8 * f);
        char path[64];
        if (grid > bundle_size || bundle_size - grid < 8 ||
            inst_images_sprite_path(path, sizeof path, i, be16(bundle + 2), f))
            return refuse();
        row.index = i;
        row.part[0] = (unsigned)f;
        row.width = be16(bundle + grid + 4);
        row.height = be16(bundle + grid + 6);
        row.path = path;
        if (inst_catalog_add(w->catalog, table, &row)) return -1;
    }
    return 0;
}

/** Adds the sprites. @param w The walk. @return 0 on success, -1 with errno set. */
static int world_sprites(const Walk *w)
{
    const InstPackSlice *s = w->source->world;
    const uint8_t *world = w->source->rom + s->offset, *directory;
    size_t size;
    if (world_group(w, INST_WORLD_GROUP_SPRITES, &directory, &size)) return -1;
    const size_t count = inst_world_pack_count(directory, size);
    if (!count) return refuse();
    const int table = inst_catalog_table(w->catalog, "world/sprites", count);
    if (table < 0) return -1;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *entry = nullptr, *bundle = nullptr;
        size_t entry_size = 0, bundle_size = 0;
        uint8_t *owned = nullptr;
        int bad = inst_world_pack_section(directory, size, i, &entry, &entry_size) ||
                          inst_world_sprite_block(world, s->size, i, &owned, &bundle, &bundle_size)
                      ? refuse()
                      : 0;
        if (!bad)
            bad = sprite_frames(w, table, i,
                                (InstCatalogRow){.part_count = 1, .kind = "sprite", .rom = rom_at(w, entry),
                                                 .size = entry_size},
                                bundle, bundle_size);
        free(owned);
        if (bad) return -1;
    }
    return 0;
}

/** Adds the levels. @param w The walk. @return 0 on success, -1 with errno set. */
static int world_levels(const Walk *w)
{
    const uint8_t *directory;
    size_t size;
    if (world_group(w, INST_CART_LEVEL_GROUP, &directory, &size)) return -1;
    const size_t count = inst_world_pack_count(directory, size);
    if (!count) return refuse();
    const int table = inst_catalog_table(w->catalog, "world/levels", count);
    if (table < 0) return -1;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *level, *section;
        size_t level_size, section_size;
        if (inst_world_pack_section(directory, size, i, &level, &level_size)) return refuse();
        const size_t sections = inst_world_pack_count(level, level_size);
        if (sections != INST_CART_LEVEL_SECTIONS) return refuse();
        for (size_t k = 0; k < sections; ++k) {
            char path[96];
            if (inst_world_pack_section(level, level_size, k, &section, &section_size) ||
                snprintf(path, sizeof path, "levels/%04zu/%s.bin", i, inst_level_section_name(k)) >= (int)sizeof path)
                return refuse();
            if (inst_catalog_add(w->catalog, table,
                                 &(InstCatalogRow){.index = i, .part = {(unsigned)k}, .part_count = 1, .kind = "level",
                                                   .rom = rom_at(w, section), .size = section_size, .path = path}))
                return -1;
        }
    }
    return 0;
}

/** Adds the cinemas and the trial levels. @param w The walk. @return 0 on success, -1 with errno set. */
static int world_scripts(const Walk *w)
{
    enum { CINEMAS = 18, TRIALS = 21 };
    return group_entries(w, "world/cinemas", "cinema", CINEMAS) || group_entries(w, "world/trials", "trial", TRIALS) ? -1 : 0;
}

/** True when a catalog source names its cartridge, its facts and its three slices. */
static bool source_complete(const InstCatalogSource *source)
{
    const bool image = source && source->rom && source->cart;
    if (!image) return false;
    const bool slices = source->audio && source->graphics && source->world;
    return source->facts && slices;
}

int inst_catalog_cart(InstCatalog *catalog, const InstCatalogSource *source, char *err, size_t err_cap)
{
    static const Step steps[] = {
        {"menu textures", menu_textures}, {"menu fonts", menu_fonts},       {"menu text", menu_text},
        {"menu pages", menu_pages},       {"game messages", boot_text},     {"samples", audio_samples},
        {"sound bank", audio_bank},       {"world groups", world_groups},   {"models", world_models},
        {"world textures", world_textures}, {"sprites", world_sprites},     {"levels", world_levels},
        {"cinemas and trials", world_scripts},
    };
    if (!catalog || !source_complete(source)) {
        errno = EINVAL;
        return -1;
    }
    const InstPackSlice *const slices[] = {source->audio, source->graphics, source->world};
    for (size_t i = 0; i < sizeof slices / sizeof *slices; ++i)
        if (slices[i]->offset > source->size || slices[i]->size > source->size - slices[i]->offset) {
            errno = EINVAL;
            return -1;
        }
    const Walk walk = {catalog, source};
    for (size_t i = 0; i < sizeof steps / sizeof *steps; ++i)
        if (steps[i].add(&walk)) {
            const int saved = errno;
            if (err && err_cap) snprintf(err, err_cap, "the table of %s does not read whole", steps[i].name);
            errno = saved;
            return -1;
        }
    return 0;
}
