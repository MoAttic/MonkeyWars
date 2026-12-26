/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The static tables of the game agree with each other and with their lookups. Each run paints the
 * mutable state the lookups sit beside with one byte, scans every table and digests what it read.
 * Two runs in fresh processes with different bytes give the same digest.
 *
 * These reads of the game take any index and are called here only in range:
 * Playerai_GetWeaponClassId, Playerai_GetWeaponFireMode and Playerai_GetWeaponAmmo (weapon),
 * Player_GetAmmoCapacity (class, only -1 is refused) and Credits_Line (past the last line). */
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_RANK_TITLES.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/AWARDS.H"
#include "PORT/CHEATS.H"
#include "PORT/QUICKMATCH.H"
#include "test_check.h"
#include "../test_text.h"

#include <math.h>
#include <stdint.h>
#include <string.h>
#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

typedef struct {
    int key, other, reserved, value;
} Arena;

/* The layout of an ammunition class of a weapon record: the ammunition slot it draws from and its
 * numbers. */
typedef struct {
    s16 slot, capacity, resource, cost;
} AmmoClassRow;

struct Cup {
    s32 index;
    s32 stages;
    u8 played[5];
};

extern Arena g_scenarioCatalogueWidgetPairs[];
extern s32 g_scenarioArenaSelectionTable[157];
extern s32 g_cupCategoryZeroArenaControls[], g_cupCategoryOneArenaControls[],
    g_cupCategoryTwoArenaControls[], g_cupCategoryThreeArenaControls[];
extern struct Cup g_scenarioCupProgress;
extern struct ResultsOptionEntry g_trialCatalogueStages[36];
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[];
extern u32 g_characterPortraitRecords[476];
extern int g_characterModelIds[19];
extern s32 g_playerSpecialModelIds[3];
extern int g_fragTagModelId;
extern int g_baseAmmoCapacities[AMMO_CLASS_COUNT];
extern void *g_slotSelectionTextReferenceShared1[29], *g_slotSelectionTextReferenceShared3[16];
extern void *g_characterPreviewTextReferenceShared1[12], *g_characterPreviewTextReferenceShared2,
    *g_characterPreviewTextReferenceShared3, *g_characterPreviewTextReferenceShared4,
    *g_characterPreviewTextReferenceShared5;
extern s32 g_barrelPrimaryFlagSoundTable[66], g_barrelSecondaryFlagSoundTable[16];

extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern void ScenarioSetup_SetCupCategory(s32 value);
extern void ScenarioSetup_SetCupStageCount(s32 value);
extern s32 ScenarioSetup_IsCupSelected(void);
extern s32 ScenarioSetup_IsCupComplete(void);
extern s32 Key_FindKeyIndex(s32 character);
extern s32 Key_FindCharacterPreviewRow(s32 key);
extern s32 Key_GetCharacterPreviewModel(s32 key);
extern void Join_ResetJoinRequestEntries(void);
extern s32 Join_CountUsedSlots(void);
extern s32 Join_ScoreJoinRequestEntries(void);
extern s32 Join_FindJoinModelIndex(s32 row, s32 id);
extern s32 Join_GetJoinRankThreshold(s32 column, s32 row);
extern int Player_GetAmmoCapacity(SharedPlayer *player, int ammoClass);
extern s16 Playerai_GetWeaponClassId(SharedPlayer *player, s32 weaponId);
extern char *Match_UpdateRankText(s32 index);

enum { ARENAS = 40, TRIALS = 36, ROSTER = 17, TIERS = 3, CHARACTER_NUMBERS = 19, CUPS = 4 };
enum { WEAPONS = WEAPON_COUNT };

static uint64_t digest;

static void mix_bytes(const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i) {
        digest = (digest ^ at[i]) * 0x100000001B3ULL;
    }
}

static void mix(int64_t value) {
    mix_bytes(&value, sizeof value);
}

static void mix_text(const char *text) {
    Test_Check(text != NULL && text[0] != '\0', "a table names its row");
    mix_bytes(text, strlen(text) + 1);
}

