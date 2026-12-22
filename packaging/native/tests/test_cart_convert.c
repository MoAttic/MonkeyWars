/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridge converter of inst_cart_convert.h. Each kind of layout type is built small inside this file and proved
 * byte for byte: the cartridge bytes go in big endian, the native bytes come out little endian, and the verifier accepts
 * the output and refuses the input. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "packaging/native/inst_cart_convert.h"

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "export_support.h"
#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

/** A growing byte string the tests build inputs and expected outputs in. */
typedef struct {
    uint8_t b[1024];
    size_t n;
} Bytes;

static void put_raw(Bytes *x, const uint8_t *p, size_t n)
{
    Test_Check(x->n + n <= sizeof x->b, "the test buffer holds the bytes");
    memcpy(x->b + x->n, p, n);
    x->n += n;
}

#define RAW(x, ...)                                      \
    do {                                                 \
        const uint8_t bytes_[] = {__VA_ARGS__};          \
        put_raw((x), bytes_, sizeof bytes_);             \
    } while (0)

static void put_be(Bytes *x, uint32_t v)
{
    const uint8_t p[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
    put_raw(x, p, 4);
}

static void put_le(Bytes *x, uint32_t v)
{
    const uint8_t p[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    put_raw(x, p, 4);
}

static void put_zero(Bytes *x, size_t n)
{
    const uint8_t zero[64] = {0};
    Test_Check(n <= sizeof zero, "the zero run fits");
    put_raw(x, zero, n);
}

/** An RNC2 stream of the bytes, stored whole. */
static void put_stream(Bytes *x, const Bytes *plain)
{
    uint8_t stream[512];
    Test_Check(20 + 9 * plain->n / 8 + plain->n <= sizeof stream, "the stream fits");
    put_raw(x, stream, rnc_store(stream, plain->b, plain->n));
}

static void dump(const char *label, const uint8_t *p, size_t n)
{
    fprintf(stderr, "%s (%zu):", label, n);
    for (size_t i = 0; i < n; ++i) fprintf(stderr, " %02X", p[i]);
    fputc('\n', stderr);
}

/** Converts, requires the bytes of want, and requires the verifier to accept them and to refuse the input. */
static void expect_ok(const InstCartLayout *layout, InstCartTypeId type, const Bytes *in, const Bytes *want,
                      InstCartCensus *census, const char *what)
{
    InstCartBuffer out = {0};
    const int status = inst_cart_convert(layout, type, in->b, in->n, &out, census);
    if (status) fprintf(stderr, "%s: %s\n", what, inst_cart_error());
    Test_Check(!status, what);
    const bool same = out.size == want->n && !memcmp(out.bytes, want->b, want->n);
    if (!same) {
        dump("got ", out.bytes, out.size);
        dump("want", want->b, want->n);
    }
    Test_Check(same, what);
    if (inst_cart_verify(layout, type, out.bytes, out.size, nullptr)) fprintf(stderr, "%s: %s\n", what, inst_cart_error());
    Test_Check(!inst_cart_verify(layout, type, out.bytes, out.size, nullptr), "the verifier accepts the converted bytes");
    inst_cart_buffer_free(&out);
}

/** Converts and requires a refusal with the errno and a word of the message. */
static void expect_fail(const InstCartLayout *layout, InstCartTypeId type, const Bytes *in, int code, const char *word,
                        const char *what)
{
    InstCartBuffer out = {0};
    const int status = inst_cart_convert(layout, type, in->b, in->n, &out, nullptr);
    if (status != -1 || errno != code || (word && !strstr(inst_cart_error(), word)))
        fprintf(stderr, "%s: status %d errno %d text \"%s\"\n", what, status, errno, inst_cart_error());
    Test_Check(status == -1, what);
    Test_Check(errno == code, what);
    Test_Check(!word || strstr(inst_cart_error(), word), what);
    Test_Check(!out.bytes && !out.size, "a refused conversion leaves no bytes");
}

#define LAYOUT(name, types) \
    const InstCartLayout name = {"test", types, (uint16_t)(sizeof types / sizeof *types), 0}

static void test_record(void)
{
    static const InstCartType types[] = {{.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "1 2 4 8"}}};
    LAYOUT(layout, types);
    Bytes in = {0}, want = {0};
    InstCartCensus census = {0};
    RAW(&in, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F);
    RAW(&want, 0x01, 0x03, 0x02, 0x07, 0x06, 0x05, 0x04, 0x0F, 0x0E, 0x0D, 0x0C, 0x0B, 0x0A, 0x09, 0x08);
    Test_Check(!inst_cart_layout_check(&layout), "a record layout holds");
    Test_Check(inst_cart_type_size(&layout, 0) == 15, "the record is 15 bytes");
    expect_ok(&layout, 0, &in, &want, &census, "a record converts byte for byte");
    Test_Check(census.records == 1 && census.swapped_bytes == 14 && census.raw_bytes == 0, "the record census counts it");
    in.n = 14;
    expect_fail(&layout, 0, &in, EILSEQ, "does not fit", "a short record is refused");
}

static void test_variant(void)
{
    static const InstCartCase cases[] = {{1, 1}, {2, 2}};
    static const InstCartType types[] = {
        {.name = "Var", .kind = INST_CART_VARIANT, .select = {.offset = 0, .width = 2, .cases = cases, .case_count = 2}},
        {.name = "A", .kind = INST_CART_RECORD, .record = {.widths = "2 4"}},
        {.name = "B", .kind = INST_CART_RECORD, .record = {.widths = "2 2 2 2"}}};
    LAYOUT(layout, types);
    Bytes in = {0}, want = {0};
    Test_Check(inst_cart_type_size(&layout, 0) == 8, "a variant is as large as its largest case");
    RAW(&in, 0x00, 0x01, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF);
    RAW(&want, 0x01, 0x00, 0xDD, 0xCC, 0xBB, 0xAA, 0xEE, 0xFF);
    expect_ok(&layout, 0, &in, &want, nullptr, "the first case converts and keeps the bytes past it");
    in = (Bytes){0};
    want = (Bytes){0};
    RAW(&in, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04, 0x00, 0x05);
    RAW(&want, 0x02, 0x00, 0x03, 0x00, 0x04, 0x00, 0x05, 0x00);
    expect_ok(&layout, 0, &in, &want, nullptr, "the second case converts");
    in.b[1] = 3;
    expect_fail(&layout, 0, &in, EILSEQ, "unknown tag", "an unknown tag is refused");
}

static void test_slots(void)
{
    static const InstCartCase cases[] = {{1, 2}, {2, 3}, {0xFFFF, 4}};
    static const InstCartType types[] = {
        {.name = "Slots",
         .kind = INST_CART_SLOTS,
         .slots = {.count = 2, .stride = 4, .rest = 1, .select = {.offset = 8, .width = 2, .step = 2, .cases = cases, .case_count = 3}}},
        {.name = "Rest", .kind = INST_CART_RECORD, .record = {.widths = "2 2 2 2"}},
        {.name = "Word", .kind = INST_CART_RECORD, .record = {.widths = "4"}},
        {.name = "Halves", .kind = INST_CART_RECORD, .record = {.widths = "2 2"}},
        {.name = "None", .kind = INST_CART_RECORD, .record = {.widths = "1 1 1 1"}}};
    LAYOUT(layout, types);
    Bytes in = {0}, want = {0};
    Test_Check(inst_cart_type_size(&layout, 0) == 16, "slots are their values and the rest record");
    RAW(&in, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x00, 0x01, 0xFF, 0xFF, 0x99, 0xAA, 0xBB, 0xCC);
    RAW(&want, 0x44, 0x33, 0x22, 0x11, 0x55, 0x66, 0x77, 0x88, 0x01, 0x00, 0xFF, 0xFF, 0xAA, 0x99, 0xCC, 0xBB);
    expect_ok(&layout, 0, &in, &want, nullptr, "a word slot converts and the none slot stays byte identical");
    in.b[11] = 0x02;
    in.b[10] = 0x00;
    want = (Bytes){0};
    RAW(&want, 0x44, 0x33, 0x22, 0x11, 0x66, 0x55, 0x88, 0x77, 0x01, 0x00, 0x02, 0x00, 0xAA, 0x99, 0xCC, 0xBB);
    expect_ok(&layout, 0, &in, &want, nullptr, "a halves slot converts by its own tag");
    in.b[11] = 0x07;
    expect_fail(&layout, 0, &in, EILSEQ, "unknown tag", "a slot with an unknown tag is refused");
}

static void test_tail(void)
{
    static const InstCartType types[] = {{.name = "Tail", .kind = INST_CART_TAIL, .tail = {.head = 1, .element = 2}},
                                         {.name = "Head", .kind = INST_CART_RECORD, .record = {.widths = "4"}},
                                         {.name = "Elem", .kind = INST_CART_RECORD, .record = {.widths = "2 2"}}};
    LAYOUT(layout, types);
    Bytes in = {0}, want = {0};
    RAW(&in, 0, 0, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0xAA, 0xBB);
    RAW(&want, 1, 0, 0, 0, 2, 0, 3, 0, 4, 0, 5, 0, 0xAA, 0xBB);
    expect_ok(&layout, 0, &in, &want, nullptr, "a tail converts its elements and keeps the bytes past the last");
}

static void test_counted_and_chain(void)
{
    static const InstCartType counted[] = {
        {.name = "Counted",
         .kind = INST_CART_COUNTED,
         .counted = {.head = 1, .element = 2, .count = {.terms = {{4, 4}}, .term_count = 1, .multiply = 1, .divide = 1}}},
        {.name = "Head", .kind = INST_CART_RECORD, .record = {.widths = "4 4"}},
        {.name = "Elem", .kind = INST_CART_RECORD, .record = {.widths = "2"}}};
    LAYOUT(layout, counted);
    Bytes in = {0}, want = {0};
    RAW(&in, 0, 0, 0, 7, 0, 0, 0, 3, 0, 1, 0, 2, 0, 3, 0xFF);
    RAW(&want, 7, 0, 0, 0, 3, 0, 0, 0, 1, 0, 2, 0, 3, 0, 0xFF);
    expect_ok(&layout, 0, &in, &want, nullptr, "a counted array converts count elements");
    in.b[7] = 9;
    expect_fail(&layout, 0, &in, EILSEQ, "out of bounds", "a count past the extent is refused");

    static const InstCartType product[] = {
        {.name = "Product",
         .kind = INST_CART_COUNTED,
         .counted = {.head = 1, .element = 2, .count = {.terms = {{0, 2}, {2, 2}}, .term_count = 2, .multiply = 1, .divide = 2}}},
        {.name = "Head", .kind = INST_CART_RECORD, .record = {.widths = "2 2"}},
        {.name = "Elem", .kind = INST_CART_RECORD, .record = {.widths = "1"}}};
    LAYOUT(product_layout, product);
    in = (Bytes){0};
    want = (Bytes){0};
    RAW(&in, 0, 2, 0, 3, 0xAA, 0xBB, 0xCC);
    RAW(&want, 2, 0, 3, 0, 0xAA, 0xBB, 0xCC);
    expect_ok(&product_layout, 0, &in, &want, nullptr, "a count of 2 times 3 over 2 is 3 elements");

    static const InstCartType chain[] = {
        {.name = "Chain",
         .kind = INST_CART_CHAIN,
         .chain = {.head = 1,
                   .block = 2,
                   .count = {.terms = {{0, 2}}, .term_count = 1, .multiply = 1, .divide = 1},
                   .payload = {.terms = {{3, 1}}, .term_count = 1, .multiply = 1, .divide = 1}}},
        {.name = "Head", .kind = INST_CART_RECORD, .record = {.widths = "2 2"}},
        {.name = "Block", .kind = INST_CART_RECORD, .record = {.widths = "2 1 1"}}};
    LAYOUT(chain_layout, chain);
    in = (Bytes){0};
    want = (Bytes){0};
    RAW(&in, 0, 2, 0, 0, 1, 2, 3, 2, 0xAA, 0xBB, 3, 4, 5, 0);
    RAW(&want, 2, 0, 0, 0, 2, 1, 3, 2, 0xAA, 0xBB, 4, 3, 5, 0);
    expect_ok(&chain_layout, 0, &in, &want, nullptr, "a chain converts its blocks and keeps the payload bytes");
    in.b[7] = 9;
    expect_fail(&chain_layout, 0, &in, EILSEQ, "out of bounds", "a payload past the extent is refused");
}

static void test_leaf_and_planes(void)
{
    static const InstCartType leaf[] = {{.name = "Leaf", .kind = INST_CART_LEAF, .inner = 1},
                                        {.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "2 4"}}};
    LAYOUT(layout, leaf);
    Bytes in = {0}, want = {0};
    put_be(&in, 6);
    put_be(&in, 2);
    RAW(&in, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF);
    put_le(&want, 6);
    put_le(&want, 2);
    RAW(&want, 0x22, 0x11, 0x66, 0x55, 0x44, 0x33, 0x88, 0x77, 0xCC, 0xBB, 0xAA, 0x99, 0xDD, 0xEE, 0xFF);
    expect_ok(&layout, 0, &in, &want, nullptr, "a leaf converts its records and keeps the bytes past them");
    Test_Check(inst_cart_verify(&layout, 0, in.b, in.n, nullptr) == -1 && errno == EILSEQ, "the verifier refuses a big endian leaf");
    in.b[3] = 8;
    expect_fail(&layout, 0, &in, EILSEQ, "stride", "a stride that is not the record size is refused");
    in.b[3] = 6;
    in.b[7] = 5;
    expect_fail(&layout, 0, &in, EILSEQ, "out of bounds", "a leaf count past the extent is refused");
    in = (Bytes){0};
    want = (Bytes){0};
    put_be(&in, 0x77);
    put_be(&in, 0);
    put_le(&want, 0x77);
    put_le(&want, 0);
    expect_ok(&layout, 0, &in, &want, nullptr, "an empty leaf keeps any stride");

    static const InstCartType planes[] = {{.name = "Planes", .kind = INST_CART_PLANES, .inner = 1},
                                          {.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "2 4"}}};
    LAYOUT(plane_layout, planes);
    InstCartCensus census = {0};
    in = (Bytes){0};
    want = (Bytes){0};
    put_be(&in, 6);
    put_be(&in, 3);
    RAW(&in, 0x11, 0x12, 0x13, 0x21, 0x22, 0x23, 0x31, 0x32, 0x33, 0x41, 0x42, 0x43, 0x51, 0x52, 0x53, 0x61, 0x62, 0x63);
    put_le(&want, 6);
    put_le(&want, 3);
    RAW(&want, 0x21, 0x22, 0x23, 0x11, 0x12, 0x13, 0x61, 0x62, 0x63, 0x51, 0x52, 0x53, 0x41, 0x42, 0x43, 0x31, 0x32, 0x33);
    expect_ok(&plane_layout, 0, &in, &want, &census, "a plane leaf reverses the planes of each field");
    Test_Check(census.plane_leaves == 1 && census.swapped_bytes == 8, "the census counts the plane leaf and its head");
    in.b[3] = 5;
    expect_fail(&plane_layout, 0, &in, EILSEQ, "stride", "a plane stride that is not the record size is refused");
}

