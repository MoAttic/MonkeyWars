/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Refuses runtime overlays: a runtime record is read only through the named field of its one owner
 * struct.
 *
 * Usage: runtime_overlay_lint ROOT [scan-dir wire-list]
 * With ROOT alone it scans the tracked C sources under code/game against tools/ci/wire_records.txt.
 * wire-list lines are "<struct> <file>": a fixed record read from pack bytes, which may keep unread
 * pad bytes.
 * L1 a pad*, padding*, reserved*, unk*, unknown*, unused*, unobserved*, gap* or p<hex> (p0, p1C)
 * array member in a struct that is not a wire record.L2 a wire record with a pointer member, with no sizeof _Static_assert, or missing from
 * its file. L3 STORAGE_VIEW. L4 a view<hex>_<n> member. L5 a byte or uintptr_t cast plus a literal
 * outside a wire record body. L6 (unsigned int) or (u32) of an address: a cast of &expr, or of a
 * global that is a whole initializer element. L7 a five digit 0x1XXXX literal used as an offset
 * (after +, - or [) in a file naming Shared_World or g_world. A flag constant such as 0x10000 in a
 * mask stays legal. L8 744 or 0x2E8, the cartridge actor size, as an operand of arithmetic in code:
 * a native actor stride is sizeof. Comments, literals and uses such as a sound id stay legal. */
#include "host_checked.h"
#include "host_git.h"

#include <dirent.h>
#include <regex.h>
#include <sys/stat.h>
#include <unistd.h>

enum { MOST_WIRE = 1024, NAME_ROOM = 256, PATH_ROOM = 1024, USAGE = 2 };
enum { NAMED, UNNAMED, PAD, TYPEDEF_OPEN, TAIL, POINTER, L3, L4, L5, L6, WORLD, L7, L8, PATTERNS };

#define WORD_END "($|[^A-Za-z0-9_])"
#define WORD_START "(^|[^A-Za-z0-9_])"
#define IDENTIFIER "[A-Za-z_][A-Za-z0-9_]*"
#define BYTE_CAST "\\(((const|unsigned)[[:space:]]+)?(char|u8|s8)[[:space:]]*\\*[[:space:]]*\\)"
#define GLOBAL_WORD "\\((unsigned int|u32)\\)[[:space:]]*\\(?[[:space:]]*"
#define ACTOR_STRIDE "(744|0[xX]0*2[eE]8)[uUlL]*"

static const char *const expressions[PATTERNS] = {
    "(struct|union)[[:space:]]+(" IDENTIFIER ")[[:space:]]*\\{",
    "(struct|union)[[:space:]]*\\{",
    "[^A-Za-z0-9_]((pad|padding|reserved|unk|unknown|unused|unobserved|gap)[A-Za-z0-9_]*"
    "|p[0-9][0-9A-Fa-f]*)[[:space:]]*\\[",
    "typedef[[:space:]]+(struct|union)[[:space:]]*\\{",
    "\\}[[:space:]]*(" IDENTIFIER ")[[:space:]]*;",
    "(\\*[[:space:]]*" IDENTIFIER "[[:space:]]*(\\[[^]]*\\])*[[:space:]]*;|\\(\\*)",
    "STORAGE_VIEW",
    WORD_START "view[0-9A-Fa-f]+_[0-9]+" WORD_END,
    "(" BYTE_CAST "|\\(uintptr_t\\))[[:space:]]*(" IDENTIFIER "((->|\\.)" IDENTIFIER
    ")*|\\([^()]*\\))[[:space:]]*\\+[[:space:]]*(0[xX][0-9A-Fa-f]+|[0-9]+)" WORD_END,
    "\\((unsigned int|u32)\\)[[:space:]]*\\(?[[:space:]]*&|(^|[{,])[[:space:]]*" GLOBAL_WORD
    "g_[A-Za-z0-9_]+[[:space:]]*(\\+[[:space:]]*(0[xX][0-9A-Fa-f]+|[0-9]+)[[:space:]]*)?\\)?"
    "[[:space:]]*([,}]|$)",
    WORD_START "(Shared_World|g_world)" WORD_END,
    "[-+[][[:space:]]*0[xX]1[0-9A-Fa-f]{4}[uUlL]*" WORD_END,
    "[-+*/%]=?[[:space:]]*" ACTOR_STRIDE "($|[^A-Za-z0-9_.])|(^|[^A-Za-z0-9_.])" ACTOR_STRIDE
    "[[:space:]]*[-+*/%]"};

static regex_t patterns[PATTERNS];

typedef struct {
    char name[NAME_ROOM];
    char path[PATH_ROOM];
    int first; /* The lines of its body, 0 when it has none. */
    int last;
} Wire;

typedef struct {
    char **items;
    size_t count;
    size_t room;
} List;

static Wire wires[MOST_WIRE];
static int wire_count;
static int findings;

static void list_add(List *list, const char *text) {
    if (list->count == list->room) {
        list->room = list->room == 0 ? 64 : list->room * 2;
        list->items = realloc(list->items, list->room * sizeof *list->items);
    }
    char *copy = strdup(text);
    if (list->items == nullptr || copy == nullptr)
        abort();
    list->items[list->count++] = copy;
}

static void list_free(List *list) {
    for (size_t i = 0; i < list->count; i++)
        free(list->items[i]);
    free(list->items);
    *list = (List){0};
}

static bool matches(int pattern, const char *text) {
    return regexec(&patterns[pattern], text, 0, nullptr, 0) == 0;
}

/** Copies the group of a match into name. */
static bool capture(int pattern, const char *text, size_t group, char name[NAME_ROOM]) {
    regmatch_t found[4];
    if (regexec(&patterns[pattern], text, 4, found, 0) != 0)
        return false;
    Host_Require(Com_Format(name, NAME_ROOM, "%.*s", (int)(found[group].rm_eo - found[group].rm_so),
                            text + found[group].rm_so),
                 "the text fits its buffer");
    return true;
}

static bool is_source(const char *path) {
    static const char *const suffixes[] = {".c", ".h", ".C", ".H", ".inc"};
    const size_t length = strlen(path);
    for (size_t i = 0; i < sizeof suffixes / sizeof suffixes[0]; i++) {
        const size_t tail = strlen(suffixes[i]);
        if (length >= tail && strcmp(path + length - tail, suffixes[i]) == 0)
            return true;
    }
    return false;
}

static bool is_file(const char *path) {
    struct stat found;
    return stat(path, &found) == 0 && S_ISREG(found.st_mode);
}

static bool walk(const char *folder, List *files) {
    DIR *entries = opendir(folder);
    if (entries == nullptr)
        return false;
    bool read = true;
    for (const struct dirent *entry = readdir(entries); read && entry != nullptr;
         entry = readdir(entries)) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        char path[PATH_ROOM];
        struct stat found;
        Host_Require(Com_Format(path, sizeof path, "%s/%s", folder, entry->d_name),
                     "the text fits its buffer");
        if (lstat(path, &found) != 0)
            read = false;
        else if (S_ISDIR(found.st_mode))
            read = walk(path, files);
        else if (S_ISREG(found.st_mode) && is_source(path))
            list_add(files, path);
    }
    return closedir(entries) == 0 && read;
}

