/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The spec wiki: required pages, markdown bounds, banned characters, page links and the mirror
 * workflow. It reads the files of the checkout named by its one argument.
 * .github/workflows/wiki.yml builds it alone before a mirror. */
#include "qcommon/com_format.h"
#include "test_check.h"

#include <ctype.h>
#include <dirent.h>
#include <string.h>
#include <unistd.h>

enum { MOST_LINES = 150, MOST_BYTES = 8192, FILE_ROOM = 65536, PATH_ROOM = 512 };

static int failures;

static void bad(const char *path, const char *what) {
    (void)fprintf(stderr, "wiki: %s %s\n", path, what);
    failures++;
}

/** The whole text of a file, or nullptr when it is missing. One text is held at a time. */
static const char *read_text(const char *path, size_t *length) {
    static char text[FILE_ROOM];
    FILE *file = fopen(path, "rb");
    if (file == nullptr)
        return nullptr;
    *length = fread(text, 1, sizeof text - 1, file);
    Test_Check(ferror(file) == 0 && fclose(file) == 0, path);
    text[*length] = '\0';
    return text;
}

/** True when the text names a house reference in any letter case. */
static bool leaks(const char *text) {
    /* The words are assembled so this file itself carries none of them. */
    static const char *const words[] = {".a"
                                        "bu",
                                        ".git"
                                        "ea",
                                        "/m"
                                        "nt/"};
    for (size_t word = 0; word < sizeof words / sizeof words[0]; word++)
        for (const char *at = text; *at != '\0'; at++) {
            size_t i = 0;
            while (words[word][i] != '\0' && tolower((unsigned char)at[i]) == words[word][i])
                i++;
            if (words[word][i] == '\0')
                return true;
        }
    return false;
}

/** Every link to a bare page name has its page. */
static void check_links(const char *path, const char *text) {
    for (const char *at = strstr(text, "]("); at != nullptr; at = strstr(at + 2, "](")) {
        const char *name = at + 2;
        size_t length = 0;
        while (isalnum((unsigned char)name[length]) || name[length] == '-')
            length++;
        if (length == 0 || name[length] != ')')
            continue;
        char page[PATH_ROOM];
        Test_Check(Com_Format(page, sizeof page, "wiki/%.*s.md", (int)length, name),
                   "the text fits its buffer");
        if (access(page, F_OK) != 0)
            bad(path, "links a missing page");
    }
}

static void check_page(const char *path) {
    size_t length = 0;
    const char *text = read_text(path, &length);
    if (text == nullptr) {
        bad(path, "is missing");
        return;
    }
    size_t lines = 0;
    for (size_t i = 0; i < length; i++)
        lines += text[i] == '\n';
    if (lines > MOST_LINES)
        bad(path, "has more than 150 lines");
    if (length > MOST_BYTES)
        bad(path, "has more than 8192 bytes");
    if (strstr(text, "\xc2\xb7") != nullptr)
        bad(path, "has a centered dot");
    if (strstr(text, "\xe2\x80\x93") != nullptr || strstr(text, "\xe2\x80\x94") != nullptr)
        bad(path, "has a dash family character");
    if (leaks(text))
        bad(path, "leaks a house reference");
}

static void check_pages(void) {
    static const char *const required[] = {"Home",
                                           "_Sidebar",
                                           "Engine-Quirks-Erased",
                                           "Gameplay-Quirks-Preserved",
                                           "Movement-and-Feel-Spec",
                                           "Extensions",
                                           "Quake3-Clean-Code-Audit",
                                           "Source-Console-and-Loader"};
    for (size_t i = 0; i < sizeof required / sizeof required[0]; i++) {
        char path[PATH_ROOM];
        Test_Check(Com_Format(path, sizeof path, "wiki/%s.md", required[i]),
                   "the text fits its buffer");
        if (access(path, F_OK) != 0)
            bad(path, "is missing");
    }
    check_page("docs/EngineQuirks.md");
    DIR *folder = opendir("wiki");
    Test_Check(folder != nullptr, "the wiki folder opens");
    for (const struct dirent *entry = readdir(folder); entry != nullptr; entry = readdir(folder)) {
        const size_t length = strlen(entry->d_name);
        if (entry->d_name[0] == '.' || length < 3 || strcmp(entry->d_name + length - 3, ".md") != 0)
            continue;
        char path[PATH_ROOM];
        Test_Check(Com_Format(path, sizeof path, "wiki/%s", entry->d_name),
                   "the text fits its buffer");
        check_page(path);
        size_t bytes = 0;
        const char *text = read_text(path, &bytes);
        if (text != nullptr)
            check_links(path, text);
    }
    Test_Check(closedir(folder) == 0, "the wiki folder closes");
}

static void check_workflow(void) {
    static const char path[] = ".github/workflows/wiki.yml";
    static const char *const required[] = {"workflow_dispatch", "'wiki/**'",    "branches: [main]",
                                           "contents: write",   "github.token", ".wiki.git"};
    size_t length = 0;
    const char *text = read_text(path, &length);
    if (text == nullptr) {
        bad(path, "is missing");
        return;
    }
    for (size_t i = 0; i < sizeof required / sizeof required[0]; i++)
        if (strstr(text, required[i]) == nullptr)
            bad(path, required[i]);
    if (strstr(text, "secrets.") != nullptr)
        bad(path, "uses a secret");
    if (leaks(text))
        bad(path, "leaks a house reference");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "the source folder is given");
    Test_Check(chdir(argv[1]) == 0, "the source folder opens");
    check_pages();
    check_workflow();
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
