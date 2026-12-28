/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host-side release checks. Only live map sections and defined symbols count.
 *   release_audit sdk ARTIFACT RULES [--pe-map | --nm TOOL]   no SDK symbol or object in a map or a binary
 *   release_audit switches ARTIFACT CENSUS KEEP               no debug switch the keep list lacks
 *   release_audit paths ARTIFACT ROOT...                      no build folder named in it, empty ROOTs skipped */
#define _XOPEN_SOURCE 700
#include "host_run.h"

#include <ctype.h>
#include <fnmatch.h>
#include <regex.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct Rule {
    struct Rule *next;
    char *pattern;
    bool reported;
} Rule;

static Rule *symbols, *objects;
static bool denied;
static jmp_buf stopped; /* a refused input ends the run with 2 */

static void fail(const char *reason) {
    (void)fprintf(stderr, "release audit: %s\n", reason);
    longjmp(stopped, 2);
}

static FILE *open_input(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) {
        perror(path);
        longjmp(stopped, 2);
    }
    return file;
}

static void finish(FILE *file) {
    if (ferror(file) || fclose(file)) fail("input read failed");
}

/* getline also stops when memory is gone, and a partly read input must not pass the audit. */
static void read_to_end(FILE *file) {
    if (!feof(file)) fail("input read failed");
}

static void seek_start(FILE *file) {
    if (fseek(file, 0, SEEK_SET)) fail("input read failed");
}

static void add(Rule **list, const char *pattern) {
    Rule *item = calloc(1, sizeof *item);
    if (!item) fail("out of memory");
    item->pattern = strdup(pattern);
    if (!item->pattern) fail("out of memory");
    item->next = *list;
    *list = item;
}

static void free_rules(Rule *list) {
    while (list) {
        Rule *next = list->next;
        free(list->pattern);
        free(list);
        list = next;
    }
}

static Rule *read_rules(const char *path, bool sdk) {
    FILE *file = open_input(path);
    Rule *names = NULL;
    char *line = NULL;
    size_t cap = 0;
    const char *ws = " \t\r\n";
    while (getline(&line, &cap, file) >= 0) {
        char *comment = strchr(line, '#');
        if (comment) *comment = 0;
        char *key = strtok(line, ws);
        if (!key) continue;
        char *value = strtok(NULL, ws);
        if (!sdk) {
            if (value) fail("expected one switch per line");
            add(&names, key);
        } else {
            if (!value || strtok(NULL, ws)) fail("expected a rule type and glob");
            if (!strcmp(key, "symbol")) add(&symbols, value);
            else if (!strcmp(key, "object")) add(&objects, value);
            else fail("unknown SDK rule type");
        }
    }
    read_to_end(file);
    finish(file);
    free(line);
    if (sdk && !symbols) fail("no SDK symbol rules");
    return names;
}

static void check(Rule *list, const char *name) {
    for (Rule *r = list; r; r = r->next) {
        if (!fnmatch(r->pattern, name, 0)) {
            (void)fprintf(stderr, "DENY %s %s (matched %s)\n", list == symbols ? "symbol" : "object",
                    name, r->pattern);
            denied = true;
        }
    }
}

static void symbol(char *name, bool pe) {
    check(symbols, name);
    if (!pe) return;
    if (!strncmp(name, "__imp_", 6)) name += 6;
    char *at = strrchr(name, '@');
    if (at && at[1]) {
        const char *digit = at + 1;
        while (isdigit((unsigned char)*digit)) ++digit;
        if (!*digit) *at = 0;
    }
    check(symbols, name);
    if (*name == '_' || *name == '@') check(symbols, name + 1);
}

static void object(char *path) {
    check(objects, path);
    char *base = strrchr(path, '/');
    if (base) check(objects, base + 1);
}

static void pattern(regex_t *re, const char *text) {
    if (regcomp(re, text, REG_EXTENDED)) fail("invalid audit expression");
}

/**
 * Check an input file path, and its archive and member, against the object rules.
 *
 * @param path Input path, edited in place.
 */