static void mix_float(f32 value) {
    Test_Check(isfinite(value), "a table number is finite");
    mix_bytes(&value, sizeof value);
}

static const char *slot_text(const void *slot) {
    return *(const char *const *)slot;
}

static void check_ammo_class(const void *weapon_class) {
    const AmmoClassRow *row = weapon_class;

    mix(row != NULL);
    if (row == NULL) {
        return;
    }
    Test_Check(row->slot >= 0 && row->slot < AMMO_CLASS_COUNT,
               "an ammunition class names an ammunition slot");
    Test_Check(row->capacity > 0 && row->cost > 0 && row->resource > 0,
               "an ammunition class has positive numbers");
    mix(row->slot);
    mix(row->capacity);
    mix(row->resource);
    mix(row->cost);
}

static void check_weapons(void) {
    static SharedPlayer player;

    _Static_assert(WEAPON_COUNT == 22, "the weapon table has one record per weapon flag");
    for (int i = 0; i < WEAPONS; ++i) {
        const WeaponRecord *weapon = g_weaponInfoByType[i];

        Test_Check(weapon != NULL && weapon == g_weaponInfoByType[0] + i,
                   "the weapon rows point at their records");
        mix_text(slot_text(weapon->name));
        for (int other = 0; other < i; ++other) {
            Test_Check(
                strcmp(slot_text(weapon->name), slot_text(g_weaponInfoByType[other]->name)) != 0,
                "weapon names differ");
            Test_Check(weapon->fields.model != g_weaponInfoByType[other]->fields.model,
                       "weapon models differ");
        }
        /* The sentry turret skips one model id, so its model id is no weapon flag. */
        const int model = WEAPON_MODEL_ID_BASE + i + (i == WEAPONS - 1);
        Test_Check(weapon->fields.model == model, "the model id of a weapon follows its row");
        Test_Check(Weapon_IndexOfModelId(weapon->fields.model) == (i == WEAPONS - 1 ? -1 : i),
                   "a model id gives back its weapon flag");
        Test_Check(weapon->fields.alternate == -1, "no weapon swaps to another slot");
        Test_Check(weapon->states != NULL, "a weapon has an animation table");
        mix(weapon->fields.model);
        mix(weapon->fields.resourceId);
        mix(weapon->fields.capacity);
        mix(weapon->fields.ammunition);
        mix(weapon->fields.alternate);
        mix(weapon->fields.angleIndex);
        mix(weapon->fields.idle);
        mix(weapon->fields.ready);
        mix(weapon->flags);
        mix_float(weapon->chargeRate);
        mix_float(weapon->angle);
        mix_float(weapon->bounds.handOffset.x);
        mix_float(weapon->bounds.handOffset.y);
        mix_float(weapon->bounds.handOffset.z);
        for (int bound = 0; bound < 4; ++bound) {
            mix_float(weapon->bounds.scopeBounds[bound]);
        }
        check_ammo_class(weapon->classes.weaponClass);
        check_ammo_class(weapon->classes.alternateClass);
        check_ammo_class(weapon->classes.thirdClass);
        for (int mode = 0; mode < 3; ++mode) {
            check_ammo_class(weapon->classes.computerClasses[mode]);
        }
        mix(weapon->update != NULL);
        mix(weapon->draw != NULL);
        for (int fire = 1; fire <= 2; ++fire) {
            player.weapon.behavior.fireMode = fire;
            const AmmoClassRow *row =
                fire == 1 ? weapon->classes.weaponClass : weapon->classes.alternateClass;
            const s16 slot = Playerai_GetWeaponClassId(&player, i);
            Test_Check(slot == (row != NULL ? row->slot : -1), "the class lookup reads the record");
            mix(slot);
        }
    }
    Test_Check(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE - 1) == -1,
               "an id below the weapons is no weapon");
    Test_Check(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE + WEAPON_COUNT) == -1,
               "an id above the weapons is none");
    g_gameSettings.controllerMode = 1;
    Test_Check(Player_GetAmmoCapacity(&player, -1) == 0, "no ammunition class holds nothing");
    /* A one player human adds the profile bonus of the first three classes to the base capacity. */
    g_localPlayerProfiles[0].bonus0 = 1;
    g_localPlayerProfiles[0].bonus1 = 2;
    g_localPlayerProfiles[0].bonus2 = 3;
    for (int computer = 0; computer <= 1; ++computer) {
        player.computerControlled = computer;
        for (int i = 0; i < AMMO_CLASS_COUNT; ++i) {
            const int capacity = Player_GetAmmoCapacity(&player, i);
            const int bonus = !computer && i < 3 ? i + 1 : 0;
            Test_Check(g_baseAmmoCapacities[i] > 0 && capacity == g_baseAmmoCapacities[i] + bonus,
                       "a one player game holds the base capacity and the bonus of a human");
            mix(capacity);
        }
    }
}

