/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Refuses a new G_Fatal in the code of the running game. G_Fatal ends the process, so a level that
 * lacks something, an empty menu backdrop or an unlucky draw must never reach one.
 *
 * Usage: fatal_lint ROOT          check the tracked C sources under code, without their tests
 *        fatal_lint ROOT --list   print every unjustified call as a row of the list
 *
 * A call is justified by a comment on its own lines or right above it that says which invariant is
 * broken when it runs, in three words or more:
 *     // invariant: every pack holds the Frag Tag body
 * F1 a call with no such comment that tools/ci/fatal_sites.txt does not list. The list holds the
 * calls from before this lint, each as its file and message, and only gets shorter.
 * F2 a call at or after a loop that draws random numbers or counts attempts, or after a call of a
 * function of the same file that holds one. Bad luck is no broken invariant, so the list does not
 * excuse it.
 * F3 a row of the list that no unjustified call matches. */
#include "host_checked.h"
#include "host_git.h"

#include <ctype.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define SITES "tools/ci/fatal_sites.txt"
#define BLANKS " \t\r\n"

enum {
    MOST_FUNCTIONS = 2048,
    MOST_COMMENTS = 16384,
    MOST_ROWS = 1024,
    REASON_WORDS = 3,
    USAGE = 2
};

typedef struct {
    size_t start;
    size_t end;
} Span;

typedef struct {
    Span name;
    Span body;
    size_t retry; /* Where its first retry begins, SIZE_MAX for none. */
} Function;

/** One file: its text, and the same text with every comment and literal blanked. */
typedef struct {
    const char *path;
    char *text;
    char *code;
    Span comments[MOST_COMMENTS];
    size_t comment_count;
    Function functions[MOST_FUNCTIONS];
    size_t function_count;
} Source;

typedef struct {
    char *text;
    bool used;
} Row;

static Source source;
static Row rows[MOST_ROWS];
static size_t row_count;
static int findings;

static char *read_text(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == nullptr)
        return nullptr;
    char *text = nullptr;
    size_t room = 0;
    const ssize_t length = getdelim(&text, &room, '\0', file);
    const bool whole = length >= 0 || feof(file) != 0;
    if (length < 0) {
        free(text);
        text = whole ? strdup("") : nullptr;
    }
    Host_Require(fclose(file) == 0, path);
    return text;
}

static bool is_word(char letter) {
    return isalnum((unsigned char)letter) != 0 || letter == '_';
}

/** Moves at past the next word before end. False when there is none. */
static bool next_word(const char *code, size_t *at, size_t end, Span *word) {
    size_t from = *at;
    while (from < end && !is_word(code[from]))
        from++;
    size_t to = from;
    while (to < end && is_word(code[to]))
        to++;
    *word = (Span){from, to};
    *at = to;
    return to > from;
}

static bool is(const char *code, Span word, const char *wanted) {
    const size_t length = strlen(wanted);
    return word.end - word.start == length && strncmp(code + word.start, wanted, length) == 0;
}

static size_t skip_blanks(const char *code, size_t at) {
    return at + strspn(code + at, BLANKS);
}

static size_t skip_blanks_back(const char *code, size_t at) {
    while (at > 0 && isspace((unsigned char)code[at - 1]) != 0)
        at--;
    return at;
}

/** The word that ends at the last character before at that is no blank. */
static Span word_before(const char *code, size_t at) {
    const size_t end = skip_blanks_back(code, at);
    size_t start = end;
    while (start > 0 && is_word(code[start - 1]))
        start--;
    return (Span){start, end};
}

static size_t line_of(const char *text, size_t at) {
    size_t line = 1;
    for (size_t i = 0; i < at; i++)
        line += text[i] == '\n';
    return line;
}

/** Where the comment that starts at at ends, or at when none starts there. */
static size_t comment_end(const char *text, size_t at) {
    if (strncmp(text + at, "//", 2) == 0)
        return at + strcspn(text + at, "\n");
    if (strncmp(text + at, "/*", 2) != 0)
        return at;
    const char *close = strstr(text + at + 2, "*/");
    return close == nullptr ? strlen(text) : (size_t)(close - text) + 2;
}

/** Where the literal that starts at at ends, or at when none starts there. The mark between the
 * digits of a number starts none. */
