/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the native JSON documents (com_json.h). Text in memory only. */
#include "qcommon/com_json.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static Com_Json *parse(const char *text) { return Com_JsonParse(text, strlen(text)); }

static bool dumps(const Com_Json *value, int indent, const char *expected) {
    size_t length = 0;
    char *text = Com_JsonDump(value, indent, &length);
    const bool same = text && length == strlen(expected) && strcmp(text, expected) == 0;
    free(text);
    return same;
}

static void documents(void) {
    Com_Json *doc = parse("{\"w\": 20000, \"h\": 10984, \"odd\": [1337, 777], \"tall\": [419, 1999], \"w\": 20000}");
    Test_Check(Com_JsonGetInteger(Com_JsonMember(doc, "w")) == 20000 &&
                   Com_JsonGetInteger(Com_JsonAt(Com_JsonMember(doc, "tall"), 1)) == 1999,
               "sizes read back and a key given twice keeps its last value");
    Test_Check(dumps(doc, -1, "{\"h\":10984,\"odd\":[1337,777],\"tall\":[419,1999],\"w\":20000}"),
               "members are written in key order whatever order they were read in");
    Com_Json *copy = Com_JsonCopy(doc);
    Test_Check(dumps(copy, -1, "{\"h\":10984,\"odd\":[1337,777],\"tall\":[419,1999],\"w\":20000}"), "a copy is equal");
    Test_Check(Com_JsonSet(copy, "w", Com_JsonMember(copy, "w")) &&
                   Com_JsonGetInteger(Com_JsonMember(copy, "w")) == 20000,
               "a member set to itself stays");
    Com_JsonErase(copy, "odd");
    Com_JsonErase(copy, "tall");
    Test_Check(dumps(copy, 2, "{\n  \"h\": 10984,\n  \"w\": 20000\n}"), "the indented form");
    Test_Check(dumps(copy, COM_JSON_MAX_INDENT + 1, "") == false && !Com_JsonDump(copy, INT_MAX, NULL),
               "an indent past the limit is refused");
    Com_JsonFree(copy);
    Com_JsonFree(doc);
}

static void numbers(void) {
    char text[32];
    const double values[] = {1.0 / 984.0, 1.0 / 37.0, 20000.0 / 10984.0, 1337.0 / 777.0, 419.0 / 1999.0, 984.0, 37.0};
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) {
        Com_JsonFormatNumber(values[i], text, sizeof text);
        Test_Check(strtod(text, NULL) == values[i], "a rate or aspect reads back as the same double");
    }
    static const struct {
        double value;
        const char *text;
    } layouts[] = {{984.0, "984.0"},  {-0.0, "-0.0"},   {1e-4, "0.0001"}, {1e-5, "1e-05"}, {1e14, "100000000000000.0"},
                   {1e15, "1e+15"},   {1.5, "1.5"},     {NAN, "null"},    {INFINITY, "null"}};
    for (size_t i = 0; i < sizeof layouts / sizeof *layouts; ++i) {
        Com_JsonFormatNumber(layouts[i].value, text, sizeof text);
        Test_Check(strcmp(text, layouts[i].text) == 0, "the number layout");
    }
    Com_JsonFormatNumber(1.0, NULL, 0);

    Com_Json *doc = parse("[18446744073709551615, 18446744073709551616, -9223372036854775809, 1e300, -1e300]");
    Test_Check(Com_JsonType(Com_JsonAt(doc, 0)) == COM_JSON_UNSIGNED &&
                   Com_JsonType(Com_JsonAt(doc, 1)) == COM_JSON_FLOAT &&
                   Com_JsonType(Com_JsonAt(doc, 2)) == COM_JSON_FLOAT,
               "whole numbers past 64 bits become floats");
    Test_Check(Com_JsonGetInteger(Com_JsonAt(doc, 1)) == LLONG_MAX &&
                   Com_JsonGetInteger(Com_JsonAt(doc, 2)) == LLONG_MIN &&
                   Com_JsonGetInteger(Com_JsonAt(doc, 3)) == LLONG_MAX &&
                   Com_JsonGetInteger(Com_JsonAt(doc, 4)) == LLONG_MIN,
               "a float past the integer range stops at its end");
    Com_JsonFree(doc);
    Com_Json *nan = Com_JsonFloat(NAN);
    Test_Check(Com_JsonGetInteger(nan) == 0, "NaN is no integer");
    Com_JsonFree(nan);
}

