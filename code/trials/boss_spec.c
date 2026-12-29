/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The strict reader of a boss file. Every member is required unless the table of its object lists it as optional, no other
 * member is allowed and no value has a default. */
#include "trials/boss_spec.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "level/level_build.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_json.h"
#include "qcommon/com_matchspec.h"

static constexpr double PI = 3.14159265358979323846;

/** The ends of the ranges a file may use. */
static constexpr double SECONDS_MOST = 60.0;
static constexpr double METRES_MOST = 1000.0;
static constexpr double BODY_METRES_MOST = 100.0;
static constexpr double POINTS_MOST = 10000.0;
static constexpr double SCALE_MOST = 100.0;
static constexpr double DEGREES_MOST = 360.0;
static constexpr double TURN_MOST = 3600.0;
static constexpr double SMALLEST = 0.001;
static constexpr int STRIKES_MOST = 64;

/** The read in progress. The first fault stays and every later read does nothing. */
typedef struct Reader {
    char *why;
    size_t capacity;
    bool bad;
} Reader;

/**
 * Keeps the first fault: the object, the member and the reason.
 * @param r The read in progress.
 * @param where The place of the object.
 * @param key The member.
 * @param reason The reason.
 */
static void fault(Reader *r, const char *where, const char *key, const char *reason) {
    if (!r->bad)
        Com_Text(r->why, r->capacity, "%s%s%s: %s", where, key[0] && where[0] ? "." : "", key, reason);
    r->bad = true;
}

/**
 * Checks that an object holds each required member, and no member that is neither required nor optional.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param required The required members, separated by one space each.
 * @param optional The optional ones, the same way.
 */
static void members(Reader *r, const Com_Json *object, const char *where, const char *required, const char *optional) {
    if (!Com_JsonIsObject(object)) {
        fault(r, where, "", "it is no object");
        return;
    }
    size_t known = 0;
    for (int list = 0; list < 2; ++list) {
        for (const char *at = list ? optional : required; *at;) {
            const size_t length = strcspn(at, " ");
            char key[32];
            Com_Text(key, sizeof key, "%.*s", (int)length, at);
            if (Com_JsonContains(object, key))
                ++known;
            else if (!list)
                fault(r, where, key, "it is missing");
            at += length + (at[length] == ' ');
        }
    }
    if (known != Com_JsonSize(object))
        fault(r, where, "", "it holds a member that does not belong here");
}

/**
 * Reads a number from low to high.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param key The member.
 * @param low The least value.
 * @param high The greatest value.
 * @return The number, or 0 after a fault.
 */
static float number(Reader *r, const Com_Json *object, const char *where, const char *key, double low, double high) {
    const Com_Json *value = Com_JsonMember(object, key);
    const double read = Com_JsonIsNumber(value) ? Com_JsonGetNumber(value) : (double)NAN;
    if (read >= low && read <= high)
        return (float)read;
    fault(r, where, key, "it is no number in range");
    return 0.0f;
}

/**
 * Reads a whole number from low to high.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param key The member.
 * @param low The least value.
 * @param high The greatest value.
 * @return The number, or 0 after a fault.
 */
static int whole(Reader *r, const Com_Json *object, const char *where, const char *key, int low, int high) {
    const Com_Json *value = Com_JsonMember(object, key);
    if (Com_JsonIsInteger(value) && Com_JsonGetNumber(value) >= low && Com_JsonGetNumber(value) <= high)
        return (int)Com_JsonGetInteger(value);
    fault(r, where, key, "it is no whole number in range");
    return 0;
}

/**
 * Reads true or false.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param key The member.
 * @return The value.
 */
static bool truth(Reader *r, const Com_Json *object, const char *where, const char *key) {
    const Com_Json *value = Com_JsonMember(object, key);
    if (!Com_JsonIsBool(value))
        fault(r, where, key, "it is neither true nor false");
    return Com_JsonGetBool(value);
}

/**
 * Copies a text of 1 to capacity - 1 bytes.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param key The member.
 * @param out Receives the text.
 * @param capacity Its size in bytes.
 */