static void object_path(char *path) {
    for (char *p = path; *p; ++p) if (*p == '\\') *p = '/';
    object(path);
    size_t len = strlen(path);
    char *member = strrchr(path, '(');
    if (member && path[len - 1] == ')') {
        path[len - 1] = 0;
        *member++ = 0;
        object(path);
        object(member);
    }
}

/**
 * Tell whether a line is the column header of an lld link map.
 *
 * @param line Map line.
 * @return True for an lld ELF or COFF map header.
 */
static bool lld_header(const char *line) {
    regex_t re;
    pattern(&re, "^[[:space:]]*(VMA[[:space:]]+LMA|Address)[[:space:]]+Size[[:space:]]+Align[[:space:]]+Out[[:space:]]+In[[:space:]]+Symbol[[:space:]]*$");
    bool found = !regexec(&re, line, 0, NULL, 0);
    regfree(&re);
    return found;
}

/**
 * Deny symbols and input files listed in an lld link map, after its header line.
 *
 * @param file Open map.
 * @param pe True for a PE map.
 */
static void lld_map(FILE *file, bool pe) {
    regex_t row, assign;
    pattern(&row, "^[[:space:]]*[[:xdigit:]]+([[:space:]]+[[:xdigit:]]+){1,2}[[:space:]]+[0-9]+( +)([^[:space:]].*)$");
    pattern(&assign, "^([^[:space:]]+) = ");
    char *line = NULL;
    size_t cap = 0;
    bool names = false, paths = false;
    while (getline(&line, &cap, file) >= 0) {
        regmatch_t match[4];
        if (regexec(&row, line, 4, match, 0)) continue;
        size_t level = (size_t)(match[2].rm_eo - match[2].rm_so - 1) / 8;
        char *text = line + match[3].rm_so;
        text[strcspn(text, "\r\n")] = 0;
        regmatch_t name[2];
        if (!regexec(&assign, text, 2, name, 0)) {
            text[name[1].rm_eo] = 0;
            symbol(text, pe);
            names = true;
        } else if (level == 1) {
            char *end = NULL;
            for (char *colon = strstr(text, ":("); colon; colon = strstr(colon + 1, ":(")) end = colon;
            if (!end || *text == '<') continue;
            *end = 0;
            object_path(text);
            paths = true;
        } else if (level >= 2) {
            text[strcspn(text, " \t")] = 0;
            symbol(text, pe);
            names = true;
        }
    }
    read_to_end(file);
    free(line);
    regfree(&assign);
    regfree(&row);
    if (!names || !paths) fail("incomplete link map");
}

/** Where the reading of a GNU ld map stands. */
typedef struct {
    bool memory, live, output, end;
} MapPart;

/**
 * Follow the headings of a GNU ld map.
 *
 * @param part Where the reading stands.
 * @param line Map line.
 * @return True for a line of the live part, whose symbols and input files count.
 */
static bool live_line(MapPart *part, const char *line) {
    if (strstr(line, "Linker script and memory map")) {
        if (!part->memory || part->live) fail("expected a single final GNU ld map");
        part->live = true;
    }
    if (!part->live && strstr(line, "Memory Configuration")) part->memory = true;
    if (!part->live) return false;
    if (!strncmp(line, "OUTPUT(", 7)) part->output = true;
    if (!strncmp(line, "Cross Reference Table", 21)) part->end = true;
    return !part->end;
}

/**
 * Deny symbols and input files listed in a GNU ld or lld link map.
 *
 * @param file Open map.
 * @param pe True for a PE map.
 */
