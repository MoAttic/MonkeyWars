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

/** The skins of a character the table has names for. */
static constexpr s32 JOIN_SKINS = 3;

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
 * Gives a bot of the next match the character, the tier and the skin somebody chose. It keeps its team. The bot goes by the name the
 * table has for its skin: a row of the table names the characters in one skin, whatever the tier.
 * @param row Join request, 0 to JOIN_REQUESTS - 1.
 * @param id Character number.
 * @param tier 0 to 2.
 * @param skin 0 to 2.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a row or a skin out of range or a character that does not play on the tier.
 */
int Join_SeatBot(s32 row, s32 id, s32 tier, s32 skin) {
    const bool known = row >= 0 && row < JOIN_REQUESTS, dressed = skin >= 0 && skin < JOIN_SKINS;
    if (!known || !dressed || !Join_PlaysTier(id, tier)) {
        return MOTECH_ERR_INVALID;
    }
    /* the characters stand in one order in every row */
    const char *name = id >= PACK_CHARACTER_FIRST
                           ? Pack_CastByNumber((int)id)->title
                           : g_rewardItemTiers[skin * JOIN_TABLE_MODELS + Join_FindJoinModelIndex(tier, id)].text[g_gameSettings.language];
    struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[row];
    entry->id = id;
    entry->variant = tier;
    entry->variantC = skin;
    Com_Text(entry->name, sizeof entry->name, "%s", name);
    return MOTECH_OK;
}
