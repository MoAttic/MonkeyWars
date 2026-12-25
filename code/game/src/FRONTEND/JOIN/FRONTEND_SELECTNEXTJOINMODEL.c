#include <stdio.h>

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "../../MENU/SELECTION/SELECT_EVENTS.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/select_state.h"

/** Join requests a match setup seats. */
static constexpr int JOIN_REQUEST_COUNT = 3;

/**
 * Reads the join request the open join screen edits.
 * @return Request index, or -1 when the select state names no request.
 */
static int join_edit_row(void) {
    const int row = UI_SelectStateGet()->bot;

    return row >= 0 && row < JOIN_REQUEST_COUNT ? row : -1;
}

/**
 * Seats the table entry of one tier and model into one join request.
 * @param row Join request index.
 * @param variant Tier row of the table.
 * @param model Table entry index of the model within the tier.
 */
static void join_seat_model(int row, s32 variant, s32 model) {
    const RewardTierRow *entry = &g_rewardItemTiers[variant * 17 + model];

    g_joinRequestEntries[row].variant = variant;
    g_joinRequestEntries[row].id = entry->id;
    (void)snprintf(g_joinRequestEntries[row].name, sizeof g_joinRequestEntries[row].name, "%s",
                   entry->text[g_gameSettings.language]);
    g_joinRequestEntries[row].variantC = variant;
    Select_PlayCue(3713);
}

/**
 * Steps the model of the edited join request back, skipping empty table entries.
 * @return 0 on success, MOTECH_ERR_INVALID when the select state names no request.
 */
s32 Frontend_SelectPreviousJoinModel(void *unused0, void *unused1, void *unused2, s32 event) {
    const int row = join_edit_row();
    s32 variant;
    s32 model;
    s32 id;

    (void)unused0;
    (void)unused1;
    (void)unused2;
    (void)event;
    if (row < 0) {
        return MOTECH_ERR_INVALID;
    }
    variant = g_joinRequestEntries[row].variant;
    if (variant < 0 || variant >= 3) {
        return MOTECH_ERR_INVALID;
    }
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[row].id);
    do {
        variant--;
        if (variant < 0) {
            variant = 2;
            model--;
            if (model < 0) {
                model = 16;
            }
        }
        id = g_rewardItemTiers[variant * 17 + model].id;
    } while (id == -1);
    join_seat_model(row, variant, model);
    return 0;
}

/**
 * Steps the model of the edited join request forward, skipping empty table entries.
 * @return 0 on success, MOTECH_ERR_INVALID when the select state names no request.
 */
s32 Frontend_SelectNextJoinModel(void *unused0, void *unused1, void *unused2, s32 event) {
    const int row = join_edit_row();
    s32 variant;
    s32 model;
    s32 id;

    (void)unused0;
    (void)unused1;
    (void)unused2;
    (void)event;
    if (row < 0) {
        return MOTECH_ERR_INVALID;
    }
    variant = g_joinRequestEntries[row].variant;
    if (variant < 0 || variant >= 3) {
        return MOTECH_ERR_INVALID;
    }
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[row].id);
    do {
        variant++;
        if (variant >= 3) {
            variant = 0;
            model++;
            if (model >= 17) {
                model = 0;
            }
        }
        id = g_rewardItemTiers[variant * 17 + model].id;
    } while (id == -1);
    join_seat_model(row, variant, model);
    return 0;
}