static int pickup_ids[64];
static int pickup_total;

static void check_header(const PickupHeader *head, int labelled) {
    for (int i = 0; i < pickup_total; ++i) {
        Test_Check(pickup_ids[i] != head->id, "a pickup id names one row of all the tables");
    }
    pickup_ids[pickup_total++] = head->id;
    Test_Check(head->id > 0 && head->sound >= 0 && head->event >= -1,
               "a pickup header has valid cues");
    Test_Check((head->label != NULL) == labelled, "a pickup has its message");
    if (labelled) {
        mix_text(head->label[0]);
    }
    mix(head->id);
    mix(head->sound);
    mix(head->event);
}

/* The finder of the row's table returns the row, and the other finders do not know its id. */
static void check_finders(s32 id, const void *row) {
    const void *found[] = {Pickup_FindPowerup(id), Pickup_FindWeapon(id), Pickup_FindHealth(id),
                           Pickup_FindLife(id),    Pickup_FindBundle(id), Pickup_FindTimed(id),
                           Pickup_FindSpecial(id)};
    int matches = 0;

    for (size_t i = 0; i < sizeof found / sizeof found[0]; ++i) {
        matches += found[i] != NULL;
        Test_Check(found[i] == NULL || found[i] == row, "a finder returns the row of the id");
    }
    Test_Check(matches == (row != NULL), "one finder knows a listed id and none an unlisted one");
    mix(matches);
}

static void check_pickups(void) {
    pickup_total = 0;
    for (int i = 0; i < PICKUP_POWERUP_COUNT; ++i) {
        const PickupPowerupRow *row = &g_pickupPowerupDefinitions[i];
        check_header(&row->head, 1);
        check_finders(row->head.id, row);
        Test_Check(row->slot >= 0 && row->slot < WEAPON_COUNT, "a powerup fills a weapon slot");
        const AmmoClassRow *ammo = g_weaponInfoByType[row->slot]->classes.weaponClass;
        Test_Check(ammo != NULL && ammo->slot == row->ammoSlot,
                   "a powerup grants the ammunition of its weapon");
        Test_Check(row->ammoCount > 0 && row->ammoCount <= g_baseAmmoCapacities[row->ammoSlot],
                   "a powerup grant fits the ammunition slot");
        Test_Check(row->apply != NULL, "a powerup has a handler");
        mix(row->slot);
        mix(row->ammoSlot);
        mix(row->ammoCount);
    }
    for (int i = 0; i < PICKUP_WEAPON_COUNT; ++i) {
        const PickupWeaponRow *row = &g_pickupWeaponDefinitions[i];
        check_header(&row->head, 1);
        check_finders(row->head.id, row);
        Test_Check(row->ammoSlot >= -1 && row->ammoSlot < AMMO_CLASS_COUNT && row->ammoCount > 0 &&
                       row->apply,
                   "an ammunition pickup names a class");
        mix(row->ammoSlot);
        mix(row->ammoCount);
    }
    for (int i = 0; i < PICKUP_HEALTH_COUNT; ++i) {
        const PickupHealthRow *row = &g_pickupHealthDefinitions[i];
        check_header(&row->head, 1);
        check_finders(row->head.id, row);
        Test_Check(row->amount > 0 && row->amount <= row->limit && row->apply,
                   "a health pickup fits its limit");
        mix(row->amount);
        mix(row->limit);
    }
    for (int i = 0; i < PICKUP_LIFE_COUNT; ++i) {
        const PickupLifeRow *row = &g_pickupLifeDefinitions[i];
        check_header(&row->head, 0);
        check_finders(row->head.id, row);
        Test_Check(row->points > 0 && row->points <= 100 && row->apply,
                   "a life pickup gives up to one life");
        mix(row->points);
    }
    for (int i = 0; i < PICKUP_BUNDLE_COUNT; ++i) {
        const PickupBundleRow *row = &g_pickupAmmoDefinitions[i];
        check_header(&row->head, 1);
        check_finders(row->head.id, row);
        Test_Check(row->apply && !row->ammo[0] && !row->ammo[1] && !row->ammo[2],
                   "an ammo pack starts empty");
    }
    for (int i = 0; i < PICKUP_TIMED_COUNT; ++i) {
        const PickupTimedRow *row = &g_pickupTimedDefinitions[i];
        check_header(&row->head, 1);
        check_finders(row->head.id, row);
        Test_Check(row->apply != NULL, "a timed pickup has a handler");
    }
    for (int i = 0; i < PICKUP_SPECIAL_COUNT; ++i) {
        const PickupSpecialRow *row = &g_pickupSpecialDefinitions[i];
        check_header(&row->head, 1);
        check_finders(row->head.id, row);
        Test_Check(row->apply != NULL, "a special pickup has a handler");
    }
    check_finders(-1, NULL);
    check_finders(0, NULL);
    check_finders(INT32_MAX, NULL);
}

