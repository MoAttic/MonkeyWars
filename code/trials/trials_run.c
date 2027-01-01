/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steps of a Trials run. trials_run.h states the phases, and docs/TrialsGenerator.md the draws of the rewards.
 */
#include "trials/trials_run.h"

#include <string.h>

#include "motech/rng.h"
#include "motech/status.h"

/** The seconds on the clock that still count, and the seats of a match. */
enum { SECONDS_MOST = 300, MATCH_SEATS = 8 };

/**
 * Gives the bit of a room on its page.
 * @param id The room.
 * @return The bit.
 */
static uint64_t bit_of(TrialsRoomId id) {
    return UINT64_C(1) << (unsigned)TrialsRoom_Cell(id);
}

/**
 * Starts the stream that draws what a room gives.
 * @param run The run, on the room.
 * @param label The question.
 * @return The stream.
 */
static MoTechRng reward_stream(const TrialsRun *run, const char *label) {
    MoTechRng rng;
    const unsigned rerolls = run->rerolls.count[TrialsRoom_Cell(run->at)];
    motech_rng_seed(&rng, run->seed, motech_rng_key(label) + ((uint64_t)run->at << 8U | rerolls));
    return rng;
}

/**
 * Draws a number below an end.
 * @param rng The stream.
 * @param end One past the greatest number, over 0.
 * @return The number.
 */
static int draw(MoTechRng *rng, int end) {
    uint32_t out = 0;
    (void)motech_rng_range_u32(rng, 0, (uint32_t)end, &out); /* refuses an empty range alone */
    return (int)out;
}

/* ---- the start and the map --------------------------------------------------------------------------------------- */

/**
 * Loads the page a saved run stands on. For the save, which has set every other member.
 * @param run The run, with its provider, its seed and its rerolls.
 * @param number The page.
 * @return MOTECH_OK or the refusal of the provider or of TrialsPage_Check.
 */
int TrialsRun_LoadPage(TrialsRun *run, int number) {
    TrialsPage page;
    const int status = run->provider->page(run->provider->self, run->seed, number, &run->rerolls, &page);
    if (status != MOTECH_OK) {
        return status;
    }
    const int checked = TrialsPage_Check(&page, nullptr, 0);
    if (checked == MOTECH_OK) {
        run->page = page;
    }
    return checked;
}

/**
 * Puts the cursor on the first room that takes it, by the number of the room.
 * @param run The run.
 */
static void find_focus(TrialsRun *run) {
    const uint64_t choices = TrialsRun_Choices(run);
    for (int i = 0; i < run->page.rooms; i++) {
        if ((choices & bit_of(run->page.room[i].id)) != 0) {
            run->at = run->page.room[i].id;
            return;
        }
    }
}

/**
 * Puts the cursor on the highest room a win opened, so the way up goes on from there. A win that opened none leaves it to find_focus.
 * @param run The run, on the page of those rooms.
 * @param won The won room.
 */
static void focus_opened(TrialsRun *run, const TrialsRoom *won) {
    TrialsRoomId best = TRIALS_NO_ROOM;
    for (int i = 0; i < won->opens; i++) {
        const TrialsRoomId id = won->open[i];
        const bool here = TrialsRoom_Page(id) == run->page.number && (TrialsRun_Choices(run) & bit_of(id)) != 0;
        const int floor = best != TRIALS_NO_ROOM ? TrialsRoom_Floor(best) : 0;
        if (here && TrialsRoom_Floor(id) > floor) {
            best = id;
        }
    }
    if (best != TRIALS_NO_ROOM) {
        run->at = best;
    } else {
        find_focus(run);
    }
}

/**
 * Tells whether a kit can be played.
 * @param kit The kit.
 * @return True for a name and weapons that exist.
 */
static bool good_kit(const TrialsKit *kit) {
    const bool melee = kit->melee >= 0 && kit->melee < TRIALS_WEAPONS;
    const bool ranged = kit->ranged >= TRIALS_NO_WEAPON && kit->ranged < TRIALS_WEAPONS;
    return kit->fighter[0] != '\0' && melee && ranged;
}

