/* SPDX-License-Identifier: GPL-3.0-or-later */
/* release_scan over a written release. The Host_Run linked here answers for yr, gh and the Shimmy
 * release tool, so no program runs. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"
#include <errno.h>

#define main release_scan_main
#include "release_scan.c"
#undef main

#define LINUX "MonkeyWars-1.0.0-linux-x86_64.run"
#define WINDOWS "MonkeyWars-1.0.0-windows-x86_64.exe"

static char calls[4096];

static void log_call(char *const arguments[]) {
    for (int i = 1; arguments[i] != nullptr; i++) {
        const size_t used = strlen(calls);
        Test_Check(Com_Format(calls + used, sizeof calls - used, "%s%c", arguments[i],
                              arguments[i + 1] != nullptr ? ' ' : '\n'),
                   "the text fits its buffer");
    }
}

/** The first line of the file a fake tool was handed. */
static const char *content(const char *path) {
    static char line[128];
    FILE *file = fopen(path, "r");
    Test_Check(file != nullptr && fgets(line, sizeof line, file) != nullptr, path);
    Test_Check(fclose(file) == 0, path);
    line[strcspn(line, "\n")] = '\0';
    return line;
}

/* The fake yr matches a file whose first line is MALWARE, fails for BROKEN and warns for WARNING.
 * The fake gh refuses a file whose first line is FORGED. */
bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    log_call(arguments);
    if (strcmp(arguments[0], "shimmy_release") == 0)
        return true;
    const bool yr = strcmp(arguments[0], "yr") == 0;
    Test_Check(yr || strcmp(arguments[0], "gh") == 0, "a tool of the release runs");
    const char *first = content(arguments[3]);
    if (yr && strcmp(first, "BROKEN") == 0) {
        (void)fputs("cannot read\n", errors);
        return false;
    }
    if (yr && strcmp(first, "WARNING") == 0)
        (void)fputs("warning[non_bool_expr]: non-boolean expression used as boolean\n", errors);
    if (yr && strcmp(first, "MALWARE") == 0)
        (void)fprintf(out, "Forge_Test %s\n", arguments[3]);
    if (!yr && strcmp(first, "FORGED") == 0) {
        (void)fputs("no matching attestation\n", errors);
        return false;
    }
    return fflush(out) == 0 && fflush(errors) == 0;
}

static int status_of;

static const char *run(const char *const words[]) {
    char *argv[20] = {(char *)"release_scan"};
    int argc = 1;
    for (; words[argc - 1] != nullptr; argc++)
        argv[argc] = (char *)words[argc - 1];
    return tool_test_errors(release_scan_main, argc, argv, "errors", &status_of);
}

#define RUN(...) run((const char *const[]){__VA_ARGS__, nullptr})

static void refused(const char *errors, const char *says) {
    Test_Check(status_of == EXIT_FAILURE && strstr(errors, says) != nullptr, says);
}

static const char *slurp(const char *path) {
    static char text[4096];
    FILE *file = fopen(path, "r");
    Test_Check(file != nullptr, path);
    text[fread(text, 1, sizeof text - 1, file)] = '\0';
    Test_Check(fclose(file) == 0, path);
    return text;
}

/** Writes the windows installer and lists what it holds in SHA256SUMS. */
static void release(const char *windows) {
    char first[65];
    char second[65];
    char sums[512];
    tool_test_text("rel/" WINDOWS, windows);
    Com_SHA256("linux installer\n", strlen("linux installer\n"), first);
    Com_SHA256(windows, strlen(windows), second);
    Test_Check(Com_Format(sums, sizeof sums, "%s  %s\n%s  %s\r\n", first, LINUX, second, WINDOWS),
               "the text fits its buffer");
    tool_test_text("rel/SHA256SUMS", sums);
    calls[0] = '\0';
}

/** A receipt holds one line with the word for each file of the release, SHA256SUMS last. */
static bool covers(const char *receipt, const char *word) {
    char want[1024];
    (void)release_assets("rel");
    size_t used = 0;
    for (int i = 0; i < asset_count; i++)
        used += (size_t)snprintf(want + used, sizeof want - used, "%s  %s  %s\n", assets[i].digest,
                                 assets[i].name, word);
    return asset_count == 3 && strcmp(assets[2].name, "SHA256SUMS") == 0 &&
           strstr(receipt, want) != nullptr;
}

#define SCAN(receipt)                                                                              \
    RUN("scan", "--release-dir", "rel", "--rules", "core.yar", "--receipt", receipt)
#define ATTEST(receipt, id)                                                                        \
    RUN("attest", "--release-dir", "rel", "--receipt", receipt, "--repo", "owner/name",            \
        "--attestation-id", id)