static void check_characters(void) {
    const char *const last[] = {
        g_characterPreviewTextReferenceShared2, g_characterPreviewTextReferenceShared3,
        g_characterPreviewTextReferenceShared4, g_characterPreviewTextReferenceShared5};

    _Static_assert(sizeof g_frontendKeyEntries == ROSTER * sizeof g_frontendKeyEntries[0],
                   "seventeen characters");
    _Static_assert(sizeof g_characterPortraitRecords ==
                       ROSTER * sizeof(struct PlayerSettingsOptionRow),
                   "one portrait row per character");
    for (int i = 0; i < ROSTER; ++i) {
        const CharacterRosterRow *row = &g_frontendKeyEntries[i];
        struct PlayerSettingsOptionRow portrait;

        Test_Check(row->characterIndex >= 0 && row->characterIndex < CHARACTER_NUMBERS,
                   "a character has a model row");
        for (int other = 0; other < i; ++other) {
            Test_Check(row->key != g_frontendKeyEntries[other].key, "character keys differ");
            Test_Check(row->characterIndex != g_frontendKeyEntries[other].characterIndex,
                       "character numbers differ");
        }
        Test_Check(Key_FindKeyIndex(row->characterIndex) == i, "a character number finds its row");
        Test_Check(Key_FindCharacterPreviewRow(row->key) == i, "a character key finds its row");
        Test_Check(Key_GetCharacterPreviewModel(row->key) == row->characterIndex,
                   "a key gives its character");
        mix(row->key);
        mix(row->characterIndex);
        memcpy(&portrait, &g_characterPortraitRecords[(size_t)i * 28U], sizeof portrait);
        Test_Check(portrait.portrait > 0, "a character has a portrait");
        mix(portrait.portrait);
        for (int view = 0; view < 4; ++view) {
            mix_float(row->scale[view]);
            mix_float(row->rotationY[view]);
            mix_float(row->position[view].x);
            mix_float(row->position[view].y);
            mix_float(row->position[view].z);
            mix(row->flags[view]);
            mix_float(portrait.scale[view]);
            mix_float(portrait.distance[view]);
            mix_float(portrait.position[view].x);
            mix_float(portrait.position[view].y);
            mix_float(portrait.position[view].z);
            mix(portrait.light[view]);
        }
        const char *name = slot_text(g_resultCharacterHeadings[i].name);
        const char *preview = i < 11   ? g_characterPreviewTextReferenceShared1[i + 1]
                              : i < 15 ? last[i - 11]
                                       : NULL;
        mix_text(name);
        Test_Check(preview == NULL || strcmp(name, preview) == 0,
                   "the headings and the preview name a character alike");
        mix_bytes(g_resultCharacterHeadings[i].parameters,
                  sizeof g_resultCharacterHeadings[i].parameters);
    }
    for (int i = 0; i < CHARACTER_NUMBERS; ++i) {
        const int model = i < ROSTER ? g_characterModelIds[0] : g_playerSpecialModelIds[i - ROSTER];
        Test_Check(g_characterModelIds[i] == model,
                   "the special characters wear the special models");
        mix(g_characterModelIds[i]);
    }
    Test_Check(g_fragTagModelId == g_playerSpecialModelIds[2],
               "frag tag wears the third special model");
    /* The lookups answer row 0 for what the roster does not hold. */
    const s32 unknown[] = {INT32_MIN, -1, 15, 16, CHARACTER_NUMBERS, INT32_MAX};
    for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; ++i) {
        Test_Check(Key_FindKeyIndex(unknown[i]) == 0, "an unknown number reads row 0");
        Test_Check(Key_FindCharacterPreviewRow(unknown[i]) == 0, "an unknown key reads row 0");
        Test_Check(Key_GetCharacterPreviewModel(unknown[i]) == 0, "an unknown key has no model");
    }
}

