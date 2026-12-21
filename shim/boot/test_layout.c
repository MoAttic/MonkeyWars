// SPDX-License-Identifier: GPL-3.0-or-later
// Compare the actual placement reader with the historical linker script digests.
// The three series retain the original JSON separators to keep all pins unchanged.
#define _POSIX_C_SOURCE 200809L
#include "image_layout.h"
#include "qcommon/com_sha256.h"

typedef struct {
    const char *name;
    size_t rows;
    const char *row_hash;
    size_t overlays;
    const char *overlay_hash;
    size_t residents;
    const char *resident_hash;
} Version;
static const Version versions[] = {
    {"us-rev1", 5804, "e150f47d680a68588bfa3e233c148f278e8dedc1342b82c2d5668b2be4346413", 63,
     "7a3432246ef54cb4668c8f5ef2cfdf06050ae8190ea6508e6bd91918b6706e4d", 1820,
     "7ca7c4bcd903d7241a5716b40ceac63e75c86dfd8d0d8d95cc7ec77c5eb8884c"},
    {"us", 4338, "798d376635afd0887af5f8950cd94e61eed789b0d6e04f365b661a3de9c020ba", 66,
     "813cf9e59d8aff557031cb855c53dcf616368e62bd7a90a16324a051cd604959", 1042,
     "7bb12d83da8f121080b83052b6d98aaff7a2bf46556e154ea23ac737337aef89"},
    {"eu", 4313, "b7c3110f097b63cc67c57f2e5df957309e73d8e9f1be8f4a02abb1f70fe279a2", 65,
     "937290f1fa065c526f80548f1486de9bfaa89faa0ad3f026d5749e125495ebed", 1034,
     "497b910239b972e184095b99f18ae2ddcf17078ca335bb1800e0b7609fd1f12a"},
    {"eu-x", 4315, "f5c5818934496d4d0fe67301321d9d0afd0f5c659a73af26a75bcb80b18b4e78", 64,
     "568908085fa9f11a354c445ade781d8b79789b33000634bd0b4222245aaae989", 1035,
     "a48910f0f36a347ec61e0257c7f5ee9d882c083a410062f12c2e1b573103844f"},
    {"de", 4272, "88b42ca2f5b9c374901713170e7f2a731971c1d8737cb2085f9aeb57f9cb4897", 67,
     "f25f2d28637227849dc2b966988dd3b624efc4674150b1c2b8a3946af54e3107", 1025,
     "e5b9bf4ae9184ec0daacd2fccd87b59ba482d53c35d4e23d8e67caced8a47e1f"},
};
typedef struct {
    FILE *stream;
    char *text;
    size_t bytes, count;
} Series;
static void begin(Series *s) {
    s->stream = open_memstream(&s->text, &s->bytes);
    if (!s->stream)
        fail("cannot open", "layout digest");
    fputc('[', s->stream);
}
static void check(Series *s, const char *version, size_t count, const char *expected) {
    fputc(']', s->stream);
    if (ferror(s->stream) || fclose(s->stream))
        fail("cannot write", "layout digest");
    char hash[65];
    Com_SHA256(s->text, s->bytes, hash);
    free(s->text);
    if (count != s->count || strcmp(expected, hash)) {
        fprintf(stderr, "%s: expected %zu rows (%s), got %zu (%s)\n", version, count, expected,
                s->count, hash);
        exit(1);
    }
}
static void check_version(Com_Json *layout, const Version *v) {
    Series all = {0}, overlay = {0}, resident = {0};
    begin(&all);
    begin(&overlay);
    begin(&resident);
    Com_Json *sections = array(Com_JsonMember(layout, "versions"), v->name);
    for (size_t i = 0; i < Com_JsonSize(sections); i++) {
        Com_Json *section = Com_JsonAt(sections, i), *units = array(section, "units");
        unsigned long vma = address(Com_JsonMember(section, "vma")),
                      lma = address(Com_JsonMember(section, "lma"));
        const char *name = str(Com_JsonMember(section, "section"));
        for (size_t j = 0; j < Com_JsonSize(units); j++) {
            Com_Json *pair = Com_JsonAt(units, j);
            fprintf(all.stream, "%s[\"%s\", [\"%s\", %lu], %lu, \"%s\"]", all.count++ ? ", " : "",
                    str(Com_JsonAt(pair, 0)), name, vma, lma, str(Com_JsonAt(pair, 1)));
        }
    }
    Placement *rows;
    size_t n = placements(layout, v->name, &rows);
    for (size_t i = 0; i < n; i++) {
        Placement row = rows[i];
        if (row.overlay)
            fprintf(overlay.stream, "%s[\"%s\", [%lu, %lu]]", overlay.count++ ? ", " : "", row.name,
                    row.vma, row.lma);
        if (row.resident)
            fprintf(resident.stream, "%s[\"%s\", [%lu, %lu]]", resident.count++ ? ", " : "",
                    row.name, row.resident_vma, row.resident_lma);
    }
    free(rows);
    check(&all, v->name, v->rows, v->row_hash);
    check(&overlay, v->name, v->overlays, v->overlay_hash);
    check(&resident, v->name, v->residents, v->resident_hash);
    printf("%s: %zu rows, %zu overlays, %zu residents\n", v->name, v->rows, v->overlays,
           v->residents);
}
int main(int argc, char **argv) {
    if (argc != 2)
        fail("expected", "layout.json");
    Com_Json *layout = document(argv[1]), *keys = array(layout, "overlays");
    if (Com_JsonSize(keys) != 1 || !overlay_key(keys, ".ovl_frontendMenu", 0x80400000))
        fail("unexpected overlay", argv[1]);
    size_t count = sizeof versions / sizeof versions[0];
    if (Com_JsonSize(Com_JsonMember(layout, "versions")) != count)
        fail("unexpected version count", argv[1]);
    for (size_t i = 0; i < count; i++)
        check_version(layout, versions + i);
    Com_JsonFree(layout);
    return 0;
}
