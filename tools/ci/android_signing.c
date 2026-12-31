/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Fetches and wipes the Android release signing key for tools/ci/android.sh.
 *
 * Usage: android_signing fetch DIR   read the four release key secrets through CI_ANDROID_SECRETS
 *                                    into DIR
 *        android_signing wipe DIR    overwrite every file in DIR with zeros, delete it, remove DIR
 *
 * Exit status of fetch: 0 key fetched, 3 Secrets holds none of the four subjects, 1 any error. */
#include "host_checked.h"
#include "host_run.h"
#include "qcommon/com_json.h"

#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PATH_ROOM = 4096, ABSENT = 3, SECRETS = 4 };

static const char *const names[SECRETS] = {"keystore.jks", "alias", "storepass", "keypass"};
static const char *const subjects[SECRETS] = {
    "mo/MonkeyWars/AndroidReleaseKeystoreToken", "mo/MonkeyWars/AndroidReleaseKeyAliasToken",
    "mo/MonkeyWars/AndroidReleaseStorePassToken", "mo/MonkeyWars/AndroidReleaseKeyPassToken"};

static bool refuse(const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    (void)fputs("android_signing: ", stderr);
    (void)vfprintf(stderr, format, arguments);
    (void)fputc('\n', stderr);
    va_end(arguments);
    return false;
}

/** Overwrites a regular file with zeros, as far as the disk takes them. */
static void zero_file(const char *path, const struct stat *found) {
    static const char zeros[4096];
    (void)chmod(path, found->st_mode | S_IWUSR);
    const int file = open(path, O_WRONLY);
    if (file < 0)
        return;
    for (off_t left = found->st_size; left > 0;) {
        const size_t part = left < (off_t)sizeof zeros ? (size_t)left : sizeof zeros;
        const ssize_t wrote = write(file, zeros, part);
        if (wrote <= 0)
            break;
        left -= wrote;
    }
    (void)fsync(file);
    (void)close(file);
}

/** Zeroes and removes every entry of a folder. A folder that is not there is clear. */
static bool clear_folder(const char *folder) {
    DIR *open_folder = opendir(folder);
    if (open_folder == nullptr)
        return true;
    bool clear = true;
    for (struct dirent *entry = readdir(open_folder); entry != nullptr;
         entry = readdir(open_folder)) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        char path[PATH_ROOM];
        struct stat found;
        Host_Require(Com_Format(path, sizeof path, "%s/%s", folder, entry->d_name),
                     "the text fits its buffer");
        if (lstat(path, &found) == 0 && S_ISREG(found.st_mode))
            zero_file(path, &found);
        if (unlink(path) != 0)
            clear = refuse("cannot remove %s", path);
    }
    (void)closedir(open_folder);
    return clear;
}

static bool wipe_folder(const char *folder) {
    struct stat found;
    if (stat(folder, &found) != 0 || !S_ISDIR(found.st_mode))
        return true;
    if (!clear_folder(folder))
        return false;
    return rmdir(folder) == 0 || refuse("cannot remove %s", folder);
}

/** Writes a new file that only its owner reads. */
static bool write_secret(const char *path, const void *bytes, size_t length) {
    const int file = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (file < 0)
        return refuse("cannot write %s", path);
    bool wrote = write(file, bytes, length) == (ssize_t)length && fchmod(file, 0600) == 0;
    wrote = close(file) == 0 && wrote;
    return wrote || refuse("cannot write %s", path);
}

static int sextet(char letter) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const char *at = letter == '\0' ? nullptr : strchr(alphabet, letter);
    return at == nullptr ? -1 : (int)(at - alphabet);
}

/** Decodes base64 text with line ends into out, which holds as many bytes as the text. */
static bool decode(const char *text, size_t length, unsigned char *out, size_t *size) {
    unsigned long bits = 0;
    int held = 0;
    size_t letters = 0;
    size_t pads = 0;
    *size = 0;
    for (size_t i = 0; i < length; i++) {
        if (text[i] == '\n' || text[i] == '\r')
            continue;
        if (text[i] == '=') {
            pads++;
            continue;
        }
        const int value = sextet(text[i]);
        if (value < 0 || pads > 0)
            return false;
        letters++;
        bits = (bits << 6 | (unsigned long)value) & 0xffffff;
        held += 6;
        if (held >= 8) {
            held -= 8;
            out[(*size)++] = (unsigned char)(bits >> held);
        }
    }
    return pads <= 2 && (letters + pads) % 4 == 0;
}

static bool is_line_end(char letter) {
    return letter == '\r' || letter == '\n';
}

/** Decodes the keystore and writes its bytes. */
static bool keep_keystore(const char *path, int secret, const char *value, size_t length) {
    unsigned char *bytes = malloc(length + 1);
    if (bytes == nullptr)
        return false;
    size_t size = 0;
    bool kept = false;
    if (!decode(value, length, bytes, &size))
        (void)refuse("%s is not base64", subjects[secret]);
    else if (size == 0)
        (void)refuse("%s decodes to nothing", subjects[secret]);
    else
        kept = write_secret(path, bytes, size);
    free(bytes);
    return kept;
}

