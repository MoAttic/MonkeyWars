/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hosted release names of MonkeyWars under Playbook Releases.
 *
 * Tags: vMAJOR.MINOR.PATCH and vMAJOR.MINOR.PATCH-CHANNEL.N publish with Prerelease false. nightly
 * and nightly-YYYYMMDD publish with Prerelease true, so a nightly never becomes the latest release.
 * The title is the product and the tag without its v. Assets are
 * <Product>-<Version>-<Platform>-<Arch>.<Extension>. Portable: windows-x64.zip,
 * linux-x86_64.tar.gz, linux-x86_64.AppImage, android-universal.apk. Standalone Shimmy setup:
 * windows-x86_64.exe and linux-x86_64.run. A release may carry both kinds.
 *
 *   release_names version|prerelease|title TAG
 *   release_names check-set VERSION NAME...
 *
 * check-set prints "platform<TAB>arch<TAB>name" of every asset in byte order. A refusal exits 2. */
#include "host_checked.h"

#include <stdlib.h>
#include <string.h>

#define PRODUCT "MonkeyWars"

enum { REFUSED = 2, PART_ROOM = 256 };

/** One asset name, taken apart. */
typedef struct {
    const char *name;
    char version[PART_ROOM];
    char platform[PART_ROOM];
    char arch[PART_ROOM];
    char extension[PART_ROOM];
} Asset;

static const char *const platforms[] = {"linux", "windows", "android"};

static int usage(void) {
    (void)fputs("usage: release_names version|prerelease|title TAG | check-set VERSION NAME...\n",
                stderr);
    return REFUSED;
}

static bool digit(char c) {
    return c >= '0' && c <= '9';
}

static bool lower(char c) {
    return c >= 'a' && c <= 'z';
}

/** Steps over a number without a leading zero. */
static bool number(const char **at) {
    if (!digit(**at))
        return false;
    if (*(*at)++ == '0')
        return true;
    while (digit(**at))
        ++*at;
    return true;
}

/** Steps over the lead byte and the number after it. */
static bool part(const char **at, char lead) {
    return *(*at)++ == lead && number(at);
}

/** Whether a tag is vMAJOR.MINOR.PATCH, with or without -CHANNEL.N. */
static bool version_tag(const char *at) {
    if (!part(&at, 'v') || !part(&at, '.') || !part(&at, '.'))
        return false;
    if (*at == '\0')
        return true;
    if (*at++ != '-' || !lower(*at))
        return false;
    while (lower(*at))
        at++;
    if (*at++ != '.' || *at == '0')
        return false;
    return number(&at) && *at == '\0';
}

/** Whether eight digits name a day of the calendar. */
static bool real_date(const char *text) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int value = 0;
    for (int i = 0; i < 8; i++)
        value = value * 10 + (text[i] - '0');
    const int year = value / 10000, month = value / 100 % 100, day = value % 100;
    const bool no_day = month < 1 || month > 12 || day < 1;
    if (year < 1 || no_day)
        return false;
    const bool fourth = year % 4 == 0 && year % 100 != 0;
    const bool leap = fourth || year % 400 == 0;
    return day <= days[month - 1] + (month == 2 && leap ? 1 : 0);
}

/** Reads a tag into its version and whether it is a prerelease. */
static bool read_tag(const char *tag, const char **version, bool *prerelease) {
    if (version_tag(tag)) {
        *version = tag + 1;
        *prerelease = false;
        return true;
    }
    *version = tag;
    *prerelease = true;
    if (strcmp(tag, "nightly") == 0)
        return true;
    if (strncmp(tag, "nightly-", 8) == 0 && strlen(tag + 8) == 8 &&
        strspn(tag + 8, "0123456789") == 8) {
        if (real_date(tag + 8))
            return true;
        (void)fprintf(stderr, "release_names: release tag '%s' names no real date\n", tag);
        return false;
    }
    (void)fprintf(stderr,
                  "release_names: '%s' is not a release tag: use vMAJOR.MINOR.PATCH, "
                  "vMAJOR.MINOR.PATCH-CHANNEL.N, nightly or nightly-YYYYMMDD\n",
                  tag);
    return false;
}