static void test_directories(void)
{
    static const InstCartType each[] = {{.name = "Each", .kind = INST_CART_DIRECTORY_EACH, .inner = 1},
                                        {.name = "Leaf", .kind = INST_CART_LEAF, .inner = 2},
                                        {.name = "Half", .kind = INST_CART_RECORD, .record = {.widths = "2"}}};
    LAYOUT(layout, each);
    Bytes in = {0}, want = {0};
    InstCartCensus census = {0};
    put_be(&in, 2);
    put_be(&in, 16);
    put_be(&in, 26);
    put_be(&in, 36);
    put_be(&in, 2);
    put_be(&in, 1);
    RAW(&in, 0xAA, 0xBB);
    put_be(&in, 2);
    put_be(&in, 1);
    RAW(&in, 0xCC, 0xDD);
    put_le(&want, 2);
    put_le(&want, 16);
    put_le(&want, 26);
    put_le(&want, 36);
    put_le(&want, 2);
    put_le(&want, 1);
    RAW(&want, 0xBB, 0xAA);
    put_le(&want, 2);
    put_le(&want, 1);
    RAW(&want, 0xDD, 0xCC);
    expect_ok(&layout, 0, &in, &want, &census, "a directory with no packed section keeps its offsets");
    Test_Check(census.directories == 1 && census.rebuilt == 0, "the census counts an in place directory");
    Test_Check(inst_cart_verify(&layout, 0, in.b, in.n, nullptr) == -1, "the verifier refuses a big endian directory");
    in.b[15] = 40;
    expect_fail(&layout, 0, &in, EILSEQ, "directory end", "an end past the extent is refused");
    in.b[15] = 36;
    in.b[11] = 12;
    expect_fail(&layout, 0, &in, EILSEQ, "starts at", "an offset that runs backwards is refused");

    static const InstCartCase cases[] = {{1, 1}, {2, 2}};
    static const InstCartType tagged[] = {
        {.name = "Tagged", .kind = INST_CART_DIRECTORY_TAGGED, .select = {.offset = 0, .width = 2, .cases = cases, .case_count = 2}},
        {.name = "A", .kind = INST_CART_RECORD, .record = {.widths = "2 4"}},
        {.name = "B", .kind = INST_CART_RECORD, .record = {.widths = "2 2 2"}}};
    LAYOUT(tagged_layout, tagged);
    in = (Bytes){0};
    want = (Bytes){0};
    put_be(&in, 2);
    put_be(&in, 16);
    put_be(&in, 22);
    put_be(&in, 28);
    RAW(&in, 0, 1, 0xAA, 0xBB, 0xCC, 0xDD, 0, 2, 0x11, 0x22, 0x33, 0x44);
    put_le(&want, 2);
    put_le(&want, 16);
    put_le(&want, 22);
    put_le(&want, 28);
    RAW(&want, 1, 0, 0xDD, 0xCC, 0xBB, 0xAA, 2, 0, 0x22, 0x11, 0x44, 0x33);
    expect_ok(&tagged_layout, 0, &in, &want, nullptr, "a tagged directory picks each section's record by its tag");
    in.b[23] = 9;
    expect_fail(&tagged_layout, 0, &in, EILSEQ, "unknown tag", "a section tag with no case is refused");
}

