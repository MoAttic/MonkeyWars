/* SPDX-License-Identifier: GPL-3.0-or-later */
/* No extern of the game gives a global another size than its definition. Android fortifies its
 * libc: a copy into an array that a header declares as one char stops the program. This reads every
 * source of code/game and refuses an extern of one value whose definition is an array, and an
 * extern of a plain number whose definition is a record, a pointer or a number of another width.
 *
 *   test_extern_sizes ROOT */
#include "qcommon/com_format.h"
#include "test_check.h"

#include <ctype.h>
#include <ftw.h>
#include <string.h>

enum { SOURCE_BYTES = 8 * 1024 * 1024, NAME_BYTES = 96, GLOBALS = 16384, STATEMENT = 4096 };

/** The widths of a global that is no plain number. */
enum { WIDTH_RECORD = 0, WIDTH_POINTER = -1 };

typedef struct {
    char name[NAME_BYTES];
    const char *path;
    int width; /* bytes of one element, or a WIDTH_ value */
    bool array;
} Global;

typedef struct {
    Global items[GLOBALS];
    int count;
} Table;

static Table externs, definitions;
static char source[SOURCE_BYTES];
static const char *source_path;
static char paths[4096][256];
static int path_count;

static const struct {
    const char *name;
    int width;
} plain[] = {{"char", 1},     {"s8", 1},    {"u8", 1},  {"int8_t", 1},   {"uint8_t", 1},
             {"bool", 1},     {"short", 2}, {"s16", 2}, {"u16", 2},      {"int16_t", 2},
             {"uint16_t", 2}, {"int", 4},   {"s32", 4}, {"u32", 4},      {"int32_t", 4},
             {"uint32_t", 4}, {"float", 4}, {"f32", 4}, {"unsigned", 4}, {"signed", 4},
             {"double", 8},   {"f64", 8},   {"s64", 8}, {"u64", 8},      {"int64_t", 8},
             {"uint64_t", 8}};

