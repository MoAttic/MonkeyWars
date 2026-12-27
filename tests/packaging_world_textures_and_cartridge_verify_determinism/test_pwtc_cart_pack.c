/* SPDX-License-Identifier: GPL-3.0-or-later */
/* inst_cart_verify on synthetic layouts and the shipped ones. */
#include "packaging/native/inst.h"
#include "packaging/native/inst_cart_convert.h"
#include "pwtc.h"
#include <errno.h>

/* ---- synthetic layout ---- */

enum {
    T_REC,     /* 4 2 2 */
    T_LEAF,    /* leaf of T_REC */
    T_DIR,     /* in place directory {T_LEAF} */
    T_PACKED,  /* stream of T_LEAF */
    T_REBUILT, /* directory {T_PACKED, raw} */
    T_REFREC,  /* r 4 */
    T_PAIR,    /* 2 2 */
    T_REFDIR,  /* directory {T_REFREC} */
    T_WORD,    /* 4 */
    T_HALF,    /* 2 */
    T_COUNTED,
    T_CHAIN,
    T_TAIL,
    T_WIDE, /* 2 4 */
    T_VARIANT,
    T_SLOTS,
    T_PLANEREC, /* 4 2 */
    T_PLANES,
    T_TAGGED,
    T_COUNT
};

static const InstCartRef refs[] = {{0, T_PAIR}};
static const InstCartCase variant_cases[] = {{1, T_PAIR}, {2, T_WIDE}};
static const InstCartCase slot_cases[] = {{1, T_WORD}, {2, T_PAIR}};
static const InstCartTypeId dir_sections[] = {T_LEAF};
static const InstCartTypeId rebuilt_sections[] = {T_PACKED, INST_CART_RAW};
static const InstCartTypeId ref_sections[] = {T_REFREC};

#define RECORD(w)                                                                                  \
    {                                                                                              \
        .name = "rec", .kind = INST_CART_RECORD, .record = {.widths = (w)}                         \
    }
static const InstCartType types[T_COUNT] = {
    [T_REC] = RECORD("4 2 2"),
    [T_LEAF] = {.name = "leaf", .kind = INST_CART_LEAF, .inner = T_REC},
    [T_DIR] = {.name = "dir", .kind = INST_CART_DIRECTORY, .directory = {dir_sections, 1}},
    [T_PACKED] = {.name = "packed", .kind = INST_CART_PACKED, .inner = T_LEAF},
    [T_REBUILT] = {.name = "rebuilt",
                   .kind = INST_CART_DIRECTORY,
                   .directory = {rebuilt_sections, 2}},
    [T_REFREC] = {.name = "refrec",
                  .kind = INST_CART_RECORD,
                  .record = {.widths = "r 4", .refs = refs, .ref_count = 1}},
    [T_PAIR] = RECORD("2 2"),
    [T_REFDIR] = {.name = "refdir", .kind = INST_CART_DIRECTORY, .directory = {ref_sections, 1}},
    [T_WORD] = RECORD("4"),
    [T_HALF] = RECORD("2"),
    [T_COUNTED] = {.name = "counted",
                   .kind = INST_CART_COUNTED,
                   .counted = {T_WORD, T_PAIR, {{{0, 4}}, 1, 1, 1}}},
    [T_CHAIN] = {.name = "chain",
                 .kind = INST_CART_CHAIN,
                 .chain = {T_PAIR, T_WORD, {{{0, 2}}, 1, 1, 1}, {{{0, 4}}, 1, 1, 1}}},
    [T_TAIL] = {.name = "tail", .kind = INST_CART_TAIL, .tail = {T_WORD, T_HALF}},
    [T_WIDE] = RECORD("2 4"),
    [T_VARIANT] = {.name = "variant",
                   .kind = INST_CART_VARIANT,
                   .select = {.offset = 0, .width = 2, .cases = variant_cases, .case_count = 2}},
    [T_SLOTS] =
        {.name = "slots",
         .kind = INST_CART_SLOTS,
         .slots = {2,
                   4,
                   T_PAIR,
                   {.offset = 8, .width = 2, .step = 2, .cases = slot_cases, .case_count = 2}}},
    [T_PLANEREC] = RECORD("4 2"),
    [T_PLANES] = {.name = "planes", .kind = INST_CART_PLANES, .inner = T_PLANEREC},
    [T_TAGGED] = {.name = "tagged",
                  .kind = INST_CART_DIRECTORY_TAGGED,
                  .select = {.offset = 0, .width = 2, .cases = variant_cases, .case_count = 2}},
};
static const InstCartLayout layout = {
    .name = "synthetic", .types = types, .type_count = T_COUNT, .root = T_DIR};