static void test_references(void)
{
    static const InstCartRef ref_word[] = {{0, 1}};
    static const InstCartTypeId sections[] = {2, 4};
    static const InstCartType types[] = {
        {.name = "Dir", .kind = INST_CART_DIRECTORY, .directory = {.sections = sections, .count = 2}},
        {.name = "Word", .kind = INST_CART_RECORD, .record = {.widths = "4"}},
        {.name = "WordLeaf", .kind = INST_CART_LEAF, .inner = 1},
        {.name = "RefRec", .kind = INST_CART_RECORD, .record = {.widths = "r 2", .refs = ref_word, .ref_count = 1}},
        {.name = "RefLeaf", .kind = INST_CART_LEAF, .inner = 3}};
    LAYOUT(layout, types);
    Bytes in = {0}, want = {0};
    InstCartCensus census = {0};
    put_be(&in, 2);
    put_be(&in, 16);
    put_be(&in, 32);
    put_be(&in, 46);
    put_be(&in, 4);
    put_be(&in, 2);
    RAW(&in, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88);
    put_be(&in, 6);
    put_be(&in, 1);
    put_be(&in, 8);
    RAW(&in, 0xAA, 0xBB);
    put_le(&want, 2);
    put_le(&want, 16);
    put_le(&want, 32);
    put_le(&want, 46);
    put_le(&want, 4);
    put_le(&want, 2);
    RAW(&want, 0x44, 0x33, 0x22, 0x11, 0x88, 0x77, 0x66, 0x55);
    put_le(&want, 6);
    put_le(&want, 1);
    put_le(&want, 8);
    RAW(&want, 0xBB, 0xAA);
    expect_ok(&layout, 0, &in, &want, &census, "a reference is a word and its target is typed once");
    Test_Check(census.references == 1, "the census counts the followed reference");
    in.b[43] = 0x20;
    expect_fail(&layout, 0, &in, EILSEQ, "past its section", "a reference past its section is refused");
    in.b[40] = in.b[41] = in.b[42] = in.b[43] = 0xFF;
    want.b[40] = want.b[41] = want.b[42] = want.b[43] = 0xFF;
    census = (InstCartCensus){0};
    expect_ok(&layout, 0, &in, &want, &census, "a null reference is not followed");
    Test_Check(census.references == 0, "the census counts no reference");

    /* a half word that lands in the middle of a typed word is a width conflict unless both read the same either way */
    static const InstCartRef ref_half[] = {{0, 1}};
    static const InstCartType clash[] = {
        {.name = "Dir", .kind = INST_CART_DIRECTORY, .directory = {.sections = sections, .count = 2}},
        {.name = "Half", .kind = INST_CART_RECORD, .record = {.widths = "2"}},
        {.name = "WordLeaf", .kind = INST_CART_LEAF, .inner = 5},
        {.name = "RefRec", .kind = INST_CART_RECORD, .record = {.widths = "r 2", .refs = ref_half, .ref_count = 1}},
        {.name = "RefLeaf", .kind = INST_CART_LEAF, .inner = 3},
        {.name = "Word", .kind = INST_CART_RECORD, .record = {.widths = "4"}}};
    LAYOUT(clash_layout, clash);
    in.b[40] = in.b[41] = in.b[42] = 0;
    in.b[43] = 10;
    expect_fail(&clash_layout, 0, &in, EILSEQ, "two different scalar widths", "overlapping scalars of different widths are refused");
    memset(in.b + 24, 0x11, 4);
    memset(in.b + 28, 0x22, 4);
    want = (Bytes){0};
    put_le(&want, 2);
    put_le(&want, 16);
    put_le(&want, 32);
    put_le(&want, 46);
    put_le(&want, 4);
    put_le(&want, 2);
    RAW(&want, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22);
    put_le(&want, 6);
    put_le(&want, 1);
    put_le(&want, 10);
    RAW(&want, 0xBB, 0xAA);
    expect_ok(&clash_layout, 0, &in, &want, nullptr, "overlapping scalars that read the same either way are allowed");
}