static bool is_word(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

/** Blanks comments, literals and preprocessor lines, so what stays is plain C. */
static void blank(char *text) {
    bool line_start = true;
    for (char *at = text; *at != '\0';) {
        if (line_start && *at == '#') {
            for (; *at != '\0' && *at != '\n'; at++) {
                const bool joined = *at == '\\' && at[1] == '\n';
                *at = ' ';
                if (joined)
                    *++at = ' ';
            }
        } else if (at[0] == '/' && at[1] == '/') {
            while (*at != '\0' && *at != '\n')
                *at++ = ' ';
        } else if (at[0] == '/' && at[1] == '*') {
            const char *end = strstr(at + 2, "*/");
            Test_Check(end != nullptr, "a comment ends");
            for (end += 2; at < end; at++)
                *at = ' ';
        } else if (*at == '"' || *at == '\'') {
            const char quote = *at;
            *at++ = ' ';
            while (*at != '\0' && *at != quote) {
                if (*at == '\\' && at[1] != '\0')
                    *at++ = ' ';
                *at++ = ' ';
            }
            if (*at != '\0')
                *at++ = ' ';
        } else {
            line_start = *at == '\n' || (line_start && isspace((unsigned char)*at));
            at++;
        }
    }
}

/** Keeps the declarator between start and end as a global of the named table. */
static void keep(Table *table, const char *start, const char *end, int width) {
    bool array = false, pointer = false;
    const char *name = nullptr;
    size_t length = 0;
    for (const char *at = start; at < end && !array;) {
        if (is_word(*at)) {
            const char *word = at;
            while (at < end && is_word(*at))
                at++;
            name = word;
            length = (size_t)(at - word);
            continue;
        }
        array = *at == '[';
        pointer = pointer || *at == '*';
        at++;
    }
    if (name == nullptr || isdigit((unsigned char)*name))
        return;
    Test_Check(table->count < GLOBALS && length < NAME_BYTES, "the globals fit");
    Global *kept = &table->items[table->count++];
    *kept = (Global){.path = source_path, .width = pointer ? WIDTH_POINTER : width, .array = array};
    Test_Check(Com_Format(kept->name, sizeof kept->name, "%.*s", (int)length, name), "a name fits");
}

/** The width of the type a statement starts with, or WIDTH_RECORD when it is no plain number. */
static int width_of(const char *statement) {
    int width = WIDTH_RECORD;
    for (const char *at = statement; *at != '\0' && *at != '*' && *at != '[' && *at != ',';) {
        if (!is_word(*at)) {
            at++;
            continue;
        }
        size_t length = 0;
        while (is_word(at[length]))
            length++;
        for (size_t i = 0; i < sizeof plain / sizeof *plain; i++) {
            /* The word after unsigned or signed tells the width. */
            if (strlen(plain[i].name) == length && strncmp(plain[i].name, at, length) == 0)
                width = plain[i].width;
        }
        at += length;
    }
    return width;
}

static bool starts(const char *statement, const char *word) {
    const size_t length = strlen(word);
    return strncmp(statement, word, length) == 0 && !is_word(statement[length]);
}

/** Reads one statement of file scope that ends before its initializer. */
static void judge(char *statement, bool record) {
    while (isspace((unsigned char)*statement))
        statement++;
    char *attribute = strstr(statement, "__attribute__");
    if (attribute != nullptr)
        *attribute = '\0';
    static const char *const skipped[] = {"typedef", "static", "_Static_assert", "static_assert",
                                          "constexpr"};
    for (size_t i = 0; i < sizeof skipped / sizeof *skipped; i++)
        if (starts(statement, skipped[i]))
            return;
    if (strpbrk(statement, "(") != nullptr) /* a function, or a pointer to one */
        return;
    /* long is 4 bytes on Windows and 8 elsewhere, so no width is given for it. */
    const bool outside = starts(statement, "extern");
    const int width =
        record || strstr(statement, "long ") != nullptr ? WIDTH_RECORD : width_of(statement);
    /* A type alone, such as struct Tuning, names no global. */
    int words = 0;
    for (const char *at = statement; *at != '\0' && *at != '[' && *at != ',';) {
        if (!is_word(*at)) {
            at++;
            continue;
        }
        words += strncmp(at, "struct", 6) != 0 && strncmp(at, "union", 5) != 0 &&
                 strncmp(at, "enum", 4) != 0;
        while (is_word(*at))
            at++;
    }
    if (words < (record ? 1 : 2))
        return;
    for (const char *at = statement; *at != '\0';) {
        const char *end = at + strcspn(at, ",");
        keep(outside ? &externs : &definitions, at, end, width);
        at = *end == ',' ? end + 1 : end;
    }
}

/** Past the brace that closes the one at text. */
static const char *past_braces(const char *text) {
    int depth = 0;
    for (; *text != '\0'; text++) {
        depth += *text == '{';
        depth -= *text == '}';
        if (depth == 0)
            return text + 1;
    }
    return text;
}

/** Reads the file scope of a source. */
static void read_scope(char *text) {
    blank(text);
    static char statement[STATEMENT];
    size_t length = 0;
    bool record = false;
    for (const char *at = text; *at != '\0';) {
        statement[length] = '\0';
        if (*at == '{' && strchr(statement, '(') == nullptr) { /* the body of a record type */
            at = past_braces(at);
            record = true;
            /* The tag of the record is no global. */
            const char *first = statement + strspn(statement, " \t\r\n");
            length = starts(first, "typedef") || starts(first, "static") ? length : 0;
        } else if (*at == '{') { /* the body of a function */
            at = past_braces(at);
            length = 0;
            record = false;
        } else if (*at == ';' || *at == '=') {
            judge(statement, record);
            while (*at != ';' && *at != '\0')
                at = *at == '{' ? past_braces(at) : at + 1;
            at += *at == ';';
            length = 0;
            record = false;
        } else {
            Test_Check(length + 1 < sizeof statement, "a declaration fits");
            statement[length++] = *at++;
        }
    }
}

static int read_source(const char *path, const struct stat *found, int kind, struct FTW *walk) {
    (void)found, (void)walk;
    const char *dot = strrchr(path, '.');
    if (kind != FTW_F || dot == nullptr || strstr(path, "/tests/") != nullptr ||
        strstr(path, "/TESTS/") != nullptr ||
        (strcmp(dot, ".c") != 0 && strcmp(dot, ".h") != 0 && strcmp(dot, ".H") != 0))
        return 0;
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, path);
    const size_t length = fread(source, 1, sizeof source - 1, file);
    Test_Check(!ferror(file) && length < sizeof source - 1 && fclose(file) == 0, path);
    source[length] = '\0';
    Test_Check(path_count < (int)(sizeof paths / sizeof *paths), "the paths fit");
    source_path = paths[path_count++];
    Test_Check(Com_Format(paths[path_count - 1], sizeof *paths, "%s", path), "a path fits");
    read_scope(source);
    return 0;
}