static void map(FILE *file, bool pe) {
    regex_t sym, obj;
    pattern(&sym, "^[[:space:]]+0x[[:xdigit:]]+[[:space:]]+([^[:space:]]+)([[:space:]]+=.*)?[[:space:]]*$");
    pattern(&obj, "(^|[[:space:]])0x[[:xdigit:]]+[[:space:]]+0x[[:xdigit:]]+[[:space:]]+(.+\\.(o|obj|a)(\\([^()]+\\))?)[[:space:]]*$");
    char *line = NULL;
    size_t cap = 0;
    MapPart part = {0};
    bool names = false, paths = false, lld = false;
    while (!lld && getline(&line, &cap, file) >= 0) {
        lld = !part.live && !part.memory && lld_header(line);
        if (lld || !live_line(&part, line)) continue;
        regmatch_t match[3];
        if (!regexec(&sym, line, 2, match, 0)) {
            line[match[1].rm_eo] = 0;
            symbol(line + match[1].rm_so, pe);
            names = true;
        } else if (!regexec(&obj, line, 3, match, 0)) {
            line[match[2].rm_eo] = 0;
            char *path = line + match[2].rm_so;
            object_path(path);
            paths = true;
        }
    }
    free(line);
    regfree(&obj);
    regfree(&sym);
    if (lld) {
        lld_map(file, pe);
        return;
    }
    read_to_end(file);
    if (!part.output || !names || !paths) fail("incomplete link map");
}

static void binary(const char *path, const char *nm, bool pe) {
    FILE *rows = tmpfile(), *errors = tmpfile();
    if (!rows || !errors) fail("cannot create symbol streams");
    /* No "--" before the path: llvm-nm 23 rejects it. The audited paths are absolute. */
    char *args[] = {(char *)nm, "--format=posix", "--defined-only", (char *)path, NULL};
    if (!Host_Run(args, rows, errors)) fail("nm failed");
    seek_start(errors);
    if (fgetc(errors) != EOF) fail("nm emitted a warning");
    finish(errors);
    seek_start(rows);
    regex_t re;
    pattern(&re, "^([^[:space:]]+)[[:space:]]+[A-Za-z?][[:space:]]+[[:xdigit:]]+([[:space:]]+[[:xdigit:]]+)?[[:space:]]*$");
    size_t cap = 0;
    char *line = NULL;
    bool found = false;
    while (getline(&line, &cap, rows) >= 0) {
        regmatch_t match[2];
        if (!line[strspn(line, " \t\r\n")]) continue;
        if (regexec(&re, line, 2, match, 0)) fail("unrecognized nm output");
        line[match[1].rm_eo] = 0;
        symbol(line, pe);
        found = true;
    }
    read_to_end(rows);
    finish(rows);
    free(line);
    regfree(&re);
    if (!found) fail("no defined symbols");
}

static Rule *lookup(Rule *list, const char *name) {
    for (; list; list = list->next) if (!strcmp(list->pattern, name)) return list;
    return NULL;
}

/* ASCII only, and false for EOF. */
static bool word_char(int ch) {
    bool digit = ch >= '0' && ch <= '9', upper = ch >= 'A' && ch <= 'Z', lower = ch >= 'a' && ch <= 'z';
    bool letter = upper || lower;
    return ch == '_' || digit || letter;
}

/* Reports a word that is a debug switch by its prefix or by the census, once, unless the keep list has it. */
static void judge_word(char *word, Rule *census, Rule **keep) {
    bool prefixed = !strncmp(word, "RW_", 3) || !strncmp(word, "N64C_", 5) || !strncmp(word, "RAGE_", 5);
    /* A prefixed switch ends at its first lower case letter. */
    if (prefixed) word[strcspn(word, "abcdefghijklmnopqrstuvwxyz")] = 0;
    Rule *rule = lookup(census, word);
    if (!prefixed && !rule) return;
    if (lookup(*keep, word)) return;
    if (!rule) {
        (void)fprintf(stderr, "Unlisted switch: %s\n", word);
        add(keep, word);
    } else if (!rule->reported) {
        denied = true;
        rule->reported = true;
        (void)fprintf(stderr, "Forbidden switch: %s\n", word);
    }
}