static void text(Reader *r, const Com_Json *object, const char *where, const char *key, char *out, size_t capacity) {
    size_t length = 0;
    const char *value = Com_JsonGetString(Com_JsonMember(object, key), &length);
    const bool fits = length > 0 && length < capacity;
    if (!value || !fits || strlen(value) != length) {
        fault(r, where, key, "it is no text that fits");
        out[0] = '\0';
        return;
    }
    memcpy(out, value, length + 1);
}

/**
 * Tells whether a text is a valid id.
 * @param id The text.
 * @return True when it is.
 */
static bool id_valid(const char *id) {
    return motech_pack_name_valid(id) && id[0] != '_' && id[0] != '-';
}

/**
 * Reads the id of an object.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param out Receives the id.
 */
static void identity(Reader *r, const Com_Json *object, const char *where, char out[PACK_ID_BYTES]) {
    text(r, object, where, "id", out, PACK_ID_BYTES);
    if (!r->bad && !id_valid(out))
        fault(r, where, "id", "it is no valid id");
}

/**
 * Splits "<pack>:<entry>" and checks both ids.
 * @param name The name.
 * @param pack Receives the id of the pack.
 * @param id Receives the id of the entry.
 * @return True for a name of two valid ids.
 */
static bool split(const char *name, char pack[PACK_ID_BYTES], char id[PACK_ID_BYTES]) {
    const char *colon = strchr(name, ':');
    if (!colon || !Com_Format(pack, PACK_ID_BYTES, "%.*s", (int)(colon - name), name))
        return false;
    return Com_Format(id, PACK_ID_BYTES, "%s", colon + 1) && id_valid(pack) && id_valid(id);
}

/**
 * Reads the name of an entry of a pack.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param key The member.
 * @param out Receives the name.
 */
static void entry(Reader *r, const Com_Json *object, const char *key, char out[PACK_NAME_BYTES]) {
    char pack[PACK_ID_BYTES], id[PACK_ID_BYTES];
    text(r, object, "", key, out, PACK_NAME_BYTES);
    if (!r->bad && !split(out, pack, id))
        fault(r, "", key, "it is no <pack>:<id>");
}

/**
 * Reads three numbers as units.
 * @param r The read in progress.
 * @param value The JSON value.
 * @param where The place of the object, for a reason.
 * @param key The member.
 * @param most The greatest size of a number.
 * @param units The units of a metre.
 * @param out Receives the point.
 */
static void point(Reader *r, const Com_Json *value, const char *where, const char *key, double most, double units,
                  float out[3]) {
    if (Com_JsonIsArray(value) && Com_JsonSize(value) == 3) {
        int good = 0;
        for (size_t i = 0; i < 3; ++i) {
            const Com_Json *item = Com_JsonAt(value, i);
            const double read = Com_JsonIsNumber(item) ? Com_JsonGetNumber(item) : (double)NAN;
            good += fabs(read) <= most;
            out[i] = (float)(read * units);
        }
        if (good == 3)
            return;
    }
    fault(r, where, key, "it is no point of three numbers in range");
}

/**
 * Reads a place on the floor plan of the arena.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @return The place in units.
 */
static BossPlace place(Reader *r, const Com_Json *object, const char *where) {
    BossPlace out = {0};
    members(r, object, where, "position yaw", "");
    point(r, Com_JsonMember(object, "position"), where, "position", METRES_MOST, LEVEL_UNITS_PER_METRE, out.position);
    out.yaw = (float)(number(r, object, where, "yaw", -DEGREES_MOST, DEGREES_MOST) * PI / 180.0);
    return out;
}

/**
 * Gives the items of a list of 1 to most entries, and 0 with a fault for any other value.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param key The member.
 * @param least The least entries.
 * @param most The most entries.
 * @return The entries.
 */
