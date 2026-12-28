/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The invariants the game code indexes the native tables by: counts, terminators, handler slots,
 * ids and neighbor indices. The real tables of the game library are read, nothing runs them. */
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SESSION_CALLBACKS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/WEAPON_RECORD.H"
#include "MENU/BUILD/DIALOGS.H"
#include "test_check.h"

#include <string.h>

enum {
    KINDS = 15,
    ACTION_STATES = 47,
    STAGES = 36,
    WEAPONS = 22,
    /* The rows the table holds. Three tiers of the 17 roster rows would make 51. */
    JOIN_NAMES = 50
};

struct JoinName {
    const char *name;
    int index;
};
struct ArenaCatalogueEntry {
    int key, other, reserved, value;
};

extern struct ActorKindOperations *g_actorTypeOperations[];
extern struct ActorTriggerOperations *g_actorTriggerDispatchTables[];
extern struct ResultsOptionEntry g_trialCatalogueStages[STAGES];
extern struct ArenaCatalogueEntry g_scenarioCatalogueWidgetPairs[];
extern WeaponRecord *g_weaponInfoByType[];
extern struct JoinName g_joinPlayerNamesDefault[];
extern FrontendVideoDimensions g_frontendRegionVideoModes[2][5];
void check_video_modes(void);

static void check_dialog(const MenuBuildDefinition *dialog, int count) {
    Test_Check(dialog->count == count && dialog->items != nullptr && dialog->draw != nullptr,
               "a dialog has its rows");
    for (int i = 0; i < count; ++i) {
        Test_Check(dialog->items[i].draw != nullptr, "every row draws");
        Test_Check(dialog->items[i].resource != 0, "every row has a resource");
    }
}

static void check_dialogs(void) {
    const MenuBuildDefinition *death[] = {
        &g_playerDeathDialogSlotFirst, &g_playerDeathDialogSlotSecond,
        &g_playerDeathDialogSlotThird, &g_playerDeathDialogSlotFourth};

    for (size_t i = 0; i < 4; ++i) {
        check_dialog(death[i], 3);
        Test_Check(death[i]->items[2].confirm != nullptr, "a dead player can respawn");
        Test_Check(death[i]->items[1].update != nullptr, "the line of a death is written while the dialog is up");
    }
    check_dialog(&g_playerRespawnCountDialog_de, 3);
    Test_Check(g_playerRespawnCountDialog_de.items[1].confirm != nullptr &&
                   g_playerRespawnCountDialog_de.items[2].confirm != nullptr,
               "both answers of the question act");
    check_dialog(&g_playerRespawnDialog, 2);
    Test_Check(g_playerRespawnDialog.hold != nullptr, "the timed dialog ends by itself");
}

