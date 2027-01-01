/* SPDX-License-Identifier: GPL-3.0-or-later */
/* MoTech launch-time ROM inbox scanner and Rage Wars importer plugin. */
#define _XOPEN_SOURCE 700
#define _FILE_OFFSET_BITS 64 /* the size of a file in the log may pass 2 GiB */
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

#include "moa_example_mods.h"
#include "packaging/native/inst_light.h"
#include "packaging/native/inst_step.h"
#include "qcommon/com_note.h"
#include "qcommon/com_opaque.h"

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
    static const char *const k_exts[] = {".z64", ".v64", INST_ROM_EXT_LE, ".rom", ".bin", ".zip", ".mpk", ".pak", ".dex"};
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
    static const char *const k_exts[] = {".mpk", ".pak", INST_DEX_DRIVE_EXT, ".dex"};
    const char *base = basename_of(src_path);
    snprintf(stem, cap, "%s", given(base) ? base : "controller-pak");
    char *dot = strrchr(stem, '.');
    if (dot && dot != stem && has_ext(stem, k_exts, sizeof k_exts / sizeof k_exts[0])) *dot = '\0';
}

int inst_inbox_read_cpak(const char *path, unsigned char *image, char *err, size_t err_cap)
{
    bool is_dex = false;
    if (!image) return refuse(err, err_cap, "no room for the Controller Pak");
    if (!inst_inbox_validate_cpak(path, &is_dex, err, err_cap)) return -1;
    FILE *f = fopen(path, "rb");
    if (!f) return refuse(err, err_cap, "cannot open Controller Pak file");
    const bool read = fseek(f, is_dex ? (long)CPAK_DEX_HEADER : 0L, SEEK_SET) == 0 &&
                      fread(image, 1, CPAK_RAW_BYTES, f) == CPAK_RAW_BYTES;
    fclose(f);
    return read ? 0 : refuse(err, err_cap, "cannot read Controller Pak file");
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

/* The ROM files already identified, in <user_dir>/cache/roms.seen, so that a launch does not read every retained ROM
 * again. One line per file: size, modification time, build version, game id, edition id (SEEN_NO_ROM for a refused file,
 * SEEN_MOD_ROM for one that example mods are made from) and path. A file that changed, or another build, is identified
 * again. */
#define SEEN_FILE "cache/roms.seen"
#define SEEN_NO_ROM "-"
#define SEEN_MOD_ROM "+"

enum { SEEN_LINE = INST_PATH + 256 };
typedef enum { SEEN_NONE, SEEN_ROM, SEEN_MOD, SEEN_OTHER } SeenKind;

/** What the edition of a record line says about its file. */
static SeenKind seen_kind(const char *edition)
{
    if (strcmp(edition, SEEN_NO_ROM) == 0) return SEEN_OTHER;
    return strcmp(edition, SEEN_MOD_ROM) == 0 ? SEEN_MOD : SEEN_ROM;
}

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
static const InstPackImporter *seen_importer(const char *path, const char *game, const char *recorded,
                                               const InstPackImporter *importers, size_t count)
{
    char key[128];
    const InstPackImporter *matched = nullptr;
    for (size_t k = 0; k < count; ++k) {
        if (strcmp(importers[k].game_id, game) != 0) continue;
        if (seen_key(key, sizeof key, path, importers[k].version) && strcmp(key, recorded) == 0) matched = &importers[k];
    }
    return matched;
}

static SeenKind seen_find(const char *user_dir, const char *path, const InstPackImporter *importers, size_t count,
                          const InstPackImporter **matched, char *edition_id, size_t edition_cap)
{
    char record[INST_PATH], line[SEEN_LINE];
    if (snprintf(record, sizeof record, "%s/" SEEN_FILE, user_dir) >= (int)sizeof record) return SEEN_NONE;
    FILE *f = fopen(record, "r");
    if (!f) return SEEN_NONE;
    SeenKind found = SEEN_NONE;
    while (found == SEEN_NONE && fgets(line, sizeof line, f)) {
        char *game, *edition, *seen_path;
        if (!seen_parse(line, &game, &edition, &seen_path) || strcmp(seen_path, path) != 0) continue;
        const InstPackImporter *importer = seen_importer(path, game, line, importers, count);
        if (!importer) continue;
        *matched = importer;
        snprintf(edition_id, edition_cap, "%s", edition);
        found = seen_kind(edition);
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
static void seen_put(const char *user_dir, const char *path, const InstPackImporter *importer, const char *edition_id)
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
    return ends_with_nocase(filename, INST_DEX_DRIVE_EXT) && inst_inbox_validate_cpak(path, nullptr, nullptr, 0);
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

/* What a file of the inbox asks for. */
typedef enum { WORK_NONE, WORK_CPAK, WORK_ROM } PendingWork;

/** Whether an answer of moa_mods_identify (moa_example_mods.h) names an image of a game of the example mods, also one that it refuses. */
static bool names_mod(MoaModsStatus answer)
{
    return answer == MOA_MODS_OK || answer == MOA_MODS_UNSUPPORTED || answer == MOA_MODS_DAMAGED;
}

/** Whether a file is an image of a game of the example mods, which then stays where it is. */
static bool is_mod_rom(const char *path)
{
    MoaModsRom rom;
    return names_mod(moa_mods_identify(path, &rom));
}

/** Writes the line of the session log for a file of the run: its name without the folders, its size and what became of it. */
static void note_file(const char *path, const char *status, const char *why)
{
    struct stat st;
    const unsigned long long size = stat(path, &st) == 0 ? (unsigned long long)st.st_size : 0u;
    const char *slash = strrchr(path, '/');
    const char *name = slash ? slash + 1 : path;
    const bool told = why && why[0];
    const char *colon = told ? ": " : "";
    Com_Note("inbox: %s: %llu bytes, %s%s%s", name, size, status, colon, told ? why : "");
}

/* A Controller Pak of the inbox asks to be imported, a file not seen before and a ROM whose pack is not kept to be
 * extracted. The ROM of an example mod and a refused file ask for nothing once they were seen. */
static PendingWork pending_work(const char *user_dir, const char *filename, const char *path, bool own,
                                const InstPackImporter *importers, size_t count)
{
    const bool cpak = is_cpak_drop(filename, path);
    if (cpak && !own) return WORK_NONE;
    const InstPackImporter *matched = nullptr;
    char edition[64] = "";
    const SeenKind seen = seen_find(user_dir, path, importers, count, &matched, edition, sizeof edition);
    if (seen == SEEN_MOD || seen == SEEN_OTHER) return WORK_NONE;
    if (cpak) return WORK_CPAK;
    if (seen == SEEN_NONE) return WORK_ROM;
    return matched->keeps_pack(user_dir, edition, matched->ctx) ? WORK_NONE : WORK_ROM;
}

/* Counts the files that ask for at least `least`, up to `most` of them. The ROM of an example mod in the inbox is no
 * WORK_ROM. */
static size_t count_pending(const char *user_dir, const char *extra_dir, const InstPackImporter *importers,
                            size_t importer_count, PendingWork least, size_t most)
{
    if (!given(user_dir)) return 0;
    char roms_dir[INST_PATH];
    if (snprintf(roms_dir, sizeof roms_dir, "%s/roms", user_dir) >= (int)sizeof roms_dir) return 0;
    CandidateList list = {0};
    size_t own_count = 0;
    if (list_candidates(roms_dir, extra_dir, &list, &own_count) != 0) return 0;
    size_t pending = 0;
    for (size_t i = 0; pending < most && i < list.count; ++i) {
        const bool own = i < own_count;
        const char *dir = own ? roms_dir : extra_dir;
        char full[INST_PATH];
        if (!candidate_path(full, sizeof full, dir, list.items[i])) continue;
        if (pending_work(user_dir, list.items[i], full, own, importers, importer_count) < least) continue;
        if (least == WORK_ROM && own && is_mod_rom(full)) continue;
        ++pending;
    }
    candidates_free(&list);
    return pending;
}

bool inst_inbox_has_pending(const char *user_dir, const char *extra_dir, const InstPackImporter *importers,
                            size_t importer_count)
{
    return count_pending(user_dir, extra_dir, importers, importer_count, WORK_CPAK, 1u) > 0;
}

size_t inst_inbox_pending_roms(const char *user_dir, const char *extra_dir, const InstPackImporter *importers,
                               size_t importer_count)
{
    return count_pending(user_dir, extra_dir, importers, importer_count, WORK_ROM, (size_t)-1);
}

typedef struct {
    InstImportProgressFn outer;
    void *outer_ctx;
    size_t done;
    size_t span; /* the steps of the run that the work takes */
    size_t total;
} InboxProgressBridge;

static void inbox_progress_cb(float frac, const char *stage, void *ctx)
{
    const InboxProgressBridge *b = (const InboxProgressBridge *)ctx;
    if (!b || !b->outer || b->total == 0) return;
    const float overall = ((float)b->done + (float)b->span * frac) / (float)b->total;
    b->outer(overall, stage ? stage : "", b->outer_ctx);
}

/** One file of the run. */
typedef struct {
    const char *filename;
    char path[INST_PATH];
    size_t index;
    bool own; /* of the inbox, not of the read-only folder */
    const InstPackImporter *importer;
    void *media; /* what identify loaded, nullptr when it is freed */
    char edition[64], label[128];
} Candidate;

/** One run over the inbox and the read-only folder. */
typedef struct {
    const char *user_dir, *roms_dir, *extra_dir;
    const InstPackImporter *importers;
    size_t importer_count;
    InstImportProgressFn progress;
    void *progress_ctx;
    InstInboxResult *result;
    size_t total; /* the steps of the run: its files, and as many again for the end of a run that installs */
    size_t done;  /* the files that are finished */
    Candidate *ready; /* the identified ROMs that ask for their pack */
    size_t ready_count;
} Inbox;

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

/** Tells the step of the run at a name, at how far the run is with part of the next file included. */
static void show_progress(const Inbox *in, float part, InstStepActivity activity, const char *name)
{
    if (!in->progress) return;
    char step[INST_STEP_TEXT_CAP];
    inst_step_counted(step, activity, name, in->done + (part > 0.0f ? 1u : 0u), in->total);
    in->progress(((float)in->done + part) / (float)in->total, step, in->progress_ctx);
}

/** Lists a refused file with the reason. It stays where the player put it, and is remembered so that no later start asks again. */
static void reject(const Inbox *in, const Candidate *file, const char *kind, const char *why)
{
    InstInboxResult *result = in->result;
    fprintf(stderr, "inbox: refused %s%s, which stays where it is (%s)\n", kind, file->filename, why);
    seen_put(in->user_dir, file->path, &in->importers[0], SEEN_NO_ROM);
    if (result->rejected_count >= INST_INBOX_MAX_ITEMS) return;
    InstInboxRejected *r = &result->rejected[result->rejected_count++];
    snprintf(r->filename, sizeof r->filename, "%s", file->filename);
    snprintf(r->reason, sizeof r->reason, "%s", why[0] ? why : "invalid Controller Pak");
}

/** Imports a Controller Pak drop-in (.mpk/.pak/.dex, or 32 KiB/DexDrive .n64) to <USER_DIR>/saves/ and deletes the
 * consumed inbox file. An invalid one stays. */
static void take_cpak(const Inbox *in, const Candidate *file)
{
    char saved_path[INST_PATH] = "", why[512] = "";
    show_progress(in, 0.5f, INST_STEP_READING, file->filename);
    if (inst_inbox_import_cpak(in->user_dir, file->path, saved_path, sizeof saved_path, why, sizeof why) != 0) {
        reject(in, file, "Controller Pak ", why);
        return;
    }
    if (unlink(file->path) != 0)
        fprintf(stderr, "inbox: warning: could not remove consumed Controller Pak %s: %s\n", file->path, strerror(errno));
    else
        Com_Note("inbox: imported Controller Pak %s -> %s", file->filename, saved_path);
    in->result->cpak_installed_count++;
    snprintf(in->result->last_cpak_path, sizeof in->result->last_cpak_path, "%s", saved_path);
}

/** Asks each importer for the ROM. Without one the reason of the last that gave any is kept. */
static bool identify(const Inbox *in, Candidate *file, char *reason, size_t reason_cap)
{
    for (size_t k = 0; k < in->importer_count; ++k) {
        const InstPackImporter *importer = &in->importers[k];
        char why[512] = "";
        if (importer->identify && importer->identify(file->path, &file->media, file->edition, sizeof file->edition,
                                                     file->label, sizeof file->label, why, sizeof why, importer->ctx)) {
            file->importer = importer;
            return true;
        }
        if (why[0]) snprintf(reason, reason_cap, "%s", why);
    }
    return false;
}

/** Lists an installed pack. */
static void list_installed(InstInboxResult *result, const Candidate *file, const char *pk3_path)
{
    if (result->installed_count >= INST_INBOX_MAX_ITEMS) return;
    InstInboxInstalled *inst = &result->installed[result->installed_count++];
    snprintf(inst->game_id, sizeof inst->game_id, "%s", file->importer->game_id);
    snprintf(inst->edition_id, sizeof inst->edition_id, "%s", file->edition);
    snprintf(inst->edition_label, sizeof inst->edition_label, "%s", file->label);
    snprintf(inst->pk3_path, sizeof inst->pk3_path, "%s", pk3_path);
}

/** Frees what a file loaded. */
static void release(Candidate *file)
{
    if (file->media) file->importer->release(file->media, file->importer->ctx);
    file->media = nullptr;
}

/** The progress of a longer work of span steps, which begins where the run is now. */
static InboxProgressBridge bridge_here(const Inbox *in, size_t span)
{
    return (InboxProgressBridge){
        .outer = in->progress,
        .outer_ctx = in->progress_ctx,
        .done = in->done,
        .span = span,
        .total = in->total,
    };
}

/** Extracts the pack of an identified ROM. */
static int install(Inbox *in, const Candidate *file)
{
    const InstPackImporter *importer = file->importer;
    InstInboxResult *result = in->result;
    if (inst_user_prepare_game(in->user_dir, importer->game_id) != 0)
        return fail_run(result, "cannot prepare games/%s: %s", importer->game_id, strerror(errno));
    snprintf(result->working, sizeof result->working, "%s", file->edition);
    InboxProgressBridge bridge = bridge_here(in, 1u);
    char pk3_path[INST_PATH] = "", err[512] = "";
    if (importer->extract_pk3(file->media, in->user_dir, in->progress ? inbox_progress_cb : nullptr, &bridge, pk3_path,
                              sizeof pk3_path, err, sizeof err, importer->ctx) != 0) {
        fprintf(stderr, "inbox: extraction of %s failed: %s\n", file->filename, err);
        return fail_run(result, "%s", err[0] ? err : "ROM extraction failed");
    }
    seen_put(in->user_dir, file->path, importer, file->edition);
    Com_Note("inbox: installed %s from %s", pk3_path, file->filename);
    list_installed(result, file, pk3_path);
    ++in->done;
    show_progress(in, 0.0f, INST_STEP_CHECKING, basename_of(pk3_path));
    return 0;
}

/** Whether the file's edition needs no extraction. */
static bool pack_kept(const Inbox *in, const Candidate *file)
{
    return file->importer->keeps_pack(in->user_dir, file->edition, file->importer->ctx);
}

/** Counts a ROM that needs no extraction, and remembers it so that the next launch does not read it. */
static void keep(Inbox *in, const Candidate *file)
{
    seen_put(in->user_dir, file->path, file->importer, file->edition);
    in->result->current_count++;
    ++in->done;
}

static bool same_edition(const Candidate *a, const Candidate *b)
{
    return a->importer == b->importer && strcmp(a->edition, b->edition) == 0;
}

/** Puts an identified ROM aside for its extraction. Only the first copy of an edition stays loaded. */
static int make_ready(Inbox *in, Candidate *file)
{
    for (size_t i = 0; i < in->ready_count; ++i)
        if (same_edition(&in->ready[i], file)) release(file);
    Candidate *grown = realloc(in->ready, (in->ready_count + 1u) * sizeof *grown);
    if (!grown) {
        release(file);
        return fail_run(in->result, "no memory for the ROMs of the inbox");
    }
    in->ready = grown;
    in->ready[in->ready_count++] = *file;
    return 0;
}

/** Sets a file aside that no importer knows. The ROM of an example mod stays in the inbox, and every file of the read-only
 * folder where it is. */
static void refuse_rom(Inbox *in, const Candidate *file, const char *reason)
{
    MoaModsRom rom = {0};
    const MoaModsStatus answer = file->own ? moa_mods_identify(file->path, &rom) : MOA_MODS_UNKNOWN;
    if (names_mod(answer)) {
        char status[160];
        snprintf(status, sizeof status, "stays for the example mods, %s %s%s", rom.id, rom.serial,
                 answer == MOA_MODS_OK ? "" : ", which make no pack of it");
        note_file(file->path, status, rom.message);
        seen_put(in->user_dir, file->path, &in->importers[0], SEEN_MOD_ROM);
    } else if (file->own) {
        note_file(file->path, "refused", reason);
        reject(in, file, "", reason);
    } else {
        note_file(file->path, "ignored in the extra ROM folder", reason);
        fprintf(stderr, "inbox: ignored %s (%s)\n", file->path, reason);
        seen_put(in->user_dir, file->path, &in->importers[0], SEEN_NO_ROM);
    }
    ++in->done;
}

/** Takes one ROM file: one that is known and kept is left alone, one no importer knows is refused, any other waits for its
 * extraction. */
static int take_rom(Inbox *in, Candidate *file)
{
    char reason[512] = "unrecognized ROM file";
    const SeenKind seen = seen_find(in->user_dir, file->path, in->importers, in->importer_count, &file->importer,
                                    file->edition, sizeof file->edition);
    if (seen == SEEN_ROM && pack_kept(in, file)) {
        note_file(file->path, "skipped, the pack of this ROM is current", nullptr);
        in->result->current_count++;
        ++in->done;
        return 0;
    }
    if (seen == SEEN_MOD || seen == SEEN_OTHER) {
        note_file(file->path, seen == SEEN_MOD ? "skipped, an earlier start left it to the example mods"
                                               : "skipped, an earlier start refused it",
                  nullptr);
        ++in->done;
        return 0;
    }
    show_progress(in, 0.0f, INST_STEP_READING, file->filename);
    if (!identify(in, file, reason, sizeof reason)) {
        refuse_rom(in, file, reason);
        return 0;
    }
    note_file(file->path, "recognized", file->label);
    if (!pack_kept(in, file)) return make_ready(in, file);
    release(file);
    keep(in, file);
    return 0;
}

/** Whether an earlier start refused a file that has not changed since. */
static bool refused_before(const Inbox *in, const Candidate *file)
{
    const InstPackImporter *matched = nullptr;
    char edition[64] = "";
    return seen_find(in->user_dir, file->path, in->importers, in->importer_count, &matched, edition, sizeof edition) == SEEN_OTHER;
}

/** Takes one file of the run. */
static int take_file(Inbox *in, const char *filename, size_t index, bool own)
{
    Candidate file = {.filename = filename, .index = index, .own = own};
    const bool named = candidate_path(file.path, sizeof file.path, own ? in->roms_dir : in->extra_dir, filename);
    if (named && !is_cpak_drop(filename, file.path)) return take_rom(in, &file);
    if (named && own && !refused_before(in, &file)) take_cpak(in, &file);
    ++in->done;
    return 0;
}

bool inst_inbox_refusal(const char *user_dir, const char *extra_dir, const InstPackImporter *importers, size_t importer_count,
                        char *reason, size_t reason_cap)
{
    char roms_dir[INST_PATH];
    if (!given(user_dir) || snprintf(roms_dir, sizeof roms_dir, "%s/roms", user_dir) >= (int)sizeof roms_dir) return false;
    CandidateList list = {0};
    size_t own_count = 0;
    if (list_candidates(roms_dir, extra_dir, &list, &own_count) != 0) return false;
    const Inbox in = {.user_dir = user_dir, .importers = importers, .importer_count = importer_count};
    bool refused = false, taken = false;
    for (size_t i = 0; !taken && i < list.count; ++i) {
        Candidate file = {.filename = list.items[i]};
        if (!candidate_path(file.path, sizeof file.path, i < own_count ? roms_dir : extra_dir, list.items[i])) continue;
        if (is_cpak_drop(file.filename, file.path)) continue;
        char why[512] = "unrecognized ROM file";
        taken = identify(&in, &file, why, sizeof why);
        if (taken)
            release(&file);
        else if (!refused)
            snprintf(reason, reason_cap, "%s", why);
        refused = refused || !taken;
    }
    candidates_free(&list);
    return refused && !taken;
}

/** Whether a file is a ROM of a game whose pack is not kept. */
static bool asks_for_pack(const Inbox *in, Candidate *file)
{
    char reason[512] = "";
    const SeenKind seen = seen_find(in->user_dir, file->path, in->importers, in->importer_count, &file->importer,
                                    file->edition, sizeof file->edition);
    if (seen == SEEN_MOD || seen == SEEN_OTHER) return false;
    if (seen == SEEN_NONE && !identify(in, file, reason, sizeof reason)) return false;
    release(file);
    return !pack_kept(in, file);
}

bool inst_inbox_finds_rom(const char *user_dir, const char *extra_dir, const InstPackImporter *importers, size_t importer_count)
{
    char roms_dir[INST_PATH];
    if (!given(user_dir) || snprintf(roms_dir, sizeof roms_dir, "%s/roms", user_dir) >= (int)sizeof roms_dir) return false;
    CandidateList list = {0};
    size_t own_count = 0;
    if (list_candidates(roms_dir, extra_dir, &list, &own_count) != 0) return false;
    const Inbox in = {.user_dir = user_dir, .importers = importers, .importer_count = importer_count};
    bool found = false;
    for (size_t i = 0; !found && i < list.count; ++i) {
        Candidate file = {.filename = list.items[i]};
        if (!candidate_path(file.path, sizeof file.path, i < own_count ? roms_dir : extra_dir, list.items[i])) continue;
        found = !is_cpak_drop(file.filename, file.path) && asks_for_pack(&in, &file);
    }
    candidates_free(&list);
    return found;
}

/** Orders the ROMs by importer, then by the rank of their edition, then as they were found. */
static int by_rank(const void *a, const void *b)
{
    const Candidate *x = a, *y = b;
    if (x->importer != y->importer) return x->importer < y->importer ? -1 : 1;
    const size_t left = x->importer->rank(x->edition, x->importer->ctx);
    const size_t right = y->importer->rank(y->edition, y->importer->ctx);
    if (left != right) return left < right ? -1 : 1;
    return (x->index > y->index) - (x->index < y->index);
}

/** Installs the packs of the ROMs that wait. A second copy of an edition is not extracted. */
static int install_ready(Inbox *in)
{
    if (in->ready_count > 1u) qsort(in->ready, in->ready_count, sizeof *in->ready, by_rank);
    for (size_t i = 0; i < in->ready_count; ++i) {
        Candidate *file = &in->ready[i];
        const bool copy = i > 0 && same_edition(&in->ready[i - 1u], file);
        if (copy)
            keep(in, file);
        else if (install(in, file) != 0)
            return -1;
        release(file);
    }
    return 0;
}

/** Whether the run installed a pack of an importer. */
static bool has_installed(const InstInboxResult *result, const InstPackImporter *importer)
{
    for (size_t i = 0; i < result->installed_count; ++i)
        if (strcmp(result->installed[i].game_id, importer->game_id) == 0) return true;
    return false;
}

/** Ends the run of each importer that installed a pack. The packs play without it, so a failure is only told. */
static void finish_run(const Inbox *in)
{
    InstInboxResult *result = in->result;
    if (result->installed_count > 0)
        snprintf(result->working, sizeof result->working, "%s", result->installed[0].edition_id);
    for (size_t k = 0; k < in->importer_count; ++k) {
        const InstPackImporter *importer = &in->importers[k];
        if (!importer->finish || !has_installed(result, importer)) continue;
        InboxProgressBridge bridge = bridge_here(in, in->total - in->done);
        char err[512] = "";
        if (importer->finish(in->user_dir, in->progress ? inbox_progress_cb : nullptr, &bridge, err, sizeof err,
                             importer->ctx) != 0)
            fprintf(stderr, "inbox: the packs of %s are installed, but not finished: %s\n", importer->game_id, err);
    }
}

/** Whether an importer ends its run with a step of its own. */
static bool any_finish(const InstPackImporter *importers, size_t count)
{
    for (size_t k = 0; k < count; ++k)
        if (importers[k].finish) return true;
    return false;
}

int inst_inbox_process(const char *user_dir, const char *extra_dir, const InstPackImporter *importers,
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
    Inbox in = {
        .user_dir = user_dir,
        .roms_dir = roms_dir,
        .extra_dir = extra_dir,
        .importers = importers,
        .importer_count = importer_count,
        .progress = progress,
        .progress_ctx = progress_ctx,
        .result = result,
        .total = any_finish(importers, importer_count) ? 2u * list.count : list.count,
    };
    int status = 0;
    for (size_t i = 0; status == 0 && i < list.count; ++i) status = take_file(&in, list.items[i], i, i < own_count);
    if (status == 0) status = install_ready(&in);
    if (status == 0) finish_run(&in);
    for (size_t i = 0; i < in.ready_count; ++i) release(&in.ready[i]);
    free(in.ready);
    candidates_free(&list);
    return status;
}

/* ---- Rage Wars InstPackImporter implementation ---- */

static void ragewars_release(void *media, void *ctx)
{
    (void)ctx;
    inst_rom_free(media);
    free(media);
}

static bool ragewars_identify(const char *path, void **media, char *edition_id, size_t edition_cap, char *edition_label,
                              size_t label_cap, char *err, size_t err_cap, void *ctx)
{
    InstRom *rom = malloc(sizeof *rom);
    if (!rom) {
        snprintf(err, err_cap, "no memory for the ROM");
        return false;
    }
    if (inst_rom_load(rom, (const InstGame *)ctx, path) == INST_ROM_SUPPORTED && rom->dump) {
        snprintf(edition_id, edition_cap, "%s", rom->dump->id);
        snprintf(edition_label, label_cap, "%s", rom->dump->label);
        *media = rom;
        return true;
    }
    snprintf(err, err_cap, "%s", rom->message[0] ? rom->message : "unsupported ROM");
    ragewars_release(rom, ctx);
    return false;
}

static int ragewars_extract_pk3(const void *media, const char *user_dir, InstImportProgressFn progress,
                                void *progress_ctx, char *out_pk3_path, size_t out_pk3_cap, char *err, size_t err_cap,
                                void *ctx)
{
    return inst_assets_extract_pk3((const InstGame *)ctx, user_dir, media, nullptr, progress, progress_ctx, out_pk3_path,
                                   out_pk3_cap, err, err_cap);
}

/** The editions rank as the catalog of the game lists them, which is the order the game takes them in. */
static size_t ragewars_rank(const char *edition_id, void *ctx)
{
    const InstGame *game = (const InstGame *)ctx;
    size_t rank = 0;
    while (rank < game->dump_count && strcmp(game->dumps[rank].id, edition_id) != 0) ++rank;
    return rank;
}

static int ragewars_finish(const char *user_dir, InstImportProgressFn progress, void *progress_ctx, char *err,
                           size_t err_cap, void *ctx)
{
    return inst_assets_light((const InstGame *)ctx, user_dir, progress, progress_ctx, err, err_cap);
}

static bool ragewars_keeps_pack(const char *user_dir, const char *edition_id, void *ctx)
{
    return inst_assets_pack_kept((const InstGame *)ctx, user_dir, edition_id);
}

InstPackImporter inst_ragewars_importer(const InstGame *game)
{
    const char *id = game && game->game_id && game->game_id[0] ? game->game_id : "ragewars";
    const char *title = game && game->title ? game->title : "Turok Rage Wars";
    const bool lights = inst_light_file_count > 0; /* a program without light files has nothing to end a run with */
    InstPackImporter importer = {
        .game_id = id,
        .display_name = title,
        .identify = ragewars_identify,
        .extract_pk3 = ragewars_extract_pk3,
        .release = ragewars_release,
        .rank = ragewars_rank,
        .keeps_pack = ragewars_keeps_pack,
        .version = game ? game->version : nullptr,
        .ctx = Com_Opaque(game),
    };
    if (lights) importer.finish = ragewars_finish;
    return importer;
}
