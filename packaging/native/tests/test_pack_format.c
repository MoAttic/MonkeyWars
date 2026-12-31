/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst.h"
#include "../../../tests/test_check.h"
#include "../../../tests/test_text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SHA "5dfbae59e4a3860b740ccbb28f33aad624315e30bfca6d60abd62d12a89e0089"
#define SHA2 "0000000000000000000000000000000000000000000000000000000000000001"

/* A complete document with every member. */
#define HEAD "{\"format\": 1, \"game\": \"monkeywars\", \"dump\": {\"id\": \"us-rev1\", \"sha256\": \"" SHA "\"}"
#define FILE_ONE "{\"path\": \"rom.z64\", \"size\": 8388608, \"sha256\": \"" SHA "\"}"

static InstManifest m;

static void accepts(const char *json, const char *what) {
    Test_Check(inst_manifest_parse(json, &m) == 0 && m.format == INST_FORMAT, what);
}

static void refuses(const char *json, const char *what) {
    Test_Check(inst_manifest_parse(json, &m) == -1, what);
}

static void identity(void) {
    accepts(HEAD ", \"source_order\": \"v64\", \"extracted\": \"2026-12-19T13:05:00Z monkeywars 1.1.0 abc1234\", "
                 "\"files\": [" FILE_ONE "]}",
            "a document with every member parses");
    Test_Check(!strcmp(m.game, "monkeywars") && !strcmp(m.dump, "us-rev1") && !strcmp(m.dump_sha256, SHA) &&
                   !strcmp(m.source_order, "v64") && !strcmp(m.extracted, "2026-12-19T13:05:00Z monkeywars 1.1.0 abc1234") &&
                   m.file_count == 1 && !strcmp(m.files[0].path, "rom.z64") && m.files[0].size == 8388608 &&
                   !strcmp(m.files[0].sha256, SHA),
               "every member is read");
    accepts(HEAD "}", "the optional members may be absent");
    Test_Check(!m.source_order[0] && !m.extracted[0] && !m.file_count, "and stay empty");
    accepts(HEAD ", \"extracted\": \"x\", \"beside\": \"ragewars-us-rev1-recipe-1\"}",
            "a pack may name the one it stands beside");
    Test_Check(!strcmp(m.beside, "ragewars-us-rev1-recipe-1"), "and the name is read");
    char again[512];
    Test_Check(inst_manifest_format(&m, again, sizeof again) > 0 &&
                   strstr(again, "\"beside\": \"ragewars-us-rev1-recipe-1\""),
               "and written");
    refuses(HEAD ", \"beside\": \"\"}", "an empty name of it is refused");
    accepts("  {\n \"format\" :\t1 ,\r\n \"game\" : \"g\" , \"dump\" : { \"sha256\" : \"" SHA "\" , \"id\" : \"d\" } \n}\n  ",
            "white space is free and the dump members come in any order");
    accepts(HEAD ", \"files\": []}", "an empty file list parses");
    accepts(HEAD ", \"source_order\": \"z64\"}", "z64 is a source order");
    accepts(HEAD ", \"source_order\": \"n64\"}", "n64 is a source order");
    accepts(HEAD ", \"extracted\": \"say \\\"hi\\\" in a\\\\b\"}", "the two escapes are read");
    Test_Check(!strcmp(m.extracted, "say \"hi\" in a\\b"), "and decoded");
}

static void other_formats(void) {
    for (int other = 1; other <= INST_FORMAT + 3; ++other) {
        if (other == INST_FORMAT)
            continue;
        char json[128];
        snprintf(json, sizeof json, "{\"format\": %d, \"game\": \"monkeywars\", \"anything\": at all}", other);
        Test_Check(inst_manifest_parse(json, &m) == 0 && m.format == other && !m.game[0] && !m.file_count,
                   "another format is reported and nothing else is read");
    }
    Test_Check(inst_manifest_parse("{\"format\": 1000000}", &m) == 0 && m.format == 1000000, "the largest format");
    refuses("{\"format\": 1000001}", "a format above the largest is refused");
    refuses("{\"format\": 0}", "format 0 is refused");
    refuses("{\"format\": 02}", "a leading zero is refused");
    refuses("{\"format\": 1234567890123456789}", "a format of 19 digits is refused");
    refuses("{\"format\": -2}", "a negative format is refused");
    refuses("{\"format\": \"3\"}", "a text format is refused");
    refuses("{\"format\": }", "no format is refused");
}

