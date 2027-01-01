/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_i18n.h"
#include "packaging/native/inst_letters.h"
#include "code/qcommon/com_utf8.h"
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MKDIR(path) mkdir(path, 0755) /* Windows builds map the two argument mkdir to rage_win_mkdir */
#define ARCHIVE 0x200000u
#define ARCHIVE_LIMIT 0x100000u
#define ARCHIVE_LANGUAGES 8u
#define FILE_LIMIT (8u << 20)
#define DEPTH_LIMIT 16

typedef struct {
    char *key, *value;
    InstI18nMark mark;
    bool has_mark;
} Entry;

typedef struct {
    char code[INST_I18N_CODE];
    char *name;
    Entry *entry;
    size_t count, capacity;
    bool dirty;
} Lang;

struct InstI18nSet {
    Lang *lang;
    size_t count, capacity;
};

static char *copy(const char *text)
{
    const size_t size = strlen(text) + 1;
    char *out = malloc(size);
    if (out) memcpy(out, text, size);
    return out;
}

InstI18nSet *inst_i18n_set_new(void)
{
    return calloc(1, sizeof(InstI18nSet));
}

static void lang_clear(Lang *lang)
{
    for (size_t i = 0; i < lang->count; ++i) {
        free(lang->entry[i].key);
        free(lang->entry[i].value);
    }
    free(lang->entry);
    free(lang->name);
    memset(lang, 0, sizeof *lang);
}

void inst_i18n_set_free(InstI18nSet *set)
{
    if (!set) return;
    for (size_t i = 0; i < set->count; ++i) lang_clear(&set->lang[i]);
    free(set->lang);
    free(set);
}

static bool ascii_alnum(char c)
{
    const bool lower = c >= 'a' && c <= 'z';
    const bool capital = c >= 'A' && c <= 'Z';
    const bool digit = c >= '0' && c <= '9';
    return lower || capital || digit;
}

bool inst_i18n_code_valid(const char *code)
{
    if (!code || !code[0] || strlen(code) >= INST_I18N_CODE) return false;
    size_t group = 0;
    for (const char *p = code;; ++p) {
        const char c = *p;
        if (ascii_alnum(c)) {
            if (++group > 8) return false;
        } else if (c == '-' || !c) {
            if (!group) return false;
            group = 0;
            if (!c) return true;
        } else {
            return false;
        }
    }
}

const char *inst_i18n_cart_code(const char *cart, size_t index)
{
    /* Read off the carts. The menu archive of EU Multi holds English, French and Italian in that order, the archive of
     * the plain EU and US carts English alone, and the German cart's German alone. Both European carts also keep
     * Spanish in the game text of their screen message overlay, outside the archive (see k_overlay), so Spanish is
     * their fourth language and is never an archive index. */
    static const char *const european[] = {"en", "fr", "it", "es"};
    if (!cart) return NULL;
    if (!strcmp(cart, "de")) return index == 0 ? "de" : NULL;
    if (!strcmp(cart, "us") || !strcmp(cart, "us-rev1")) return index == 0 ? "en" : NULL;
    if (!strcmp(cart, "eu") || !strcmp(cart, "eu-x"))
        return index < sizeof european / sizeof european[0] ? european[index] : NULL;
    return NULL;
}

static const char *default_name(const char *code)
{
    static const struct { const char *code, *name; } known[] = {
        {"en", "ENGLISH"}, {"fr", "FRANCAIS"}, {"it", "ITALIANO"}, {"es", "ESPANOL"}, {"de", "DEUTSCH"}};
    for (size_t i = 0; i < sizeof known / sizeof known[0]; ++i)
        if (!strcmp(code, known[i].code)) return known[i].name;
    return NULL;
}

static char *upper(const char *code)
{
    char *out = copy(code);
    for (char *p = out; p && *p; ++p)
        if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 'a' + 'A');
    return out;
}

/* A string is named by its English text with the ASCII letters upper case: the US cart keeps some capitals as lower case
 * glyph codes ("GO baCK"), which the other carts write as capitals. */
static int ci_cmp(const char *a, const char *b)
{
    for (;; ++a, ++b) {
        const int x = *a >= 'a' && *a <= 'z' ? *a - 'a' + 'A' : (unsigned char)*a;
        const int y = *b >= 'a' && *b <= 'z' ? *b - 'a' + 'A' : (unsigned char)*b;
        if (x != y || !x) return x - y;
    }
}

static void fold(char *text)
{
    for (; text && *text; ++text)
        if (*text >= 'a' && *text <= 'z') *text = (char)(*text - 'a' + 'A');
}

static Lang *lang_find(const InstI18nSet *set, const char *code)
{
    for (size_t i = 0; set && code && i < set->count; ++i)
        if (!strcmp(set->lang[i].code, code)) return &set->lang[i];
    return NULL;
}

