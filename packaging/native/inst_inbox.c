/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MoTech launch-time ROM inbox scanner and Rage Wars importer plugin. */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_inbox.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "assets/pack_pk3.h"

/** Whether a caller gave a text that is not empty. */
static bool given(const char *text)
{
    return text && *text;
}

/** Fails with a text, when the caller has room for one. */
[[gnu::format(printf, 3, 4)]] static int refuse(char *err, size_t err_cap, const char *format, ...)
{
    if (err && err_cap) {
        va_list args;
        va_start(args, format);
        vsnprintf(err, err_cap, format, args);
        va_end(args);
    }
    return -1;
}

/** Deletes a file that is of no more use. One that stays costs only its room. */
static void discard(const char *path)
{
    if (remove(path) != 0) fprintf(stderr, "inbox: warning: could not remove %s: %s\n", path, strerror(errno));
}

static bool ends_with_nocase(const char *name, const char *ext)
{
    const size_t n = strlen(name), m = strlen(ext);
    if (n <= m) return false;
    for (size_t i = 0; i < m; ++i)
        if (tolower((unsigned char)name[n - m + i]) != tolower((unsigned char)ext[i])) return false;
    return true;
}

enum {
    CPAK_RAW_BYTES = 32768u,
    CPAK_DEX_HEADER = 4160u,
    CPAK_DEX_BYTES = CPAK_DEX_HEADER + CPAK_RAW_BYTES,
};

/** Whether a name ends in one of the extensions. */
static bool has_ext(const char *name, const char *const *exts, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (ends_with_nocase(name, exts[i])) return true;
    return false;
}

/** Whether a name is of a file the user sees. */
static bool is_visible(const char *name)
{
    return given(name) && name[0] != '.';
}

static bool is_cpak_ext(const char *name)
{
    static const char *const k_exts[] = {".mpk", ".pak", ".dex"};
    return is_visible(name) && has_ext(name, k_exts, sizeof k_exts / sizeof k_exts[0]);
}

static bool is_candidate_rom_name(const char *name)
{
    static const char *const k_exts[] = {".z64", ".v64", ".n64", ".rom", ".bin", ".zip", ".mpk", ".pak", ".dex"};
    return is_visible(name) && has_ext(name, k_exts, sizeof k_exts / sizeof k_exts[0]);
}

