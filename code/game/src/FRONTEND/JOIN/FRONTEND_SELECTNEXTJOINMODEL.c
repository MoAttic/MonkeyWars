#include <string.h>
#include "PORT/STORAGE_VIEW.H"
#include "../../MENU/SELECTION/SELECT_EVENTS.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/select_state.h"

extern unsigned int g_rewardItemTiers[102];
#define g_rewardItemTiers STORAGE_VIEW(g_rewardItemTiers, struct TextEntry [][17])

/** Join requests a match setup seats. */
static constexpr int JOIN_REQUEST_COUNT = 3;

/**
 * Reads the join request the open join screen edits.
 * @return Request index, or -1 when the select state names no request.
 */
static int join_edit_row(void) {
    const int row = UI_SelectStateGet()->player;

    return row >= 0 && row < JOIN_REQUEST_COUNT ? row : -1;
}

/**
 * Seats the table entry of one tier and model into one join request.
 * @param row Join request index.
 * @param variant Tier row of the table.
 * @param id Table entry index of the model.
 */
static void join_seat_model(int row, s32 variant, s32 id) {
    g_joinRequestEntries[row].variant = variant;
    g_joinRequestEntries[row].id = id;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    strcpy(g_joinRequestEntries[row].name, (const char *)g_rewardItemTiers[variant][id].text[g_languageIndex]);
#else
    strcpy(g_joinRequestEntries[row].name, (const char *)((char *)(*((void **)(g_rewardItemTiers[variant][id].text)))));
#endif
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
        id = g_rewardItemTiers[variant][model].id;
    } while (id == -1);
    join_seat_model(row, variant, id);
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
        id = g_rewardItemTiers[variant][model].id;
    } while (id == -1);
    join_seat_model(row, variant, id);
    return 0;
}
