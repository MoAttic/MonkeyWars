/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The additive packs: <user>/packs/<pack>/<pack>.rompack or <pack>.modpak, a stored ZIP that adds arenas,
 * characters and files beside the game. A pack whose archive, paths or documents are wrong is refused as a whole, with
 * its name, the file and the reason on stderr. One entry that does not fit is hidden alone, with its reason there too.
 */
#ifndef PACK_ADDITIVE_H
#define PACK_ADDITIVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "assets/pack_weapon.h"
#include "motech/pack.h"
#include "motech/pack_archive.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The folder of the additive packs in the user folder. No other folder is searched for them. */
#define PACK_ADDITIVE_DIR "packs"

/* Pack arenas take level numbers from PACK_LEVEL_FIRST on, without gaps, so the first number with no arena ends them.
 * PACK_LEVEL_LAST is the last one the world data can hold: it writes a level number in 16 signed bits. */
enum { PACK_LEVEL_FIRST = 64, PACK_LEVEL_LAST = INT16_MAX, PACK_ID_BYTES = 65, PACK_NAME_BYTES = 136, PACK_DIR_BYTES = 144 };

/** The modes an arena entry may list. The first four are numbered as the match types of the game. */
typedef enum Pack_Mode : uint32_t {
    PACK_MODE_FLAG,   /* "flag", Capture the Flag */
    PACK_MODE_TAG,    /* "tag", Frag Tag */
    PACK_MODE_FRAG,   /* "frag", Blood Lust */
    PACK_MODE_TEAM,   /* "team", Team Blood Lust */
    PACK_MODE_MONKEY, /* "monkey", Ape Tag */
    PACK_MODE_BOSS,   /* "boss", the arena of a story boss */
    PACK_MODE_COUNT
} Pack_Mode;

/** The modes the game starts on a pack arena, as bits. A pack cannot place the pads that free the monkey of Frag Tag, and the game
 * has no Ape Tag and no boss match to choose. */
constexpr uint32_t PACK_MODES_OFFERED = 1u << PACK_MODE_FLAG | 1u << PACK_MODE_FRAG | 1u << PACK_MODE_TEAM;

/** One arena of a pack. */
typedef struct Pack_Arena {
    uint32_t level;                 /* PACK_LEVEL_FIRST to PACK_LEVEL_LAST */
    char pack[PACK_ID_BYTES], id[PACK_ID_BYTES];
    char name[PACK_NAME_BYTES];     /* "<pack>:<id>" */
    char title[40];
    char directory[PACK_DIR_BYTES]; /* "levels/<pack>/<id>" */
    char portrait[160];             /* empty when the pack brings none */
    uint32_t modes;                 /* the modes it lists, bit 1 << Pack_Mode each */
    uint16_t order;                 /* the place in the menu */
    bool hidden;                    /* it failed or its pack is off. No menu offers it, and it keeps its number */
    bool failed;                    /* it did not load */
} Pack_Arena;

/**
 * Tells whether a menu may offer a mode on an arena.
 * @param arena The arena.
 * @param mode The mode.
 * @return true for a mode that the arena lists and the game can start on it.
 */
static inline bool Pack_ArenaPlays(const Pack_Arena *arena, Pack_Mode mode)
{
    return (arena->modes & PACK_MODES_OFFERED & 1u << mode) != 0;
}

/** One music track that an arena brings. A match on the arena plays one of its tracks, picked at random, in a loop. */
typedef struct Pack_Track {
    char arena[PACK_ID_BYTES]; /* the id of the arena */
    char path[160];            /* the MIDI file, played on the instruments of data/<pack>/music.bin */
    float gain;                /* 0 to 1 */
    uint32_t fade_ms;          /* how long the song fades out when another one follows */
} Pack_Track;

/** How the bay of character select shows a character, beside its own crop. */
typedef struct Pack_Preview {
    float yaw;       /* degrees, more turns the face to the right of the picture */
    float zoom;      /* 1 for its own crop, more comes closer. The top of the character stays where it is */
    float right, up; /* a move in shares of the width and the height of the bay */
} Pack_Preview;