static void check_arenas_and_trials(void) {
    const s32 *const cups[CUPS] = {g_cupCategoryZeroArenaControls, g_cupCategoryOneArenaControls,
                                   g_cupCategoryTwoArenaControls, g_cupCategoryThreeArenaControls};
    const int sizes[CUPS] = {5, 7, 17, 11};
    s32 flat[ARENAS * 4];
    u8 listed[ARENAS] = {0};
    u8 levels[TRIALS] = {0};
    int entries = 0;

    _Static_assert(sizeof flat == (size_t)ARENAS * sizeof(Arena), "four words per arena");
    memcpy(flat, g_scenarioCatalogueWidgetPairs, sizeof flat);
    for (int i = 0; i < 157; ++i) {
        Test_Check(g_scenarioArenaSelectionTable[i] == flat[i + 3],
                   "the selection table mirrors the catalogue");
    }
    for (int i = 0; i < ARENAS; ++i) {
        const Arena *arena = &g_scenarioCatalogueWidgetPairs[i];
        Test_Check(arena->value == (i < TRIALS ? i : 0), "an arena value is its level");
        Test_Check(arena->reserved >= 0 && arena->reserved < CUPS, "an arena has a category");
        mix(arena->key);
        mix(arena->other);
        mix(arena->reserved);
        mix(arena->value);
    }
    for (int cup = 0; cup < CUPS; ++cup) {
        int header_category = -1;

        Test_Check(ScenarioSetup_GetCategoryEntryCount(cup) == sizes[cup],
                   "a cup list has its size");
        entries += sizes[cup];
        for (int i = 0; i < sizes[cup]; ++i) {
            int slot = 0;
            while (slot < ARENAS && g_scenarioCatalogueWidgetPairs[slot].key != cups[cup][i]) {
                ++slot;
            }
            Test_Check(slot < ARENAS && !listed[slot],
                       "a cup entry is one arena of the catalogue, listed once");
            listed[slot] = 1;
            if (i == 0) {
                Test_Check(slot >= TRIALS, "a cup list starts with its header");
                header_category = g_scenarioCatalogueWidgetPairs[slot].reserved;
            } else {
                Test_Check(slot < TRIALS, "a cup stage is a level");
                Test_Check(g_scenarioCatalogueWidgetPairs[slot].reserved == header_category,
                           "a cup stage has the category of its list");
                Test_Check(ScenarioSetup_ResolveArenaFromSelection(cup, i) ==
                               g_scenarioCatalogueWidgetPairs[slot].value,
                           "a selection resolves to its arena");
            }
            mix(cups[cup][i]);
        }
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(cup, 0) ==
                       ScenarioSetup_ResolveArenaFromSelection(cup, 1),
                   "the header selection reads as the first stage");
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(cup, -1) == 0,
                   "a negative selection is refused");
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(cup, sizes[cup]) == 0,
                   "a selection past the list is refused");
        ScenarioSetup_SetCupCategory(cup);
        for (int stages = 0; stages <= sizes[cup]; ++stages) {
            ScenarioSetup_SetCupStageCount(stages);
            Test_Check(ScenarioSetup_IsCupSelected() == 1, "a cup is selected");
            Test_Check(ScenarioSetup_IsCupComplete() == (stages >= sizes[cup] - 1),
                       "a cup ends after its stages");
        }
    }
    Test_Check(entries == ARENAS, "the cup lists cover the catalogue");
    ScenarioSetup_SetCupCategory(-1);
    Test_Check(!ScenarioSetup_IsCupSelected() && ScenarioSetup_IsCupComplete(),
               "no cup is a finished cup");
    for (int bad = -1; bad <= CUPS; bad += CUPS + 1) {
        Test_Check(ScenarioSetup_GetCategoryEntryCount(bad) == 0, "an unknown list is empty");
        Test_Check(ScenarioSetup_ResolveArenaFromSelection(bad, 1) == 0,
                   "an unknown cup resolves nothing");
    }
    for (int category = -1; category <= 3; ++category) {
        const int list = ScenarioSetup_CategoryToList(category);
        Test_Check(list >= 0 && list < CUPS, "a category maps to a list");
        mix(list);
    }

    _Static_assert(TRIAL_CATALOGUE_COUNT == TRIALS && TRIAL_CATALOGUE_BYTES * 8 >= TRIALS,
                   "one bit per trial");
    for (int i = 0; i < TRIALS; ++i) {
        const struct ResultsOptionEntry *stage = &g_trialCatalogueStages[i];
        Test_Check(stage->second == i, "a trial plays the level of its row");
        Test_Check(stage->first >= 0 && stage->first < CUPS && stage->id > 0,
                   "a trial has its kind and widget");
        for (int other = 0; other < i; ++other) {
            Test_Check(stage->id != g_trialCatalogueStages[other].id, "trial widgets differ");
        }
        for (int way = 0; way < 4; ++way) {
            const s32 next = stage->neighbors[way];
            Test_Check(next >= -1 && next < TRIALS && next != i,
                       "a map neighbour is another trial or none");
            mix(next);
        }
        mix(stage->id);
        mix(stage->first);
    }
    levels[0] = 1;
    for (int pass = 0; pass < TRIALS; ++pass) {
        for (int i = 0; i < TRIALS; ++i) {
            for (int way = 0; way < 4 && levels[i]; ++way) {
                const s32 next = g_trialCatalogueStages[i].neighbors[way];
                if (next >= 0) {
                    levels[next] = 1;
                }
            }
        }
    }
    for (int i = 0; i < TRIALS; ++i) {
        Test_Check(levels[i], "the cursor reaches every trial");
    }
}

