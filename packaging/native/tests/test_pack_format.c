/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst.h"
#include "../../../tests/test_check.h"
#include <stdio.h>
#include <string.h>

#define SHA "5dfbae59e4a3860b740ccbb28f33aad624315e30bfca6d60abd62d12a89e0089"
#define SHA2 "0000000000000000000000000000000000000000000000000000000000000001"

/* A complete document with every member. */
#define HEAD "{\"format\": 2, \"game\": \"monkeywars\", \"dump\": {\"id\": \"us-rev1\", \"sha256\": \"" SHA "\"}"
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
    accepts("  {\n \"format\" :\t2 ,\r\n \"game\" : \"g\" , \"dump\" : { \"sha256\" : \"" SHA "\" , \"id\" : \"d\" } \n}\n  ",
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
    refuses("{\"format\": \"2\"}", "a text format is refused");
    refuses("{\"format\": }", "no format is refused");
}

static void shape(void) {
    refuses(NULL, "no text is refused");
    refuses("", "empty text is refused");
    refuses("[]", "an array is refused");
    refuses("{}", "an empty object is refused");
    refuses("{\"game\": \"g\", \"format\": 2}", "format must come first");
    refuses("{\"format\" 2}", "a member needs its colon");
    refuses("{format: 2}", "a name is quoted");
    refuses("{\"format\": 2 \"game\": \"g\"}", "members need commas");
    refuses(HEAD ",}", "a trailing comma is refused");
    refuses(HEAD "} x", "text after the document is refused");
    refuses(HEAD, "an unclosed document is refused");
    refuses("{\"format\": 2, \"mystery\": 1}", "an unknown member is refused");
    refuses("{\"format\": 2, \"a-name-longer-than-fifteen\": 1}", "a long name is refused");
    refuses("{\"format\": 2, \"game\": \"g\"}", "a document with no dump is refused");
    refuses("{\"format\": 2, \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a document with no game is refused");
}

static void members(void) {
    refuses(HEAD ", \"game\": \"again\"}", "a game twice is refused");
    refuses("{\"format\": 2, \"game\": \"\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "an empty game is refused");
    refuses("{\"format\": 2, \"game\": \"a b\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a game with a space is refused");
    refuses("{\"format\": 2, \"game\": \"a\\\"b\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a game with a quote is refused");
    refuses("{\"format\": 2, \"game\": 7, \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a game that is no text is refused");
    char long_game[256];
    memset(long_game, 'a', 64);
    long_game[64] = 0;
    char json[512];
    snprintf(json, sizeof json, "{\"format\": 2, \"game\": \"%s\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", long_game);
    refuses(json, "a game of 64 bytes is refused");
    long_game[63] = 0;
    snprintf(json, sizeof json, "{\"format\": 2, \"game\": \"%s\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", long_game);
    accepts(json, "a game of 63 bytes is read");
    refuses(HEAD ", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"}}", "a dump twice is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": 5}", "a dump that is no object is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"sha256\": \"" SHA "\"}}", "a dump with no id is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"id\": \"d\"}}", "a dump with no digest is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"id\": \"e\", \"sha256\": \"" SHA "\"}}", "an id twice is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\", \"sha256\": \"" SHA "\"}}", "a digest twice is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\", \"x\": 1}}", "an unknown dump member is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"id\": \"d e\", \"sha256\": \"" SHA "\"}}", "an id with a space is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"abc\"}}", "a short digest is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"" "A000000000000000000000000000000000000000000000000000000000000000" "\"}}",
            "a digest in capitals is refused");
    refuses("{\"format\": 2, \"game\": \"g\", \"dump\": {\"id\": \"d\", \"sha256\": \"" SHA "\"", "an unclosed dump is refused");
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

/**
 * Runs the pack.json reader and writer checks.
 *
 * @return 0 when every check holds, the process exits at the first failure otherwise.
 */
int main(void)
{
    identity();
    other_formats();
    shape();
    members();
    file_list();
    writer();
    paths();
    return 0;
}