static int list(Reader *r, const Com_Json *object, const char *where, const char *key, int least, int most) {
    const Com_Json *value = Com_JsonMember(object, key);
    const size_t count = Com_JsonSize(value);
    if (Com_JsonIsArray(value) && count >= (size_t)least && count <= (size_t)most)
        return (int)count;
    fault(r, where, key, "it is no list with that many entries");
    return 0;
}

/**
 * Reads a weak point.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @return The weak point.
 */
static BossWeakPoint read_weak(Reader *r, const Com_Json *object, const char *where) {
    BossWeakPoint out = {0};
    members(r, object, where, "id at radius scale", "breaks");
    identity(r, object, where, out.id);
    point(r, Com_JsonMember(object, "at"), where, "at", BODY_METRES_MOST, BOSS_UNITS_PER_METRE, out.at);
    out.at[0] = -out.at[0]; /* a pack faces +z with its left at +x */
    out.radius = number(r, object, where, "radius", SMALLEST, BODY_METRES_MOST) * BOSS_UNITS_PER_METRE;
    out.scale = number(r, object, where, "scale", SMALLEST, SCALE_MOST);
    if (Com_JsonContains(object, "breaks")) {
        const Com_Json *breaks = Com_JsonMember(object, "breaks");
        members(r, breaks, where, "health stun mends", "");
        out.health = number(r, breaks, where, "health", SMALLEST, POINTS_MOST);
        out.stun = number(r, breaks, where, "stun", 0, SECONDS_MOST);
        out.mends = truth(r, breaks, where, "mends");
        if (out.mends && out.stun == 0.0f)
            fault(r, where, "mends", "a weak point mends at the end of its stun, and it has none");
    }
    return out;
}

/**
 * Reads an attack.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @return The attack.
 */
static BossAttack read_attack(Reader *r, const Com_Json *object, const char *where) {
    static const char shot[] = "id kind warn rest count gap weapon from spread";
    static const char burst[] = "id kind warn rest count gap at radius damage";
    BossAttack out = {0};
    char kind[16] = "";
    text(r, object, where, "kind", kind, sizeof kind);
    out.kind = strcmp(kind, "shot") == 0 ? BOSS_SHOT : BOSS_BURST;
    if (!r->bad && out.kind == BOSS_BURST && strcmp(kind, "burst") != 0)
        fault(r, where, "kind", "it is neither shot nor burst");
    members(r, object, where, out.kind == BOSS_SHOT ? shot : burst, "cue");
    identity(r, object, where, out.id);
    if (Com_JsonContains(object, "cue"))
        text(r, object, where, "cue", out.cue, sizeof out.cue);
    out.warn = number(r, object, where, "warn", 0, SECONDS_MOST);
    out.rest = number(r, object, where, "rest", SMALLEST, SECONDS_MOST);
    out.count = whole(r, object, where, "count", 1, STRIKES_MOST);
    out.gap = number(r, object, where, "gap", 0, SECONDS_MOST);
    if (out.kind == BOSS_SHOT) {
        char weapon[48];
        text(r, object, where, "weapon", weapon, sizeof weapon);
        out.weapon = Com_MatchWeaponFind(weapon);
        /* The number of a pack weapon lies past the table of the cartridge, whose effects a boss fires. */
        if (out.weapon < 0 || out.weapon >= COM_MATCH_WEAPONS)
            fault(r, where, "weapon", "Rage Wars has no such weapon");
        point(r, Com_JsonMember(object, "from"), where, "from", BODY_METRES_MOST, BOSS_UNITS_PER_METRE, out.from);
        out.from[0] = -out.from[0];
        out.spread = (float)(number(r, object, where, "spread", 0, DEGREES_MOST) * PI / 180.0);
        return out;
    }
    char at[16] = "";
    text(r, object, where, "at", at, sizeof at);
    out.on_target = strcmp(at, "target") == 0;
    if (!out.on_target && strcmp(at, "self") != 0)
        fault(r, where, "at", "it is neither self nor target");
    out.radius = number(r, object, where, "radius", SMALLEST, METRES_MOST) * LEVEL_UNITS_PER_METRE;
    out.damage = number(r, object, where, "damage", SMALLEST, POINTS_MOST);
    return out;
}