static int by_text(const void *left, const void *right) {
    return strcmp(*(char *const *)left, *(char *const *)right);
}

/** The tracked sources under scan that are still in the work tree. */
static bool tracked_sources(const char *scan, List *files) {
    size_t length = 0;
    char *const arguments[] = {(char *)"git", (char *)"ls-files", (char *)"-z",
                               (char *)"--",  (char *)scan,       nullptr};
    char *names = Host_Output(arguments, nullptr, &length);
    if (names == nullptr)
        return false;
    for (const char *path = names; path < names + length; path += strlen(path) + 1)
        if (is_source(path) && is_file(path))
            list_add(files, path);
    free(names);
    return true;
}

/** The lines of a file, without their newlines. */
static bool read_lines(const char *path, List *lines) {
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return false;
    char *line = nullptr;
    size_t room = 0;
    while (getline(&line, &room, file) >= 0) {
        line[strcspn(line, "\n")] = '\0';
        list_add(lines, line);
    }
    free(line);
    return fclose(file) == 0;
}

static void hit(const char *rule, const char *path, size_t line, const char *text) {
    (void)fprintf(stderr, "runtime-overlay-lint: %s %s:%zu:%s\n", rule, path, line, text);
    findings++;
}

static bool is_wire_name(const char *name) {
    for (int i = 0; i < wire_count; i++)
        if (strcmp(wires[i].name, name) == 0)
            return true;
    return false;
}

static int count_of(const char *text, char wanted) {
    int count = 0;
    for (; *text != '\0'; text++)
        count += *text == wanted;
    return count;
}