static bool is_reg_file(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static const char *basename_of(const char *path)
{
    const char *s = path;
    for (const char *p = path; *p; ++p)
        if (*p == '/' || *p == '\\') s = p + 1;
    return s;
}

static int cmp_names(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

typedef struct {
    char **items;
    size_t count;
    size_t cap;
} CandidateList;

static void candidates_free(CandidateList *list)
{
    for (size_t i = 0; i < list->count; ++i) free(list->items[i]);
    free(list->items);
    *list = (CandidateList){0};
}

/** Adds a copy of a name to a list. Fails with ENOMEM, the list as it was. */
static int candidates_add(CandidateList *list, const char *name)
{
    if (list->count == list->cap) {
        const size_t next = list->cap ? list->cap * 2u : 16u;
        char **grown = realloc(list->items, next * sizeof *grown);
        if (!grown) return -1;
        list->items = grown;
        list->cap = next;
    }
    char *copy = malloc(strlen(name) + 1u);
    if (!copy) return -1;
    strcpy(copy, name);
    list->items[list->count++] = copy;
    return 0;
}

/** Whether a folder entry is a regular file of a name the inbox takes. */
static bool is_candidate(const char *roms_dir, const char *name)
{
    char full[INST_PATH];
    if (!is_candidate_rom_name(name)) return false;
    return snprintf(full, sizeof full, "%s/%s", roms_dir, name) < (int)sizeof full && is_reg_file(full);
}

static int scan_roms_dir(const char *roms_dir, CandidateList *out)
{
    *out = (CandidateList){0};
    DIR *d = opendir(roms_dir);
    if (!d) return errno == ENOENT ? 0 : -1;
    for (const struct dirent *e; (e = readdir(d)) != nullptr;) {
        if (!is_candidate(roms_dir, e->d_name)) continue;
        if (candidates_add(out, e->d_name) != 0) {
            closedir(d);
            candidates_free(out);
            errno = ENOMEM;
            return -1;
        }
    }
    closedir(d);
    if (out->count > 1u) qsort(out->items, out->count, sizeof *out->items, cmp_names);
    return 0;
}

/** Copies a stream to its end. */
static bool copy_stream(FILE *in, FILE *out)
{
    uint8_t buf[65536];
    for (;;) {
        const size_t got = fread(buf, 1, sizeof buf, in);
        if (got > 0 && fwrite(buf, 1, got, out) != got) return false;
        if (got < sizeof buf) return !ferror(in);
    }
}

/** Writes a stream to a new file and to the disk. */
static bool write_copy(FILE *in, FILE *out)
{
    bool ok = copy_stream(in, out);
    if (ok && fflush(out) != 0) ok = false;
#ifndef _WIN32
    if (ok && fsync(fileno(out)) != 0) ok = false;
#endif
    if (fclose(out) != 0) ok = false;
    return ok;
}

static int copy_file_atomic(const char *src, const char *dst, char *err, size_t err_cap)
{
    char tmp[INST_PATH];
    if (snprintf(tmp, sizeof tmp, "%s.tmp.%ld", dst, (long)getpid()) >= (int)sizeof tmp)
        return refuse(err, err_cap, "path too long");
    FILE *in = fopen(src, "rb");
    if (!in) return refuse(err, err_cap, "cannot open %.300s: %s", src, strerror(errno));
    FILE *out = fopen(tmp, "wb");
    if (!out) {
        const int saved = errno;
        fclose(in);
        return refuse(err, err_cap, "cannot create %.300s: %s", tmp, strerror(saved));
    }
    bool ok = write_copy(in, out);
    fclose(in);
#ifdef _WIN32
    if (ok && remove(dst) != 0 && errno != ENOENT) ok = false;
#endif
    if (ok && rename(tmp, dst) != 0) ok = false;
    if (ok) return 0;
    const int saved = errno ? errno : EIO;
    discard(tmp);
    return refuse(err, err_cap, "cannot stage ROM: %s", strerror(saved));
}

static bool same_bytes(const char *left, const char *right)
{
    FILE *a = fopen(left, "rb");
    if (!a) return false;
    FILE *b = fopen(right, "rb");
    if (!b) {
        fclose(a);
        return false;
    }
    uint8_t one[32768], two[32768];
    bool same = true;
    for (size_t got = sizeof one; same && got == sizeof one;) {
        got = fread(one, 1, sizeof one, a);
        same = fread(two, 1, sizeof two, b) == got && memcmp(one, two, got) == 0;
    }
    if (ferror(a) || ferror(b)) same = false;
    fclose(a);
    fclose(b);
    return same;
}

/* The place of src_path's copy in roms_dir: its own name, else name-1, name-2, ... so that no other file is written
 * over. held is set when the place already holds the same bytes. */
static int staging_path(const char *roms_dir, const char *src_path, char *dst, size_t cap, bool *held)
{
    const char *base = basename_of(src_path);
    const char *suffix = is_candidate_rom_name(base) ? "" : ".rom";
    char name[512];
    if (snprintf(name, sizeof name, "%s%s", base, suffix) >= (int)sizeof name) return -1;
    const char *dot = strrchr(name, '.');
    const int stem = (int)(dot - name);
    for (int n = 0; n < 1000; ++n) {
        int wrote = snprintf(dst, cap, "%s/%s", roms_dir, name);
        if (n > 0) wrote = snprintf(dst, cap, "%s/%.*s-%d%s", roms_dir, stem, name, n, dot);
        if (wrote >= (int)cap) return -1;
        if (access(dst, F_OK) != 0) return 0;
        if (same_bytes(src_path, dst)) {
            *held = true;
            return 0;
        }
    }
    return -1;
}

/** Whether a path names a file directly inside a folder. */
static bool is_inside(const char *dir, const char *path)
{
    const size_t length = strlen(dir);
    if (strncmp(path, dir, length) != 0) return false;
    if (path[length] != '/' && path[length] != '\\') return false;
    return !strpbrk(path + length + 1, "/\\");
}

int inst_inbox_stage_rom(const char *user_dir, const char *src_path, char *staged_out, size_t staged_cap, char *err,
                         size_t err_cap)
{
    if (!given(user_dir) || !given(src_path)) return refuse(err, err_cap, "missing user directory or ROM path");
    if (inst_user_prepare(user_dir) != 0) return refuse(err, err_cap, "cannot prepare user directory: %s", strerror(errno));
    char roms_dir[INST_PATH];
    if (snprintf(roms_dir, sizeof roms_dir, "%s/roms", user_dir) >= (int)sizeof roms_dir)
        return refuse(err, err_cap, "roms path too long");
    /* If src_path is already inside <user_dir>/roms/, do not duplicate it. */
    if (is_inside(roms_dir, src_path)) {
        if (staged_out && staged_cap) snprintf(staged_out, staged_cap, "%s", src_path);
        return 0;
    }
    char dst[INST_PATH];
    bool held = false;
    if (staging_path(roms_dir, src_path, dst, sizeof dst, &held) != 0)
        return refuse(err, err_cap, "no free name for the staged ROM");
    if (!held && copy_file_atomic(src_path, dst, err, err_cap) != 0) return -1;
    if (staged_out && staged_cap) snprintf(staged_out, staged_cap, "%s", dst);
    return 0;
}

/** Checks the magic text at the start of a DexDrive file. */
static int check_dex(const char *path, char *err, size_t err_cap)
{
    FILE *f = fopen(path, "rb");
    if (!f) return refuse(err, err_cap, "cannot open Controller Pak file");
    char magic[12] = {0};
    const size_t got = fread(magic, 1, 11, f);
    fclose(f);
    if (got == 11 && memcmp(magic, "123-456-STD", 11) == 0) return 0;
    return refuse(err, err_cap, "invalid DexDrive Controller Pak header");
}

/** Checks the size of a Controller Pak file, and the header of a DexDrive one. */
static int check_cpak(const char *path, bool *is_dex, char *err, size_t err_cap)
{
    struct stat st;
    if (!given(path)) return refuse(err, err_cap, "missing Controller Pak path");
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return refuse(err, err_cap, "cannot read Controller Pak file");
    if ((uint64_t)st.st_size == CPAK_RAW_BYTES) return 0;
    if ((uint64_t)st.st_size != CPAK_DEX_BYTES)
        return refuse(err, err_cap, "not a 32 KiB Controller Pak or DexDrive file");
    if (check_dex(path, err, err_cap) != 0) return -1;
    *is_dex = true;
    return 0;
}

bool inst_inbox_validate_cpak(const char *path, bool *out_is_dex, char *err, size_t err_cap)
{
    bool is_dex = false;
    const bool valid = check_cpak(path, &is_dex, err, err_cap) == 0;
    if (out_is_dex) *out_is_dex = is_dex;
    return valid;
}

/** The name of a Controller Pak file without its folder and its extension. */
static void cpak_stem(char *stem, size_t cap, const char *src_path)
{
    static const char *const k_exts[] = {".mpk", ".pak", ".n64", ".dex"};
    const char *base = basename_of(src_path);
    snprintf(stem, cap, "%s", given(base) ? base : "controller-pak");
    char *dot = strrchr(stem, '.');
    if (dot && dot != stem && has_ext(stem, k_exts, sizeof k_exts / sizeof k_exts[0])) *dot = '\0';
}

/** The place in the saves folder a Controller Pak takes by its name alone. */
static int cpak_named(const char *user_dir, const char *src_path, char dst[INST_PATH])
{
    char stem[220];
    if (!given(user_dir) || !given(src_path)) return -1;
    cpak_stem(stem, sizeof stem, src_path);
    return snprintf(dst, INST_PATH, "%s/saves/%s.mpk", user_dir, stem) < (int)INST_PATH ? 0 : -1;
}

bool inst_inbox_cpak_clashes(const char *user_dir, const char *src_path)
{
    char dst[INST_PATH];
    if (cpak_named(user_dir, src_path, dst) != 0 || access(dst, F_OK) != 0) return false;
    return strcmp(src_path, dst) != 0 && !same_bytes(src_path, dst);
}

int inst_inbox_replace_cpak(const char *user_dir, const char *src_path, char *out_saved_path, size_t out_saved_cap, char *err,
                            size_t err_cap)
{
    char dst[INST_PATH];
    if (cpak_named(user_dir, src_path, dst) != 0) return refuse(err, err_cap, "no place for the Controller Pak");
    if (!inst_inbox_validate_cpak(src_path, nullptr, err, err_cap)) return -1;
    if (inst_user_prepare(user_dir) != 0) return refuse(err, err_cap, "cannot prepare user directory: %s", strerror(errno));
    if (strcmp(src_path, dst) != 0 && copy_file_atomic(src_path, dst, err, err_cap) != 0) return -1;
    if (out_saved_path && out_saved_cap) snprintf(out_saved_path, out_saved_cap, "%s", dst);
    return 0;
}

/** The place of a Controller Pak in the saves folder. Another pak of the same name keeps its place: the copy takes the
 * next free name, or the file that holds these bytes, which sets held. */
static int cpak_place(const char *user_dir, const char *src_path, char dst[INST_PATH], bool *held, char *err, size_t err_cap)
{
    char stem[220];
    cpak_stem(stem, sizeof stem, src_path);
    for (int n = 0; n < 1000; ++n) {
        const int wrote = n == 0 ? snprintf(dst, INST_PATH, "%s/saves/%s.mpk", user_dir, stem)
                                 : snprintf(dst, INST_PATH, "%s/saves/%s-%d.mpk", user_dir, stem, n);
        if (wrote >= (int)INST_PATH) return refuse(err, err_cap, "Controller Pak destination path too long");
        const bool taken = access(dst, F_OK) == 0;
        const bool copied = taken && same_bytes(src_path, dst);
        *held = copied || strcmp(src_path, dst) == 0;
        if (*held || !taken) return 0;
    }
    return refuse(err, err_cap, "no free name for the Controller Pak");
}

int inst_inbox_import_cpak(const char *user_dir, const char *src_path, char *out_saved_path, size_t out_saved_cap,
                           char *err, size_t err_cap)
{
    if (!given(user_dir) || !given(src_path)) return refuse(err, err_cap, "missing user directory or Controller Pak path");
    if (!inst_inbox_validate_cpak(src_path, nullptr, err, err_cap)) return -1;
    if (inst_user_prepare(user_dir) != 0) return refuse(err, err_cap, "cannot prepare user directory: %s", strerror(errno));
    char dst[INST_PATH];
    bool held = false;
    if (cpak_place(user_dir, src_path, dst, &held, err, err_cap) != 0) return -1;
    if (!held && copy_file_atomic(src_path, dst, err, err_cap) != 0) return -1;
    if (out_saved_path && out_saved_cap) snprintf(out_saved_path, out_saved_cap, "%s", dst);
    return 0;
}

static int move_to_rejected(const char *roms_dir, const char *filename, const char *src_path, char *out_path,
                            size_t out_cap)
{
    char rej_dir[INST_PATH];
    if (snprintf(rej_dir, sizeof rej_dir, "%s/rejected", roms_dir) >= (int)sizeof rej_dir) return -1;
    if (mkdir(rej_dir, 0755) != 0 && errno != EEXIST) return -1;

    char dst[INST_PATH];
    if (snprintf(dst, sizeof dst, "%s/%s", rej_dir, filename) >= (int)sizeof dst) return -1;
    /* Never overwrite an existing rejected file: append -1, -2, ... */
    for (int n = 1; access(dst, F_OK) == 0 && n < 1000; ++n) {
        if (snprintf(dst, sizeof dst, "%s/%s.%d", rej_dir, filename, n) >= (int)sizeof dst) return -1;
    }
    if (rename(src_path, dst) != 0) {
        char copy_err[128] = "";
        if (copy_file_atomic(src_path, dst, copy_err, sizeof copy_err) != 0) return -1;
        (void)unlink(src_path);
    }
    if (out_path && out_cap) snprintf(out_path, out_cap, "%s", dst);
    return 0;
}

/* The ROM files already identified, in <user_dir>/cache/roms.seen, so that a launch does not read every retained ROM
 * again. One line per file: size, modification time, build version, game id, edition id ("-" for no supported ROM) and
 * path. A file that changed, or another build, is identified again. */
#define SEEN_FILE "cache/roms.seen"

enum { SEEN_LINE = INST_PATH + 256 };
typedef enum { SEEN_NONE, SEEN_ROM, SEEN_OTHER } SeenKind;

static bool seen_key(char *out, size_t cap, const char *path, const char *version)
{
    struct stat st;
    if (stat(path, &st) != 0) return false;
    const char *stamp = version && version[0] ? version : "-";
    return snprintf(out, cap, "%lld %lld %s", (long long)st.st_size, (long long)st.st_mtime, stamp) < (int)cap;
}

/* Cuts one record line into its key (left in line), game, edition and path. */
static bool seen_parse(char *line, char **game, char **edition, char **path)
{
    line[strcspn(line, "\n")] = '\0';
    char **fields[] = {game, edition, path};
    char *at = line;
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        at = strchr(at, '\t');
        if (!at) return false;
        *at++ = '\0';
        *fields[i] = at;
    }
    return true;
}

/** The importer that identified a file as it is now, by the game and the key of its record line. */
static const MoTechPackImporter *seen_importer(const char *path, const char *game, const char *recorded,
                                               const MoTechPackImporter *importers, size_t count)
{
    char key[128];
    const MoTechPackImporter *matched = nullptr;
    for (size_t k = 0; k < count; ++k) {
        if (strcmp(importers[k].game_id, game) != 0) continue;
        if (seen_key(key, sizeof key, path, importers[k].version) && strcmp(key, recorded) == 0) matched = &importers[k];
    }
    return matched;
}

static SeenKind seen_find(const char *user_dir, const char *path, const MoTechPackImporter *importers, size_t count,
                          const MoTechPackImporter **matched, char *edition_id, size_t edition_cap)
{
    char record[INST_PATH], line[SEEN_LINE];
    if (snprintf(record, sizeof record, "%s/" SEEN_FILE, user_dir) >= (int)sizeof record) return SEEN_NONE;
    FILE *f = fopen(record, "r");
    if (!f) return SEEN_NONE;
    SeenKind found = SEEN_NONE;
    while (found == SEEN_NONE && fgets(line, sizeof line, f)) {
        char *game, *edition, *seen_path;
        if (!seen_parse(line, &game, &edition, &seen_path) || strcmp(seen_path, path) != 0) continue;
        const MoTechPackImporter *importer = seen_importer(path, game, line, importers, count);
        if (!importer) continue;
        *matched = importer;
        snprintf(edition_id, edition_cap, "%s", edition);
        found = strcmp(edition, "-") ? SEEN_ROM : SEEN_OTHER;
    }
    fclose(f);
    return found;
}

/** Copies every line of the record but the one of this file. */
static void seen_copy(const char *record, const char *path, FILE *out)
{
    char line[SEEN_LINE];
    FILE *in = fopen(record, "r");
    while (in && fgets(line, sizeof line, in)) {
        char copy[SEEN_LINE], *game, *edition, *seen_path;
        snprintf(copy, sizeof copy, "%s", line);
        if (seen_parse(copy, &game, &edition, &seen_path) && strcmp(seen_path, path) != 0) fputs(line, out);
    }
    if (in) fclose(in);
}

/* Rewrites the record with this file's line in place of any earlier one. A record that cannot be written costs only a
 * second identification. */
static void seen_put(const char *user_dir, const char *path, const MoTechPackImporter *importer, const char *edition_id)
{
    char record[INST_PATH], tmp[INST_PATH], key[128];
    if (!seen_key(key, sizeof key, path, importer->version)) return;
    if (snprintf(record, sizeof record, "%s/" SEEN_FILE, user_dir) >= (int)sizeof record) return;
    if (snprintf(tmp, sizeof tmp, "%s.tmp.%ld", record, (long)getpid()) >= (int)sizeof tmp) return;
    FILE *out = fopen(tmp, "w");
    if (!out) return;
    seen_copy(record, path, out);
    fprintf(out, "%s\t%s\t%s\t%s\n", key, importer->game_id, edition_id, path);
    bool ok = !ferror(out);
    if (fclose(out) != 0) ok = false;
#ifdef _WIN32
    if (ok && remove(record) != 0 && errno != ENOENT) ok = false;
#endif
    if (ok && rename(tmp, record) != 0) ok = false;
    if (!ok) discard(tmp);
}

static bool is_cpak_drop(const char *filename, const char *path)
{
    if (is_cpak_ext(filename)) return true;
    return ends_with_nocase(filename, ".n64") && inst_inbox_validate_cpak(path, nullptr, nullptr, 0);
}

/* The candidate files of the inbox and then of the read-only folder. The first own_count are the inbox's. */
static int list_candidates(const char *roms_dir, const char *extra_dir, CandidateList *out, size_t *own_count)
{
    if (scan_roms_dir(roms_dir, out) != 0) return -1;
    *own_count = out->count;
    if (!extra_dir || !extra_dir[0] || strcmp(extra_dir, roms_dir) == 0) return 0;
    CandidateList extra = {0};
    if (scan_roms_dir(extra_dir, &extra) != 0) {
        fprintf(stderr, "inbox: cannot read the extra ROM folder %s: %s\n", extra_dir, strerror(errno));
        return 0;
    }
    if (extra.count == 0) return 0;
    char **grown = realloc(out->items, (out->count + extra.count) * sizeof *grown);
    if (!grown) {
        candidates_free(&extra);
        candidates_free(out);
        errno = ENOMEM;
        return -1;
    }
    memcpy(grown + out->count, extra.items, extra.count * sizeof *grown);
    out->items = grown;
    out->count += extra.count;
    out->cap = out->count;
    free(extra.items);
    return 0;
}

static bool candidate_path(char *out, size_t cap, const char *dir, const char *filename)
{
    return snprintf(out, cap, "%s/%s", dir, filename) < (int)cap;
}

/* True when this file asks for work: a Controller Pak of the inbox, a file not seen before, or a ROM whose pack is not
 * kept. */
static bool is_pending(const char *user_dir, const char *filename, const char *path, bool own,
                       const MoTechPackImporter *importers, size_t count)
{
    if (is_cpak_drop(filename, path)) return own;
    const MoTechPackImporter *matched = nullptr;
    char edition[64] = "";
    const SeenKind seen = seen_find(user_dir, path, importers, count, &matched, edition, sizeof edition);
    if (seen == SEEN_NONE) return true;
    if (seen == SEEN_OTHER) return own;
    return !matched->keeps_pack(user_dir, edition, matched->ctx);
}

bool inst_inbox_has_pending(const char *user_dir, const char *extra_dir, const MoTechPackImporter *importers,
                            size_t importer_count)
{
    if (!given(user_dir)) return false;
    char roms_dir[INST_PATH];
    if (snprintf(roms_dir, sizeof roms_dir, "%s/roms", user_dir) >= (int)sizeof roms_dir) return false;
    CandidateList list = {0};
    size_t own_count = 0;
    if (list_candidates(roms_dir, extra_dir, &list, &own_count) != 0) return false;
    bool pending = false;
    for (size_t i = 0; !pending && i < list.count; ++i) {
        const bool own = i < own_count;
        const char *dir = own ? roms_dir : extra_dir;
        char full[INST_PATH];
        if (!candidate_path(full, sizeof full, dir, list.items[i])) continue;
        pending = is_pending(user_dir, list.items[i], full, own, importers, importer_count);
    }
    candidates_free(&list);
    return pending;
}

typedef struct {
    InstImportProgressFn outer;
    void *outer_ctx;
    size_t index;
    size_t total;
} InboxProgressBridge;

static void inbox_progress_cb(float frac, const char *stage, void *ctx)
{
    const InboxProgressBridge *b = (const InboxProgressBridge *)ctx;
    if (!b || !b->outer || b->total == 0) return;
    const float overall = ((float)b->index + frac) / (float)b->total;
    b->outer(overall, stage ? stage : "", b->outer_ctx);
}

/** One run over the inbox and the read-only folder. */
typedef struct {
    const char *user_dir, *roms_dir, *extra_dir;
    const MoTechPackImporter *importers;
    size_t importer_count;
    InstImportProgressFn progress;
    void *progress_ctx;
    InstInboxResult *result;
    size_t total; /* the files of the run */
} Inbox;

/** One file of the run. */
typedef struct {
    const char *filename;
    char path[INST_PATH];
    size_t index;
    bool own; /* of the inbox, not of the read-only folder */
    const MoTechPackImporter *importer;
    char edition[64], label[128];
} Candidate;

/** Fails the run with a text. */
[[gnu::format(printf, 2, 3)]] static int fail_run(InstInboxResult *result, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(result->error, sizeof result->error, format, args);
    va_end(args);
    result->io_error = true;
    return -1;
}

/** Shows how far the run is, done counting files, with a name after the text. */
static void show_progress(const Inbox *in, float done, const char *text, const char *name)
{
    if (!in->progress) return;
    char msg[INST_PATH + 32];
    snprintf(msg, sizeof msg, "%s%s", text, name);
    in->progress(done / (float)in->total, msg, in->progress_ctx);
}

/** Moves a file to roms/rejected/ and lists it with the reason. */
static void reject(const Inbox *in, const Candidate *file, const char *kind, const char *why)
{
    InstInboxResult *result = in->result;
    char rejected[INST_PATH] = "";
    (void)move_to_rejected(in->roms_dir, file->filename, file->path, rejected, sizeof rejected);
    fprintf(stderr, "inbox: rejected %s%s -> %s (%s)\n", kind, file->filename, rejected, why);
    if (result->rejected_count >= INST_INBOX_MAX_ITEMS) return;
    InstInboxRejected *r = &result->rejected[result->rejected_count++];
    snprintf(r->filename, sizeof r->filename, "%s", file->filename);
    snprintf(r->rejected_path, sizeof r->rejected_path, "%s", rejected);
    snprintf(r->reason, sizeof r->reason, "%s", why[0] ? why : "invalid Controller Pak");
}

/** Imports a Controller Pak drop-in (.mpk/.pak/.dex, or 32 KiB/DexDrive .n64) to <USER_DIR>/saves/ and deletes the
 * consumed inbox file. An invalid one moves safely to roms/rejected/. */
static void take_cpak(const Inbox *in, const Candidate *file)
{
    char saved_path[INST_PATH] = "", why[512] = "";
    if (in->progress) {
        char msg[256];
        snprintf(msg, sizeof msg, "Importing Controller Pak: %s", file->filename);
        in->progress(((float)file->index + 0.5f) / (float)in->total, msg, in->progress_ctx);
    }
    if (inst_inbox_import_cpak(in->user_dir, file->path, saved_path, sizeof saved_path, why, sizeof why) != 0) {
        reject(in, file, "Controller Pak ", why);
        return;
    }
    if (unlink(file->path) != 0)
        fprintf(stderr, "inbox: warning: could not remove consumed Controller Pak %s: %s\n", file->path, strerror(errno));
    else
        fprintf(stderr, "inbox: imported Controller Pak %s -> %s\n", file->filename, saved_path);
    in->result->cpak_installed_count++;
    snprintf(in->result->last_cpak_path, sizeof in->result->last_cpak_path, "%s", saved_path);
}

/** Asks each importer for the ROM. Without one the reason of the last that gave any is kept. */
static bool identify(const Inbox *in, Candidate *file, char *reason, size_t reason_cap)
{
    for (size_t k = 0; k < in->importer_count; ++k) {
        const MoTechPackImporter *importer = &in->importers[k];
        char why[512] = "";
        if (importer->identify && importer->identify(file->path, file->edition, sizeof file->edition, file->label,
                                                     sizeof file->label, why, sizeof why, importer->ctx)) {
            file->importer = importer;
            return true;
        }
        if (why[0]) snprintf(reason, reason_cap, "%s", why);
    }
    return false;
}

/** Lists an installed pack. */
static void list_installed(InstInboxResult *result, const Candidate *file, const char *edition, const char *pk3_path)
{
    if (result->installed_count >= INST_INBOX_MAX_ITEMS) return;
    InstInboxInstalled *inst = &result->installed[result->installed_count++];
    snprintf(inst->game_id, sizeof inst->game_id, "%s", file->importer->game_id);
    snprintf(inst->edition_id, sizeof inst->edition_id, "%s", edition);
    snprintf(inst->edition_label, sizeof inst->edition_label, "%s", file->label);
    snprintf(inst->pk3_path, sizeof inst->pk3_path, "%s", pk3_path);
}

/** Extracts the pack of an identified ROM and verifies it. */
static int install(const Inbox *in, const Candidate *file)
{
    const MoTechPackImporter *importer = file->importer;
    InstInboxResult *result = in->result;
    if (inst_user_prepare_game(in->user_dir, importer->game_id) != 0)
        return fail_run(result, "cannot prepare games/%s: %s", importer->game_id, strerror(errno));
    snprintf(result->working, sizeof result->working, "%s", file->edition);
    InboxProgressBridge bridge = {
        .outer = in->progress,
        .outer_ctx = in->progress_ctx,
        .index = file->index,
        .total = in->total,
    };
    char pk3_path[INST_PATH] = "", err[512] = "", verified[64] = "";
    if (importer->extract_pk3(file->path, in->user_dir, in->progress ? inbox_progress_cb : nullptr, &bridge, pk3_path,
                              sizeof pk3_path, err, sizeof err, importer->ctx) != 0) {
        fprintf(stderr, "inbox: extraction of %s failed: %s\n", file->filename, err);
        return fail_run(result, "%s", err[0] ? err : "ROM extraction failed");
    }
    if (importer->verify_pk3 &&
        importer->verify_pk3(pk3_path, verified, sizeof verified, err, sizeof err, importer->ctx) != 0) {
        fprintf(stderr, "inbox: verification of %s failed: %s\n", pk3_path, err);
        discard(pk3_path);
        return fail_run(result, "extracted pack failed verification: %s", err);
    }
    seen_put(in->user_dir, file->path, importer, file->edition);
    fprintf(stderr, "inbox: installed %s from %s\n", pk3_path, file->filename);
    list_installed(result, file, verified[0] ? verified : file->edition, pk3_path);
    show_progress(in, (float)(file->index + 1u), "Installed ", basename_of(pk3_path));
    return 0;
}

/** Whether the pack of the file's edition is installed and kept. */
static bool pack_kept(const Inbox *in, const Candidate *file)
{
    return file->importer->keeps_pack(in->user_dir, file->edition, file->importer->ctx);
}

/** Takes one ROM file: one that is known and kept is left alone, one no importer knows is rejected. */
static int take_rom(const Inbox *in, Candidate *file)
{
    char reason[512] = "unrecognized ROM file";
    const SeenKind seen = seen_find(in->user_dir, file->path, in->importers, in->importer_count, &file->importer,
                                    file->edition, sizeof file->edition);
    if (seen == SEEN_ROM && pack_kept(in, file)) {
        in->result->current_count++;
        return 0;
    }
    if (seen == SEEN_OTHER && !file->own) return 0;
    show_progress(in, (float)file->index, "Checking ", file->filename);
    if (!identify(in, file, reason, sizeof reason)) {
        if (file->own) {
            reject(in, file, "", reason);
        } else {
            fprintf(stderr, "inbox: ignored %s (%s)\n", file->path, reason);
            seen_put(in->user_dir, file->path, &in->importers[0], "-");
        }
        return 0;
    }
    if (pack_kept(in, file)) {
        seen_put(in->user_dir, file->path, file->importer, file->edition);
        in->result->current_count++;
        return 0;
    }
    return install(in, file);
}

/** Takes one file of the run. */
static int take_file(const Inbox *in, const char *filename, size_t index, bool own)
{
    Candidate file = {.filename = filename, .index = index, .own = own};
    if (!candidate_path(file.path, sizeof file.path, own ? in->roms_dir : in->extra_dir, filename)) return 0;
    if (!is_cpak_drop(filename, file.path)) return take_rom(in, &file);
    if (own) take_cpak(in, &file);
    return 0;
}

int inst_inbox_process(const char *user_dir, const char *extra_dir, const MoTechPackImporter *importers,
                       size_t importer_count, InstImportProgressFn progress, void *progress_ctx,
                       InstInboxResult *result)
{
    InstInboxResult local = {0};
    if (!result) result = &local;
    *result = (InstInboxResult){0};

    if (!given(user_dir) || !importers || importer_count == 0) return fail_run(result, "invalid inbox arguments");
    if (inst_user_prepare(user_dir) != 0) return fail_run(result, "cannot prepare user folder: %s", strerror(errno));
    char roms_dir[INST_PATH];
    if (snprintf(roms_dir, sizeof roms_dir, "%s/roms", user_dir) >= (int)sizeof roms_dir)
        return fail_run(result, "roms directory path too long");

    CandidateList list = {0};
    size_t own_count = 0;
    if (list_candidates(roms_dir, extra_dir, &list, &own_count) != 0)
        return fail_run(result, "cannot scan %s: %s", roms_dir, strerror(errno));
    result->candidates_found = list.count;
    const Inbox in = {
        .user_dir = user_dir,
        .roms_dir = roms_dir,
        .extra_dir = extra_dir,
        .importers = importers,
        .importer_count = importer_count,
        .progress = progress,
        .progress_ctx = progress_ctx,
        .result = result,
        .total = list.count,
    };
    int status = 0;
    for (size_t i = 0; status == 0 && i < list.count; ++i) status = take_file(&in, list.items[i], i, i < own_count);
    candidates_free(&list);
    return status;
}

/* ---- Rage Wars MoTechPackImporter implementation ---- */

static bool ragewars_identify(const char *path, char *edition_id, size_t edition_cap, char *edition_label,
                              size_t label_cap, char *err, size_t err_cap, void *ctx)
{
    const InstGame *game = (const InstGame *)ctx;
    InstRom rom;
    const InstRomClass kind = inst_rom_load(&rom, game, path);
    if (kind == INST_ROM_SUPPORTED && rom.dump) {
        if (edition_id && edition_cap) snprintf(edition_id, edition_cap, "%s", rom.dump->id);
        if (edition_label && label_cap) snprintf(edition_label, label_cap, "%s", rom.dump->label);
        inst_rom_free(&rom);
        return true;
    }
    if (err && err_cap) snprintf(err, err_cap, "%s", rom.message[0] ? rom.message : "unsupported ROM");
    inst_rom_free(&rom);
    return false;
}

static int ragewars_extract_pk3(const char *src_path, const char *user_dir, InstImportProgressFn progress,
                                void *progress_ctx, char *out_pk3_path, size_t out_pk3_cap, char *err, size_t err_cap,
                                void *ctx)
{
    const InstGame *game = (const InstGame *)ctx;
    InstRom rom;
    if (inst_rom_load(&rom, game, src_path) != INST_ROM_SUPPORTED || !rom.dump) {
        if (err && err_cap) snprintf(err, err_cap, "%s", rom.message[0] ? rom.message : "unsupported ROM");
        inst_rom_free(&rom);
        return -1;
    }
    const int rc = inst_assets_extract_pk3(game, user_dir, &rom, nullptr, progress, progress_ctx, out_pk3_path,
                                           out_pk3_cap, err, err_cap);
    inst_rom_free(&rom);
    return rc;
}

static int ragewars_verify_pk3(const char *pk3_path, char *edition_id, size_t edition_cap, char *err, size_t err_cap,
                               void *ctx)
{
    const InstGame *game = (const InstGame *)ctx;
    const InstDump *dump = nullptr;
    if (inst_assets_look_pk3(game, pk3_path, &dump, err, err_cap) != INST_ASSETS_OK) return -1;
    if (dump && edition_id && edition_cap) snprintf(edition_id, edition_cap, "%s", dump->id);
    return 0;
}

static bool ragewars_keeps_pack(const char *user_dir, const char *edition_id, void *ctx)
{
    return inst_assets_pack_kept((const InstGame *)ctx, user_dir, edition_id);
}

MoTechPackImporter inst_ragewars_importer(const InstGame *game)
{
    const char *id = game && game->game_id && game->game_id[0] ? game->game_id : "ragewars";
    const char *title = game && game->title ? game->title : "Turok: Rage Wars";
    return (MoTechPackImporter){
        .game_id = id,
        .display_name = title,
        .identify = ragewars_identify,
        .extract_pk3 = ragewars_extract_pk3,
        .verify_pk3 = ragewars_verify_pk3,
        .keeps_pack = ragewars_keeps_pack,
        .version = game ? game->version : nullptr,
        .ctx = (void *)game,
    };
}
