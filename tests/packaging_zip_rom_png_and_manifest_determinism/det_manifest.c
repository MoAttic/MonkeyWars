/* SPDX-License-Identifier: GPL-3.0-or-later */
/* pack.json (inst.h): the same text for the same manifest, a lossless round trip and strict
 * refusals. */
#include "det.h"
#include "packaging/native/inst.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HEX "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define HEAD                                                                                       \
    "{\"format\": 2, \"game\": \"syn\", \"dump\": {\"id\": \"one\", \"sha256\": \"" HEX "\"}"
#define ITEM "{\"path\": \"a\", \"size\": 1, \"sha256\": \"" HEX "\"}"
#define WORLD ", \"world\": {\"overlay\": 1, \"pristine\": \"" HEX "\""
#define SPRITE(index, start)                                                                       \
    "{\"index\": " index ", \"start\": " start ", \"size\": 8, \"id\": 1, \"tags\": \"01\"}"

#define SET(field, text) CHECK(snprintf(field, sizeof(field), "%s", (text)) >= 0)

static InstManifest sample(bool world) {
    InstManifest m;
    memset(&m, det_fill(), sizeof m);
    m = (InstManifest){.format = INST_FORMAT, .file_count = 2};
    SET(m.game, "syn");
    SET(m.dump, "syn-one");
    SET(m.dump_sha256, HEX);
    SET(m.source_order, "v64");
    SET(m.extracted, "build \"7\" \\ test");
    SET(m.files[0].path, "boot");
    SET(m.files[1].path, "textures/ui/logo.png");
    m.files[0].size = 4096;
    m.files[1].size = 999999999999999999ull;
    SET(m.files[0].sha256, HEX);
    SET(m.files[1].sha256, HEX);
    if (!world)
        return m;
    InstWorldDesc *w = calloc(1, sizeof *w);
    CHECK(w != NULL);
    w->overlay = 0xffffffffu;
    SET(w->pristine, HEX);
    w->sprite_count = 2;
    w->sprites = calloc(w->sprite_count, sizeof *w->sprites);
    w->merge_count = 1;
    w->merges = calloc(w->merge_count, sizeof *w->merges);
    w->remap_count = 1;
    w->remaps = calloc(w->remap_count, sizeof *w->remaps);
    CHECK(w->sprites != NULL && w->merges != NULL && w->remaps != NULL);
    for (uint32_t i = 0; i < 2; ++i) {
        w->sprites[i] =
            (InstWorldEntry){.index = i * 3, .start = 64 * i, .size = 64, .id = 0xffff - i};
        w->sprites[i].tags = malloc(4);
        CHECK(w->sprites[i].tags != NULL);
        memcpy(w->sprites[i].tags, i ? "110" : "001", 4);
    }
    w->merges[0] = (InstWorldMerge){.into = 4, .from_count = 9};
    w->merges[0].from = calloc(9, sizeof *w->merges[0].from);
    CHECK(w->merges[0].from != NULL);
    for (uint32_t i = 0; i < 9; ++i)
        w->merges[0].from[i] = i + 5;
    w->remaps[0] = (InstWorldRemap){.texture = 7, .into = 4, .map = {0, 1, 2, 3}};
    m.world = w;
    return m;
}

static void expect_refused(const char *json) {
    InstManifest m;
    memset(&m, det_fill(), sizeof m);
    det_poison_stack();
    CHECK(inst_manifest_parse(json, &m) == -1);
    CHECK(m.world == NULL);
}

static void expect_accepted(const char *json) {
    InstManifest m;
    memset(&m, det_fill(), sizeof m);
    CHECK(inst_manifest_parse(json, &m) == 0);
    inst_manifest_release(&m);
}

