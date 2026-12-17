/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_layout.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
/* Windows builds map the two argument POSIX mkdir to rage_win_mkdir in compat/win_posix.h. */
#define MKDIR(path) mkdir(path, 0755)

#define STAGE_PREFIX ".stage-"

static int join(char *out, size_t capacity, const char *a, const char *b) {
    int n = snprintf(out, capacity, "%s/%s", a, b);
    if (n < 0 || (size_t)n >= capacity) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

static bool lstat_is(const char *path, mode_t kind) {
    struct stat st;
#ifdef _WIN32
    return !stat(path, &st) && (st.st_mode & S_IFMT) == kind;
#else
    return !lstat(path, &st) && (st.st_mode & S_IFMT) == kind;
#endif
}

/* Deletes a file or a directory tree of ours. A link is removed itself and never followed. */
static int remove_tree(const char *path, size_t *removed) {
    if (!lstat_is(path, S_IFDIR)) {
        if (access(path, F_OK) && errno == ENOENT)
            return 0;
        if (unlink(path))
            return -1;
        ++*removed;
        return 0;
    }
    DIR *dir = opendir(path);
    if (!dir)
        return -1;
    int failure = 0;
    for (struct dirent *entry; (entry = readdir(dir));) {
        char child[INST_PATH];
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        if (join(child, sizeof child, path, entry->d_name) || remove_tree(child, removed))
            failure = failure ? failure : -1;
    }
    closedir(dir);
    if (failure || rmdir(path))
        return -1;
    ++*removed;
    return 0;
}

static bool pack_dump(const InstGame *game, const char *id, const InstDump **dump) {
    *dump = inst_dump_by_id(game, id);
    return *dump && inst_ragewars_pack_supported(*dump);
}

static int sync_dir(const char *path);
static size_t record_text(const InstDump *const *ids, size_t count, char *out, size_t capacity);
static int write_record(const char *packs, const char *text, size_t size);

/* Migrates a 1.0.2 packs.current generation (single-ROM packs/<gen> or multi-ROM packs/<gen>/<id>)
 * into the per-ROM layout packs/<id> + packs/ROMS so upgrades boot straight into the game. */
static void migrate_legacy_generation(const InstGame *game, const char *folder) {
    char current_path[INST_PATH], packs[INST_PATH], gen_dir[INST_PATH];
    if (join(current_path, sizeof current_path, folder, "packs.current") ||
        join(packs, sizeof packs, folder, "packs"))
        return;
    FILE *file = fopen(current_path, "rb");
    if (!file)
        return;
    char gen[65];
    size_t got = fread(gen, 1, sizeof gen, file);
    bool bad = ferror(file);
    fclose(file);
    if (bad || got < 2 || got == sizeof gen || gen[got - 1] != '\n' || memchr(gen, '\0', got))
        return;
    gen[got - 1] = '\0';
    static const char allowed[] = "0123456789abcdefghijklmnopqrstuvwxyz-";
    if (!gen[0] || strspn(gen, allowed) != strlen(gen))
        return;
    if (join(gen_dir, sizeof gen_dir, packs, gen) || !lstat_is(gen_dir, S_IFDIR))
        return;

    const InstDump *found[INST_LAYOUT_LIMIT];
    size_t found_count = 0;

    /* Single-ROM 1.0.2 layout: packs/<gen> itself is a verified pack directory. */
    InstPack *single = inst_ragewars_pack_open(game, gen_dir);
    if (single) {
        const InstDump *dump = inst_ragewars_pack_dump(single);
        inst_pack_close(single);
        if (dump && inst_ragewars_pack_supported(dump)) {
            char dest[INST_PATH];
            if (!join(dest, sizeof dest, packs, dump->id)) {
                if (lstat_is(dest, S_IFDIR) || !rename(gen_dir, dest))
                    found[found_count++] = dump;
            }
        }
    }

    /* Multi-ROM 1.0.2 layout: packs/<gen>/<id> holds each cartridge pack in catalogue order. */
    if (found_count == 0) {
        for (size_t row = 0; row < game->dump_count && found_count < INST_LAYOUT_LIMIT; ++row) {
            const InstDump *dump = &game->dumps[row];
            if (!inst_ragewars_pack_supported(dump))
                continue;
            char sub[INST_PATH], dest[INST_PATH];
            if (join(sub, sizeof sub, gen_dir, dump->id) || !lstat_is(sub, S_IFDIR))
                continue;
            InstPack *pack = inst_ragewars_pack_open(game, sub);
            if (!pack)
                continue;
            bool match = inst_ragewars_pack_dump(pack) == dump;
            inst_pack_close(pack);
            if (!match || join(dest, sizeof dest, packs, dump->id))
                continue;
            if (lstat_is(dest, S_IFDIR) || !rename(sub, dest))
                found[found_count++] = dump;
        }
    }

    if (found_count == 0)
        return;

    char text[512];
    size_t text_size = record_text(found, found_count, text, sizeof text);
    if (!text_size || write_record(packs, text, text_size))
        return;
    remove(current_path);
    if (lstat_is(gen_dir, S_IFDIR)) {
        size_t removed = 0;
        remove_tree(gen_dir, &removed);
    }
    sync_dir(folder);
    sync_dir(packs);
}

int inst_layout_read(const InstGame *game, const char *folder, const InstDump **out, size_t capacity,
                     size_t *count) {
    char path[INST_PATH];
    *count = 0;
    if (join(path, sizeof path, folder, "packs/" INST_LAYOUT_RECORD))
        return -1;
    FILE *file = fopen(path, "rb");
    if (!file) {
        if (errno != ENOENT)
            return -1;
        migrate_legacy_generation(game, folder);
        file = fopen(path, "rb");
        if (!file)
            return errno == ENOENT ? 0 : -1;
    }
    char row[96];
    int result = 0;
    while (fgets(row, sizeof row, file)) {
        char *end = strchr(row, '\n');
        const InstDump *dump;
        if (!end || *count == capacity) {
            result = -1;
            break;
        }
        *end = '\0';
        if (!pack_dump(game, row, &dump)) {
            result = -1;
            break;
        }
        for (size_t i = 0; i < *count; ++i)
            if (out[i] == dump)
                result = -1;
        if (result)
            break;
        out[(*count)++] = dump;
    }
    if (ferror(file))
        result = -1;
    fclose(file);
    if (result) {
        errno = EINVAL;
        *count = 0;
    }
    return result;
}

bool inst_layout_recorded(const char *folder) {
    char path[INST_PATH];
    return !join(path, sizeof path, folder, "packs/" INST_LAYOUT_RECORD) && lstat_is(path, S_IFREG);
}

bool inst_layout_exists(const char *folder) {
    char packs[INST_PATH];
    if (join(packs, sizeof packs, folder, "packs"))
        return false;
    DIR *dir = opendir(packs);
    if (!dir)
        return false;
    bool any = false;
    for (struct dirent *entry; !any && (entry = readdir(dir));)
        any = strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..");
    closedir(dir);
    return any;
}

InstPack *inst_layout_open(const InstGame *game, const char *folder, const InstDump *dump) {
    char path[INST_PATH], leaf[96];
    snprintf(leaf, sizeof leaf, "packs/%s", dump->id);
    if (join(path, sizeof path, folder, leaf))
        return NULL;
    InstPack *pack = inst_ragewars_pack_open(game, path);
    if (pack && inst_ragewars_pack_dump(pack) != dump) {
        inst_pack_close(pack);
        return NULL;
    }
    return pack;
}

static int fail(char *err, size_t size, const char *what, const char *path, const char *cure) {
    int saved = errno;
    snprintf(err, size, "%s %s: %s. %s", what, path, saved ? strerror(saved) : "failed", cure);
    return -1;
}

static int sync_dir(const char *path) {
#ifdef _WIN32
    (void)path;
    return 0;
#else
    int fd = open(path, O_RDONLY | O_DIRECTORY);
    if (fd < 0)
        return -1;
    int rc = fsync(fd);
    int closed = close(fd);
    return rc ? rc : closed;
#endif
}

/* The text the record must hold for `ids`. */
static size_t record_text(const InstDump *const *ids, size_t count, char *out, size_t capacity) {
    size_t used = 0;
    out[0] = '\0';
    for (size_t i = 0; i < count; ++i) {
        int n = snprintf(out + used, capacity - used, "%s\n", ids[i]->id);
        if (n < 0 || (size_t)n >= capacity - used)
            return 0;
        used += (size_t)n;
    }
    return used;
}

static bool record_is(const char *path, const char *text, size_t size) {
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    char have[512];
    size_t got = fread(have, 1, sizeof have, file);
    bool same = !ferror(file) && feof(file) && got == size && !memcmp(have, text, size);
    fclose(file);
    return same;
}

static int write_record(const char *packs, const char *text, size_t size) {
    char path[INST_PATH], temporary[INST_PATH];
    if (join(path, sizeof path, packs, INST_LAYOUT_RECORD) || join(temporary, sizeof temporary, packs, ".ROMS.tmp"))
        return -1;
    FILE *file = fopen(temporary, "wb");
    if (!file)
        return -1;
    int bad = fwrite(text, 1, size, file) != size || fflush(file);
#ifndef _WIN32
    bad = bad || fsync(fileno(file));
#endif
    bad = fclose(file) || bad;
    if (bad || rename(temporary, path)) {
        remove(temporary);
        return -1;
    }
    return sync_dir(packs);
}

static bool wanted_name(const char *name, const InstDump *const *ids, size_t count) {
    if (!strcmp(name, INST_LAYOUT_RECORD))
        return true;
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(name, ids[i]->id))
            return true;
    return false;
}