/** One character of a pack, with the pack paths of its model and of each file that it may leave out, which is empty then. */
typedef struct Pack_Character {
    Pack_Preview preview;
    uint16_t order;             /* the place in the menu */
    bool hidden;                /* as for an arena */
    bool failed;
    bool boss;                  /* a body for bosses alone, which no menu offers and no draw picks */
    char title[40], pack[PACK_ID_BYTES], id[PACK_ID_BYTES];
    char name[PACK_NAME_BYTES]; /* "<pack>:<id>" */
    char model[160], portrait[160];
    char preview_model[160]; /* what a bay shows in place of model, on the same rig */
    char preview_clips[160]; /* the clips document whose portrait the bay plays, only beside a preview_model */
} Pack_Character;

/** Tells whether the menus and the draws offer a character. */
static inline bool Pack_CharacterOffered(const Pack_Character *character)
{
    return !character->hidden && !character->boss;
}

/** One weapon of a pack, with all that its document says (monkeywars.weapon/1). */
typedef struct Pack_Weapon {
    Pack_WeaponSpec spec; /* first: it has the widest alignment, so an array of weapons has no hole */
    char pack[PACK_ID_BYTES], id[PACK_ID_BYTES], title[40];
    char name[PACK_NAME_BYTES]; /* "<pack>:<id>" */
    uint16_t order;      /* the place in the menu */
    bool hidden, failed; /* as for an arena */
} Pack_Weapon;

/** The lists of a pack that an unlock step may name. */
typedef enum Pack_List { PACK_LIST_CHARACTERS, PACK_LIST_ARENAS, PACK_LIST_WEAPONS, PACK_LIST_COUNT } Pack_List;

/** What a step counts, in matches with a fighter, an arena or a weapon of its pack. */
typedef enum Pack_Need { PACK_NEED_WINS, PACK_NEED_FRAGS, PACK_NEED_MATCHES } Pack_Need;

/** One entry that a step opens. */
typedef struct Pack_Opened {
    Pack_List list;
    char id[PACK_ID_BYTES];
} Pack_Opened;

/** One unlock step of a pack. */
typedef struct Pack_Unlock {
    char id[PACK_ID_BYTES], after[PACK_ID_BYTES]; /* after is empty when the step follows none */
    char title[72];
    Pack_Need of;
    uint32_t count;
    Pack_Opened *opens;
    size_t open_count;
} Pack_Unlock;

/** One entry that was left out of its list before the pack was accepted. */
typedef struct Pack_Hidden {
    Pack_List list;
    char id[PACK_ID_BYTES]; /* empty when the entry has no readable id */
} Pack_Hidden;

/** One accepted pack. */
typedef struct Pack_Additive {
    char id[PACK_ID_BYTES], title[72];
    bool rompack; /* made from a cartridge of the player, so no server may send it. false for a modpak */
    bool off;     /* the player turned the pack off, so all its entries are hidden. They keep their numbers */
    bool earned_only[PACK_LIST_COUNT]; /* the pack allows no Unlock All for the list: only its steps open the entries */
    const Pack_Arena *arenas;
    size_t arena_count;
    const Pack_Track *tracks; /* of all arenas, those of one arena in the order of pack.json */
    size_t track_count;
    const Pack_Character *characters; /* each list stands in the order of its menu */
    size_t character_count;
    const Pack_Weapon *weapons;
    size_t weapon_count;
    const Pack_AmmoPool *pools; /* those the weapons may name */
    size_t pool_count;
    const Pack_Unlock *unlocks; /* none for a pack that is open as a whole */
    size_t unlock_count;
    const Pack_Hidden *hidden; /* what pack.json names and the lists lack */
    size_t hidden_count;
} Pack_Additive;

/* A second look at a pack before it is mounted. It hides an entry that does not fit with Pack_EntryHide. False with a reason
 * in why refuses the whole pack. */
typedef bool (*Pack_AdditiveCheckFn)(void *user, const MoTechVfs *vfs, const Pack_Additive *pack, char *why, size_t capacity);

/**
 * Sets the second look, nullptr for none.
 * @param check Called once for each pack that passed the catalog. Its vfs holds that pack alone.
 * @param user Handed to check.
 */
void Pack_AdditiveSetCheck(Pack_AdditiveCheckFn check, void *user); /* before Pack_MountGame */