static void round_trip(bool world) {
    InstManifest m = sample(world);
    size_t length = 0;
    det_poison_stack();
    char *text = inst_manifest_text(&m, &length);
    CHECK(text != NULL && length == strlen(text));
    det_note("manifest", text, length);

    char *exact = det_poisoned(length + 1);
    CHECK(inst_manifest_format(&m, exact, length + 1) == length && strcmp(exact, text) == 0);
    CHECK(inst_manifest_format(&m, exact, length) == 0);
    CHECK(inst_manifest_format(&m, exact, 1) == 0);
    CHECK(inst_manifest_format(&m, exact, 0) == 0);
    free(exact);

    InstManifest read;
    memset(&read, det_fill(), sizeof read);
    CHECK(inst_manifest_parse(text, &read) == 0);
    CHECK(read.format == INST_FORMAT && read.file_count == 2 &&
          strcmp(read.extracted, m.extracted) == 0);
    CHECK(read.files[1].size == m.files[1].size &&
          strcmp(read.files[1].path, m.files[1].path) == 0);
    CHECK((read.world != NULL) == world);
    size_t again_length = 0;
    char *again = inst_manifest_text(&read, &again_length);
    CHECK(again != NULL && again_length == length && memcmp(again, text, length) == 0);

    /* every prefix that loses the closing brace is refused and keeps nothing on the heap */
    for (size_t cut = 0; cut + 1 < length; ++cut) {
        char *part = det_poisoned(cut + 1);
        memcpy(part, text, cut);
        part[cut] = '\0';
        expect_refused(part);
        free(part);
    }
    free(again);
    free(text);
    inst_manifest_release(&read);
    inst_manifest_release(&m);
    CHECK(m.world == NULL);
}

static void refusals(void) {
    static const char *const bad[] = {
        "",
        "[]",
        "{\"game\": \"syn\"}",
        "{\"format\": 0}",
        "{\"format\": 02}",
        "{\"format\": 2}",
        HEAD "} x",
        HEAD ",}",
        HEAD ", \"game\": \"syn\"}",
        HEAD ", \"other\": 1}",
        HEAD ", \"source_order\": \"x64\"}",
        HEAD ", \"extracted\": \"a\\n\"}",
        HEAD ", \"extracted\": \"a\x01\"}",
        HEAD ", \"files\": [" ITEM "," ITEM "]}",
        HEAD ", \"files\": [{\"path\": \"../a\", \"size\": 1, \"sha256\": \"" HEX "\"}]}",
        HEAD ", \"files\": [{\"path\": \"a\", \"size\": -1, \"sha256\": \"" HEX "\"}]}",
        HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1234567890123456789, \"sha256\": \"" HEX
             "\"}]}",
        HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1, \"sha256\": \"ABC\"}]}",
        HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1}]}",
        HEAD WORLD ", \"sprites\": [" SPRITE("1", "0") "," SPRITE("1", "8") "]}}",
        HEAD WORLD ", \"sprites\": [" SPRITE("0", "0") "," SPRITE("1", "7") "]}}",
        HEAD WORLD ", \"sprites\": [{\"tags\": \"012\"}]}}",
        HEAD WORLD ", \"merges\": [{\"into\": 1, \"from\": []}]}}",
        HEAD WORLD ", \"remaps\": [{\"texture\": 1, \"into\": 2, \"map\": [1, 2, 3]}]}}",
        HEAD ", \"world\": {\"overlay\": 4294967296, \"pristine\": \"" HEX "\"}}",
        HEAD ", \"world\": {\"overlay\": 1}}",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        expect_refused(bad[i]);
    expect_refused(NULL);
    expect_accepted(HEAD "}");
    expect_accepted(HEAD ", \"files\": []}");
    expect_accepted(HEAD WORLD
                    ", \"sprites\": [" SPRITE("0", "0") "," SPRITE("1", "8") "], \"merges\": []}}");

    /* another format gives its number and nothing else */
    InstManifest m;
    memset(&m, det_fill(), sizeof m);
    CHECK(inst_manifest_parse("{\"format\": 99, \"anything\": ...", &m) == 0);
    CHECK(m.format == 99 && !m.game[0] && !m.file_count && !m.world);
}

static void paths(void) {
    static const char *const good[] = {"a", "a/b/c.png", "...", "a..b/.c"};
    static const char *const bad[] = {"", "/a", "a/", "a//b", ".", "a/./b", "..", "a/..", "a\\b"};
    for (size_t i = 0; i < sizeof good / sizeof good[0]; ++i)
        CHECK(inst_safe_path(good[i]));
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        CHECK(!inst_safe_path(bad[i]));
    CHECK(!inst_safe_path(NULL));
    char longest[257];
    memset(longest, 'a', sizeof longest - 1);
    longest[256] = '\0';
    CHECK(!inst_safe_path(longest));
    longest[255] = '\0';
    CHECK(inst_safe_path(longest));
}

void det_manifest_area(void) {
    round_trip(false);
    round_trip(true);
    refusals();
    paths();
}
