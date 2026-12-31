/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the tests of the MoA scripts share: a pack with the built scripts, a real MoTech engine around a small world and
 * the three runs that have to agree. The first run is straight, the second goes back after wrong guesses and the third loads
 * the save of the middle of the first.
 */
#ifndef PACK_MOA_FIXTURE_H
#define PACK_MOA_FIXTURE_H

#include <inttypes.h>

#include "assets/pack_moa.h"
#include "motech/engine.h"
#include "pack_fixture.h"

enum { MF_TICKS = 160, MF_MIDDLE = 60, MF_GUESSED = 3, MF_GUESS_EVERY = 8, MF_SAVE_BYTES = 1 << 17, MF_SOUND = 1, MF_FLASH = 2 };

/** What a world shares with the fixture. It is the first member of the world. */
typedef struct Stage {
    const MoTechHost *host;
    MoTechVfs *vfs;
    Pack_Moa *moa;
    MoTechSharedRandom random;
    void *memory;  /* the tick state of the world */
    size_t memory_bytes;
    size_t hashed_bytes; /* the first bytes of it, which have no padding */
    uint32_t *wrong;     /* in the memory: the input of this tick is a wrong guess */
    bool guessing;       /* the ticks that run now are taken back */
    uint32_t faults, lines; /* of the log */
    MoTechStatePart parts[3];
} Stage;

/** One world as the runs need it. */
typedef struct Show {
    void *(*make)(void);
    int (*load)(void *world); /* makes the host and loads the scripts */
    void (*tick)(void *world);
    void (*heard)(void *world, const MoTechTickEvent *event);
    void (*judge)(const void *world, bool straight); /* after the last tick */
    MoTechTickRate rate;
    uint64_t hash; /* after the last tick, alike on every machine */
} Show;

/** A world with the engine around it. */
typedef struct Game {
    const Show *show;
    Stage *stage;
    MoTechGameModApi mod;
    MoTechEngine *engine;
    MoTechStateSet set;
} Game;

/** Writes a built script into a pack of the tree. */
static void mf_script(const char *root, const char *pack, const char *folder, const char *script)
{
    char from[512], path[256];
    const char *modules = getenv("MOA_MODULES");
    if (!modules || snprintf(from, sizeof from, "%s/%s/%s.wasm", modules, folder, script) < 0) exit(2);
    if (snprintf(path, sizeof path, "data/%s/scripts/%s/%s.wasm", pack, folder, script) < 0) exit(2);
    FILE *file = fopen(from, "rb");
    static uint8_t bytes[1 << 16];
    const size_t size = file ? fread(bytes, 1, sizeof bytes, file) : 0;
    if (size == 0 || size == sizeof bytes || fclose(file) != 0) {
        perror(from);
        exit(2);
    }
    fx_write(root, "base", path, bytes, size);
}

/* ---- the scene, of which a world replaces what it plays with ---- */

static bool mf_no(void *self, MoaEntity entity)
{
    (void)self;
    (void)entity;
    return false;
}

static bool mf_may_not(void *self, MoaEntity actor, MoaEntity thing)
{
    (void)actor;
    return mf_no(self, thing);
}

static void mf_stay(void *self, MoaEntity entity, const MoTechMoaTravel *way)
{
    (void)self;
    (void)entity;
    (void)way;
    CHECK(!"a script moved what does not move");
}

static void mf_show(void *self, MoaEntity entity, bool shown)
{
    (void)self;
    (void)entity;
    CHECK(shown);
}

static MoTechVec3 mf_place(void *self, MoaEntity entity)
{
    (void)self;
    return motech_vec3((float)entity, 0, 0);
}

static float mf_light(void *self, MoaEntity entity, uint32_t group)
{
    (void)self;
    (void)entity;
    return (float)group;
}

static void mf_set_light(void *self, uint32_t group, float level)
{
    (void)self;
    CHECK(group == 0 && level < 0);
}