/**
 * Answers whether a pack is on.
 * @param user The user of Pack_AdditiveSetSwitch.
 * @param id The id of the pack.
 * @param held The pack as it stands, nullptr for one that is read now.
 * @return true for a pack that is on.
 */
typedef bool (*Pack_AdditiveSwitchFn)(void *user, const char *id, const Pack_Additive *held);

/**
 * Sets who says which packs are on, nullptr for all of them.
 * @param on Asked for each pack at every Pack_AdditiveOpen.
 * @param user Handed to on.
 */
void Pack_AdditiveSetSwitch(Pack_AdditiveSwitchFn on, void *user); /* before Pack_MountGame */

/**
 * Hides one entry and writes the reason to stderr. During the second look the entry leaves its list. In an accepted pack it
 * keeps its place and its number and is marked, so that no menu offers it. An entry hidden already is left as it is.
 * @param pack The id of the pack.
 * @param list The list the entry stands in.
 * @param id Its id.
 * @param why The reason.
 */
void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why);

/**
 * Counts the accepted packs. While a check runs these are the packs taken before the one it looks at.
 * @return The count.
 */
size_t Pack_AdditiveCount(void);

/**
 * Gives an accepted pack. The packs of the start stand in order of id, and those a later open took follow them.
 * @param index Below Pack_AdditiveCount.
 * @return The pack, nullptr past the end.
 */
const Pack_Additive *Pack_AdditiveAt(size_t index);

/**
 * Finds the arena of a level number.
 * @param level The level number.
 * @return The arena, nullptr for a number that no pack arena has.
 */
const Pack_Arena *Pack_ArenaByLevel(uint32_t level); /* null for a cartridge level */

/**
 * Finds the level number of an arena name. A hidden arena is none, though its number stays with it.
 * @param name "<pack>:<id>".
 * @return The level number, -1 for none.
 */
int Pack_ArenaFind(const char *name); /* the level of "<pack>:<id>", -1 for none */

/**
 * Names the arena of a level number.
 * @param level The level number.
 * @return "<pack>:<id>", nullptr for none.
 */
const char *Pack_ArenaName(int level); /* null for none */

/* ---- the mount side, for pack_plugin.c ---- */

/**
 * Reads a file of an archive under the rules of MoTechFs, without its checksum.
 * @return As motech_archive_read_unchecked, but MOTECH_ERR_FORMAT for a file above max.
 */
int Pack_ArchiveRead(const MoTechArchive *archive, const char *path, size_t max, void **data, size_t *size);

/**
 * Tells whether a folder holds an additive pack.
 * @param directory The folder.
 * @param id Its name.
 * @return true when it holds <id>.rompack or <id>.modpak.
 */
bool Pack_AdditiveFolder(const char *directory, const char *id);

/**
 * Turns the held packs on and off as the switch says, then reads the additive packs below <user>/packs that are not held
 * yet, in order of id, and puts them after those held. A held pack is not read again, so its pointers, level numbers and
 * place stay, also while it is off. A bad pack is reported on stderr and left out. A pack whose ammunition pools say
 * something else than those of a pack that is on stays off.
 * @param user_dir The user directory.
 * @param editions The game edition archives, whose paths no pack may hold.
 * @param edition_count Their count.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_IO or MOTECH_ERR_NOMEM. A failure takes none of the new packs.
 */
int Pack_AdditiveOpen(const char *user_dir, const MoTechArchive *const *editions, size_t edition_count);

/**
 * Tells why the last open left out the folder of a pack.
 * @param id The name of the folder.
 * @return The reason as stderr has it, nullptr for a folder that it did not refuse. It stands until the next open or close.
 */
const char *Pack_AdditiveRefusal(const char *id);

/**
 * Gives the archive of an accepted pack.
 * @param index Below Pack_AdditiveCount.
 * @return The archive, owned by the packs, nullptr past the end.
 */
MoTechArchive *Pack_AdditiveArchive(size_t index);

/**
 * Drops the packs past the first ones, which undoes an open whose mount failed.
 * @param keep The number of packs that stay.
 */
void Pack_AdditiveDrop(size_t keep);

/**
 * Drops every pack. The check and the switch stay set.
 */
void Pack_AdditiveClose(void);

#ifdef __cplusplus
}
#endif

#endif