static void test_packed(void)
{
    static const InstCartType packed[] = {{.name = "Packed", .kind = INST_CART_PACKED, .inner = 1},
                                          {.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "4 2"}}};
    LAYOUT(layout, packed);
    Bytes plain = {0}, in = {0}, want = {0};
    InstCartCensus census = {0};
    RAW(&plain, 1, 2, 3, 4, 5, 6);
    put_stream(&in, &plain);
    RAW(&want, 4, 3, 2, 1, 6, 5);
    expect_ok(&layout, 0, &in, &want, &census, "a packed node stores its inner type unpacked");
    Test_Check(census.streams == 1, "the census counts the stream");
    Test_Check(inst_cart_rnc_magic_count(in.b, in.n) == 1, "the stream has one RNC magic");
    Test_Check(inst_cart_verify(&layout, 0, in.b, in.n, nullptr) == -1 && errno == EILSEQ, "the verifier refuses a stream that is left");

    const size_t stream_end = in.n;
    put_zero(&in, 7);
    expect_ok(&layout, 0, &in, &want, nullptr, "up to 7 zero bytes may follow a stream");
    put_zero(&in, 1);
    expect_fail(&layout, 0, &in, EILSEQ, "follow the RNC stream", "8 bytes after a stream are refused");
    in.n = stream_end;
    put_raw(&in, (const uint8_t[]){0, 0, 9}, 3);
    expect_fail(&layout, 0, &in, EILSEQ, "nonzero", "a nonzero byte after a stream is refused");

    in.n = stream_end;
    in.b[19] ^= 0x40;
    expect_fail(&layout, 0, &in, EILSEQ, "damaged", "a bad packed checksum is refused");
    in.b[19] ^= 0x40;
    in.b[12] ^= 0x01;
    expect_fail(&layout, 0, &in, EILSEQ, "damaged", "a bad unpacked checksum is refused");
    in.b[12] ^= 0x01;
    in.b[7] += 1;
    expect_fail(&layout, 0, &in, EILSEQ, "damaged", "a stream that unpacks to a different size is refused");

    Bytes junk = {0};
    RAW(&junk, 'H', 'E', 'L', 'L', 'O', ' ', 'W', 'O', 'R', 'L', 'D', ' ', 'N', 'O', 'T', ' ', 'R', 'N', 'C', '!');
    expect_fail(&layout, 0, &junk, EILSEQ, "not an RNC1 or RNC2", "bytes that are no stream are refused");
}

