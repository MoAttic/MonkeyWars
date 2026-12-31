/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pickup handlers of the game library: the thirteen random powers, the flag claim, the bonus items, the caps of
 * health and lives, and rows or seats past the player's records, which must write nothing outside them. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "test_check.h"
#include "match_roles.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { PLAYERS = 3, MAX_HEALTH = 100 * 256, CAPACITY = 200, PROFILES = 4 };

static s32 s_draw;
static uint32_t s_cue;
static int s_tracks;

/** Stands in for the shared random draw. */
s32 Graphu64_NextEventRandom(void)
{
    return s_draw;
}

/** Stands in for a flat sound. */
uint32_t G_SoundFlat(uint32_t cue)
{
    s_cue = cue;
    return 0;
}

/** Stands in for a music track request. */
s32 Track_RequestTrackByKey(s32 key)
{
    s_tracks = key;
    return 0;
}

/* One stand-in view per player and the "Flag was claimed" messages each one got. */
static char s_views[PLAYERS];
static int s_claimed[PLAYERS];

/** Stands in for a screen message. */
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view, u8 *text)
{
    (void)owner;
    if (strcmp((const char *)text, "Flag was claimed") == 0)
        s_claimed[(char *)view - s_views]++;
    return NULL;
}

/** Stands in for a view flash. */
void Gsky_StartFade(struct GameplayCamera *view, s32 red, s32 green, s32 blue, s32 mode, s32 alpha, s32 duration,
                    s32 delay)
{
    (void)view, (void)red, (void)green, (void)blue, (void)mode, (void)alpha, (void)duration, (void)delay;
}

static union {
    ActorHealthDefinition health;
    struct Character record;
} character;

static SharedPlayer players[PLAYERS];
static Shared_PlayerSettingsRecord *const settings = g_gameSettings.playerSettings;

static SharedPlayer *reset(void)
{
    memset(players, 0, sizeof players);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = 2; /* a Trial of the cartridge takes all ammunition */
    G_RolesEnd();
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    character.health.health = 100;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        character.record.caps[i] = CAPACITY;
    for (int p = 0; p < PLAYERS; p++) {
        players[p].actor.definition = &character;
        players[p].record = &settings[p];
        players[p].health = MAX_HEALTH / 2;
        for (int i = 0; i < 22; i++)
            players[p].slots[i].category = -1;
    }
    g_gameSession.menu[0].m_Players = players;
    g_gameSession.menu[0].count = PLAYERS;
    s_cue = 0;
    s_tracks = 0;
    return &players[0];
}

/** Whether two records hold the same bytes, padding included: a refused call must write none of them. */
static bool same_bytes(const void *first, const void *second, size_t size)
{
    return memcmp(first, second, size) == 0;
}

static s32 special(SharedPlayer *player, s16 id)
{
    const PickupSpecialRow row = {{nullptr, id}, Pickup_ApplySpecialPickup};
    return Pickup_ApplySpecialPickup(player, &row);
}

static void check_random_powers(void)
{
    static const struct { float duration; uint32_t cue; u8 red, green, blue; float flash; } powers[] = {
        {105, 350, 0, 0, 0, 0},     {300, 356, 255, 0, 0, 255},   {225, 351, 0, 0, 0, 0},
        {150, 357, 255, 255, 0, 255}, {150, 352, 255, 0, 255, 255}, {180, 358, 0, 0, 0, 0},
        {225, 353, 0, 0, 0, 0},     {225, 361, 0, 0, 0, 0},       {450, 354, 0, 0, 0, 0},
        {270, 362, 0, 0, 0, 255},   {180, 355, 255, 255, 255, 255}, {300, 360, 0, 0, 255, 255},
        {300, 351, 0, 255, 0, 255},
    };
    for (int i = 0; i < 13; i++) {
        SharedPlayer *player = reset();
        s_draw = i + 13;
        player->fxFlags = 0x4000;
        Test_Check(special(player, 3032) == 1, "a random power is taken");
        Test_Check((uint32_t)player->fxFlags == ((UINT32_C(1) << (unsigned)i) | 0x4000U), "one power is set and the kept effects stay");
        Test_Check(player->fxTime == powers[i].duration, "a power has its duration");
        Test_Check(s_cue == powers[i].cue, "a power has its cue");
        Test_Check(player->fxColor[0] == powers[i].red && player->fxColor[1] == powers[i].green &&
                       player->fxColor[2] == powers[i].blue,
                   "a power has its tint");
        Test_Check(player->fxLevel == powers[i].flash, "a power has its flash");
        if (powers[i].flash != 0)
            Test_Check(player->rightAxisValue == powers[i].flash / powers[i].duration, "a flash fades over the power");
    }
    SharedPlayer *player = reset();
    s_draw = 0;
    Test_Check(special(player, 3032) == 1, "the slowing power is taken");
    Test_Check(players[0].fxFlags == 1, "its taker is not slowed");
    Test_Check(players[2].fxFlags == 0x2000 && players[2].timeScaleCountdown == 195.0f, "an opponent is slowed");
    player->pendingTime = 1.0f;
    s_cue = 0;
    Test_Check(special(player, 3032) == 1 && player->pendingTime == 0.0f && s_cue == 0, "a running power is cleared");
}

