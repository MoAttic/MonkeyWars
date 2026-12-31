/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pickups of a real Trials run. TrialsFlow_Begin starts the run and the map moves its cursor, so the theme comes all the way
 * from the room that is played. A test that names the theme itself does not see a flow that forgets to tell it. The map, the
 * arena and the sounds are the test's own, and all between them is the game. */
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/PICKUP_LOOK.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "audio/s_events.h"
#include "level/level_build.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/select_state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HEALTH = 1722, GAME_SOUND = 3560, PACK_SOUND = 70000 };

static uint32_t placed;
static char asked[256];
static const Pack_Arena *arena;

/* ---- the seams ---- */

struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character) { return (void)world, (void)kind, (void)character, nullptr; }
int UI_ScreenRefresh(int owner) { return (void)owner, MOTECH_OK; }
const Level *Level_InPlay(void) { return (const Level *)arena; }
const Pack_Arena *Level_ArenaOf(const Level *level) { return (const Pack_Arena *)level; }
bool G_PackLevelCue(const char *cue, CVector3 position, intptr_t owner) { return (void)cue, (void)position, (void)owner, false; }
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue) {
    Test_Check(kind == S_OWNER_PICKUP, "a pickup asks for cues of its own");
    if (strcmp(cue, "announce") == 0) {
        return 0;
    }
    Com_Text(asked, sizeof asked, "%s/%s/%s", pack, owner, cue);
    return PACK_SOUND;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position, (void)owner;
    placed = cue;
    return 1;
}
uint32_t G_SoundFlat(uint32_t cue) { return (void)cue, 1; }

/* ---- a map whose first rooms are themed by two packs and by the game ---- */

static const char *const k_themes[] = {"alpha", "beta", ""};
enum { THEMES = 3 };

/** A page of The Netherscape, which keeps every rule of a page, with the themes of the test on its rooms in turn. The map starts with a room
 * of each theme open. */
static int themed_page(void *self, uint64_t run_seed, int number, const TrialsRerolls *rerolls, TrialsPage *out) {
    const TrialsProvider *endless = Trials_Endless();
    (void)self;
    const int status = endless->page(endless->self, run_seed, number, rerolls, out);
    for (int i = 0; status == MOTECH_OK && i < out->rooms; i++) {
        Com_Text(out->room[i].theme, sizeof out->room[i].theme, "%s", k_themes[i % THEMES]);
    }
    for (int i = 0; status == MOTECH_OK && number == 0 && i < THEMES; i++) {
        out->start[i] = out->room[i].id;
        out->starts = i + 1;
    }
    return status;
}

static const TrialsProvider k_map = {.key = "alpha:climb", .title = "CLIMB", .lives = 3, .page = themed_page};
const TrialsProvider *Trials_AuthoredFind(const char *key) { return strcmp(key, k_map.key) == 0 ? &k_map : nullptr; }

static void add_pack(const char *pack) {
    char why[256] = "";
    Pack_PickupDef *const defs = calloc(1, sizeof(Pack_PickupDef));
    Test_Check(defs != nullptr, "a pack is made");
    Pack_PickupSet set = {.defs = defs, .count = 1};
    Com_Text(set.pack, sizeof set.pack, "%s", pack);
    set.defs[0] = (Pack_PickupDef){.id = "health_25", .role = PACK_ROLE_HEALTH};
    Pack_PickupLook *look = &set.defs[0].looks[PACK_PICKUP_BASE];
    *look = (Pack_PickupLook){.there = true, .motion = {.spin = 75, .scale = 1}};
    Com_Text(look->model, sizeof look->model, "models/%s/health.glb", pack);
    Com_Text(look->voice, sizeof look->voice, "health_25");
    if (Pack_PickupsRegister(&set, why, sizeof why) != MOTECH_OK) {
        (void)fprintf(stderr, "%s\n", why);
    }
    Test_Check(set.defs == nullptr, "the registry takes the pack");
}

/** Checks the look and the sound of a health pickup against the pack that has to dress it, empty for the game. */
static void expect(const char *pack) {
    char model[64] = "", cue[64] = "";
    Pack_PickupView view;
    if (pack[0] != '\0') {
        Com_Text(model, sizeof model, "models/%s/health.glb", pack);
        Com_Text(cue, sizeof cue, "%s/health_25/pickup", pack);
    }
    placed = 0;
    asked[0] = '\0';
    Test_Check(Pickup_ViewOf(HEALTH, &view), "the item is a pickup");
    Test_Check(strcmp(view.look->model, model) == 0, "the pickup looks as the pack of the room says");
    Pickup_SoundTaken(HEALTH, (CVector3){0, 0, 0});
    Test_Check(strcmp(asked, cue) == 0, "it asks that pack for its sound");
    Test_Check(placed == (pack[0] != '\0' ? PACK_SOUND : GAME_SOUND), "and plays it");
}

int main(void) {
    static const Pack_Arena yard = {.pack = "beta", .id = "yard"};
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options a run reads");
    Sys_EngineBind(engine);
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "g_rngSeed", "7") == MOTECH_OK, "each run of the test climbs one map");
    add_pack("alpha");
    add_pack("beta");
    g_localPlayerProfiles[0].player = -1; /* no card, so the save stays in memory */
    g_gameSettings.controllerMode = PLAY_MODE_TRIALS_GRAPH;
    expect(""); /* no run yet */

    g_gameSettings.playerSettings[0].enabled = 1;
    Com_Text(UI_SelectStateGet()->trial.campaign.graph, TRIALS_KEY_BYTES, "%s", k_map.key);
    Test_Check(TrialsFlow_Begin() == MOTECH_OK, "the run starts");
    const TrialsRun *run = TrialsFlow_Run();
    Test_Check(run != nullptr && run->page.starts > 1, "with rooms to choose from");
    int seen[THEMES] = {0};
    for (int i = 0; i < run->page.starts; i++) {
        const MwuiAction walk = {.kind = MWUI_ACT_FOCUS, .id = TRIALS_ID_ROOM_FIRST + run->page.start[i]};
        Test_Check(TrialsFlow_MapAction(&walk) == MOTECH_OK && run->at == run->page.start[i], "the cursor goes to the room");
        const char *theme = TrialsPage_Room(&run->page, run->at)->theme;
        arena = nullptr;
        expect(theme);
        arena = &yard; /* a room without a theme takes the pack of its arena */
        expect(theme[0] != '\0' ? theme : yard.pack);
        for (int k = 0; k < THEMES; k++) {
            seen[k] += strcmp(theme, k_themes[k]) == 0;
        }
    }
    Test_Check((seen[0] > 0) + (seen[1] > 0) + (seen[2] > 0) > 1, "the rooms differ in their themes");

    arena = nullptr;
    g_gameSettings.controllerMode = 0;
    expect(""); /* the theme of a run that is kept stays out of another match */
    TrialsFlow_Shutdown();
    Pack_PickupsClose();
    motech_engine_destroy(engine);
    puts("pickup_theme: ok");
    return 0;
}