/* One scalar, written big endian for the cartridge and little endian for the native form. */
typedef struct {
    unsigned width;
    uint32_t value;
} Field;
#define B(v) {1, (v)}
#define H(v) {2, (v)}
#define W(v) {4, (v)}

static size_t emit(uint8_t *out, int big, const Field *fields, size_t count) {
    size_t at = 0;
    for (size_t i = 0; i < count; ++i)
        for (unsigned k = 0; k < fields[i].width; ++k)
            out[at++] = (uint8_t)(fields[i].value >> 8u * (big ? fields[i].width - 1 - k : k));
    return at;
}

/* Verify on an exact copy: the answer, the error text and the census go into the digest. */
static int verify(Digest *d, InstCartTypeId type, const uint8_t *bytes, size_t size) {
    uint8_t *copy = exact_copy(bytes, size);
    InstCartCensus census = {0};
    errno = 0;
    const int rc = inst_cart_verify(&layout, type, copy, size, &census);
    const int code = errno;
    free(copy);
    digest_value(d, rc);
    if (rc) {
        CHECK(code == EILSEQ || code == EINVAL || code == EOVERFLOW);
        CHECK(*inst_cart_error());
        digest_value(d, code);
        digest_bytes(d, inst_cart_error(), strlen(inst_cart_error()));
    }
    digest_bytes(d, &census, sizeof census);
    return rc;
}

static int convert(Digest *d, InstCartTypeId type, const uint8_t *bytes, size_t size,
                   InstCartBuffer *out) {
    uint8_t *copy = exact_copy(bytes, size);
    *out = (InstCartBuffer){0};
    InstCartCensus census = {0};
    errno = 0;
    const int rc = inst_cart_convert(&layout, type, copy, size, out, &census);
    const int code = errno;
    free(copy);
    digest_value(d, rc);
    if (rc) {
        CHECK(!out->bytes && !out->size);
        digest_value(d, code);
        digest_bytes(d, inst_cart_error(), strlen(inst_cart_error()));
    } else {
        digest_bytes(d, out->bytes, out->size);
        digest_bytes(d, &census, sizeof census);
    }
    return rc;
}

/* Every truncation and three damages of every byte: any answer, but no bad read and the same one
 * each time. */
static void sweep(Digest *d, InstCartTypeId type, const uint8_t *bytes, size_t size, int native) {
    static const uint8_t flips[] = {0x01, 0x80, 0xFF};
    uint8_t bad[256];
    InstCartBuffer out;
    CHECK(size <= sizeof bad);
    for (size_t n = 1; n < size; ++n) {
        if (native)
            verify(d, type, bytes, n);
        else if (!convert(d, type, bytes, n, &out))
            inst_cart_buffer_free(&out);
    }
    for (size_t i = 0; i < size; ++i)
        for (size_t f = 0; f < sizeof flips; ++f) {
            memcpy(bad, bytes, size);
            bad[i] ^= flips[f];
            if (native)
                verify(d, type, bad, size);
            else if (!convert(d, type, bad, size, &out))
                inst_cart_buffer_free(&out);
        }
}

/* The same fields both ways: converts to the little endian form, which verifies, then both are
 * swept. */
static void both_ways(Digest *d, InstCartTypeId type, const Field *fields, size_t count) {
    uint8_t cart[256], native[256];
    const size_t size = emit(cart, 1, fields, count);
    CHECK(emit(native, 0, fields, count) == size);
    InstCartBuffer out;
    CHECK(!convert(d, type, cart, size, &out));
    CHECK(out.size == size && !memcmp(out.bytes, native, size));
    inst_cart_buffer_free(&out);
    CHECK(!verify(d, type, native, size));
    sweep(d, type, cart, size, 0);
    sweep(d, type, native, size, 1);
}

#define BOTH(type, ...)                                                                            \
    do {                                                                                           \
        static const Field fields[] = {__VA_ARGS__};                                               \
        both_ways(d, type, fields, sizeof fields / sizeof *fields);                                \
    } while (0)