static size_t literal_end(const char *text, size_t at) {
    const char quote = text[at];
    const bool after_digit = at > 0 && isdigit((unsigned char)text[at - 1]) != 0;
    const bool letter = quote == '\'' && !after_digit;
    if (quote != '"' && !letter)
        return at;
    const char stops[] = {quote, '\\', '\n', '\0'};
    size_t end = at + 1 + strcspn(text + at + 1, stops);
    while (text[end] == '\\' && text[end + 1] != '\0')
        end += 2 + strcspn(text + end + 2, stops);
    return text[end] == quote ? end + 1 : end;
}

static void blank(char *code, size_t from, size_t to) {
    for (size_t at = from; at < to; at++)
        if (code[at] != '\n')
            code[at] = ' ';
}

/** Blanks the comments and literals of the code and notes where the comments stand. */
static void strip(void) {
    size_t at = 0;
    while (source.text[at] != '\0') {
        size_t end = comment_end(source.text, at);
        if (end > at) {
            Host_Require(source.comment_count < MOST_COMMENTS, "the comments of a file fit");
            source.comments[source.comment_count++] = (Span){at, end};
        } else {
            end = literal_end(source.text, at);
        }
        blank(source.code, at, end);
        at = end > at ? end : at + 1;
    }
}

/** The place after the bracket that closes the one at at. */
static size_t after_pair(const char *code, size_t at, char open, char close) {
    int depth = 0;
    for (; code[at] != '\0'; at++) {
        depth += (code[at] == open) - (code[at] == close);
        if (depth == 0)
            return at + 1;
    }
    return at;
}

static size_t after_statement(const char *code, size_t at) {
    at = skip_blanks(code, at);
    while (code[at] != '\0' && code[at] != ';' && code[at] != '{')
        at = code[at] == '(' ? after_pair(code, at, '(', ')') : at + 1;
    return code[at] == '{' ? after_pair(code, at, '{', '}') : at;
}

/** Where the loop that the word starts ends, or 0 when the word starts none. */
static size_t loop_end(const char *code, Span word) {
    if (is(code, word, "do"))
        return after_statement(code, word.end);
    const size_t head = skip_blanks(code, word.end);
    const bool loops = is(code, word, "for") || is(code, word, "while");
    return loops && code[head] == '(' ? after_statement(code, after_pair(code, head, '(', ')')) : 0;
}

/** Whether a word names a random draw or a count of attempts. */
static bool names_luck(const char *code, Span word) {
    static const char *const parts[] = {"random", "attempt", "retry", "retries"};
    static const char *const whole[] = {"rand", "tries"};
    char name[128];
    const size_t length = word.end - word.start;
    if (length >= sizeof name)
        return false;
    for (size_t i = 0; i < length; i++)
        name[i] = (char)tolower((unsigned char)code[word.start + i]);
    name[length] = '\0';
    for (size_t i = 0; i < sizeof parts / sizeof *parts; i++)
        if (strstr(name, parts[i]) != nullptr)
            return true;
    const char *last = strrchr(name, '_');
    last = last == nullptr ? name : last + 1;
    for (size_t i = 0; i < sizeof whole / sizeof *whole; i++)
        if (strcmp(last, whole[i]) == 0)
            return true;
    return false;
}

static bool holds_luck(const char *code, Span span) {
    Span word;
    for (size_t at = span.start; next_word(code, &at, span.end, &word);)
        if (names_luck(code, word))
            return true;
    return false;
}

/** Where the first loop of a body that tries its luck begins, or SIZE_MAX. */
static size_t first_retry_loop(const char *code, Span body) {
    Span word;
    for (size_t at = body.start; next_word(code, &at, body.end, &word);) {
        const size_t end = loop_end(code, word);
        if (end > 0 && holds_luck(code, (Span){word.start, end}))
            return word.start;
    }
    return SIZE_MAX;
}

/** The name before the parameters that end right before a body, empty when the brace opens none. */
static Span function_name(const char *code, size_t brace) {
    size_t at = skip_blanks_back(code, brace);
    if (at == 0 || code[at - 1] != ')')
        return (Span){0, 0};
    int depth = 0;
    do {
        at--;
        depth += (code[at] == ')') - (code[at] == '(');
    } while (at > 0 && depth > 0);
    return word_before(code, at);
}

/** Notes each function of the file. A brace in the first column ends one, so the two halves of a
 * condition of the preprocessor cannot run it on into the next. */
