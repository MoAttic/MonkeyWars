/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui/menu_transition.h"
#include "support.h"

#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "PORT/CAPTURE.H"
#include "assets/pack_additive.h"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/screens/select_state.h"
#include "ui/screens/team_select.h"

Shared_Game g_gameSettings;
struct PlayerJoinRequestEntry g_joinRequestEntries[REQUESTS];
struct Profile g_localPlayerProfiles[PLAYERS];
LevelGoal g_currentResultMode;
Shared_World g_world;
/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

static struct Model models[CHARACTERS];
static MatchState match_state;
static UI_SelectState select_state;

s32 Fixture_ModelSlot(int character, int slot) {
    if (slot == 0) {
        return FIRST_WEAPON_MODEL + character % WEAPONS;
    }
    if (slot == 1) {
        return FIRST_WEAPON_MODEL + (character + 5) % WEAPONS;
    }
    return 0;
}

void Fixture_Poison(int fill) {
    memset(&g_gameSettings, fill, sizeof g_gameSettings);
    memset(g_joinRequestEntries, fill, sizeof g_joinRequestEntries);
    memset(g_localPlayerProfiles, fill, sizeof g_localPlayerProfiles);
    memset(&g_currentResultMode, fill, sizeof g_currentResultMode);
    memset(models, fill, sizeof models);
    memset(&match_state, fill, sizeof match_state);
    for (int character = 0; character < CHARACTERS; ++character) {
        for (int slot = 0; slot < 8; ++slot) {
            models[character].slots[slot] = Fixture_ModelSlot(character, slot);
        }
    }
    g_gameSettings.language = 0;
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        g_gameSettings.playerSettings[i].enabled = 0;
        g_gameSettings.playerSettings[i].locked = 0;
        /* The profile names a Quickmatch human and no tier applies, so the seating writes
         * neither. */
        g_gameSettings.playerSettings[i].name[0] = '\0';
        g_gameSettings.playerSettings[i].team = 0;
    }
    for (int i = 0; i < PLAYERS; ++i) {
        g_localPlayerProfiles[i].player = -1;
    }
    Join_ResetJoinRequestEntries();
}

int Fixture_ArenaCount(int kind) {
    (void)kind;
    return ARENAS;
}

CL_QuickMatchSetup Fixture_Draw(uint64_t seed, int skill) {
    MoTechRng random;
    motech_rng_seed(&random, seed, motech_rng_key("test.quickmatch"));
    QuickMatchChoices choices = {.skill = skill};
    CL_QuickMatchSetup setup;
    int last_arena = 0;
    Test_Check(QuickMatch_Roll(&random, &last_arena, &choices, Fixture_ArenaCount, &setup),
               "a setup is drawn");
    return setup;
}

void Fixture_Seat(int humans, CL_QuickMatchSetup *setup) {
    setup->bots = PLAYERS - humans;
    Frontend_StartQuickmatchSetup(humans, setup, -1);
}

/* Whether the loadout page lists a weapon. */
static bool page_lists(int weapon) {
    bool listed = false;
    for (size_t i = 0; i < sizeof g_loadoutColumnOneItems / sizeof g_loadoutColumnOneItems[0];
         ++i) {
        listed = listed || g_loadoutColumnOneItems[i].kind == weapon;
    }
    for (size_t i = 0; i < sizeof g_loadoutWeaponItems / sizeof g_loadoutWeaponItems[0]; ++i) {
        listed = listed || g_loadoutWeaponItems[i].kind == weapon;
    }
    for (size_t i = 0; i < sizeof g_loadoutColumnFourItems / sizeof g_loadoutColumnFourItems[0];
         ++i) {
        listed = listed || g_loadoutColumnFourItems[i].kind == weapon;
    }
    return listed;
}

/* A drawn rack: the first weapon at level 0 and a loadout page item at each other level. */
static void check_rack(const Shared_PlayerSettingsRecord *seat) {
    u32 levels = 0;
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        if (!seat->weapons[weapon]) {
            Test_Check(seat->loadout[weapon] == 0, "a weapon that is not owned has no level");
            continue;
        }
        const int level = seat->loadout[weapon];
        Test_Check(level <= 6 && (levels & (1u << (u32)level)) == 0, "one weapon at a level");
        levels |= 1u << (u32)level;
        if (weapon == 0) {
            Test_Check(level == 0, "the first weapon is at level 0");
        } else {
            Test_Check(page_lists(weapon), "the loadout page lists the weapon");
        }
    }
    Test_Check(levels == 0x77, "the rack is full");
}

static void check_human(const Shared_PlayerSettingsRecord *seat) {
    Test_Check(seat->variant == 0, "a human wears the first costume");
    if (!Equip_IsFixed(seat->character)) {
        check_rack(seat);
        return;
    }
    u8 owned[WEAPONS] = {0};
    u8 loadout[WEAPONS] = {0};
    for (int slot = 0; slot < 8; ++slot) {
        const s32 id = Fixture_ModelSlot(seat->character, slot);
        if (id != 0) {
            owned[id - FIRST_WEAPON_MODEL] = 1;
            loadout[id - FIRST_WEAPON_MODEL] = (u8)slot;
        }
    }
    Test_Check(memcmp(seat->weapons, owned, sizeof owned) == 0, "a human owns the model weapons");
    Test_Check(memcmp(seat->loadout, loadout, sizeof loadout) == 0,
               "a human loadout names the model slots");
}

