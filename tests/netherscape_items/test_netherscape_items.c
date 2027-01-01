/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The items to carry of The Netherscape: a climb starts with one in the bag, one of four drops of ammunition and health is one, a
 * player of the run picks it up into the bag, and from the map it goes into the next match. The Trials of the cartridge and the maps
 * of packs keep every drop. The run, the spawner, the pickup and the match start are the game's. The pool of the pickups, the sounds
 * and the lights are the test's own. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"
#include "PICKUP/PICKUP_APPLYPOWERUP.H"
#include "PICKUP/PICKUP_CANCOLLECT.H"
#include "PORT/PICKUP_LOOK.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/select_state.h"

#include <stdio.h>
#include <string.h>

extern void SpawnAI_DispatchSpawnChoice(LevelActor *object, struct Dest *owner);
extern struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character);

enum { KIND_MODEL = 8, SPAWNED = 0x1A, COLLECTED = 1, BODY = 0x300000, CAPACITY = 200, WHOLE = 100 * 256 };
enum { BULLETS = 3014, HEALTH = 1722, BORE = 2123, RANDOM_POWER = 3032, ULTRA_MODEL = 1723 };
enum { DROPS = 400, FEWEST = 60, MOST = 140, BULLET_ROUNDS = 50, TRIAL = 1, TRIAL_PAIR = 2, FIGHTER = 5 };
enum { ME, PARTNER, OPPONENT, PLAYERS };

static MoTechEngine *s_engine;
static SharedPlayer s_players[PLAYERS];
static SceneEffect s_drop;
static struct Dest s_spawner;
static struct { s32 unused, count; u16 ids[1]; } s_models = {.count = 1}; /* the model of the drop is the only row */
static s32 s_kind = KIND_MODEL;
static s32 s_asked; /* the item of the spawner */
static s32 s_sound;
static int s_lights, s_recycled;
static union {
    struct Model model;
    ActorHealthDefinition health;
    struct Character record;
    u8 bytes[1024];
} s_fighter;

struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    (void)world, (void)kind, (void)character;
    return &s_fighter.model;
}
void *Scene_GetActorDefinition(void *world, s32 index) {
    (void)world, (void)index;
    return &s_kind;
}
/** The spawner asks by index 1 for its item, and the drop asks by index 0 for its model. */
int Scene_GetModelIdAtIndex(void *world, int index) {
    (void)world;
    return index == 1 ? s_asked : s_models.ids[0];
}
SceneEffect *SpawnModelEffect(EffectSlotPool *pool, s32 *counter, s32 model, CVector3 rotation, CVector3 position, Node75 *room,
                              f32 lifetime) {
    (void)pool, (void)counter, (void)rotation, (void)room, (void)lifetime;
    s_models.ids[0] = (u16)model;
    s_drop = (SceneEffect){.active = 3, .position = position, .flags = SPAWNED, .state = 1};
    return &s_drop;
}
void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple position, s32 mode) {
    (void)actor, (void)kind, (void)position, (void)mode;
}
void RecycleGlobalEffectNode(SceneEffect *node) {
    Test_Check(node == &s_drop, "the taken drop leaves the arena");
    s_recycled++;
}
void Pickup_SoundTaken(s32 item, CVector3 position) {
    (void)position;
    s_sound = item;
}
/* The parameters are those of the renderer. */
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters) */
void R_LightsAddWorld(uintptr_t source, float x, float y, float z, float radius, float r, float g, float b, float intensity,
                      float falloff, float wrap, float spec, unsigned flags) {
    (void)x, (void)y, (void)z, (void)intensity, (void)falloff, (void)wrap, (void)spec, (void)flags;
    s_lights += source == (uintptr_t)&s_drop && radius > 0.0f && r > g && g > b;
}

/** Starts a climb for two players. */
static TrialsRun *climb(void) {
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    for (int i = 0; i < TRIALS_RUN_SEATS; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].character = FIGHTER;
    }
    g_gameSettings.local = 1;
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    Com_Text(UI_SelectStateGet()->trial.campaign.graph, TRIALS_KEY_BYTES, "%s", TRIALS_ENDLESS_KEY);
    Test_Check(TrialsFlow_Begin() == MOTECH_OK, "the climb starts");
    return TrialsFlow_Run();
}

