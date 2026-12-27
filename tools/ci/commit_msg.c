/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Single author, single line conventional commits: x(y): short sentence. A GitHub closing
 * reference, such as Fixes #123, stands on that one line. Every commit body, AI credit and multi
 * author trailer is refused. .githooks/commit-msg builds and runs this.
 *
 *   commit_msg MESSAGE_FILE */
#include <regex.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SUBJECT "^[a-z][a-z0-9-]*\\([a-z0-9._/-]+\\): [A-Za-z0-9].*$"
#define TWO_SENTENCES "\\.[[:space:]]+[A-Za-z0-9]"
#define TRAILER                                                                                    \
    "^[[:space:]]*(co-authored-by|co-committed-by|also-by|authored-by|generated-by|assisted-by|"   \
    "claude-session)[[:space:]]*:"
#define CREDIT                                                                                     \
    "(claude|anthropic|noreply@anthropic\\.com|claude\\.ai|generated with|openai|chatgpt|codex|"   \
    "copilot|gemini)"
#define OTHER_AUTHOR "(claude|anthropic|openai|codex|copilot|gemini|[,;&])"
#define SCISSORS "# ------------------------ >8 ------------------------"
enum { SUBJECT_LIMIT = 100 };

/** What the message holds, gathered over one read of it. */
typedef struct {
    char *subject;
    bool trailer;
    bool credit;
    bool body;
} Message;

static bool matches(const char *text, const char *pattern, int flags) {
    regex_t expression;
    if (regcomp(&expression, pattern, REG_EXTENDED | REG_NOSUB | flags) != 0) {
        (void)fprintf(stderr, "commit-msg: bad pattern %s\n", pattern);
        exit(EXIT_FAILURE);
    }
    const bool found = regexec(&expression, text, 0, NULL, 0) == 0;
    regfree(&expression);
    return found;
}

static int refuse(const char *why) {
    (void)fprintf(stderr, "commit-msg: %s\n", why);
    return 1;
}

/** Reads the message up to git's scissors line, without the comment lines. */
static bool read_message(FILE *file, Message *message) {
    char *line = NULL;
    size_t room = 0;
    bool whole = true;
    while (whole && getline(&line, &room, file) >= 0) {
        size_t length = strcspn(line, "\n");
        if (length > 0 && line[length - 1] == '\r')
            length--;
        line[length] = '\0';
        if (strcmp(line, SCISSORS) == 0)
            break;
        if (line[0] == '#')
            continue;
        message->trailer |= matches(line, TRAILER, REG_ICASE);
        message->credit |= matches(line, CREDIT, REG_ICASE);
        const bool blank = line[strspn(line, " \t\n\v\f\r")] == '\0';
        if (message->subject != NULL) {
            message->body |= !blank;
        } else if (line[strspn(line, " \t")] != '\0') {
            message->subject = strdup(line);
            whole = message->subject != NULL;
        }
    }
    free(line);
    return whole && ferror(file) == 0;
}

static int judge(const Message *message) {
    const char *subject = message->subject;
    if (subject == NULL)
        return refuse("empty commit message");
    if (!matches(subject, SUBJECT, 0)) {
        (void)refuse("subject must match 'x(y): short sentence'");
        (void)fprintf(stderr, "  got: %s\n", subject);
        return 1;
    }
    if (strlen(subject) > SUBJECT_LIMIT) {
        (void)fprintf(stderr, "commit-msg: subject exceeds 100 characters (%zu)\n", strlen(subject));
        return 1;
    }
    if (matches(subject, TWO_SENTENCES, 0))
        return refuse("subject must be a single short sentence");
    if (message->trailer)
        return refuse("single author only; co-author and attribution trailers are blocked");
    if (message->credit)
        return refuse("AI credits and attribution are blocked");
    if (message->body)
        return refuse("multi-line commit bodies are blocked; use one short subject line with no "
                      "body");
    static const char *const fields[] = {"GIT_AUTHOR_NAME", "GIT_AUTHOR_EMAIL",
                                         "GIT_COMMITTER_NAME", "GIT_COMMITTER_EMAIL"};
    for (size_t at = 0; at < sizeof fields / sizeof *fields; at++) {
        const char *value = getenv(fields[at]);
        if (value != NULL && matches(value, OTHER_AUTHOR, REG_ICASE)) {
            (void)fprintf(stderr, "commit-msg: single human author only (%s)\n", value);
            return 1;
        }
    }
    return 0;
}

int main(int argc, char **argv) {
    FILE *file = argc == 2 ? fopen(argv[1], "r") : NULL;
    if (file == NULL)
        return refuse("missing commit message file");
    Message message = {NULL, false, false, false};
    const bool read = read_message(file, &message);
    const bool closed = fclose(file) == 0;
    const int result = read && closed ? judge(&message) : refuse("the message file cannot be read");
    free(message.subject);
    return result;
}
