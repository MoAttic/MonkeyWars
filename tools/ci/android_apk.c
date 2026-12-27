/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one apksigner sign and verify path for the MonkeyWars Android installer.
 *
 * Usage: android_apk ROOT sign APK KEYDIR   zipalign to 16 KiB pages, then apksigner sign with the
 *                                           key files in KEYDIR (keystore.jks, alias, storepass,
 *                                           keypass, as tools/ci/android_signing.c lays them)
 *        android_apk ROOT verify APK        zipalign check, apksigner verify with every signature
 *                                           scheme, then the signer certificate subject and SHA-256
 *                                           must equal ROOT/tools/ci/android_cert.txt
 *
 * ANDROID_HOME names the SDK and BUILD_TOOLS_VERSION the build tools (default 35.0.0).
 * ANDROID_APK_DENY, when set, is an extended regex the certificate subject must not match. */
#include "host_checked.h"
#include "host_run.h"

#include <ctype.h>
#include <regex.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PATH_ROOM = 4096, LINE_ROOM = 1024 };

static bool refuse(const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    (void)fputs("android_apk: ", stderr);
    (void)vfprintf(stderr, format, arguments);
    (void)fputc('\n', stderr);
    va_end(arguments);
    return false;
}

static bool is_file(const char *path, off_t least) {
    struct stat found;
    return stat(path, &found) == 0 && S_ISREG(found.st_mode) && found.st_size >= least;
}

/** Fills the paths of the two build tools. False when the SDK lacks one. */
static bool sdk_tools(char signer[PATH_ROOM], char aligner[PATH_ROOM]) {
    const char *home = getenv("ANDROID_HOME");
    const char *version = getenv("BUILD_TOOLS_VERSION");
    if (home == nullptr || *home == '\0')
        return refuse("ANDROID_HOME is not set");
    if (version == nullptr || *version == '\0')
        version = "35.0.0";
    Host_Require(Com_Format(signer, PATH_ROOM, "%s/build-tools/%s/apksigner", home, version),
                 "the text fits its buffer");
    Host_Require(Com_Format(aligner, PATH_ROOM, "%s/build-tools/%s/zipalign", home, version),
                 "the text fits its buffer");
    if (access(signer, X_OK) != 0)
        return refuse("missing %s", signer);
    if (access(aligner, X_OK) != 0)
        return refuse("missing %s", aligner);
    return true;
}

/** The first line of a file without its line end. False when it cannot be read. */
static bool first_line(const char *path, char line[LINE_ROOM]) {
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return false;
    const bool read = fgets(line, LINE_ROOM, file) != nullptr;
    Host_Require(fclose(file) == 0, "the file closes");
    line[read ? strcspn(line, "\r\n") : 0] = '\0';
    return read;
}

static bool sign_apk(char *apk, const char *keydir) {
    static const char *const names[] = {"keystore.jks", "alias", "storepass", "keypass"};
    char paths[4][PATH_ROOM];
    if (!is_file(apk, 0))
        return refuse("missing %s", apk);
    for (int i = 0; i < 4; i++) {
        Host_Require(Com_Format(paths[i], PATH_ROOM, "%s/%s", keydir, names[i]),
                     "the text fits its buffer");
        if (!is_file(paths[i], 1))
            return refuse("missing %s", paths[i]);
    }
    char signer[PATH_ROOM];
    char aligner[PATH_ROOM];
    char alias[LINE_ROOM];
    if (!sdk_tools(signer, aligner))
        return false;
    if (!first_line(paths[1], alias))
        return refuse("cannot read %s", paths[1]);
    /* Beside the apk, so the signed file moves over it in one rename. */
    char work[PATH_ROOM];
    char aligned[PATH_ROOM + 16];
    char signed_apk[PATH_ROOM + 16];
    Host_Require(Com_Format(work, sizeof work, "%s.XXXXXX", apk), "the text fits its buffer");
    if (mkdtemp(work) == nullptr)
        return refuse("cannot make a work folder beside %s", apk);
    Host_Require(Com_Format(aligned, sizeof aligned, "%s/aligned.apk", work),
                 "the text fits its buffer");
    Host_Require(Com_Format(signed_apk, sizeof signed_apk, "%s/signed.apk", work),
                 "the text fits its buffer");
    char store[PATH_ROOM + 8];
    char key[PATH_ROOM + 8];
    Host_Require(Com_Format(store, sizeof store, "file:%s", paths[2]), "the text fits its buffer");
    Host_Require(Com_Format(key, sizeof key, "file:%s", paths[3]), "the text fits its buffer");
    char *const align[] = {aligner,     (char *)"-f", (char *)"-P", (char *)"16",
                           (char *)"4", apk,          aligned,      nullptr};
    char *const sign[] = {signer,
                          (char *)"sign",
                          (char *)"--ks",
                          paths[0],
                          (char *)"--ks-key-alias",
                          alias,
                          (char *)"--ks-pass",
                          store,
                          (char *)"--key-pass",
                          key,
                          (char *)"--out",
                          signed_apk,
                          aligned,
                          nullptr};
    const bool done = Host_Run(align, stdout, nullptr) && Host_Run(sign, stdout, nullptr) &&
                      rename(signed_apk, apk) == 0;
    Host_Require(remove(aligned) == 0 || errno == ENOENT, "the file is removed");
    Host_Require(remove(signed_apk) == 0 || errno == ENOENT, "the file is removed");
    (void)rmdir(work);
    return done || refuse("%s was not signed", apk);
}

/* What the certificate file or the report of apksigner says about one signer. */
typedef struct {
    char subject[LINE_ROOM];
    char digest[LINE_ROOM];
} Signer;