/** Stands every player in the arena, hurt and with no ammunition, so each could use any drop. */
static void stand(void) {
    memset(s_players, 0, sizeof s_players);
    for (int i = 0; i < PLAYERS; i++) {
        SharedPlayer *player = &s_players[i];
        player->record = &g_gameSettings.playerSettings[i];
        player->record->enabled = 1;
        player->playerIndex = i;
        player->actor.kind = 1;
        player->actor.flags = BODY;
        player->actor.definition = &s_fighter;
        player->health = WHOLE / 2;
        for (size_t slot = 0; slot < sizeof player->slots / sizeof player->slots[0]; slot++) {
            player->slots[slot].category = -1;
        }
    }
    g_gameSession.menu[0].m_Players = (void *)s_players;
    g_gameSession.menu[0].count = PLAYERS;
}

/** Starts a match of a new climb whose bag is empty. */
static TrialsRun *match(void) {
    TrialsRun *run = climb();
    memset(run->bag, 0, sizeof run->bag);
    Test_Check(TrialsMatch_Start() != nullptr, "the match starts");
    stand();
    return run;
}

/** Lets a spawner of the arena place its item. */
static void drop(s32 item) {
    static SpawnDispatchDefinition definition = {.spawn = {.kind = 0, .id = 1}};
    LevelActor spawner = {.definition = &definition};
    s_asked = item;
    SpawnAI_DispatchSpawnChoice(&spawner, &s_spawner);
}

/** Places bullets until they are an item to carry. */
static TrialsItem find_item(void) {
    for (int i = 0; i < DROPS; i++) {
        drop(BULLETS);
        if (s_drop.carried != 0) {
            return (TrialsItem)(s_drop.carried - 1);
        }
    }
    Test_Check(false, "no drop was an item to carry");
    return TRIALS_NO_ITEM;
}

static int held(const TrialsRun *run) {
    int count = 0;
    for (int item = 0; item < TRIALS_ITEMS; item++) {
        count += run->bag[item];
    }
    return count;
}

/** The bag of a new climb holds one item of the seven. */
static void a_climb_starts_with_one(void) {
    Test_Check(held(climb()) == 1, "one item waits in the bag");
}

/** One of four drops of ammunition and health is an item, of every kind and in the model of that kind. A weapon and a special drop never
 * are. */
static void some_drops_are_items(void) {
    static const s32 models[TRIALS_ITEMS] = {3751, 3033, 3750, 3014, 3012, 3016, ULTRA_MODEL};
    unsigned seen = 0;
    int items = 0;
    (void)match();
    for (int i = 0; i < DROPS; i++) {
        const s32 plain = i % 2 == 0 ? BULLETS : HEALTH;
        drop(plain);
        const int kind = s_drop.carried - 1;
        Test_Check(s_models.ids[0] == (kind < 0 ? plain : models[kind]), "a drop wears the model of what it is");
        items += kind >= 0;
        seen |= kind >= 0 ? 1U << (unsigned)kind : 0U;
    }
    Test_Check(items >= FEWEST && items <= MOST, "about one of four drops is an item");
    Test_Check(seen == (1U << (unsigned)TRIALS_ITEMS) - 1U, "every kind drops");
    for (int i = 0; i < DROPS; i++) {
        const s32 plain = i % 2 == 0 ? BORE : RANDOM_POWER;
        drop(plain);
        Test_Check(s_drop.carried == 0 && s_models.ids[0] == plain, "a weapon and a special drop stay");
    }
}

/** The players of the run take an item into the bag and get nothing else of it. An opponent leaves it. */
static void a_player_picks_it_up(void) {
    TrialsRun *run = match();
    const TrialsItem item = find_item();
    Test_Check(!Pickup_CanCollect(&s_drop, &s_players[OPPONENT]), "an opponent walks past it");
    s_recycled = 0;
    Pickup_TryCollectActor(&s_players[OPPONENT], &s_drop);
    Test_Check(held(run) == 0 && s_recycled == 0, "and cannot take it");

    Test_Check(Pickup_CanCollect(&s_drop, &s_players[ME]) && Pickup_CanCollect(&s_drop, &s_players[PARTNER]), "either player may");
    s_sound = 0;
    Pickup_TryCollectActor(&s_players[PARTNER], &s_drop);
    Test_Check(run->bag[item] == 1 && held(run) == 1 && s_recycled == 1 && s_sound != 0, "it goes into the bag with a sound");
    Test_Check(s_players[PARTNER].health == WHOLE / 2 && s_players[PARTNER].ammo[0] == 0, "and has no effect yet");

    drop(BULLETS);
    while (s_drop.carried != 0) {
        drop(BULLETS);
    }
    Pickup_TryCollectActor(&s_players[OPPONENT], &s_drop);
    Test_Check(held(run) == 1 && s_players[OPPONENT].ammo[0] == BULLET_ROUNDS, "a plain drop works as ever");
}

