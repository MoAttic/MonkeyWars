/* SPDX-License-Identifier: GPL-3.0-or-later */
/* android_apk over a written SDK, key folder and certificate. The Host_Run linked here answers for
 * zipalign and apksigner, so no program runs. Takes a work folder and the checkout. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#define main android_apk_main
#include "android_apk.c"
#undef main

#define DIGEST "655c0f1749dca288b1aff23f31c36b8f694f6935b3accf36492d9933b32dea62"
#define UPPER "655C0F1749DCA288B1AFF23F31C36B8F694F6935B3ACCF36492D9933B32DEA62"

static bool unaligned;
static bool bad_signature;
static const char *scheme_v2 = "true";
static const char *subject;
static const char *digest = DIGEST;
static int signers = 1;
static char signed_with[4096];

static bool tool_named(const char *program, const char *name) {
    const char *slash = strrchr(program, '/');
    return slash != nullptr && strcmp(slash + 1, name) == 0 &&
           strncmp(program, "sdk/build-tools/35.0.0/", strlen("sdk/build-tools/35.0.0/")) == 0;
}

static bool sign(char *const arguments[]) {
    const char *out = nullptr;
    int last = 0;
    signed_with[0] = '\0';
    for (int i = 2; arguments[i] != nullptr; i++) {
        (void)strcat(strcat(signed_with, arguments[i]), " ");
        if (strcmp(arguments[i], "--out") == 0)
            out = arguments[i + 1];
        last = i;
    }
    Test_Check(out != nullptr && strstr(arguments[last], "aligned.apk") != nullptr,
               "apksigner signs the aligned apk");
    tool_test_text(out, "apk\nsigned\n");
    return true;
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    if (tool_named(arguments[0], "zipalign")) {
        Test_Check(strcmp(arguments[2], "-P") == 0 && strcmp(arguments[3], "16") == 0,
                   "pages of 16 KiB");
        if (strcmp(arguments[1], "-c") == 0)
            return !unaligned;
        Test_Check(strcmp(arguments[1], "-f") == 0, "zipalign writes anew");
        tool_test_text(arguments[6], "apk\n");
        return true;
    }
    Test_Check(tool_named(arguments[0], "apksigner"), "only the build tools run");
    if (strcmp(arguments[1], "sign") == 0)
        return sign(arguments);
    Test_Check(strcmp(arguments[1], "verify") == 0 && strcmp(arguments[3], "--print-certs") == 0,
               "apksigner prints the certificates");
    if (bad_signature)
        return false;
    (void)fprintf(out, "Verifies\nVerified using v2 scheme (APK Signature Scheme v2): %s\n",
                  scheme_v2);
    for (int i = 1; i <= signers; i++)
        (void)fprintf(out, "Signer #%d certificate DN: %s\n", i, subject);
    (void)fprintf(out, "Signer #1 certificate SHA-256 digest: %s\n", digest);
    return fflush(out) == 0;
}

static int status_of;

static const char *run(const char *command, const char *apk, const char *keydir) {
    char *argv[] = {(char *)"android_apk", (char *)".",    (char *)command,
                    (char *)apk,           (char *)keydir, nullptr};
    static char printed[4096];
    static char errors[4096];
    const int argc = command == nullptr ? 2 : apk == nullptr ? 3 : keydir == nullptr ? 4 : 5;
    const int kept = dup(STDOUT_FILENO);
    FILE *out = fopen("out", "w");
    Test_Check(kept >= 0 && out != nullptr && fflush(stdout) == 0 &&
                   dup2(fileno(out), STDOUT_FILENO) >= 0,
               "the output is kept");
    tool_test_capture(android_apk_main, argc, argv, "errors", stderr, errors, sizeof errors,
                      &status_of);
    Test_Check(fflush(stdout) == 0 && dup2(kept, STDOUT_FILENO) >= 0 && close(kept) == 0 &&
                   fclose(out) == 0,
               "the output returns");
    FILE *read = fopen("out", "r");
    Test_Check(read != nullptr, "the output opens");
    printed[fread(printed, 1, sizeof printed - 1, read)] = '\0';
    Test_Check(fclose(read) == 0, "the output closes");
    return errors;
}

static void passes(const char *what) {
    Test_Check(*run("verify", "app.apk", nullptr) == '\0' && status_of == EXIT_SUCCESS, what);
}

static void refused(const char *command, const char *apk, const char *keydir, const char *says) {
    const char *errors = run(command, apk, keydir);
    Test_Check(status_of != EXIT_SUCCESS && strstr(errors, says) != nullptr, says);
}

/** The tracked expectation carries a subject and a SHA-256 of 32 pairs. */
static void read_tracked(const char *checkout, Signer *tracked) {
    char path[PATH_ROOM];
    Test_Check(Com_Format(path, sizeof path, "%s/tools/ci/android_cert.txt", checkout),
               "the text fits its buffer");
    Test_Check(wanted_signer(path, tracked) && strlen(tracked->digest) == 64 &&
                   strspn(tracked->digest, "0123456789abcdef") == 64,
               "the tracked certificate file");
}