static void switches(FILE *file, Rule *census, Rule *keep) {
    char *word = NULL;
    size_t cap = 0, len = 0;
    for (int ch = 0; ch != EOF;) {
        ch = fgetc(file);
        if (word_char(ch)) {
            if (len + 1 >= cap) {
                cap = cap ? cap * 2 : 128;
                char *grown = realloc(word, cap);
                if (!grown) fail("out of memory");
                word = grown;
            }
            word[len++] = (char)ch;
            continue;
        }
        if (len) {
            word[len] = 0;
            judge_word(word, census, &keep);
            len = 0;
        }
    }
    free(word);
    free_rules(census);
    free_rules(keep);
}

/**
 * Reads a whole file.
 *
 * @param file Open file.
 * @param length Receives the byte count.
 * @return The bytes, which the caller frees.
 */
static char *whole(FILE *file, size_t *length) {
    size_t cap = 65536, used = 0;
    char *bytes = NULL;
    for (;;) {
        char *grown = realloc(bytes, cap);
        if (!grown) fail("out of memory");
        bytes = grown;
        used += fread(bytes + used, 1, cap - used, file);
        if (used < cap) break;
        cap *= 2;
    }
    *length = used;
    return bytes;
}

static void deny_path(const char *bytes, size_t length, const char *root) {
    size_t size = strlen(root);
    for (size_t at = 0; size <= length && at <= length - size; ++at) {
        if (!memcmp(bytes + at, root, size)) {
            (void)fprintf(stderr, "Release contains build path %s\n", root);
            denied = true;
            return;
        }
    }
}

/** Deny every build folder, by the name given and by its real name, in the bytes of the artifact. */
static void paths(FILE *file, char *const *roots, int count) {
    size_t length = 0;
    char *bytes = whole(file, &length);
    bool scanned = false;
    for (int i = 0; i < count; ++i) {
        if (!*roots[i]) continue;
        char here[4096] = "";
        if (*roots[i] != '/' && !getcwd(here, sizeof here)) fail("cannot read the working folder");
        char absolute[8192];
        int size = snprintf(absolute, sizeof absolute, "%s%s%s", here, *here ? "/" : "", roots[i]);
        if (size < 0 || (size_t)size >= sizeof absolute) fail("build path too long");
        deny_path(bytes, length, absolute);
        char *real = realpath(absolute, NULL);
        if (real && strcmp(real, absolute)) deny_path(bytes, length, real);
        free(real);
        scanned = true;
    }
    free(bytes);
    if (!scanned) fail("no build path to scan for");
}

/* Audits a binary with nm, or a link map, by the first bytes of the artifact. */
static void sdk(FILE *file, int argc, char **argv) {
    read_rules(argv[3], true);
    unsigned char magic[4];
    if (fread(magic, 1, 4, file) != 4) fail("truncated artifact");
    seek_start(file);
    bool pe = !memcmp(magic, "MZ", 2);
    if (pe || !memcmp(magic, "\177ELF", 4)) {
        bool tool = argc == 6 && !strcmp(argv[4], "--nm");
        if (argc != 4 && !tool) fail("expected --nm TOOL");
        binary(argv[2], tool ? argv[5] : "nm", pe);
    } else {
        bool pe_map = argc == 5 && !strcmp(argv[4], "--pe-map");
        if (argc != 4 && !pe_map) fail("expected --pe-map");
        map(file, pe_map);
    }
}

int main(int argc, char **argv) {
    free_rules(symbols);
    free_rules(objects);
    symbols = objects = NULL;
    denied = false;
    if (setjmp(stopped)) return 2;
    if (argc < 4) fail("expected mode, artifact and rules");
    FILE *file = open_input(argv[2]);
    if (!strcmp(argv[1], "switches") && argc == 5) {
        Rule *census = read_rules(argv[3], false);
        if (!census) fail("empty switch census");
        switches(file, census, read_rules(argv[4], false));
    } else if (!strcmp(argv[1], "paths")) {
        paths(file, argv + 3, argc - 3);
    } else if (!strcmp(argv[1], "sdk")) {
        sdk(file, argc, argv);
    } else fail("expected sdk, switches or paths");
    finish(file);
    return denied ? 1 : 0;
}