static void check_match_switches(void)
{
    SharedPlayer *player = reset();
    Test_Check(special(player, 3030) == 0, "retaliation needs a running Frag Tag");
    Test_Roles(ROLES_FRAG_TAG);
    Test_Check(special(player, 3030) == 0, "retaliation needs the tagged player");
    G_MonkeyMark(&settings[0]);
    Test_Check(special(player, 3030) == 1, "the tagged player retaliates");
    Test_Check(!G_IsMonkey(&settings[0]) && settings[0].assigned == 1 &&
                   g_gameSettings.counters.m_FragTagMode == 2,
               "retaliation ends the tag");

    player = reset();
    players[1].next = &players[2];
    g_gameSession.menu[0].m_ActiveList.head = (void *)&players[1];
    g_gameSettings.counters.m_CTFMode = 1;
    Test_Check(special(player, 3031) == 0 && g_gameSettings.counters.m_CTFMode == 1, "a match without a flag gives none");
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    Test_Check(special(player, 3031) == 1, "a flag is claimed");
    Test_Check(g_gameSettings.counters.m_CTFMode == 0 && G_FlagIsCarried() && G_HasFlag(&settings[0]),
               "the claimer carries the flag");
    g_gameSession.menu[0].m_ActiveList.head = nullptr;
}

/** Whether every player's view got exactly this many claim messages. */
static bool claims_shown(int count)
{
    return s_claimed[0] == count && s_claimed[1] == count && s_claimed[2] == count;
}

static void check_flag_claim(void)
{
    SharedPlayer *player = reset();
    const PickupSpecialRow *flag = Pickup_FindSpecial(3031);
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    memset(s_claimed, 0, sizeof s_claimed);
    for (int p = 0; p < PLAYERS; p++)
        players[p].view = (void *)&s_views[p];
    players[0].next = &players[1];
    players[1].next = &players[2];
    g_gameSession.menu[0].m_ActiveList.head = (void *)player;

    Test_Check(Pickup_ApplySpecialPickup(player, flag) == 1, "a free flag is claimed");
    Test_Check(claims_shown(1), "each player is told of a claim once");

    g_gameSettings.counters.m_CTFMode = 2;
    for (int touch = 0; touch < 30; touch++) {
        Test_Check(Pickup_ApplySpecialPickup(player, flag) == 0, "the carrier cannot claim the flag again");
        Test_Check(Pickup_ApplySpecialPickup(&players[1], flag) == 0, "nobody else can claim a carried flag");
    }
    Test_Check(claims_shown(1), "a refused claim posts no message");
    Test_Check(g_gameSettings.counters.m_CTFMode == 2 && G_HasFlag(&settings[0]) && !G_HasFlag(&settings[1]),
               "a refused claim changes nothing");

    G_RolesClear(&settings[0]);
    Test_Check(Pickup_ApplySpecialPickup(&players[1], flag) == 1 && G_HasFlag(&settings[1]),
               "a returned flag is claimed again");
    Test_Check(claims_shown(2), "the next claim is told once");
    g_gameSession.menu[0].m_ActiveList.head = nullptr;
}

