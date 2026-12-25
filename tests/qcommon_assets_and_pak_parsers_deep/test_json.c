/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Truncated, mutated, deeply nested and numerically extreme JSON documents. */
#include "qcommon/com_json.h"

#include <float.h>
#include <limits.h>
#include <math.h>

#include "deep_check.h"

static Com_Json *parse(const char *text) {
    return Com_JsonParse(text, strlen(text));
}

static int parses(const char *text, size_t length) {
    char *copy = deep_copy(text, length);
    Com_Json *value = Com_JsonParse(copy, length);
    const int ok = value != NULL;
    if (value) {
        size_t size = 0;
        char *out = Com_JsonDump(value, 2, &size);
        if (out) {
            Com_Json *again = Com_JsonParse(out, size);
            EXPECT(again != NULL);
            Com_JsonFree(again);
        }
        free(out);
    }
    Com_JsonFree(value);
    free(copy);
    return ok;
}

static const char k_rich[] =
    "{\"a\":[1,-2,3.5e+2,true,false,null],\"b\":{\"c\":\"\\u00e9\\ud83d\\ude00\\n\"},"
    "\"d\":18446744073709551615,\"e\":\"\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80\"}";

static void truncation_and_mutation(void) {
    const size_t length = sizeof k_rich - 1u;
    EXPECT(parses(k_rich, length));
    for (size_t n = 0; n < length; ++n)
        EXPECT(!parses(k_rich, n));
    char work[sizeof k_rich];
    for (size_t at = 0; at < length; ++at) {
        for (unsigned byte = 0; byte < 256u; ++byte) {
            memcpy(work, k_rich, sizeof k_rich);
            work[at] = (char)byte;
            (void)parses(work, length);
        }
    }
    uint32_t state = 0x1234567u;
    for (int round = 0; round < 4000; ++round) {
        memcpy(work, k_rich, sizeof k_rich);
        for (int k = 0; k < 4; ++k)
            work[deep_next(&state) % length] = (char)deep_next(&state);
        (void)parses(work, deep_next(&state) % (length + 1u));
    }
}

