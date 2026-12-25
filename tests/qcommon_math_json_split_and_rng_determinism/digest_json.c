/* SPDX-License-Identifier: GPL-3.0-or-later */
/* com_json.c: reading, writing, refusing and the depth limit. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "qcommon/com_json.h"
#include "suite.h"

/* Parses an exact copy of the bytes, so a read past the end is one past the allocation. */
static Com_Json *parse_exact(const char *text, size_t length) {
    char *copy = malloc(length ? length : 1);
    Test_Check(copy != NULL, "memory for a copy of the text");
    memcpy(copy, text, length);
    Com_Json *value = Com_JsonParse(copy, length);
    free(copy);
    return value;
}

static void digest_dump(Digest *digest, const Com_Json *value, int indent) {
    size_t length = 0;
    char *text = Com_JsonDump(value, indent, &length);
    Test_Check(text && strlen(text) <= length, "a value is written");
    Com_Json *back = parse_exact(text, length);
    size_t again_length = 0;
    char *again = Com_JsonDump(back, indent, &again_length);
    Test_Check(again && again_length == length && memcmp(text, again, length) == 0,
               "a written value reads back and writes the same bytes");
    Digest_U64(digest, length);
    Digest_Bytes(digest, text, length);
    free(again);
    Com_JsonFree(back);
    free(text);
}

static void documents(Digest *digest, int variant) {
    char text[640];
    const int written = snprintf(
        text, sizeof text,
        "\xEF\xBB\xBF \t\r\n{\"z\":[1,-2,3.5,1e3,-0.0,true,false,null,[],{}],"
        "\"a\":{\"nested\":{\"deep\":[[%d]]}},\"dup\":1,\"dup\":{\"x\":2},\"dup\":%d,"
        "\"esc\":\"\\\"\\\\\\/\\b\\f\\n\\r\\t\\u0041\\u00e9\\u20ac\\ud83d\\ude00\\u0000z\","
        "\"raw\":\"\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\",\"\":0,\"ab\":1,\"a\\u0000\":2,"
        "\"big\":18446744073709551615,\"low\":-9223372036854775808,"
        "\"high\":9223372036854775807,\"over\":18446744073709551616}  ",
        variant, variant + 10);
    Test_Check(written > 0 && (size_t)written < sizeof text, "the document fits");
    Com_Json *root = parse_exact(text, (size_t)written);
    Test_Check(Com_JsonIsObject(root), "the document reads");
    Test_Check(Com_JsonGetInteger(Com_JsonMember(root, "dup")) == variant + 10,
               "a key read twice keeps its last value");

    size_t length = 0;
    const char *escaped = Com_JsonGetString(Com_JsonMember(root, "esc"), &length);
    static const char expected[] = "\"\\/\b\f\n\r\tA\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\0z";
    Test_Check(escaped && length == sizeof expected - 1 && memcmp(escaped, expected, length) == 0,
               "every escape reads as its bytes");
    Test_Check(Com_JsonType(Com_JsonMember(root, "big")) == COM_JSON_UNSIGNED &&
                   Com_JsonType(Com_JsonMember(root, "high")) == COM_JSON_INTEGER &&
                   Com_JsonGetInteger(Com_JsonMember(root, "low")) == LLONG_MIN &&
                   Com_JsonType(Com_JsonMember(root, "over")) == COM_JSON_FLOAT &&
                   Com_JsonGetInteger(Com_JsonMember(root, "over")) == LLONG_MAX,
               "whole numbers at the ends of their ranges");

    for (size_t i = 1; i < Com_JsonSize(root); ++i) {
        size_t before = 0, after = 0;
        const char *a = Com_JsonKeyAt(root, i - 1, &before);
        const char *b = Com_JsonKeyAt(root, i, &after);
        const int order = memcmp(a, b, before < after ? before : after);
        Test_Check(order < 0 || (order == 0 && before < after), "members stand in key order");
    }

    digest_dump(digest, root, -1);
    digest_dump(digest, root, 0);
    digest_dump(digest, root, COM_JSON_MAX_INDENT);
    Test_Check(!Com_JsonDump(root, COM_JSON_MAX_INDENT + 1, NULL), "an indent past the limit");

    Com_Json *copy = Com_JsonCopy(root);
    Com_JsonErase(copy, "dup");
    Com_JsonErase(copy, "missing");
    Com_JsonEraseAt(copy, Com_JsonSize(copy));
    Test_Check(Com_JsonContains(root, "dup") && !Com_JsonContains(copy, "dup") &&
                   Com_JsonSize(copy) + 1 == Com_JsonSize(root),
               "a copy is its own value");
    Test_Check(Com_JsonSet(Com_JsonSection(copy, "made"), "v", Com_JsonInteger(variant)),
               "a section is made on demand");
    digest_dump(digest, copy, 2);
    Com_JsonFree(copy);

    /* Every shorter cut of the object is no document. */
    size_t end = (size_t)written;
    while (end && text[end - 1] != '}')
        --end;
    for (size_t cut = 0; cut < end; ++cut)
        Test_Check(!parse_exact(text, cut), "a truncated document is refused");
    Com_JsonFree(root);

    const char *small = "{\"b\":[1,2],\"a\":\"x\"}";
    Com_Json *value = parse_exact(small, strlen(small));
    char *out = Com_JsonDump(value, 2, NULL);
    Test_Check(out && strcmp(out, "{\n  \"a\": \"x\",\n  \"b\": [\n    1,\n    2\n  ]\n}") == 0,
               "the indented layout");
    free(out);
    Com_JsonFree(value);
}

