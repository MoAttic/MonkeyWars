/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The deterministic match seed: one descriptor that names a match completely (arena, mode, player count, bots,
 * difficulty, characters and weapon loadout), the parser and validator for it, and its one line text form. The
 * scenario runner and the console commands map, mode, players, bots, weapons and demo all seed a match through it.
 * Plain data and lookups with no game dependency, so a unit test reads it without the game. */
#ifndef COM_MATCHSPEC_H
#define COM_MATCHSPEC_H
#include <stdbool.h>
#include <stddef.h>

#include "motech/console.h"
#include "qcommon/com_seat.h"

enum {
    COM_MATCH_SEATS = COM_SEAT_MAX, /* fighters of a match, and the length of characters and weapons */
    COM_MATCH_HUMANS = 4,
    COM_MATCH_VIEWS = COM_SEAT_MAX, /* the most views, one for each fighter */
    COM_MATCH_VIEWS_UNASKED = 4,    /* a match that names no view count shows at most this many bots */
    COM_MATCH_FILL = 4    /* the players command fills up to this many fighters */
};

/* Where arena names outside the cartridge come from: the level of a "<pack>:<arena>" name, -1 for none, and the name of
 * a level, NULL for none. Null clears one. */
void Com_MatchArenasSet(int (*find)(const char *name), const char *(*name)(int level));
/* Where character names outside the cartridge come from, the twin of Com_MatchArenasSet. Null clears one. */
void Com_MatchCharactersSet(int (*find)(const char *name), const char *(*name)(int number));

enum {
    COM_MATCH_LEVELS = 36,     /* cartridge arena ids 0 to 35 */
    COM_MATCH_CHARACTERS = 19, /* character ids 0 to 18; -1 asks the cartridge's random pick */
    COM_MATCH_WEAPONS = 22,    /* weapon ids 0 to 21; -1 keeps the cartridge's own loadout */
    COM_MATCH_BOTS_MIN = 2,    /* the bots of a demo with no human seat: 2 to COM_MATCH_BOTS_MAX */
    COM_MATCH_BOTS_MAX = COM_MATCH_SEATS,
    COM_MATCH_CAMERAS_MIN = 1, /* a demo renders at least one camera, at most one per bot */
    COM_MATCH_DEMO_ARGS = 4,   /* demo [players [cameras [arena [mode]]]] */
    COM_MATCH_MODE_FRAG_TAG = 1,
    COM_MATCH_MODE_INDIVIDUAL = 2, /* Blood Lust */
    COM_MATCH_MODE_GOLDEN_ARROW = 4, /* the modes of code/modes, whose test holds these numbers to its registry */
    COM_MATCH_MODE_LAST_STAND = 5,
    COM_MATCH_MODE_COLOR_TAG = 6,
    COM_MATCH_MODE_ARSENAL_OF_WAR = 7,
    COM_MATCH_SKILL_MAX = 4,       /* difficulty 0 easiest to 4 hardest */
    COM_MATCH_DEMO_LEVELS = 4,
    COM_MATCH_DEMO_CHARACTERS = 4,
    COM_MATCH_DEMOS = 12, /* 3 bot counts with each of the 4 demo levels, in the cartridge's demo order */
    COM_MATCH_MINUTES_MAX = 120,
    COM_MATCH_LIMIT_MAX = 999,
    COM_MATCH_NAME_BYTES = 136, /* one seat list entry with its end, "<pack>:<character>" included */
    /* Room for the text form of any spec: the arena, every character and every weapon by name, and the other numbers
     * with their keys. */
    COM_MATCH_TEXT_BYTES = 256 + (2 * COM_MATCH_SEATS + 1) * COM_MATCH_NAME_BYTES
};

typedef struct {
    int map;        /* cartridge arena id 0..35, or a level the arena source names */
    int mode;       /* COM_MATCH_MODE_FRAG_TAG, COM_MATCH_MODE_INDIVIDUAL or a mode of code/modes */
    int players;    /* human seats: 0 is the bots only demo, 1 to 4 a Quickmatch match */
    int bots;       /* demo: 2 to COM_MATCH_SEATS. Quickmatch: 0 to COM_MATCH_SEATS minus players */
    int difficulty; /* bot rank 0..4 */
    int minutes;    /* time limit, 0 for none */
    int frag_limit, tag_limit; /* 0 for none */
    int viewports;  /* the view count, 1 to COM_MATCH_VIEWS. A demo follows its first bots, and a Quickmatch match gives the views past
                       the humans to its first bots. 0 is unset and means one per bot in a demo (Com_MatchCameras) */
    int characters[COM_MATCH_SEATS]; /* one per seat, humans first: 0..18, a number the character source names, or -1
                                        for the random pick */
    int weapons[COM_MATCH_SEATS];    /* one per seat; -1 for the cartridge's own */
} Com_MatchSpec;

