#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "qcommon/com_format.h"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "assets/pack_cast.h"
#include "motech/status.h"

/** Table models of one tier. */
static constexpr s32 JOIN_TABLE_MODELS = 17;

/** Tiers of the table, the easiest first. */
static constexpr s32 JOIN_TIERS = 3;

/**
 * Tells whether a character plays as a bot of a tier.
 * @param id Character number.
 * @param tier 0 to 2, the easiest first.
 * @return True for a character the table or the cast has there.
 */
bool Join_PlaysTier(s32 id, s32 tier) {
    if (id < 0 || tier < 0 || tier >= JOIN_TIERS) {
        return false;
    }
    return id >= PACK_CHARACTER_FIRST ? Pack_CastByNumber((int)id) != nullptr
                                      : g_rewardItemTiers[tier * JOIN_TABLE_MODELS + Join_FindJoinModelIndex(tier, id)].id == id;
}

/**
 * Gives a bot of the next match the character and the tier somebody chose. It keeps its team. The bot wears the first costume of the
 * character and goes by its name, as the page that chose it shows. The other costumes of the table have names of their own, so the
 * costume of a hard Adon would put a Huntress into the match.
 * @param row Join request, 0 to JOIN_REQUESTS - 1.
 * @param id Character number.
 * @param tier 0 to 2.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a row out of range or a character that does not play on the tier.
 */
int Join_SeatBot(s32 row, s32 id, s32 tier) {
    if (row < 0 || row >= JOIN_REQUESTS || !Join_PlaysTier(id, tier)) {
        return MOTECH_ERR_INVALID;
    }
    /* The characters stand in one order in every tier, and the first tier has the names of the first costume. */
    const char *name = id >= PACK_CHARACTER_FIRST
                           ? Pack_CastByNumber((int)id)->title
                           : g_rewardItemTiers[Join_FindJoinModelIndex(tier, id)].text[g_gameSettings.language];
    struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[row];
    entry->id = id;
    entry->variant = tier;
    entry->variantC = 0;
    Com_Text(entry->name, sizeof entry->name, "%s", name);
    return MOTECH_OK;
}
