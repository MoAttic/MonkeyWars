/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The record of the files of each installed edition (inst_record.h). One line names the format, one the extraction that made
 * the pack, and every other one a file. */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_record.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "motech/pack_archive.h"
#include "motech/pack.h"
#include "motech/status.h"

#define RECORD_HEAD "monkeywars.pack-files/1"

enum { RECORD_LIMIT = 64 << 20, RECORD_PATH = 512 };

/** Writes a path below the user folder. False when it does not fit. */
static bool place(char out[INST_PATH], const InstGame *game, const char *user, const char *folder, const char *leaf)
{
    const int n = snprintf(out, INST_PATH, "%s/%s/%s/%s", user, folder, inst_game_id(game), leaf);
    return n > 0 && n < INST_PATH;
}

static bool record_path(char out[INST_PATH], const InstGame *game, const char *user, const char *edition_id)
{
    char leaf[96];
    const int n = snprintf(leaf, sizeof leaf, "%s.files", edition_id);
    return n > 0 && (size_t)n < sizeof leaf && place(out, game, user, "config/packs", leaf);
}

/** Whether an audit can name a file of the pack of an edition. */
static bool can_be_named(const char *edition_id, const char *file)
{
    char path[RECORD_PATH];
    const int n = snprintf(path, sizeof path, "%s.pk3/%s", edition_id, file);
    return n > 0 && (size_t)n < sizeof path && motech_pack_path_valid(path);
}

/* ---- the text of a record ---- */

/** Cuts the text of an edition into its stamp and its files. False for a text that is no record. */
static bool cut_lines(InstEdition *edition, const char **stamp)
{
    char *head = edition->text, *end = strchr(head, '\n');
    if (!end) return false;
    *end = '\0';
    char *line = end + 1;
    end = strchr(line, '\n');
    if (strcmp(head, RECORD_HEAD) != 0 || !end) return false;
    *end = '\0';
    *stamp = line;
    size_t lines = 0;
    for (const char *c = end + 1; *c; ++c) lines += *c == '\n';
    edition->files = (const char **)calloc(lines + 1u, sizeof *edition->files);
    if (!edition->files) return false;
    for (line = end + 1; (end = strchr(line, '\n')) != nullptr; line = end + 1) {
        *end = '\0';
        if (line[0]) edition->files[edition->count++] = line;
    }
    return edition->count > 0;
}

/** Reads the record of an edition. nullptr for none. */
static char *read_record(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) return nullptr;
    struct stat st;
    char *text = nullptr;
    if (fstat(fileno(file), &st) == 0 && st.st_size > 0 && st.st_size < RECORD_LIMIT) text = malloc((size_t)st.st_size + 1u);
    if (text) {
        const size_t got = fread(text, 1, (size_t)st.st_size, file);
        text[got] = '\0';
        if (strlen(text) != (size_t)st.st_size) {
            free(text);
            text = nullptr;
        }
    }
    if (fclose(file) != 0) {
        free(text);
        return nullptr;
    }
    return text;
}

/** Makes one folder below the user folder, whose parent is there. True when it is there already. */
static bool make_folder(const char *user, const char *folder)
{
    char path[INST_PATH];
    const int n = snprintf(path, sizeof path, "%s/%s", user, folder);
    if (n < 0 || n >= INST_PATH) return false;
    return mkdir(path, 0755) == 0 || errno == EEXIST;
}

/** Makes the folder of the records of a game. */
static bool make_record_folder(const InstGame *game, const char *user)
{
    char folder[RECORD_PATH];
    const int n = snprintf(folder, sizeof folder, "config/packs/%s", inst_game_id(game));
    if (n < 0 || n >= RECORD_PATH) return false;
    return make_folder(user, "config") && make_folder(user, "config/packs") && make_folder(user, folder);
}

/** Writes a text to a new file and puts that over the record. */
static bool put_record(const char *partial, const char *path, const char *text)
{
    FILE *file = fopen(partial, "wb");
    if (!file) return false;
    bool ok = fputs(text, file) >= 0;
    if (fclose(file) != 0) ok = false;
#ifdef _WIN32
    if (ok && remove(path) != 0 && errno != ENOENT) ok = false;
#endif
    if (ok && rename(partial, path) == 0) return true;
    const int why = errno;
    if (remove(partial) != 0 && errno != ENOENT) (void)fprintf(stderr, "packs: %s stays: %s\n", partial, strerror(errno));
    errno = why;
    return false;
}

/** Puts a text over the record of an edition in one step. A record that cannot be written is made at the next start. */
static void write_record(const InstGame *game, const char *user, const char *path, const char *text)
{
    char partial[INST_PATH];
    const bool named = snprintf(partial, sizeof partial, "%s.tmp.%ld", path, (long)getpid()) < INST_PATH;
    if (named && make_record_folder(game, user) && put_record(partial, path, text)) return;
    (void)fprintf(stderr, "packs: the files of %s are not recorded: %s\n", path, strerror(errno));
}

/* ---- the files of a pack with no record ---- */

/** A record that is written. */
typedef struct {
    char *text;
    size_t size, room;
} Text;

/** Appends a line. False without memory. */
static bool add_line(Text *out, const char *line)
{
    const size_t length = strlen(line);
    if (out->room - out->size < length + 2u) {
        const size_t room = 2u * (out->room + length + 2u);
        char *grown = realloc(out->text, room);
        if (!grown) return false;
        out->text = grown;
        out->room = room;
    }
    memcpy(out->text + out->size, line, length);
    out->text[out->size + length] = '\n';
    out->size += length + 1u;
    out->text[out->size] = '\0';
    return true;
}

