/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The special player models of the real table, seen through the real pickup, voice, aim HUD and walking code. Each check
 * also runs an ordinary player, so a reader that misses its entry fails here. A Frag Tag monkey that reaches its platform is
 * drawn before the round gives it its own definition back, so the table must hold the monkey too. */
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/WORLD.H"
#include "AI/PLAYER/PLAYER_MODEL_AND_HELD_WEAPON_RENDERING.H"
#include "LEVEL/ACTION_UPDATEBREAKABLEPROXIMITY.H"
#include "test_check.h"
#include "match_roles.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

extern float g_playerWalkAnimationSwapTime;
extern float g_playerWalkFireFA0Duration;
extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Playerai_SelectCharacterSound(SharedPlayer *player, s32 baseSoundId);
extern void Playerai_LoadActorModel(void *actor);
extern void Playerai_DrawAimHud(SharedPlayer *player, void *view);
extern void Playerai_UpdateWalkingMovement(struct SharedPlayer *sharedPlayer, struct LevelActor *bodyActor, f32 frameStep);

enum { BODY_MODEL = 1120, FIRST_MODEL = 1121, SECOND_MODEL = 1122, FRAG_TAG_MODEL = 1123, VOICE = 5015 };

static SharedPlayer player;
static Shared_PlayerSettingsRecord settings;
static union {
    ActorHealthDefinition health;
    struct Character record;
    ActorDefinitionHeader header;
} character;

/* The linker sends these calls of the game here (see CMakeLists.txt), so a player is drawn without a level. */
#define WRAPS(symbol) __asm__("__wrap_" #symbol)

static s32 worn_model;

/** Notes the model that the game picks for a player. */
void change_model(Shared_World *world, void *actor, s32 model, s32 animation) WRAPS(Scene_ChangeInstanceModel);
void change_model(Shared_World *world, void *actor, s32 model, s32 animation)
{
    (void)world, (void)actor, (void)animation;
    worn_model = model;
}

/** Stands in for the light of the level. */
void sample_lighting(void *world, void *position, void *lighting) WRAPS(Scene_SampleWorldLighting);
void sample_lighting(void *world, void *position, void *lighting)
{
    (void)world, (void)position, (void)lighting;
}

/** Stands in for the picture of an actor. */
void draw_actor(void *actor, void *view) WRAPS(Gobjinst_DrawVisibleCachedActor);
void draw_actor(void *actor, void *view)
{
    (void)actor, (void)view;
}

/** Stands in for the height of a model. */
f32 actor_height(void *actor) WRAPS(Gobjinst_GetActorHeight);
f32 actor_height(void *actor)
{
    (void)actor;
    return 1.0f;
}

/** Stands in for a flat sound. */
uint32_t sound_flat(uint32_t cue) WRAPS(G_SoundFlat);
uint32_t sound_flat(uint32_t cue)
{
    (void)cue;
    return 0;
}

/** Gives the test a living player of a model, outside a Frag Tag match. */
static void reset_player(u16 model)
{
    memset(&player, 0, sizeof player);
    memset(&settings, 0, sizeof settings);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    character.health.health = 100;
    player.actor.kind = 1;
    player.actor.type = model;
    player.actor.flags = 0x300000;
    player.actor.definition = &character;
    player.record = &settings;
    player.health = 100 * 256;
}

static void check_table(void)
{
    Test_Check(sizeof g_playerSpecialModelIds == 3 * sizeof(s32), "the table holds three models");
    Test_Check(g_playerSpecialModelIds[0] == FIRST_MODEL, "the first special model");
    Test_Check(g_playerSpecialModelIds[1] == SECOND_MODEL, "the second special model");
    Test_Check(g_playerSpecialModelIds[2] == FRAG_TAG_MODEL, "the third special model");
    Test_Check(g_fragTagModelId == g_playerSpecialModelIds[2], "the third special model is the Frag Tag model");
    /* Every character of the roster has a model, the two special ones included. */
    enum { SPECIAL_CHARACTER = 17 };
    for (int character_index = 0; character_index < SPECIAL_CHARACTER; character_index++)
        Test_Check(g_characterModelIds[character_index] == BODY_MODEL, "an ordinary character wears the shared body");
    Test_Check(sizeof g_characterModelIds / sizeof g_characterModelIds[0] == SPECIAL_CHARACTER + 3 &&
                   g_characterModelIds[SPECIAL_CHARACTER] == FIRST_MODEL &&
                   g_characterModelIds[SPECIAL_CHARACTER + 1] == SECOND_MODEL &&
                   g_characterModelIds[SPECIAL_CHARACTER + 2] == FRAG_TAG_MODEL,
               "characters 17 to 19 wear the three special models");
    for (int character_index = 0; character_index < CHARACTER_BODIES; character_index++)
        Test_Check(Character_ModelId(character_index) == g_characterModelIds[character_index],
                   "the lookup gives a character its own entry");
    static const s32 unknown[] = {INT32_MIN, INT16_MIN, -1, CHARACTER_BODIES, INT16_MAX, INT32_MAX};
    for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; i++)
        Test_Check(Character_ModelId(unknown[i]) == BODY_MODEL, "an index of no character wears the shared body");
}

