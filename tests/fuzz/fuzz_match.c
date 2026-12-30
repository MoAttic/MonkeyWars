/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A match of any mode, arena, count, fighters and weapons, asked for as the console asks, seated by the game and played with
 * pickups, shots, hits, pauses and rematches. The seats, the pickup tables, the roles and the pause are the game's own. */
#include <string.h>

#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/RUNNER_MATCH.H"
#include "client/cl_runner_match.h"
#include "fuzz.h"
#include "headless_game.h"
#include "motech/status.h"
#include "qcommon/com_matchspec.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);

enum { ACTION_WAIT, ACTION_PICKUP, ACTION_SHOOT, ACTION_HIT, ACTION_HEAL, ACTION_PAUSE, ACTION_PAUSE_ROW, ACTION_REMATCH, ACTION_COUNT };
enum { ARENAS = 36, MODES = 7, TITLE_SCREEN = 3, HEALTH = 100, FULL_HEALTH = HEALTH * 256, CAPACITY = 200, BODY_MODEL = 1120 };

/** The match in play with one fighter in the hands of the player. */
typedef struct Match {
    Com_MatchSpec spec;
    SharedPlayer player;
    /* The definition of a fighter as a pack holds it: its health and the ammunition it can carry. */
    union {
        ActorHealthDefinition health;
        struct Character record;
    } character;
    struct {
        ActorDefinitionHeader header;
        void *payload;
        char bytes[64];
    } item; /* the actor of an item that lies in the arena */
} Match;

static Match s_match;

static int below(MoTechFuzzBytes *setup, int count) { return motech_fuzz_byte(setup) % count; }

static void read_spec(MoTechFuzzBytes *setup, Com_MatchSpec *spec) {
    Com_MatchSpecDefault(spec);
    spec->map = below(setup, ARENAS);
    spec->mode = 1 + below(setup, MODES);
    spec->players = below(setup, COM_MATCH_HUMANS + 1);
    spec->bots = below(setup, COM_MATCH_SEATS + 1);
    spec->difficulty = below(setup, COM_MATCH_SKILL_MAX + 1);
    spec->minutes = below(setup, COM_MATCH_MINUTES_MAX + 1);
    spec->frag_limit = motech_fuzz_byte(setup);
    spec->tag_limit = motech_fuzz_byte(setup);
    spec->viewports = below(setup, COM_MATCH_VIEWS + 1);
    for (int i = 0; i < COM_MATCH_SEATS; i++) {
        spec->characters[i] = below(setup, COM_MATCH_CHARACTERS + 1) - 1;
        spec->weapons[i] = below(setup, COM_MATCH_WEAPONS + 1) - 1;
    }
}

/** Puts a living fighter in seat 0 with no ammunition, no powerup and half its health. */
static void spawn(Match *match) {
    memset(&match->player, 0, sizeof match->player);
    match->character.health.health = HEALTH;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++) {
        match->character.record.caps[i] = CAPACITY;
    }
    match->player.actor.kind = 1;
    match->player.actor.type = BODY_MODEL;
    match->player.actor.flags = 0x300000;
    match->player.actor.definition = &match->character;
    match->player.record = g_gameSettings.playerSettings;
    match->player.health = FULL_HEALTH / 2;
    for (size_t i = 0; i < sizeof match->player.slots / sizeof match->player.slots[0]; i++) {
        match->player.slots[i].category = -1;
    }
    match->item.payload = match->item.bytes;
}

/** Asks for the match and lets the game seat it. False for one that the rules refuse. */
static bool seat(Match *match) {
    char why[256];
    if (!Runner_RequestMatch(&match->spec, why, sizeof why) || Frontend_RunRunnerRequest(TITLE_SCREEN) != 1) {
        return false;
    }
    G_RolesStart(match->spec.mode);
    spawn(match);
    return true;
}

static void *open_match(MoTechFuzzBytes *setup) {
    memset(&s_match, 0, sizeof s_match);
    read_spec(setup, &s_match.spec);
    Fuzz_GameOpen();
    if (!seat(&s_match)) {
        Fuzz_GameClose();
        return nullptr;
    }
    return &s_match;
}