static Lang *lang_make(InstI18nSet *set, const char *code, const char *name)
{
    Lang *found = lang_find(set, code);
    if (found) return found;
    if (!inst_i18n_code_valid(code)) return NULL;
    if (set->count == set->capacity) {
        const size_t capacity = set->capacity ? set->capacity * 2 : 8;
        Lang *grown = realloc(set->lang, capacity * sizeof *grown);
        if (!grown) return NULL;
        set->lang = grown;
        set->capacity = capacity;
    }
    Lang *lang = &set->lang[set->count];
    memset(lang, 0, sizeof *lang);
    snprintf(lang->code, sizeof lang->code, "%s", code);
    const char *known = name ? name : default_name(code);
    lang->name = known ? copy(known) : upper(code);
    if (!lang->name) return NULL;
    ++set->count;
    return lang;
}

static Entry *lang_entry(const Lang *lang, const char *key)
{
    for (size_t i = 0; i < lang->count; ++i)
        if (!ci_cmp(lang->entry[i].key, key)) return &lang->entry[i];
    return NULL;
}

/* 1 when the string is new or replaced, 0 when the held one stands, -1 without memory. */
static int lang_put(Lang *lang, const char *key, const char *value, const InstI18nMark *mark, bool replace)
{
    Entry *held = lang_entry(lang, key);
    if (held && !replace) return 0;
    char *text = copy(value);
    if (!text) return -1;
    if (held) {
        free(held->value);
        held->value = text;
        held->has_mark = mark != NULL;
        if (mark) held->mark = *mark;
        return 1;
    }
    if (lang->count == lang->capacity) {
        const size_t capacity = lang->capacity ? lang->capacity * 2 : 256;
        Entry *grown = realloc(lang->entry, capacity * sizeof *grown);
        if (!grown) {
            free(text);
            return -1;
        }
        lang->entry = grown;
        lang->capacity = capacity;
    }
    Entry *entry = &lang->entry[lang->count];
    memset(entry, 0, sizeof *entry);
    entry->key = copy(key);
    fold(entry->key);
    entry->value = text;
    if (!entry->key) {
        free(text);
        return -1;
    }
    entry->has_mark = mark != NULL;
    if (mark) entry->mark = *mark;
    ++lang->count;
    return 1;
}

/* ---- reading a file ---- */

typedef struct {
    const char *p, *end;
    bool bad, oom;
} Cursor;

static bool json_blank(char c)
{
    const bool line = c == '\n' || c == '\r';
    return line || c == ' ' || c == '\t';
}

static void blanks(Cursor *c)
{
    while (c->p < c->end && json_blank(*c->p)) ++c->p;
}

static bool take(Cursor *c, char ch)
{
    blanks(c);
    if (c->p < c->end && *c->p == ch) {
        ++c->p;
        return true;
    }
    return false;
}

static int hex4(Cursor *c)
{
    if (c->end - c->p < 4) return -1;
    int value = 0;
    for (int i = 0; i < 4; ++i) {
        const char h = *c->p++;
        value <<= 4;
        if (h >= '0' && h <= '9') value |= h - '0';
        else if (h >= 'a' && h <= 'f') value |= h - 'a' + 10;
        else if (h >= 'A' && h <= 'F') value |= h - 'A' + 10;
        else return -1;
    }
    return value;
}

/* Appends the character of a \u escape, joining a surrogate pair. False when it is malformed. */
static bool put_code_point(Cursor *c, char *out, size_t *n)
{
    int code = hex4(c);
    if (code < 0) return false;
    if (code >= 0xd800 && code < 0xdc00) {
        if (c->end - c->p < 2 || c->p[0] != '\\' || c->p[1] != 'u') return false;
        c->p += 2;
        const int low = hex4(c);
        if (low < 0xdc00 || low > 0xdfff) return false;
        code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
    } else if (code >= 0xdc00 && code < 0xe000) {
        return false;
    }
    *n += Com_Utf8Put((uint32_t)code, out + *n);
    return true;
}

/* Appends what the escape after a backslash names. False when it is malformed. */
static bool put_escape(Cursor *c, char *out, size_t *n)
{
    char ch = *c->p++;
    switch (ch) {
    case 'b': ch = '\b'; break;
    case 'f': ch = '\f'; break;
    case 'n': ch = '\n'; break;
    case 'r': ch = '\r'; break;
    case 't': ch = '\t'; break;
    case 'u': return put_code_point(c, out, n);
    case '"': case '\\': case '/': break;
    default: return false;
    }
    out[(*n)++] = ch;
    return true;
}

