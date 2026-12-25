/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One pinned seed gives one Frag Tag skin and one bot seating. The skin comes from the event generator of the original
 * game, so a level load takes no number of the stream that seats and spawns the bots. The real match reseed, demo seating
 * and skin draw run over the real random layers. The engine calls are fakes. */
#include <string.h>

#include "TYPES.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/JOIN_PLAYER_NAMES.H"
#include "FRONTEND/RANDOM_SETUPRANDOMTEAMS.H"
#include "PORT/GAME_OPTIONS.H"
#include "motech/shared_random.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

extern void Scene_CollectSecondarySpecialActors(Shared_World *scene);

/* The original game loads five levels before its first match, so the match takes the sixth skin: the small raptor. */
enum { SEED = 7, NAMES = 51, FIRST_SEAT = 4, SEATS = 4, RAPTOR = 1 };
/* 100 shuffles of two draws, the bot count and the split. The costumes and the arena follow. */
enum { DRAWS_BEFORE_COSTUMES = 202 };

struct Shared_Game g_gameSettings;
LevelGoal g_currentResultMode;
SceneSpecialActors g_sceneSpecialActorTables;
void *g_sceneSpecialModelBd6Actor;
JoinNameEntry g_joinPlayerNamesDefault[NAMES];
void *g_characterPreviewTextReferenceShared1[1];
void *g_slotSelectionTextReferenceShared3[1];

static char seed_text[24];
static uint64_t run_seed;

s32 Key_FindKeyIndex(s32 key) {
    return key;
}
MoTechEngine *Sys_Engine(void) {
    return NULL;
}
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return NULL;
}
const MoTechCvar *motech_cvar_find(const MoTechCvarRegistry *registry, const char *name) {
    static MoTechCvar cvar;
    (void)registry;
    Test_Check(!strcmp(name, MOTECH_CVAR_G_RNGSEED), "the match start reads the seed cvar");
    cvar.string = seed_text;
    return &cvar;
}
int motech_engine_reset_rng(MoTechEngine *engine) {
    (void)engine;
    Com_RngReseed(run_seed);
    return MOTECH_OK;
}
void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}

/** Boots a run: the engine seeds the layers and the title level loads. A pin of 0 leaves the seed of the run free. */
static void boot(uint64_t seed, uint64_t pin) {
    run_seed = seed;
    (void)snprintf(seed_text, sizeof seed_text, "%llu", (unsigned long long)pin);
    Com_RngReseed(seed);
}

/** Loads one level with no placed actor and gives the skin it picked. */
static int load_level(void) {
    static Shared_World world;
    g_gameSettings.counters.m_nFragTagSkin = -1;
    Scene_CollectSecondarySpecialActors(&world);
    return g_gameSettings.counters.m_nFragTagSkin;
}

/** Checks the seats, the arena and the first draw a bot makes after the level load, all from one seed. */
static void check_match(uint64_t seed) {
    MoTechSharedRandom expected;
    motech_shared_random_start(&expected, seed);
    MoTechRng *stream = motech_shared_random_authority(&expected);
    for (int i = 0; i < DRAWS_BEFORE_COSTUMES; ++i)
        (void)motech_rng_next_u32(stream);

    G_MatchReseed();
    Random_SetupRandomTeams();
    for (int i = 0; i < SEATS; ++i) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[FIRST_SEAT + i];
        if (seat->enabled == 1)
            Test_Check(seat->variant == (int)(motech_rng_next_u32(stream) >> 1U) % 3, "the costumes follow the seed");
    }
    (void)motech_rng_next_u32(stream); /* the arena */
    Test_Check(load_level() == RAPTOR, "a pinned seed loads its first match with the raptor skin");
    Test_Check(motech_rng_next_u32(Com_RngSharedAuthority()) == motech_rng_next_u32(stream),
               "the level load leaves the bot stream where the seating left it");
}

int main(void) {
    static const int characters[SEATS] = {3, 5, 0, 8};
    static char name[] = "BOT";
    for (int i = 0; i < NAMES; ++i)
        g_joinPlayerNamesDefault[i].names = name;

    boot(SEED, SEED);
    (void)load_level();
    check_match(SEED);
    int seated = 0;
    for (int i = 0; i < SEATS; ++i) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[FIRST_SEAT + i];
        if (seat->enabled != 1)
            continue;
        Test_Check(seat->character == characters[i], "seed 7 seats its bots in one order");
        ++seated;
    }
    Test_Check(seated >= 2, "a demo seats two bots or more");

    /* A match later in the run repeats the first, whatever drew before it. */
    for (int i = 0; i < 100; ++i)
        (void)Com_RngSharedEvent();
    check_match(SEED);
    /* The original game never seeds the event generator, so another seed keeps the skin. */
    boot(SEED + 1, SEED + 1);
    check_match(SEED + 1);

    /* A run with no pinned seed goes on from the title, as the original game does: the reset leaves it alone. */
    boot(SEED, 0);
    Test_Check(load_level() == 1 && load_level() == 2, "the intro and the title draw the fourth and the fifth skin");
    G_MatchReseed();
    Test_Check(load_level() == RAPTOR && load_level() == 0 && load_level() == 0 && load_level() == 1 && load_level() == 2,
               "later loads go on through the original sequence");
    puts("frag_tag_skin: ok");
    return 0;
}