static void check_scan(void) {
    release("windows installer\n");
    Test_Check(*SCAN("yarax.txt") == '\0' && status_of == EXIT_SUCCESS, "a clean scan");
    Test_Check(strcmp(calls, "scan core.yar rel/" LINUX "\nscan core.yar rel/" WINDOWS
                             "\nscan core.yar rel/SHA256SUMS\n") == 0,
               "every file is scanned with the rules");
    char ruleset[65];
    char head[128];
    Com_SHA256("rule x { condition: false }\n", strlen("rule x { condition: false }\n"), ruleset);
    Test_Check(Com_Format(head, sizeof head, "Scanner: YARA-X\nRuleset: %s\n", ruleset),
               "the text fits its buffer");
    const char *receipt = slurp("yarax.txt");
    Test_Check(strncmp(receipt, head, strlen(head)) == 0 && covers(receipt, "clean") &&
                   strstr(receipt, "clean\nMatches: 0\nErrors: 0\n") != nullptr,
               "the scan receipt");

    Test_Check(remove("yarax.txt") == 0, "the receipt goes");
    release("WARNING\n");
    Test_Check(*SCAN("yarax.txt") == '\0' && status_of == EXIT_SUCCESS &&
                   covers(slurp("yarax.txt"), "clean"),
               "a ruleset warning is no match");

    Test_Check(remove("yarax.txt") == 0, "the receipt goes");
    release("MALWARE\n");
    refused(SCAN("yarax.txt"), "rule matched " WINDOWS);
    release("BROKEN\n");
    const char *errors = SCAN("yarax.txt");
    refused(errors, "scan failed for " WINDOWS);
    Test_Check(strstr(errors, "cannot read") != nullptr, "the scanner error is shown");
    refused(RUN("scan", "--release-dir", "rel", "--rules", "empty.yar", "--receipt", "yarax.txt"),
            "empty YARA-X rules");
    Test_Check(access("yarax.txt", F_OK) != 0, "a refused scan leaves no receipt");
}

static void check_release_folder(void) {
    release("windows installer\n");
    tool_test_text("rel/notes.txt", "extra\n");
    refused(RUN("assets", "--release-dir", "rel"), "do not match");
    Test_Check(remove("rel/notes.txt") == 0, "the extra file goes");
    tool_test_text("rel/" WINDOWS, "windows installer\ntampered\n");
    refused(SCAN("yarax.txt"), "does not match its SHA256SUMS digest");
    Test_Check(*calls == '\0', "no scan runs on a changed release");
    release("windows installer\n");
    refused(SCAN("rel/yarax.txt"), "must sit outside");
    Test_Check(access("rel/yarax.txt", F_OK) != 0, "no receipt in the release");
    tool_test_text("rel/SHA256SUMS", "nonsense\n");
    refused(RUN("assets", "--release-dir", "rel"), "malformed SHA256SUMS line 1");
    tool_test_text("rel/SHA256SUMS", "");
    refused(RUN("assets", "--release-dir", "rel"), "lists no file");
    refused(RUN("assets", "--release-dir", "gone"), "does not exist");
}

static void check_attest_and_verify(void) {
    release("windows installer\n");
    Test_Check(*ATTEST("attest.txt", "42") == '\0' && status_of == EXIT_SUCCESS, "attested");
    const char *receipt = slurp("attest.txt");
    Test_Check(strncmp(receipt, "Provider: GitHub Artifact Attestations\n", 39) == 0 &&
                   covers(receipt, "verified") &&
                   strstr(receipt, "verified\nAttestation: 42\n") != nullptr,
               "the attestation receipt");
    Test_Check(strstr(calls, "attestation verify rel/" LINUX " --repo owner/name\n") != nullptr,
               "gh checks each file");
    refused(ATTEST("none.txt", ""), "missing repository or attestation id");
    release("FORGED\n");
    const char *errors = ATTEST("none.txt", "42");
    refused(errors, "did not verify for " WINDOWS);
    Test_Check(strstr(errors, "no matching attestation") != nullptr &&
                   access("none.txt", F_OK) != 0,
               "a refused attestation leaves no receipt");

    release("windows installer\n");
    Test_Check(*RUN("verify", "attestation", "--release-dir", "rel", "--receipt", "attest.txt",
                    "--shimmy-release", "shimmy_release") == '\0' &&
                   status_of == EXIT_SUCCESS,
               "verified");
    Test_Check(strcmp(calls, "verify attestation attest.txt rel/" LINUX " rel/" WINDOWS
                             " rel/SHA256SUMS\n") == 0,
               "the receipt and every file go to the Shimmy release tool");
    refused(RUN("verify", "other", "--release-dir", "rel", "--receipt", "attest.txt",
                "--shimmy-release", "shimmy_release"),
            "yarax or attestation");
    refused(RUN("verify", "yarax", "--release-dir", "rel", "--receipt", "gone.txt",
                "--shimmy-release", "shimmy_release"),
            "missing yarax receipt");
    refused(RUN("scan", "--bogus", "x"), "unknown option");
    refused(RUN("scan", "--rules"), "needs a value");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    tool_test_folder("rel");
    Test_Check(remove("rel/notes.txt") == 0 || errno == ENOENT, "the file is removed");
    Test_Check(remove("rel/yarax.txt") == 0 || errno == ENOENT, "the file is removed");
    Test_Check(remove("yarax.txt") == 0 || errno == ENOENT, "the file is removed");
    Test_Check(remove("none.txt") == 0 || errno == ENOENT, "the file is removed");
    tool_test_text("rel/" LINUX, "linux installer\n");
    tool_test_text("core.yar", "rule x { condition: false }\n");
    tool_test_text("empty.yar", "");
    check_scan();
    check_release_folder();
    check_attest_and_verify();
    return EXIT_SUCCESS;
}