static int apply(const InstGame *game, const char *folder, const char *source,
                 const InstDump *const *want, size_t want_count,
                 const InstRom *roms, size_t rom_count, InstLayoutProgress progress, void *context,
                 InstLayoutResult *result, char *err, size_t err_size) {
    InstLayoutResult none = {0};
    *result = none;
    /* the wanted set in catalogue order, without repeats */
    for (size_t row = 0; row < game->dump_count; ++row) {
        const InstDump *dump = &game->dumps[row];
        for (size_t i = 0; i < want_count; ++i)
            if (want[i] == dump && result->count < INST_LAYOUT_LIMIT) {
                result->dump[result->count++] = dump;
                break;
            }
    }
    char packs[INST_PATH];
    if (join(packs, sizeof packs, folder, "packs"))
        return fail(err, err_size, "path too long:", folder, "Choose a shorter folder name");
    if (MKDIR(folder) && errno != EEXIST)
        return fail(err, err_size, "cannot create folder", folder, "Choose a folder you can write to");
    if (MKDIR(packs) && errno != EEXIST)
        return fail(err, err_size, "cannot create folder", packs, "Choose a folder you can write to");
    if (!lstat_is(packs, S_IFDIR)) {
        errno = ENOTDIR;
        return fail(err, err_size, "not a folder:", packs, "Move that file away or choose another folder");
    }
    for (size_t i = 0; i < result->count; ++i) {
        const InstDump *dump = result->dump[i];
        if (progress)
            progress(context, dump, i, result->count);
        InstPack *have = inst_layout_open(game, folder, dump);
        if (have && inst_pack_current(have)) {
            inst_pack_close(have);
            continue;
        }
        const InstRom *rom = NULL;
        for (size_t k = 0; k < rom_count && !rom; ++k)
            if (roms[k].dump == dump)
                rom = &roms[k];
        const char *origin = have ? folder : source;
        inst_pack_close(have);
        if (!rom && !origin) {
            snprintf(err, err_size, "no ROM was given for %s and %s/%s holds no good pack of it. Choose that ROM again.",
                     dump->label, packs, dump->id);
            return -1;
        }
        char stage[INST_PATH], target[INST_PATH], leaf[96];
        snprintf(leaf, sizeof leaf, STAGE_PREFIX "%s", dump->id);
        if (join(stage, sizeof stage, packs, leaf) || join(target, sizeof target, packs, dump->id))
            return fail(err, err_size, "path too long:", folder, "Choose a shorter folder name");
        if (remove_tree(stage, &result->removed) || MKDIR(stage))
            return fail(err, err_size, "cannot stage", stage, "Free disk space or choose another folder");
        int bad = -1;
        if (rom) {
            bad = inst_ragewars_pack_stage(game, rom, stage);
        } else {
            char from[INST_PATH];
            snprintf(leaf, sizeof leaf, "packs/%s", dump->id);
            InstPack *old = inst_layout_open(game, origin, dump);
            if (old && !join(from, sizeof from, origin, leaf))
                bad = inst_ragewars_pack_retain(old, from, stage);
            inst_pack_close(old);
        }
        InstPack *check = bad ? NULL : inst_ragewars_pack_open(game, stage);
        bad = !check || inst_ragewars_pack_dump(check) != dump;
        inst_pack_close(check);
        if (bad) {
            int saved = errno;
            (void)remove_tree(stage, &result->removed);
            errno = saved;
            return fail(err, err_size, "cannot unpack assets for", dump->label,
                        rom ? "Check free space and folder permissions" : "Choose the original ROM again");
        }
        if (remove_tree(target, &result->removed) || rename(stage, target)) {
            int saved = errno;
            (void)remove_tree(stage, &result->removed);
            errno = saved;
            return fail(err, err_size, "cannot place", target, "Close the game and try again");
        }
        result->laid[i] = true;
    }
    if (progress)
        progress(context, NULL, result->count, result->count);
    char text[512], record[INST_PATH];
    size_t size = record_text(result->dump, result->count, text, sizeof text);
    if (join(record, sizeof record, packs, INST_LAYOUT_RECORD) || (!size && result->count))
        return fail(err, err_size, "cannot write", packs, "Choose another folder");
    if (!result->count) {
        if (lstat_is(record, S_IFREG) && remove_tree(record, &result->removed))
            return fail(err, err_size, "cannot remove", record, "Close the game and try again");
    } else if (!record_is(record, text, size)) {
        if (write_record(packs, text, size))
            return fail(err, err_size, "cannot write", record, "Free disk space or choose another folder");
        result->record_written = true;
    }
    /* what the new set does not hold goes: other ids, stage leftovers, the earlier generation layout */
    DIR *dir = opendir(packs);
    if (!dir)
        return fail(err, err_size, "cannot read", packs, "Check the folder permissions");
    char stale[64][96];
    size_t stale_count = 0;
    for (struct dirent *entry; (entry = readdir(dir));) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..") ||
            wanted_name(entry->d_name, result->dump, result->count) || strlen(entry->d_name) >= sizeof stale[0] ||
            stale_count == sizeof stale / sizeof stale[0])
            continue;
        strcpy(stale[stale_count++], entry->d_name);
    }
    closedir(dir);
    for (size_t i = 0; i < stale_count; ++i) {
        char path[INST_PATH];
        if (join(path, sizeof path, packs, stale[i]) || remove_tree(path, &result->removed))
            return fail(err, err_size, "cannot remove", packs, "Close the game and try again");
    }
    /* the activation marker and its temporaries of the generation layout */
    dir = opendir(folder);
    if (dir) {
        char old[16][96];
        size_t old_count = 0;
        for (struct dirent *entry; (entry = readdir(dir));)
            if ((!strcmp(entry->d_name, "packs.current") || !strncmp(entry->d_name, "packs.pending-", 14)) &&
                strlen(entry->d_name) < sizeof old[0] && old_count < sizeof old / sizeof old[0])
                strcpy(old[old_count++], entry->d_name);
        closedir(dir);
        for (size_t i = 0; i < old_count; ++i) {
            char path[INST_PATH];
            if (join(path, sizeof path, folder, old[i]) || remove_tree(path, &result->removed))
                return fail(err, err_size, "cannot remove", folder, "Close the game and try again");
        }
    }
    (void)sync_dir(packs);
    return 0;
}

int inst_layout_apply(const InstGame *game, const char *folder, const InstDump *const *want, size_t want_count,
                      const InstRom *roms, size_t rom_count, InstLayoutProgress progress, void *context,
                      InstLayoutResult *result, char *err, size_t err_size) {
    return apply(game, folder, NULL, want, want_count, roms, rom_count, progress, context, result, err, err_size);
}

int inst_layout_upgrade(const InstGame *game, const char *user, const char *folder,
                        char *err, size_t err_size) {
    const InstDump *ids[INST_LAYOUT_LIMIT];
    size_t count;
    InstLayoutResult result;
    if (inst_layout_read(game, user, ids, INST_LAYOUT_LIMIT, &count) || !count)
        return fail(err, err_size, "cannot read packs in", user, "Choose the ROMs again");
    return apply(game, folder, user, ids, count, NULL, 0, NULL, NULL, &result, err, err_size);
}
