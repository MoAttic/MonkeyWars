/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The map of a Trials run: rooms on a grid, the links between them and the provider that gives them page by page.
 *
 * Two providers exist. The authored one reads data/<pack>/trials/<id>.json (TRIALS_GRAPH_SCHEMA), the endless one makes
 * pages from a seed. The map, the match start and the run read TrialsPage alone and never ask which provider made it.
 *
 * Rules of every page. TrialsPage_Check refuses a page that breaks one, so both providers pass through it:
 *   1. A room stands on a cell of its own: 7 columns, 6 floors to a page, floor 0 of the page at the bottom.
 *   2. A link never goes down. It goes one room to the side, one floor up and at most two columns across, or two floors up and
 *      at most one column across. A link into a story boss, or onto the next page, may reach any column of the next floor.
 *   3. Every room is reached from the start of the graph.
 *   4. A room that opens nothing is a bonus, a challenge, a boss of either rank or a finish. A plain match never is a dead end.
 *   5. A page holds at most TRIALS_PAGE_ROOMS rooms and TRIALS_PAGE_LINKS links.
 *   6. A bot is no boss. A boss room plays in the arena of its boss (trials_boss.h). A champion has none and plays in any arena
 *      that is not the one of a story boss.
 *   7. A pack arena plays Bloodlust alone, as pack.json offers it, but for a room with a boss.
 *   8. A page turn lands on a page that still leads to a finish. The endless graph has no finish and always has a gate.
 *   9. step names an unlock step in the pack.json of the pack that holds the graph. pack.json alone says what is locked, and
 *      Pack_EntryOpen alone answers whether an entry is open. The endless graph names no step.
 */
#ifndef TRIALS_GRAPH_H
#define TRIALS_GRAPH_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_additive.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The schema member of a map that a pack authors, the one place that spells it for the game. */
#define TRIALS_GRAPH_SCHEMA "monkeywars.trials/1"

/** The grid of a page and the most a page holds. */
enum {
    TRIALS_COLUMNS = 7,
    TRIALS_FLOORS = 6,
    TRIALS_CELLS = TRIALS_COLUMNS * TRIALS_FLOORS,
    TRIALS_PAGE_ROOMS = TRIALS_CELLS,
    TRIALS_PAGE_LINKS = 60,
    TRIALS_ROOM_OPENS = 7,
    TRIALS_ROOM_BOTS = 6,
    TRIALS_GRAPH_ROOMS = 256,
    TRIALS_GRAPH_PAGES = 8,
    TRIALS_ID_BYTES = 33,
    TRIALS_TITLE_BYTES = 25,
    TRIALS_KEY_BYTES = 136, /* of a map, "<pack>:<graph>", and of a fighter */
    TRIALS_NO_ROOM = -1
};

/**
 * The number of a room, equal in every run of its graph: the page times 64 plus the cell, which is the floor on the page
 * times TRIALS_COLUMNS plus the column.
 */
typedef int32_t TrialsRoomId;
enum { TRIALS_PAGE_STRIDE = 64 };

/** The two boss kinds come last. A story boss and a mini-boss both end the match when they are down. */
typedef enum TrialsKind { TRIALS_MATCH, TRIALS_BONUS, TRIALS_CHALLENGE, TRIALS_BOSS, TRIALS_MINI_BOSS } TrialsKind;
/** What a room plays. The values are those of g_currentResultMode.kind. No room plays 0, the flags of the cartridge. */
typedef enum TrialsMode { TRIALS_NO_MODE = 0, TRIALS_FRAG_TAG = 1, TRIALS_BLOODLUST = 2, TRIALS_TEAM = 3 } TrialsMode;
typedef enum TrialsReward { TRIALS_REWARD_NONE, TRIALS_REWARD_WEAPON, TRIALS_REWARD_LIFELINE, TRIALS_REWARD_LIFE } TrialsReward;
/** The values are the costume tiers a joining bot takes. */
typedef enum TrialsTier { TRIALS_EASY, TRIALS_MEDIUM, TRIALS_HARD } TrialsTier;

typedef struct TrialsBot {
    int16_t character; /* 0 to 10, 17, 18, or a pack character of Pack_CastFind */
    uint8_t tier;      /* TrialsTier */
} TrialsBot;

/** One room, whole: the map, the launcher and the reward pages need nothing else. */
typedef struct TrialsRoom {
    TrialsRoomId id;
    TrialsKind kind;
    int level;        /* 0 to 35, or a level of Pack_ArenaFind */
    TrialsMode mode;  /* TRIALS_TEAM in a boss room */
    char boss[PACK_NAME_BYTES]; /* the name of the boss (trials_boss.h), empty for none */
    uint8_t tier;     /* the TrialsTier of the boss, 0 in any other room */
    TrialsReward reward;
    uint8_t goal;     /* frags or tags to win, 0 in a boss room, which ends when its bosses are down */
    uint8_t minutes;
    uint8_t respawns; /* the falls that lose a boss match, 0 for a match that never ends by falling */
    uint8_t bots, opens;
    bool finish;
    TrialsBot bot[TRIALS_ROOM_BOTS];
    TrialsRoomId open[TRIALS_ROOM_OPENS]; /* the rooms a win opens */
    char theme[PACK_ID_BYTES]; /* the id of the pack the floor is themed after, empty for the cartridge. Its boss may be another's */
    char step[PACK_ID_BYTES]; /* the unlock step of the pack that a win finishes, empty for none */
} TrialsRoom;