static void check_bonus_items(void)
{
    static const struct { s16 id; int ammo_class, amount, track; } bonuses[] = {
        {5016, 2, 10, 501}, {5023, 1, 50, 502}, {5024, 0, 50, 503},
    };
    for (size_t i = 0; i < sizeof bonuses / sizeof bonuses[0]; i++) {
        for (int seat = PROFILES - 1; seat <= PROFILES; seat++) {
            SharedPlayer *player = reset();
            static Profile before[PROFILES];
            player->playerIndex = seat;
            memcpy(before, g_localPlayerProfiles, sizeof before);
            Test_Check(special(player, bonuses[i].id) == 1, "a bonus is taken");
            Test_Check(player->ammo[bonuses[i].ammo_class] == bonuses[i].amount, "a bonus adds its ammunition");
            Test_Check(s_tracks == bonuses[i].track, "a bonus has its track");
            Test_Check(same_bytes(before, g_localPlayerProfiles, sizeof before) == (seat >= PROFILES),
                       "only a seat with a profile counts the bonus");
        }
    }
    SharedPlayer *player = reset();
    player->playerIndex = -1;
    Test_Check(special(player, 5057) == 1 && player->health == (MAX_HEALTH / 2) + 1280, "bonus health needs no profile");
    Test_Check(special(player, 5053) == 1 && special(player, 5001) == 1, "counted items need no profile to be taken");
    Test_Check(special(player, 5032) == 0 && special(player, 5035) == 0 && special(player, 5054) == 0 &&
                   special(player, 1) == 0 && special(player, INT16_MIN) == 0,
               "an id with no effect is not handled");
    Test_Check(special(player, 5003) == 1 && special(player, 5031) == 1 && special(player, 5052) == 1,
               "an id with feedback alone is handled");
    player->health = 0;
    Test_Check(special(player, 3031) == 0, "a dead player takes nothing");
}

static void check_caps(void)
{
    SharedPlayer *player = reset();
    const PickupHealthRow health = {{nullptr, 0}, INT32_MAX, 100, Pickup_ApplyHealth};
    Test_Check(Pickup_ApplyHealth(player, &health) == 1 && player->health == MAX_HEALTH,
               "the largest amount stops at the maximum");

    const PickupLifeRow life = {{nullptr, 0}, 1, Pickup_ApplyLifePoints};
    player->fraction = 99;
    Test_Check(Pickup_ApplyLifePoints(player, &life) == 1 && player->fraction == 0 && player->runType == 1,
               "a hundred points buy a life");
    player->fraction = 99;
    player->runType = 9;
    Test_Check(Pickup_ApplyLifePoints(player, &life) == 1 && player->runType == 9, "lives stop at nine");
}

static void check_powerups(void)
{
    static struct { ActorDefinitionHeader header; void *payload; } collected;
    static _Alignas(8) u8 payload[36];
    const float amount = 2.5f;
    const PickupTimedRow flashlight = {{nullptr, 1802}, Pickup_ApplyPowerup};

    SharedPlayer *player = reset();
    Test_Check(Pickup_ApplyPowerup(player, &flashlight, nullptr) == 0, "a flashlight with no definition is refused");
    collected.payload = nullptr;
    Test_Check(Pickup_ApplyPowerup(player, &flashlight, &collected) == 0, "a flashlight with no amount is refused");
    memcpy(&payload[32], &amount, sizeof amount);
    collected.payload = payload;
    Test_Check(Pickup_ApplyPowerup(player, &flashlight, &collected) == 1 && player->powerupCountdown == amount,
               "a flashlight adds its amount");

    PickupPowerupRow outside = {{nullptr, 0}, 22, 0, 1, Pickup_HandlePowerWeaponPickup};
    static SharedPlayer before;
    before = *player;
    Test_Check(Pickup_HandlePowerWeaponPickup(player, &outside) == 0, "a slot past the weapons is refused");
    outside.slot = -1;
    Test_Check(Pickup_HandlePowerWeaponPickup(player, &outside) == 0, "a negative slot is refused");
    Test_Check(same_bytes(&before, player, sizeof before), "a refused powerup changes nothing");

    Test_Check(Pickup_ApplySpecialPickup(nullptr, nullptr) == 0 && Pickup_ApplyHealth(nullptr, nullptr) == 0 &&
                   Pickup_ApplyAmmo(nullptr, nullptr) == 0 && Pickup_ApplyAmmoBundle(nullptr, nullptr) == 0 &&
                   Pickup_ApplyLifePoints(nullptr, nullptr) == 0 && Pickup_ApplyPowerup(nullptr, nullptr, nullptr) == 0 &&
                   Pickup_HandlePowerWeaponPickup(nullptr, nullptr) == 0,
               "a missing player or row is refused");
    Pickup_ShowFeedback(nullptr, nullptr);
}