/* A JSON string as the bytes it names. NULL when it is malformed or memory is out. */
static char *read_string(Cursor *c)
{
    if (!take(c, '"')) {
        c->bad = true;
        return NULL;
    }
    char *out = malloc((size_t)(c->end - c->p) + 1);
    if (!out) {
        c->oom = c->bad = true;
        return NULL;
    }
    size_t n = 0;
    while (c->p < c->end && *c->p != '"') {
        char ch = *c->p++;
        if (ch != '\\') {
            out[n++] = ch;
            continue;
        }
        if (c->p >= c->end) break;
        if (!put_escape(c, out, &n)) goto fail;
    }
    if (c->p >= c->end) goto fail;
    ++c->p;
    out[n] = '\0';
    return out;
fail:
    free(out);
    c->bad = true;
    return NULL;
}

static bool number_char(char c)
{
    const bool digit = c >= '0' && c <= '9';
    return digit || c == '-' || c == '.';
}

static bool read_number(Cursor *c, int *out)
{
    blanks(c);
    char text[24];
    size_t n = 0;
    while (c->p < c->end && n < sizeof text - 1 && number_char(*c->p))
        text[n++] = *c->p++;
    text[n] = '\0';
    if (!n) {
        c->bad = true;
        return false;
    }
    errno = 0;
    const long value = strtol(text, NULL, 10);
    if (errno || value < INT_MIN || value > INT_MAX) {
        c->bad = true;
        return false;
    }
    *out = (int)value;
    return true;
}

static void skip_value(Cursor *c, int depth);

/* Skips the members of an object or an array whose opening bracket is at the cursor. */
static void skip_members(Cursor *c, int depth)
{
    const char close = *c->p == '{' ? '}' : ']';
    ++c->p;
    if (take(c, close)) return;
    do {
        if (close == '}') {
            free(read_string(c));
            if (!take(c, ':')) c->bad = true;
        }
        skip_value(c, depth + 1);
    } while (!c->bad && take(c, ','));
    if (!take(c, close)) c->bad = true;
}

/* True for a character that ends a number or a literal. */
static bool ends_scalar(char c)
{
    const bool punctuation = c == ',' || c == '}' || c == ']';
    return punctuation || json_blank(c);
}

static void skip_value(Cursor *c, int depth)
{
    blanks(c);
    if (c->bad || depth > DEPTH_LIMIT || c->p >= c->end) {
        c->bad = true;
        return;
    }
    if (*c->p == '"') {
        free(read_string(c));
    } else if (*c->p == '{' || *c->p == '[') {
        skip_members(c, depth);
    } else {
        while (c->p < c->end && !ends_scalar(*c->p))
            ++c->p;
    }
}

/* The number of a mark a member names, or NULL. */
static int *mark_number(InstI18nMark *mark, const char *name)
{
    if (!strcmp(name, "glyph")) return &mark->glyph;
    if (!strcmp(name, "from")) return &mark->from;
    if (!strcmp(name, "to")) return &mark->to;
    if (!strcmp(name, "word_from")) return &mark->word_from;
    if (!strcmp(name, "word_to")) return &mark->word_to;
    return NULL;
}

static void read_mark(Cursor *c, InstI18nMark *mark)
{
    memset(mark, 0, sizeof *mark);
    if (!take(c, '{')) {
        c->bad = true;
        return;
    }
    if (take(c, '}')) return;
    do {
        char *name = read_string(c);
        if (!name || !take(c, ':')) {
            free(name);
            c->bad = true;
            return;
        }
        int *number = mark_number(mark, name);
        if (number) {
            read_number(c, number);
        } else if (!strcmp(name, "key_word")) {
            char *word = read_string(c);
            if (word) snprintf(mark->key_word, sizeof mark->key_word, "%s", word);
            free(word);
        } else {
            skip_value(c, 1);
        }
        free(name);
    } while (!c->bad && take(c, ','));
    if (!take(c, '}')) c->bad = true;
}

/* Reads the members of a "strings" object into lang. */
static void read_strings(Cursor *c, Lang *lang)
{
    if (!take(c, '{')) {
        c->bad = true;
        return;
    }
    if (take(c, '}')) return;
    do {
        char *key = read_string(c);
        char *value = NULL;
        if (key && take(c, ':')) value = read_string(c);
        else c->bad = true;
        const bool named = key && value && key[0];
        if (named && lang_put(lang, key, value, NULL, true) < 0) c->oom = c->bad = true;
        free(key);
        free(value);
    } while (!c->bad && take(c, ','));
    if (!take(c, '}')) c->bad = true;
}

static void read_marks(Cursor *c, Lang *lang)
{
    if (!take(c, '{')) {
        c->bad = true;
        return;
    }
    if (take(c, '}')) return;
    do {
        char *key = read_string(c);
        InstI18nMark mark = {0};
        if (key && take(c, ':')) read_mark(c, &mark);
        else c->bad = true;
        if (!c->bad && key[0] && lang_put(lang, key, "", &mark, true) < 0) c->oom = c->bad = true;
        free(key);
    } while (!c->bad && take(c, ','));
    if (!take(c, '}')) c->bad = true;
}