/** One L1 finding for each held pad line of a struct or union that is no wire record. */
static void report_pads(const char *path, const List *lines, const char *name,
                        const size_t *pending, size_t held) {
    const char *owner = name[0] == '\0' ? "(anonymous)" : name;
    for (size_t i = 0; i < held && !is_wire_name(owner); i++) {
        const char *member = lines->items[pending[i]];
        const size_t room = strlen(member) + NAME_ROOM + 16;
        char *text = malloc(room);
        if (text == nullptr)
            abort();
        Host_Require(Com_Format(text, room, "%s [struct %s]", member, owner),
                     "the text fits its buffer");
        hit("L1", path, pending[i] + 1, text);
        free(text);
    }
}

/** What L1 carries from one line of a file to the next. */
typedef struct {
    int depth;
    int body; /* the depth of the outermost open struct or union body, 0 outside every one */
    char name[NAME_ROOM];
    size_t *pending;
    size_t held;
} Pads;

static bool opens_body(const char *line) {
    return matches(NAMED, line) || matches(UNNAMED, line);
}

/** Takes one line, cut at its line comment, and reports the pads of a body that it closes. */
static void pad_line(const char *path, const List *lines, size_t at, const char *line, Pads *walk) {
    if (walk->depth == 0 && !capture(NAMED, line, 2, walk->name) && matches(UNNAMED, line))
        walk->name[0] = '\0';
    const int opens = count_of(line, '{');
    const int closes = count_of(line, '}');
    /* A local array of a function is no member. */
    if (walk->body == 0 && opens_body(line))
        walk->body = walk->depth + 1;
    if (walk->body > 0 && matches(PAD, line))
        walk->pending[walk->held++] = at;
    walk->depth += opens - closes;
    if (walk->depth < walk->body)
        walk->body = 0;
    if (walk->depth != 0)
        return;
    const bool braced = opens > 0 || closes > 0;
    if (braced && walk->held > 0) {
        if (walk->name[0] == '\0')
            (void)capture(TAIL, line, 1, walk->name);
        report_pads(path, lines, walk->name, walk->pending, walk->held);
        walk->held = 0;
    }
    walk->name[0] = '\0';
}

/** L1: names the top level struct or union that holds a pad like array member. */
static void check_pads(const char *path, const List *lines) {
    size_t *pending = calloc(lines->count + 1, sizeof *pending);
    if (pending == nullptr)
        abort();
    Pads walk = {.pending = pending};
    for (size_t at = 0; at < lines->count; at++) {
        char *line = strdup(lines->items[at]);
        if (line == nullptr)
            abort();
        char *comment = strstr(line, "//");
        if (comment != nullptr)
            *comment = '\0';
        pad_line(path, lines, at, line, &walk);
        free(line);
    }
    free(pending);
}

/** The first and last line of the body of a wire record, from 1. */
static bool find_body(const List *lines, const char *name, int *first, int *last) {
    char named[PATH_ROOM];
    char closing[PATH_ROOM];
    regex_t opens_named;
    regex_t closes_named;
    Host_Require(
        Com_Format(named, sizeof named, "(struct|union)[[:space:]]+%s[[:space:]]*\\{", name),
        "the text fits its buffer");
    Host_Require(Com_Format(closing, sizeof closing, "\\}[[:space:]]*%s[[:space:]]*;", name),
                 "the text fits its buffer");
    if (regcomp(&opens_named, named, REG_EXTENDED | REG_NOSUB) != 0 ||
        regcomp(&closes_named, closing, REG_EXTENDED | REG_NOSUB) != 0)
        abort();
    bool found = false;
    bool candidate = false;
    bool done = false;
    int depth = 0;
    for (size_t at = 0; !done && at < lines->count; at++) {
        const char *line = lines->items[at];
        const bool is_named = regexec(&opens_named, line, 0, nullptr, 0) == 0;
        const bool opening = is_named || matches(TYPEDEF_OPEN, line);
        if (!found && opening) {
            found = is_named;
            candidate = !is_named;
            *first = (int)at + 1;
        }
        if (!found && !candidate)
            continue;
        const int opens = count_of(line, '{');
        const int closes = count_of(line, '}');
        depth += opens - closes;
        *last = (int)at + 1;
        const bool braced = opens > 0 || closes > 0;
        if (depth == 0 && braced) {
            if (!found && candidate)
                found = regexec(&closes_named, line, 0, nullptr, 0) == 0;
            done = found;
            candidate = false;
        }
    }
    regfree(&opens_named);
    regfree(&closes_named);
    return found;
}

