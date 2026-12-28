/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MoTech launch-time ROM inbox scanner and Rage Wars importer plugin. */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_inbox.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "assets/pack_pk3.h"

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

static bool is_cpak_ext(const char *name)
{
    if (!name || name[0] == '.' || !name[0]) return false;
    static const char *const k_exts[] = {".mpk", ".pak", ".dex"};
    for (size_t i = 0; i < sizeof k_exts / sizeof k_exts[0]; ++i)
        if (ends_with_nocase(name, k_exts[i])) return true;
    return false;
}

static bool is_candidate_rom_name(const char *name)
{
    if (!name || name[0] == '.' || !name[0]) return false;
    static const char *const k_exts[] = {".z64", ".v64", ".n64", ".rom", ".bin", ".zip", ".mpk", ".pak", ".dex"};
    for (size_t i = 0; i < sizeof k_exts / sizeof k_exts[0]; ++i)
        if (ends_with_nocase(name, k_exts[i])) return true;
    return false;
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

static int scan_roms_dir(const char *roms_dir, CandidateList *out)
{
    *out = (CandidateList){0};
    DIR *d = opendir(roms_dir);
    if (!d) return errno == ENOENT ? 0 : -1;
    for (const struct dirent *e; (e = readdir(d)) != nullptr;) {
        if (!is_candidate_rom_name(e->d_name)) continue;
        char full[INST_PATH];
        if (snprintf(full, sizeof full, "%s/%s", roms_dir, e->d_name) >= (int)sizeof full) continue;
        if (!is_reg_file(full)) continue;
        if (out->count == out->cap) {
            const size_t next = out->cap ? out->cap * 2u : 16u;
            char **grown = realloc(out->items, next * sizeof *grown);
            if (!grown) {
                closedir(d);
                candidates_free(out);
                errno = ENOMEM;
                return -1;
            }
            out->items = grown;
            out->cap = next;
        }
        char *copy = malloc(strlen(e->d_name) + 1u);
        if (!copy) {
            closedir(d);
            candidates_free(out);
            errno = ENOMEM;
            return -1;
        }
        strcpy(copy, e->d_name);
        out->items[out->count++] = copy;
    }
    closedir(d);
    if (out->count > 1u) qsort(out->items, out->count, sizeof *out->items, cmp_names);
    return 0;
}

static int copy_file_atomic(const char *src, const char *dst, char *err, size_t err_cap)
{
    char tmp[INST_PATH];
    if (snprintf(tmp, sizeof tmp, "%s.tmp.%ld", dst, (long)getpid()) >= (int)sizeof tmp) {
        if (err && err_cap) snprintf(err, err_cap, "path too long");
        return -1;
    }
    FILE *in = fopen(src, "rb");
    if (!in) {
        if (err && err_cap) snprintf(err, err_cap, "cannot open %.300s: %s", src, strerror(errno));
        return -1;
    }
    FILE *out = fopen(tmp, "wb");
    if (!out) {
        const int saved = errno;
        fclose(in);
        if (err && err_cap) snprintf(err, err_cap, "cannot create %.300s: %s", tmp, strerror(saved));
        return -1;
    }
    uint8_t buf[65536];
    bool ok = true;
    for (;;) {
        const size_t got = fread(buf, 1, sizeof buf, in);
        if (got > 0 && fwrite(buf, 1, got, out) != got) {
            ok = false;
            break;
        }
        if (got < sizeof buf) {
            if (ferror(in)) ok = false;
            break;
        }
    }
    if (ok && fflush(out) != 0) ok = false;
#ifndef _WIN32
    if (ok && fsync(fileno(out)) != 0) ok = false;
#endif
    if (fclose(out) != 0) ok = false;
    fclose(in);
#ifdef _WIN32
    if (ok) (void)remove(dst);
#endif
    if (ok && rename(tmp, dst) != 0) ok = false;
    if (!ok) {
        const int saved = errno ? errno : EIO;
        (void)remove(tmp);
        if (err && err_cap) snprintf(err, err_cap, "cannot stage ROM: %s", strerror(saved));
        return -1;
    }
    return 0;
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

int inst_inbox_stage_rom(const char *user_dir, const char *src_path, char *staged_out, size_t staged_cap, char *err,
                         size_t err_cap)
{
    if (!user_dir || !*user_dir || !src_path || !*src_path) {
        if (err && err_cap) snprintf(err, err_cap, "missing user directory or ROM path");
        return -1;
    }
    if (inst_user_prepare(user_dir) != 0) {
        if (err && err_cap) snprintf(err, err_cap, "cannot prepare user directory: %s", strerror(errno));
        return -1;
    }
    char roms_dir[INST_PATH];
    if (snprintf(roms_dir, sizeof roms_dir, "%s/roms", user_dir) >= (int)sizeof roms_dir) {
        if (err && err_cap) snprintf(err, err_cap, "roms path too long");
        return -1;
    }
    /* If src_path is already inside <user_dir>/roms/, do not duplicate it. */
    const size_t rlen = strlen(roms_dir);
    if (strncmp(src_path, roms_dir, rlen) == 0 && (src_path[rlen] == '/' || src_path[rlen] == '\\') &&
        !strchr(src_path + rlen + 1, '/') && !strchr(src_path + rlen + 1, '\\')) {
        if (staged_out && staged_cap) snprintf(staged_out, staged_cap, "%s", src_path);
        return 0;
    }
    char dst[INST_PATH];
    bool held = false;
    if (staging_path(roms_dir, src_path, dst, sizeof dst, &held) != 0) {
        if (err && err_cap) snprintf(err, err_cap, "no free name for the staged ROM");
        return -1;
    }
    if (!held && copy_file_atomic(src_path, dst, err, err_cap) != 0) return -1;
    if (staged_out && staged_cap) snprintf(staged_out, staged_cap, "%s", dst);
    return 0;
}

bool inst_inbox_validate_cpak(const char *path, bool *out_is_dex, char *err, size_t err_cap)
{
    if (out_is_dex) *out_is_dex = false;
    if (!path || !*path) {
        if (err && err_cap) snprintf(err, err_cap, "missing Controller Pak path");
        return false;
    }
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        if (err && err_cap) snprintf(err, err_cap, "cannot read Controller Pak file");
        return false;
    }
    if ((uint64_t)st.st_size == CPAK_RAW_BYTES) return true;
    if ((uint64_t)st.st_size == CPAK_DEX_BYTES) {
        FILE *f = fopen(path, "rb");
        if (!f) {
            if (err && err_cap) snprintf(err, err_cap, "cannot open Controller Pak file");
            return false;
        }
        char magic[12] = {0};
        const size_t got = fread(magic, 1, 11, f);
        fclose(f);
        if (got == 11 && memcmp(magic, "123-456-STD", 11) == 0) {
            if (out_is_dex) *out_is_dex = true;
            return true;
        }
        if (err && err_cap) snprintf(err, err_cap, "invalid DexDrive Controller Pak header");
        return false;
    }
    if (err && err_cap) snprintf(err, err_cap, "not a 32 KiB Controller Pak or DexDrive file");
    return false;
}

int inst_inbox_import_cpak(const char *user_dir, const char *src_path, char *out_saved_path, size_t out_saved_cap,
                           char *err, size_t err_cap)
{
    if (!user_dir || !*user_dir || !src_path || !*src_path) {
        if (err && err_cap) snprintf(err, err_cap, "missing user directory or Controller Pak path");
        return -1;
    }
    if (!inst_inbox_validate_cpak(src_path, nullptr, err, err_cap)) return -1;
    if (inst_user_prepare(user_dir) != 0) {
        if (err && err_cap) snprintf(err, err_cap, "cannot prepare user directory: %s", strerror(errno));
        return -1;
    }
    const char *base = basename_of(src_path);
    char stem[220];
    snprintf(stem, sizeof stem, "%s", base && base[0] ? base : "controller-pak");
    char *dot = strrchr(stem, '.');
    if (dot && dot != stem &&
        (ends_with_nocase(stem, ".mpk") || ends_with_nocase(stem, ".pak") || ends_with_nocase(stem, ".n64") ||
         ends_with_nocase(stem, ".dex"))) {
        *dot = '\0';
    }
    /* Another pak of the same name keeps its place: the copy takes the next free name, or the file that holds these bytes. */
    char dst[INST_PATH];
    bool placed = false, held = false;
    for (int n = 0; n < 1000 && !placed; ++n) {
        const int wrote = n == 0 ? snprintf(dst, sizeof dst, "%s/saves/%s.mpk", user_dir, stem)
                                 : snprintf(dst, sizeof dst, "%s/saves/%s-%d.mpk", user_dir, stem, n);
        if (wrote >= (int)sizeof dst) {
            if (err && err_cap) snprintf(err, err_cap, "Controller Pak destination path too long");
            return -1;
        }
        const bool taken = access(dst, F_OK) == 0;
        const bool copied = taken && same_bytes(src_path, dst);
        held = copied || strcmp(src_path, dst) == 0;
        placed = held || !taken;
    }
    if (!placed) {
        if (err && err_cap) snprintf(err, err_cap, "no free name for the Controller Pak");
        return -1;
    }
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

static SeenKind seen_find(const char *user_dir, const char *path, const MoTechPackImporter *importers, size_t count,
                          const MoTechPackImporter **matched, char *edition_id, size_t edition_cap)
{
    char record[INST_PATH], line[SEEN_LINE];
    if (snprintf(record, sizeof record, "%s/" SEEN_FILE, user_dir) >= (int)sizeof record) return SEEN_NONE;
    FILE *f = fopen(record, "r");
    if (!f) return SEEN_NONE;
    SeenKind found = SEEN_NONE;
    while (found == SEEN_NONE && fgets(line, sizeof line, f)) {
        char *game, *edition, *seen_path, key[128];
        if (!seen_parse(line, &game, &edition, &seen_path) || strcmp(seen_path, path) != 0) continue;
        for (size_t k = 0; k < count; ++k) {
            if (strcmp(importers[k].game_id, game) != 0) continue;
            if (!seen_key(key, sizeof key, path, importers[k].version) || strcmp(key, line) != 0) continue;
            *matched = &importers[k];
            snprintf(edition_id, edition_cap, "%s", edition);
            found = strcmp(edition, "-") ? SEEN_ROM : SEEN_OTHER;
        }
    }
    fclose(f);
    return found;
}

/* Rewrites the record with this file's line in place of any earlier one. A record that cannot be written costs only a
 * second identification. */
static void seen_put(const char *user_dir, const char *path, const MoTechPackImporter *importer, const char *edition_id)
{
    char record[INST_PATH], tmp[INST_PATH], line[SEEN_LINE], key[128];
    if (!seen_key(key, sizeof key, path, importer->version)) return;
    if (snprintf(record, sizeof record, "%s/" SEEN_FILE, user_dir) >= (int)sizeof record) return;
    if (snprintf(tmp, sizeof tmp, "%s.tmp.%ld", record, (long)getpid()) >= (int)sizeof tmp) return;
    FILE *out = fopen(tmp, "w");
    if (!out) return;
    FILE *in = fopen(record, "r");
    while (in && fgets(line, sizeof line, in)) {
        char copy[SEEN_LINE], *game, *edition, *seen_path;
        snprintf(copy, sizeof copy, "%s", line);
        if (seen_parse(copy, &game, &edition, &seen_path) && strcmp(seen_path, path) != 0) fputs(line, out);
    }
    if (in) fclose(in);
    fprintf(out, "%s\t%s\t%s\t%s\n", key, importer->game_id, edition_id, path);
    bool ok = !ferror(out);
    if (fclose(out) != 0) ok = false;
#ifdef _WIN32
    if (ok && remove(record) != 0 && errno != ENOENT) ok = false;
#endif
    if (ok && rename(tmp, record) != 0) ok = false;
    if (!ok && remove(tmp) != 0) fprintf(stderr, "inbox: warning: could not remove %s: %s\n", tmp, strerror(errno));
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
    if (!user_dir || !*user_dir) return false;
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

int inst_inbox_process(const char *user_dir, const char *extra_dir, const MoTechPackImporter *importers,
                       size_t importer_count, InstImportProgressFn progress, void *progress_ctx,
                       InstInboxResult *result)
{
    InstInboxResult local = {0};
    if (!result) result = &local;
    *result = (InstInboxResult){0};

    if (!user_dir || !*user_dir || !importers || importer_count == 0) {
        snprintf(result->error, sizeof result->error, "invalid inbox arguments");
        result->io_error = true;
        return -1;
    }
    if (inst_user_prepare(user_dir) != 0) {
        snprintf(result->error, sizeof result->error, "cannot prepare user folder: %s", strerror(errno));
        result->io_error = true;
        return -1;
    }
    char roms_dir[INST_PATH];
    if (snprintf(roms_dir, sizeof roms_dir, "%s/roms", user_dir) >= (int)sizeof roms_dir) {
        snprintf(result->error, sizeof result->error, "roms directory path too long");
        result->io_error = true;
        return -1;
    }

    CandidateList list = {0};
    size_t own_count = 0;
    if (list_candidates(roms_dir, extra_dir, &list, &own_count) != 0) {
        snprintf(result->error, sizeof result->error, "cannot scan %s: %s", roms_dir, strerror(errno));
        result->io_error = true;
        return -1;
    }
    result->candidates_found = list.count;
    if (list.count == 0) {
        candidates_free(&list);
        return 0;
    }

    for (size_t i = 0; i < list.count; ++i) {
        const char *filename = list.items[i];
        const bool own = i < own_count;
        const char *dir = own ? roms_dir : extra_dir;
        char full[INST_PATH];
        if (!candidate_path(full, sizeof full, dir, filename)) continue;

        /* Controller Pak drop-ins (.mpk/.pak/.dex, or 32 KiB/DexDrive .n64): import to <USER_DIR>/saves/
         * and delete the consumed inbox file (invalid pak files move safely to roms/rejected/). */
        if (is_cpak_drop(filename, full)) {
            if (!own) continue;
            if (progress) {
                char msg[256];
                snprintf(msg, sizeof msg, "Importing Controller Pak: %s", filename);
                progress(((float)i + 0.5f) / (float)list.count, msg, progress_ctx);
            }
            char saved_path[INST_PATH] = "";
            char why[512] = "";
            if (inst_inbox_import_cpak(user_dir, full, saved_path, sizeof saved_path, why, sizeof why) == 0) {
                if (unlink(full) != 0)
                    fprintf(stderr, "inbox: warning: could not remove consumed Controller Pak %s: %s\n", full,
                            strerror(errno));
                else
                    fprintf(stderr, "inbox: imported Controller Pak %s -> %s\n", filename, saved_path);
                result->cpak_installed_count++;
                snprintf(result->last_cpak_path, sizeof result->last_cpak_path, "%s", saved_path);
            } else {
                char rej_path[INST_PATH] = "";
                (void)move_to_rejected(roms_dir, filename, full, rej_path, sizeof rej_path);
                fprintf(stderr, "inbox: rejected Controller Pak %s -> %s (%s)\n", filename, rej_path, why);
                if (result->rejected_count < INST_INBOX_MAX_ITEMS) {
                    InstInboxRejected *r = &result->rejected[result->rejected_count++];
                    snprintf(r->filename, sizeof r->filename, "%s", filename);
                    snprintf(r->rejected_path, sizeof r->rejected_path, "%s", rej_path);
                    snprintf(r->reason, sizeof r->reason, "%s", why[0] ? why : "invalid Controller Pak");
                }
            }
            continue;
        }

        const MoTechPackImporter *matched = nullptr;
        char ed_id[64] = "", ed_label[128] = "", last_reason[512] = "unrecognized ROM file";
        const SeenKind seen = seen_find(user_dir, full, importers, importer_count, &matched, ed_id, sizeof ed_id);
        if (seen == SEEN_ROM && matched->keeps_pack(user_dir, ed_id, matched->ctx)) {
            result->current_count++;
            continue;
        }
        if (seen == SEEN_OTHER && !own) continue;
        if (progress) {
            char msg[INST_PATH + 32];
            snprintf(msg, sizeof msg, "Checking %s", filename);
            progress((float)i / (float)list.count, msg, progress_ctx);
        }
        matched = nullptr;
        for (size_t k = 0; k < importer_count; ++k) {
            char why[512] = "";
            if (importers[k].identify &&
                importers[k].identify(full, ed_id, sizeof ed_id, ed_label, sizeof ed_label, why, sizeof why,
                                      importers[k].ctx)) {
                matched = &importers[k];
                break;
            }
            if (why[0]) snprintf(last_reason, sizeof last_reason, "%s", why);
        }

        if (!matched) {
            if (!own) {
                fprintf(stderr, "inbox: ignored %s (%s)\n", full, last_reason);
                seen_put(user_dir, full, &importers[0], "-");
                continue;
            }
            char rej_path[INST_PATH] = "";
            (void)move_to_rejected(roms_dir, filename, full, rej_path, sizeof rej_path);
            fprintf(stderr, "inbox: rejected %s -> %s (%s)\n", filename, rej_path, last_reason);
            if (result->rejected_count < INST_INBOX_MAX_ITEMS) {
                InstInboxRejected *r = &result->rejected[result->rejected_count++];
                snprintf(r->filename, sizeof r->filename, "%s", filename);
                snprintf(r->rejected_path, sizeof r->rejected_path, "%s", rej_path);
                snprintf(r->reason, sizeof r->reason, "%s", last_reason);
            }
            continue;
        }

        if (matched->keeps_pack(user_dir, ed_id, matched->ctx)) {
            seen_put(user_dir, full, matched, ed_id);
            result->current_count++;
            continue;
        }

        if (inst_user_prepare_game(user_dir, matched->game_id) != 0) {
            snprintf(result->error, sizeof result->error, "cannot prepare games/%s: %s", matched->game_id,
                     strerror(errno));
            result->io_error = true;
            candidates_free(&list);
            return -1;
        }

        snprintf(result->working, sizeof result->working, "%s", ed_id);
        InboxProgressBridge bridge = {
            .outer = progress,
            .outer_ctx = progress_ctx,
            .index = i,
            .total = list.count,
        };

        char pk3_path[INST_PATH] = "";
        char err[512] = "";
        const int rc = matched->extract_pk3(full, user_dir, progress ? inbox_progress_cb : nullptr, &bridge, pk3_path,
                                            sizeof pk3_path, err, sizeof err, matched->ctx);
        if (rc != 0) {
            fprintf(stderr, "inbox: extraction of %s failed: %s\n", filename, err);
            snprintf(result->error, sizeof result->error, "%s", err[0] ? err : "ROM extraction failed");
            result->io_error = true;
            candidates_free(&list);
            return -1;
        }

        char verified_id[64] = "";
        if (matched->verify_pk3 &&
            matched->verify_pk3(pk3_path, verified_id, sizeof verified_id, err, sizeof err, matched->ctx) != 0) {
            fprintf(stderr, "inbox: verification of %s failed: %s\n", pk3_path, err);
            (void)remove(pk3_path);
            snprintf(result->error, sizeof result->error, "extracted pack failed verification: %s", err);
            result->io_error = true;
            candidates_free(&list);
            return -1;
        }

        seen_put(user_dir, full, matched, ed_id);
        fprintf(stderr, "inbox: installed %s from %s\n", pk3_path, filename);

        if (result->installed_count < INST_INBOX_MAX_ITEMS) {
            InstInboxInstalled *inst = &result->installed[result->installed_count++];
            snprintf(inst->game_id, sizeof inst->game_id, "%s", matched->game_id);
            snprintf(inst->edition_id, sizeof inst->edition_id, "%s", verified_id[0] ? verified_id : ed_id);
            snprintf(inst->edition_label, sizeof inst->edition_label, "%s", ed_label);
            snprintf(inst->pk3_path, sizeof inst->pk3_path, "%s", pk3_path);
        }
        if (progress) {
            char msg[INST_PATH + 32];
            snprintf(msg, sizeof msg, "Installed %s", basename_of(pk3_path));
            progress((float)(i + 1u) / (float)list.count, msg, progress_ctx);
        }
    }

    candidates_free(&list);
    return 0;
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