static bool read_document(Cursor *c, Lang *strings, Lang *marks, char **name)
{
    if (!take(c, '{')) return false;
    if (take(c, '}')) return true;
    do {
        char *member = read_string(c);
        if (!member || !take(c, ':')) {
            free(member);
            return false;
        }
        if (!strcmp(member, "strings")) {
            read_strings(c, strings);
        } else if (!strcmp(member, "marks")) {
            read_marks(c, marks);
        } else if (!strcmp(member, "name")) {
            free(*name);
            *name = read_string(c);
        } else {
            skip_value(c, 0);
        }
        free(member);
    } while (!c->bad && take(c, ','));
    return !c->bad && take(c, '}');
}

/* Puts the marks of a file on the strings it holds. */
static void join_marks(Lang *strings, const Lang *marks)
{
    for (size_t i = 0; i < marks->count; ++i) {
        Entry *held = lang_entry(strings, marks->entry[i].key);
        if (held) {
            held->has_mark = true;
            held->mark = marks->entry[i].mark;
        }
    }
}

/* Puts the strings and the name of a read file into its language. 0, or -1 without memory. */
static int take_file(InstI18nSet *set, const char *code, const char *name, const Lang *strings, bool override)
{
    Lang *lang = lang_make(set, code, name);
    int rc = lang ? 0 : -1;
    for (size_t i = 0; lang && i < strings->count; ++i)
        if (lang_put(lang, strings->entry[i].key, strings->entry[i].value,
                     strings->entry[i].has_mark ? &strings->entry[i].mark : NULL, override) < 0)
            rc = -1;
    const bool named = lang && name && name[0];
    if (named && override) {
        char *renamed = copy(name);
        if (renamed) {
            free(lang->name);
            lang->name = renamed;
        }
    }
    return rc;
}

/* 0 read, 1 skipped as damaged, -1 without memory. */
static int load_file(InstI18nSet *set, const char *path, const char *code, bool override)
{
    FILE *file = fopen(path, "rb");
    if (!file) return 1;
    char *bytes = malloc(FILE_LIMIT + 1u);
    if (!bytes) {
        fclose(file);
        return -1;
    }
    const size_t size = fread(bytes, 1, FILE_LIMIT + 1u, file);
    fclose(file);
    int rc = 1;
    Lang strings = {0}, marks = {0};
    char *name = NULL;
    Cursor cursor = {bytes, bytes + size, false, false};
    if (size <= FILE_LIMIT && read_document(&cursor, &strings, &marks, &name)) {
        join_marks(&strings, &marks);
        rc = take_file(set, code, name, &strings, override);
    } else if (cursor.oom) {
        rc = -1;
    }
    lang_clear(&strings);
    lang_clear(&marks);
    free(name);
    free(bytes);
    return rc;
}

int inst_i18n_set_load(InstI18nSet *set, const char *dir, bool override, size_t *skipped)
{
    DIR *folder = opendir(dir);
    if (!folder) return 0;
    int rc = 0;
    for (struct dirent *entry; rc == 0 && (entry = readdir(folder));) {
        const size_t length = strlen(entry->d_name);
        if (length < 6 || strcmp(entry->d_name + length - 5, ".json")) continue;
        char code[INST_I18N_CODE];
        if (length - 5 >= sizeof code) {
            if (skipped) ++*skipped;
            continue;
        }
        memcpy(code, entry->d_name, length - 5);
        code[length - 5] = '\0';
        char path[1024];
        if (!inst_i18n_code_valid(code) || snprintf(path, sizeof path, "%s/%s", dir, entry->d_name) >= (int)sizeof path) {
            if (skipped) ++*skipped;
            continue;
        }
        const int loaded = load_file(set, path, code, override);
        if (loaded < 0) rc = -1;
        else if (loaded && skipped) ++*skipped;
    }
    closedir(folder);
    return rc;
}

/* ---- writing a file ---- */

static void put_string(FILE *file, const char *text)
{
    fputc('"', file);
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        if (*p == '"' || *p == '\\') fprintf(file, "\\%c", *p);
        else if (*p == '\n') fputs("\\n", file);
        else if (*p == '\r') fputs("\\r", file);
        else if (*p == '\t') fputs("\\t", file);
        else if (*p < 0x20 || *p == 0x7f) fprintf(file, "\\u%04x", *p);
        else fputc(*p, file);
    }
    fputc('"', file);
}