static void malformed(void) {
    static const char *const bad[] = {
        "",
        " ",
        "\xEF\xBB\xBF",
        "{",
        "}",
        "[1,]",
        "{\"a\":1,}",
        "{a:1}",
        "{\"a\" 1}",
        "{\"a\":}",
        "{1:1}",
        "[1 2]",
        "[1}",
        "{\"a\":1]",
        "1 2",
        "01",
        "-01",
        "+1",
        ".5",
        "1.",
        "1e",
        "1e+",
        "-",
        "NaN",
        "Infinity",
        "1e400",
        "-1e400",
        "tru",
        "nul",
        "True",
        "'a'",
        "\"a",
        "\"\\x\"",
        "\"\\u12\"",
        "\"\\u12g4\"",
        "\"\\ud800\"",
        "\"\\ud800\\u0041\"",
        "\"\\udc00\"",
        "\"\n\"",
        "\"\x01\"",
        "\"\xC0\xAF\"",
        "\"\xED\xA0\x80\"",
        "\"\xF4\x90\x80\x80\"",
        "\"\x80\"",
        "\"\xE2\x82\"",
        "[] // no",
        "/**/1",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!parse_exact(bad[i], strlen(bad[i])), bad[i]);
    Test_Check(!parse_exact("1\0", 2) && !Com_JsonParse(NULL, 0),
               "a NUL after a value, or no text");

    Com_Json *broken = Com_JsonStringN("\xFF", 1);
    Test_Check(broken && !Com_JsonDump(broken, -1, NULL),
               "bytes that are not UTF-8 are not written");
    Com_JsonFree(broken);
}

static void numbers(Digest *digest, int variant) {
    static const struct {
        double value;
        const char *text;
    } known[] = {
        {0.0, "0.0"},       {-0.0, "-0.0"},
        {1.0, "1.0"},       {-1.5, "-1.5"},
        {0.1, "0.1"},       {1.0e-4, "0.0001"},
        {1.0e-5, "1e-05"},  {1.0e14, "100000000000000.0"},
        {1.0e15, "1e+15"},  {DBL_MAX, "1.7976931348623157e+308"},
        {INFINITY, "null"}, {NAN, "null"},
    };
    char out[32];
    for (size_t i = 0; i < sizeof known / sizeof known[0]; ++i) {
        Suite_Fill(out, sizeof out);
        Com_JsonFormatNumber(known[i].value, out, sizeof out);
        Test_Check(strcmp(out, known[i].text) == 0, known[i].text);
    }
    const double samples[] = {DBL_MIN,   DBL_TRUE_MIN,        -DBL_MAX,
                              1.0 / 3.0, 123456.789e-30,      (double)(variant + 1) / 7.0,
                              0x1p63,    9.999999999999999e14};
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; ++i) {
        Suite_Fill(out, sizeof out);
        Com_JsonFormatNumber(samples[i], out, sizeof out);
        Test_Check(strtod(out, NULL) == samples[i], "written digits read back as the same number");
        Digest_Bytes(digest, out, strlen(out) + 1);
    }
    char tiny[4];
    Com_JsonFormatNumber(123456.0, tiny, sizeof tiny);
    Test_Check(strcmp(tiny, "123") == 0, "a short buffer is cut and terminated");
}

/* depth containers inside one another, arrays or objects. */
static bool reads_nested(size_t depth, bool object) {
    const char *open = object ? "{\"k\":" : "[";
    const size_t width = strlen(open);
    const size_t length = depth * (width + 1) + (object ? 1 : 0);
    char *text = malloc(length);
    Test_Check(text != NULL, "memory for a deep text");
    size_t at = 0;
    for (size_t i = 0; i < depth * width; ++i)
        text[at++] = open[i % width];
    if (object)
        text[at++] = '0';
    for (size_t i = 0; i < depth; ++i)
        text[at++] = object ? '}' : ']';
    Com_Json *value = Com_JsonParse(text, length);
    free(text);
    const bool read = value != NULL;
    Com_JsonFree(value);
    return read;
}

static void depth(void) {
    for (int object = 0; object < 2; ++object) {
        Test_Check(reads_nested(COM_JSON_MAX_DEPTH - 1, object) &&
                       reads_nested(COM_JSON_MAX_DEPTH, object),
                   "nesting up to the limit reads");
        Test_Check(!reads_nested(COM_JSON_MAX_DEPTH + 1, object) && !reads_nested(100000, object),
                   "nesting past the limit is refused");
    }
    Com_Json *tree = Com_JsonArray();
    for (int level = 1; level < COM_JSON_MAX_DEPTH; ++level) {
        Com_Json *outer = Com_JsonArray();
        Test_Check(Com_JsonAppend(outer, tree), "one more level");
        tree = outer;
    }
    char *text = Com_JsonDump(tree, -1, NULL);
    Com_Json *copy = Com_JsonCopy(tree);
    Test_Check(text && copy, "a tree at the limit is written and copied");
    free(text);
    Com_JsonFree(copy);
    Com_Json *outer = Com_JsonArray();
    Test_Check(Com_JsonAppend(outer, tree), "a level past the limit");
    Test_Check(!Com_JsonDump(outer, -1, NULL) && !Com_JsonCopy(outer),
               "a tree past the limit is neither written nor copied");
    Com_JsonFree(outer);
}

uint64_t Scenario_Json(int variant) {
    Digest digest = Digest_Start();
    documents(&digest, variant);
    malformed();
    numbers(&digest, variant);
    depth();
    return digest.value;
}
