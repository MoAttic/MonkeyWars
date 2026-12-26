/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The JSON reader and writer (com_json.h) at its limits: nesting, escapes and surrogates, duplicate
 * keys, numbers at the ends of their ranges, a cut at every byte and the bytes around a document.
 * Every parse reads a buffer of the exact size, so a sanitizer sees a read past the end. */
#include "../test_text.h"
#include "qcommon/com_json.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { DEEP = COM_JSON_MAX_DEPTH };

static Com_Json *parse_exact(const char *bytes, size_t length) {
    char *copy = malloc(length ? length : 1);
    Test_Check(copy != NULL, "memory");
    memcpy(copy, bytes, length);
    Com_Json *value = Com_JsonParse(copy, length);
    free(copy);
    return value;
}

static Com_Json *parse(const char *text) {
    return parse_exact(text, strlen(text));
}

static bool refused(const char *text) {
    Com_Json *value = parse(text);
    Com_JsonFree(value);
    return value == NULL;
}

static bool dumps_as(const Com_Json *value, int indent, const char *expected) {
    size_t length = 0;
    char *text = Com_JsonDump(value, indent, &length);
    const bool same = text && length == strlen(expected) && !strcmp(text, expected);
    free(text);
    return same;
}

static bool reads_as(const char *text, const char *expected) {
    Com_Json *value = parse(text);
    const bool same = value && dumps_as(value, -1, expected);
    Com_JsonFree(value);
    return same;
}

/* levels containers, each holding the next, with leaf in the innermost. */
static bool nests(int levels, int kind, const char *leaf) {
    static char text[16 * (DEEP + 8)];
    size_t used = 0;
    for (int i = 0; i < levels; ++i) {
        const bool object = kind == 1 || (kind == 2 && i % 2);
        const char *open = object ? "{\"k\":" : "[";
        if (i + 1 == levels && !*leaf)
            open = object ? "{" : "[";
        while (*open)
            text[used++] = *open++;
    }
    while (*leaf)
        text[used++] = *leaf++;
    for (int i = levels - 1; i >= 0; --i)
        text[used++] = kind == 1 || (kind == 2 && i % 2) ? '}' : ']';
    Com_Json *value = parse_exact(text, used);
    if (!value)
        return false;
    Com_Json *copy = Com_JsonCopy(value);
    size_t first_length = 0, second_length = 0;
    char *first = Com_JsonDump(value, -1, &first_length);
    char *second = Com_JsonDump(copy, -1, &second_length);
    Test_Check(first && second && first_length == used && second_length == used &&
                   !memcmp(first, text, used) && !memcmp(second, text, used),
               "a document at the depth limit copies and writes back byte for byte");
    free(first);
    free(second);
    Com_JsonFree(copy);
    Com_JsonFree(value);
    return true;
}

static void nesting(void) {
    for (int kind = 0; kind < 3; ++kind) {
        Test_Check(nests(1, kind, "") && nests(DEEP, kind, "") && nests(DEEP, kind, "1"),
                   "the deepest document reads");
        Test_Check(!nests(DEEP + 1, kind, "") && !nests(DEEP + 1, kind, "1"),
                   "one level more is refused");
    }

    /* A tree built by hand past the limit: the writer and the copy refuse it, and it still frees.
     */
    Com_Json *root = Com_JsonArray();
    Com_Json *tail = root;
    for (int i = 1; i <= DEEP; ++i) {
        Com_Json *next = Com_JsonArray();
        Test_Check(Com_JsonAppend(tail, next), "append");
        tail = next;
    }
    Test_Check(!Com_JsonDump(root, -1, NULL) && !Com_JsonCopy(root),
               "513 built levels are refused");
    for (int i = 0; i < 20000; ++i) {
        Com_Json *next = Com_JsonObject();
        Test_Check(Com_JsonAppend(tail, Com_JsonArray()) && Com_JsonAppend(tail, next), "append");
        tail = Com_JsonAt(tail, 0);
    }
    Com_JsonFree(root);

    static char open[200000];
    memset(open, '[', sizeof open);
    Test_Check(!parse_exact(open, sizeof open), "a flood of open brackets is refused");
}