static void check_dispatch(void) {
    /* The modes with nothing to do at a step, one bit for each mode. Modes 15, 18 and 19 are not in use. */
    const unsigned idle = 1U << 15U | 1U << 18U | 1U << 19U;
    const unsigned no_start = idle | 1U << 2U | 1U << 6U | 1U << 20U;
    const unsigned no_update = idle | 1U << 8U | 1U << 13U | 1U << 14U;
    const unsigned no_draw = idle | 1U << 6U | 1U << 20U;
    for (unsigned i = 0; i < 21; ++i) {
        const struct SessionCallbacks *mode = &g_sessionCallbacks[i];
        Test_Check((mode->initialize == nullptr) == ((no_start >> i & 1U) != 0), "the modes that start with work");
        Test_Check((mode->update == nullptr) == ((no_update >> i & 1U) != 0), "the modes that update");
        Test_Check((mode->draw == nullptr) == ((no_draw >> i & 1U) != 0), "the modes that draw");
    }
    for (int kind = 0; kind < KINDS; ++kind) {
        const bool filled = kind == 2 || kind == 3 || kind == 4 || kind == 6 || kind == 7 ||
                            kind == 9 || kind == 10;
        Test_Check((g_actorTypeOperations[kind] != nullptr) == filled,
                   "the actor kinds with operations");
        Test_Check(g_actorTriggerDispatchTables[kind] != nullptr,
                   "every actor kind has a trigger table");
    }
    for (int i = 0; i < ACTION_STATES; ++i) {
        const struct ActionState *base = &g_playerActionStateHandlers[i];
        const struct ActionState *special = &g_playerSpecialAnimationTable[i];
        Test_Check(base->collisionInfo && special->collisionInfo, "every state collides");
        const bool still = (i >= 18 && i <= 20) || i == 16 || i == 34 || i == 45;
        Test_Check((base->update == nullptr) == still, "six states have no update");
        Test_Check((base->update == nullptr) == (special->update == nullptr) &&
                       base->timing[0] == special->timing[0],
                   "the special table lines up with the base states");
    }
    for (int i = 0; i < 40; ++i) {
        Test_Check(g_actorBehaviorDispatchModes[i] >= 0 && g_actorBehaviorDispatchModes[i] <= 8,
                   "a known mode");
    }
    for (int i = 0; i < 14; ++i) {
        const AiBehaviourEntry *entry = &g_playerDefaultBehaviorTable.entries[i];
        Test_Check(entry->id == i && entry->enter && entry->update,
                   "the behaviors are numbered in order");
    }
    Test_Check(g_playerDefaultBehaviorTable.entries[14].id == -1, "the behavior list ends");
}

/* Every neighbor is a stage or none, and every stage can be reached from the first. */
static void check_stages(void) {
    bool reached[STAGES] = {true};
    int queue[STAGES] = {0};
    int head = 0, tail = 1;

    for (int i = 0; i < STAGES; ++i) {
        for (int side = 0; side < 4; ++side) {
            const s32 next = g_trialCatalogueStages[i].neighbors[side];
            Test_Check(next >= -1 && next < STAGES && next != i,
                       "a neighbor is another stage or none");
        }
    }
    while (head < tail) {
        const int at = queue[head++];
        for (int side = 0; side < 4; ++side) {
            const s32 next = g_trialCatalogueStages[at].neighbors[side];
            if (next >= 0 && !reached[next]) {
                reached[next] = true;
                queue[tail++] = next;
            }
        }
    }
    Test_Check(tail == STAGES, "the cursor reaches every stage");
}

static void check_catalogues(void) {
    for (int i = 0; i < STAGES; ++i) {
        Test_Check(g_scenarioCatalogueWidgetPairs[i].value == i,
                   "an arena row carries its own index");
    }
    for (int i = STAGES; i < STAGES + 4; ++i) {
        Test_Check(g_scenarioCatalogueWidgetPairs[i].other == -1, "a heading row has no pair");
    }
    for (int i = 0; i < WEAPONS; ++i) {
        const WeaponRecord *weapon = g_weaponInfoByType[i];
        Test_Check(weapon && weapon->name && weapon->states, "every weapon type has a record");
    }
    for (int i = 0; i < JOIN_NAMES; ++i) {
        const char *name = g_joinPlayerNamesDefault[i].name;
        Test_Check(name && name[0] && strlen(name) < sizeof g_joinRequestEntries[0].name,
                   "a bot name fits a join request whole");
    }
    for (int i = 0; i < 3; ++i) {
        Test_Check(g_joinRequestEntries[i].id == -1, "no request waits at boot");
    }
}

static void check_video(void) {
    check_video_modes();
    for (int region = 0; region < 2; ++region) {
        bool ended = false;
        for (int i = 0; i < 5; ++i) {
            const FrontendVideoDimensions *mode = &g_frontendRegionVideoModes[region][i];
            if (mode->width == 0) {
                ended = true;
                Test_Check(mode->height == 0, "an end row is empty");
            } else {
                Test_Check(!ended && mode->width > 0 && mode->height > 0, "the sizes come first");
            }
        }
        Test_Check(ended, "every region list ends");
    }
}

int main(void) {
    check_dialogs();
    check_dispatch();
    check_stages();
    check_catalogues();
    check_video();
    return 0;
}