static void test_rebuilt_directory(void)
{
    static const InstCartTypeId sections[] = {1, 3, INST_CART_RAW};
    static const InstCartType types[] = {
        {.name = "Dir", .kind = INST_CART_DIRECTORY, .directory = {.sections = sections, .count = 3}},
        {.name = "Packed", .kind = INST_CART_PACKED, .inner = 2},
        {.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "4 2"}},
        {.name = "Leaf", .kind = INST_CART_LEAF, .inner = 4},
        {.name = "Half", .kind = INST_CART_RECORD, .record = {.widths = "2"}}};
    LAYOUT(layout, types);
    Bytes plain = {0}, stream = {0}, leaf = {0}, in = {0}, want = {0};
    InstCartCensus census = {0};
    RAW(&plain, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66);
    put_stream(&stream, &plain);
    put_be(&leaf, 2);
    put_be(&leaf, 2);
    RAW(&leaf, 0xAB, 0xCD, 0xEF, 0x01);
    const uint8_t tail[3] = {0x10, 0x20, 0x30};
    const uint8_t *parts[3] = {stream.b, leaf.b, tail};
    const size_t sizes[3] = {stream.n, leaf.n, sizeof tail};
    in.n = pack_build(in.b, parts, sizes, 3);

    put_le(&want, 3);
    put_le(&want, 24);
    put_le(&want, 32);
    put_le(&want, 48);
    put_le(&want, 56);
    put_zero(&want, 4);
    RAW(&want, 0x44, 0x33, 0x22, 0x11, 0x66, 0x55, 0, 0);
    put_le(&want, 2);
    put_le(&want, 2);
    RAW(&want, 0xCD, 0xAB, 0x01, 0xEF);
    put_zero(&want, 4);
    RAW(&want, 0x10, 0x20, 0x30, 0, 0, 0, 0, 0);
    expect_ok(&layout, 0, &in, &want, &census, "a directory that reaches a packed node is rebuilt aligned to 8");
    Test_Check(census.rebuilt == 1 && census.streams == 1 && census.padding_bytes == 15, "the census counts the rebuild and its padding");
    Test_Check(want.n == 56 && inst_cart_section_count(want.b, want.n) == 3, "the native directory has 3 sections");
    const uint8_t *bytes;
    size_t length;
    Test_Check(!inst_cart_section(want.b, want.n, 1, &bytes, &length) && bytes == want.b + 32 && length == 16, "section 1 spans its padding");
    Test_Check(inst_cart_section(want.b, want.n, 3, &bytes, &length) == -1 && errno == EILSEQ, "a section past the count is refused");
    Test_Check(inst_cart_section_count(in.b, in.n) == 0, "a big endian directory is no native directory");
    Test_Check(inst_cart_verify(&layout, 0, in.b, in.n, nullptr) == -1, "the verifier refuses the cartridge directory");
    want.b[8] = 33;
    Test_Check(inst_cart_verify(&layout, 0, want.b, want.n, nullptr) == -1, "the verifier refuses an offset that is not 8 byte aligned");
    want.b[8] = 32;
    Test_Check(inst_cart_verify(&layout, 0, want.b, want.n - 8, nullptr) == -1, "the verifier refuses an end that is not the extent");

    /* a zero length section stays zero length */
    static const InstCartTypeId two[] = {1, INST_CART_RAW};
    static const InstCartType small[] = {
        {.name = "Dir", .kind = INST_CART_DIRECTORY, .directory = {.sections = two, .count = 2}},
        {.name = "Packed", .kind = INST_CART_PACKED, .inner = 2},
        {.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "4 2"}}};
    LAYOUT(small_layout, small);
    in = (Bytes){0};
    want = (Bytes){0};
    const uint8_t *parts2[2] = {tail, tail};
    const size_t sizes2[2] = {0, 3};
    in.n = pack_build(in.b, parts2, sizes2, 2);
    put_le(&want, 2);
    put_le(&want, 16);
    put_le(&want, 16);
    put_le(&want, 24);
    RAW(&want, 0x10, 0x20, 0x30, 0, 0, 0, 0, 0);
    expect_ok(&small_layout, 0, &in, &want, nullptr, "an empty section stays empty and the next one follows at the aligned head");

    in = (Bytes){0};
    in.n = pack_build(in.b, parts, sizes, 3);
    in.b[in.n++] = 7;
    expect_fail(&layout, 0, &in, EILSEQ, "nonzero", "a nonzero byte after a directory end is refused");
}