static void escapes(void) {
    Test_Check(reads_as("\"\\\"\\\\\\/\\b\\f\\n\\r\\t\"", "\"\\\"\\\\/\\b\\f\\n\\r\\t\""),
               "every short escape");
    Test_Check(reads_as("\"\\u0001\\u001F\\u007f\"", "\"\\u0001\\u001f\x7f\""),
               "control escapes keep their form");

    for (int c = 0; c < 256; ++c) {
        const char raw[3] = {'"', (char)c, '"'};
        Com_Json *value = parse_exact(raw, 3);
        Test_Check((value != NULL) == (c >= 0x20 && c < 0x80 && c != '"' && c != '\\'),
                   "one raw byte in a string: only printable ASCII and DEL stand alone");
        Com_JsonFree(value);

        const char escaped[4] = {'"', '\\', (char)c, '"'};
        value = parse_exact(escaped, 4);
        Test_Check((value != NULL) == (c != 0 && strchr("\"\\/bfnrt", c) != NULL),
                   "one escape letter");
        Com_JsonFree(value);
    }

    static const char *const bad[] = {
        "\"\\u\"",
        "\"\\u1\"",
        "\"\\u12\"",
        "\"\\u123\"",
        "\"\\u12g4\"",
        "\"\\u 123\"",
        "\"\\u+123\"",
        "\"\\U0041\"",
        "\"\\x41\"",
        "\"\\ud800\"",
        "\"\\udbff\"",
        "\"\\udc00\"",
        "\"\\udfff\"",
        "\"\\ud800x\"",
        "\"\\ud800\\n\"",
        "\"\\ud800\\u\"",
        "\"\\ud800\\u0041\"",
        "\"\\ud800\\ud800\"",
        "\"\\ud800\\ue000\"",
        "\"\\udc00\\ud800\"",
        "\"\\ud800\\udc0\"",
        "\"\\",
        "\"abc",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(refused(bad[i]), bad[i]);

    static const struct {
        const char *json, *bytes;
    } pairs[] = {
        {"\"\\ud800\\udc00\"", "\xF0\x90\x80\x80"},
        {"\"\\uDBFF\\uDFFF\"", "\xF4\x8F\xBF\xBF"},
        {"\"\\uD83D\\uDE00\"", "\xF0\x9F\x98\x80"},
        {"\"\\ud7ff\"", "\xED\x9F\xBF"},
        {"\"\\ue000\"", "\xEE\x80\x80"},
        {"\"\\uffff\"", "\xEF\xBF\xBF"},
        {"\"\\u0080\"", "\xC2\x80"},
        {"\"\\u07ff\"", "\xDF\xBF"},
        {"\"\\u0800\"", "\xE0\xA0\x80"},
    };
    for (size_t i = 0; i < sizeof pairs / sizeof *pairs; ++i) {
        Com_Json *value = parse(pairs[i].json);
        size_t length = 0;
        const char *bytes = Com_JsonGetString(value, &length);
        Test_Check(bytes && length == strlen(pairs[i].bytes) &&
                       !memcmp(bytes, pairs[i].bytes, length),
                   pairs[i].json);
        Com_JsonFree(value);
    }

    Com_Json *nul = parse("\"a\\u0000b\"");
    size_t length = 0;
    const char *bytes = Com_JsonGetString(nul, &length);
    Test_Check(bytes && length == 3 && !memcmp(bytes, "a\0b", 4) &&
                   dumps_as(nul, -1, "\"a\\u0000b\""),
               "an escaped NUL is kept and written again");
    Com_JsonFree(nul);
}

/* Every code point of the first plane but the surrogates, escaped in one document, survives a write
 * and a second read. */
static void first_plane(void) {
    enum { ROOM = 2 + 6 * 0x10000 };
    char *text = malloc(ROOM);
    Test_Check(text != NULL, "memory");
    static const char hex[] = "0123456789abcdef";
    size_t used = 0, expected = 0;
    text[used++] = '"';
    for (unsigned code = 0; code < 0x10000; ++code) {
        if (code >= 0xD800 && code <= 0xDFFF)
            continue;
        text[used++] = '\\';
        text[used++] = 'u';
        for (int shift = 12; shift >= 0; shift -= 4)
            text[used++] = hex[code >> (unsigned)shift & 0xFU];
        expected += code < 0x80 ? 1 : code < 0x800 ? 2 : 3;
    }
    text[used++] = '"';
    Com_Json *value = parse_exact(text, used);
    free(text);
    size_t length = 0;
    Test_Check(Com_JsonGetString(value, &length) && length == expected,
               "each code point takes its UTF-8 length");
    size_t dumped = 0;
    char *again = Com_JsonDump(value, -1, &dumped);
    Com_Json *back = parse_exact(again, dumped);
    size_t back_length = 0;
    const char *first = Com_JsonGetString(value, NULL);
    const char *second = Com_JsonGetString(back, &back_length);
    Test_Check(second && back_length == length && !memcmp(first, second, length),
               "the written form reads back");
    free(again);
    Com_JsonFree(back);
    Com_JsonFree(value);
}

static void bad_utf8(void) {
    static const char *const bad[] = {
        "\x80",
        "\xBF",
        "\xC0\x80",
        "\xC1\xBF",
        "\xC2",
        "\xC2\x41",
        "\xE0\x80\x80",
        "\xE0\x9F\xBF",
        "\xED\xA0\x80",
        "\xED\xBF\xBF",
        "\xE2\x82",
        "\xE2\x82\x41",
        "\xF0\x80\x80\x80",
        "\xF0\x8F\xBF\xBF",
        "\xF4\x90\x80\x80",
        "\xF5\x80\x80\x80",
        "\xF0\x9F\x98",
        "\xFE",
        "\xFF",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        char text[16];
        const size_t size = strlen(bad[i]);
        text[0] = '"';
        memcpy(text + 1, bad[i], size);
        text[size + 1] = '"';
        Test_Check(!parse_exact(text, size + 2), "the reader refuses ill formed UTF-8");

        Com_Json *value = Com_JsonString(bad[i]);
        Com_Json *object = Com_JsonObject();
        Com_Json *keyed = Com_JsonObject();
        Test_Check(Com_JsonSet(object, "k", Com_JsonString(bad[i])) &&
                       Com_JsonSet(keyed, bad[i], Com_JsonNull()) &&
                       !Com_JsonDump(value, -1, NULL) && !Com_JsonDump(object, 2, NULL) &&
                       !Com_JsonDump(keyed, -1, NULL),
                   "the writer refuses ill formed UTF-8 in a value and in a key");
        Com_JsonFree(value);
        Com_JsonFree(object);
        Com_JsonFree(keyed);
    }
}

static void duplicate_keys(void) {
    Test_Check(reads_as("{\"a\":1,\"a\":2,\"a\":3}", "{\"a\":3}"),
               "the last value of a key stands");
    Test_Check(reads_as("{\"a\":{\"deep\":[1,{}]},\"a\":null}", "{\"a\":null}"),
               "a replaced tree is dropped");
    Test_Check(reads_as("{\"a\":1,\"\\u0061\":2}", "{\"a\":2}"),
               "an escaped spelling is the same key");
    Test_Check(reads_as("{\"ab\":1,\"a\\u0000\":2,\"a\":3,\"\":4,\"A\":5,\"\\u00e9\":6,\"z\":7}",
                        "{\"\":4,\"A\":5,\"a\":3,\"a\\u0000\":2,\"ab\":1,\"z\":7,\"\xC3\xA9\":6}"),
               "keys order byte by byte as unsigned, the shorter first");

    /* 400 keys in a scrambled order, each written twice. */
    static char text[32768];
    size_t used = 0;
    text[used++] = '{';
    for (int i = 0; i < 800; ++i) {
        const int key = (i * 173) % 400;
        used += (size_t)snprintf(text + used, sizeof text - used, "%s\"k%03d\":%d", i ? "," : "",
                                 key, i);
    }
    text[used++] = '}';
    Com_Json *value = parse_exact(text, used);
    Test_Check(Com_JsonSize(value) == 400, "400 distinct keys");
    for (int i = 0; i < 400; ++i) {
        char key[8];
        Test_Text(key, sizeof key, "k%03d", i);
        size_t length = 0;
        const char *at = Com_JsonKeyAt(value, (size_t)i, &length);
        const long long stored = Com_JsonGetInteger(Com_JsonMember(value, key));
        Test_Check(at && length == 4 && !strcmp(at, key) && stored >= 400 &&
                       (stored * 173) % 400 == i,
                   "each key is in place with its second value");
    }
    Com_JsonFree(value);
}

static void members(void) {
    Com_Json *object = parse("{\"a\":[1],\"s\":2}");
    Com_Json *array = Com_JsonMember(object, "a");
    Test_Check(Com_JsonSet(object, "a", array) && Com_JsonMember(object, "a") == array,
               "a member set to itself is left alone");
    Com_Json *section = Com_JsonSection(object, "s");
    Test_Check(section && Com_JsonIsObject(section) && Com_JsonSection(object, "s") == section,
               "a section replaces a number and is then found again");
    Test_Check(!Com_JsonSection(array, "s") && !Com_JsonSection(NULL, "s"),
               "only an object has sections");
    Test_Check(!Com_JsonSet(object, NULL, Com_JsonNull()) &&
                   !Com_JsonSet(array, "k", Com_JsonNull()) && !Com_JsonSet(object, "k", NULL) &&
                   !Com_JsonAppend(object, Com_JsonNull()) && !Com_JsonAppend(array, NULL),
               "a refused set or append frees its value");
    Com_JsonErase(object, "missing");
    Com_JsonErase(object, NULL);
    Com_JsonEraseAt(object, 2);
    Com_JsonEraseAt(array, 0);
    Test_Check(dumps_as(object, -1, "{\"a\":[1],\"s\":{}}"), "erasing nothing changes nothing");
    Test_Check(!Com_JsonKeyAt(object, 2, NULL) && !Com_JsonAt(object, SIZE_MAX) &&
                   !Com_JsonAt(array, 1) && !Com_JsonAt(NULL, 0) && !Com_JsonMember(object, NULL) &&
                   !Com_JsonContains(object, NULL),
               "nothing past the end");
    Test_Check(dumps_as(object, 2, "{\n  \"a\": [\n    1\n  ],\n  \"s\": {}\n}") &&
                   dumps_as(object, 0, "{\n\"a\": [\n1\n],\n\"s\": {}\n}"),
               "indented forms");
    Test_Check(!Com_JsonDump(object, COM_JSON_MAX_INDENT + 1, NULL) &&
                   !Com_JsonDump(object, INT_MAX, NULL),
               "an indent past the limit is refused");
    char *widest = Com_JsonDump(object, COM_JSON_MAX_INDENT, NULL);
    Test_Check(widest != NULL, "the widest indent writes");
    free(widest);
    Com_JsonErase(object, "a");
    Com_JsonEraseAt(object, 0);
    Test_Check(dumps_as(object, 4, "{}") && dumps_as(NULL, 4, "null"),
               "an emptied object and no value");
    Com_JsonFree(object);
}

static void integers(void) {
    static const struct {
        const char *text;
        Com_JsonKind kind;
    } cases[] = {
        {"0", COM_JSON_INTEGER},
        {"-0", COM_JSON_INTEGER},
        {"9223372036854775807", COM_JSON_INTEGER},
        {"-9223372036854775808", COM_JSON_INTEGER},
        {"-9223372036854775809", COM_JSON_FLOAT},
        {"9223372036854775808", COM_JSON_UNSIGNED},
        {"18446744073709551615", COM_JSON_UNSIGNED},
        {"18446744073709551616", COM_JSON_FLOAT},
        {"-18446744073709551616", COM_JSON_FLOAT},
        {"1.0", COM_JSON_FLOAT},
        {"1e2", COM_JSON_FLOAT},
        {"1E+2", COM_JSON_FLOAT},
        {"1e-999999", COM_JSON_FLOAT},
        {"0e999999999", COM_JSON_FLOAT},
        {"1.7976931348623157e308", COM_JSON_FLOAT},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        Com_Json *value = parse(cases[i].text);
        Test_Check(value && Com_JsonType(value) == cases[i].kind, cases[i].text);
        Com_JsonFree(value);
    }
    Test_Check(reads_as("[9223372036854775807,-9223372036854775808,18446744073709551615]",
                        "[9223372036854775807,-9223372036854775808,18446744073709551615]"),
               "the ends of both whole ranges are written exactly");

    static const char *const bad[] = {
        "1e309",    "-1e309",    "1.8e308",   "1e999999999999999999999",
        "01",       "-01",       "00",        "1.",
        ".1",       "-.1",       "+1",        "-",
        "1e",       "1e+",       "1e-",       "1.e1",
        "0x1",      "1_0",       "--1",       "- 1",
        "NaN",      "Infinity",  "-Infinity", "1,5",
        "1 2",      "True",      "nul",       "truex",
        "nullnull", "falsehood",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(refused(bad[i]), bad[i]);

    static char huge[100001];
    memset(huge, '9', sizeof huge - 1);
    Test_Check(!parse_exact(huge, 100000), "a 100000 digit number is past every double");
    Com_Json *wide = parse_exact(huge, 300);
    Test_Check(wide && Com_JsonType(wide) == COM_JSON_FLOAT &&
                   Com_JsonGetInteger(wide) == LLONG_MAX,
               "a 300 digit number is a double and stops at the top of the long long range");
    Com_JsonFree(wide);

    static const double edges[] = {0x1p63, -0x1p63, 1e300,    -1e300,   1.9,
                                   -1.9,   NAN,     INFINITY, -INFINITY};
    static const long long truncated[] = {LLONG_MAX, LLONG_MIN, LLONG_MAX, LLONG_MIN, 1,
                                          -1,        0,         LLONG_MAX, LLONG_MIN};
    for (size_t i = 0; i < sizeof edges / sizeof *edges; ++i) {
        Com_Json *value = Com_JsonFloat(edges[i]);
        Test_Check(Com_JsonGetInteger(value) == truncated[i],
                   "a double truncates and stops at the ends");
        Test_Check(isfinite(edges[i]) || dumps_as(value, -1, "null"),
                   "a number with no JSON form is written as null");
        Com_JsonFree(value);
    }
}

static void number_text(void) {
    static const struct {
        double value;
        const char *text;
    } cases[] = {
        {0.0, "0.0"},
        {-0.0, "-0.0"},
        {1.0, "1.0"},
        {-2.5, "-2.5"},
        {0.1, "0.1"},
        {1e-4, "0.0001"},
        {1e-5, "1e-05"},
        {1.5e-5, "1.5e-05"},
        {1e14, "100000000000000.0"},
        {1e15, "1e+15"},
        {1e300, "1e+300"},
        {123456789012345.6, "123456789012345.6"},
        {1.0 / 3.0, "0.3333333333333333"},
        {DBL_MAX, "1.7976931348623157e+308"},
        {4.9406564584124654e-324, "5e-324"},
    };
    char out[40];
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        Com_JsonFormatNumber(cases[i].value, out, sizeof out);
        Test_Check(!strcmp(out, cases[i].text), cases[i].text);
    }

    /* Any finite bit pattern reads back bit for bit. */
    uint64_t state = 0x9E3779B97F4A7C15u;
    for (int i = 0; i < 600; ++i) {
        state ^= state << 13U;
        state ^= state >> 7U;
        state ^= state << 17U;
        double number;
        memcpy(&number, &state, sizeof number);
        if (!isfinite(number))
            continue;
        Com_JsonFormatNumber(number, out, 32);
        Com_Json *back = parse(out);
        const double read = Com_JsonGetNumber(back);
        uint64_t read_bits;
        memcpy(&read_bits, &read, sizeof read_bits);
        Test_Check(back && read_bits == state, "a double survives its text");
        Com_JsonFree(back);
    }

    char tiny[4] = "zzz";
    Com_JsonFormatNumber(-DBL_MAX, tiny, sizeof tiny);
    Test_Check(!strcmp(tiny, "-1."), "a short buffer is cut and terminated");
    Com_JsonFormatNumber(1.0, tiny, 1);
    Test_Check(tiny[0] == '\0', "one byte holds only the terminator");
    Com_JsonFormatNumber(1.0, tiny, 0);
    Com_JsonFormatNumber(1.0, NULL, 8);
}

/* A document that is one object: no shorter run of its bytes is a document, and none of its bytes
 * can be a NUL. */
static void truncation(void) {
    static const char document[] =
        "\xEF\xBB\xBF \t\r\n{\"s\": "
        "\"a\\\"\\\\\\u00e9\\ud83d\\ude00\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\", "
        "\"n\": [-12.5e+3, 0, 18446744073709551615, true, false, null, {}, []], \"o\": {\"k\": "
        "{\"k\": [[1]]}}}";
    const size_t length = sizeof document - 1;
    for (size_t cut = 0; cut < length; ++cut)
        Test_Check(!parse_exact(document, cut), "a cut document is refused");
    Com_Json *whole = parse_exact(document, length);
    Test_Check(whole != NULL, "the whole document reads");
    Com_JsonFree(whole);

    char broken[sizeof document];
    for (size_t at = 0; at < length; ++at) {
        memcpy(broken, document, sizeof document);
        broken[at] = '\0';
        Test_Check(!parse_exact(broken, length), "a NUL in place of any byte is refused");
    }
}

static void around_the_value(void) {
    Test_Check(
        reads_as(
            " \t\n\r[ \t\n\r1 \t\n\r, \t\n\r{ \t\n\r\"a\" \t\n\r: \t\n\r2 \t\n\r} \t\n\r] \t\n\r",
            "[1,{\"a\":2}]"),
        "the four white space bytes stand between any two tokens");
    Test_Check(reads_as("\xEF\xBB\xBF[ ]", "[]") && reads_as("\xEF\xBB\xBF{\n}", "{}"),
               "one byte order mark");
    static const char *const bad[] = {
        "",
        " ",
        "\xEF",
        "\xEF\xBB",
        "\xEF\xBB\xBF",
        ("\xEF\xBB\xBF\xEF\xBB\xBF"
         "1"),
        (" \xEF\xBB\xBF"
         "1"),
        "1\xEF\xBB\xBF",
        ("\xFF\xFE"
         "1"),
        "\v1",
        "1\f",
        ("\xC2\xA0"
         "1"),
        "[1,]",
        "[,1]",
        "[1 2]",
        "{\"a\":1,}",
        "{,}",
        "{\"a\" 1}",
        "{\"a\":}",
        "{a:1}",
        "{1:1}",
        "{'a':1}",
        "[1}",
        "{\"a\":1]",
        "]",
        "}",
        "[]]",
        "{}{}",
        "/**/1",
        "1//",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(refused(bad[i]), "stray bytes around or inside a value are refused");
    Test_Check(!parse_exact("1\0", 2) &&
                   !parse_exact("\0"
                                "1",
                                2) &&
                   !parse_exact("{}\0", 3),
               "a NUL outside a value");
    Test_Check(!Com_JsonParse(NULL, 0) && !Com_JsonParse(NULL, 4), "no text");
}

static void join(void) {
    static const struct {
        const char *directory, *leaf, *joined;
    } cases[] = {{"", "", ""},       {"", "b", "b"},   {"a", "b", "a/b"},
                 {"a/", "b", "a/b"}, {"/", "b", "/b"}, {"a", "", "a/"}};
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        char *path = Com_JsonJoin(cases[i].directory, cases[i].leaf);
#ifdef _WIN32
        Test_Check(path != NULL, "joins");
#else
        Test_Check(path && !strcmp(path, cases[i].joined), "one separator between the two");
#endif
        free(path);
    }
    Test_Check(!Com_JsonJoin(NULL, "a") && !Com_JsonJoin("a", NULL), "no part");
}

int main(void) {
    nesting();
    escapes();
    first_plane();
    bad_utf8();
    duplicate_keys();
    members();
    integers();
    number_text();
    truncation();
    around_the_value();
    join();
    return 0;
}
