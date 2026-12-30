/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The readers of the tables of a cartridge that the importer runs: packed blocks, texts, songs, sprites, textures, models and
 * the conversion of a level. No seed holds a byte of a cartridge. */
#include <stdlib.h>
#include <string.h>

#include "fuzz.h"
#include "packaging/native/inst_audio.h"
#include "packaging/native/inst_cart_convert.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_model.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_text.h"
#include "packaging/native/inst_world.h"
#include "readers.h"

enum { MOST_TRIED = 8, WAVES = 16, SONG_ROOM = 1024 };

/** The first entries of a table, so that one input stays quick. */
static size_t few(size_t count) {
    if (count > MOST_TRIED) {
        return MOST_TRIED;
    }
    return count;
}

static const char *read_packed(const uint8_t *bytes, size_t size) {
    uint8_t *owned = nullptr;
    size_t length = 0;
    const uint8_t *block = inst_rnc_unpack_block(bytes, size, &owned, &length);
    const bool holds = block != nullptr || owned == nullptr;
    free(owned);
    return Fuzz_Promise(holds, "a damaged stream gives no bytes");
}

static const char *read_sprite(const uint8_t *bytes, size_t size) {
    int width = 0;
    int height = 0;
    uint8_t *pixels = inst_sprite_decode_bundle(bytes, size, 0, &width, &height);
    const bool sized = width > 0 && height > 0;
    const bool read = pixels != nullptr;
    free(pixels);
    return Fuzz_Promise(!read || sized, "a sprite has a size");
}

static const char *write_table(InstTextTable *table) {
    char *json = nullptr;
    size_t length = 0;
    if (inst_text_json(table, "en", &json, &length) == 0) {
        free(json);
    }
    inst_text_free(table);
    return nullptr;
}

static const char *read_menu_text(const uint8_t *bytes, size_t size) {
    size_t languages = 0;
    if (inst_text_menu_languages(bytes, size, &languages) == 0) {
        for (size_t i = 0; i < few(languages); i++) {
            InstTextTable table = {0};
            if (inst_text_menu_read(bytes, size, i, &table) == 0) {
                (void)write_table(&table);
            }
        }
    }
    size_t pages = 0;
    if (inst_text_page_count(bytes, size, &pages) != 0) {
        return nullptr;
    }
    for (size_t i = 0; i < few(pages); i++) {
        InstMenuPage page;
        if (inst_text_page(bytes, size, i, &page) != 0) {
            continue;
        }
        if (page.at > size || page.size > size - page.at) {
            return "a page lies inside the archive";
        }
    }
    return nullptr;
}

static const char *read_messages(const uint8_t *bytes, size_t size) {
    static const InstTextFacts facts = {.cart = "fuzz", .message_rows = 2, .languages = 2};
    for (size_t language = 0; language < facts.languages; language++) {
        InstTextTable table = {0};
        if (inst_text_messages_read(bytes, size, &facts, language, &table) == 0) {
            (void)write_table(&table);
        }
    }
    return nullptr;
}

/** A song goes to a MIDI file that carries it and comes back as it was. */
static const char *read_song(const uint8_t *bytes, size_t size) {
    uint8_t *file = nullptr;
    size_t length = 0;
    (void)inst_midi_loops(bytes, size);
    if (inst_midi_write(bytes, size, true, &file, &length) != 0) {
        return nullptr;
    }
    uint8_t *back = calloc(size, 1);
    if (back == nullptr) {
        abort();
    }
    const bool same = inst_midi_read(file, length, size, back) == 0 && memcmp(back, bytes, size) == 0;
    free(back);
    free(file);
    return Fuzz_Promise(same, "an unchanged song reads back exactly");
}

static const char *read_midi(const uint8_t *bytes, size_t size) {
    static uint8_t song[SONG_ROOM];
    (void)inst_midi_read(bytes, size, sizeof song, song);
    uint8_t header[INST_SONG_HEADER_BYTES];
    (void)inst_song_json_read((const char *)bytes, size, header);
    return nullptr;
}

static const char *read_picture(const uint8_t *bytes, size_t size) {
    InstPng png;
    if (inst_png_read(bytes, size, &png) != 0) {
        return nullptr;
    }
    uint8_t *file = nullptr;
    size_t length = 0;
    const bool written = inst_png_write(&png, &file, &length) == 0;
    free(file);
    inst_png_free(&png);
    return Fuzz_Promise(written, "a picture that was read is written");
}

static const char *read_sounds(const uint8_t *bytes, size_t size) {
    InstAlWave waves[WAVES];
    InstAlSound sounds[WAVES];
    int32_t instruments = 0;
    (void)inst_al_waves(bytes, (int32_t)size, waves, WAVES);
    (void)inst_al_sounds(bytes, (int32_t)size, 0, 0, &instruments, sounds, WAVES);
    return nullptr;
}

static const char *read_world(const uint8_t *bytes, size_t size) {
    InstWorldAudit audit;
    size_t objects = 0;
    (void)inst_world_audit(bytes, size, &audit);
    if (inst_model_count(bytes, size, &objects) != 0) {
        return nullptr;
    }
    for (size_t i = 0; i < few(objects); i++) {
        uint8_t *model = nullptr;
        size_t length = 0;
        if (inst_model_build(bytes, size, i, &model, &length) == 0) {
            free(model);
        }
    }
    return nullptr;
}

static const char *convert_level(const uint8_t *bytes, size_t size) {
    const InstCartLayout *layout = inst_cart_level_layout();
    InstCartBuffer native = {0};
    bool holds = true;
    if (inst_cart_convert(layout, layout->root, bytes, size, &native, nullptr) == 0) {
        holds = inst_cart_verify(layout, layout->root, native.bytes, native.size, nullptr) == 0;
    }
    inst_cart_buffer_free(&native);
    return Fuzz_Promise(holds, "a converted level passes the check of native bytes");
}

static const char *convert_world(const uint8_t *bytes, size_t size) {
    InstCartWorld world = {0};
    (void)inst_cart_world_convert(bytes, size, &world);
    inst_cart_world_free(&world);
    return nullptr;
}

static const char *parse(const uint8_t *bytes, size_t size) {
    static const FuzzReader readers[] = {read_packed, read_sprite,  read_menu_text, read_messages, read_song,    read_midi,
                                         read_picture, read_sounds, read_world,     convert_level, convert_world};
    return Fuzz_Read(readers, sizeof readers / sizeof readers[0], bytes, size);
}

static const MoTechFuzzParser PARSER = {.parse = parse};
const MoTechFuzzTarget motech_fuzz_target = {.parser = &PARSER};