static void test_layout_check(void)
{
    static const InstCartRef ref_word[] = {{0, 1}};
    static const InstCartCase self[] = {{1, 0}};
    static const InstCartCase offcase[] = {{1, 1}};
    static const InstCartTypeId sections[] = {1};
    {
        static const InstCartType types[] = {{.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "4"}}};
        InstCartLayout layout = {"bad root", types, 1, 5};
        Test_Check(inst_cart_layout_check(&layout) == -1 && errno == EINVAL, "a root past the types is refused");
    }
    {
        static const InstCartType types[] = {{.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "4 3"}}};
        LAYOUT(layout, types);
        Test_Check(inst_cart_layout_check(&layout) == -1 && errno == EINVAL, "a field of width 3 is refused");
    }
    {
        static const InstCartType types[] = {
            {.name = "Leaf", .kind = INST_CART_LEAF, .inner = 1},
            {.name = "Ref", .kind = INST_CART_RECORD, .record = {.widths = "r", .refs = ref_word, .ref_count = 1}}};
        LAYOUT(layout, types);
        Test_Check(inst_cart_layout_check(&layout) == -1 && errno == EINVAL && strstr(inst_cart_error(), "reference"),
                   "a reference with no enclosing directory is refused");
    }
    {
        static const InstCartType types[] = {{.name = "Leaf", .kind = INST_CART_LEAF, .inner = 1},
                                             {.name = "Packed", .kind = INST_CART_PACKED, .inner = 2},
                                             {.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "4"}}};
        LAYOUT(layout, types);
        Test_Check(inst_cart_layout_check(&layout) == -1 && errno == EINVAL, "a leaf cannot hold a packed node");
    }
    {
        static const InstCartType types[] = {
            {.name = "Var", .kind = INST_CART_VARIANT, .select = {.offset = 1, .width = 2, .cases = offcase, .case_count = 1}},
            {.name = "Rec", .kind = INST_CART_RECORD, .record = {.widths = "2 4"}}};
        LAYOUT(layout, types);
        Test_Check(inst_cart_layout_check(&layout) == -1 && errno == EINVAL, "a tag that is no whole field is refused");
    }
    {
        static const InstCartType types[] = {{.name = "Var", .kind = INST_CART_VARIANT, .select = {.offset = 0, .width = 2, .cases = self, .case_count = 1}}};
        LAYOUT(layout, types);
        Test_Check(inst_cart_layout_check(&layout) == -1 && errno == EINVAL, "a type that contains itself is refused");
    }
    {
        static const InstCartType types[] = {
            {.name = "Planes", .kind = INST_CART_PLANES, .inner = 1},
            {.name = "Ref", .kind = INST_CART_RECORD, .record = {.widths = "r", .refs = ref_word, .ref_count = 1}}};
        LAYOUT(layout, types);
        Test_Check(inst_cart_layout_check(&layout) == -1 && errno == EINVAL, "a reference in a plane record is refused");
    }
    {
        static const InstCartType types[] = {
            {.name = "Dir", .kind = INST_CART_DIRECTORY, .directory = {.sections = sections, .count = 1}},
            {.name = "Packed", .kind = INST_CART_PACKED, .inner = 2},
            {.name = "Ref", .kind = INST_CART_RECORD, .record = {.widths = "r", .refs = ref_word, .ref_count = 1}}};
        LAYOUT(layout, types);
        Test_Check(inst_cart_layout_check(&layout) == -1 && errno == EINVAL && strstr(inst_cart_error(), "reference"),
                   "a reference may not sit in a rebuilt directory's packed section");
    }
    Test_Check(inst_cart_type_size(nullptr, 0) == 0, "no layout has no size");
}

static void test_bytes(void)
{
    const uint8_t two[] = {'R', 'N', 'C', 1, 0, 'R', 'N', 'C', 2};
    const uint8_t none[] = {'R', 'N', 'C', 3, 'r', 'n', 'c', 1};
    Test_Check(inst_cart_rnc_magic_count(two, sizeof two) == 2, "both RNC magics count");
    Test_Check(inst_cart_rnc_magic_count(none, sizeof none) == 0, "other bytes do not count");
    Test_Check(inst_cart_rnc_magic_count(nullptr, 0) == 0, "no bytes hold no magic");
    inst_cart_buffer_free(nullptr);
    InstCartBuffer b = {0};
    inst_cart_buffer_free(&b);
    Test_Check(!b.bytes && !b.size && !b.capacity, "an empty buffer stays empty");
}

int main(void)
{
    test_record();
    test_variant();
    test_slots();
    test_tail();
    test_counted_and_chain();
    test_leaf_and_planes();
    test_directories();
    test_references();
    test_packed();
    test_rebuilt_directory();
    test_layout_check();
    test_bytes();
    puts("cart convert: ok");
    return 0;
}