/** Four items fill the bag. Then the arena drops none, and one that still lies there stays. */
static void four_fill_the_bag(void) {
    TrialsRun *run = match();
    (void)find_item();
    const SceneEffect lying = s_drop;
    run->bag[TRIALS_ITEM_ENERGY] = TRIALS_BAG_PLACES;
    Test_Check(!Pickup_CanCollect(&lying, &s_players[ME]), "a full bag takes no fifth item");
    for (int i = 0; i < DROPS; i++) {
        drop(BULLETS);
        Test_Check(s_drop.carried == 0, "and the arena drops none");
    }
    run->bag[TRIALS_ITEM_ENERGY]--;
    Test_Check(find_item() != TRIALS_NO_ITEM, "a free place brings them back");
}

/** What was found is used from the map and works in the next match. */
static void it_works_in_the_next_match(void) {
    static const TrialsResult lost = {.won = false};
    TrialsRun *run = match();
    while (find_item() != TRIALS_ITEM_BULLETS) {
    }
    Pickup_TryCollectActor(&s_players[ME], &s_drop);
    TrialsMatch_Frame();
    Test_Check(s_players[ME].ammo[0] == 0, "not in the match it was found in");
    Test_Check(TrialsRun_Finish(run, &lost) == MOTECH_OK && run->bag[TRIALS_ITEM_BULLETS] == 1, "a loss keeps it");
    Test_Check(TrialsRun_Use(run, TRIALS_ITEM_BULLETS) == MOTECH_OK && TrialsMatch_Start() != nullptr, "it is used for the next one");
    stand();
    TrialsMatch_Frame();
    Test_Check(s_players[ME].ammo[0] == BULLET_ROUNDS, "where it gives its bullets");
    Test_Check(TrialsRun_Finish(run, &lost) == MOTECH_OK && run->bag[TRIALS_ITEM_BULLETS] == 0, "and then it is gone");
}

/** A gold light marks an item to carry. */
static void a_light_marks_it(void) {
    (void)match();
    (void)find_item();
    s_lights = 0;
    (void)Pickup_DrawDressed((struct StaticObject *)(void *)&s_drop);
    Test_Check(s_lights == 1, "an item to carry shines");
}

/** The Trials of the cartridge, a match of its own and the map of a pack drop what they always did and carry nothing. */
static void other_matches_keep_their_drops(void) {
    static const u8 modes[] = {0, TRIAL, TRIAL_PAIR};
    TrialsRun *run = match();
    for (size_t mode = 0; mode < sizeof modes; mode++) {
        g_gameSettings.controllerMode = modes[mode];
        for (int i = 0; i < DROPS; i++) {
            drop(i % 2 == 0 ? BULLETS : HEALTH);
            Test_Check(s_drop.carried == 0 && s_models.ids[0] == s_asked, "a Trial of the cartridge keeps its drops");
        }
        Pickup_TryCollectActor(&s_players[ME], &s_drop);
        Test_Check(held(run) == 0 && s_players[ME].health > WHOLE / 2, "and its pickups work at once");
        s_players[ME].health = WHOLE / 2;
    }

    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    const TrialsProvider *endless = run->provider;
    TrialsProvider authored = *endless;
    authored.endless = false;
    run->provider = &authored;
    for (int i = 0; i < DROPS; i++) {
        drop(BULLETS);
        Test_Check(s_drop.carried == 0, "the map of a pack keeps its drops");
    }
    run->provider = endless;
}

/**
 * Runs the tests.
 * @return 0 when every test passes.
 */
int main(void) {
    s_engine = motech_engine_create(nullptr);
    Test_Check(s_engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(s_engine)) == MOTECH_OK, "the options a run reads");
    Sys_EngineBind(s_engine);
    Test_Check(motech_cvar_set(motech_engine_cvars(s_engine), "g_rngSeed", "7") == MOTECH_OK, "the seed is pinned");
    Com_RngReseed(1);
    g_localPlayerProfiles[0].player = -1; /* no card, so the save stays in memory */
    g_localPlayerProfiles[1].player = -1;
    g_world.modelIds = &s_models;
    s_fighter.health.health = 100;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++) {
        s_fighter.record.caps[i] = CAPACITY;
    }
    a_climb_starts_with_one();
    some_drops_are_items();
    a_player_picks_it_up();
    four_fill_the_bag();
    it_works_in_the_next_match();
    a_light_marks_it();
    other_matches_keep_their_drops();
    g_gameSession.menu[0].m_Players = nullptr;
    g_gameSession.menu[0].count = 0;
    TrialsFlow_Shutdown();
    motech_engine_destroy(s_engine);
    puts("netherscape_items: ok");
    return 0;
}