/** Ammunition stops at the capacity, a pickup of no class adds none and a dead player is not healed. */
static void check_ammo_and_health_edges(void)
{
    SharedPlayer *player = reset();
    PickupWeaponRow weapon = {{nullptr, 0}};
    weapon.ammoSlot = -1;
    weapon.ammoCount = 50;
    static SharedPlayer before;
    before = *player;
    Test_Check(Pickup_ApplyAmmo(player, &weapon) == 1 && same_bytes(&before, player, sizeof before),
               "a pickup of no ammunition class adds nothing");
    weapon.ammoSlot = AMMO_CLASS_COUNT - 1;
    player->ammo[AMMO_CLASS_COUNT - 1] = CAPACITY - 1;
    Test_Check(Pickup_ApplyAmmo(player, &weapon) == 1 && player->ammo[AMMO_CLASS_COUNT - 1] == CAPACITY,
               "the last class stops at its capacity");

    const PickupBundleRow bundle = {{nullptr, 0}, {INT16_MAX, 0, 1}, Pickup_ApplyAmmoBundle};
    player->ammo[0] = 0;
    player->ammo[2] = CAPACITY;
    Test_Check(Pickup_ApplyAmmoBundle(player, &bundle) == 1 && player->ammo[0] == CAPACITY && player->ammo[1] == 0 &&
                   player->ammo[2] == CAPACITY,
               "a bundle stops each class at its capacity");

    const PickupHealthRow health = {{nullptr, 0}, 1, 100, Pickup_ApplyHealth};
    static const s32 dead[] = {0, -1, INT32_MIN};
    for (size_t i = 0; i < sizeof dead / sizeof dead[0]; i++) {
        player->health = dead[i];
        Test_Check(Pickup_ApplyHealth(player, &health) == 0 && player->health == dead[i], "a dead player is not healed");
    }
    player->health = MAX_HEALTH;
    Test_Check(Pickup_ApplyHealth(player, &health) == 1 && player->health == MAX_HEALTH, "full health stays full");
}

/**
 * Runs the pickup handler checks.
 *
 * @return 0 when every check holds.
 */
/** A bonus raises the record of its taker in a match of the cartridge alone. The player gets it in every match. */
static void check_record_of_a_bonus(void)
{
    enum { HEALTH_BONUS_ID = 5057, COUNT_BONUS_ID = 5053, BULLET_BONUS_ID = 5024, PACK_ARENA = 64 };
    const s32 level = g_selectedLevelId;
    for (int pack = 0; pack < 2; pack++) {
        SharedPlayer *player = reset();
        const s32 health = player->health;
        g_selectedLevelId = pack ? PACK_ARENA : 0;
        Test_Check(special(player, HEALTH_BONUS_ID) == 1 && special(player, COUNT_BONUS_ID) == 1 && special(player, BULLET_BONUS_ID) == 1,
                   "each bonus is taken");
        Test_Check(player->health > health && player->ammo[0] == 50, "and helps in the match");
        const Profile *profile = &g_localPlayerProfiles[0];
        Test_Check((profile->progress > 0) == !pack && profile->count == !pack && profile->bonus0 == (pack ? 0 : 50),
                   "only the cartridge keeps it");
    }
    g_selectedLevelId = level;
}

int main(void)
{
    check_random_powers();
    check_match_switches();
    check_flag_claim();
    check_bonus_items();
    check_caps();
    check_powerups();
    check_ammo_and_health_edges();
    check_record_of_a_bonus();
    puts("pickup apply: ok");
    return 0;
}
