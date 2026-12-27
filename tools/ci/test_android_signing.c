/* SPDX-License-Identifier: GPL-3.0-or-later */
/* android_signing over written key folders. The Host_Run linked here answers for the Secrets tool,
 * so no program runs. Takes a work folder. */
#include "tool_test.h"

#include <fcntl.h>

#define main android_signing_main
#include "android_signing.c"
#undef main

/* "\376\355\376\355fake-jks-bytes" and its base64. */
#define KEYSTORE                                                                                   \
    "\xfe\xed\xfe\xed"                                                                             \
    "fake-jks-bytes"
#define ENCODED "/u3+7WZha2UtamtzLWJ5dGVz"

/* What the fake vault answers for each subject: a JSON string body, "refuse:CODE", nullptr for a
 * missing secret, or "noise" for an answer that is no JSON. */
static const char *vault[SECRETS];

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "secrets tool") == 0 && strcmp(arguments[1], "Secret") == 0 &&
                   strcmp(arguments[2], "Plaintext") == 0 &&
                   strcmp(arguments[3], "Describe") == 0 && strcmp(arguments[4], "--Subject") == 0,
               "the Secrets tool is asked for one plaintext");
    int secret = 0;
    while (secret < SECRETS && strcmp(arguments[5], subjects[secret]) != 0)
        secret++;
    Test_Check(secret < SECRETS, "a subject of the release key");
    const char *held = vault[secret];
    const bool refused = held == nullptr || strncmp(held, "refuse:", strlen("refuse:")) == 0;
    if (refused)
        (void)fprintf(out,
                      "{\"Metadata\":{\"Result\":\"Error\"},"
                      "\"Response\":{\"Error\":{\"Code\":\"%s\"}}}",
                      held == nullptr ? "SecretMissing" : held + strlen("refuse:"));
    else if (strcmp(held, "noise") == 0)
        (void)fputs("not json", out);
    else
        (void)fprintf(out,
                      "{\"Metadata\":{\"Result\":\"Success\"},"
                      "\"Response\":{\"Revision\":1,\"Value\":\"%s\"}}",
                      held);
    return fflush(out) == 0 && !refused;
}

static int status_of;

static const char *run(const char *command, const char *folder) {
    char *argv[] = {(char *)"android_signing", (char *)command, (char *)folder, nullptr};
    return tool_test_errors(android_signing_main, folder == nullptr ? 2 : 3, argv, "errors",
                            &status_of);
}

static void full_vault(void) {
    vault[0] = ENCODED;
    vault[1] = "release-alias";
    vault[2] = "store-secret-value\\n";
    vault[3] = "key-secret-value";
}

static void fresh_folder(void) {
    Test_Check(chmod("key", 0700) == 0 || access("key", F_OK) != 0, "the old folder opens");
    Test_Check(wipe_folder("key") && mkdir("key", 0700) == 0 && chmod("key", 0700) == 0,
               "an empty key folder");
}

static bool is_empty(void) {
    return rmdir("key") == 0 && mkdir("key", 0700) == 0;
}

static void holds(const char *path, const char *bytes) {
    char text[256];
    struct stat found;
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, path);
    const size_t length = fread(text, 1, sizeof text, file);
    Test_Check(fclose(file) == 0 && length == strlen(bytes) && memcmp(text, bytes, length) == 0,
               path);
    Test_Check(stat(path, &found) == 0 && (found.st_mode & 0777) == 0600, path);
}

static void fails(const char *says) {
    const char *errors = run("fetch", "key");
    Test_Check(status_of == EXIT_FAILURE && strstr(errors, says) != nullptr, says);
    Test_Check(is_empty(), says);
}

static void check_fetch(void) {
    full_vault();
    fresh_folder();
    Test_Check(unsetenv("CI_ANDROID_SECRETS") == 0, "no Secrets tool");
    fails("CI_ANDROID_SECRETS");
    Test_Check(setenv("CI_ANDROID_SECRETS", "  secrets tool\n", 1) == 0, "the Secrets tool");
    const char *errors = run("fetch", "key");
    Test_Check(status_of == EXIT_SUCCESS && *errors == '\0', "a fetch prints nothing");
    holds("key/keystore.jks", KEYSTORE);
    holds("key/alias", "release-alias");
    holds("key/storepass", "store-secret-value");
    holds("key/keypass", "key-secret-value");
    errors = run("fetch", "key");
    Test_Check(status_of == EXIT_FAILURE && strstr(errors, "refusing to overwrite") != nullptr,
               "a file that is there is not overwritten");

    fresh_folder();
    memset(vault, 0, sizeof vault);
    Test_Check(*run("fetch", "key") == '\0' && status_of == ABSENT && is_empty(),
               "no release key at all is exit 3");
    full_vault();
    vault[3] = nullptr;
    fails("AndroidReleaseKeyPassToken");
    for (int i = 0; i < SECRETS; i++)
        vault[i] = "refuse:VaultLocked";
    fails("VaultLocked");
    full_vault();
    vault[2] = "refuse:VaultUnavailable";
    fails("VaultUnavailable");
    full_vault();
    vault[2] = "\\r\\n";
    fails("empty value");
    full_vault();
    vault[1] = "";
    fails("empty value");
    full_vault();
    vault[0] = "not*base64";
    fails("is not base64");
    full_vault();
    vault[0] = "\\n";
    fails("decodes to nothing");
    full_vault();
    vault[1] = "noise";
    fails("no readable answer");
    full_vault();
    Test_Check(chmod("key", 0755) == 0, "an open folder");
    const char *open_errors = run("fetch", "key");
    Test_Check(status_of == EXIT_FAILURE && strstr(open_errors, "0700") != nullptr,
               "an open folder is refused");
}

/** True when every byte of the unlinked file behind the descriptor is zero. */
static bool zeroed(int file) {
    char byte = 1;
    size_t bytes = 0;
    while (read(file, &byte, 1) == 1) {
        if (byte != 0)
            return false;
        bytes++;
    }
    return bytes > 0 && close(file) == 0;
}

static void check_wipe(void) {
    full_vault();
    fresh_folder();
    Test_Check(*run("fetch", "key") == '\0' && status_of == EXIT_SUCCESS, "a key to wipe");
    int file = open("key/keystore.jks", O_RDONLY);
    Test_Check(file >= 0, "the keystore stays open");
    Test_Check(*run("wipe", "key") == '\0' && status_of == EXIT_SUCCESS && access("key", F_OK) != 0,
               "the folder goes");
    Test_Check(zeroed(file), "the keystore is zeroed before it goes");
    Test_Check(*run("wipe", "key") == '\0' && status_of == EXIT_SUCCESS,
               "a folder that is not there is wiped");
    fresh_folder();
    tool_test_text("key/storepass", "secret");
    Test_Check(chmod("key/storepass", 0400) == 0, "a read only file");
    file = open("key/storepass", O_RDONLY);
    Test_Check(file >= 0 && *run("wipe", "key") == '\0' && status_of == EXIT_SUCCESS,
               "a read only file goes");
    Test_Check(zeroed(file), "a read only file is zeroed too");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    check_fetch();
    check_wipe();
    Test_Check(strstr(run("fetch", nullptr), "usage:") != nullptr && status_of == 2, "usage");
    Test_Check(strstr(run("keep", "key"), "usage:") != nullptr && status_of == 2, "usage");
    return EXIT_SUCCESS;
}