static int write_lang(const Lang *lang, const char *dir)
{
    char path[1024], temporary[1040];
    if (snprintf(path, sizeof path, "%s/%s.json", dir, lang->code) >= (int)sizeof path ||
        snprintf(temporary, sizeof temporary, "%s.tmp", path) >= (int)sizeof temporary)
        return -1;
    FILE *file = fopen(temporary, "wb");
    if (!file) return -1;
    fprintf(file, "{\n  \"language\": \"%s\",\n  \"name\": ", lang->code);
    put_string(file, lang->name);
    fputs(",\n  \"strings\": {", file);
    for (size_t i = 0; i < lang->count; ++i) {
        fputs(i ? ",\n    " : "\n    ", file);
        put_string(file, lang->entry[i].key);
        fputs(": ", file);
        put_string(file, lang->entry[i].value);
    }
    fputs(lang->count ? "\n  }" : "}", file);
    bool first = true;
    for (size_t i = 0; i < lang->count; ++i) {
        const Entry *entry = &lang->entry[i];
        if (!entry->has_mark) continue;
        fputs(first ? ",\n  \"marks\": {\n    " : ",\n    ", file);
        first = false;
        put_string(file, entry->key);
        fprintf(file, ": {\"glyph\": %d, \"from\": %d, \"to\": %d, \"word_from\": %d, \"word_to\": %d",
                entry->mark.glyph, entry->mark.from, entry->mark.to, entry->mark.word_from, entry->mark.word_to);
        if (entry->mark.key_word[0]) {
            fputs(", \"key_word\": ", file);
            put_string(file, entry->mark.key_word);
        }
        fputc('}', file);
    }
    fputs(first ? "\n}\n" : "\n  }\n}\n", file);
    const int bad = ferror(file) | fclose(file);
    if (bad) {
        unlink(temporary);
        return -1;
    }
#ifdef _WIN32
    remove(path);
#endif
    if (rename(temporary, path)) {
        unlink(temporary);
        return -1;
    }
    return 0;
}

int inst_i18n_set_write(InstI18nSet *set, const char *dir)
{
    bool any = false;
    for (size_t i = 0; i < set->count; ++i) any |= set->lang[i].dirty;
    if (!any) return 0;
    if (MKDIR(dir) && errno != EEXIST) return -1;
    for (size_t i = 0; i < set->count; ++i) {
        if (!set->lang[i].dirty) continue;
        if (write_lang(&set->lang[i], dir)) return -1;
        set->lang[i].dirty = false;
    }
    return 0;
}

/* ---- extracting a cart ---- */

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

typedef struct {
    char *bytes;
    const char **text;
    size_t count;
} Table;

static void table_clear(Table *table)
{
    free(table->text);
    free(table->bytes);
    memset(table, 0, sizeof *table);
}

static bool table_read(InstI18nRead read, void *context, size_t strings, size_t first, size_t last, size_t count,
                       Table *table)
{
    if (first >= last || !count || count > last - first) return false;
    table->bytes = malloc(last - first);
    table->text = calloc(count, sizeof table->text[0]);
    if (!table->bytes || !table->text || read(context, ARCHIVE + strings + first, table->bytes, last - first)) return false;
    const char *next = table->bytes, *end = table->bytes + (last - first);
    for (size_t i = 0; i < count; ++i) {
        const char *zero = memchr(next, '\0', (size_t)(end - next));
        if (!zero) return false;
        table->text[i] = next;
        next = zero + 1;
    }
    table->count = count;
    return true;
}

/* A string the cartridges keep outside the archive: the Expansion Pak screen's prompt. */
static const char *resident_text(const char *code)
{
    if (!strcmp(code, "en"))
        return "PRESS ANY BUTTON";
    if (!strcmp(code, "fr"))
        return "APPUYEZ SUR UN BOUTON";
    return !strcmp(code, "it") ? "PREMI UN BOTTONE" : NULL;
}

/* The game text of the screen message overlay, which the European carts keep in English and Spanish outside the menu
 * archive. Each block is the run of NUL separated strings from the first string to the last ("edit"), the same strings
 * in the same order in both languages, so the English text of a string names its Spanish. Read off the Europe (Multi)
 * and Europe carts, whose overlays differ by 0xb000 bytes. */
static const struct {
    const char *cart;
    size_t english, english_size, spanish, spanish_size;
} k_overlay[] = {
    {"eu-x", 0x1564e0, 0x2100, 0x16431c, 0x24f4},
    {"eu", 0x1614e0, 0x2100, 0x16f31c, 0x24f4},
};