typedef enum {
    COM_MATCH_FIELD_MAP,
    COM_MATCH_FIELD_MODE,
    COM_MATCH_FIELD_PLAYERS,
    COM_MATCH_FIELD_BOTS,
    COM_MATCH_FIELD_DIFFICULTY,
    COM_MATCH_FIELD_MINUTES,
    COM_MATCH_FIELD_FRAGS,
    COM_MATCH_FIELD_TAGS,
    COM_MATCH_FIELD_VIEWPORTS,
    COM_MATCH_FIELD_CHARACTERS,
    COM_MATCH_FIELD_WEAPONS,
    COM_MATCH_FIELDS
} Com_MatchField;

/* The arena name of an id: the cartridge's level order for 0..35, else the arena source's name, or NULL for none. */
const char *Com_MatchLevelName(int level);
/* An arena by decimal cartridge id, by cartridge name ("hopeless", "The Pit", "the-pit") or by the arena source's
 * name; -1 when none matches. */
int Com_MatchLevelFind(const char *text);
/* The cartridge's weapons by id and their command line names; Find takes a slug, a name or a decimal id. A weapon above them
 * is the one the weapon source names. */
void Com_MatchWeaponsSet(int (*find)(const char *name), const char *(*name)(int number));
const char *Com_MatchWeaponName(int weapon);
int Com_MatchWeaponFind(const char *text);
/* A character id 0..18 by decimal text, else the number the character source gives the name; -1 otherwise. */
int Com_MatchCharacterFind(const char *text);
/* A mode by 1, 2, "fragtag", "frag-tag", "bloodlust", "individual" or the id of one of code/modes, such as "last-stand";
 * 0 when none matches. */
int Com_MatchModeFind(const char *text);
const char *Com_MatchModeName(int mode);
/* The whole decimal number text in lo..hi into *out; false otherwise, a blank or a plus sign included. */
bool Com_MatchParseInt(const char *text, int lo, int hi, int *out);
/* A comma separated list of up to one entry per seat into out (COM_MATCH_SEATS ints); entries of "-" or "random" give
 * -1, the others go through find. Seats the list leaves out keep their value, and a refusal changes nothing. On a
 * refusal err (when given) holds `what: "value"`. */
bool Com_MatchParseSeats(const char *value, int (*find)(const char *), int *out, const char *what, char *err,
                         size_t err_size);

/* Seat ids as text, "-" for -1: "0,3,8,5". Returns the length, or 0 with an empty out when it does not fit. */
size_t Com_MatchWeaponsFormat(const int *seats, char *out, size_t capacity);
/* The same for a character list, where a number past the cartridge is written by its name. 0 when nothing names it. */
size_t Com_MatchCharactersFormat(const int *characters, char *out, size_t capacity);

/* Quickmatch with one human on arena 0, Frag Tag, three bots, difficulty 2 and the cartridge's own picks. */
void Com_MatchSpecDefault(Com_MatchSpec *spec);
/* The cartridge's idle demos, index 0..11: bots 2 + index / 4 on the demo level list {0, 3, 27, 1}. False outside. */
bool Com_MatchSpecDemo(size_t index, Com_MatchSpec *spec);
int Com_MatchDemoCharacter(int index); /* the demo character list {0, 3, 8, 5}, index 0..3, -1 outside */
/* Parses one field's text into spec without the cross field rules. False, with the reason in err, and spec unchanged. */
bool Com_MatchSpecSet(Com_MatchSpec *spec, Com_MatchField field, const char *value, char *err, size_t err_size);
/* The cameras a spec renders: its viewports when set, else one per bot up to COM_MATCH_VIEWS_UNASKED, else 1. 0 for no
 * spec. */
int Com_MatchCameras(const Com_MatchSpec *spec);
/* Reads the arguments of the demo command, [players [cameras [arena [mode]]]], onto a copy of *spec and validates it:
 * players is the bot count 2 to COM_MATCH_SEATS, cameras is 1 to that count and defaults as Com_MatchCameras says, arena
 * and mode go through the same lookups as the map and mode commands. With no argument the spec runs as a demo with its own bots (4
 * when it has fewer than 2) and cameras. The result has no human seat and an explicit camera count. False, with the
 * reason in err and *spec unchanged, on a refusal. */
bool Com_MatchSpecDemoArgs(Com_MatchSpec *spec, int argc, const char *const *argv, char *err, size_t err_size);
/* The whole descriptor: every range and the seat rules (a demo seats 2 to COM_MATCH_SEATS bots, and
 * Quickmatch 0 to COM_MATCH_SEATS minus players). */
bool Com_MatchSpecValidate(const Com_MatchSpec *spec, char *err, size_t err_size);
/* The one line text form, always every field in one order, so equal specs give equal bytes:
 *   map=27 mode=2 players=0 bots=4 skill=2 min=0 frags=0 tags=0 views=0 chars=0,3,8,5,-,... weapons=-,-,-,...
 * Both lists name every seat.
 * A map or a character outside the cartridge is written by its name. Returns the length, or 0 when it does not fit. */