static void find_functions(void) {
    const char *code = source.code;
    size_t at = strcspn(code, "{");
    while (code[at] != '\0') {
        size_t end = after_pair(code, at, '{', '}');
        const char *column = strstr(code + at, "\n}");
        if (column != nullptr && (size_t)(column - code) + 2 < end)
            end = (size_t)(column - code) + 2;
        const Span name = function_name(code, at);
        if (name.end > name.start) {
            Host_Require(source.function_count < MOST_FUNCTIONS, "the functions of a file fit");
            const Span body = {at, end};
            source.functions[source.function_count++] =
                (Function){name, body, first_retry_loop(code, body)};
        }
        at = end + strcspn(code + end, "{");
    }
}

/** Whether the word calls a function of this file that retries. */
static bool calls_retry(const char *code, Span word) {
    if (code[skip_blanks(code, word.end)] != '(')
        return false;
    for (size_t i = 0; i < source.function_count; i++) {
        const Function *called = &source.functions[i];
        const size_t length = called->name.end - called->name.start;
        if (called->retry != SIZE_MAX && length == word.end - word.start &&
            strncmp(code + called->name.start, code + word.start, length) == 0)
            return true;
    }
    return false;
}

/** Gives a function the retry of what it calls. True when that is news. */
static bool take_retry(Function *function) {
    const size_t before = function->retry;
    Span word;
    for (size_t at = function->body.start; next_word(source.code, &at, function->body.end, &word);)
        if (word.start < function->retry && calls_retry(source.code, word))
            function->retry = word.start;
    return before == SIZE_MAX && function->retry != SIZE_MAX;
}

static void spread_retries(void) {
    bool news = true;
    while (news) {
        news = false;
        for (size_t i = 0; i < source.function_count; i++)
            news = take_retry(&source.functions[i]) || news;
    }
}

static bool after_retry(size_t at) {
    for (size_t i = 0; i < source.function_count; i++) {
        const Function *function = &source.functions[i];
        if (at >= function->body.start && at < function->body.end)
            return function->retry < at;
    }
    return false;
}

/** Whether a comment says which invariant a call guards. */
static bool gives_reason(Span comment) {
    static const char mark[] = "invariant:";
    const char *found = strstr(source.text + comment.start, mark);
    if (found == nullptr || (size_t)(found - source.text) >= comment.end)
        return false;
    int words = 0;
    Span word;
    for (size_t at = (size_t)(found - source.text) + strlen(mark);
         next_word(source.text, &at, comment.end, &word);)
        words++;
    return words >= REASON_WORDS;
}

/** Whether only blanks stand between the start of the line and at. */
static bool leads_line(size_t at) {
    while (at > 0 && source.code[at - 1] != '\n')
        if (isspace((unsigned char)source.code[--at]) == 0)
            return false;
    return true;
}

static bool is_justified(Span call) {
    const size_t first = line_of(source.text, call.start);
    const size_t last = line_of(source.text, call.end);
    for (size_t i = 0; i < source.comment_count; i++) {
        const Span comment = source.comments[i];
        if (!gives_reason(comment))
            continue;
        const size_t top = line_of(source.text, comment.start);
        const size_t bottom = line_of(source.text, comment.end);
        const bool beside = bottom >= first && top <= last;
        const bool above = bottom + 1 == first && leads_line(comment.start);
        if (beside || above)
            return true;
    }
    return false;
}

/** The row of a call: its file and its message, or its first argument when that is no literal. */
static char *row_of(size_t open) {
    const size_t start = skip_blanks(source.text, open + 1);
    size_t end = literal_end(source.text, start);
    if (end == start)
        end += strcspn(source.text + start, ",)");
    const size_t room = strlen(source.path) + (end - start) + 2;
    char *row = malloc(room);
    Host_Require(row != nullptr, "memory for a row");
    Host_Require(
        Com_Format(row, room, "%s %.*s", source.path, (int)(end - start), source.text + start),
        "the row fits its buffer");
    for (char *at = row; *at != '\0'; at++)
        if (*at == '\n')
            *at = ' ';
    return row;
}

/** Takes the row of a call out of the list. False when the list has none left. */
static bool take_row(const char *wanted) {
    for (size_t i = 0; i < row_count; i++)
        if (!rows[i].used && strcmp(rows[i].text, wanted) == 0) {
            rows[i].used = true;
            return true;
        }
    return false;
}

static void hit(const char *rule, size_t line, const char *what) {
    (void)fprintf(stderr, "fatal-lint: %s %s:%zu: %s\n", rule, source.path, line, what);
    findings++;
}