/* The non empty strings of a block, in order. NULL when the block does not read. */
static char *overlay_read(InstI18nRead read, void *context, size_t offset, size_t size, const char ***text, size_t *count)
{
    char *bytes = malloc(size);
    if (!bytes || read(context, offset, bytes, size)) {
        free(bytes);
        return NULL;
    }
    const char **found = calloc(size / 2 + 1, sizeof *found);
    if (!found) {
        free(bytes);
        return NULL;
    }
    size_t n = 0;
    for (size_t at = 0; at < size;) {
        if (!bytes[at]) {
            ++at;
            continue;
        }
        const char *zero = memchr(bytes + at, '\0', size - at);
        if (!zero) break; /* a string the block does not end is no string */
        found[n++] = bytes + at;
        at = (size_t)(zero - bytes) + 1;
    }
    *text = found;
    *count = n;
    return bytes;
}

/* A cartridge string as UTF-8. NULL without memory. The places of its mark move with its letters. */
static char *letters(const char *language, const char *line, InstI18nMark *mark)
{
    int *const places[] = {&mark->from, &mark->to, &mark->word_from, &mark->word_to};
    const size_t size = strlen(line);
    char *out = malloc(size * INST_LETTERS_GROWTH + 1);
    if (out)
        out[inst_letters_utf8(language, (const uint8_t *)line, size, out, places, sizeof places / sizeof places[0])] = '\0';
    return out;
}

/* Adds a cartridge string the language does not hold yet and counts it. The key is a string of the language base. 0, or -1 without
 * memory. */
static int add_fresh(Lang *lang, const char *base, const char *key, const char *value, const InstI18nMark *mark, size_t *fresh)
{
    InstI18nMark moved = mark ? *mark : (InstI18nMark){0}, unmarked = {0};
    char *name = letters(base, key, &unmarked), *text = letters(lang->code, value, &moved);
    int put = -1; /* out of memory */
    if (name && text) put = lang_put(lang, name, text, mark ? &moved : NULL, false);
    free(name);
    free(text);
    if (put < 0) return -1;
    if (put) {
        lang->dirty = true;
        ++*fresh;
    }
    return 0;
}

/* Adds the Spanish of the overlay, keyed by the English text of the same position. A cart without the overlay, a block
 * that does not read, or blocks that do not pair string for string leave Spanish out and are no error. -1 only on a
 * memory failure. */
static int extract_overlay(InstI18nSet *set, const char *cart, InstI18nRead read, void *context, size_t *fresh)
{
    for (size_t i = 0; i < sizeof k_overlay / sizeof k_overlay[0]; ++i) {
        if (strcmp(k_overlay[i].cart, cart)) continue;
        const char **english = NULL, **spanish = NULL;
        size_t english_count = 0, spanish_count = 0;
        char *english_bytes = overlay_read(read, context, k_overlay[i].english, k_overlay[i].english_size, &english,
                                           &english_count);
        char *spanish_bytes = english_bytes ? overlay_read(read, context, k_overlay[i].spanish,
                                                           k_overlay[i].spanish_size, &spanish, &spanish_count) : NULL;
        int rc = 0;
        if (spanish_bytes && english_count && english_count == spanish_count) {
            Lang *lang = lang_make(set, "es", NULL);
            if (!lang) rc = -1;
            for (size_t s = 0; lang && s < english_count; ++s)
                if (add_fresh(lang, "en", english[s], spanish[s], NULL, fresh) < 0) rc = -1;
        }
        free(english);
        free(spanish);
        free(english_bytes);
        free(spanish_bytes);
        return rc;
    }
    return 0;
}

/* One extraction from the menu archive: its cartridge, its readers and its string directory. */
typedef struct {
    const char *cart;
    InstI18nRead read;
    void *context;
    InstI18nMarkFind find;
    void *find_context;
    uint8_t entries[ARCHIVE_LANGUAGES * 8];
    size_t index, index_size, strings, strings_size;
} Archive;

/* Reads the archive's header and its language directory. */
static bool archive_open(Archive *a)
{
    uint8_t header[84];
    if (a->read(a->context, ARCHIVE, header, sizeof header)) return false;
    a->index = be32(header + 32);
    a->index_size = be32(header + 36);
    a->strings = be32(header + 40);
    a->strings_size = be32(header + 44);
    const bool size_ok = a->index_size && !(a->index_size % 8) && a->index_size <= sizeof a->entries;
    const bool strings_ok = a->strings <= ARCHIVE_LIMIT && a->strings_size <= ARCHIVE_LIMIT - a->strings;
    if (!size_ok || a->index > ARCHIVE_LIMIT || !strings_ok) return false;
    return !a->read(a->context, ARCHIVE + a->index, a->entries, a->index_size);
}

/* Reads the string table of one language. */
static bool archive_table(const Archive *a, size_t language, Table *table)
{
    const size_t first = be32(a->entries + language * 8), count = be32(a->entries + language * 8 + 4);
    const size_t last =
        language + 1 < a->index_size / 8 ? be32(a->entries + (language + 1) * 8) : a->strings_size;
    if (last > a->strings_size) return false;
    return table_read(a->read, a->context, a->strings, first, last, count, table);
}

