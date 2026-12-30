/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The career counters in the local profile. See PORT/CAREER.H.
 */
#include "PORT/CAREER.H"

#include <ctype.h>

#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/FIGHTER_SEAT.H"
#include "TYPES.H"
#include "assets/pack_cast.h"
#include "motech/status.h"
#include "qcommon/com_format.h"

extern struct ResultsHeadingCharacter g_resultCharacterHeadings[];

/** The game the counters stand under, the one of the port. */
static const char k_port[] = "monkeywars";
/** The rows of the heading table, its last one, the mites, who have no number of their own there, and where a row keeps the number. */
enum { HEADING_ROWS = 17, HEADING_MITES = HEADING_ROWS - 1, HEADING_NUMBER = 7 };
/** The last character number of the cartridge, and Turok, who stands on the page before the first match. */
enum { CARTRIDGE_LAST = 18, FIGHTER_TUROK = 1 };

/** The counters. */
static const char k_matches[] = "career.matches", k_wins[] = "career.wins", k_killed[] = "career.enemies_killed",
                  k_gibbed[] = "career.enemies_gibbed", k_snipes[] = "career.snipe_kills", k_monkeys[] = "career.monkeys_killed",
                  k_suicides[] = "career.suicides", k_shots[] = "career.shots_fired", k_hits[] = "career.shots_hit",
                  k_streak[] = "career.longest_killstreak";
/** The game has no chickens yet, so nothing adds to this one. */
static const char k_chickens[] = "career.chickens_killed";

/**
 * Names the counter of the matches with a fighter. A pack character is named by its pack and its id, since its number changes with the
 * packs that are installed.
 * @param number The number of the fighter.
 * @param out Receives the name.
 * @return False for a number that names nobody and for a name that is too long.
 */
static bool fighter_counter(int number, char out[MOTECH_ACHIEVEMENT_ID_BYTES]) {
    if (number >= 0 && number <= CARTRIDGE_LAST) {
        return Com_Format(out, MOTECH_ACHIEVEMENT_ID_BYTES, "career.fighter.%d", number);
    }
    const char *name = Pack_CastName(number);
    return name != nullptr && Com_Format(out, MOTECH_ACHIEVEMENT_ID_BYTES, "career.fighter.%s", name);
}

/**
 * Takes a count of the game, which never goes below 0.
 * @param count The count.
 * @return The count.
 */
static uint32_t whole(int count) {
    return count > 0 ? (uint32_t)count : 0u;
}

/**
 * Adds a finished match to the counters.
 * @param all The profile.
 * @param player The seat.
 * @param won The player won the match.
 * @return MOTECH_OK or the first refusal.
 */
int Career_AddMatch(MoTechAchievements *all, int player, bool won) {
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
    const CareerTally *tally = &record->career;
    char fighter[MOTECH_ACHIEVEMENT_ID_BYTES];
    const struct {
        const char *counter;
        uint32_t by;
    } counts[] = {{k_matches, 1u},
                  {k_wins, won ? 1u : 0u},
                  {k_killed, tally->killed},
                  {k_gibbed, tally->gibbed},
                  {k_monkeys, tally->monkeys},
                  {k_snipes, whole(record->rewardStatistic)},
                  {k_suicides, whole(record->total)},
                  {k_shots, whole(g_playerCountedShots[player])},
                  {k_hits, whole(g_playerHitCounts[player])}};
    int first = MOTECH_OK;
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        const int status = motech_achievement_count(all, k_port, counts[i].counter, counts[i].by);
        first = first == MOTECH_OK ? status : first;
    }
    const int longest = motech_achievement_report(all, k_port, k_streak, tally->longest);
    first = first == MOTECH_OK ? longest : first;
    const int counted = fighter_counter(Fighter_Number(record), fighter) ? motech_achievement_count(all, k_port, fighter, 1u)
                                                                         : MOTECH_ERR_INVALID;
    return first == MOTECH_OK ? counted : first;
}

/**
 * Takes a fighter when it has more matches than the one before.
 * @param all The profile.
 * @param number The fighter.
 * @param out The counters, whose fighter it may take.
 */
static void take_fighter(const MoTechAchievements *all, int number, HonorsCareer *out) {
    char counter[MOTECH_ACHIEVEMENT_ID_BYTES];
    const uint32_t matches = fighter_counter(number, counter) ? motech_achievement_counter(all, k_port, counter) : 0u;
    if (matches > out->fighter_matches) {
        out->fighter = number;
        out->fighter_matches = matches;
    }
}

/**
 * Finds the name of a fighter of the cartridge.
 * @param number The fighter.
 * @return The name.
 */
static const char *cartridge_name(int number) {
    int row = 0;
    while (row < HEADING_MITES && g_resultCharacterHeadings[row].parameters[HEADING_NUMBER] != number) {
        row++;
    }
    return *(const char *const *)g_resultCharacterHeadings[row].name;
}

/**
 * Names a fighter in capitals.
 * @param number The fighter.
 * @param out Receives the name.
 */
static void name_fighter(int number, char out[HONORS_NAME_BYTES]) {
    const Pack_Character *character = number >= PACK_CHARACTER_FIRST ? Pack_CastByNumber(number) : nullptr;
    const char *name = character != nullptr ? character->title : cartridge_name(number);
    Com_Text(out, HONORS_NAME_BYTES, "%s", name);
    for (char *at = out; *at != '\0'; at++) {
        *at = (char)toupper((unsigned char)*at);
    }
}

/**
 * Reads the counters and the most played fighter. A pack character that no menu offers now is passed over.
 * @param all The profile, or nullptr.
 * @param out Receives them.
 */
void Career_Read(const MoTechAchievements *all, HonorsCareer *out) {
    *out = (HonorsCareer){.matches = motech_achievement_counter(all, k_port, k_matches),
                          .wins = motech_achievement_counter(all, k_port, k_wins),
                          .killed = motech_achievement_counter(all, k_port, k_killed),
                          .gibbed = motech_achievement_counter(all, k_port, k_gibbed),
                          .snipes = motech_achievement_counter(all, k_port, k_snipes),
                          .monkeys = motech_achievement_counter(all, k_port, k_monkeys),
                          .chickens = motech_achievement_counter(all, k_port, k_chickens),
                          .suicides = motech_achievement_counter(all, k_port, k_suicides),
                          .streak = motech_achievement_counter(all, k_port, k_streak),
                          .shots = motech_achievement_counter(all, k_port, k_shots),
                          .hits = motech_achievement_counter(all, k_port, k_hits),
                          .fighter = FIGHTER_TUROK};
    for (int number = 0; number <= CARTRIDGE_LAST; number++) {
        take_fighter(all, number, out);
    }
    for (size_t i = 0; i < Pack_CastCount(); i++) {
        if (Pack_CharacterOffered(Pack_CastAt(i))) {
            take_fighter(all, PACK_CHARACTER_FIRST + (int)i, out);
        }
    }
    name_fighter(out->fighter, out->fighter_name);
}