static MoTechMoaScene mf_scene(Stage *stage)
{
    return (MoTechMoaScene){.self = stage, .alive = mf_no, .is_player = mf_no, .may_act = mf_may_not, .at_goal = mf_no,
                            .travel = mf_stay, .show = mf_show, .place = mf_place, .light_level = mf_light,
                            .set_light = mf_set_light, .random = &stage->random};
}

/* ---- the game module ---- */

static int mf_save(void *self, void *bytes, size_t capacity, size_t *size)
{
    const Stage *stage = self;
    if (capacity < stage->memory_bytes) return MOTECH_ERR_FULL;
    memcpy(bytes, stage->memory, stage->memory_bytes);
    *size = stage->memory_bytes;
    return MOTECH_OK;
}

static int mf_restore(void *self, const void *bytes, size_t size)
{
    const Stage *stage = self;
    if (size != stage->memory_bytes) return MOTECH_ERR_FORMAT;
    memcpy(stage->memory, bytes, size);
    return MOTECH_OK;
}

static int mf_hash(void *self, uint64_t *out)
{
    const Stage *stage = self;
    *out = motech_state_mix(MOTECH_STATE_HASH_START, stage->memory, stage->hashed_bytes);
    return MOTECH_OK;
}

static int mf_init(void *self, const MoTechHost *host)
{
    const Game *game = self;
    game->stage->host = host;
    const int status = game->show->load(game->stage);
    if (status != MOTECH_OK) (void)fprintf(stderr, "the scripts do not load: %s\n", motech_status_name(status));
    return status;
}

static void mf_shutdown(void *self)
{
    const Game *game = self;
    Pack_MoaDestroy(game->stage->moa);
}

static void mf_tick(void *self, double seconds)
{
    const Game *game = self;
    (void)seconds;
    motech_shared_random_advance(&game->stage->random);
    game->show->tick(game->stage);
    *game->stage->wrong = 0;
}

static void mf_render(void *self, double alpha)
{
    (void)self;
    (void)alpha;
}

static void mf_input(void *self, const MoTechInputEvent *event)
{
    const Game *game = self;
    (void)event;
    *game->stage->wrong = 1;
}

static void mf_reseed(void *self, uint64_t seed)
{
    const Game *game = self;
    motech_shared_random_start(&game->stage->random, seed);
}

static int mf_state(void *self, MoTechStateSet *out)
{
    const Game *game = self;
    Stage *stage = game->stage;
    stage->parts[1] = (MoTechStatePart){.name = "world", .self = stage, .max_bytes = stage->memory_bytes, .save = mf_save,
                                        .restore = mf_restore, .hash = mf_hash};
    int status = Pack_MoaStatePart(stage->moa, &stage->parts[0]);
    if (status == MOTECH_OK) status = motech_shared_random_state_part(&stage->random, &stage->parts[2]);
    *out = (MoTechStateSet){.parts = stage->parts, .count = 3};
    return status;
}

static void mf_event(void *self, const MoTechTickEvent *event)
{
    const Game *game = self;
    CHECK(event->kind == MF_SOUND);
    game->show->heard(game->stage, event);
}

static void mf_log(void *user, int level, const char *message)
{
    Stage *stage = user;
    if (level < MOTECH_LOG_WARN) return;
    stage->lines++;
    stage->faults += strncmp(message, "moa: fault", strlen("moa: fault")) == 0;
    (void)fprintf(stderr, "%s\n", message);
}

/* ---- the runs ---- */

