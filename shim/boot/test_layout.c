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
    {"us-rev1", 5806, "9298924f181084bdce31e6380decfa6e7aac7f5121c2a116b90883b37ff6c50b", 63,
     "7a3432246ef54cb4668c8f5ef2cfdf06050ae8190ea6508e6bd91918b6706e4d", 1821,
     "1434a5734ec4dbc10e4abc53ba47ca85fc7c17b9afbe1211eb71d1a9dd73a1cd"},
    {"us", 4340, "10fca3560cbc933f195a34a7724e7f04d284e9a4dd10e2abcbe8c7407b2a1d7b", 66,
     "813cf9e59d8aff557031cb855c53dcf616368e62bd7a90a16324a051cd604959", 1043,
     "43dccd7f05854f007cb6cd95bfa298a2a663af29bb8a3789ef99d3d30c21f110"},
    {"eu", 4315, "3e14da4f7d7c8dab54b526fe68699fc55da5e124ca7ebc81ca4e14ef75628331", 65,
     "937290f1fa065c526f80548f1486de9bfaa89faa0ad3f026d5749e125495ebed", 1035,
     "89296ccfa7a53f1c7b0e8eb1faa797d7bec430334d0ed9e5c69c57e82ce4756f"},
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
static void check_version(NativeJson *layout, const Version *v) {
    Series all = {0}, overlay = {0}, resident = {0};
    begin(&all);
    begin(&overlay);
    begin(&resident);
    NativeJson *sections = array(NativeJson_Member(layout, "versions"), v->name);
    for (size_t i = 0; i < NativeJson_Size(sections); i++) {
        NativeJson *section = NativeJson_At(sections, i), *units = array(section, "units");
        unsigned long vma = address(NativeJson_Member(section, "vma")),
                      lma = address(NativeJson_Member(section, "lma"));
        const char *name = str(NativeJson_Member(section, "section"));
        for (size_t j = 0; j < NativeJson_Size(units); j++) {
            NativeJson *pair = NativeJson_At(units, j);
            fprintf(all.stream, "%s[\"%s\", [\"%s\", %lu], %lu, \"%s\"]", all.count++ ? ", " : "",
                    str(NativeJson_At(pair, 0)), name, vma, lma, str(NativeJson_At(pair, 1)));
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
    NativeJson *layout = document(argv[1]), *keys = array(layout, "overlays");
    if (NativeJson_Size(keys) != 1 || !overlay_key(keys, ".ovl_frontendMenu", 0x80400000))
        fail("unexpected overlay", argv[1]);
    size_t count = sizeof versions / sizeof versions[0];
    if (NativeJson_Size(NativeJson_Member(layout, "versions")) != count)
        fail("unexpected version count", argv[1]);
    for (size_t i = 0; i < count; i++)
        check_version(layout, versions + i);
    NativeJson_Free(layout);
    return 0;
}
