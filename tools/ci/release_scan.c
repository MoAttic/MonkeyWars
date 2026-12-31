/* SPDX-License-Identifier: GPL-3.0-or-later */
/* YARA-X scan and GitHub Artifact Attestation checks for a hosted release.
 *
 * Usage: release_scan assets --release-dir DIR
 *        release_scan scan --release-dir DIR --rules FILE --receipt FILE [--yr BIN]
 *        release_scan attest --release-dir DIR --receipt FILE --repo OWNER/NAME
 *                     --attestation-id ID [--gh BIN]
 *        release_scan verify yarax|attestation --release-dir DIR --receipt FILE --shimmy-release
 * BIN
 *
 * Every command first proves that SHA256SUMS lists every file of the release directory with its
 * exact digest. The receipts hold one line per file, SHA256SUMS included. The verify command hands
 * a receipt to the Shimmy release tool, which refuses a missing file, a changed digest, a match, an
 * error or an empty attestation id. */
#include "host_checked.h"
#include "host_run.h"
#include "qcommon/com_sha256.h"

#include <dirent.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SUMS "SHA256SUMS"

enum { PATH_ROOM = 4096, MOST_ASSETS = 64, NAME_ROOM = 256, OUTPUT_ROOM = 8192 };

typedef struct {
    char digest[65];
    char name[NAME_ROOM];
    char path[PATH_ROOM];
} Asset;

/* Every file of the release, SHA256SUMS last. */
static Asset assets[MOST_ASSETS];
static int asset_count;

static bool refuse(const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    (void)fputs("release_scan: ", stderr);
    (void)vfprintf(stderr, format, arguments);
    (void)fputc('\n', stderr);
    va_end(arguments);
    return false;
}

static bool digest_of(const char *path, char digest[65]) {
    FILE *file = fopen(path, "rb");
    if (file == nullptr)
        return false;
    ComSHA256 state;
    static unsigned char part[65536];
    Com_SHA256Begin(&state);
    for (size_t read = fread(part, 1, sizeof part, file); read > 0;
         read = fread(part, 1, sizeof part, file))
        Com_SHA256Update(&state, part, read);
    Com_SHA256End(&state, digest);
    const bool whole = !ferror(file);
    return fclose(file) == 0 && whole;
}

static bool is_plain_file(const char *path) {
    struct stat found;
    return lstat(path, &found) == 0 && S_ISREG(found.st_mode);
}

/** Whether a line is 64 hex digits, two spaces and a plain file name that fits. */
static bool well_formed(const char *line, size_t length) {
    if (length <= 66 || strspn(line, "0123456789abcdef") != 64)
        return false;
    if (line[64] != ' ' || line[65] != ' ')
        return false;
    return strchr(line + 66, '/') == nullptr && length - 66 < NAME_ROOM;
}

/** Adds one line of SHA256SUMS to the assets. */
static bool add_listed(const char *folder, char *line, int number) {
    line[strcspn(line, "\n")] = '\0';
    size_t length = strlen(line);
    if (length > 0 && line[length - 1] == '\r')
        line[--length] = '\0';
    if (!well_formed(line, length))
        return refuse("malformed %s line %d", SUMS, number);
    const char *name = line + 66;
    for (int i = 0; i < asset_count; i++)
        if (strcmp(assets[i].name, name) == 0)
            return refuse("%s lists %s twice or lists itself", SUMS, name);
    if (strcmp(name, SUMS) == 0)
        return refuse("%s lists %s twice or lists itself", SUMS, name);
    if (asset_count >= MOST_ASSETS - 1)
        return refuse("%s lists too many files", SUMS);
    Asset *asset = &assets[asset_count++];
    Host_Require(Com_Format(asset->digest, sizeof asset->digest, "%.64s", line),
                 "the text fits its buffer");
    Host_Require(Com_Format(asset->name, sizeof asset->name, "%s", name),
                 "the text fits its buffer");
    Host_Require(Com_Format(asset->path, sizeof asset->path, "%s/%s", folder, name),
                 "the text fits its buffer");
    return true;
}