/* Adds the strings of one language, keyed by the English table. 0, or -1 without memory. */
static int add_language(InstI18nSet *set, const Archive *a, size_t language, const char *code, const Table *base,
                        const Table *table, size_t *fresh)
{
    Lang *lang = lang_make(set, code, NULL);
    if (!lang) return -1;
    int rc = 0;
    const char *const own = inst_i18n_cart_code(a->cart, 0); /* the language of the base table */
    for (size_t i = 0; i < table->count; ++i) {
        const char *key = base->text[i];
        if (!key[0] || !table->text[i][0]) continue;
        InstI18nMark mark;
        const bool marked = a->find && a->find(a->find_context, a->cart, (int)language, (int)i, &mark);
        if (add_fresh(lang, own, key, table->text[i], marked ? &mark : NULL, fresh) < 0) rc = -1;
    }
    const char *resident = resident_text(code);
    if (resident && add_fresh(lang, "en", "PRESS ANY BUTTON", resident, NULL, fresh) < 0) rc = -1;
    return rc;
}

/* Adds every language of the archive. 0, or -1 without memory or an English table. */
static int add_languages(InstI18nSet *set, const Archive *a, size_t *fresh)
{
    Table base = {0};
    int rc = 0;
    for (size_t language = 0; rc == 0 && language < a->index_size / 8; ++language) {
        const char *code = inst_i18n_cart_code(a->cart, language);
        if (!code || !strcmp(code, "es")) break; /* Spanish is read from the overlay, never from the archive */
        Table table = {0};
        if (!archive_table(a, language, &table)) {
            table_clear(&table);
            rc = language ? 0 : -1; /* a language that does not read is left out, English must read */
            if (language) continue;
            break;
        }
        if (!language) base = table;
        else if (table.count != base.count) {
            table_clear(&table);
            continue;
        }
        if (add_language(set, a, language, code, &base, &table, fresh) < 0) rc = -1;
        if (language) table_clear(&table);
    }
    table_clear(&base);
    return rc;
}

int inst_i18n_extract(InstI18nSet *set, const char *cart, InstI18nRead read, void *context, InstI18nMarkFind find,
                      void *find_context, size_t *added)
{
    size_t fresh = 0;
    if (added) *added = 0;
    if (!set || !cart || !read) return -1;
    Archive a = {.cart = cart, .read = read, .context = context, .find = find, .find_context = find_context};
    if (!archive_open(&a)) return -1;
    int rc = add_languages(set, &a, &fresh);
    if (rc == 0) rc = extract_overlay(set, cart, read, context, &fresh);
    if (added) *added = fresh;
    return rc;
}

/* ---- the set ---- */

size_t inst_i18n_set_count(const InstI18nSet *set) { return set ? set->count : 0; }

const char *inst_i18n_set_code(const InstI18nSet *set, size_t index)
{
    return set && index < set->count ? set->lang[index].code : NULL;
}

const char *inst_i18n_set_name(const InstI18nSet *set, const char *code)
{
    const Lang *lang = lang_find(set, code);
    return lang ? lang->name : NULL;
}

size_t inst_i18n_set_size(const InstI18nSet *set, const char *code)
{
    const Lang *lang = lang_find(set, code);
    return lang ? lang->count : 0;
}

const char *inst_i18n_set_get(const InstI18nSet *set, const char *code, const char *key)
{
    const Lang *lang = lang_find(set, code);
    const Entry *entry = lang && key ? lang_entry(lang, key) : NULL;
    return entry ? entry->value : NULL;
}

/* ---- the locale of a running cartridge ---- */

typedef struct {
    const Lang *lang;
    const Entry **by_id;
} Shown;

struct InstI18nLocale {
    InstI18nSet *set;
    char **keys;
    size_t key_count;
    Shown *shown;
    size_t count;
};

static int by_key(const void *a, const void *b)
{
    return strcmp((*(const Entry *const *)a)->key, (*(const Entry *const *)b)->key);
}

static int by_language(const void *a, const void *b)
{
    const char *x = ((const Shown *)a)->lang->code, *y = ((const Shown *)b)->lang->code;
    if (!strcmp(x, "en")) return strcmp(y, "en") ? -1 : 0;
    if (!strcmp(y, "en")) return 1;
    return strcmp(x, y);
}

void inst_i18n_locale_free(InstI18nLocale *locale)
{
    if (!locale) return;
    for (size_t i = 0; i < locale->count; ++i) free(locale->shown[i].by_id);
    for (size_t i = 0; i < locale->key_count; ++i) free(locale->keys[i]);
    free(locale->shown);
    free(locale->keys);
    inst_i18n_set_free(locale->set);
    free(locale);
}