static bool copy(char out[PART_ROOM], const char *from, size_t length) {
    if (length >= PART_ROOM)
        return false;
    memcpy(out, from, length);
    out[length] = '\0';
    return true;
}

/** The last c before end, or NULL. */
static const char *last(const char *start, const char *end, char c) {
    while (end > start)
        if (*--end == c)
            return end;
    return nullptr;
}

static bool is_one_of(const char *word, const char *list) {
    const size_t length = strlen(word);
    for (const char *at = list; *at != '\0'; at += strcspn(at, " "), at += strspn(at, " "))
        if (strcspn(at, " ") == length && strncmp(at, word, length) == 0)
            return true;
    return false;
}

/** Where the stem of a name's file part ends: at .tar.gz, or at its last dot when letters follow.
 * NULL when it has no such extension. */
static const char *stem_of(const char *rest) {
    const size_t length = strlen(rest);
    if (length > 7 && strcmp(rest + length - 7, ".tar.gz") == 0)
        return rest + length - 7;
    const char *dot = last(rest, rest + length, '.');
    if (dot == nullptr || dot[1] == '\0')
        return nullptr;
    for (const char *at = dot + 1; *at != '\0'; at++)
        if (!lower(*at) && !(*at >= 'A' && *at <= 'Z'))
            return nullptr;
    return dot;
}

/** Copies the four parts of a name, which start at rest and the three marks. False when one is too
 * long. */
static bool copy_parts(Asset *asset, const char *rest, const char *platform, const char *arch,
                       const char *stem_end) {
    const bool tail = copy(asset->extension, stem_end + 1, strlen(stem_end + 1)) &&
                      copy(asset->arch, arch + 1, (size_t)(stem_end - arch - 1));
    return tail && copy(asset->platform, platform + 1, (size_t)(arch - platform - 1)) &&
           copy(asset->version, rest, (size_t)(platform - rest));
}

/** Takes a name apart, or says it is no asset name. */
static bool split(const char *name, Asset *asset) {
    asset->name = name;
    if (strncmp(name, PRODUCT "-", sizeof PRODUCT) != 0)
        return false;
    const char *rest = name + sizeof PRODUCT;
    const char *stem_end = stem_of(rest);
    if (stem_end == nullptr)
        return false;
    const char *arch = last(rest, stem_end, '-');
    const char *platform = arch == nullptr ? nullptr : last(rest, arch, '-');
    if (platform == nullptr || platform == rest)
        return false;
    if (!copy_parts(asset, rest, platform, arch, stem_end))
        return false;
    if (asset->arch[0] == '\0' ||
        strspn(asset->arch, "abcdefghijklmnopqrstuvwxyz0123456789_") != strlen(asset->arch))
        return false;
    return is_one_of(asset->platform, "linux windows android");
}

static bool allowed(const Asset *asset) {
    if (strcmp(asset->platform, "linux") == 0)
        return is_one_of(asset->arch, "x86_64 x64 x86 i386 i686 arm64 armv7") &&
               is_one_of(asset->extension, "run AppImage tar.gz zip");
    if (strcmp(asset->platform, "windows") == 0)
        return is_one_of(asset->arch, "x86_64 x64 x86 i386 i686 arm64") &&
               is_one_of(asset->extension, "exe msi zip");
    return is_one_of(asset->arch, "universal arm64 armv7 x86_64 x86") &&
           is_one_of(asset->extension, "apk");
}

static const char *same_arch(const char *arch) {
    if (strcmp(arch, "x64") == 0)
        return "x86_64";
    return is_one_of(arch, "i386 i686") ? "x86" : arch;
}

/** The place an asset fills. A standalone setup is one place, whatever its format. */
static const char *slot(const Asset *asset) {
    return is_one_of(asset->extension, "run exe msi") ? "standalone" : asset->extension;
}

static bool same_machine(const Asset *a, const Asset *b) {
    return strcmp(a->platform, b->platform) == 0 &&
           strcmp(same_arch(a->arch), same_arch(b->arch)) == 0;
}