/** Copies a digest without colons and spaces, in lower case. */
static void plain_digest(char *out, const char *text) {
    for (; *text != '\0'; text++)
        if (*text != ':' && !isspace((unsigned char)*text))
            *out++ = (char)tolower((unsigned char)*text);
    *out = '\0';
}

/** True when the line starts with the prefix, with what follows it in rest. */
static bool starts(const char *line, const char *prefix, const char **rest) {
    const size_t length = strlen(prefix);
    if (strncmp(line, prefix, length) != 0)
        return false;
    *rest = line + length;
    return true;
}

static bool wanted_signer(const char *path, Signer *wanted) {
    FILE *file = fopen(path, "r");
    if (file == nullptr)
        return refuse("missing %s", path);
    char line[LINE_ROOM];
    const char *rest = nullptr;
    while (fgets(line, sizeof line, file) != nullptr) {
        line[strcspn(line, "\n")] = '\0';
        if (starts(line, "subject=", &rest) && *wanted->subject == '\0')
            Host_Require(Com_Format(wanted->subject, sizeof wanted->subject, "%s", rest),
                         "the text fits its buffer");
        if (starts(line, "sha256=", &rest) && *wanted->digest == '\0')
            plain_digest(wanted->digest, rest);
    }
    Host_Require(fclose(file) == 0, "the file closes");
    if (*wanted->subject == '\0' || *wanted->digest == '\0')
        return refuse("%s needs a subject= and a sha256= line", path);
    return true;
}

/** Prints the report of apksigner and reads the one signer of it. */
static bool read_report(FILE *report, const char *apk, Signer *got) {
    char line[LINE_ROOM];
    bool v2 = false;
    int signers = 0;
    while (fgets(line, sizeof line, report) != nullptr) {
        (void)fputs(line, stdout);
        line[strcspn(line, "\n")] = '\0';
        const char *rest = nullptr;
        const char *after = nullptr;
        v2 = v2 ||
             strstr(line, "Verified using v2 scheme (APK Signature Scheme v2): true") != nullptr;
        if (starts(line, "Signer #", &rest))
            signers += starts(rest + strspn(rest, "0123456789"), " certificate DN:", &after);
        if (starts(line, "Signer #1 certificate DN: ", &rest))
            Host_Require(Com_Format(got->subject, sizeof got->subject, "%s", rest),
                         "the text fits its buffer");
        if (starts(line, "Signer #1 certificate SHA-256 digest: ", &rest))
            plain_digest(got->digest, rest);
    }
    if (!v2)
        return refuse("%s has no valid v2 signature", apk);
    if (signers != 1)
        return refuse("%s must carry exactly one signer", apk);
    return true;
}

static bool allowed_subject(const char *subject) {
    const char *deny = getenv("ANDROID_APK_DENY");
    if (deny == nullptr || *deny == '\0')
        return true;
    regex_t pattern;
    if (regcomp(&pattern, deny, REG_EXTENDED | REG_NOSUB) != 0)
        return refuse("ANDROID_APK_DENY is not a usable extended regex: %s", deny);
    const bool denied = regexec(&pattern, subject, 0, nullptr, 0) == 0;
    regfree(&pattern);
    return !denied || refuse("signer subject '%s' matches the deny list", subject);
}

static bool verify_apk(const char *root, char *apk) {
    char certificate[PATH_ROOM];
    char signer[PATH_ROOM];
    char aligner[PATH_ROOM];
    Host_Require(Com_Format(certificate, sizeof certificate, "%s/tools/ci/android_cert.txt", root),
                 "the text fits its buffer");
    if (!is_file(apk, 0))
        return refuse("missing %s", apk);
    Signer wanted = {0};
    Signer got = {0};
    if (!wanted_signer(certificate, &wanted) || !sdk_tools(signer, aligner))
        return false;
    char *const aligned[] = {aligner,     (char *)"-c", (char *)"-P", (char *)"16",
                             (char *)"4", apk,          nullptr};
    if (!Host_Run(aligned, stdout, nullptr))
        return refuse("%s is not 16 KiB aligned", apk);
    FILE *report = tmpfile();
    if (report == nullptr)
        return refuse("no temporary file");
    char *const verify[] = {signer, (char *)"verify", (char *)"--verbose", (char *)"--print-certs",
                            apk,    nullptr};
    bool read = Host_Run(verify, report, nullptr) || refuse("apksigner refused %s", apk);
    read = read && fseek(report, 0, SEEK_SET) == 0 && read_report(report, apk, &got);
    Host_Require(fclose(report) == 0, "the file closes");
    if (!read)
        return false;
    if (strcmp(got.subject, wanted.subject) != 0)
        return refuse("signer subject is '%s', expected '%s'", got.subject, wanted.subject);
    if (strcmp(got.digest, wanted.digest) != 0)
        return refuse("signer SHA-256 is %s, expected %s", got.digest, wanted.digest);
    if (!allowed_subject(got.subject))
        return false;
    (void)printf("android_apk: %s is signed by %s (%s)\n", apk, got.subject, got.digest);
    return true;
}

int main(int argc, char **argv) {
    if (argc == 5 && strcmp(argv[2], "sign") == 0)
        return sign_apk(argv[3], argv[4]) ? EXIT_SUCCESS : EXIT_FAILURE;
    if (argc == 4 && strcmp(argv[2], "verify") == 0)
        return verify_apk(argv[1], argv[3]) ? EXIT_SUCCESS : EXIT_FAILURE;
    (void)fputs("usage: android_apk ROOT sign APK KEYDIR | ROOT verify APK\n", stderr);
    return 2;
}