/** Adds the files that the game asks of a pack and that the pack lacks. */
static bool add_lacking(Text *out, const MoTechArchive *pk3, bool indexed, bool media, size_t *lacking)
{
    size_t count = 0;
    const char *const *required = inst_assets_required(&count);
    bool ok = true;
    for (size_t i = 0; ok && media && i < count; ++i) {
        if (motech_archive_holds(pk3, required[i])) continue;
        ok = add_line(out, required[i]);
        ++*lacking;
    }
    if (!indexed && !motech_archive_holds(pk3, INST_PACK_FILE)) {
        ok = ok && add_line(out, INST_PACK_FILE);
        ++*lacking;
    }
    return ok;
}

/** Writes the record of a pack as it stands, with the files it lacks. nullptr without memory. */
static char *compose(const MoTechArchive *pk3, const char *edition_id, const InstPackIndex *index, bool indexed, size_t *lacking)
{
    Text out = {0};
    bool ok = add_line(&out, RECORD_HEAD) && add_line(&out, indexed ? index->stamp : "");
    ok = ok && add_lacking(&out, pk3, indexed, indexed && index->media, lacking);
    for (size_t i = 0; ok && i < motech_archive_count(pk3); ++i) {
        const char *name = motech_archive_name(pk3, i);
        if (can_be_named(edition_id, name)) ok = add_line(&out, name);
    }
    if (ok) return out.text;
    free(out.text);
    return nullptr;
}

/* ---- an edition ---- */

void inst_edition_close(InstEdition *edition)
{
    motech_archive_close(edition->pk3);
    free((void *)edition->files);
    free(edition->text);
    *edition = (InstEdition){0};
}

/** Takes the record of an edition when it is of the extraction that made the pack. A pack that lost its index, or the whole
 * pack, has no stamp to compare. */
static bool take_record(InstEdition *edition, const char *path, const char *stamp)
{
    const char *recorded = "";
    edition->text = read_record(path);
    const bool cut = edition->text && cut_lines(edition, &recorded);
    const bool same = !stamp || strcmp(stamp, recorded) == 0;
    if (cut && same) return true;
    free((void *)edition->files);
    free(edition->text);
    *edition = (InstEdition){.pk3 = edition->pk3};
    return false;
}

/** Lists the files of a pack that has no record of its own, and records a pack that lacks none. */
static int take_pack_as_it_is(const InstGame *game, const char *user, const char *edition_id, const char *path,
                              const InstPackIndex *index, bool indexed, InstEdition *edition)
{
    size_t lacking = 0;
    const char *stamp = nullptr;
    edition->text = compose(edition->pk3, edition_id, index, indexed, &lacking);
    if (!edition->text) return MOTECH_ERR_NOMEM;
    if (!lacking) write_record(game, user, path, edition->text);
    return cut_lines(edition, &stamp) ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

int inst_edition_open(const InstGame *game, const char *user, const char *edition_id, InstEdition *out)
{
    char pack[INST_PATH], record[INST_PATH], leaf[96];
    struct stat st;
    *out = (InstEdition){0};
    const int n = snprintf(leaf, sizeof leaf, "%s.pk3", edition_id);
    if (n < 0 || (size_t)n >= sizeof leaf || !place(pack, game, user, "games", leaf)) return MOTECH_ERR_INVALID;
    if (!record_path(record, game, user, edition_id)) return MOTECH_ERR_INVALID;
    if (stat(pack, &st) != 0 || !S_ISREG(st.st_mode)) return take_record(out, record, nullptr) ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
    const int opened = motech_archive_open_file(pack, true, &out->pk3);
    if (opened != MOTECH_OK) {
        (void)fprintf(stderr, "packs: %s cannot be read: %s\n", pack, motech_status_name(opened));
        return MOTECH_ERR_FORMAT;
    }
    InstPackIndex index;
    const InstAssetsStatus found = inst_assets_pack_index(game, out->pk3, &index);
    const bool indexed = found == INST_ASSETS_OK || found == INST_ASSETS_OLDER;
    if (!indexed && found != INST_ASSETS_MISSING) {
        (void)fprintf(stderr, "packs: the index of %s cannot be read\n", pack);
        inst_edition_close(out);
        return MOTECH_ERR_FORMAT;
    }
    if (take_record(out, record, indexed ? index.stamp : nullptr)) return MOTECH_OK;
    const int status = take_pack_as_it_is(game, user, edition_id, record, &index, indexed, out);
    if (status != MOTECH_OK) inst_edition_close(out);
    return status;
}

bool inst_edition_whole(const InstGame *game, const char *user, const char *edition_id)
{
    InstEdition edition;
    if (inst_edition_open(game, user, edition_id, &edition) != MOTECH_OK) return false;
    bool whole = edition.pk3 != nullptr;
    for (size_t i = 0; whole && i < edition.count; ++i) whole = motech_archive_holds(edition.pk3, edition.files[i]);
    inst_edition_close(&edition);
    return whole;
}

void inst_edition_renew(const InstGame *game, const char *user, const char *edition_id)
{
    char record[INST_PATH];
    if (!record_path(record, game, user, edition_id)) return;
    if (remove(record) != 0 && errno != ENOENT) (void)fprintf(stderr, "packs: %s stays: %s\n", record, strerror(errno));
    if (!inst_edition_whole(game, user, edition_id))
        (void)fprintf(stderr, "packs: the new pack of %s lacks a file\n", edition_id);
}

const InstDump *inst_edition_recorded(const InstGame *game, const char *user)
{
    char record[INST_PATH];
    for (size_t i = 0; i < game->dump_count; ++i)
        if (record_path(record, game, user, game->dumps[i].id) && access(record, F_OK) == 0) return &game->dumps[i];
    return nullptr;
}