/* The entry of a language for each key, and how many keys it holds. NULL without memory. */
static const Entry **match_keys(const Lang *lang, char *const *keys, size_t count, size_t *matched)
{
    const Entry **sorted = calloc(lang->count ? lang->count : 1, sizeof *sorted);
    const Entry **by_id = calloc(count ? count : 1, sizeof *by_id);
    if (!sorted || !by_id) {
        free(sorted);
        free(by_id);
        return NULL;
    }
    for (size_t i = 0; i < lang->count; ++i) sorted[i] = &lang->entry[i];
    qsort(sorted, lang->count, sizeof *sorted, by_key);
    *matched = 0;
    for (size_t i = 0; i < count; ++i) {
        char *folded = copy(keys[i]);
        if (!folded) {
            free(sorted);
            free(by_id);
            return NULL;
        }
        fold(folded);
        const Entry probe = {.key = folded};
        const Entry *probe_pointer = &probe;
        const Entry *const *hit = lang->count && folded[0] ?
            bsearch(&probe_pointer, sorted, lang->count, sizeof *sorted, by_key) : NULL;
        free(folded);
        by_id[i] = hit ? *hit : NULL;
        *matched += hit != NULL;
    }
    free(sorted);
    return by_id;
}

InstI18nLocale *inst_i18n_locale_new(InstI18nSet *set, const char *const *keys, size_t count)
{
    InstI18nLocale *locale = calloc(1, sizeof *locale);
    if (!locale) {
        inst_i18n_set_free(set);
        return NULL;
    }
    locale->set = set;
    locale->keys = calloc(count ? count : 1, sizeof *locale->keys);
    locale->shown = calloc(set->count ? set->count : 1, sizeof *locale->shown);
    if (!locale->keys || !locale->shown) goto fail;
    for (size_t i = 0; i < count; ++i) {
        locale->keys[i] = copy(keys[i] ? keys[i] : "");
        if (!locale->keys[i]) goto fail;
        ++locale->key_count;
    }
    for (size_t l = 0; l < set->count; ++l) {
        const Lang *lang = &set->lang[l];
        size_t matched = 0;
        const Entry **by_id = match_keys(lang, locale->keys, count, &matched);
        if (!by_id) goto fail;
        if (!matched) {
            free(by_id);
            continue;
        }
        locale->shown[locale->count].lang = lang;
        locale->shown[locale->count].by_id = by_id;
        ++locale->count;
    }
    qsort(locale->shown, locale->count, sizeof *locale->shown, by_language);
    return locale;
fail:
    inst_i18n_locale_free(locale);
    return NULL;
}

size_t inst_i18n_locale_count(const InstI18nLocale *locale) { return locale ? locale->count : 0; }

const char *inst_i18n_locale_code(const InstI18nLocale *locale, size_t index)
{
    return locale && index < locale->count ? locale->shown[index].lang->code : NULL;
}

const char *inst_i18n_locale_name(const InstI18nLocale *locale, size_t index)
{
    return locale && index < locale->count ? locale->shown[index].lang->name : NULL;
}

static const Shown *shown_find(const InstI18nLocale *locale, const char *code)
{
    for (size_t i = 0; locale && code && i < locale->count; ++i)
        if (!strcmp(locale->shown[i].lang->code, code)) return &locale->shown[i];
    return NULL;
}

static void serve(const Entry *entry, InstI18nString *out)
{
    out->text = entry->value;
    out->has_mark = entry->has_mark;
    if (entry->has_mark) out->mark = entry->mark;
}

bool inst_i18n_translate(const InstI18nLocale *locale, const char *language, int id, InstI18nString *out)
{
    if (!locale || id < 0 || (size_t)id >= locale->key_count) return false;
    const Shown *english = shown_find(locale, "en");
    const Shown *wanted = shown_find(locale, language);
    if (!wanted) wanted = english;
    const Entry *pick = wanted ? wanted->by_id[id] : NULL;
    if (!pick && english) pick = english->by_id[id];
    if (!pick || !ci_cmp(pick->value, locale->keys[id])) return false;
    memset(out, 0, sizeof *out);
    serve(pick, out);
    return true;
}

bool inst_i18n_translate_key(const InstI18nLocale *locale, const char *language, const char *key, InstI18nString *out)
{
    if (!locale || !key) return false;
    const Lang *lang = lang_find(locale->set, language);
    const Entry *pick = lang ? lang_entry(lang, key) : NULL;
    if (!pick) pick = (lang = lang_find(locale->set, "en")) ? lang_entry(lang, key) : NULL;
    if (!pick) return false;
    memset(out, 0, sizeof *out);
    serve(pick, out);
    return true;
}