/* The bots of a match come from three difficulty tiers of one entry per character. */
static void check_bots(void) {
    _Static_assert(sizeof g_rewardItemTiers == (size_t)TIERS * ROSTER * sizeof g_rewardItemTiers[0],
                   "tiers of the roster");
    _Static_assert(TIERS == QUICKMATCH_DIFFICULTY_TIERS, "one row per bot difficulty");
    for (int tier = 0; tier < TIERS; ++tier) {
        for (int i = 0; i < ROSTER; ++i) {
            const RewardTierRow *row = &g_rewardItemTiers[tier * ROSTER + i];
            int in_texts = 0;

            for (size_t t = 0; t < 29; ++t) {
                in_texts =
                    in_texts ||
                    row->text == (const char *const *)&g_slotSelectionTextReferenceShared1[t];
            }
            for (size_t t = 0; t < 16; ++t) {
                in_texts =
                    in_texts ||
                    row->text == (const char *const *)&g_slotSelectionTextReferenceShared3[t];
            }
            Test_Check(in_texts, "a bot name is a slot of the name tables");
            mix_text(row->text[0]);
            mix(row->id);
            Test_Check(row->id >= -1 && row->id < CHARACTER_NUMBERS,
                       "a bot is a character or an empty entry");
            if (row->id >= 0) {
                Test_Check(g_frontendKeyEntries[Key_FindKeyIndex(row->id)].characterIndex ==
                               row->id,
                           "a bot character is in the roster");
                Test_Check(Join_FindJoinModelIndex(tier, row->id) == i, "a bot id finds its entry");
            }
        }
    }
    Test_Check(Join_FindJoinModelIndex(-1, 0) == 0 && Join_FindJoinModelIndex(TIERS, 0) == 0,
               "an unknown tier");
    Test_Check(Join_FindJoinModelIndex(0, 999) == 0, "an unknown bot reads entry 0");

    Join_ResetJoinRequestEntries();
    Test_Check(Join_CountUsedSlots() == 0 && Join_ScoreJoinRequestEntries() == 0,
               "a reset seats no bot");
    for (int tier = 0; tier < TIERS; ++tier) {
        g_joinRequestEntries[tier].id = tier;
        g_joinRequestEntries[tier].variant = tier;
    }
    Test_Check(Join_CountUsedSlots() == 3 && Join_ScoreJoinRequestEntries() == 5 + 10 + 20,
               "three bots score");
    mix(Join_ScoreJoinRequestEntries());

    for (int row = -1; row <= 5; ++row) {
        for (int column = -1; column <= 6; ++column) {
            const s32 need = Join_GetJoinRankThreshold(column, row);
            const int inside = row >= 0 && row < 5 && column > 0 && column <= 5;
            Test_Check(inside ? need > 0 : need == 0, "a budget exists only inside the table");
            Test_Check(!inside || column == 1 || need > Join_GetJoinRankThreshold(column - 1, row),
                       "budgets rise");
            mix(need);
        }
    }
}

