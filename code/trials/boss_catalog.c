/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The list of the pack bosses, sorted by name. */
#include "trials/boss_catalog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_cast.h"
#include "assets/pack_pk3.h"
#include "motech/status.h"
#include "qcommon/com_format.h"

static BossSpec **s_bosses;
static size_t s_count;

/** What the walk of one pack needs. */
typedef struct Walk {
    MoTechVfs *vfs;
    const char *pack;
} Walk;

/**
 * Says why a boss is left out.
 * @param pack The id of the pack.
 * @param file The file.
 * @param why The reason.
 */
static void leave_out(const char *pack, const char *file, const char *why) {
    (void)fprintf(stderr, "pack: %s leaves out the boss %s: %s\n", pack, file, why);
}

/**
 * Names what a boss needs and no pack holds, or null.
 * @param spec The boss.
 * @return What is missing, or null.
 */
static const char *lacks(const BossSpec *spec) {
    const Pack_Character *body = Pack_CastByNumber(Pack_CastFind(spec->body));
    if (!body || body->hidden)
        return "no pack holds its body";
    const int level = Pack_ArenaFind(spec->arena);
    const Pack_Arena *arena = level < 0 ? nullptr : Pack_ArenaByLevel((uint32_t)level);
    return arena && !arena->hidden ? nullptr : "no pack holds its arena";
}

/**
 * Takes one file of a bosses folder.
 * @param user The Walk.
 * @param file The name of the file.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int take_file(void *user, const char *file) {
    static const char suffix[] = ".json";
    const Walk *walk = user;
    const size_t length = strlen(file), tail = sizeof suffix - 1;
    char name[PACK_NAME_BYTES], why[384] = "";
    if (length <= tail || strcmp(file + length - tail, suffix) != 0 ||
        !Com_Format(name, sizeof name, "%s:%.*s", walk->pack, (int)(length - tail), file)) {
        leave_out(walk->pack, file, "its name is not <id>.json");
        return MOTECH_OK;
    }
    BossSpec *spec = nullptr;
    const int status = BossSpec_Load(walk->vfs, name, &spec, why, sizeof why);
    if (status == MOTECH_ERR_NOMEM)
        return status;
    const char *missing = status == MOTECH_OK ? lacks(spec) : why;
    if (missing) {
        leave_out(walk->pack, file, missing);
        BossSpec_Free(spec);
        return MOTECH_OK;
    }
    BossSpec **grown = (BossSpec **)realloc((void *)s_bosses, (s_count + 1) * sizeof *grown);
    if (!grown) {
        BossSpec_Free(spec);
        return MOTECH_ERR_NOMEM;
    }
    s_bosses = grown;
    s_bosses[s_count++] = spec;
    return MOTECH_OK;
}

/**
 * Orders two bosses by their names.
 * @param a One boss.
 * @param b The other.
 * @return The order, as strcmp gives it.
 */
static int by_name(const void *a, const void *b) {
    return strcmp((*(BossSpec *const *)a)->name, (*(BossSpec *const *)b)->name);
}

/**
 * Reads the bosses of all packs.
 * @param vfs The mounted VFS.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
int BossCatalog_Open(MoTechVfs *vfs) {
    BossCatalog_Close();
    for (size_t i = 0; i < Pack_AdditiveCount(); ++i) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        Walk walk = {.vfs = vfs, .pack = pack->id};
        char folder[PACK_ID_BYTES + 16];
        Com_Text(folder, sizeof folder, "data/%s/bosses", pack->id);
        const int status = Pack_Pk3ListDir(Pack_AdditiveArchive(i), folder, take_file, &walk);
        if (status != MOTECH_OK) {
            BossCatalog_Close();
            return status;
        }
    }
    if (s_count > 1)
        qsort((void *)s_bosses, s_count, sizeof *s_bosses, by_name);
    return MOTECH_OK;
}

/**
 * Drops every boss.
 */
void BossCatalog_Close(void) {
    for (size_t i = 0; i < s_count; ++i)
        BossSpec_Free(s_bosses[i]);
    free((void *)s_bosses);
    s_bosses = nullptr;
    s_count = 0;
}

/**
 * Gives a boss by its place.
 * @param place Its place in the order of the names.
 * @return The boss, or null past the last one.
 */
const BossSpec *BossCatalog_At(size_t place) {
    return place < s_count ? s_bosses[place] : nullptr;
}

/**
 * Finds a boss by its name.
 * @param name The name, "<pack>:<boss>".
 * @return The boss, or null.
 */
const BossSpec *BossCatalog_Find(const char *name) {
    for (size_t i = 0; name && i < s_count; ++i)
        if (strcmp(s_bosses[i]->name, name) == 0)
            return s_bosses[i];
    return nullptr;
}

/**
 * Gives the level of the arena of a boss.
 * @param name The name, "<pack>:<boss>".
 * @return The level, or -1.
 */
int BossCatalog_Level(const char *name) {
    const BossSpec *spec = BossCatalog_Find(name);
    return spec ? Pack_ArenaFind(spec->arena) : -1;
}

/**
 * Tells whether a boss is a mini-boss.
 * @param name The name, "<pack>:<boss>".
 * @return True for a mini-boss.
 */
bool BossCatalog_IsMini(const char *name) {
    const BossSpec *spec = BossCatalog_Find(name);
    return spec && spec->rank == BOSS_MINI;
}

/**
 * Gives the character number of the body of a boss.
 * @param name The name, "<pack>:<boss>".
 * @return The number, or -1.
 */
int BossCatalog_Body(const char *name) {
    const BossSpec *spec = BossCatalog_Find(name);
    return spec ? Pack_CastFind(spec->body) : -1;
}
