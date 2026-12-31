/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Newly written C modules under code/ document every function definition in standard MoDoc style:
 * a block that opens with a slash and two stars directly above the definition, a summary line, one
 * @param per parameter and an @return unless the function returns void. A canonical @note block may
 * follow the tags and is not checked. Only .c files that the commits in CI_COMMITS add are checked
 * (default: everything since the merge base with the trunk), so old modules are brought to the
 * standard as they are rewritten.
 *
 * Usage: modoc_lint ROOT   the checkout to check */
#include "host_checked.h"
#include "host_git.h"

#include <ctype.h>
#include <regex.h>
#include <sys/stat.h>
#include <unistd.h>

enum { TEXT_ROOM = 16384, NAME_ROOM = 256, MOST_PARAMETERS = 64 };
enum { DEFINITION, KEYWORD, POINTER, PATTERNS };

static regex_t patterns[PATTERNS];

/* The one definition under evaluation and the comment above it. */
typedef struct {
    const char *path;
    int line;
    bool documented;
    char signature[TEXT_ROOM];
    char comment[TEXT_ROOM];
    char name[NAME_ROOM];
    bool clean;
} Definition;

static bool matches(int pattern, const char *text) {
    return regexec(&patterns[pattern], text, 0, nullptr, 0) == 0;
}

static bool is_word(char c) {
    return isalnum((unsigned char)c) != 0 || c == '_';
}

static bool is_blank(char c) {
    return c == ' ' || c == '\t';
}

static char *trimmed(char *text) {
    while (is_blank(*text))
        text++;
    size_t length = strlen(text);
    while (length > 0 && is_blank(text[length - 1]))
        text[--length] = '\0';
    return text;
}

static void append(char *text, const char *between, const char *more) {
    const size_t used = strlen(text);
    Host_Require(Com_Format(text + used, TEXT_ROOM - used, "%s%s", between, more),
                 "the text fits its buffer");
}

static void report(Definition *found, const char *what, const char *detail) {
    (void)fprintf(stderr, "modoc-lint: %s:%d: %s %s%s\n", found->path, found->line, found->name,
                  what, detail);
    found->clean = false;
}

/** Cuts the identifier that ends the text into name, and returns where it starts. */
static size_t last_identifier(const char *text, char name[NAME_ROOM]) {
    size_t end = strlen(text);
    while (end > 0 && is_blank(text[end - 1]))
        end--;
    size_t start = end;
    while (start > 0 && is_word(text[start - 1]))
        start--;
    Host_Require(Com_Format(name, NAME_ROOM, "%.*s", (int)(end - start), text + start),
                 "the text fits its buffer");
    return start;
}

/** The words of one comment line without its opening and its stars. */
static char *comment_words(char *line) {
    line = trimmed(line);
    if (strncmp(line, "/**", 3) == 0)
        line += 3;
    size_t length = strlen(line);
    if (length >= 2 && strcmp(line + length - 2, "*/") == 0)
        line[length - 2] = '\0';
    line = trimmed(line);
    while (*line == '*')
        line++;
    return trimmed(line);
}

typedef struct {
    bool summary;
    bool returns;
    char parameters[MOST_PARAMETERS][NAME_ROOM];
    int count;
} Comment;

/** Reads the summary and the tags of the comment, which it cuts into lines. */
static void read_comment(char *text, Comment *read) {
    static const char param[] = "@param";
    static const char returns[] = "@return";
    bool tagged = false;
    char *rest = nullptr;
    for (char *line = strtok_r(text, "\n", &rest); line != nullptr;
         line = strtok_r(nullptr, "\n", &rest)) {
        const char *words = comment_words(line);
        if (*words == '\0')
            continue;
        tagged = tagged || *words == '@';
        read->summary = read->summary || !tagged;
        if (strncmp(words, param, strlen(param)) == 0 && is_blank(words[strlen(param)]) &&
            read->count < MOST_PARAMETERS) {
            words += strlen(param);
            words += strspn(words, " \t");
            Host_Require(Com_Format(read->parameters[read->count++], NAME_ROOM, "%.*s",
                                    (int)strcspn(words, " \t"), words),
                         "the text fits its buffer");
        }
        if (strncmp(words, returns, strlen(returns)) == 0) {
            const char after = words[strlen(returns)];
            read->returns = read->returns || after == '\0' || is_blank(after);
        }
    }
}

/** Requires an @param for one parameter of the signature. */
static void check_parameter(Definition *found, char *parameter, const Comment *comment) {
    parameter = trimmed(parameter);
    if (*parameter == '\0' || strcmp(parameter, "void") == 0 || strcmp(parameter, "...") == 0)
        return;
    char name[NAME_ROOM];
    regmatch_t pointer[2];
    if (regexec(&patterns[POINTER], parameter, 2, pointer, 0) == 0) {
        Host_Require(Com_Format(name, sizeof name, "%.*s",
                                (int)(pointer[1].rm_eo - pointer[1].rm_so),
                                parameter + pointer[1].rm_so),
                     "the text fits its buffer");
    } else {
        char *array = strrchr(parameter, '[');
        if (array != nullptr && parameter[strlen(parameter) - 1] == ']') {
            while (array > parameter && strchr(array, ']') != nullptr && array[-1] == ']')
                do
                    array--;
                while (array > parameter && *array != '[');
            *array = '\0';
        }
        (void)last_identifier(parameter, name);
    }
    for (int i = 0; i < comment->count; i++)
        if (strcmp(comment->parameters[i], name) == 0)
            return;
    report(found, "is missing @param ", name);
}