/* A flag sound table is pairs of one flag bit and one cue, ended by a zero flag. */
static void check_flag_sounds(const s32 *table, int size) {
    u32 seen = 0;
    int i = 0;

    for (; i + 1 < size && table[i] != 0; i += 2) {
        const u32 flag = (u32)table[i];
        Test_Check((flag & (flag - 1U)) == 0 && (seen & flag) == 0, "a row is one new flag");
        Test_Check(table[i + 1] > 0, "a flag has a cue");
        seen |= flag;
        mix(table[i]);
        mix(table[i + 1]);
    }
    Test_Check(i < size && table[i] == 0, "the table ends inside its array");
}

static void check_ranks_awards_and_cheats(void) {
    for (int i = 0; i < PROFILE_RANK_COUNT; ++i) {
        mix_text(g_profileRankTitles[i]);
        for (int other = 0; other < i; ++other) {
            Test_Check(strcmp(g_profileRankTitles[i], g_profileRankTitles[other]) != 0,
                       "rank titles differ");
        }
    }
    const int sizes[] = {
        [AWARD_BADGE] = 36, [AWARD_MEDAL] = 14, [AWARD_ICON] = 36, [AWARD_UNLOCK] = 32};
    for (int profile = 0; profile < AWARD_PROFILES; ++profile) {
        g_localPlayerProfiles[profile].player = (s8)profile;
        Test_Check(Award_Present(profile), "a seated profile is present");
        for (int bank = AWARD_BADGE; bank <= AWARD_UNLOCK; ++bank) {
            for (int i = 0; i < sizes[bank]; ++i) {
                Award_Set(profile, bank, i, 0);
            }
        }
        for (int bank = AWARD_BADGE; bank <= AWARD_UNLOCK; ++bank) {
            for (int i = profile; i < sizes[bank]; i += 3) {
                Award_Set(profile, bank, i, 1);
            }
        }
        for (int bank = AWARD_BADGE; bank <= AWARD_UNLOCK; ++bank) {
            for (int i = 0; i < sizes[bank]; ++i) {
                const int held = Award_Get(profile, bank, i);
                Test_Check(held == (i >= profile && (i - profile) % 3 == 0), "an award reads back");
                mix(held);
            }
            Test_Check(!Award_Get(profile, bank, -1) && !Award_Get(profile, bank, sizes[bank]),
                       "outside the bank");
        }
        Test_Check(!Award_Get(profile, AWARD_UNLOCK + 1, 0), "an unknown bank holds nothing");
        mix_text(Match_UpdateRankText(profile));
    }
    Test_Check(!Award_Present(-1) && !Award_Present(AWARD_PROFILES),
               "a slot outside the profiles is empty");

    g_gameSettings.flags = 0;
    int need = 0;
    for (int i = 0; i < CHEAT_COUNT; ++i) {
        Test_Check(Cheat_Need(i) > need, "each cheat asks for more");
        need = Cheat_Need(i);
        Test_Check(!Cheat_IsOn(i), "no cheat is on");
        mix(need);
    }
    Test_Check(Cheat_Need(-1) > need && Cheat_Need(CHEAT_COUNT) == Cheat_Need(-1),
               "an unknown cheat asks the most");
    Test_Check(Cheat_Locked(-1) && Cheat_Locked(CHEAT_COUNT) && !Cheat_IsOn(-1) &&
                   !Cheat_IsOn(CHEAT_COUNT),
               "an unknown cheat stays locked and off");

    int line = 0;
    while (line < 1000 && Credits_Line(line) != NULL) {
        mix_bytes(Credits_Line(line), strlen(Credits_Line(line)) + 1);
        ++line;
    }
    Test_Check(line > 0 && line < 1000 && Credits_Line(-1) == NULL, "the credits end");
}