/**
 * Reads how the boss moves in a phase.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @return The move.
 */
static BossMove read_move(Reader *r, const Com_Json *object, const char *where) {
    static const struct {
        const char *name, *members;
    } kinds[] = {
        [BOSS_HUNT] = {"hunt", "kind"},
        [BOSS_HOLD] = {"hold", "kind turn"},
        [BOSS_PATH] = {"path", "kind turn speed marks"},
        [BOSS_TELEPORT] = {"teleport", "kind turn every marks"},
        [BOSS_LEAP] = {"leap", "kind turn speed every height radius damage"},
    };
    BossMove out = {0};
    char kind[16] = "";
    text(r, object, where, "kind", kind, sizeof kind);
    size_t k = 0;
    while (k < sizeof kinds / sizeof kinds[0] && strcmp(kind, kinds[k].name) != 0)
        ++k;
    if (k == sizeof kinds / sizeof kinds[0]) {
        fault(r, where, "kind", "it is none of hunt, hold, path, teleport and leap");
        return out;
    }
    out.kind = (BossMoveKind)k;
    members(r, object, where, kinds[k].members, "");
    if (out.kind == BOSS_HUNT)
        return out;
    out.turn = (float)(number(r, object, where, "turn", SMALLEST, TURN_MOST) * PI / 180.0);
    if (out.kind == BOSS_PATH || out.kind == BOSS_LEAP)
        out.speed = number(r, object, where, "speed", SMALLEST, METRES_MOST) * LEVEL_UNITS_PER_METRE;
    if (out.kind == BOSS_TELEPORT || out.kind == BOSS_LEAP)
        out.every = number(r, object, where, "every", SMALLEST, SECONDS_MOST);
    if (out.kind == BOSS_LEAP) {
        out.height = number(r, object, where, "height", 0, METRES_MOST) * LEVEL_UNITS_PER_METRE;
        out.radius = number(r, object, where, "radius", SMALLEST, METRES_MOST) * LEVEL_UNITS_PER_METRE;
        out.damage = number(r, object, where, "damage", SMALLEST, POINTS_MOST);
    }
    if (out.kind == BOSS_PATH || out.kind == BOSS_TELEPORT) {
        out.marks = list(r, object, where, "marks", 2, BOSS_MARKS_MOST);
        for (int i = 0; i < out.marks; ++i)
            point(r, Com_JsonAt(Com_JsonMember(object, "marks"), (size_t)i), where, "marks", METRES_MOST,
                  LEVEL_UNITS_PER_METRE, out.mark[i]);
    }
    return out;
}

/**
 * Finds an id among the weak points, or among the attacks.
 * @param spec The boss.
 * @param attacks True for the attacks.
 * @param id The id, or null.
 * @return Its place, or -1.
 */
static int find(const BossSpec *spec, bool attacks, const char *id) {
    const int count = attacks ? spec->attack_count : spec->weak_count;
    for (int i = 0; id && i < count; ++i)
        if (strcmp(id, attacks ? spec->attack[i].id : spec->weak[i].id) == 0)
            return i;
    return -1;
}

/**
 * Reads a list of ids, each named once, as one bit for each.
 * @param r The read in progress.
 * @param spec The boss.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param key The member.
 * @param attacks True for ids of attacks.
 * @param least The least ids.
 * @return One bit for each entry named.
 */
static uint32_t mask(Reader *r, const BossSpec *spec, const Com_Json *object, const char *where, const char *key,
                     bool attacks, int least) {
    uint32_t out = 0;
    const int count = list(r, object, where, key, least, attacks ? BOSS_ATTACKS_MOST : BOSS_WEAK_MOST);
    for (int i = 0; i < count; ++i) {
        const int at = find(spec, attacks, Com_JsonGetString(Com_JsonAt(Com_JsonMember(object, key), (size_t)i), nullptr));
        if (at < 0 || (out >> (unsigned)at & 1u) != 0) {
            fault(r, where, key, "it names an id that does not exist or names one twice");
            return 0;
        }
        out |= 1u << (unsigned)at;
    }
    return out;
}