/** Whether the set holds one asset per slot, each AppImage its tarball and every system. */
static bool complete(const Asset *assets, size_t count, const char *version) {
    for (size_t i = 0; i < count; i++) {
        const Asset *asset = &assets[i];
        bool tarball = false;
        for (size_t j = 0; j < count; j++) {
            if (!same_machine(asset, &assets[j]))
                continue;
            tarball = tarball || strcmp(assets[j].extension, "tar.gz") == 0;
            if (j < i && strcmp(slot(asset), slot(&assets[j])) == 0) {
                (void)fprintf(stderr, "release_names: two %s %s %s assets at version %s\n",
                              asset->platform, same_arch(asset->arch), slot(asset), version);
                return false;
            }
        }
        if (!tarball && strcmp(asset->platform, "linux") == 0 &&
            strcmp(asset->extension, "AppImage") == 0) {
            (void)fputs("release_names: the linux AppImage needs its tar.gz beside it\n", stderr);
            return false;
        }
    }
    for (size_t p = 0; p < sizeof platforms / sizeof *platforms; p++) {
        size_t i = 0;
        while (i < count && strcmp(assets[i].platform, platforms[p]) != 0)
            i++;
        if (i == count) {
            (void)fprintf(stderr,
                          "release_names: the %s installer is missing, nothing is published\n",
                          platforms[p]);
            return false;
        }
    }
    return true;
}

static int by_name(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static int by_row(const void *a, const void *b) {
    const Asset *x = a, *y = b;
    int order = strcmp(x->platform, y->platform);
    if (order == 0)
        order = strcmp(x->arch, y->arch);
    return order == 0 ? strcmp(x->name, y->name) : order;
}

/** Reads each name, in byte order, so the first refusal does not depend on the order given. */
static bool read_assets(const char *version, char **names, size_t count, Asset *assets) {
    qsort(names, count, sizeof *names, by_name);
    for (size_t i = 0; i < count; i++) {
        Asset *asset = &assets[i];
        if (!split(names[i], asset)) {
            (void)fprintf(stderr,
                          "release_names: %s is not a " PRODUCT
                          "-<Version>-<Platform>-<Arch>.<Extension> asset\n",
                          names[i]);
            return false;
        }
        if (!allowed(asset)) {
            (void)fprintf(stderr, "release_names: %s has an arch or extension %s does not allow\n",
                          names[i], asset->platform);
            return false;
        }
        if (strcmp(asset->version, version) != 0) {
            (void)fprintf(stderr, "release_names: %s is not version %s\n", names[i], version);
            return false;
        }
    }
    return true;
}

static int check_set(const char *version, char **names, size_t count) {
    if (count == 0) {
        (void)fputs("release_names: the linux installer is missing, nothing is published\n",
                    stderr);
        return REFUSED;
    }
    Asset *assets = calloc(count, sizeof *assets);
    Host_Require(assets != nullptr, "memory for the asset names");
    const bool good = read_assets(version, names, count, assets) && complete(assets, count, version);
    if (good) {
        qsort(assets, count, sizeof *assets, by_row);
        for (size_t i = 0; i < count; i++)
            Host_Require(printf("%s\t%s\t%s\n", assets[i].platform, assets[i].arch,
                                assets[i].name) > 0,
                         "a row of the asset list");
    }
    free(assets);
    return good ? EXIT_SUCCESS : REFUSED;
}

int main(int argc, char **argv) {
    if (argc < 3)
        return usage();
    if (strcmp(argv[1], "check-set") == 0) {
        const int status = check_set(argv[2], argv + 3, (size_t)(argc - 3));
        Host_Require(fflush(stdout) == 0, "the asset list");
        return status;
    }
    const bool wants_version = strcmp(argv[1], "version") == 0;
    const bool wants_title = strcmp(argv[1], "title") == 0;
    const bool unknown = !wants_version && !wants_title && strcmp(argv[1], "prerelease") != 0;
    if (argc != 3 || unknown)
        return usage();
    const char *version = nullptr;
    bool prerelease = false;
    if (!read_tag(argv[2], &version, &prerelease))
        return REFUSED;
    const char *answer = version;
    if (!wants_version && !wants_title)
        answer = prerelease ? "true" : "false";
    Host_Require(printf("%s%s\n", wants_title ? PRODUCT " " : "", answer) > 0 && fflush(stdout) == 0,
                 "the answer");
    return EXIT_SUCCESS;
}