static void refusals(void) {
    static const char *const bad[] = {
        "",
        " ",
        "{",
        "}",
        "[1,]",
        "{\"a\":1,}",
        "{a:1}",
        "{\"a\" 1}",
        "[1 2]",
        "01",
        "-",
        "1.",
        ".5",
        "+1",
        "1e",
        "1e+",
        "NaN",
        "Infinity",
        "-Infinity",
        "1e400",
        "-1e400",
        "tru",
        "nul",
        "\"",
        "\"\\",
        "\"\\u12\"",
        "\"\\ud800\"",
        "\"\\udc00\"",
        "\"\\ud800x",
        "\"\\x\"",
        "\"\t\"",
        "[] []",
        "\"\xc0\xaf\"",
        "\"\xed\xa0\x80\"",
        "\"\xf4\x90\x80\x80\"",
        "\"\x80\"",
        "\"\xe2\x82\"",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        EXPECT(!parses(bad[i], strlen(bad[i])));
    EXPECT(Com_JsonParse(NULL, 0) == NULL);
    EXPECT(Com_JsonParse(NULL, 100) == NULL);
    /* A raw NUL byte is not white space and not allowed inside a string. */
    EXPECT(!parses("[1]\0", 4));
    EXPECT(!parses("\"a\0b\"", 5));
    EXPECT(parses("\xef\xbb\xbf{}", 5));
    EXPECT(!parses("\xef\xbb\xbf", 3));
}

static void embedded_nul_and_duplicates(void) {
    Com_Json *doc = parse("{\"a\\u0000b\":\"x\\u0000y\",\"a\":1,\"a\":2,\"\":3}");
    EXPECT(doc != NULL && Com_JsonSize(doc) == 3);
    EXPECT(Com_JsonGetInteger(Com_JsonMember(doc, "a")) == 2);
    EXPECT(Com_JsonGetInteger(Com_JsonMember(doc, "")) == 3);
    size_t length = 0;
    const char *value = Com_JsonGetString(Com_JsonMemberN(doc, "a\0b", 3), &length);
    EXPECT(value != NULL && length == 3 && memcmp(value, "x\0y", 3) == 0);
    size_t key_length = 0;
    const char *key = Com_JsonKeyAt(doc, 2, &key_length);
    EXPECT(key != NULL && key_length == 3);
    EXPECT(Com_JsonKeyAt(doc, 3, NULL) == NULL && Com_JsonKeyAt(doc, SIZE_MAX, NULL) == NULL);
    EXPECT(Com_JsonAt(doc, SIZE_MAX) == NULL);
    char *out = Com_JsonDump(doc, -1, NULL);
    EXPECT(out != NULL && strstr(out, "a\\u0000b") != NULL);
    free(out);
    Com_JsonFree(doc);
}

static void depth(void) {
    enum { DEEP = 100000 };
    char *text = malloc((size_t)DEEP * 2u);
    if (!text)
        exit(2);
    for (int levels = COM_JSON_MAX_DEPTH - 1; levels <= COM_JSON_MAX_DEPTH + 1; ++levels) {
        memset(text, '[', (size_t)levels);
        memset(text + levels, ']', (size_t)levels);
        EXPECT(parses(text, 2u * (size_t)levels) == (levels <= COM_JSON_MAX_DEPTH));
    }
    memset(text, '[', DEEP);
    memset(text + DEEP, ']', DEEP);
    EXPECT(!parses(text, (size_t)DEEP * 2u));
    EXPECT(!parses(text, DEEP));
    free(text);

    /* A tree built past the limit is refused by the writer and the copy, and still frees without
     * recursion. */
    Com_Json *tree = Com_JsonArray();
    for (int i = 0; i < DEEP; ++i) {
        Com_Json *outer = Com_JsonArray();
        EXPECT(Com_JsonAppend(outer, tree));
        tree = outer;
    }
    EXPECT(Com_JsonDump(tree, -1, NULL) == NULL);
    EXPECT(Com_JsonCopy(tree) == NULL);
    Com_JsonFree(tree);
}

static void numbers(void) {
    Com_Json *doc =
        parse("[9223372036854775807,9223372036854775808,-9223372036854775808,18446744073709551615,"
              "18446744073709551616,-9223372036854775809,1e308,5e-324,1e-400,-0,-0.0]");
    EXPECT(doc != NULL && Com_JsonSize(doc) == 11);
    EXPECT(Com_JsonType(Com_JsonAt(doc, 0)) == COM_JSON_INTEGER);
    EXPECT(Com_JsonType(Com_JsonAt(doc, 1)) == COM_JSON_UNSIGNED);
    EXPECT(Com_JsonGetInteger(Com_JsonAt(doc, 2)) == LLONG_MIN);
    EXPECT(Com_JsonType(Com_JsonAt(doc, 3)) == COM_JSON_UNSIGNED);
    EXPECT(Com_JsonType(Com_JsonAt(doc, 4)) == COM_JSON_FLOAT);
    EXPECT(Com_JsonType(Com_JsonAt(doc, 5)) == COM_JSON_FLOAT);
    EXPECT(Com_JsonGetInteger(Com_JsonAt(doc, 4)) == LLONG_MAX);
    EXPECT(Com_JsonGetInteger(Com_JsonAt(doc, 5)) == LLONG_MIN);
    EXPECT(Com_JsonGetInteger(Com_JsonAt(doc, 6)) == LLONG_MAX);
    EXPECT(Com_JsonGetNumber(Com_JsonAt(doc, 7)) > 0.0 &&
           Com_JsonGetNumber(Com_JsonAt(doc, 7)) < DBL_MIN);
    Com_JsonFree(doc);

    static const double values[] = {
        0.0,  -0.0,     1.0,     -1.5,     1e-4,   1e-5,     1e15,
        1e16, DBL_MIN,  DBL_MAX, -DBL_MAX, 5e-324, 2.5e-310, 123456789012345.6,
        0.1,  1.0 / 3.0};
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) {
        char text[64];
        Com_JsonFormatNumber(values[i], text, sizeof text);
        const double back = strtod(text, NULL);
        EXPECT(back == values[i] && !signbit(back) == !signbit(values[i]));
    }
    static const double odd[] = {(double)NAN, (double)INFINITY, -(double)INFINITY};
    for (size_t i = 0; i < 3; ++i) {
        Com_Json *value = Com_JsonFloat(odd[i]);
        char *out = Com_JsonDump(value, 0, NULL);
        EXPECT(out != NULL && strcmp(out, "null") == 0);
        EXPECT(Com_JsonGetInteger(value) == (i == 0 ? 0 : i == 1 ? LLONG_MAX : LLONG_MIN));
        free(out);
        Com_JsonFree(value);
    }
    /* A buffer of every small size is filled with a terminated prefix and never past its end. */
    for (size_t capacity = 1; capacity <= 8; ++capacity) {
        char *text = malloc(capacity);
        if (!text)
            exit(2);
        Com_JsonFormatNumber(-1234.5678, text, capacity);
        EXPECT(strlen(text) == capacity - 1u);
        free(text);
    }
    char untouched = 'x';
    Com_JsonFormatNumber(1.0, &untouched, 0);
    Com_JsonFormatNumber(1.0, NULL, 16);
    EXPECT(untouched == 'x');
}