static void check_call(Span call, size_t open, bool listing) {
    if (is_justified(call))
        return;
    char *row = row_of(open);
    const size_t line = line_of(source.text, call.start);
    if (listing) {
        (void)puts(row);
    } else {
        const bool listed = take_row(row);
        if (after_retry(call.start))
            hit("F2", line, "G_Fatal after a retry: bad luck must not end the game");
        else if (!listed)
            hit("F1", line, "a new G_Fatal with no invariant comment");
    }
    free(row);
}

/** Checks every call of the file. The prototype and the definition follow a void. */
static void check_calls(bool listing) {
    const char *code = source.code;
    const size_t end = strlen(code);
    Span word;
    for (size_t at = 0; next_word(code, &at, end, &word);) {
        const size_t open = skip_blanks(code, word.end);
        if (!is(code, word, "G_Fatal") || code[open] != '(' ||
            is(code, word_before(code, word.start), "void"))
            continue;
        check_call((Span){word.start, after_pair(code, open, '(', ')')}, open, listing);
    }
}

static bool check_file(const char *path, bool listing) {
    source.path = path;
    source.comment_count = source.function_count = 0;
    source.text = read_text(path);
    source.code = source.text == nullptr ? nullptr : strdup(source.text);
    const bool read = source.code != nullptr;
    if (read) {
        strip();
        find_functions();
        spread_retries();
        check_calls(listing);
    } else {
        (void)fprintf(stderr, "fatal-lint: %s cannot be read\n", path);
    }
    free(source.code);
    free(source.text);
    return read;
}

/** A source of the running game: a C file outside every folder of tests. */
static bool is_checked(const char *path) {
    const char *dot = strrchr(path, '.');
    if (dot == nullptr || strstr(path, "/tests/") != nullptr)
        return false;
    return strcasecmp(dot, ".c") == 0 || strcasecmp(dot, ".h") == 0 || strcmp(dot, ".inc") == 0;
}

static bool check_tree(bool listing) {
    size_t length = 0;
    char *const arguments[] = {(char *)"git", (char *)"ls-files", (char *)"-z",
                               (char *)"--",  (char *)"code",     nullptr};
    char *names = Host_Output(arguments, nullptr, &length);
    if (names == nullptr)
        return false;
    bool read = true;
    size_t checked = 0;
    for (const char *path = names; path < names + length; path += strlen(path) + 1)
        /* A file deleted in the work tree is still tracked until its commit. */
        if (is_checked(path) && access(path, F_OK) == 0) {
            read = check_file(path, listing) && read;
            checked++;
        }
    free(names);
    if (checked == 0)
        (void)fprintf(stderr, "fatal-lint: no C source under code\n");
    return read && checked > 0;
}

/** Splits the list into its rows. Blank lines and lines that start with # are no rows. */
static void read_rows(char *list) {
    char *rest = nullptr;
    row_count = 0;
    for (char *line = strtok_r(list, "\n", &rest); line != nullptr;
         line = strtok_r(nullptr, "\n", &rest)) {
        if (*line == '#')
            continue;
        Host_Require(row_count < MOST_ROWS, "the rows of the list fit");
        rows[row_count++] = (Row){line, false};
    }
}

static void check_rows(void) {
    for (size_t i = 0; i < row_count; i++)
        if (!rows[i].used) {
            (void)fprintf(stderr, "fatal-lint: F3 " SITES ": no such call, remove the row: %s\n",
                          rows[i].text);
            findings++;
        }
}

int main(int argc, char **argv) {
    const bool listing = argc == 3 && strcmp(argv[2], "--list") == 0;
    const bool counted = argc == 2 || listing;
    if (!counted || chdir(argv[1]) != 0) {
        (void)fprintf(stderr, "usage: fatal_lint ROOT [--list]\n");
        return USAGE;
    }
    char *list = listing ? strdup("") : read_text(SITES);
    if (list == nullptr) {
        (void)fprintf(stderr, "fatal-lint: %s cannot be read\n", SITES);
        return USAGE;
    }
    findings = 0;
    read_rows(list);
    const bool read = check_tree(listing);
    check_rows();
    free(list);
    if (findings > 0)
        (void)fprintf(stderr,
                      "fatal-lint: %d finding(s). Handle what a level or a menu may lack. Where "
                      "only a broken invariant gets there, say so above the call: "
                      "/* invariant: <what always holds> */\n",
                      findings);
    if (findings > 0 || !read)
        return EXIT_FAILURE;
    if (!listing)
        (void)puts("fatal-lint: ok");
    return EXIT_SUCCESS;
}