static void check_bot(const Shared_PlayerSettingsRecord *seat) {
    Test_Check(seat->team < TIERS && seat->variant == seat->team,
               "a bot has a tier and its costume");
    Test_Check(seat->rank == 4, "a Quickmatch bot has no team color");
    const RewardTierRow *row =
        &g_rewardItemTiers[seat->team * COLUMNS + Key_FindKeyIndex(seat->character)];
    Test_Check(row->id == -1 || row->id == seat->character, "the tier row is the character's");
    Test_Check(strcmp((const char *)seat->name, row->text[0]) == 0,
               "a bot has the name of its tier and character");
}

void Fixture_CheckMatch(int humans) {
    u32 characters = 0;
    for (int i = 0; i < SEATS; ++i) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        const int human = i < humans;
        const int bot = i >= SEATS - (PLAYERS - humans);
        Test_Check(seat->enabled == (human || bot), "only the match's seats are taken");
        Test_Check(seat->locked == bot, "only a bot seat is locked");
        if (!human && !bot) {
            continue;
        }
        Test_Check(seat->slot == i, "a seat knows its slot");
        Test_Check(seat->character >= 0 && seat->character < CHARACTERS, "a seat has a character");
        Test_Check((characters & (1u << (u32)seat->character)) == 0, "characters are unique");
        characters |= 1u << (u32)seat->character;
        if (human) {
            check_human(seat);
        } else {
            check_bot(seat);
        }
    }
    Test_Check(Join_CountUsedSlots() == PLAYERS - humans,
               "no request is left from another match");
    for (int i = 0; i < SEATS; ++i) {
        Test_Check(g_gameSettings.playerSettings[i].watched == (humans == 0 && i == SEATS - 1),
                   "only a match of bots alone watches a bot, its first");
    }
}

uint64_t Fixture_Hash(uint64_t digest, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i) {
        digest = (digest ^ at[i]) * UINT64_C(0x100000001b3);
    }
    return digest;
}

#define HASH_FIELD(digest, field) Fixture_Hash(digest, &(field), sizeof(field))

uint64_t Fixture_HashSeats(uint64_t digest) {
    for (int i = 0; i < SEATS; ++i) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        digest = HASH_FIELD(digest, seat->enabled);
        digest = HASH_FIELD(digest, seat->locked);
        if (seat->enabled != 1) {
            continue;
        }
        digest = HASH_FIELD(digest, seat->character);
        digest = HASH_FIELD(digest, seat->variant);
        digest = HASH_FIELD(digest, seat->team);
        const u8 *end = memchr(seat->name, 0, sizeof seat->name);
        Test_Check(end != nullptr, "a seat name is terminated");
        digest = Fixture_Hash(digest, seat->name, (size_t)(end - seat->name));
    }
    return digest;
}

/* The engine and front end calls of the units. */

struct Model *Scene_FindActorDefinition(Shared_World *scene, s32 section, s32 character) {
    (void)scene;
    Test_Check(section == 11 && character >= 0 && character < CHARACTERS, "a model is looked up");
    return &models[character];
}
void Player_InitializeProfileSlot(s32 slot) {
    g_localPlayerProfiles[slot].player = (s8)slot;
}
void Player_InitializeProfile(char *profile) {
    (void)profile;
}
void Capture_SeedProfile(int slot, void *profile) {
    (void)slot;
    (void)profile;
}
unsigned char *ProfileStorage(void) {
    return (unsigned char *)g_localPlayerProfiles;
}
void menu_sweep_reset(MenuCover cover) {
    (void)cover;
}
void G_BootPress(void) {}
void G_SequenceBegin(void) {}
void G_PauseHoldBlack(void) {}
_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "the units stopped the game: %s\n", format);
    abort();
}
void ScenarioSetup_SetCupCategory(int category) {
    (void)category;
}
int ScenarioSetup_CategoryToList(int category) {
    static const int lists[MATCH_CATEGORY_COUNT] = {2, 3, 1, 0};
    return lists[category];
}
int ScenarioSetup_GetCategoryEntryCount(int kind) {
    return Fixture_ArenaCount(kind) + 1;
}
s32 ScenarioSetup_ResolveArenaFromSelection(s32 kind, s32 arena) {
    return kind * 100 + arena;
}
const Pack_Arena *Setup_PackArena(int index);
const Pack_Arena *Setup_PackArena(int index) {
    (void)index;
    return nullptr;
}
void Random_SetSelectedStage(s32 kind, s32 level) {
    g_currentResultMode.kind = kind;
    g_currentResultMode.goal = level;
}
void Menu_SetQuickmatchOptionsTransition(s32 active) {
    (void)active;
}
int UI_ScreenOpen(int owner) {
    (void)owner;
    return MOTECH_OK;
}
int UI_ScreenRefresh(int owner) {
    (void)owner;
    return MOTECH_OK;
}
MatchState *Match_StateGet(void) {
    return &match_state;
}
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)cue;
    (void)source;
    (void)voice;
    return MOTECH_OK;
}
UI_SelectState *UI_SelectStateGet(void) {
    return &select_state;
}

/* No mode runs here, so the player chooses the weapon. */
int G_GameModeWeapon(const void *record);
int G_GameModeWeapon(const void *record) {
    (void)record;
    return -1;
}

int TeamSelect_HoldPage(const TeamSelectView *view) {
    (void)view;
    return MOTECH_OK;
}

int TeamSelect_HoldOptions(uint32_t teams) {
    (void)teams;
    return MOTECH_OK;
}