static void shape(void) {
    refuses(NULL, "no text is refused");
    refuses("", "empty text is refused");
    refuses("[]", "an array is refused");
    refuses("{}", "an empty object is refused");
    refuses("{\"game\": \"g\", \"format\": 1}", "format must come first");
    refuses("{\"format\" 2}", "a member needs its colon");
    refuses("{format: 2}", "a name is quoted");
    refuses("{\"format\": 1 \"game\": \"g\"}", "members need commas");
    refuses(HEAD ",}", "a trailing comma is refused");
    refuses(HEAD "} x", "text after the document is refused");
    refuses(HEAD, "an unclosed document is refused");
    refuses("{\"format\": 1, \"mystery\": 1}", "an unknown member is refused");
    refuses("{\"format\": 1, \"a-name-longer-than-fifteen\": 1}", "a long name is refused");
    refuses("{\"format\": 1, \"game\": \"g\"}", "a document with no dump is refused");
    refuses("{\"format\": 1, \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a document with no game is refused");
}

static void members(void) {
    refuses(HEAD ", \"game\": \"again\"}", "a game twice is refused");
    refuses("{\"format\": 1, \"game\": \"\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "an empty game is refused");
    refuses("{\"format\": 1, \"game\": \"a b\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a game with a space is refused");
    refuses("{\"format\": 1, \"game\": \"a\\\"b\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a game with a quote is refused");
    refuses("{\"format\": 1, \"game\": 7, \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a game that is no text is refused");
    char long_game[256];
    memset(long_game, 'a', 64);
    long_game[64] = 0;
    char json[512];
    snprintf(json, sizeof json, "{\"format\": 1, \"game\": \"%s\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", long_game);
    refuses(json, "a game of 64 bytes is refused");
    long_game[63] = 0;
    snprintf(json, sizeof json, "{\"format\": 1, \"game\": \"%s\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", long_game);
    accepts(json, "a game of 63 bytes is read");
    refuses(HEAD ", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a dump twice is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": 5}", "a dump that is no object is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"sha256\": \"" SHA "\"}}", "a dump with no id is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"id\": \"d\"}}", "a dump with no digest is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"id\": \"e\", \"sha256\": \"" SHA "\"}}", "an id twice is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\", \"sha256\": \"" SHA "\"}}", "a digest twice is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\", \"x\": 1}}", "an unknown dump member is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"id\": \"d e\", \"sha256\": \"" SHA "\"}}", "an id with a space is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"abc\"}}", "a short digest is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"" "A000000000000000000000000000000000000000000000000000000000000000" "\"}}",
            "a digest in capitals is refused");
    refuses("{\"format\": 1, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"", "an unclosed dump is refused");
    refuses(HEAD ", \"source_order\": \"x64\"}", "an unknown source order is refused");
    refuses(HEAD ", \"source_order\": 1}", "a source order that is no text is refused");
    refuses(HEAD ", \"source_order\": \"z64\", \"source_order\": \"z64\"}", "a source order twice is refused");
    refuses(HEAD ", \"extracted\": \"a\", \"extracted\": \"b\"}", "an extracted note twice is refused");
    refuses(HEAD ", \"extracted\": \"bad \\n escape\"}", "an escape other than the two is refused");
    refuses(HEAD ", \"extracted\": \"bad \\", "an escape at the end is refused");
    refuses(HEAD ", \"extracted\": \"tab\there\"}", "a control byte is refused");
    refuses(HEAD ", \"extracted\": \"unterminated", "an unterminated text is refused");
    char note[300];
    memset(note, 'n', 255);
    note[255] = 0;
    snprintf(json, sizeof json, HEAD ", \"extracted\": \"%s\"}", note);
    accepts(json, "an extracted note of 255 bytes is read");
    note[255] = 'n';
    note[256] = 0;
    snprintf(json, sizeof json, HEAD ", \"extracted\": \"%s\"}", note);
    refuses(json, "an extracted note of 256 bytes is refused");
}

static void file_list(void) {
    refuses(HEAD ", \"files\": 3}", "files that are no array are refused");
    refuses(HEAD ", \"files\": [" FILE_ONE "], \"files\": []}", "files twice is refused");
    refuses(HEAD ", \"files\": [" FILE_ONE " " FILE_ONE "]}", "entries need commas");
    refuses(HEAD ", \"files\": [" FILE_ONE ",]}", "a trailing comma in the list is refused");
    refuses(HEAD ", \"files\": [" FILE_ONE, "an unclosed list is refused");
    refuses(HEAD ", \"files\": [3]}", "an entry that is no object is refused");
    refuses(HEAD ", \"files\": [{\"size\": 1, \"sha256\": \"" SHA "\"}]}", "an entry with no path is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"sha256\": \"" SHA "\"}]}", "an entry with no size is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1}]}", "an entry with no digest is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"path\": \"b\", \"size\": 1, \"sha256\": \"" SHA "\"}]}", "a path twice is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1, \"size\": 1, \"sha256\": \"" SHA "\"}]}", "a size twice is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1, \"sha256\": \"" SHA "\", \"sha256\": \"" SHA "\"}]}", "a digest twice is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1, \"sha256\": \"" SHA "\", \"x\": 0}]}", "an unknown entry member is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"../x\", \"size\": 1, \"sha256\": \"" SHA "\"}]}", "a path out of the pack is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"/etc/x\", \"size\": 1, \"sha256\": \"" SHA "\"}]}", "an absolute path is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"size\": \"1\", \"sha256\": \"" SHA "\"}]}", "a text size is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1, \"sha256\": \"zz\"}]}", "a bad digest is refused");
    refuses(HEAD ", \"files\": [{\"path\": \"a\", \"size\": 1, \"sha256\": \"" SHA "\"}"
                 ", {\"path\": \"a\", \"size\": 2, \"sha256\": \"" SHA2 "\"}]}",
            "two entries with one path are refused");
    accepts(HEAD ", \"files\": [{\"path\": \"audio/tables.bin\", \"size\": 0, \"sha256\": \"" SHA "\"}]}", "a path in a folder is read");
    /* INST_MAX_FILES entries fit, one more does not */
    char json[2048], entry[160];
    size_t at = (size_t)snprintf(json, sizeof json, "%s", HEAD ", \"files\": [");
    for (int i = 0; i < INST_MAX_FILES + 1; ++i) {
        snprintf(entry, sizeof entry, "%s{\"path\": \"f%d\", \"size\": %d, \"sha256\": \"" SHA "\"}", i ? ", " : "", i, i);
        at += (size_t)snprintf(json + at, sizeof json - at, "%s", entry);
        if (i == INST_MAX_FILES - 1) {
            char closed[2048];
            Test_Check(at + 3 <= sizeof closed, "room for the closing");
            memcpy(closed, json, at);
            memcpy(closed + at, "]}", 3);
            accepts(closed, "the most entries are read");
            Test_Check(m.file_count == INST_MAX_FILES, "all of them");
        }
    }
    Test_Check(at + 3 <= sizeof json, "room for the closing");
    memcpy(json + at, "]}", 3);
    refuses(json, "one entry more than the most is refused");
}

static void writer(void) {
    InstManifest full = {.format = INST_FORMAT, .file_count = 2};
    strcpy(full.game, "monkeywars");
    strcpy(full.dump, "us-rev1");
    strcpy(full.dump_sha256, SHA);
    strcpy(full.source_order, "v64");
    strcpy(full.extracted, "say \"hi\" in a\\b");
    strcpy(full.files[0].path, "rom.z64");
    full.files[0].size = 8388608;
    strcpy(full.files[0].sha256, SHA);
    strcpy(full.files[1].path, "audio/tables.bin");
    full.files[1].size = 0;
    strcpy(full.files[1].sha256, SHA2);
    char text[2048], again[2048];
    size_t length = inst_manifest_format(&full, text, sizeof text);
    Test_Check(length > 0 && length == strlen(text), "a full document is written");
    Test_Check(inst_manifest_parse(text, &m) == 0 && m.file_count == 2 && m.files[1].size == 0 &&
                   !strcmp(m.extracted, full.extracted) && !strcmp(m.files[1].path, "audio/tables.bin"),
               "back to the same members");
    Test_Check(inst_manifest_format(&m, again, sizeof again) == length && !strcmp(again, text), "and writes the same bytes");
    /* every capacity too small is refused, at each place the writer stops */
    for (size_t capacity = 0; capacity <= length; ++capacity)
        Test_Check(inst_manifest_format(&full, again, capacity) == 0, "a capacity that is too small writes nothing");
    Test_Check(inst_manifest_format(&full, again, length + 1) == length, "the exact capacity fits");

    InstManifest bare = {.format = INST_FORMAT};
    strcpy(bare.game, "g");
    strcpy(bare.dump, "d");
    strcpy(bare.dump_sha256, SHA);
    length = inst_manifest_format(&bare, text, sizeof text);
    Test_Check(length > 0 && !strstr(text, "source_order") && !strstr(text, "extracted") && strstr(text, "\"files\": []"),
               "the optional members are left out");
    Test_Check(inst_manifest_parse(text, &m) == 0 && !m.file_count, "and the document parses");
    for (size_t capacity = 0; capacity <= length; ++capacity)
        Test_Check(inst_manifest_format(&bare, again, capacity) == 0, "a small capacity refuses a bare document");
}

static void paths(void) {
    Test_Check(inst_safe_path("archives/a.z64") && inst_safe_path("a") && inst_safe_path("a/b/c"), "plain paths");
    Test_Check(!inst_safe_path(NULL) && !inst_safe_path("") && !inst_safe_path("/a") && !inst_safe_path("a\\b") &&
                   !inst_safe_path("a/../b") && !inst_safe_path("..") && !inst_safe_path("a//b") && !inst_safe_path("./a") &&
                   !inst_safe_path("a/") && !inst_safe_path("."),
               "unsafe paths");
    char long_path[300];
    memset(long_path, 'a', 255);
    long_path[255] = 0;
    Test_Check(inst_safe_path(long_path), "a path of 255 bytes");
    long_path[255] = 'a';
    long_path[256] = 0;
    Test_Check(!inst_safe_path(long_path), "a path of 256 bytes");
}

static InstWorldDesc *make_world(size_t sprites) {
    InstWorldDesc *w = calloc(1, sizeof *w);
    Test_Check(w != NULL, "a descriptor");
    w->overlay = 0x800000;
    strcpy(w->pristine, SHA2);
    w->sprites = calloc(sprites, sizeof *w->sprites);
    Test_Check(w->sprites != NULL, "the entries");
    for (size_t i = 0; i < sprites; ++i) {
        InstWorldEntry *e = &w->sprites[i];
        *e = (InstWorldEntry){.index = (uint32_t)i, .start = (uint32_t)(900000 + 64 * i), .size = 48, .id = (uint32_t)(300 + i)};
        e->tags = malloc(5);
        Test_Check(e->tags != NULL, "a tag string");
        strcpy(e->tags, i % 2 ? "0110" : "1");
    }
    w->sprite_count = sprites;
    return w;
}

static void world(void) {
    /* more entries than a 64 KiB document holds: the reader and writer are heap based */
    InstManifest big = {.format = INST_FORMAT, .file_count = 1};
    strcpy(big.game, "monkeywars");
    strcpy(big.dump, "us-rev1");
    strcpy(big.dump_sha256, SHA);
    strcpy(big.files[0].path, "world");
    big.files[0].size = 4096;
    strcpy(big.files[0].sha256, SHA);
    big.world = make_world(1200);
    big.world->merges = calloc(1, sizeof *big.world->merges);
    Test_Check(big.world->merges != NULL, "the merges");
    big.world->merges[0].into = 5;
    big.world->merges[0].from = malloc(3 * sizeof(uint32_t));
    Test_Check(big.world->merges[0].from != NULL, "a merge");
    big.world->merges[0].from[0] = 6;
    big.world->merges[0].from[1] = 7;
    big.world->merges[0].from[2] = 8;
    big.world->merges[0].from_count = 3;
    big.world->merge_count = 1;
    big.world->remaps = calloc(1, sizeof *big.world->remaps);
    Test_Check(big.world->remaps != NULL, "a remap");
    big.world->remaps[0] = (InstWorldRemap){.texture = 6, .into = 5, .map = {0, 1, 2, 3}};
    big.world->remap_count = 1;
    size_t length = 0;
    char *text = inst_manifest_text(&big, &length);
    Test_Check(text && length > 65536 && length == strlen(text), "a world descriptor makes a document over 64 KiB");
    char small[1024];
    Test_Check(inst_manifest_format(&big, small, sizeof small) == 0, "a fixed buffer too small writes nothing");
    Test_Check(inst_manifest_parse(text, &m) == 0 && m.world && m.world->overlay == 0x800000 &&
                   m.world->sprite_count == 1200 && m.world->merge_count == 1 &&
                   m.world->remap_count == 1,
               "the document with the descriptor parses");
    Test_Check(m.world->sprites[1199].index == 1199 && m.world->sprites[1199].start == 900000 + 64 * 1199,
               "the sprite members are read");
    Test_Check(m.world->sprites[3].id == 303 && !strcmp(m.world->sprites[3].tags, "0110") &&
                   !strcmp(m.world->sprites[2].tags, "1") && m.world->merges[0].from_count == 3 &&
                   m.world->merges[0].from[2] == 8 && m.world->remaps[0].map[3] == 3 &&
                   !strcmp(m.world->pristine, SHA2),
               "the sprites, the merge and the remap are read");
    size_t again_length = 0;
    char *again = inst_manifest_text(&m, &again_length);
    Test_Check(again && again_length == length && !strcmp(again, text), "and written back to the same bytes");
    free(again);
    inst_manifest_release(&m);
    Test_Check(m.world == NULL, "release clears the descriptor");
    inst_world_desc_free(big.world);
    free(text);

    /* a descriptor is strict */
    char head[512];
    snprintf(head, sizeof head, "%s, \"files\": [%s], \"world\": {\"overlay\": 8388608, \"pristine\": \"%s\"", HEAD, FILE_ONE, SHA);
    char json[1024];
    snprintf(json, sizeof json, "%s}}", head);
    accepts(json, "a descriptor of no entries parses");
    inst_manifest_release(&m);
    snprintf(json, sizeof json, "%s, \"sprites\": [{\"index\": 4, \"start\": 10, \"size\": 8, \"id\": 5, \"tags\": \"0\"}, "
             "{\"index\": 4, \"start\": 30, \"size\": 8, \"id\": 6, \"tags\": \"0\"}]}}", head);
    refuses(json, "entries must ascend by index");
    snprintf(json, sizeof json, "%s, \"textures\": [{\"index\": 4, \"start\": 10, \"size\": 8, \"info\": [0,1,2,3,4,5,6,7], "
             "\"frames\": 1, \"palettes\": 0}]}}", head);
    refuses(json, "the world textures are no part of the descriptor");
    Test_Text(json, sizeof json, "%s, \"sprites\": [{\"index\": 4, \"start\": 4294967280, \"size\": 32, \"id\": 5, \"tags\": \"0\"}, "
             "{\"index\": 5, \"start\": 30, \"size\": 8, \"id\": 6, \"tags\": \"0\"}]}}", head);
    refuses(json, "an entry that ends past 32 bits does not wrap before the next one");
    snprintf(json, sizeof json, "%s, \"sprites\": [{\"index\": 1, \"start\": 10, \"size\": 8, \"id\": 5, \"tags\": \"012\"}]}}", head);
    refuses(json, "a tag is 0 or 1");
    snprintf(json, sizeof json, "%s, \"sprites\": [{\"index\": 1, \"start\": 10, \"size\": 8, \"id\": 70000, \"tags\": \"01\"}]}}", head);
    refuses(json, "a sprite id is 16 bits");
    snprintf(json, sizeof json, "%s, \"extra\": 1}}", head);
    refuses(json, "an unknown descriptor member is refused");
    snprintf(json, sizeof json, "%s}, \"world\": {}}", head);
    refuses(json, "a second descriptor is refused");
    snprintf(json, sizeof json, "%s, \"merges\": [{\"into\": 1, \"from\": []}]}}", head);
    refuses(json, "a merge needs something to merge");
    snprintf(json, sizeof json, "%s, \"remaps\": [{\"texture\": 1, \"into\": 2, \"map\": [1, 2, 3]}]}}", head);
    refuses(json, "a remap holds four numbers");
    snprintf(json, sizeof json, "%s}", HEAD ", \"world\": {\"pristine\": \"" SHA "\"}");
    refuses(json, "a descriptor needs its overlay");
}

/**
 * Runs the pack.json reader and writer checks.
 *
 * @return 0 when every check holds, the process exits at the first failure otherwise.
 */
int main(void)
{
    world();
    identity();
    other_formats();
    shape();
    members();
    file_list();
    writer();
    paths();
    return 0;
}