/** Gives the id of the item at a place from 0 to 1 of all pickup tables in a row. */
static s32 item_at(float place) {
    enum { WEAPONS = PICKUP_POWERUP_COUNT, HEALTHS = WEAPONS + PICKUP_WEAPON_COUNT, LIVES = HEALTHS + PICKUP_HEALTH_COUNT,
           BUNDLES = LIVES + PICKUP_LIFE_COUNT, TIMED = BUNDLES + PICKUP_BUNDLE_COUNT, ITEMS = TIMED + PICKUP_TIMED_COUNT };
    const int row = (int)(place * (float)(ITEMS - 1));
    if (row < WEAPONS) {
        return g_pickupPowerupDefinitions[row].head.id;
    }
    if (row < HEALTHS) {
        return g_pickupWeaponDefinitions[row - WEAPONS].head.id;
    }
    if (row < LIVES) {
        return g_pickupHealthDefinitions[row - HEALTHS].head.id;
    }
    if (row < BUNDLES) {
        return g_pickupLifeDefinitions[row - LIVES].head.id;
    }
    if (row < TIMED) {
        return g_pickupAmmoDefinitions[row - BUNDLES].head.id;
    }
    return g_pickupTimedDefinitions[row - TIMED].head.id;
}

/** Walks over an item. The game decides whether it is taken. */
static void touch(Match *match, float place) {
    const s32 id = item_at(place);
    LevelActor prop = {.kind = 1, .type = (u16)id};
    if (Pickup_CanCollect(&prop, &match->player)) {
        (void)Pickup_DispatchHandler(&match->player, &match->item, id);
    }
}

static void press_pause_row(const MoTechFuzzStep *step) {
    static const int rows[] = {PAUSE_ROW_RESUME, PAUSE_ROW_OPTIONS, PAUSE_ROW_SKIP, PAUSE_ROW_NO};
    const int owner = UI_ScreenTop(UI_LAYER_MENU);
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE,
                               .id = rows[(size_t)(step->pointer_x * (float)(sizeof rows / sizeof rows[0] - 1))]};
    if (owner == PAUSE_SCREEN_ROOT || owner == PAUSE_SCREEN_SKIP) {
        (void)G_MenuPauseAction(owner, &action);
    }
}

static void step_match(void *world, const MoTechFuzzStep *step) {
    Match *match = world;
    const int ammunition = (int)(step->pointer_y * (float)(AMMO_CLASS_COUNT - 1));
    switch (step->action) {
    case ACTION_PICKUP:
        touch(match, step->pointer_x);
        break;
    case ACTION_SHOOT:
        if (match->player.ammo[ammunition] > 0) {
            match->player.ammo[ammunition]--;
        }
        break;
    case ACTION_HIT:
        match->player.health -= (s32)(step->pointer_x * FULL_HEALTH);
        if (match->player.health <= 0) {
            spawn(match);
        }
        break;
    case ACTION_HEAL:
        match->player.health = FULL_HEALTH;
        break;
    case ACTION_PAUSE:
        (void)G_PauseOpen(match->player.record);
        break;
    case ACTION_PAUSE_ROW:
        press_pause_row(step);
        break;
    case ACTION_REMATCH:
        Fuzz_GameClear();
        (void)seat(match);
        break;
    default:
        break;
    }
    G_PauseStartTick(step->seconds);
}

static const char *broken_seats(const Com_MatchSpec *spec) {
    int humans = 0;
    int bots = 0;
    for (int i = 0; i < RUNNER_SLOTS; i++) {
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        humans += record->enabled == 1 && record->locked == 0;
        bots += record->enabled == 1 && record->locked != 0;
    }
    if (humans + bots != spec->players + spec->bots) {
        return "a match seats the fighters that were asked for";
    }
    if (spec->players > 0 && humans != spec->players) {
        return "a match seats the people that were asked for";
    }
    return nullptr;
}

static const char *broken_match(const void *world) {
    const Match *match = world;
    if (match->player.health <= 0 || match->player.health > FULL_HEALTH) {
        return "a living fighter has some health and no more than its body holds";
    }
    for (int i = 0; i < AMMO_CLASS_COUNT; i++) {
        if (match->player.ammo[i] < 0 || match->player.ammo[i] > CAPACITY) {
            return "a fighter carries what it has room for";
        }
    }
    if (g_selectedLevelId != match->spec.map) {
        return "a match plays on the arena that was asked for";
    }
    return broken_seats(&match->spec);
}

static void close_match(void *world) {
    (void)world;
    Fuzz_GameClose();
}

static const MoTechFuzzDriver DRIVER = {.actions = ACTION_COUNT,
                                        .buttons = 1,
                                        .open = open_match,
                                        .step = step_match,
                                        .broken = broken_match,
                                        .close = close_match};
const MoTechFuzzTarget motech_fuzz_target = {.driver = &DRIVER};