/** The number of entries of the release folder, or -1 when one is no regular file. */
static int count_entries(const char *folder) {
    DIR *open_folder = opendir(folder);
    if (open_folder == nullptr)
        return -1;
    int present = 0;
    for (struct dirent *entry = readdir(open_folder); entry != nullptr && present >= 0;
         entry = readdir(open_folder)) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        char path[PATH_ROOM];
        Host_Require(Com_Format(path, sizeof path, "%s/%s", folder, entry->d_name),
                     "the text fits its buffer");
        if (is_plain_file(path)) {
            present++;
        } else {
            (void)refuse("%s in %s is not a regular file", entry->d_name, folder);
            present = -1;
        }
    }
    (void)closedir(open_folder);
    return present;
}

/** Fills the assets of the release folder after checking SHA256SUMS against the files. */
static bool release_assets(const char *folder) {
    struct stat found;
    char sums[PATH_ROOM];
    asset_count = 0;
    if (stat(folder, &found) != 0 || !S_ISDIR(found.st_mode))
        return refuse("release directory does not exist: %s", folder);
    Host_Require(Com_Format(sums, sizeof sums, "%s/%s", folder, SUMS), "the text fits its buffer");
    FILE *file = is_plain_file(sums) ? fopen(sums, "r") : nullptr;
    if (file == nullptr)
        return refuse("missing %s in %s", SUMS, folder);
    char line[PATH_ROOM];
    bool listed = true;
    for (int number = 1; listed && fgets(line, sizeof line, file) != nullptr; number++)
        listed = add_listed(folder, line, number);
    Host_Require(fclose(file) == 0, "the file closes");
    if (!listed)
        return false;
    if (asset_count == 0)
        return refuse("%s lists no file", SUMS);
    const int present = count_entries(folder);
    if (present < 0)
        return false;
    if (present != asset_count + 1)
        return refuse("the files of %s and the lines of %s do not match", folder, SUMS);
    for (int i = 0; i < asset_count; i++) {
        char digest[65];
        if (!digest_of(assets[i].path, digest))
            return refuse("a file of %s is missing or unreadable", folder);
        if (strcmp(digest, assets[i].digest) != 0)
            return refuse("a file of %s does not match its %s digest", folder, SUMS);
    }
    Asset *last = &assets[asset_count++];
    Host_Require(Com_Format(last->name, sizeof last->name, "%s", SUMS), "the text fits its buffer");
    Host_Require(Com_Format(last->path, sizeof last->path, "%s", sums), "the text fits its buffer");
    return digest_of(sums, last->digest) || refuse("cannot read %s", sums);
}

/** Writes the receipt through a temporary file, so a refusal leaves none behind. */
static bool write_receipt(const char *receipt, const char *folder, const char *head,
                          const char *word, const char *tail) {
    char parent[PATH_ROOM] = ".";
    char temporary[PATH_ROOM];
    const char *slash = strrchr(receipt, '/');
    if (slash != nullptr)
        Host_Require(Com_Format(parent, sizeof parent, "%.*s",
                                (int)(slash == receipt ? 1 : slash - receipt), receipt),
                     "the text fits its buffer");
    struct stat outside;
    struct stat release;
    if (stat(parent, &outside) != 0 || !S_ISDIR(outside.st_mode))
        return refuse("parent directory does not exist: %s", parent);
    if (stat(folder, &release) == 0 && release.st_dev == outside.st_dev &&
        release.st_ino == outside.st_ino)
        return refuse("the receipt %s must sit outside the release directory it covers", receipt);
    Host_Require(Com_Format(temporary, sizeof temporary, "%s.tmp", receipt),
                 "the text fits its buffer");
    FILE *file = fopen(temporary, "w");
    if (file == nullptr)
        return refuse("cannot write %s", temporary);
    (void)fputs(head, file);
    for (int i = 0; i < asset_count; i++)
        (void)fprintf(file, "%s  %s  %s\n", assets[i].digest, assets[i].name, word);
    (void)fputs(tail, file);
    const bool wrote = !ferror(file);
    const bool placed = fclose(file) == 0 && wrote && rename(temporary, receipt) == 0;
    return placed || refuse("cannot write %s", receipt);
}