size_t Com_MatchSpecFormat(const Com_MatchSpec *spec, char *out, size_t capacity);
/* Reads that text form back, starting from the default spec so a short text may name some fields only. The result is
 * validated; on any refusal spec is unchanged and err says why. */
bool Com_MatchSpecParse(Com_MatchSpec *spec, const char *text, char *err, size_t err_size);

/* Who fights a pack boss beside player 1. */
typedef enum { COM_PARTNER_NONE, COM_PARTNER_HUMAN, COM_PARTNER_BOT } Com_Partner;

/* A one player trial to launch: the trial is the arena id 0..35. A pack boss launches a fight of its own in its arena. */
typedef struct {
    int trial;
    int character; /* roster id, or COM_TRIAL_CHARACTER_AUTO */
    bool boss;     /* the character's preset must seat the boss of the trial; auto picks the first that does */
    char pack_boss[COM_MATCH_NAME_BYTES]; /* "<pack>:<boss>", empty for a trial of the cartridge. trial is then its arena */
    Com_Partner partner;   /* pack boss: player 2 */
    int partner_character; /* a roster id, or COM_TRIAL_CHARACTER_AUTO */
} Com_TrialSpec;

/* The kind of a match with two teams, and the middle one of the skills 0 to 4. */
enum { COM_MATCH_TEAMS = 3, COM_MATCH_SKILL_MIDDLE = 2 };

/* Names who answers for the bosses of the packs: the arena level of "<pack>:<boss>", or -1 for none. Null for nobody. */
void Com_MatchBossesSet(int (*level)(const char *name));

enum {
    COM_TRIAL_CHARACTER_AUTO = -1,
    COM_TRIAL_LOCKED_FIRST = 11, /* characters 11 to 14 are the bosses, which a one player trial never offers */
    COM_TRIAL_LOCKED_LAST = 14
};

/* The trial of a boss by name: bastille 4, mantid 9, symbiont 22, talset 35. -1 when none matches. */
int Com_BossFind(const char *name);
/* Reads a launch: target is a boss name when boss is set, else a trial number 0 to 35. character is a roster id outside
 * 11 to 14, or nullptr for auto. partner is "human" or "bot", either with ":<character>", or nullptr for nobody. Only a pack
 * boss takes one. False, with the reason in err and *spec unchanged, on a refusal. */
bool Com_TrialSpecParse(Com_TrialSpec *spec, bool boss, const char *target, const char *character, const char *partner,
                        char *err, size_t err_size);

/* The console: map, mode, players, bots, weapons, views, skill, timelimit, fraglimit, taglimit, characters, demo and
 * matchspec commands over one pending spec, endmatch, and the trial and boss launches. A command that names a match to
 * run hands the validated spec to start; start answers false with a reason when it cannot. trial and boss hand theirs to
 * start_trial the same way. endmatch calls end, which answers false with a reason when no match is in play. */
typedef bool (*Com_MatchStartFn)(void *context, const Com_MatchSpec *spec, char *err, size_t err_size);
typedef bool (*Com_MatchEndFn)(void *context, char *err, size_t err_size);
typedef bool (*Com_TrialStartFn)(void *context, const Com_TrialSpec *spec, char *err, size_t err_size);
typedef struct {
    MoTechConsole *console;
    Com_MatchSpec spec; /* the pending spec the commands edit */
    Com_MatchStartFn start;
    Com_MatchEndFn end;
    Com_TrialStartFn start_trial;
    void *context;
} Com_MatchConsole;
/* Registers the commands through motech_console_register. False, with none registered, when one name is taken or memory
 * runs out. The struct must outlive the registration: the commands carry its address. */
bool Com_MatchConsoleInit(Com_MatchConsole *match, MoTechConsole *console, Com_MatchStartFn start, Com_MatchEndFn end,
                          Com_TrialStartFn start_trial, void *context);
/* Runs the arguments of the trial command (boss false) or the boss command (boss true), without the command name,
 * through Com_TrialSpecParse and hands the result to start_trial. False, with the reason in err, when the arguments are
 * refused, no game is running or start_trial refuses. The g_trial and g_boss cvars call it too. */
bool Com_MatchConsoleTrial(Com_MatchConsole *match, bool boss, int argc, const char *const *argv, char *err,
                           size_t err_size);
/* Runs the demo command's arguments (without the command name) on the pending spec through Com_MatchSpecDemoArgs and
 * hands the result to start. The pending spec is left alone. False, with the reason in err, when the arguments are
 * refused, no game is running or start refuses. The +demo command line option calls it too. */
bool Com_MatchConsoleDemo(Com_MatchConsole *match, int argc, const char *const *argv, char *err, size_t err_size);
/* Removes the commands this struct registered. */
void Com_MatchConsoleShutdown(Com_MatchConsole *match);
#endif