static bool asserts_size(const List *lines, const char *name) {
    char expression[PATH_ROOM];
    regex_t assert_size;
    Host_Require(
        Com_Format(expression, sizeof expression,
                   "_Static_assert[[:space:]]*\\([[:space:]]*sizeof[[:space:]]*\\([[:space:]]*"
                   "((struct|union)[[:space:]]+)?%s[[:space:]]*\\)",
                   name),
        "the text fits its buffer");
    if (regcomp(&assert_size, expression, REG_EXTENDED | REG_NOSUB) != 0)
        abort();
    bool found = false;
    for (size_t at = 0; !found && at < lines->count; at++)
        found = regexec(&assert_size, lines->items[at], 0, nullptr, 0) == 0;
    regfree(&assert_size);
    return found;
}

/** L2: a wire record exists in its file, holds no pointer member and asserts its size. */
static void check_wire(Wire *wire, const char *scan, bool tracked) {
    char text[PATH_ROOM];
    const size_t under = strlen(scan);
    if (strncmp(wire->path, scan, under) != 0 || wire->path[under] != '/') {
        /* The fixtures share one wire list across their folders. The tracked scan must hold every
         * record. */
        if (tracked) {
            Host_Require(Com_Format(text, sizeof text, " wire record %s: file is not under %s",
                                    wire->name, scan),
                         "the text fits its buffer");
            hit("L2", wire->path, 0, text);
        }
        return;
    }
    List lines = {0};
    if (!is_file(wire->path) || !read_lines(wire->path, &lines)) {
        Host_Require(
            Com_Format(text, sizeof text, " wire record %s: file does not exist", wire->name),
            "the text fits its buffer");
        hit("L2", wire->path, 0, text);
    } else if (!find_body(&lines, wire->name, &wire->first, &wire->last)) {
        wire->first = wire->last = 0;
        Host_Require(Com_Format(text, sizeof text, " wire record %s: no definition in this file",
                                wire->name),
                     "the text fits its buffer");
        hit("L2", wire->path, 0, text);
    } else {
        for (int line = wire->first; line <= wire->last; line++)
            if (matches(POINTER, lines.items[line - 1])) {
                Host_Require(Com_Format(text, sizeof text, " [wire record %s has a pointer member]",
                                        wire->name),
                             "the text fits its buffer");
                hit("L2", wire->path, (size_t)line, text);
            }
        if (!asserts_size(&lines, wire->name)) {
            Host_Require(Com_Format(text, sizeof text,
                                    " wire record %s: no _Static_assert(sizeof(%s))", wire->name,
                                    wire->name),
                         "the text fits its buffer");
            hit("L2", wire->path, 0, text);
        }
    }
    list_free(&lines);
}

static bool in_wire_body(const char *path, size_t line) {
    for (int i = 0; i < wire_count; i++)
        if (strcmp(wires[i].path, path) == 0 && (int)line >= wires[i].first &&
            (int)line <= wires[i].last)
            return true;
    return false;
}

/** L3 to L7 are line rules. */
static void check_lines(const char *path, const List *lines) {
    bool world = false;
    for (size_t at = 0; !world && at < lines->count; at++)
        world = matches(WORLD, lines->items[at]);
    for (size_t at = 0; at < lines->count; at++) {
        const char *line = lines->items[at];
        if (matches(L3, line))
            hit("L3", path, at + 1, line);
        if (matches(L4, line))
            hit("L4", path, at + 1, line);
        if (matches(L5, line) && !in_wire_body(path, at + 1))
            hit("L5", path, at + 1, line);
        if (matches(L6, line))
            hit("L6", path, at + 1, line);
        if (world && matches(L7, line))
            hit("L7", path, at + 1, line);
    }
}

/** The closing quote of the literal that opens at quote, or the last character of the line. */
static char *literal_end(char *quote) {
    char *at = quote + 1;
    while (*at != '\0' && *at != *quote) {
        if (*at == '\\' && at[1] != '\0')
            at++;
        at++;
    }
    if (*at == '\0')
        at--;
    return at;
}