static Game *mf_open(const Show *show)
{
    Game *game = calloc(1, sizeof *game);
    if (!game) exit(2);
    game->show = show;
    game->stage = show->make();
    game->mod = (MoTechGameModApi){.table = MOTECH_TABLE_HEADER(MoTechGameModApi), .self = game, .init = mf_init,
                                   .shutdown = mf_shutdown, .tick = mf_tick, .render = mf_render, .on_input = mf_input,
                                   .reseed = mf_reseed, .state = mf_state, .on_event = mf_event};
    const MoTechEngineConfig config = {.table = MOTECH_TABLE_HEADER(MoTechEngineConfig), .tick_rate = show->rate,
                                       .log = mf_log, .log_user = game->stage};
    const MoTechPluginInfo info = {.table = MOTECH_TABLE_HEADER(MoTechPluginInfo), .kind = MOTECH_PLUGIN_GAMEMOD,
                                   .api_size = sizeof game->mod, .name = "scripts", .api = &game->mod};
    game->engine = motech_engine_create(&config);
    const bool booted = game->engine && motech_engine_register_plugin(game->engine, &info) == MOTECH_OK &&
                        motech_cvar_set(motech_engine_cvars(game->engine), "g_rngSeed", "77") == MOTECH_OK &&
                        motech_engine_boot(game->engine) == MOTECH_OK;
    if (!booted) {
        (void)fprintf(stderr, "the engine does not start\n");
        exit(1);
    }
    CHECK(motech_engine_state(game->engine, &game->set) == MOTECH_OK);
    return game;
}

static void mf_close(Game *game)
{
    motech_engine_shutdown(game->engine);
    motech_engine_destroy(game->engine);
    motech_vfs_destroy(game->stage->vfs);
    free(game->stage);
    free(game);
}

static uint64_t mf_total(const Game *game)
{
    MoTechStateHash hash = {};
    CHECK(motech_state_hash(&game->set, &hash) == MOTECH_OK);
    return hash.total;
}

static void mf_run(Game *game, bool wrong)
{
    const MoTechTickEntry entry = {.kind = MOTECH_TICK_ENTRY_EVENT,
                                   .event = {.type = MOTECH_INPUT_BUTTON, .device = MOTECH_DEVICE_KEYBOARD, .code = 1, .value = 1}};
    CHECK(motech_engine_run_tick(game->engine, &entry, wrong ? 1 : 0) == MOTECH_OK);
}

/** Runs some ticks on wrong input, goes back and leaves the game as it was. */
static void mf_guess(Game *game, uint8_t *block)
{
    size_t size = 0;
    const uint64_t before = mf_total(game);
    CHECK(motech_state_save(&game->set, block, MF_SAVE_BYTES, &size) == MOTECH_OK);
    game->stage->guessing = true;
    for (int i = 0; i < MF_GUESSED; i++) mf_run(game, true);
    game->stage->guessing = false;
    CHECK(mf_total(game) != before);
    CHECK(motech_state_restore(&game->set, block, size) == MOTECH_OK);
    CHECK(mf_total(game) == before);
}

/** Plays a show in the three ways. Every tick has the same hash in each. */
static void mf_play(const Show *show, const char *name)
{
    static uint8_t middle[MF_SAVE_BYTES], block[MF_SAVE_BYTES];
    uint64_t hashes[MF_TICKS];
    size_t size = 0;
    Game *game = mf_open(show);
    for (int i = 0; i < MF_TICKS; i++) {
        if (i == MF_MIDDLE) CHECK(motech_state_save(&game->set, middle, sizeof middle, &size) == MOTECH_OK);
        mf_run(game, false);
        hashes[i] = mf_total(game);
    }
    show->judge(game->stage, true);
    mf_close(game);
    const uint64_t last = hashes[MF_TICKS - 1];
    (void)printf("%s: %d ticks, %zu bytes, hash 0x%016" PRIx64 "\n", name, MF_TICKS, size, last);
    CHECK(last == show->hash);

    game = mf_open(show);
    for (int i = 0; i < MF_TICKS; i++) {
        if (i % MF_GUESS_EVERY == 0) mf_guess(game, block);
        mf_run(game, false);
        CHECK(mf_total(game) == hashes[i]);
    }
    show->judge(game->stage, false);
    mf_close(game);

    game = mf_open(show);
    CHECK(motech_state_restore(&game->set, middle, size) == MOTECH_OK);
    CHECK(mf_total(game) == hashes[MF_MIDDLE - 1]);
    for (int i = MF_MIDDLE; i < MF_TICKS; i++) {
        mf_run(game, false);
        CHECK(mf_total(game) == hashes[i]);
    }
    show->judge(game->stage, false);
    mf_close(game);
}

#endif
