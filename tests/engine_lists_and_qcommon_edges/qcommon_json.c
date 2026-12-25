/* SPDX-License-Identifier: GPL-3.0-or-later */
/* com_json against hostile text. Every parse reads an exact size heap copy, so ASan sees any over
 * read. */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_json.h"
#include "test_check.h"

void Test_Json(void);

static Com_Json *parse_bytes(const char *bytes, size_t length) {
    char *exact = malloc(length ? length : 1);
    Test_Check(exact != NULL, "json: copy");
    if (length)
        memcpy(exact, bytes, length);
    Com_Json *value = Com_JsonParse(exact, length);
    free(exact);
    return value;
}

static Com_Json *parse(const char *text) {
    return parse_bytes(text, strlen(text));
}

static void refused(const char *text) {
    Com_Json *value = parse(text);
    Test_Check(value == NULL, text);
}

static void test_refusals(void) {
    static const char *const bad[] = {
        "",
        " ",
        "{",
        "[",
        "}",
        "]",
        "[1,]",
        "{\"a\":}",
        "{\"a\" 1}",
        "{a:1}",
        "{,}",
        "[1 2]",
        "\"",
        "\"abc",
        "\"\\",
        "\"\\u",
        "\"\\u12",
        "\"\\u12g4\"",
        "\"\\x41\"",
        "\"\\ud800\"",
        "\"\\ud800\\u0041\"",
        "\"\\udc00\"",
        "\"a\tb\"",
        "\"\xC0\xAF\"",
        "\"\xED\xA0\x80\"",
        "\"\xF4\x90\x80\x80\"",
        "\"\x80\"",
        "01",
        "-",
        "1.",
        ".5",
        "1e",
        "1e+",
        "+1",
        "NaN",
        "Infinity",
        "-Infinity",
        "1e999",
        "-1e999",
        "tru",
        "nul",
        "True",
        "1 x",
        "{} {}",
        "[1],",
        "\xEF\xBB\xBF",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        refused(bad[i]);
    Test_Check(Com_JsonParse(NULL, 4) == NULL, "json: null text");
    Test_Check(parse_bytes("1\0", 2) == NULL, "json: a NUL after the value is trailing garbage");

    char huge[402];
    memset(huge, '0', sizeof huge - 1);
    huge[0] = '1';
    huge[sizeof huge - 1] = '\0';
    refused(huge);
}

/* Every proper prefix of a document is refused and none reads past its end. */
static void test_truncation(void) {
    static const char doc[] = "{\"k\":[true,false,null,-12.5e+2,\"\\u00e9\\ud83d\\ude00\\n\",{}]}";
    for (size_t length = 0; length < sizeof doc - 1; ++length)
        Test_Check(parse_bytes(doc, length) == NULL, "json: truncated document");
    Com_Json *whole = parse(doc);
    Test_Check(whole != NULL, "json: whole document");
    Com_JsonFree(whole);
}

static void test_numbers(void) {
    Com_Json *v =
        parse("[9223372036854775807,9223372036854775808,18446744073709551615,18446744073709551616,"
              "-9223372036854775808,-9223372036854775809,1e-999,-0]");
    Test_Check(v != NULL && Com_JsonSize(v) == 8, "json: numbers");
    Test_Check(Com_JsonType(Com_JsonAt(v, 0)) == COM_JSON_INTEGER, "json: LLONG_MAX");
    Test_Check(Com_JsonType(Com_JsonAt(v, 1)) == COM_JSON_UNSIGNED, "json: above LLONG_MAX");
    Test_Check(Com_JsonGetInteger(Com_JsonAt(v, 2)) == -1, "json: ULLONG_MAX wraps as documented");
    Test_Check(Com_JsonType(Com_JsonAt(v, 3)) == COM_JSON_FLOAT, "json: above ULLONG_MAX");
    Test_Check(Com_JsonGetInteger(Com_JsonAt(v, 3)) == LLONG_MAX,
               "json: huge float stops at the top");
    Test_Check(Com_JsonGetInteger(Com_JsonAt(v, 4)) == LLONG_MIN, "json: LLONG_MIN");
    Test_Check(Com_JsonGetInteger(Com_JsonAt(v, 5)) == LLONG_MIN, "json: below LLONG_MIN");
    Test_Check(Com_JsonGetNumber(Com_JsonAt(v, 6)) == 0.0, "json: underflow is zero");
    Test_Check(Com_JsonAt(v, 8) == NULL && Com_JsonAt(v, SIZE_MAX) == NULL,
               "json: index past the end");
    Com_JsonFree(v);

    const double odd[] = {NAN, INFINITY, -INFINITY};
    const long long as_integer[] = {0, LLONG_MAX, LLONG_MIN};
    for (size_t i = 0; i < 3; ++i) {
        Com_Json *number = Com_JsonFloat(odd[i]);
        Test_Check(Com_JsonGetInteger(number) == as_integer[i], "json: non finite to integer");
        char *text = Com_JsonDump(number, -1, NULL);
        Test_Check(text && !strcmp(text, "null"), "json: non finite dumps as null");
        free(text);
        Com_JsonFree(number);
    }

    char out[32] = "keep";
    Com_JsonFormatNumber(1.0, out, 0);
    Test_Check(!strcmp(out, "keep"), "json: zero capacity writes nothing");
    Com_JsonFormatNumber(1.0, out, 1);
    Test_Check(out[0] == '\0', "json: one byte capacity");
    Com_JsonFormatNumber(1.0, out, 3);
    Test_Check(!strcmp(out, "1."), "json: short capacity truncates with a terminator");
    Com_JsonFormatNumber(1.0, NULL, 32);
    Com_JsonFormatNumber(-0.0, out, sizeof out);
    Test_Check(!strcmp(out, "-0.0"), "json: negative zero");
}

static char *nested(size_t depth) {
    char *text = malloc(depth * 2 + 1);
    Test_Check(text != NULL, "json: nesting buffer");
    memset(text, '[', depth);
    memset(text + depth, ']', depth);
    text[depth * 2] = '\0';
    return text;
}

static void test_depth(void) {
    char *text = nested(COM_JSON_MAX_DEPTH);
    Com_Json *deepest = parse(text);
    free(text);
    Test_Check(deepest != NULL, "json: the deepest allowed document");
    Com_Json *copy = Com_JsonCopy(deepest);
    char *dump = Com_JsonDump(deepest, -1, NULL);
    Test_Check(copy && dump, "json: the deepest document copies and dumps");
    free(dump);
    Com_JsonFree(copy);

    Com_Json *deeper = Com_JsonArray();
    Test_Check(Com_JsonAppend(deeper, deepest), "json: wrap");
    Test_Check(Com_JsonCopy(deeper) == NULL, "json: copy refuses past the depth");
    Test_Check(Com_JsonDump(deeper, -1, NULL) == NULL, "json: dump refuses past the depth");
    Com_JsonFree(deeper);

    text = nested(COM_JSON_MAX_DEPTH + 1);
    refused(text);
    free(text);
    char *flood = malloc(200001);
    Test_Check(flood != NULL, "json: flood buffer");
    memset(flood, '[', 200000);
    flood[200000] = '\0';
    refused(flood);
    free(flood);
}

static void test_values(void) {
    Com_Json *object = parse("{\"b\":1,\"a\":2,\"b\":3,\"n\\u0000x\":4}");
    Test_Check(object && Com_JsonSize(object) == 3, "json: a key read twice is one member");
    Test_Check(Com_JsonGetInteger(Com_JsonMember(object, "b")) == 3, "json: the last value wins");
    Test_Check(Com_JsonMemberN(object, "n\0x", 3) != NULL && !Com_JsonContains(object, "n"),
               "json: NUL in a key");
    Test_Check(Com_JsonSet(object, "a", Com_JsonMember(object, "a")),
               "json: a member set to itself");
    Test_Check(Com_JsonGetInteger(Com_JsonMember(object, "a")) == 2, "json: still there");
    Test_Check(!Com_JsonSet(object, NULL, Com_JsonNull()) &&
                   !Com_JsonAppend(object, Com_JsonNull()),
               "json: refused values are freed");
    Com_JsonEraseAt(object, 99);
    Com_JsonErase(object, "a");
    Com_JsonErase(object, "a");
    Test_Check(Com_JsonSize(object) == 2, "json: double erase removes one");
    Test_Check(Com_JsonDump(object, COM_JSON_MAX_INDENT + 1, NULL) == NULL,
               "json: indent too wide");
    Com_JsonFree(object);

    Com_Json *bytes = Com_JsonString("\xFF");
    Test_Check(Com_JsonDump(bytes, -1, NULL) == NULL, "json: invalid UTF-8 is not written");
    Com_JsonFree(bytes);
    Com_JsonFree(NULL);

    char *joined = Com_JsonJoin("", "leaf");
    Test_Check(joined && !strcmp(joined, "leaf"), "json: join with an empty directory");
    free(joined);
    Test_Check(Com_JsonJoin(NULL, "a") == NULL && Com_JsonJoin("a", NULL) == NULL,
               "json: join of nothing");
}

void Test_Json(void) {
    test_refusals();
    test_truncation();
    test_numbers();
    test_depth();
    test_values();
}