static void check_verify(void) {
    passes("the expected signer");
    digest = UPPER;
    passes("the digest in either case");
    digest = DIGEST;
    const char *expected = subject;
    subject = "CN=Test Key";
    refused("verify", "app.apk", nullptr, "signer subject is");
    subject = expected;
    digest = "00";
    refused("verify", "app.apk", nullptr, "signer SHA-256 is");
    digest = DIGEST;
    scheme_v2 = "false";
    refused("verify", "app.apk", nullptr, "no valid v2 signature");
    scheme_v2 = "true";
    signers = 2;
    refused("verify", "app.apk", nullptr, "exactly one signer");
    signers = 1;
    bad_signature = true;
    refused("verify", "app.apk", nullptr, "apksigner refused");
    bad_signature = false;
    unaligned = true;
    refused("verify", "app.apk", nullptr, "not 16 KiB aligned");
    unaligned = false;
    Test_Check(setenv("ANDROID_APK_DENY", "MoAttic", 1) == 0, "a deny list");
    refused("verify", "app.apk", nullptr, "matches the deny list");
    Test_Check(setenv("ANDROID_APK_DENY", "(", 1) == 0, "a bad deny list");
    refused("verify", "app.apk", nullptr, "not a usable extended regex");
    Test_Check(unsetenv("ANDROID_APK_DENY") == 0, "no deny list");
    refused("verify", "missing.apk", nullptr, "missing missing.apk");
    Test_Check(setenv("ANDROID_HOME", "none", 1) == 0, "no SDK");
    refused("verify", "app.apk", nullptr, "missing none/build-tools");
    Test_Check(setenv("ANDROID_HOME", "sdk", 1) == 0, "the SDK returns");
}

static void check_sign(void) {
    tool_test_text("key/keystore.jks", "ks\n");
    tool_test_text("key/alias", "alias1");
    tool_test_text("key/storepass", "pw1");
    tool_test_text("key/keypass", "pw2");
    Test_Check(*run("sign", "app.apk", "key") == '\0' && status_of == EXIT_SUCCESS, "it signs");
    char text[64] = "";
    FILE *apk = fopen("app.apk", "r");
    Test_Check(apk != nullptr && fread(text, 1, sizeof text - 1, apk) > 0 && fclose(apk) == 0 &&
                   strstr(text, "signed") != nullptr,
               "the signed apk takes the place of the input");
    Test_Check(strstr(signed_with, "--ks key/keystore.jks ") != nullptr &&
                   strstr(signed_with, "--ks-key-alias alias1 ") != nullptr &&
                   strstr(signed_with, "--ks-pass file:key/storepass ") != nullptr &&
                   strstr(signed_with, "--key-pass file:key/keypass ") != nullptr,
               "the four key files are used");
    Test_Check(strstr(signed_with, "pw1") == nullptr && strstr(signed_with, "pw2") == nullptr,
               "no password reaches the command line");
    Test_Check(remove("key/keypass") == 0, "a key file goes");
    refused("sign", "app.apk", "key", "missing key/keypass");
}

int main(int argc, char **argv) {
    static const char *const folders[] = {"sdk",   "sdk/build-tools", "sdk/build-tools/35.0.0",
                                          "tools", "tools/ci",        "key"};
    static Signer tracked;
    Test_Check(argc == 3, "a work folder and the checkout are given");
    read_tracked(argv[2], &tracked);
    subject = tracked.subject;
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++)
        tool_test_folder(folders[i]);
    tool_test_text("sdk/build-tools/35.0.0/zipalign", "");
    tool_test_text("sdk/build-tools/35.0.0/apksigner", "");
    Test_Check(chmod("sdk/build-tools/35.0.0/zipalign", 0700) == 0 &&
                   chmod("sdk/build-tools/35.0.0/apksigner", 0700) == 0,
               "the build tools are programs");
    char certificate[2 * LINE_ROOM];
    Test_Check(Com_Format(certificate, sizeof certificate, "subject=%s\nsha256=%s\n",
                          tracked.subject, DIGEST),
               "the text fits its buffer");
    tool_test_text("tools/ci/android_cert.txt", certificate);
    tool_test_text("app.apk", "apk\n");
    Test_Check(setenv("ANDROID_HOME", "sdk", 1) == 0 && unsetenv("BUILD_TOOLS_VERSION") == 0 &&
                   unsetenv("ANDROID_APK_DENY") == 0,
               "the environment");
    check_verify();
    check_sign();
    refused(nullptr, nullptr, nullptr, "usage:");
    refused("nonsense", "app.apk", nullptr, "usage:");
    return EXIT_SUCCESS;
}
