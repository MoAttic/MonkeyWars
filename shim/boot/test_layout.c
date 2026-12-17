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
    {"us-rev1", 5812, "f4c2c473c503d2e1e20bc4982d599d1b5ed761c2496510bad46730f78f18def3", 63,
     "7a3432246ef54cb4668c8f5ef2cfdf06050ae8190ea6508e6bd91918b6706e4d", 1822,
     "62ed5f7c8374eb2c19a491221429b90d86c8413f9d5f8e2e4dc1f72dc476383a"},
    {"us", 4346, "d66e3ff6ca5a28e3a63e74305bd6f952ce3c6e913261f59060bb846e98601123", 66,
     "813cf9e59d8aff557031cb855c53dcf616368e62bd7a90a16324a051cd604959", 1044,
     "0fc44091e125f8df415949be3543b7c8ac13786380a77eae308cdb890e927147"},
    {"eu", 4321, "09b9b071e524230fbd2a38f3fd9222d612e2ffff2e5afb8146ea1f72f8e7fa8a", 65,
     "937290f1fa065c526f80548f1486de9bfaa89faa0ad3f026d5749e125495ebed", 1036,
     "38f9e53a60488b63ea414d5f9735f6d3bef7b08e8b496e79ab5e944402b240a4"},
    {"eu-x", 4321, "8ccc26ea7ba7e9190f6eac1203d098eb236b6bdd4a3daec2494b420298f0fe52", 64,
     "568908085fa9f11a354c445ade781d8b79789b33000634bd0b4222245aaae989", 1036,
     "53372ab9d829272cca883657e80a8ce4a7a56cfc8068a30d81e1fbd959a8e955"},
    {"de", 4278, "00093b2179dd55da8b62d76660eacacc03e55689de835ec0f0764223c354cc4d", 67,
     "f25f2d28637227849dc2b966988dd3b624efc4674150b1c2b8a3946af54e3107", 1026,
     "2f20ba4e9623e6841b39a0ec9cfcd6cd5dc44bd23c180e63f7d7841773ec2d8c"},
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