/** Reads what a program left in a temporary file, without the line ends at its end. */
static const char *printed(FILE *file, char text[OUTPUT_ROOM]) {
    size_t length = fseek(file, 0, SEEK_SET) == 0 ? fread(text, 1, OUTPUT_ROOM - 1, file) : 0;
    while (length > 0 && text[length - 1] == '\n')
        length--;
    text[length] = '\0';
    return text;
}

typedef struct {
    const char *folder;
    const char *rules;
    const char *receipt;
    const char *repository;
    const char *attestation;
    const char *yr;
    const char *gh;
    const char *shimmy;
} Options;

static bool read_options(int count, char **words, const char *allowed, Options *options) {
    const struct {
        const char *name;
        const char **value;
    } known[] = {{"--release-dir", &options->folder},
                 {"--rules", &options->rules},
                 {"--receipt", &options->receipt},
                 {"--repo", &options->repository},
                 {"--attestation-id", &options->attestation},
                 {"--yr", &options->yr},
                 {"--gh", &options->gh},
                 {"--shimmy-release", &options->shimmy}};
    for (int i = 0; i < count; i += 2) {
        if (i + 1 >= count)
            return refuse("option %s needs a value", words[i]);
        char padded[64];
        Host_Require(Com_Format(padded, sizeof padded, " %s ", words[i]),
                     "the text fits its buffer");
        size_t option = 0;
        while (option < sizeof known / sizeof known[0] && strcmp(known[option].name, words[i]) != 0)
            option++;
        if (option == sizeof known / sizeof known[0] || strstr(allowed, padded) == nullptr)
            return refuse("unknown option: %s", words[i]);
        *known[option].value = words[i + 1];
    }
    return true;
}

static bool given(const char *value) {
    return value != nullptr && *value != '\0';
}

/** Scans each file on its own, so a match or an error names the file. Matches print on stdout.
 * Compiler warnings stay on stderr, so a benign ruleset warning is no match. */
static bool scan_file(const Options *options, Asset *asset) {
    FILE *out = tmpfile();
    FILE *errors = tmpfile();
    bool clean = false;
    static char text[OUTPUT_ROOM];
    static char wrong[OUTPUT_ROOM];
    char *const scan[] = {(char *)options->yr, (char *)"scan", (char *)options->rules, asset->path,
                          nullptr};
    if (out == nullptr || errors == nullptr) {
        (void)refuse("no temporary file");
    } else if (!Host_Run(scan, out, errors)) {
        (void)printed(out, text);
        (void)refuse("YARA-X scan failed for %s: %s%s%s", asset->name, text,
                     *text != '\0' ? " " : "", printed(errors, wrong));
    } else if (*printed(out, text) != '\0') {
        (void)refuse("YARA-X rule matched %s: %s", asset->name, text);
    } else {
        clean = true;
    }
    if (out != nullptr)
        Host_Require(fclose(out) == 0, "the file closes");
    if (errors != nullptr)
        Host_Require(fclose(errors) == 0, "the file closes");
    return clean;
}

static bool scan(const Options *options) {
    if (!given(options->folder) || !given(options->rules) || !given(options->receipt))
        return refuse("usage: release_scan scan --release-dir DIR --rules FILE --receipt FILE "
                      "[--yr BIN]");
    struct stat found;
    if (stat(options->rules, &found) != 0 || found.st_size == 0)
        return refuse("missing or empty YARA-X rules file: %s", options->rules);
    if (!release_assets(options->folder))
        return false;
    for (int i = 0; i < asset_count; i++)
        if (!scan_file(options, &assets[i]))
            return false;
    char ruleset[65];
    char head[128];
    if (!digest_of(options->rules, ruleset))
        return refuse("cannot read %s", options->rules);
    Host_Require(Com_Format(head, sizeof head, "Scanner: YARA-X\nRuleset: %s\n", ruleset),
                 "the text fits its buffer");
    return write_receipt(options->receipt, options->folder, head, "clean",
                         "Matches: 0\nErrors: 0\n");
}