/**
 * Tells whether a weak point is gone once it breaks.
 * @param weak The weak point.
 * @return True when it is.
 */
static bool breaks_for_good(const BossWeakPoint *weak) {
    return weak->health != 0.0f && !weak->mends;
}

/**
 * Tells whether a weak point of a set takes hits for as long as the fight lasts.
 * @param spec The boss.
 * @param weak The set, one bit for each.
 * @return True when one does.
 */
static bool lasting(const BossSpec *spec, uint32_t weak) {
    for (int i = 0; i < spec->weak_count; ++i)
        if ((weak >> (unsigned)i & 1u) != 0 && !breaks_for_good(&spec->weak[i]))
            return true;
    return false;
}

/**
 * Checks that every weak point of a set breaks for good, so a phase that waits for them ends.
 * @param spec The boss.
 * @param weak The set, one bit for each.
 * @return True when all do.
 */
static bool all_break(const BossSpec *spec, uint32_t weak) {
    for (int i = 0; i < spec->weak_count; ++i)
        if ((weak >> (unsigned)i & 1u) != 0 && !breaks_for_good(&spec->weak[i]))
            return false;
    return true;
}

/**
 * Reads a phase. The last one has no until and ends with the boss. Any other says what ends it, and it has to be possible.
 * @param r The read in progress.
 * @param spec The boss.
 * @param object The JSON object.
 * @param where The place of the object, for a reason.
 * @param last True for the last phase.
 * @return The phase.
 */
static BossPhase read_phase(Reader *r, const BossSpec *spec, const Com_Json *object, const char *where, bool last) {
    BossPhase out = {0};
    members(r, object, where, last ? "id body weak_points attacks move" : "id until body weak_points attacks move", "");
    identity(r, object, where, out.id);
    out.body = number(r, object, where, "body", 0, 1);
    out.weak = mask(r, spec, object, where, "weak_points", false, 0);
    out.attacks = mask(r, spec, object, where, "attacks", true, 0);
    out.move = read_move(r, Com_JsonMember(object, "move"), where);
    if (!last) {
        const Com_Json *until = Com_JsonMember(object, "until");
        if (Com_JsonContains(until, "health")) {
            members(r, until, where, "health", "");
            out.until_health = number(r, until, where, "health", SMALLEST, 1.0 - SMALLEST);
        } else {
            members(r, until, where, "broken", "");
            out.until_broken = mask(r, spec, until, where, "broken", false, 1);
        }
    }
    if ((out.until_broken & ~out.weak) != 0 || !all_break(spec, out.until_broken))
        fault(r, where, "until", "it waits for a weak point that is shut in this phase or never breaks for good");
    if (out.until_broken == 0 && out.body == 0.0f && !lasting(spec, out.weak))
        fault(r, where, "body", "nothing can hurt the boss once its weak points are broken");
    return out;
}

/**
 * Reads the pan and the marks of the hero and the boss.
 * @param r The read in progress.
 * @param object The JSON object.
 * @param spec The boss.
 * @param status Receives the status of a refusal.
 */
static void read_intro(Reader *r, const Com_Json *object, BossSpec *spec, int *status) {
    members(r, object, "intro", "tour hero boss", "");
    spec->hero = place(r, Com_JsonMember(object, "hero"), "intro.hero");
    spec->entrance = place(r, Com_JsonMember(object, "boss"), "intro.boss");
    if (r->bad)
        return;
    const char *reason = LevelTour_Read(Com_JsonMember(object, "tour"), &spec->tour, status);
    if (reason)
        fault(r, "intro", "tour", reason);
    else if (LevelTour_Loops(spec->tour))
        fault(r, "intro", "tour", "the pan of a boss ends, so it cannot loop");
}

/**
 * Checks that no id stands twice in the weak points, the attacks or the phases.
 * @param r The read in progress.
 * @param spec The boss.
 */