/** Draws the player and returns the model it wears. */
static s32 drawn_model(void)
{
    worn_model = 0;
    Player_DrawPlayerModel(&player, NULL);
    return worn_model;
}

/** The platform frees a monkey after the players step. The picture of that step still shows the body of the monkey. */
static void check_freed_monkey(void)
{
    enum { TAG_PLATFORM = 1614, PLATFORM_ON = 1 };
    ActorDefinitionHeader base = {0};
    LevelActor platform = {.type = TAG_PLATFORM, .definition = &base};
    Dest touched = {.requestedState = PLATFORM_ON};
    reset_player(FRAG_TAG_MODEL);
    player.record = &g_gameSettings.playerSettings[0];
    g_gameSettings.local = 1;
    character.header.character = FRAG_TAG_CHARACTER;
    g_gameSession.menu[0].m_ActiveList.head = &player;
    Test_Roles(ROLES_FRAG_TAG);
    G_MonkeyMark(player.record);
    Test_Check(drawn_model() == FRAG_TAG_MODEL, "a monkey wears the Frag Tag model");

    Action_UpdateBreakableProximity(&platform, &touched);
    Test_Check(touched.triggered == 1 && !G_IsMonkey(player.record), "the platform frees the monkey");
    Test_Check(drawn_model() == FRAG_TAG_MODEL, "a freed monkey is drawn with its body until the round goes on");
    worn_model = 0;
    Playerai_UpdateCharacterModel(&player);
    Test_Check(worn_model == FRAG_TAG_MODEL, "every reader of the table finds the body of a freed monkey");

    static const s16 unknown[] = {INT16_MIN, -1, CHARACTER_BODIES, INT16_MAX};
    for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; i++) {
        character.header.character = unknown[i];
        Test_Check(drawn_model() == BODY_MODEL, "a definition of no character is drawn with the shared body");
    }
    character.header.character = 0;
    Test_Check(drawn_model() == BODY_MODEL, "a fighter wears its own body again");
    G_RolesEnd();
    g_gameSession.menu[0].m_ActiveList.head = NULL;
}

/** A player has the body of the character in the seat from the moment the seat is filled and before anything draws it, as the pose, the
 * hit test and the dead body of a first person player read it with no draw before them. */
static void check_body_before_a_draw(void)
{
    enum { FIGHTER = 11, NUMBERS = 21, SKIN = 2 };
    static _Alignas(8) struct {
        s32 head[NUMBERS + 1]; /* the count, the place of each definition and the end */
        union {
            ActorDefinitionHeader header;
            u8 bytes[264];
        } of[NUMBERS - 1];
    } pack;
    void *const before = g_world.actorDefinitions;
    static_assert(sizeof pack.of / sizeof pack.of[0] == CHARACTER_BODIES, "a definition for each character and the monkey");
    pack.head[0] = CHARACTER_BODIES;
    for (int i = 0; i < CHARACTER_BODIES; i++) {
        pack.head[1 + i] = (s32)(offsetof(typeof(pack), of) + (size_t)i * sizeof pack.of[0]);
        /* the parts run against the numbers, so neither stands for the other */
        pack.of[i].header = (ActorDefinitionHeader){.kind = FIGHTER, .character = (s16)i, .first = (s8)(CHARACTER_BODIES - i)};
    }
    pack.head[1 + CHARACTER_BODIES] = sizeof pack;
    g_world.actorDefinitions = (void *)&pack;
    for (int i = 0; i < FRAG_TAG_CHARACTER; i++) {
        reset_player(BODY_MODEL);
        player.slot = i;
        player.actor.team = 0;
        Playerai_InitializePlayerHealth(&player);
        Test_Check(player.actor.definition == &pack.of[i] && player.actor.team == CHARACTER_BODIES - i, "a new life has the body of the seat");
        player.actor.team = 0;
        Playerai_LoadActorModel(&player);
        Test_Check(player.actor.definition == &pack.of[i] && player.actor.team == CHARACTER_BODIES - i, "and so has a new level");
        settings.character = (s8)i;
        (void)Playerai_SelectCharacterSound(&player, VOICE);
        Test_Check(settings.character == i, "and its voice leaves the seat as it is");
    }
    reset_player(FRAG_TAG_MODEL);
    player.record = &g_gameSettings.playerSettings[0];
    Test_Roles(ROLES_FRAG_TAG);
    G_MonkeyMark(player.record);
    g_matchRoundCounters.m_nFragTagSkin = SKIN;
    Playerai_InitializePlayerHealth(&player);
    Test_Check(player.actor.definition == &pack.of[FRAG_TAG_CHARACTER] && player.actor.team == SKIN, "a monkey has its own body in its palette");
    G_RolesEnd();
    g_world.actorDefinitions = before;
}