static int by_name(const void *a, const void *b) {
    return strcmp(((const Global *)a)->name, ((const Global *)b)->name);
}

static bool agrees(const Global *outside, const Global *defined) {
    if (outside->array || outside->width == WIDTH_RECORD)
        return true; /* an array names its own bounds, and the size of a named type is not in the
                        text */
    return outside->array == defined->array && outside->width == defined->width;
}

/** The externs that agree with none of the definitions of their name. */
static int disagreements(bool told) {
    int wrong = 0;
    qsort(definitions.items, (size_t)definitions.count, sizeof *definitions.items, by_name);
    for (int i = 0; i < externs.count; i++) {
        const Global *outside = &externs.items[i];
        const Global *first = bsearch(outside, definitions.items, (size_t)definitions.count,
                                      sizeof *definitions.items, by_name);
        if (first == nullptr)
            continue;
        while (first > definitions.items && by_name(first - 1, outside) == 0)
            first--;
        bool agreed = false;
        const Global *end = definitions.items + definitions.count;
        for (const Global *at = first; at < end && by_name(at, outside) == 0; at++)
            agreed = agreed || agrees(outside, at);
        wrong += !agreed;
        if (!agreed && told)
            (void)fprintf(stderr, "extern size: %s declares %s unlike its definition in %s\n",
                          outside->path, outside->name, first->path);
    }
    return wrong;
}

/** How many externs of a text disagree with its definitions. */
static int judged(const char *text) {
    static char copy[STATEMENT];
    Test_Check(Com_Format(copy, sizeof copy, "%s", text), "a case fits");
    externs.count = definitions.count = 0;
    source_path = "case";
    read_scope(copy);
    return disagreements(false);
}

static void check_cases(void) {
    Test_Check(judged("extern char g_a;\nu64 g_a[22528 / 8];\n") == 1, "one char for an array");
    Test_Check(judged("extern s32 g_a, g_b;\nint g_a; u32 g_b[2] = {1, 2};\n") == 1,
               "the second of a list");
    Test_Check(judged("extern char g_a;\nstruct Box { int x; };\nstruct Box g_a;\n") == 1,
               "one char for a record");
    Test_Check(judged("extern char g_a;\nfloat g_a = 1.0f;\n") == 1, "one char for a float");
    Test_Check(judged("extern void *g_a;\nvoid *g_a[3] = {0};\n") == 1, "one pointer for an array");
    Test_Check(judged("extern char g_a;\nstruct { int x; } g_a[] = {{1}};\n") == 1,
               "one char for unnamed records");
    Test_Check(
        judged("extern char g_a[];\nextern u64 g_b[4];\nchar g_a[] = \"a;b\";\nu64 g_b[4];\n") == 0,
        "arrays");
    Test_Check(
        judged("extern struct Box g_a;\nBox g_a;\nextern s32 g_b;\nunsigned int g_b = 3;\n") == 0,
        "the same size");
    Test_Check(judged("/* extern char g_a; */\n#define A extern char g_a;\nint g_a[2];\n") == 0,
               "comments and macros");
    Test_Check(judged("void f(void) { extern_(1); }\nstatic int g_a[2];\nextern char g_a;\n") == 0,
               "a static is another");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "the checkout is given");
    check_cases();
    externs.count = definitions.count = 0;
    char folder[4096];
    Test_Check(Com_Format(folder, sizeof folder, "%s/code/game", argv[1]), "the folder fits");
    Test_Check(nftw(folder, read_source, 16, FTW_PHYS) == 0, "the game sources are read");
    Test_Check(externs.count > 1000 && definitions.count > 1000,
               "the globals of the game are found");
    Test_Check(disagreements(true) == 0, "every extern has the size of its definition");
    return 0;
}