static void null_arguments(void) {
    EXPECT(Com_JsonString(NULL) == NULL);
    EXPECT(Com_JsonStringN(NULL, 5) == NULL);
    EXPECT(Com_JsonStringN("x", SIZE_MAX) == NULL);
    Com_Json *empty = Com_JsonStringN(NULL, 0);
    EXPECT(empty != NULL);
    Com_JsonFree(empty);
    Com_JsonFree(NULL);
    EXPECT(Com_JsonIsNull(NULL) && Com_JsonSize(NULL) == 0 && Com_JsonAt(NULL, 0) == NULL);
    EXPECT(Com_JsonMember(NULL, "a") == NULL && !Com_JsonContains(NULL, "a"));
    EXPECT(!Com_JsonSet(NULL, "a", Com_JsonBool(true)));
    EXPECT(!Com_JsonAppend(NULL, Com_JsonBool(true)));
    EXPECT(!Com_JsonAppend(NULL, NULL));
    EXPECT(Com_JsonSection(NULL, "a") == NULL);
    Com_JsonErase(NULL, "a");
    Com_JsonEraseAt(NULL, 0);
    Com_Json *object = Com_JsonObject();
    EXPECT(!Com_JsonSet(object, NULL, Com_JsonInteger(1)));
    EXPECT(!Com_JsonSet(object, "a", NULL));
    EXPECT(Com_JsonMember(object, NULL) == NULL);
    Com_JsonErase(object, NULL);
    Com_JsonEraseAt(object, 0);
    EXPECT(Com_JsonSize(object) == 0);
    Com_JsonFree(object);
    char *path = Com_JsonJoin("", "leaf");
    EXPECT(path != NULL && strcmp(path, "leaf") == 0);
    free(path);
    EXPECT(Com_JsonJoin(NULL, "a") == NULL && Com_JsonJoin("a", NULL) == NULL);
    EXPECT(Com_JsonDump(NULL, COM_JSON_MAX_INDENT + 1, NULL) == NULL);
    Com_Json *broken = Com_JsonStringN("\xff", 1);
    EXPECT(Com_JsonDump(broken, -1, NULL) == NULL);
    Com_JsonFree(broken);
}

int main(void) {
    truncation_and_mutation();
    refusals();
    embedded_nul_and_duplicates();
    depth();
    numbers();
    null_arguments();
    return deep_failures ? 1 : 0;
}