static void refusals(void) {
    static const char *const bad[] = {
        "",           "{",         "[1,]",      "{\"a\":1,}", "01",           "1.",          "1e",        "1e999",
        "\"\\uD800\"", "\"\\uDC00\"", "\"\xC0\xAF\"", "\"\xED\xA0\x80\"", "\"a\nb\"", "\"\\q\"", "true false",
        "{\"a\" 1}",  "{1:2}",     "tru",       "\"open",      "[1}",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!parse(bad[i]), "malformed text is refused");
    Test_Check(!Com_JsonParse(NULL, 4) && !Com_JsonString(NULL) && !Com_JsonStringN(NULL, 4) && !Com_JsonJoin(NULL, "a"),
               "no text is refused");

    Com_Json *object = Com_JsonObject();
    Test_Check(!Com_JsonSet(object, NULL, Com_JsonNull()) && !Com_JsonSetN(object, NULL, 0, Com_JsonNull()) &&
                   !Com_JsonMember(object, NULL) && !Com_JsonMemberN(object, NULL, 0) &&
                   !Com_JsonContains(object, NULL) && Com_JsonSize(object) == 0,
               "no key is refused");
    Com_JsonErase(object, NULL);
    Com_JsonFree(object);

    Com_Json *escaped = parse("\xEF\xBB\xBF\"\\u0000\\uD83D\\uDE00\"");
    size_t length = 0;
    const char *bytes = Com_JsonGetString(escaped, &length);
    Test_Check(bytes && length == 5 && memcmp(bytes, "\0\xF0\x9F\x98\x80", 5) == 0,
               "a byte order mark, a NUL and a surrogate pair");
    Test_Check(dumps(escaped, -1, "\"\\u0000\xF0\x9F\x98\x80\""), "they are written back");
    Com_JsonFree(escaped);
    Com_Json *raw = Com_JsonString("\xFF");
    Test_Check(!Com_JsonDump(raw, -1, NULL), "a string that is not UTF-8 is not written");
    Com_JsonFree(raw);
}

/* depth arrays inside one another. */
static Com_Json *parse_nested(size_t depth) {
    char *text = malloc(depth * 2);
    Test_Check(text != NULL, "memory for the nested text");
    memset(text, '[', depth);
    memset(text + depth, ']', depth);
    Com_Json *value = Com_JsonParse(text, depth * 2);
    free(text);
    return value;
}

static void depth_limit(void) {
    Com_Json *deepest = parse_nested(COM_JSON_MAX_DEPTH);
    char *text = Com_JsonDump(deepest, -1, NULL);
    Com_Json *copy = Com_JsonCopy(deepest);
    Test_Check(deepest && text && copy, "the deepest tree is read, written and copied");
    free(text);
    Com_JsonFree(copy);
    Test_Check(!parse_nested(COM_JSON_MAX_DEPTH + 1) && !parse_nested(100000), "one level more is refused");

    Com_Json *over = Com_JsonArray();
    Test_Check(Com_JsonAppend(over, deepest), "a tree built past the limit");
    Test_Check(!Com_JsonDump(over, -1, NULL) && !Com_JsonCopy(over), "is neither written nor copied");
    Com_JsonFree(over);
}

static void paths(void) {
    char *joined = Com_JsonJoin("user", "mod.json");
    char *slashed = Com_JsonJoin("user/", "mod.json");
    char *alone = Com_JsonJoin("", "mod.json");
    Test_Check(joined && slashed && alone && strcmp(joined + 5, "mod.json") == 0 &&
                   strcmp(slashed, "user/mod.json") == 0 && strcmp(alone, "mod.json") == 0,
               "a directory and a leaf are joined by one separator");
    free(joined);
    free(slashed);
    free(alone);
}

int main(void) {
    documents();
    numbers();
    refusals();
    depth_limit();
    paths();
    return 0;
}