/* Leaves the byte on the stack below the caller, where the next calls put their locals. */
static __attribute__((noinline)) void paint_stack(int fill) {
    volatile unsigned char stack[16384];
    for (size_t i = 0; i < sizeof stack; ++i) {
        stack[i] = (unsigned char)fill;
    }
}

static uint64_t scan(int fill) {
    memset(&g_gameSettings, fill, sizeof g_gameSettings);
    memset(g_localPlayerProfiles, fill, sizeof g_localPlayerProfiles);
    memset(g_joinRequestEntries, fill, sizeof g_joinRequestEntries);
    memset(&g_scenarioCupProgress, fill, sizeof g_scenarioCupProgress);
    g_gameSettings.language = 0;
    paint_stack(fill);
    digest = 0xCBF29CE484222325ULL;
    check_weapons();
    check_pickups();
    check_characters();
    check_arenas_and_trials();
    check_bots();
    check_flag_sounds(g_barrelPrimaryFlagSoundTable, 66);
    check_flag_sounds(g_barrelSecondaryFlagSoundTable, 16);
    check_ranks_awards_and_cheats();
    return digest;
}

/* Scans in a process that has not read a table yet. */
static uint64_t fresh_scan(int fill) {
#ifdef _WIN32
    return scan(fill);
#else
    int ends[2];
    uint64_t result = 0;
    int status = 0;

    Test_Check(pipe(ends) == 0, "pipe");
    Test_Flush(NULL);
    const pid_t child = fork();
    if (child == 0) {
        result = scan(fill);
        _exit(write(ends[1], &result, sizeof result) == (ssize_t)sizeof result ? 0 : 1);
    }
    Test_Check(child > 0, "fork");
    close(ends[1]);
    const ssize_t got = read(ends[0], &result, sizeof result);
    close(ends[0]);
    Test_Check(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0,
               "the scan of a fresh process passes");
    Test_Check(got == (ssize_t)sizeof result, "the fresh process reports its digest");
    return result;
#endif
}

int main(void) {
    const uint64_t first = fresh_scan(0xA5);
    const uint64_t second = fresh_scan(0x5A);

    Test_Check(first == second, "the digest does not depend on the fill");
    printf("game_data_tables: ok, digest %016llx\n", (unsigned long long)first);
    return 0;
}