static bool attest(const Options *options) {
    if (!given(options->folder) || !given(options->receipt))
        return refuse("usage: release_scan attest --release-dir DIR --receipt FILE "
                      "--repo OWNER/NAME --attestation-id ID [--gh BIN]");
    if (!given(options->repository) || !given(options->attestation))
        return refuse("missing repository or attestation id");
    if (!release_assets(options->folder))
        return false;
    for (int i = 0; i < asset_count; i++) {
        FILE *out = tmpfile();
        if (out == nullptr)
            return refuse("no temporary file");
        static char text[OUTPUT_ROOM];
        char *const check[] = {
            (char *)options->gh, (char *)"attestation",       (char *)"verify", assets[i].path,
            (char *)"--repo",    (char *)options->repository, nullptr};
        const bool verified = Host_Run(check, out, out);
        (void)printed(out, text);
        Host_Require(fclose(out) == 0, "the file closes");
        if (!verified)
            return refuse("attestation did not verify for %s: %s", assets[i].name, text);
    }
    char tail[512];
    Host_Require(Com_Format(tail, sizeof tail, "Attestation: %s\n", options->attestation),
                 "the text fits its buffer");
    return write_receipt(options->receipt, options->folder,
                         "Provider: GitHub Artifact Attestations\n", "verified", tail);
}

static bool verify(const char *kind, const Options *options) {
    if (!given(options->folder) || !given(options->receipt) || !given(options->shimmy))
        return refuse("usage: release_scan verify yarax|attestation --release-dir DIR "
                      "--receipt FILE --shimmy-release BIN");
    struct stat found;
    if (stat(options->receipt, &found) != 0 || !S_ISREG(found.st_mode))
        return refuse("missing %s receipt %s", kind, options->receipt);
    if (!release_assets(options->folder))
        return false;
    char *arguments[MOST_ASSETS + 5] = {(char *)options->shimmy, (char *)"verify", (char *)kind,
                                        (char *)options->receipt};
    for (int i = 0; i < asset_count; i++)
        arguments[4 + i] = assets[i].path;
    arguments[4 + asset_count] = nullptr;
    return Host_Run(arguments, stdout, nullptr) || refuse("the %s receipt is refused", kind);
}

/** The assets command: prints the proven digest and name of every file. */
static bool list_assets(int argc, char **argv) {
    const bool done = argc == 4 && strcmp(argv[2], "--release-dir") == 0
                          ? release_assets(argv[3])
                          : refuse("usage: release_scan assets --release-dir DIR");
    for (int i = 0; done && i < asset_count; i++)
        (void)printf("%s  %s\n", assets[i].digest, assets[i].name);
    return done;
}

/** The verify command, whose first word is the kind of receipt. */
static bool verify_command(int argc, char **argv, Options *options) {
    const char *kind = argc >= 3 ? argv[2] : "";
    if (strcmp(kind, "yarax") != 0 && strcmp(kind, "attestation") != 0)
        return refuse("receipt kind is yarax or attestation");
    return read_options(argc - 3, argv + 3, " --release-dir  --receipt  --shimmy-release ",
                        options) &&
           verify(kind, options);
}

int main(int argc, char **argv) {
    Options options = {.yr = "yr", .gh = "gh"};
    const char *command = argc >= 2 ? argv[1] : "";
    bool done = false;
    if (strcmp(command, "assets") == 0) {
        done = list_assets(argc, argv);
    } else if (strcmp(command, "scan") == 0) {
        done = read_options(argc - 2, argv + 2, " --release-dir  --rules  --receipt  --yr ",
                            &options) &&
               scan(&options);
    } else if (strcmp(command, "attest") == 0) {
        done =
            read_options(argc - 2, argv + 2,
                         " --release-dir  --receipt  --repo  --attestation-id  --gh ", &options) &&
            attest(&options);
    } else if (strcmp(command, "verify") == 0) {
        done = verify_command(argc, argv, &options);
    } else {
        done = refuse("usage: release_scan assets|scan|attest|verify ...");
    }
    return done ? EXIT_SUCCESS : EXIT_FAILURE;
}