static void check_twins(Reader *r, const BossSpec *spec) {
    bool twins = false;
    for (int i = 0; i < spec->weak_count; ++i)
        twins = twins || find(spec, false, spec->weak[i].id) != i;
    for (int i = 0; i < spec->attack_count; ++i)
        twins = twins || find(spec, true, spec->attack[i].id) != i;
    for (int i = 0; i < spec->phase_count; ++i)
        for (int k = 0; k < i; ++k)
            twins = twins || strcmp(spec->phase[i].id, spec->phase[k].id) == 0;
    if (twins)
        fault(r, "", "", "two entries of one list share an id");
}

/**
 * Checks that the phases ask for less and less health.
 * @param r The read in progress.
 * @param spec The boss.
 */
static void check_order(Reader *r, const BossSpec *spec) {
    float above = 1.0f;
    for (int i = 0; i < spec->phase_count; ++i) {
        const float until = spec->phase[i].until_health;
        if (until == 0.0f)
            continue;
        if (until >= above)
            fault(r, "phases", spec->phase[i].id, "it ends at no less health than a phase before it");
        above = until;
    }
}

/**
 * Reads whether the boss is one of a story or a mini-boss.
 * @param r The read in progress.
 * @param doc The document.
 * @return The rank.
 */
static BossRank read_rank(Reader *r, const Com_Json *doc) {
    char word[16];
    text(r, doc, "", "rank", word, sizeof word);
    const bool mini = strcmp(word, "mini") == 0;
    if (!mini && strcmp(word, "story") != 0)
        fault(r, "", "rank", "it is neither story nor mini");
    return mini ? BOSS_MINI : BOSS_STORY;
}

/**
 * Reads the whole document.
 * @param r The read in progress.
 * @param doc The document.
 * @param spec The boss.
 * @param status Receives the status of a refusal.
 */
static void read_boss(Reader *r, const Com_Json *doc, BossSpec *spec, int *status) {
    static const char all[] =
        "schema id rank title body arena health hull start weak_points attacks phases";
    char word[PACK_ID_BYTES], where[48];
    members(r, doc, "", all, "intro");
    text(r, doc, "", "schema", word, sizeof word);
    if (!r->bad && strcmp(word, "monkeywars.boss/1") != 0)
        fault(r, "", "schema", "it is not monkeywars.boss/1");
    identity(r, doc, "", word);
    if (!r->bad && strcmp(word, spec->id) != 0)
        fault(r, "", "id", "it is not the name of the file");
    spec->rank = read_rank(r, doc);
    text(r, doc, "", "title", spec->title, sizeof spec->title);
    entry(r, doc, "body", spec->body);
    entry(r, doc, "arena", spec->arena);
    spec->health = number(r, doc, "", "health", 1, POINTS_MOST);
    const Com_Json *hull = Com_JsonMember(doc, "hull");
    members(r, hull, "hull", "radius height", "");
    spec->radius = number(r, hull, "hull", "radius", SMALLEST, BODY_METRES_MOST) * BOSS_UNITS_PER_METRE;
    spec->height = number(r, hull, "hull", "height", SMALLEST, BODY_METRES_MOST) * BOSS_UNITS_PER_METRE;
    spec->start = place(r, Com_JsonMember(doc, "start"), "start");
    spec->weak_count = list(r, doc, "", "weak_points", 0, BOSS_WEAK_MOST);
    for (int i = 0; i < spec->weak_count && !r->bad; ++i) {
        Com_Text(where, sizeof where, "weak_points[%d]", i);
        spec->weak[i] = read_weak(r, Com_JsonAt(Com_JsonMember(doc, "weak_points"), (size_t)i), where);
    }
    spec->attack_count = list(r, doc, "", "attacks", 0, BOSS_ATTACKS_MOST);
    for (int i = 0; i < spec->attack_count && !r->bad; ++i) {
        Com_Text(where, sizeof where, "attacks[%d]", i);
        spec->attack[i] = read_attack(r, Com_JsonAt(Com_JsonMember(doc, "attacks"), (size_t)i), where);
    }
    check_twins(r, spec); /* before the phases name them */
    spec->phase_count = list(r, doc, "", "phases", 1, BOSS_PHASES_MOST);
    for (int i = 0; i < spec->phase_count && !r->bad; ++i) {
        Com_Text(where, sizeof where, "phases[%d]", i);
        spec->phase[i] = read_phase(r, spec, Com_JsonAt(Com_JsonMember(doc, "phases"), (size_t)i), where,
                                    i == spec->phase_count - 1);
    }
    check_twins(r, spec);
    check_order(r, spec);
    if (Com_JsonContains(doc, "intro"))
        read_intro(r, Com_JsonMember(doc, "intro"), spec, status);
    else if (spec->rank == BOSS_STORY)
        fault(r, "", "intro", "it is missing, and only a mini-boss goes without");
}