#define REFUSED(type, ...)                                                                         \
    do {                                                                                           \
        static const Field fields[] = {__VA_ARGS__};                                               \
        uint8_t native[256];                                                                       \
        const size_t size = emit(native, 0, fields, sizeof fields / sizeof *fields);               \
        CHECK(verify(d, type, native, size) == -1);                                                \
    } while (0)

static void kinds(Digest *d) {
    BOTH(T_DIR, W(1), W(12), W(36), W(8), W(2), W(0x01020304), H(5), H(6), W(7), H(8), H(9));
    BOTH(T_REFDIR, W(1), W(12), W(24), W(8), W(0x11223344), H(1), H(2));
    BOTH(T_REFDIR, W(1), W(12), W(20), W(0), W(5));
    BOTH(T_REFDIR, W(1), W(12), W(20), W(0xFFFFFFFF), W(5));
    BOTH(T_COUNTED, W(2), H(1), H(2), H(3), H(4));
    BOTH(T_CHAIN, H(2), H(9), W(2), B(1), B(2), W(0));
    BOTH(T_TAIL, W(3), H(1), H(2), H(3));
    BOTH(T_VARIANT, H(2), W(0x01020304));
    BOTH(T_SLOTS, W(0x01020304), H(3), H(4), H(1), H(2));
    BOTH(T_TAGGED, W(2), W(16), W(20), W(26), H(1), H(7), H(2), W(9));

    /* directory: too short, huge count, end past and before the extent, offsets into the head or
     * going back */
    REFUSED(T_DIR, W(0));
    REFUSED(T_DIR, W(0xFFFFFFFF), W(12), W(12));
    REFUSED(T_DIR, W(1), W(12), W(40), W(8), W(0));
    REFUSED(T_DIR, W(1), W(12), W(8), W(8), W(0));
    REFUSED(T_DIR, W(1), W(8), W(20), W(8), W(0));
    REFUSED(T_DIR, W(1), W(24), W(20), W(8), W(0));
    /* leaf: wrong stride, count past the section */
    REFUSED(T_DIR, W(1), W(12), W(28), W(4), W(2), W(0), W(0));
    REFUSED(T_DIR, W(1), W(12), W(20), W(8), W(0xFFFFFFFF));
    /* reference past its section */
    REFUSED(T_REFDIR, W(1), W(12), W(24), W(12), W(0), W(0));
    /* counts no array can hold */
    REFUSED(T_COUNTED, W(0xFFFFFFFF), W(0));
    REFUSED(T_CHAIN, H(0xFFFF), H(0), W(0));
    REFUSED(T_CHAIN, H(1), H(0), W(0xFFFFFFFF));
    REFUSED(T_VARIANT, H(3), W(0));
    REFUSED(T_SLOTS, W(0), W(0), H(1), H(0));
    REFUSED(T_TAGGED, W(1), W(12), W(14), H(9));
    REFUSED(T_TAGGED, W(1), W(12), W(13), B(1));

    /* plane leaf: the planes of each field are reversed */
    static const uint8_t cart[] = {0, 0, 0, 6, 0, 0, 0, 2, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    static const uint8_t native[] = {6, 0, 0, 0, 2, 0, 0, 0, 7, 8, 5, 6, 3, 4, 1, 2, 11, 12, 9, 10};
    InstCartBuffer out;
    CHECK(!convert(d, T_PLANES, cart, sizeof cart, &out));
    CHECK(out.size == sizeof native && !memcmp(out.bytes, native, sizeof native));
    inst_cart_buffer_free(&out);
    CHECK(!verify(d, T_PLANES, native, sizeof native));
    sweep(d, T_PLANES, cart, sizeof cart, 0);
    sweep(d, T_PLANES, native, sizeof native, 1);
}

static void rebuilt(Digest *d) {
    static const Field leaf_fields[] = {W(8), W(1), W(0x01020304), H(5), H(6)};
    uint8_t leaf[16], stream[64], cart[96];
    const size_t leaf_size = emit(leaf, 1, leaf_fields, 5);
    const size_t stream_size = build_rnc2(stream, leaf, leaf_size);
    const Part parts[2] = {{stream, stream_size}, {(const uint8_t *)"abc", 3}};
    const size_t size = build_pack(cart, parts, 2);
    /* native: aligned head, the unpacked leaf, the raw section padded to 8 */
    static const Field native_fields[] = {W(2), W(16), W(32),  W(40),  W(8),   W(1), W(0x01020304),
                                          H(5), H(6),  B('a'), B('b'), B('c'), W(0), B(0)};
    uint8_t native[64];
    const size_t native_size =
        emit(native, 0, native_fields, sizeof native_fields / sizeof *native_fields);
    CHECK(native_size == 40);
    InstCartBuffer out;
    CHECK(!convert(d, T_REBUILT, cart, size, &out));
    CHECK(out.size == native_size && !memcmp(out.bytes, native, native_size));
    CHECK(inst_cart_rnc_magic_count(cart, size) == 1 &&
          inst_cart_rnc_magic_count(out.bytes, out.size) == 0);
    CHECK(!verify(d, T_REBUILT, out.bytes, out.size));
    CHECK(inst_cart_section_count(out.bytes, out.size) == 2);
    const uint8_t *bytes;
    size_t length;
    CHECK(!inst_cart_section(out.bytes, out.size, 0, &bytes, &length) && length == 16);
    CHECK(!inst_cart_section(out.bytes, out.size, 1, &bytes, &length) && length == 8 &&
          !memcmp(bytes, "abc", 3));
    CHECK(inst_cart_section(out.bytes, out.size, 2, &bytes, &length) == -1);
    CHECK(inst_cart_section(out.bytes, out.size, UINT32_MAX, &bytes, &length) == -1);
    CHECK(inst_cart_section_count(out.bytes, 7) == 0 && inst_cart_section_count(NULL, 64) == 0);
    inst_cart_buffer_free(&out);
    sweep(d, T_REBUILT, cart, size, 0);
    sweep(d, T_REBUILT, native, native_size, 1);

    REFUSED(T_REBUILT, W(2), W(20), W(32), W(40), W(0), W(0), W(0), W(0), W(0),
            W(0));                                                         /* unaligned first */
    REFUSED(T_REBUILT, W(2), W(16), W(28), W(32), W(0), W(0), W(0), W(0)); /* unaligned section */
    REFUSED(T_REBUILT, W(2), W(16), W(16), W(20), W(0));                   /* unaligned end */
    REFUSED(T_REBUILT, W(2), W(16), W(16), W(16), W(0), W(0));             /* bytes past the end */
    REFUSED(T_REBUILT, W(0), W(16), W(0), W(0));                           /* empty, end not 8 */
    REFUSED(T_REBUILT, W(1), W(16), W(24), W(0), B('R'), B('N'), B('C'), B(2),
            W(0)); /* still packed */
    static const uint8_t empty[8] = {0, 0, 0, 0, 8, 0, 0, 0};
    CHECK(!verify(d, T_REBUILT, empty, 8));
    CHECK(inst_cart_section_count(empty, 8) == 0);

    /* a section that is no stream, and a stream whose checksum fails */
    static const Field raw_fields[] = {W(1), W(12), W(20), W(8), W(0)};
    uint8_t raw[32];
    CHECK(convert(d, T_REBUILT, raw, emit(raw, 1, raw_fields, 5), &out) == -1);
    cart[16 + 12] ^= 1u;
    CHECK(convert(d, T_REBUILT, cart, size, &out) == -1);
}

static void arguments_and_layouts(Digest *d) {
    static const uint8_t byte[8] = {0};
    CHECK(inst_cart_verify(NULL, 0, byte, 8, NULL) == -1 && errno == EINVAL);
    CHECK(inst_cart_verify(&layout, T_COUNT, byte, 8, NULL) == -1 && errno == EINVAL);
    CHECK(inst_cart_verify(&layout, T_DIR, NULL, 8, NULL) == -1 && errno == EINVAL);
    CHECK(inst_cart_verify(&layout, T_DIR, byte, 0, NULL) == -1 && errno == EINVAL);
    CHECK(inst_cart_type_size(&layout, T_REC) == 8 && inst_cart_type_size(&layout, T_SLOTS) == 12);
    CHECK(inst_cart_type_size(&layout, T_VARIANT) == 6 &&
          inst_cart_type_size(&layout, T_LEAF) == 0);
    CHECK(inst_cart_type_size(NULL, 0) == 0 && inst_cart_type_size(&layout, INST_CART_RAW) == 0);
    CHECK(!inst_cart_layout_check(&layout));

    InstCartType bad_types[T_COUNT];
    InstCartLayout bad = layout;
    bad.types = bad_types;
#define BAD(id, ...)                                                                               \
    do {                                                                                           \
        memcpy(bad_types, types, sizeof types);                                                    \
        bad_types[id] = (InstCartType)__VA_ARGS__;                                                 \
        CHECK(inst_cart_layout_check(&bad) == -1 && errno == EINVAL);                              \
        digest_bytes(d, inst_cart_error(), strlen(inst_cart_error()));                             \
        CHECK(inst_cart_verify(&bad, T_DIR, byte, 8, NULL) == -1);                                 \
    } while (0)
    BAD(T_REC, RECORD("3"));
    BAD(T_REC, RECORD(""));
    BAD(T_LEAF, {.name = "x", .kind = INST_CART_LEAF, .inner = T_COUNT});
    BAD(T_LEAF, {.name = "x", .kind = INST_CART_LEAF, .inner = T_LEAF});
    BAD(T_DIR, {.name = "x", .kind = INST_CART_DIRECTORY, .directory = {NULL, 1}});
    BAD(T_DIR, {.name = "x", .kind = INST_CART_DIRECTORY_EACH, .inner = T_DIR}); /* cycle */
    BAD(T_DIR, RECORD("r")); /* a reference with no target */
    BAD(T_COUNTED,
        {.name = "x", .kind = INST_CART_COUNTED, .counted = {T_WORD, T_PAIR, {{{0, 4}}, 1, 1, 0}}});
    BAD(T_COUNTED,
        {.name = "x", .kind = INST_CART_COUNTED, .counted = {T_WORD, T_PAIR, {{{2, 4}}, 1, 1, 1}}});
    bad = layout;
    bad.root = T_COUNT;
    CHECK(inst_cart_layout_check(&bad) == -1);

    for (uint32_t g = 0; g < INST_CART_ROOT_GROUPS; ++g) {
        const InstCartLayout *real = inst_cart_root_layout(g);
        CHECK(real && !inst_cart_layout_check(real));
    }
    CHECK(!inst_cart_root_layout(INST_CART_ROOT_GROUPS));
    CHECK(!inst_cart_layout_check(inst_cart_level_layout()));
    CHECK(inst_cart_level_section_type(INST_CART_LEVEL_SECTIONS) == INST_CART_RAW);
    /* a shipped layout: the scene model id table is a leaf of 16 bit ids, stored unpacked */
    const InstCartLayout *ids = inst_cart_root_layout(2);
    static const uint8_t table[14] = {2, 0, 0, 0, 3, 0, 0, 0, 1, 0, 2, 0, 3, 0};
    CHECK(!inst_cart_verify(ids, ids->root, table, sizeof table, NULL));
    CHECK(inst_cart_verify(ids, ids->root, table, sizeof table - 1, NULL) == -1);

    InstCartWorld world;
    uint8_t slice[112] = {0};
    put_be32(slice, INST_CART_ROOT_GROUPS);
    for (uint32_t g = 0; g <= INST_CART_ROOT_GROUPS; ++g)
        put_be32(slice + 4 + 4 * (size_t)g, 104);
    put_be32(slice + 4 + 4 * (size_t)INST_CART_ROOT_GROUPS, sizeof slice);
    CHECK(inst_cart_world_convert(slice, sizeof slice, &world) == -1 &&
          errno == EINVAL); /* group 0 is empty */
    inst_cart_world_free(&world);
    put_be32(slice + 8, sizeof slice + 1);
    CHECK(inst_cart_world_convert(slice, sizeof slice, &world) == -1 && errno == EILSEQ);
    CHECK(inst_cart_world_convert(slice, 103, &world) == -1 && errno == EILSEQ);
    CHECK(inst_cart_world_convert(NULL, sizeof slice, &world) == -1 && errno == EINVAL);
    CHECK(inst_cart_world_convert(slice, sizeof slice, NULL) == -1);
}

static void scenario(Digest *d) {
    arguments_and_layouts(d);
    kinds(d);
    rebuilt(d);
}

int main(void) {
    run_poisoned(scenario);
    return 0;
}
