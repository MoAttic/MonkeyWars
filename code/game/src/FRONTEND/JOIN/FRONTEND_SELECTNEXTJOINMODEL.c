#include <stdio.h>

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/MENU_SOUND.H"
#include "qcommon/com_format.h"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "assets/pack_cast.h"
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

/** Table models of one tier. A model place from here up is a pack character, in the order of the cast. */
static constexpr s32 JOIN_TABLE_MODELS = 17;

/**
 * Counts the model places of one tier: the table models and the pack characters.
 * @return The count.
 */
static s32 join_places(void) {
    return JOIN_TABLE_MODELS + (s32)Pack_CastCount();
}

/**
 * Finds the model place of a request.
 * @param variant Tier row of the table.
 * @param id Character number of the request.
 * @return The place, the first one for a number that nothing names, such as a character of a pack that is gone.
 */
static s32 join_place(s32 variant, s32 id) {
    if (id < PACK_CHARACTER_FIRST) {
        return Join_FindJoinModelIndex(variant, id);
    }
    return id - PACK_CHARACTER_FIRST < (s32)Pack_CastCount() ? JOIN_TABLE_MODELS + id - PACK_CHARACTER_FIRST : 0;
}

/**
 * Reads the character number of a model place.
 * @param variant Tier row of the table.
 * @param place Model place.
 * @return The number, -1 for an empty table entry.
 */
static s32 join_place_id(s32 variant, s32 place) {
    return place >= JOIN_TABLE_MODELS ? PACK_CHARACTER_FIRST + place - JOIN_TABLE_MODELS
                                      : g_rewardItemTiers[variant * JOIN_TABLE_MODELS + place].id;
}

/**
 * Tells whether a model place holds nobody a bot can play: an empty table entry or a hidden pack character.
 * @param id Character number of the place.
 * @return True for a place the cursor steps over.
 */
static bool join_skips(s32 id) {
    const Pack_Character *pack = id >= PACK_CHARACTER_FIRST ? Pack_CastByNumber((int)id) : nullptr;
    const bool hidden = pack && pack->hidden;
    return hidden || id == -1;
}

/**
 * Seats one tier and model place into one join request.
 * @param row Join request index.
 * @param variant Tier row of the table.
 * @param place Model place within the tier.
 */
static void join_seat_model(int row, s32 variant, s32 place) {
    const char *name = place >= JOIN_TABLE_MODELS
                           ? Pack_CastAt((size_t)(place - JOIN_TABLE_MODELS))->title
                           : g_rewardItemTiers[variant * JOIN_TABLE_MODELS + place].text[g_gameSettings.language];

    g_joinRequestEntries[row].variant = variant;
    g_joinRequestEntries[row].id = join_place_id(variant, place);
    Com_Text(g_joinRequestEntries[row].name, sizeof g_joinRequestEntries[row].name, "%s", name);
    g_joinRequestEntries[row].variantC = variant;
    (void)G_MenuSound(MENU_ACT_MOVE, nullptr);
}

/**
 * Steps the model of the edited join request back, skipping empty table entries and hidden pack characters.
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
    model = join_place(variant, g_joinRequestEntries[row].id);
    do {
        variant--;
        if (variant < 0) {
            variant = 2;
            model--;
            if (model < 0) {
                model = join_places() - 1;
            }
        }
        id = join_place_id(variant, model);
    } while (join_skips(id));
    join_seat_model(row, variant, model);
    return 0;
}

/**
 * Steps the model of the edited join request forward, skipping empty table entries and hidden pack characters.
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
    model = join_place(variant, g_joinRequestEntries[row].id);
    do {
        variant++;
        if (variant >= 3) {
            variant = 0;
            model++;
            if (model >= join_places()) {
                model = 0;
            }
        }
        id = join_place_id(variant, model);
    } while (join_skips(id));
    join_seat_model(row, variant, model);
    return 0;
}