/**
 * Reads the text of one boss. boss_spec.h says more.
 * @param name The name, "<pack>:<boss>".
 * @param source The text of the file.
 * @param length Its bytes.
 * @param out Receives the boss.
 * @param why Receives the reason of a refusal.
 * @param capacity The size of why.
 * @return MOTECH_OK or the refusal.
 */
int BossSpec_Read(const char *name, const char *source, size_t length, BossSpec **out, char *why, size_t capacity) {
    *out = nullptr;
    BossSpec *spec = calloc(1, sizeof *spec);
    if (!spec) {
        Com_Text(why, capacity, "out of memory");
        return MOTECH_ERR_NOMEM;
    }
    if (!split(name, spec->pack, spec->id) || !Com_Format(spec->name, sizeof spec->name, "%s", name)) {
        Com_Text(why, capacity, "a boss of a pack is named <pack>:<id>");
        free(spec);
        return MOTECH_ERR_INVALID;
    }
    Reader r = {.why = why, .capacity = capacity};
    int status = MOTECH_ERR_FORMAT;
    Com_Json *doc = length <= COM_JSON_MAX_DOCUMENT_BYTES ? Com_JsonParse(source, length) : nullptr;
    if (doc)
        read_boss(&r, doc, spec, &status);
    else
        fault(&r, "", "", "it is no JSON document");
    Com_JsonFree(doc);
    if (r.bad) {
        BossSpec_Free(spec);
        return status;
    }
    *out = spec;
    return MOTECH_OK;
}

/**
 * Reads one boss from the packs. boss_spec.h says more.
 * @param vfs The mounted VFS.
 * @param name The name, "<pack>:<boss>".
 * @param out Receives the boss.
 * @param why Receives the reason of a refusal.
 * @param capacity The size of why.
 * @return MOTECH_OK or the refusal.
 */
int BossSpec_Load(MoTechVfs *vfs, const char *name, BossSpec **out, char *why, size_t capacity) {
    char pack[PACK_ID_BYTES], id[PACK_ID_BYTES], path[PACK_NAME_BYTES + 24], reason[256] = "";
    *out = nullptr;
    if (!split(name, pack, id) || !Com_Format(path, sizeof path, "data/%s/bosses/%s.json", pack, id)) {
        Com_Text(why, capacity, "\"%s\" is no <pack>:<id>", name);
        return MOTECH_ERR_INVALID;
    }
    void *bytes = nullptr;
    size_t size = 0;
    int status = motech_vfs_read(vfs, path, &bytes, &size);
    if (status != MOTECH_OK) {
        Com_Text(why, capacity, "%s: %s", path, status == MOTECH_ERR_NOT_FOUND ? "no pack holds it" : "it cannot be read");
        return status;
    }
    status = BossSpec_Read(name, bytes, size, out, reason, sizeof reason);
    motech_vfs_free(bytes);
    if (status != MOTECH_OK)
        Com_Text(why, capacity, "%s: %s", path, reason);
    return status;
}

/**
 * Releases a boss. Null does nothing.
 * @param spec The boss.
 */
void BossSpec_Free(BossSpec *spec) {
    if (!spec)
        return;
    LevelTour_Free(spec->tour);
    free(spec);
}