/** Writes one fetched value into the folder. The keystore is base64, the others are one line. */
static bool keep_value(const char *folder, int secret, const char *value, size_t length) {
    char path[PATH_ROOM];
    struct stat found;
    Host_Require(Com_Format(path, sizeof path, "%s/%s", folder, names[secret]),
                 "the text fits its buffer");
    if (lstat(path, &found) == 0)
        return refuse("refusing to overwrite existing file %s", path);
    if (secret == 0)
        return keep_keystore(path, secret, value, length);
    while (length > 0 && is_line_end(value[length - 1]))
        length--;
    if (length == 0)
        return refuse("Secrets returned an empty value for %s", subjects[secret]);
    return write_secret(path, value, length);
}

/** The JSON answer of the Secrets tool for one subject, or nullptr when it gave none. */
static Com_Json *ask(char *tool, const char *subject) {
    FILE *out = tmpfile();
    FILE *ignored = tmpfile();
    Com_Json *answer = nullptr;
    char *const arguments[] = {tool,
                               (char *)"Secret",
                               (char *)"Plaintext",
                               (char *)"Describe",
                               (char *)"--Subject",
                               (char *)subject,
                               (char *)"--output=json",
                               nullptr};
    if (out != nullptr && ignored != nullptr) {
        /* A refusal exits with an error and still answers, so only the answer decides. */
        (void)Host_Run(arguments, out, ignored);
        static char text[COM_JSON_MAX_DOCUMENT_BYTES];
        const size_t length = fseek(out, 0, SEEK_SET) == 0 ? fread(text, 1, sizeof text, out) : 0;
        if (length > 0)
            answer = Com_JsonParse(text, length);
        (void)memset(text, 0, length);
    }
    if (out != nullptr)
        Host_Require(fclose(out) == 0, "the file closes");
    if (ignored != nullptr)
        Host_Require(fclose(ignored) == 0, "the file closes");
    return answer;
}

/** Fetches one secret. Sets absent when Secrets holds no such subject. False on any error. */
static bool fetch_one(char *tool, const char *folder, int secret, bool *absent) {
    Com_Json *answer = ask(tool, subjects[secret]);
    const char *result =
        Com_JsonGetString(Com_JsonMember(Com_JsonMember(answer, "Metadata"), "Result"), nullptr);
    const Com_Json *response = Com_JsonMember(answer, "Response");
    bool fetched = false;
    if (result == nullptr) {
        fetched = refuse("Secrets returned no readable answer for %s", subjects[secret]);
    } else if (strcmp(result, "Success") == 0) {
        size_t length = 0;
        const char *value = Com_JsonGetString(Com_JsonMember(response, "Value"), &length);
        fetched = value != nullptr && length > 0
                      ? keep_value(folder, secret, value, length)
                      : refuse("Secrets returned an empty value for %s", subjects[secret]);
    } else {
        const char *code =
            Com_JsonGetString(Com_JsonMember(Com_JsonMember(response, "Error"), "Code"), nullptr);
        *absent = code != nullptr && strcmp(code, "SecretMissing") == 0;
        fetched = *absent || refuse("Secrets refused %s: %s", subjects[secret],
                                    code == nullptr ? "unknown refusal" : code);
    }
    Com_JsonFree(answer);
    return fetched;
}

static int fetch_key(const char *folder) {
    const char *named = getenv("CI_ANDROID_SECRETS");
    char tool[PATH_ROOM] = "";
    if (named != nullptr) {
        while (isspace((unsigned char)*named))
            named++;
        Host_Require(Com_Format(tool, sizeof tool, "%s", named), "the text fits its buffer");
        for (size_t end = strlen(tool); end > 0 && isspace((unsigned char)tool[end - 1]); end--)
            tool[end - 1] = '\0';
    }
    if (*tool == '\0') {
        (void)refuse("CI_ANDROID_SECRETS names the Secrets tool and is unset");
        return EXIT_FAILURE;
    }
    struct stat found;
    if (stat(folder, &found) != 0 || !S_ISDIR(found.st_mode) || (found.st_mode & 077) != 0) {
        (void)refuse("%s must be an existing directory with mode 0700", folder);
        return EXIT_FAILURE;
    }
    (void)umask(077);
    int missing = 0;
    char list[PATH_ROOM] = "";
    for (int secret = 0; secret < SECRETS; secret++) {
        bool absent = false;
        if (!fetch_one(tool, folder, secret, &absent)) {
            (void)clear_folder(folder);
            return EXIT_FAILURE;
        }
        if (absent) {
            const size_t used = strlen(list);
            Host_Require(Com_Format(list + used, sizeof list - used, "%s%s",
                                    missing > 0 ? ", " : "", subjects[secret]),
                         "the text fits its buffer");
            missing++;
        }
    }
    if (missing == SECRETS)
        return ABSENT;
    if (missing > 0) {
        (void)clear_folder(folder);
        (void)refuse("Secrets holds only part of the release key, missing: %s", list);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "fetch") == 0)
        return fetch_key(argv[2]);
    if (argc == 3 && strcmp(argv[1], "wipe") == 0)
        return wipe_folder(argv[2]) ? EXIT_SUCCESS : EXIT_FAILURE;
    (void)fputs("usage: android_signing fetch|wipe DIR\n", stderr);
    return 2;
}