/**
 * Puts a weapon in the first free slot of a seat that takes it.
 * @param seat The seat.
 * @param weapon The weapon.
 */
static void carry(TrialsSeat *seat, int weapon) {
    for (int slot = 1; slot < TRIALS_WEAPON_SLOTS; slot++) {
        if (seat->weapon[slot] == TRIALS_NO_WEAPON && TrialsRun_Fits(slot, weapon)) {
            seat->weapon[slot] = (int8_t)weapon;
            return;
        }
    }
}

/**
 * Draws the weapon a fighter starts a climb with in place of its own ranged one. No two seats draw the same. It joins the
 * arsenal, so the save, the chooser and the rewards know it as they know a won one.
 * @param run The run, with its seed.
 * @param number The seat, not one with fixed weapons.
 */
static void draw_start(TrialsRun *run, int number) {
    TrialsSeat *seat = &run->seat[number];
    int pool[TRIALS_WEAPONS], count = 0;
    MoTechRng rng;

    for (int weapon = 1; weapon < TRIALS_WEAPONS; weapon++) {
        if (((unsigned)run->arsenal >> (unsigned)weapon & 1U) == 0) {
            pool[count++] = weapon;
        }
    }
    motech_rng_seed(&rng, run->seed, motech_rng_key("monkeywars.trials.start.1") + (uint64_t)number);
    const int weapon = pool[draw(&rng, count)];
    seat->kit.ranged = TRIALS_NO_WEAPON;
    run->arsenal = (uint16_t)(run->arsenal | 1U << (unsigned)weapon);
    carry(seat, weapon);
}

/**
 * Draws the one item the bag of a climb starts with. It is for the run, not for each seat.
 * @param run The run, with its seed and an empty bag.
 */
static void draw_item(TrialsRun *run) {
    MoTechRng rng;
    motech_rng_seed(&rng, run->seed, motech_rng_key("monkeywars.trials.start.item.1"));
    run->bag[draw(&rng, TRIALS_ITEMS)] = 1;
}

/**
 * Starts a run on the first page. Each seat carries the melee and the first ranged weapon of its fighter. On an endless map the
 * seed draws another weapon in place of the ranged one for every fighter whose weapons are not fixed, and one item of any kind
 * for the bag of the run.
 * @param run Receives the run. A refusal leaves it with no phase.
 * @param provider The map.
 * @param seed The seed.
 * @param kits The fighters.
 * @param seats How many there are, 1 or 2.
 * @return MOTECH_OK, MOTECH_ERR_INVALID or the refusal of the provider or of TrialsPage_Check.
 */
