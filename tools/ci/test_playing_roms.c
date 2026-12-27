/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridges the manifest supports are complete and listed once, and the README keeps its sections and names no
 * cartridge hash. */
#include "qcommon/com_json.h"
#include "test_check.h"

#include <ctype.h>
#include <string.h>

enum { HASH_DIGITS = 64, MIN_CARTRIDGES = 5, MAX_CARTRIDGES = 64 };

/** The whole file as a string, which the caller frees. */
static char *contents(const char *path, size_t *length) {
    char *text = malloc(COM_JSON_MAX_DOCUMENT_BYTES);
    Test_Check(text != nullptr, "the file buffer is there");
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, path);
    *length = fread(text, 1, COM_JSON_MAX_DOCUMENT_BYTES - 1, file);
    Test_Check(feof(file) && !ferror(file) && fclose(file) == 0, path);
    text[*length] = '\0';
    return text;
}

static const char *field(const Com_Json *dump, const char *name) {
    const char *value = Com_JsonGetString(Com_JsonMember(dump, name), nullptr);
    Test_Check(value != nullptr, "a supported cartridge has an id, a sha256 and a label");
    return value;
}

static bool hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }

static void check_manifest(const char *path) {
    size_t length = 0;
    char *text = contents(path, &length);
    Com_Json *manifest = Com_JsonParse(text, length);
    const Com_Json *dumps = Com_JsonMember(manifest, "dumps");
    Test_Check(Com_JsonIsArray(dumps), "the manifest lists its dumps");
    const char *ids[MAX_CARTRIDGES], *hashes[MAX_CARTRIDGES];
    size_t total = 0;
    for (size_t index = 0; index < Com_JsonSize(dumps); index++) {
        const Com_Json *dump = Com_JsonAt(dumps, index);
        const Com_Json *supported = Com_JsonMember(dump, "supported");
        Test_Check(Com_JsonIsBool(supported), "every dump says whether it is supported");
        if (!Com_JsonGetBool(supported))
            continue;
        Test_Check(total < MAX_CARTRIDGES, "the supported cartridges fit the list");
        ids[total] = field(dump, "id");
        hashes[total] = field(dump, "sha256");
        Test_Check(field(dump, "label")[0] != '\0', "a supported cartridge has a label");
        Test_Check(strlen(hashes[total]) == HASH_DIGITS, "a sha256 has 64 digits");
        for (const char *c = hashes[total]; *c != '\0'; c++)
            Test_Check(hex(*c), "a sha256 is lower case hex");
        for (size_t other = 0; other < total; other++)
            Test_Check(strcmp(ids[other], ids[total]) != 0 && strcmp(hashes[other], hashes[total]) != 0,
                       "no supported cartridge is listed twice");
        total++;
    }
    Test_Check(total >= MIN_CARTRIDGES, "at least five cartridges are supported");
    Com_JsonFree(manifest);
    free(text);
}

static bool word(char c) { return isalnum((unsigned char)c) || c == '_'; }

static void check_readme(const char *path) {
    static const char *const phrases[] = {"## Features", "## Install", "## License",
                                          "https://github.com/MoAttic/MonkeyWars/releases"};
    size_t length = 0;
    char *readme = contents(path, &length);
    for (size_t index = 0; index < sizeof phrases / sizeof phrases[0]; index++)
        Test_Check(strstr(readme, phrases[index]) != nullptr, phrases[index]);
    size_t run = 0;
    for (size_t index = 0; index < length; index++) {
        run = hex(readme[index]) ? run + 1 : 0;
        const bool bounded = run == HASH_DIGITS && (index < HASH_DIGITS || !word(readme[index - HASH_DIGITS])) &&
                             !word(readme[index + 1]);
        Test_Check(!bounded, "the README holds no raw SHA-256");
    }
    free(readme);
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "the paths of manifest.json and README.md are given");
    check_manifest(argv[1]);
    check_readme(argv[2]);
    return EXIT_SUCCESS;
}