/** The first two models collect what an ordinary full player leaves. */
static void check_pickups(void)
{
    static const struct { u16 model; s32 collects; } rows[] = {
        {BODY_MODEL, 0}, {FIRST_MODEL, 1}, {SECOND_MODEL, 1}, {FRAG_TAG_MODEL, 0},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        LevelActor powerup = {.kind = 1, .type = (u16)g_pickupPowerupDefinitions[0].head.id};
        LevelActor weapon = {.kind = 1, .type = (u16)g_pickupWeaponDefinitions[0].head.id};
        reset_player(rows[i].model);
        Test_Check(Pickup_CanCollect(&powerup, &player) == rows[i].collects, "a held powerup is for the first two models");
        Test_Check(Pickup_CanCollect(&weapon, &player) == rows[i].collects, "full ammunition is for the first two models");
    }
}

/** Every special model has a voice of its own. */
static void check_voices(void)
{
    static const s32 skins[] = {1300, 1500, 1400};
    reset_player(BODY_MODEL);
    Test_Check(Playerai_SelectCharacterSound(&player, VOICE) == VOICE, "an ordinary player keeps the voice of its character");
    reset_player(FIRST_MODEL);
    Test_Check(Playerai_SelectCharacterSound(&player, VOICE) == VOICE + 400, "the voice of the first model");
    reset_player(SECOND_MODEL);
    Test_Check(Playerai_SelectCharacterSound(&player, VOICE) == VOICE + 1000, "the voice of the second model");
    for (int skin = 0; skin < 3; skin++) {
        reset_player(FRAG_TAG_MODEL);
        g_gameSettings.counters.m_nFragTagSkin = skin;
        Test_Check(Playerai_SelectCharacterSound(&player, VOICE) == VOICE + skins[skin], "the voice of the Frag Tag skin");
    }
}

/** The first two models aim with an icon of their own. */
static void check_aim_hud(void)
{
    static const u16 models[] = {FIRST_MODEL, SECOND_MODEL};
    for (int i = 0; i < 2; i++) {
        GameplayCamera view;
        memset(&view, 0, sizeof view);
        view.clipPlanes[5].w = -1.0f; /* the icon is behind the camera, so nothing is drawn */
        reset_player(models[i]);
        player.icons = 1;
        player.target = -1;
        player.carried = 730;
        Playerai_DrawAimHud(&player, &view);
        Test_Check(player.carried == 770, "the first two models aim with their own icon");
    }
}

/** Walks one tick from an animation at a time of its track and returns the animation that follows. */
static s32 walk(u16 model, s32 animation, f32 time)
{
    static LevelActor body;
    static struct Model shape;
    memset(&body, 0, sizeof body);
    memset(&shape, 0, sizeof shape);
    body.definition = &shape;
    reset_player(model);
    player.locked = 1;
    player.frozen = 1;
    player.movementSpeed = 1.0f;
    player.animationId = animation;
    player.actor.currentTrack.time = time;
    Playerai_UpdateWalkingMovement(&player, &body, g_frameElapsedTime);
    return player.animationId;
}

/** The first model finishes its attack before it walks. The Frag Tag model changes its step. */
static void check_walking(void)
{
    Test_Check(walk(BODY_MODEL, 4000, 0.0f) == 2010, "an ordinary player walks at once");
    Test_Check(walk(FIRST_MODEL, 4000, 0.0f) == 4000, "the first model finishes its first attack");
    Test_Check(walk(FIRST_MODEL, 4100, 0.0f) == 4100, "the first model finishes its second attack");
    Test_Check(walk(FIRST_MODEL, 4000, 100.0f) == 2010, "the first model walks after its attack");
    Test_Check(walk(SECOND_MODEL, 4000, 0.0f) == 2010, "the second model walks at once");
    Test_Check(walk(BODY_MODEL, 2010, 100.0f) == 2010, "an ordinary player keeps its step");
    Test_Check(walk(FRAG_TAG_MODEL, 2010, 100.0f) == 2011, "the Frag Tag model changes its step");
    Test_Check(walk(FRAG_TAG_MODEL, 2011, 0.0f) == 2010, "the Frag Tag model returns to its first step");
    /* Both limits belong to the later side, so a track that any tick rate lands exactly on them has passed them. */
    Test_Check(walk(FIRST_MODEL, 4000, nextafterf(g_playerWalkFireFA0Duration, 0.0f)) == 4000,
               "the first attack still runs just before its end");
    Test_Check(walk(FIRST_MODEL, 4000, g_playerWalkFireFA0Duration) == 2010, "the first attack is over at its end");
    Test_Check(walk(FRAG_TAG_MODEL, 2010, nextafterf(g_playerWalkAnimationSwapTime, 0.0f)) == 2010,
               "the step holds just before the swap time");
    Test_Check(walk(FRAG_TAG_MODEL, 2010, g_playerWalkAnimationSwapTime) == 2011, "the step changes at the swap time");
}

/**
 * Runs the special model checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    check_table();
    check_freed_monkey();
    check_body_before_a_draw();
    check_pickups();
    check_voices();
    check_aim_hud();
    check_walking();
    puts("player special models: ok");
    return 0;
}