typedef struct TrialsPage {
    int number; /* 0 for floors 1 to 6 */
    int rooms;
    TrialsRoom room[TRIALS_PAGE_ROOMS]; /* by rising id */
    int starts;
    TrialsRoomId start[TRIALS_COLUMNS]; /* page 0: the rooms open at the start of the run. Any other page holds none */
} TrialsPage;

/** How often each cell of a page was rerolled. */
typedef struct TrialsRerolls { uint8_t count[TRIALS_CELLS]; } TrialsRerolls;

/**
 * Where a map comes from.
 * @behavior page writes the whole page and answers MOTECH_OK, MOTECH_ERR_NOT_FOUND past the last page or another
 * MoTechStatus. It gives equal pages for equal arguments, in any order, on every platform.
 * @invariant key is TRIALS_ENDLESS_KEY or "<pack>:<graph>". It names the run in the save and the score boards.
 */
typedef struct TrialsProvider {
    const char *key, *title;
    int lives;       /* the lives a run starts with */
    bool rerolls;    /* the map reroll lifeline works here */
    bool endless;
    int (*page)(void *self, uint64_t seed, int number, const TrialsRerolls *rerolls, TrialsPage *out);
    void *self;
} TrialsProvider;

static inline int TrialsRoom_Page(TrialsRoomId id) { return id / TRIALS_PAGE_STRIDE; }
static inline int TrialsRoom_Cell(TrialsRoomId id) { return id % TRIALS_PAGE_STRIDE; }
static inline int TrialsRoom_Column(TrialsRoomId id) { return TrialsRoom_Cell(id) % TRIALS_COLUMNS; }
static inline bool TrialsKind_HasBoss(TrialsKind kind) { return kind >= TRIALS_BOSS; }
/** The floor the player reads, 1 at the bottom of the graph. */
static inline int TrialsRoom_Floor(TrialsRoomId id) {
    return TrialsRoom_Page(id) * TRIALS_FLOORS + TrialsRoom_Cell(id) / TRIALS_COLUMNS + 1;
}

/** The levels of the cartridge with the pads that free the monkey, which a room of Frag Tag needs. */
enum { TRIALS_TAG_LEVELS = 6 };
extern const uint8_t g_trials_tag_levels[TRIALS_TAG_LEVELS];

/**
 * Finds a room of a page.
 * @return The room, or nullptr when the page does not hold it.
 */
const TrialsRoom *TrialsPage_Room(const TrialsPage *page, TrialsRoomId id);

/**
 * Checks the rules a page can show by itself: 1, 2, 4, 5, 6 and 7.
 * @param why Receives the room and the reason of a refusal.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
int TrialsPage_Check(const TrialsPage *page, char *why, size_t capacity);

typedef enum TrialsStep { TRIALS_STEP_RIGHT, TRIALS_STEP_LEFT, TRIALS_STEP_UP, TRIALS_STEP_DOWN } TrialsStep;

/**
 * Moves the cursor between the rooms of a page that may take it. It goes to the nearest one in that direction, first on the
 * same column or floor, then by distance, then to the lower id, so a step never jumps at random.
 * @param open One bit for each cell that takes the cursor.
 * @return The room, or TRIALS_NO_ROOM when none lies that way.
 */
TrialsRoomId TrialsPage_Step(const TrialsPage *page, uint64_t open, TrialsRoomId from, TrialsStep step);

/* ---- the endless provider, trials_endless.c ---- */

/** The key of The Netherscape. A key of a pack map always has a colon. */
#define TRIALS_ENDLESS_KEY "netherscape"

/** The version of the generator. A change of any drawn value raises it, and a saved run of another version ends. */
enum { TRIALS_GENERATOR = 1 };

/**
 * The Netherscape, the endless climb. docs/TrialsGenerator.md states every draw and code/trials/tests/endless_vectors.json holds
 * nine of its pages with no pack installed. Every gate of a page opens every door of the next one, so its links name rooms of that
 * page.
 * @return The provider, which lives as long as the program.
 */
const TrialsProvider *Trials_Endless(void);

/* ---- the authored provider, trials_authored.c ---- */

/**
 * Reads every graph of the additive packs, after Pack_AdditiveOpen. A graph that breaks a rule is left out with its pack, its
 * file and the reason on stderr. The rest of its pack still loads.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS when they are read already or MOTECH_ERR_NOMEM.
 */
int Trials_AuthoredOpen(void);
void Trials_AuthoredClose(void);
size_t Trials_AuthoredCount(void);
/** @return The graph, by pack id and then by graph id, or nullptr past the end. */
const TrialsProvider *Trials_AuthoredAt(size_t index);
/** @return The graph of a key, or nullptr for a pack or a graph that is gone. */
const TrialsProvider *Trials_AuthoredFind(const char *key);

/**
 * Reads one graph. For the loader and its test.
 * @param pack The pack that holds the file, for rule 9 and the key. Its archive is not read.
 * @param stem The file name without .json, which the id must equal.
 * @param out Receives the graph, which Trials_GraphFree frees.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT with the reason in why, or MOTECH_ERR_NOMEM.
 */
int Trials_GraphRead(const Pack_Additive *pack, const char *stem, const char *text, size_t length, TrialsProvider **out, char *why,
                     size_t capacity);
void Trials_GraphFree(TrialsProvider *graph);

#ifdef __cplusplus
}
#endif

#endif