int TrialsRun_Start(TrialsRun *run, const TrialsProvider *provider, uint64_t seed, const TrialsKit *kits, int seats) {
    *run = (TrialsRun){.provider = provider, .seed = seed, .at = TRIALS_NO_ROOM, .seats = seats,
                       .spoils = {.weapon = TRIALS_NO_WEAPON}};
    if (provider == nullptr || kits == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (seats < 1 || seats > TRIALS_RUN_SEATS || kits[0].bot) {
        return MOTECH_ERR_INVALID;
    }
    for (int i = 0; i < seats; i++) {
        if (!good_kit(&kits[i])) {
            return MOTECH_ERR_INVALID;
        }
        TrialsSeat *seat = &run->seat[i];
        seat->kit = kits[i];
        memset(seat->weapon, TRIALS_NO_WEAPON, sizeof seat->weapon);
        seat->weapon[0] = kits[i].melee;
        if (provider->endless && !kits[i].fixed) {
            draw_start(run, i);
        } else if (kits[i].ranged != TRIALS_NO_WEAPON) {
            carry(seat, kits[i].ranged);
        }
    }
    const int status = TrialsRun_LoadPage(run, 0);
    if (status != MOTECH_OK) {
        return status;
    }
    for (int i = 0; i < run->page.starts; i++) {
        run->opened |= bit_of(run->page.start[i]);
    }
    if (provider->endless) {
        draw_item(run);
    }
    run->lives = provider->lives;
    run->phase = TRIALS_PHASE_MAP;
    find_focus(run);
    return MOTECH_OK;
}

/**
 * The cells that take the cursor: open and not cleared.
 * @param run The run.
 * @return The cells, one bit each.
 */
uint64_t TrialsRun_Choices(const TrialsRun *run) {
    return run->opened & ~run->cleared;
}

/**
 * The frontier of the climb: the highest floor with a room that takes the cursor, from 1.
 * @param run The run.
 * @return The floor.
 */
int TrialsRun_Frontier(const TrialsRun *run) {
    const uint64_t choices = TrialsRun_Choices(run);
    int floor = TrialsRoom_Floor(run->at);
    for (int i = 0; i < run->page.rooms; i++) {
        const TrialsRoomId id = run->page.room[i].id;
        if ((choices & bit_of(id)) != 0 && TrialsRoom_Floor(id) > floor) {
            floor = TrialsRoom_Floor(id);
        }
    }
    return floor;
}

/**
 * The floor the run counts up to.
 * @param run The run.
 * @return The floor, from 1.
 */
int TrialsRun_Counter(const TrialsRun *run) {
    const int frontier = TrialsRun_Frontier(run);
    return run->floor > frontier ? run->floor : frontier;
}

/**
 * Tells how a room shows. The one rule of the fog: what is open or cleared shows whole, the next TRIALS_SIGHT_FLOORS floors
 * over the frontier show dim, so forks and bosses are seen ahead, a room that a page turn left behind unwon is lost, and the
 * rest is hidden.
 * @param run The run, on its map.
 * @param id A room of the page of the run, of the one before or of a later one.
 * @return Its tier.
 */
TrialsSight TrialsRun_Sight(const TrialsRun *run, TrialsRoomId id) {
    const int ahead = TrialsRoom_Page(id) - run->page.number;
    if (ahead < 0) {
        return ahead == -1 && (run->passed & bit_of(id)) != 0 ? TRIALS_SIGHT_CLEARED : TRIALS_SIGHT_LOST;
    }
    if (ahead == 0 && (run->cleared & bit_of(id)) != 0) {
        return TRIALS_SIGHT_CLEARED;
    }
    if (ahead == 0 && (run->opened & bit_of(id)) != 0) {
        return TRIALS_SIGHT_OPEN;
    }
    return TrialsRoom_Floor(id) <= TrialsRun_Frontier(run) + TRIALS_SIGHT_FLOORS ? TRIALS_SIGHT_DIM : TRIALS_SIGHT_FOG;
}

/**
 * MAP: puts the cursor on an open room.
 * @param run The run.
 * @param id The room.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a shut or cleared room.
 */
int TrialsRun_Focus(TrialsRun *run, TrialsRoomId id) {
    if (run->phase != TRIALS_PHASE_MAP) {
        return MOTECH_ERR_CONTRACT;
    }
    if (TrialsPage_Room(&run->page, id) == nullptr || (TrialsRun_Choices(run) & bit_of(id)) == 0) {
        return MOTECH_ERR_INVALID;
    }
    run->at = id;
    return MOTECH_OK;
}

/**
 * MAP to MATCH: enters the room under the cursor.
 * @param run The run.
 * @return MOTECH_OK or a refusal.
 */
int TrialsRun_Enter(TrialsRun *run) {
    if (run->phase != TRIALS_PHASE_MAP || run->at == TRIALS_NO_ROOM || (TrialsRun_Choices(run) & bit_of(run->at)) == 0) {
        return MOTECH_ERR_CONTRACT;
    }
    run->phase = TRIALS_PHASE_MATCH;
    run->match++;
    return MOTECH_OK;
}

/**
 * The seed of the match in play, so the same run seed and the same choices start the same matches.
 * @param run The run.
 * @return The seed.
 */
uint64_t TrialsRun_MatchSeed(const TrialsRun *run) {
    MoTechRng rng;
    motech_rng_seed(&rng, run->seed, motech_rng_key("monkeywars.trials.match.1") + run->match);
    const uint64_t high = motech_rng_next_u32(&rng), low = motech_rng_next_u32(&rng);
    const uint64_t seed = high << 32U | low;
    return seed != 0 ? seed : 1; /* 0 stands for a match with no pinned seed */
}

/* ---- the weapons ------------------------------------------------------------------------------------------------- */

/**
 * Tells whether a weapon fits a slot, by the columns of the weapon chooser: slots 1 and 2 take the Mag 60, the Shotgun, the
 * Assault Rifle and the Minigun, slot 5 the Grenades, the Scorpion and the Napalm Gel, slots 3 and 4 every other one.
 * @param slot The slot.
 * @param weapon The weapon.
 * @return True when it is so.
 */
bool TrialsRun_Fits(int slot, int weapon) {
    /* The first and the last weapon of the first and of the last column of the chooser. */
    enum { MAIN_FIRST = 3, MAIN_LAST = 6, THROWN_FIRST = 10, THROWN_LAST = 12 };
    const bool main = weapon >= MAIN_FIRST && weapon <= MAIN_LAST, thrown = weapon >= THROWN_FIRST && weapon <= THROWN_LAST;
    const bool ranged = weapon > 0 && weapon < TRIALS_WEAPONS;
    switch (slot) {
    case 1:
    case 2:
        return main;
    case 3:
    case 4:
        return ranged && !main && !thrown;
    case 5:
        return thrown;
    default:
        return false;
    }
}

/**
 * Tells whether a seat may carry a weapon: its own two, and every weapon of the arsenal.
 * @param run The run.
 * @param seat The seat of the run.
 * @param weapon The weapon.
 * @return True when it is so.
 */
bool TrialsRun_Owns(const TrialsRun *run, int seat, int weapon) {
    if (seat < 0 || seat >= run->seats) {
        return false;
    }
    if (weapon < 0 || weapon >= TRIALS_WEAPONS) {
        return false;
    }
    const TrialsKit *kit = &run->seat[seat].kit;
    const bool won = !kit->fixed && ((unsigned)run->arsenal >> (unsigned)weapon & 1U) != 0;
    return weapon == kit->melee || weapon == kit->ranged || won;
}

/**
 * MAP: gives a seat the weapons that were chosen for it.
 * @param run The run.
 * @param seat The seat, not one with fixed weapons.
 * @param weapon The six slots. Slot 0 is the melee weapon.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a weapon that is not owned, stands twice or does not fit its slot.
 */
int TrialsRun_Arm(TrialsRun *run, int seat, const int8_t weapon[TRIALS_WEAPON_SLOTS]) {
    if (run->phase != TRIALS_PHASE_MAP) {
        return MOTECH_ERR_CONTRACT;
    }
    if (seat < 0 || seat >= run->seats) {
        return MOTECH_ERR_INVALID;
    }
    if (run->seat[seat].kit.fixed || weapon[0] != run->seat[seat].kit.melee) {
        return MOTECH_ERR_INVALID;
    }
    for (int slot = 1; slot < TRIALS_WEAPON_SLOTS; slot++) {
        if (weapon[slot] == TRIALS_NO_WEAPON) {
            continue;
        }
        if (!TrialsRun_Fits(slot, weapon[slot]) || !TrialsRun_Owns(run, seat, weapon[slot])) {
            return MOTECH_ERR_INVALID;
        }
        for (int before = 1; before < slot; before++) {
            if (weapon[before] == weapon[slot]) {
                return MOTECH_ERR_INVALID;
            }
        }
    }
    memcpy(run->seat[seat].weapon, weapon, sizeof run->seat[seat].weapon);
    return MOTECH_OK;
}

/* ---- the bag ----------------------------------------------------------------------------------------------------- */

/**
 * Counts the items of the first kinds that hold a place in the bag. What the match in play uses has left it.
 * @param run The run.
 * @param kinds How many kinds to count.
 * @return The items.
 */
static int kept(const TrialsRun *run, int kinds) {
    int count = 0;
    for (int item = 0; item < kinds; item++) {
        const int used = run->phase == TRIALS_PHASE_MATCH ? TrialsRun_Brings(run, (TrialsItem)item) : 0;
        count += run->bag[item] - used;
    }
    return count;
}

/**
 * Counts the free places of the TRIALS_BAG_PLACES in the bag of an endless run. During a match, what it uses has left its
 * place.
 * @param run The run.
 * @return The places, below 0 for a bag that holds too much.
 */
int TrialsRun_Places(const TrialsRun *run) {
    return TRIALS_BAG_PLACES - kept(run, TRIALS_ITEMS);
}

/**
 * Puts an item in the bag. One more than the bag holds is lost.
 * @param run The run.
 * @param item The item.
 * @return False for a lost one.
 */
static bool pack_item(TrialsRun *run, TrialsItem item) {
    const bool full = run->provider->endless && TrialsRun_Places(run) <= 0;
    if (full || run->bag[item] >= TRIALS_ITEMS_MOST) {
        return false;
    }
    run->bag[item]++;
    return true;
}

/**
 * MATCH: tells whether the players of an endless run can pick an item up: a place is free, and a lifeline is not the third
 * one.
 * @param run The run.
 * @param item The item.
 * @return True when it is so.
 */
bool TrialsRun_CanPick(const TrialsRun *run, TrialsItem item) {
    if (run->phase != TRIALS_PHASE_MATCH || !run->provider->endless) {
        return false;
    }
    if (item < 0 || item >= TRIALS_ITEMS || TrialsRun_Places(run) <= 0) {
        return false;
    }
    return item >= TRIALS_LIFELINES || kept(run, TRIALS_LIFELINES) < TRIALS_LIFELINES_MOST;
}

/**
 * MATCH: puts an item found in the arena into the bag.
 * @param run The run.
 * @param item The item.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when TrialsRun_CanPick is false.
 */
int TrialsRun_Pick(TrialsRun *run, TrialsItem item) {
    return TrialsRun_CanPick(run, item) && pack_item(run, item) ? MOTECH_OK : MOTECH_ERR_CONTRACT;
}

/**
 * MATCH: draws whether a drop of the arena is an item to carry. One of TRIALS_DROP_SHARE is, of any kind that can be picked
 * up now.
 * @param run The run.
 * @param number How many drops of this match were drawn before, so each one has a draw of its own.
 * @return The item, or TRIALS_NO_ITEM for a plain drop, as every one is outside an endless run.
 */
TrialsItem TrialsRun_DrawDrop(const TrialsRun *run, uint32_t number) {
    TrialsItem pool[TRIALS_ITEMS];
    int count = 0;
    MoTechRng rng;

    for (int item = 0; item < TRIALS_ITEMS; item++) {
        if (TrialsRun_CanPick(run, (TrialsItem)item)) {
            pool[count++] = (TrialsItem)item;
        }
    }
    if (count == 0) {
        return TRIALS_NO_ITEM;
    }
    motech_rng_seed(&rng, TrialsRun_MatchSeed(run), motech_rng_key("monkeywars.trials.drop.1") + number);
    return draw(&rng, TRIALS_DROP_SHARE) == 0 ? pool[draw(&rng, count)] : TRIALS_NO_ITEM;
}

/**
 * MAP: tells whether an item can be used now: one is left that is not brought yet, and a reroll needs a map that rerolls. A
 * match takes one ally and one supply.
 * @param run The run.
 * @param item The item.
 * @return True when it is so.
 */
bool TrialsRun_CanUse(const TrialsRun *run, TrialsItem item) {
    if (item < 0 || item >= TRIALS_ITEMS) {
        return false;
    }
    if (run->phase != TRIALS_PHASE_MAP || run->bag[item] <= run->brought[item]) {
        return false;
    }
    if (item == TRIALS_ITEM_REROLL) {
        return run->provider->rerolls;
    }
    return item >= TRIALS_LIFELINES || run->brought[item] == 0;
}

/**
 * Rerolls the open rooms of the page.
 * @param run The run.
 * @return MOTECH_OK, or the refusal of the new page, which changes nothing.
 */
static int reroll(TrialsRun *run) {
    const TrialsRerolls before = run->rerolls;
    const uint64_t choices = TrialsRun_Choices(run);
    for (unsigned cell = 0; cell < TRIALS_CELLS; cell++) {
        if ((choices >> cell & 1U) != 0) {
            run->rerolls.count[cell]++;
        }
    }
    const int status = TrialsRun_LoadPage(run, run->page.number);
    if (status != MOTECH_OK) {
        run->rerolls = before;
    }
    return status;
}

/**
 * MAP: uses an item. A reroll works at once: every open room that is not cleared gets a new arena, new bots and a new reward
 * and keeps its links. Any other item is brought along to the next match.
 * @param run The run.
 * @param item The item.
 * @return MOTECH_OK, MOTECH_ERR_CONTRACT when TrialsRun_CanUse is false, or the refusal of the new page, which changes
 *        nothing.
 */
int TrialsRun_Use(TrialsRun *run, TrialsItem item) {
    if (!TrialsRun_CanUse(run, item)) {
        return MOTECH_ERR_CONTRACT;
    }
    if (item != TRIALS_ITEM_REROLL) {
        run->brought[item]++;
        return MOTECH_OK;
    }
    const int status = reroll(run);
    if (status == MOTECH_OK) {
        run->bag[item]--;
    }
    return status;
}

/**
 * MAP: takes back one of an item that is brought along. A reroll has worked at once, so there is none to take back.
 * @param run The run.
 * @param item The item.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when none is brought or off the map, which changes nothing.
 */
int TrialsRun_TakeBack(TrialsRun *run, TrialsItem item) {
    const bool known = item >= 0 && item < TRIALS_ITEMS;
    const bool brought = known && run->brought[item] > 0;
    if (run->phase != TRIALS_PHASE_MAP || !brought) {
        return MOTECH_ERR_CONTRACT;
    }
    run->brought[item]--;
    return MOTECH_OK;
}

/**
 * Tells how many of an item the room under the cursor uses. An ally stays in the bag for a room of Frag Tag, where everyone
 * plays alone, and for one with no seat left.
 * @param run The run.
 * @param item The item.
 * @return How many.
 */
int TrialsRun_Brings(const TrialsRun *run, TrialsItem item) {
    const TrialsRoom *room = TrialsPage_Room(&run->page, run->at);
    if (item < 0 || item >= TRIALS_ITEMS || room == nullptr) {
        return 0;
    }
    if (item == TRIALS_ITEM_ALLY) {
        const int seated = run->seats + room->bots + (TrialsKind_HasBoss(room->kind) ? 1 : 0);
        if (room->mode == TRIALS_FRAG_TAG || seated >= MATCH_SEATS) {
            return 0;
        }
    }
    return run->brought[item];
}

/**
 * Takes what the match used out of the bag. What it had no use for stays there.
 * @param run The run, on the room of the match.
 */
static void use_brought(TrialsRun *run) {
    for (int item = 0; item < TRIALS_ITEMS; item++) {
        run->bag[item] = (uint8_t)(run->bag[item] - TrialsRun_Brings(run, (TrialsItem)item));
    }
    memset(run->brought, 0, sizeof run->brought);
}

/* ---- the result -------------------------------------------------------------------------------------------------- */

/**
 * Gives a weapon nobody has yet to every seat that can carry one.
 * @param run The run.
 * @return False when there is no such weapon or no such seat.
 */
static bool give_weapon(TrialsRun *run) {
    MoTechRng rng = reward_stream(run, "monkeywars.trials.offer.1");
    int pool[TRIALS_WEAPONS], count = 0;
    bool carries = false;

    for (int i = 0; i < run->seats; i++) {
        carries = carries || !run->seat[i].kit.fixed;
    }
    for (int weapon = 1; weapon < TRIALS_WEAPONS && carries; weapon++) {
        bool held = false;
        for (int i = 0; i < run->seats; i++) {
            held = held || TrialsRun_Owns(run, i, weapon);
        }
        if (!held) {
            pool[count++] = weapon;
        }
    }
    if (count == 0) {
        return false;
    }
    const int weapon = pool[draw(&rng, count)];
    run->arsenal = (uint16_t)(run->arsenal | 1U << (unsigned)weapon);
    for (int i = 0; i < run->seats; i++) {
        if (!run->seat[i].kit.fixed) {
            carry(&run->seat[i], weapon);
        }
    }
    run->spoils.reward = TRIALS_REWARD_WEAPON;
    run->spoils.weapon = (int8_t)weapon;
    return true;
}

/**
 * Gives a lifeline, or health when the run carries as many as it can. A full bag takes neither.
 * @param run The run.
 */
static void give_lifeline(TrialsRun *run) {
    MoTechRng rng = reward_stream(run, "monkeywars.trials.offer.1");
    /* A map that does not reroll gives no reroll. */
    const int kinds = run->provider->rerolls ? TRIALS_LIFELINES : TRIALS_ITEM_REROLL;
    TrialsItem item = (TrialsItem)(draw(&rng, kinds));
    if (kept(run, TRIALS_LIFELINES) >= TRIALS_LIFELINES_MOST) {
        item = TRIALS_ITEM_ULTRA_HEALTH;
    }
    if (pack_item(run, item)) {
        run->spoils.reward = TRIALS_REWARD_LIFELINE;
        run->spoils.item = item;
    }
}

/**
 * Gives the reward a room names.
 * @param run The run.
 * @param reward The reward.
 */
static void give_named(TrialsRun *run, TrialsReward reward) {
    switch (reward) {
    case TRIALS_REWARD_WEAPON:
        if (!give_weapon(run)) {
            give_lifeline(run);
        }
        break;
    case TRIALS_REWARD_LIFE:
        if (run->lives >= TRIALS_LIVES_MOST) {
            give_lifeline(run);
            break;
        }
        run->lives++;
        run->spoils.reward = TRIALS_REWARD_LIFE;
        break;
    case TRIALS_REWARD_LIFELINE:
        give_lifeline(run);
        break;
    case TRIALS_REWARD_NONE:
        break;
    }
}

/**
 * Gives the reward of a won room, and its ammunition when the bag still has a place for it.
 * @param run The run.
 * @param reward The reward the room names.
 */
static void give_reward(TrialsRun *run, TrialsReward reward) {
    MoTechRng rng = reward_stream(run, "monkeywars.trials.ammunition.1");
    const TrialsItem ammunition = (TrialsItem)(TRIALS_ITEM_BULLETS + draw(&rng, 3));
    run->spoils = (TrialsSpoils){.weapon = TRIALS_NO_WEAPON, .ammunition = TRIALS_NO_ITEM};
    give_named(run, reward);
    if (pack_item(run, ammunition)) {
        run->spoils.ammunition = ammunition;
    }
}

/**
 * Opens the rooms a won room leads to, and turns the page when one of them stands on the next.
 * @param run The run.
 * @param room The won room, which the page turn replaces.
 * @return MOTECH_OK or the refusal of the next page.
 */
static int open_rooms(TrialsRun *run, const TrialsRoom *room) {
    uint64_t here = 0, ahead = 0;
    for (int i = 0; i < room->opens; i++) {
        uint64_t *page = TrialsRoom_Page(room->open[i]) == run->page.number ? &here : &ahead;
        *page |= bit_of(room->open[i]);
    }
    run->opened |= here;
    run->cleared |= bit_of(run->at);
    if (ahead == 0) {
        return MOTECH_OK;
    }
    const TrialsRerolls before = run->rerolls;
    run->rerolls = (TrialsRerolls){0};
    const int status = TrialsRun_LoadPage(run, run->page.number + 1);
    if (status != MOTECH_OK) {
        run->rerolls = before;
        return status;
    }
    run->passed = run->cleared;
    run->opened = ahead;
    run->cleared = 0;
    return MOTECH_OK;
}

/**
 * MATCH: takes the result and uses up what was brought. A win scores, opens the rooms of its links and gives the reward of the
 * room and one pack of ammunition. A reward the players have no use for, such as a third lifeline, turns into health. An item
 * that finds no place in the bag is lost, and the ammunition takes its place after the reward. When a won room opens a room of the next page, the page turns and the rooms left behind close. A loss takes one life. The room
 * stays open, so the players try it again or take another one.
 * @param run The run.
 * @param result How the match ended.
 * @return MOTECH_OK or a refusal.
 */
int TrialsRun_Finish(TrialsRun *run, const TrialsResult *result) {
    const TrialsRoom *won = TrialsPage_Room(&run->page, run->at);
    if (run->phase != TRIALS_PHASE_MATCH || won == nullptr) {
        return MOTECH_ERR_CONTRACT;
    }
    const TrialsRoom room = *won; /* a page turn replaces the page it stands on */
    use_brought(run);
    run->phase = TRIALS_PHASE_MAP;
    if (!result->won) {
        run->spoils = (TrialsSpoils){.weapon = TRIALS_NO_WEAPON};
        run->lives--;
        if (run->lives <= 0) {
            run->phase = TRIALS_PHASE_OVER;
        }
        return MOTECH_OK;
    }
    run->score += TrialsRun_Points(run, &room, result->seconds_left);
    run->wins++;
    run->floor = TrialsRoom_Floor(room.id) > run->floor ? TrialsRoom_Floor(room.id) : run->floor;
    give_reward(run, room.reward);
    if (room.finish) {
        run->cleared |= bit_of(room.id);
        run->phase = TRIALS_PHASE_DONE;
        return MOTECH_OK;
    }
    const int status = open_rooms(run, &room);
    if (status == MOTECH_OK) {
        focus_opened(run, &room);
    }
    return status;
}

/**
 * MAP: gives the run up. It goes to OVER and its score counts.
 * @param run The run.
 * @return MOTECH_OK or a refusal.
 */
int TrialsRun_GiveUp(TrialsRun *run) {
    if (run->phase != TRIALS_PHASE_MAP) {
        return MOTECH_ERR_CONTRACT;
    }
    run->phase = TRIALS_PHASE_OVER;
    return MOTECH_OK;
}

/* ---- the score --------------------------------------------------------------------------------------------------- */

/**
 * The points of a won room: match 100, bonus 150, challenge 300, mini-boss 400, story boss 500, gate boss 1000, times the page
 * number plus one, plus one for each second left up to 300. A gate boss is a boss whose win turns the page or finishes the
 * graph.
 * @param run The run.
 * @param room The room.
 * @param seconds_left The seconds left on the clock.
 * @return The points.
 */
int64_t TrialsRun_Points(const TrialsRun *run, const TrialsRoom *room, int seconds_left) {
    static const int points[] = {[TRIALS_MATCH] = 100, [TRIALS_BONUS] = 150, [TRIALS_CHALLENGE] = 300, [TRIALS_BOSS] = 500,
                                 [TRIALS_MINI_BOSS] = 400};
    enum { GATE_POINTS = 1000 };
    int worth = points[room->kind];
    bool gate = room->finish;

    for (int i = 0; i < room->opens; i++) {
        gate = gate || TrialsRoom_Page(room->open[i]) != run->page.number;
    }
    if (room->kind == TRIALS_BOSS && gate) {
        worth = GATE_POINTS;
    }
    int seconds = seconds_left > 0 ? seconds_left : 0;
    seconds = seconds < SECONDS_MOST ? seconds : SECONDS_MOST;
    return (int64_t)worth * (run->page.number + 1) + seconds;
}

/**
 * Bronze from floor 6, silver from 12, gold from 24, platinum from 48. A finished authored graph gives gold.
 * @param floor The floor.
 * @param done Whether the map is finished.
 * @return The medal.
 */
TrialsMedal TrialsRun_Medal(int floor, bool done) {
    static const struct {
        int floor;
        TrialsMedal medal;
    } medals[] = {{48, TRIALS_PLATINUM}, {24, TRIALS_GOLD}, {12, TRIALS_SILVER}, {6, TRIALS_BRONZE}};
    TrialsMedal medal = TRIALS_NO_MEDAL;
    for (size_t i = sizeof medals / sizeof medals[0]; i-- > 0;) {
        if (floor >= medals[i].floor) {
            medal = medals[i].medal;
        }
    }
    return done && medal < TRIALS_GOLD ? TRIALS_GOLD : medal;
}
