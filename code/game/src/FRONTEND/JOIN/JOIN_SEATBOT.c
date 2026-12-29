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

bool Join_PlaysTier(s32 id, s32 tier) {
    if (id < 0 || tier < 0 || tier >= JOIN_TIERS) {
        return false;
    }
    return id >= PACK_CHARACTER_FIRST ? Pack_CastByNumber((int)id) != nullptr
                                      : g_rewardItemTiers[tier * JOIN_TABLE_MODELS + Join_FindJoinModelIndex(tier, id)].id == id;
}

int Join_SeatBot(s32 row, s32 id, s32 tier) {
    if (row < 0 || row >= JOIN_REQUESTS || !Join_PlaysTier(id, tier)) {
        return MOTECH_ERR_INVALID;
    }
    const char *name = id >= PACK_CHARACTER_FIRST
                           ? Pack_CastByNumber((int)id)->title
                           : g_rewardItemTiers[tier * JOIN_TABLE_MODELS + Join_FindJoinModelIndex(tier, id)].text[g_gameSettings.language];
    struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[row];
    entry->id = id;
    entry->variant = tier;
    entry->variantC = tier;
    Com_Text(entry->name, sizeof entry->name, "%s", name);
    return MOTECH_OK;
}