static bool returns_void(char *type) {
    char last[NAME_ROOM];
    type = trimmed(type);
    (void)last_identifier(type, last);
    return strcmp(last, "void") == 0 && type[strlen(type) - 1] == 'd';
}

static void evaluate(Definition *found) {
    char *open = strchr(found->signature, '(');
    char *close = strrchr(found->signature, ')');
    if (open == nullptr || close == nullptr || close < open)
        return;
    *open = '\0';
    *close = '\0';
    char *head = found->signature;
    const size_t start = last_identifier(head, found->name);
    if (!found->documented) {
        report(found, "has no /** comment directly above it", "");
        return;
    }
    static Comment comment;
    comment = (Comment){0};
    read_comment(found->comment, &comment);
    if (!comment.summary)
        report(found, "has no summary line before its tags", "");
    char *parameter = open + 1;
    int depth = 0;
    for (char *at = parameter;; at++) {
        depth += *at == '(';
        depth -= *at == ')';
        const bool comma = *at == ',' && depth == 0;
        if (*at == '\0' || comma) {
            const bool last = *at == '\0';
            *at = '\0';
            check_parameter(found, parameter, &comment);
            if (last)
                break;
            parameter = at + 1;
        }
    }
    head[start] = '\0';
    if (!returns_void(head) && !comment.returns)
        report(found, "is missing @return", "");
}

static char last_character(const char *line) {
    size_t length = strlen(line);
    while (length > 0 && is_blank(line[length - 1]))
        length--;
    return length > 0 ? line[length - 1] : '\0';
}

/** True when a definition starts at the margin of the line. */
static bool starts_definition(const char *line) {
    const bool named = isalpha((unsigned char)*line) != 0 || *line == '_';
    return named && !matches(KEYWORD, line) && matches(DEFINITION, line);
}

/** Walks the lines of one file and evaluates every definition that starts at the margin. */
static bool check_source(const char *path, FILE *file) {
    static Definition found;
    static char comment[TEXT_ROOM];
    static char kept[TEXT_ROOM];
    found = (Definition){.path = path, .clean = true};
    comment[0] = kept[0] = '\0';
    bool adjacent = false;
    bool in_comment = false;
    bool pending = false;
    char *line = nullptr;
    size_t room = 0;
    for (int number = 1; getline(&line, &room, file) >= 0; number++) {
        line[strcspn(line, "\r\n")] = '\0';
        const bool opens = !in_comment && strncmp(line, "/**", 3) == 0;
        if (opens)
            comment[0] = '\0';
        if (in_comment || opens) {
            append(comment, "\n", line);
            in_comment = strstr(line, "*/") == nullptr;
            if (!in_comment) {
                Host_Require(Com_Format(kept, sizeof kept, "%s", comment),
                             "the text fits its buffer");
                adjacent = true;
            }
            continue;
        }
        if (line[strspn(line, " \t")] == '\0')
            continue;
        const char last = last_character(line);
        if (pending) {
            append(found.signature, " ", line);
            pending = last != '{' && last != ';';
            if (last == '{')
                evaluate(&found);
        } else if (starts_definition(line)) {
            found.line = number;
            found.documented = adjacent;
            Host_Require(Com_Format(found.signature, sizeof found.signature, "%s", line),
                         "the text fits its buffer");
            Host_Require(Com_Format(found.comment, sizeof found.comment, "%s", kept),
                         "the text fits its buffer");
            if (last == '{')
                evaluate(&found);
            else
                pending = last != ';';
        }
        adjacent = false;
    }
    free(line);
    return found.clean;
}

/** True for a regular .c file under code/. */
static bool is_module(const char *path) {
    const size_t length = strlen(path);
    struct stat status;
    if (strncmp(path, "code/", strlen("code/")) != 0 || length < 2 ||
        strcmp(path + length - 2, ".c") != 0)
        return false;
    return stat(path, &status) == 0 && S_ISREG(status.st_mode);
}

static bool check_file(const char *path) {
    if (!is_module(path))
        return true;
    FILE *file = fopen(path, "r");
    if (file == nullptr) {
        (void)fprintf(stderr, "modoc-lint: %s: cannot be read\n", path);
        return false;
    }
    const bool clean = check_source(path, file);
    return fclose(file) == 0 && clean;
}

static int lint(void) {
    bool clean = true;
    const bool read = Git_EachAddedPath("modoc-lint", check_file, &clean);
    if (!clean)
        (void)fprintf(stderr,
                      "modoc-lint: CakeUnbake documentation wants /** summary, @param per "
                      "parameter, @return and an optional @note */ above every function in a new C "
                      "module\n");
    if (!read || !clean)
        return EXIT_FAILURE;
    (void)puts("modoc-lint: ok");
    return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
    static const char *const expressions[PATTERNS] = {
        "^[^=(]*[A-Za-z_][A-Za-z0-9_]*[ \t]*\\(",
        "^(typedef|extern|return|if|else|for|while|switch|case|goto)([ \t]|$)",
        "\\([ \t]*\\*[ \t]*([A-Za-z_][A-Za-z0-9_]*)[ \t]*\\)"};
    if (argc != 2 || chdir(argv[1]) != 0) {
        (void)fprintf(stderr, "usage: modoc_lint ROOT\n");
        return EXIT_FAILURE;
    }
    int compiled = 0;
    while (compiled < PATTERNS &&
           regcomp(&patterns[compiled], expressions[compiled], REG_EXTENDED) == 0)
        compiled++;
    const int status = compiled == PATTERNS ? lint() : EXIT_FAILURE;
    while (compiled > 0)
        regfree(&patterns[--compiled]);
    return status;
}