/** Blanks the comments and literals of a line. in_block carries an open comment to the next line. */
static void keep_code(char *line, bool *in_block) {
    for (char *at = line; *at != '\0'; at++) {
        if (*in_block) {
            if (strncmp(at, "*/", 2) == 0) {
                *in_block = false;
                *at++ = ' ';
            }
            *at = ' ';
        } else if (strncmp(at, "//", 2) == 0) {
            *at = '\0';
            return;
        } else if (strncmp(at, "/*", 2) == 0) {
            *in_block = true;
            *at++ = ' ';
            *at = ' ';
        } else if (*at == '"' || *at == '\'') {
            char *end = literal_end(at);
            memset(at, ' ', (size_t)(end - at) + 1);
            at = end;
        }
    }
}

/** L8: no arithmetic on the cartridge actor size. */
static void check_stride(const char *path, const List *lines) {
    bool in_block = false;
    for (size_t at = 0; at < lines->count; at++) {
        char *code = strdup(lines->items[at]);
        if (code == nullptr)
            abort();
        keep_code(code, &in_block);
        if (matches(L8, code))
            hit("L8", path, at + 1, lines->items[at]);
        free(code);
    }
}

static bool read_wires(const char *path) {
    List lines = {0};
    if (!is_file(path) || !read_lines(path, &lines)) {
        (void)fprintf(stderr, "runtime-overlay-lint: wire list %s does not exist\n", path);
        list_free(&lines);
        return false;
    }
    bool read = true;
    wire_count = 0;
    for (size_t at = 0; read && at < lines.count; at++) {
        const char *line = lines.items[at] + strspn(lines.items[at], " \t");
        if (*line == '\0' || *line == '#')
            continue;
        Wire *wire = &wires[wire_count < MOST_WIRE ? wire_count : 0];
        char more = '\0';
        *wire = (Wire){0};
        read = wire_count < MOST_WIRE &&
               sscanf(line, "%255s %1023s %c", wire->name, wire->path, &more) == 2;
        wire_count += read;
        if (!read)
            (void)fprintf(stderr, "runtime-overlay-lint: %s: malformed line '%s'\n", path, line);
    }
    list_free(&lines);
    return read;
}

static int scan_tree(const char *scan, const char *wire_list, bool tracked) {
    struct stat folder;
    if (stat(scan, &folder) != 0 || !S_ISDIR(folder.st_mode)) {
        (void)fprintf(stderr, "runtime-overlay-lint: scan directory %s does not exist\n", scan);
        return USAGE;
    }
    if (!read_wires(wire_list))
        return USAGE;
    List files = {0};
    const bool listed = tracked ? tracked_sources(scan, &files) : walk(scan, &files);
    if (!listed || files.count == 0) {
        (void)fprintf(stderr, "runtime-overlay-lint: no C source under %s\n", scan);
        list_free(&files);
        return USAGE;
    }
    qsort(files.items, files.count, sizeof *files.items, by_text);
    findings = 0;
    for (int i = 0; i < wire_count; i++)
        check_wire(&wires[i], scan, tracked);
    bool read = true;
    for (size_t i = 0; i < files.count; i++) {
        List lines = {0};
        read = read_lines(files.items[i], &lines) && read;
        check_pads(files.items[i], &lines);
        check_lines(files.items[i], &lines);
        check_stride(files.items[i], &lines);
        list_free(&lines);
    }
    list_free(&files);
    if (findings > 0)
        (void)fprintf(stderr,
                      "runtime-overlay-lint: %d finding(s). Read a runtime record through its "
                      "owner field, keep pads only in wire records, stride actors by sizeof.\n",
                      findings);
    if (findings > 0 || !read)
        return EXIT_FAILURE;
    (void)puts("runtime-overlay-lint: ok");
    return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
    const bool counted = argc == 2 || argc == 4;
    if (!counted || chdir(argv[1]) != 0) {
        (void)fprintf(stderr, "usage: runtime_overlay_lint ROOT [scan-dir wire-list]\n");
        return USAGE;
    }
    int compiled = 0;
    while (compiled < PATTERNS &&
           regcomp(&patterns[compiled], expressions[compiled], REG_EXTENDED) == 0)
        compiled++;
    int status = EXIT_FAILURE;
    if (compiled == PATTERNS)
        status = argc == 4 ? scan_tree(argv[2], argv[3], false)
                           : scan_tree("code/game", "tools/ci/wire_records.txt", true);
    while (compiled > 0)
        regfree(&patterns[--compiled]);
    return status;
}
