/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The hands of the players who hold a pack weapon: the trigger, the modes, the rounds, the bots and the pickups.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/AIPROFILE.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/HUMAN_SEAT.H"
#include "PORT/PACK_ARMS.H"
#include "PORT/RUNNER_MATCH.H"
#include "WEAPONS/WEAPON_POOLS.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "pack_arms.h"
#include "qcommon/com_opaque.h"

extern s32 Weaponai_FindNextUsableWeapon(void *player);
extern s32 Graphu64_NextRandom(void);
extern s32 Player_AddAmmo(void *player, s32 store, s32 rounds);
extern int g_playerCountedShots[];
extern s32 Cinema_IsSequenceActive(void);

enum {
    TRIGGER = 0x2000,      /* of the input flags: the fire button is held */
    SECOND = 0x4000,       /* the second button: held in the input flags, pressed in the action flags */
    STATE_REQUEST = 1,     /* of a player action: the hands put the weapon away */
    KEY_POWER = 3, KEY_POWER_SECOND = 7
};
static constexpr u32 SHARES = 0x8000;
static constexpr float DEGREES = 3.14159265f / 180.0f;
static constexpr float STEEPEST = 1.5f; /* radians the view rises to at most */

static ArmsSeat s_seats[ARMS_SEATS];

/* How often each weapon pickup was taken, by its record. A pickup shows the next weapon of the pool each time it returns. */
static struct Taken { const void *pickup; uint32_t turn; } *s_taken;
static size_t s_taken_count, s_taken_room;

/**
 * Empties the hands of a seat.
 * @param seat The seat.
 */
static void drop_seat(ArmsSeat *seat) {
    free(seat->joints);
    free(seat->records);
    *seat = (ArmsSeat){0};
}

/**
 * Releases the hands of every seat.
 */
void Arms_SeatsDrop(void) {
    for (size_t i = 0; i < ARMS_SEATS; ++i)
        drop_seat(&s_seats[i]);
    free(s_taken);
    s_taken = NULL;
    s_taken_count = s_taken_room = 0;
}

/**
 * Empties the hands of a player and ends the sound they play.
 * @param player The player.
 */
void PackArms_LetGo(const SharedPlayer *player) {
    for (size_t i = 0; i < ARMS_SEATS; ++i) {
        if (s_seats[i].player != player)
            continue;
        G_SoundStop(s_seats[i].voice);
        drop_seat(&s_seats[i]);
    }
}

/**
 * Finds the hands of a player, set for the weapon the player holds.
 * @param player The player.
 * @param arm Receives the weapon.
 * @return The hands, NULL for a weapon of the cartridge and for one that no longer loads.
 */
ArmsSeat *Arms_SeatOf(SharedPlayer *player, Arm **arm) {
    if (player->selectedWeapon < PACK_WEAPON_FIRST)
        return NULL;
    if (player->playerIndex < 0 || player->playerIndex >= ARMS_SEATS)
        G_Fatal("Arms: player %d has no seat", player->playerIndex);
    *arm = Arms_Of(player->selectedWeapon);
    if (*arm == NULL)
        return NULL;
    ArmsSeat *seat = &s_seats[player->playerIndex];
    if (seat->player == player && seat->number == player->selectedWeapon)
        return seat;
    drop_seat(seat);
    seat->player = player;
    seat->number = player->selectedWeapon;
    seat->clip = PACK_VIEW_RAISE;
    const Pack_WeaponView *views = (*arm)->spec->views;
    const uint32_t high = views[PACK_DETAIL_HIGH].joint_count, low = views[PACK_DETAIL_LOW].joint_count;
    const uint32_t joints = high > low ? high : low; /* the detail may change while the weapon is held */
    seat->joints = calloc(joints, sizeof *seat->joints);
    seat->records = calloc(joints, sizeof *seat->records);
    if (seat->joints == NULL || seat->records == NULL)
        G_Fatal("Arms: no memory for the hands of player %d", player->playerIndex);
    (void)Arms_HandCue(*arm, "raise", player);
    return seat;
}

/**
 * Tells whether a player may attack now.
 * @param player The player.
 * @return False for a monkey, a stunned, locked or dead player and where the mode of the match forbids it.
 */
static bool may_attack(SharedPlayer *player) {
    const bool monkey = G_IsMonkey(player->record);
    const bool idle = player->jumpCooldown > 0.0f || player->locked != 0 || player->health <= 0;
    return !monkey && !idle && G_GameModeMayAttack(player);
}

/**
 * Reads the buttons of a player. A bot has the fire button alone.
 * @param player The player.
 * @param may Whether the player may attack.
 * @return The buttons, none of them held for a player who may not attack.
 */
static ArmsButtons buttons_of(const SharedPlayer *player, bool may) {
    ArmsButtons buttons = {.bot = player->computerControlled != 0};
    if (!may)
        return buttons;
    if (buttons.bot) {
        buttons.primary = player->aiController != NULL && player->aiController->fireRequested != 0;
        return buttons;
    }
    buttons.primary = ((u32)player->inputFlags & (u32)TRIGGER) != 0;
    buttons.second = ((u32)player->inputFlags & (u32)SECOND) != 0;
    buttons.pressed = ((u32)player->actionFlags & (u32)SECOND) != 0;
    return buttons;
}

/**
 * Turns the view of a player up and to a side by the recoil of a mode. A bot aims anew each frame and takes none.
 * @param player The player.
 * @param seat The hands.
 * @param mode The mode.
 */
static void recoil(SharedPlayer *player, ArmsSeat *seat, const Pack_WeaponMode *mode) {
    seat->kick = mode->recoil_kick;
    if (player->computerControlled != 0)
        return;
    const float share = 2.0f * (float)((u32)Graphu64_NextRandom() & (SHARES - 1)) / (float)SHARES - 1.0f;
    player->pitch = fmaxf(player->pitch - mode->recoil_pitch * DEGREES, -STEEPEST);
    player->actor.yaw += mode->recoil_yaw * DEGREES * share;
}

/**
 * Takes the mode and the trigger that the buttons ask for. An ammunition swap shows the counter of the other rounds.
 * @param player The player.
 * @param arm The weapon.
 * @param seat The hands.
 * @param fireState The weapon state, whose fireMode is 1 or 2.
 * @param may Whether the player may attack.
 * @return The mode and its trigger.
 */
static ArmsUse use_weapon(SharedPlayer *player, const Arm *arm, ArmsSeat *seat, struct Dest *fireState, bool may) {
    const bool armed[PACK_WEAPON_MODES] = {arm->operations.armed(player, &arm->record, 1), arm->operations.armed(player, &arm->record, 2)};
    const ArmsButtons buttons = buttons_of(player, may);
    const uint32_t mode = fireState->fireMode == 2 ? 1 : 0;
    const ArmsUse use = Arms_Use(&seat->hands, arm->spec->second_button, mode, armed, &buttons);
    if (use.refused)
        (void)Arms_HandCue(arm, "empty", player); /* there is nothing to turn to */
    if (use.mode != mode && arm->spec->second_button == PACK_SECOND_AMMO_SWAP)
        player->weaponChanged = player->secondaryChanged = player->specialChanged = 1;
    fireState->fireMode = (s32)use.mode + 1;
    return use;
}

/**
 * Plays what a step of the hands started.
 * @param player The player.
 * @param arm The weapon.
 * @param seat The hands.
 * @param answer The step.
 * @param alternate True in the second mode.
 */
static void play(const SharedPlayer *player, const Arm *arm, ArmsSeat *seat, const ArmsAnswer *answer, bool alternate) {
    static const struct { const char *name; uint32_t bit; bool lasts; } cues[] = {
        {"reload", ARMS_CUE_RELOAD, true}, {"empty", ARMS_CUE_EMPTY, false}, {"spin_up", ARMS_CUE_SPIN, true}, {"charge", ARMS_CUE_CHARGE, true}};
    if (answer->fired) {
        G_SoundStop(seat->voice);
        seat->voice = 0;
        (void)Arms_HandCue(arm, alternate ? "alt_fire" : "fire", player);
    }
    for (size_t i = 0; i < sizeof cues / sizeof cues[0]; ++i) {
        if ((answer->cues & cues[i].bit) == 0)
            continue;
        const uint32_t voice = Arms_HandCue(arm, cues[i].name, player);
        if (cues[i].lasts) {
            G_SoundStop(seat->voice);
            seat->voice = voice;
        }
    }
}

/**
 * Takes away the power weapons that have no rounds left for a shot, as those of the cartridge go.
 * @param player The player.
 * @param arm The weapon in hand, which spent the last ones.
 */
static void drop_spent(SharedPlayer *player, const Arm *arm) {
    static const s32 keys[] = {KEY_POWER, KEY_POWER_SECOND};
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
        const WeaponHeld *held = &player->packs[keys[i]];
        if (held->record == NULL || held->owned == 0)
            continue;
        const WeaponOperations *use = held->record->operations;
        const bool shares = Weapon_DrawsOn(use, arm->operations.pools[0]) || Weapon_DrawsOn(use, arm->operations.pools[1]);
        const bool fires = use->armed(player, held->record, 1) || use->armed(player, held->record, 2);
        const bool takes = shares || held->number == arm->number;
        if (!fires && takes)
            Weapon_Drop(player, held->number);
    }
}

/**
 * Writes the rounds of a step back to the player.
 * @param player The player.
 * @param arm The weapon.
 * @param held What the player holds.
 * @param before The rounds before the step.
 * @param answer The step.
 * @param m The mode.
 */
static void spend(SharedPlayer *player, const Arm *arm, WeaponHeld *held, s32 before, const ArmsAnswer *answer, uint32_t m) {
    held->loaded = (s16)answer->loaded;
    const s32 spent = before - answer->rounds;
    if (spent <= 0)
        return;
    const Pack_AmmoPool *pool = arm->spec->modes[m].pool;
    if (pool != NULL)
        player->pools[Weapon_PoolPlace(player, pool)].rounds = (s16)answer->rounds;
    else
        player->ammo[arm->shared[m].store] = (s16)answer->rounds;
    const s32 place = Weapon_PlaceOf(player, arm->number);
    if (place == KEY_POWER || place == KEY_POWER_SECOND)
        drop_spent(player, arm);
}

/**
 * Lets a shot go: what it fires, the kick, the clip and the count.
 * @param player The player.
 * @param arm The weapon.
 * @param seat The hands.
 * @param m The mode.
 * @param power The share of the damage.
 */
static void discharge(SharedPlayer *player, Arm *arm, ArmsSeat *seat, uint32_t m, float power) {
    Arms_Fire(player, arm, m, power);
    Fighter_Fired(player, (int)m + 1);
    recoil(player, seat, &arm->spec->modes[m]);
    seat->clip = m == 1 && arm->spec->views[PACK_DETAIL_HIGH].clips[PACK_VIEW_ALT_FIRE].frames != 0 ? PACK_VIEW_ALT_FIRE : PACK_VIEW_FIRE;
    seat->clock = 0.0f;
    player->actor.currentTrack.blending = 0;
    g_playerCountedShots[player->playerIndex]++;
}

/**
 * Runs the hands of a player for one frame.
 * @param actor The first person actor of the player.
 * @param fireState Its state.
 */
void PackArms_Tick(struct LevelActor *actor, struct Dest *fireState) {
    SharedPlayer *player = (SharedPlayer *)actor->behavior.animation;
    Arm *arm;
    ArmsSeat *seat = Arms_SeatOf(player, &arm);
    WeaponHeld *held = (WeaponHeld *)Com_Opaque(Weapon_Held(player, player->selectedWeapon));
    if (seat == NULL || held == NULL || held->owned == 0) {
        player->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
        return;
    }
    const bool may = may_attack(player);
    const ArmsUse use = use_weapon(player, arm, seat, fireState, may);
    const uint32_t m = use.mode;
    const Pack_WeaponMode *mode = &arm->spec->modes[m];
    const s32 rounds = arm->operations.rounds(player, &arm->record, (s32)m + 1);
    ArmsInput input = {.seconds = Player_WeaponFrameStep(player, g_frameElapsedTime) / (float)GAME_TIME_UNITS_PER_SECOND,
                       .held = use.held, .barred = !may, .repeat = player->computerControlled != 0, .rounds = rounds,
                       .loaded = held->loaded};
    const bool builds = mode->trigger == PACK_TRIGGER_CHARGE || mode->trigger == PACK_TRIGGER_DRAW;
    if (input.repeat && builds && seat->hands.wound >= mode->windup)
        input.held = false; /* a bot lets a full charge or draw go */
    const ArmsAnswer answer = Arms_Step(&seat->hands, &arm->spec->ammo, mode, &input);
    spend(player, arm, held, rounds, &answer, m);
    play(player, arm, seat, &answer, m == 1);
    if (answer.fired)
        discharge(player, arm, seat, m, answer.power);
    const bool dry = !arm->operations.armed(player, &arm->record, 1) && !arm->operations.armed(player, &arm->record, 2);
    const bool wants = input.held || input.repeat;
    if (dry && wants && seat->hands.wait <= 0.0f)
        player->requestedWeapon = (s16)Weaponai_FindNextUsableWeapon(player);
}

/* ---- the weapon check of the scenario runner ---- */

/**
 * Names what the modes of a weapon need.
 * @param spec The weapon.
 * @return Bits of RUNNER_PRIMARY_AMMO and its kin.
 */
static unsigned needs_of(const Pack_WeaponSpec *spec) {
    const bool fed = spec->ammo.store != PACK_AMMO_NONE;
    unsigned needs = fed && spec->modes[0].cost != 0 ? (unsigned)RUNNER_PRIMARY_AMMO : 0;
    if (spec->mode_count == 2)
        needs |= (unsigned)RUNNER_ALTERNATE | (unsigned)RUNNER_ALTERNATE_OPEN;
    if (spec->mode_count == 2 && spec->modes[1].store != PACK_AMMO_NONE && spec->modes[1].cost != 0)
        needs |= (unsigned)RUNNER_ALTERNATE_AMMO;
    return needs;
}

/**
 * Leaves one round less than the alternate fire of a weapon costs, in the pool or the store that feeds it.
 * @param player The player.
 * @param arm The weapon.
 */
static void leave_short(SharedPlayer *player, const Arm *arm) {
    const Pack_WeaponMode *mode = &arm->spec->modes[1];
    const s16 left = (s16)(mode->cost - 1);
    if (mode->pool != NULL)
        player->pools[Weapon_PoolPlace(player, mode->pool)].rounds = left;
    else if (mode->store != PACK_AMMO_NONE)
        player->ammo[arm->shared[1].store] = left;
}

/**
 * Takes the rounds of every pool that a weapon draws on. The stores of the game are emptied by the caller.
 * @param player The player.
 * @param arm The weapon.
 */
static void empty_pools(SharedPlayer *player, const Arm *arm) {
    for (size_t m = 0; m < PACK_WEAPON_MODES; ++m) { /* a mode that the weapon does not have has no pool */
        const Pack_AmmoPool *pool = arm->spec->modes[m].pool;
        const s32 row = pool == NULL ? -1 : Weapon_PoolPlace(player, pool);
        if (row >= 0)
            player->pools[row].rounds = 0;
    }
}

/**
 * Counts the rounds of both modes of a weapon, so that a shot of either one shows.
 * @param player The player.
 * @param arm The weapon.
 * @return The sum.
 */
static s32 all_rounds(const SharedPlayer *player, const Arm *arm) {
    return arm->operations.rounds(player, &arm->record, 1) + arm->operations.rounds(player, &arm->record, 2);
}

/**
 * Counts what a seat pinned to a pack weapon did since the last tick and gives it the rounds of the condition.
 * @param player The player.
 * @param number The weapon number.
 * @param condition A RUNNER_ARMS_* condition.
 * @param restart Whether the counts begin here.
 * @param seat The counts of the seat.
 */
void PackArms_Check(SharedPlayer *player, s32 number, int condition, int restart, RunnerArms *seat) {
    static struct { int shots; s32 rounds; } last[ARMS_SEATS];
    WeaponHeld *held = (WeaponHeld *)Com_Opaque(Weapon_Held(player, number));
    if (held == NULL)
        return;
    const Arm *arm = Arms_Of(number);
    if (arm == NULL)
        return;
    const s32 at = player->playerIndex;
    const int shots = g_playerCountedShots[at];
    seat->needs = needs_of(arm->spec);
    if (restart == 0) {
        seat->primary += shots != last[at].shots && player->weapon.behavior.fireMode != 2;
        seat->spent += all_rounds(player, arm) < last[at].rounds;
    }
    for (int i = 0; i < 3; ++i)
        player->ammo[i] = 0;
    if (condition != RUNNER_ARMS_EMPTY)
        PackArms_Supply(player, number);
    else
        held->loaded = 0;
    if (condition == RUNNER_ARMS_EMPTY)
        empty_pools(player, arm);
    if (condition == RUNNER_ARMS_SHORT && arm->spec->mode_count == 2 && arm->spec->modes[1].cost != 0)
        leave_short(player, arm);
    last[at].shots = shots;
    last[at].rounds = all_rounds(player, arm);
}

/* ---- bots ---- */

/**
 * Measures how far a bot stands from its target.
 * @param brain The bot.
 * @return World units, or -1 without a target.
 */
static float target_range(const AiController *brain) {
    const SharedPlayer *player = brain->player;
    const LevelActor *target = (const LevelActor *)brain->target;
    if (target == NULL)
        return -1.0f;
    const MoTechVec3 off = motech_vec3(target->position0.x - player->actor.position0.x, target->position0.y - player->actor.position0.y,
                                       target->position0.z - player->actor.position0.z);
    return motech_vec3_length(off);
}

/**
 * Tells whether a mode of a pack weapon has the rounds of a shot.
 * @param player The player.
 * @param held The weapon.
 * @return True when one mode fires.
 */
static bool loaded(const SharedPlayer *player, const WeaponHeld *held) {
    const WeaponOperations *use = held->record->operations;
    return use->armed(player, held->record, 1) || use->armed(player, held->record, 2);
}

/**
 * Tells whether a bot can go on with a pack weapon. Only the longest range counts, as for the trigger in PackArms_BotFires.
 * @param brain The bot.
 * @param number The weapon number.
 * @return False for a weapon of the cartridge, one it does not own, a dry one and one that does not reach the target.
 */
bool PackArms_BotHolds(const AiController *brain, s32 number) {
    const SharedPlayer *player = brain->player;
    const WeaponHeld *held = Weapon_Held(player, number);
    if (held == NULL || held->owned == 0)
        return false;
    return target_range(brain) <= held->record->operations->rangeMax && loaded(player, held);
}

/**
 * Chooses a pack weapon for a bot.
 * @param brain The bot.
 * @param others How many weapons of the cartridge it may pick from.
 * @return The weapon number, or -1 when it keeps to the others.
 */
s32 PackArms_BotChoice(AiController *brain, u32 others) {
    const SharedPlayer *player = brain->player;
    const float range = target_range(brain);
    float weights[WEAPON_PLACES] = {0}, total = 0.0f;
    for (size_t i = 0; i < WEAPON_PLACES; ++i) {
        const WeaponHeld *held = &player->packs[i];
        if (held->record == NULL || held->owned == 0)
            continue;
        const WeaponOperations *use = held->record->operations;
        const bool within = range >= use->rangeMin && range <= use->rangeMax;
        const bool reaches = range < 0.0f || within;
        if (reaches && loaded(player, held))
            weights[i] = use->weight;
        total += weights[i];
    }
    if (total <= 0.0f)
        return -1;
    float ticket = (float)((u32)Graphu64_NextRandom() & (SHARES - 1)) / (float)SHARES * (total + (float)others);
    for (size_t i = 0; i < WEAPON_PLACES; ++i) {
        if (ticket < weights[i])
            return player->packs[i].number;
        ticket -= weights[i];
    }
    return -1;
}

/**
 * Holds or lets go of the trigger of a bot whose hand holds a pack weapon.
 * @param brain The bot.
 * @return False for a weapon of the cartridge.
 */
bool PackArms_BotFires(AiController *brain) {
    SharedPlayer *player = brain->player;
    const WeaponOperations *use = Weapon_Operations(player, player->selectedWeapon);
    if (use == NULL)
        return false;
    const float range = target_range(brain);
    brain->fireRequested = range >= 0.0f && range <= use->rangeMax;
    return true;
}

/* ---- pickups ---- */

/**
 * Finds how often a pickup was taken.
 * @param pickup The pickup.
 * @return Its row, NULL for one that nobody took.
 */
static struct Taken *taken_of(const void *pickup) {
    for (size_t i = 0; i < s_taken_count; ++i) {
        if (s_taken[i].pickup == pickup)
            return &s_taken[i];
    }
    return NULL;
}

/**
 * Forgets which pickup shows what. The shots call it at a match start.
 */
void Arms_PickupsForget(void) {
    s_taken_count = 0;
}

/**
 * Tells which pack weapon lies at a weapon pickup of the arena.
 * @param pickup The pickup.
 * @return The weapon number, or -1 for the one of the cartridge.
 */
s32 PackArms_Lying(const void *pickup) {
    const size_t open = Pack_ArsenalOpenCount(PACK_KEYS_POWER);
    if (open == 0)
        return -1;
    /* The place in the arena sets the first weapon, so every machine and every match of an arena starts alike. */
    const struct StaticObject *object = pickup;
    const struct Taken *row = taken_of(pickup);
    const uint32_t spot = (uint32_t)lrintf(fabsf(object->position.x) + fabsf(object->position.z) * 3.0f);
    const size_t turn = (spot + (row == NULL ? 0 : row->turn)) % (open + 1);
    return turn == 0 ? -1 : Pack_ArsenalOpen(PACK_KEYS_POWER, turn - 1);
}

/**
 * Tells whether a player may take a pack weapon from a pickup.
 * @param player The player.
 * @param number The weapon number.
 * @return True when key 3 or 7 is free and the player holds none like it.
 */
bool PackArms_MayTake(const SharedPlayer *player, s32 number) {
    const bool room = Weapon_InPlace(player, KEY_POWER) < 0 || Weapon_InPlace(player, KEY_POWER_SECOND) < 0;
    return room && Weapon_PlaceOf(player, number) < 0;
}

/**
 * Counts the rounds a player keeps of a pool when a weapon of it is taken: none once every weapon of it is gone.
 * @param player The player.
 * @param pool The pool, NULL for none.
 * @return The rounds.
 */
static s16 kept_rounds(const SharedPlayer *player, const Pack_AmmoPool *pool) {
    return Weapon_PoolUsed(player, pool) ? player->pools[Weapon_PoolPlace(player, pool)].rounds : 0;
}

/**
 * Adds the rounds of a pickup to each pool that a weapon feeds from, once for a pool that both modes share.
 * @param player The player.
 * @param spec The weapon.
 * @param kept The rounds the player kept of the pool of each mode.
 */
static void fill_pools(SharedPlayer *player, const Pack_WeaponSpec *spec, const s16 kept[PACK_WEAPON_MODES]) {
    for (uint32_t m = 0; m < spec->mode_count; ++m) {
        const Pack_AmmoPool *pool = spec->modes[m].pool;
        const bool repeats = m > 0 && pool == spec->ammo.pool;
        if (pool == NULL || repeats)
            continue;
        PoolHeld *pooled = &player->pools[Weapon_PoolPlace(player, pool)];
        pooled->rounds = kept[m];
        Weapon_PoolAdd(pooled, pool->pickup_amount);
    }
}

/**
 * Counts one more take of a pickup.
 * @param pickup The pickup.
 */
static void note_taken(const void *pickup) {
    struct Taken *row = taken_of(pickup);
    if (row == NULL) {
        if (s_taken_count == s_taken_room) {
            const size_t room = s_taken_room == 0 ? 16 : s_taken_room * 2;
            struct Taken *grown = realloc(s_taken, room * sizeof *grown);
            if (grown == NULL)
                G_Fatal("Arms: no memory for %zu pickups", room);
            s_taken = grown;
            s_taken_room = room;
        }
        row = &s_taken[s_taken_count++];
        *row = (struct Taken){pickup, 0};
    }
    row->turn++;
}

/**
 * Hands a pack weapon from a pickup to a player.
 * @param player The player.
 * @param pickup The pickup.
 * @param number The weapon number.
 * @return True when it was taken.
 */
bool PackArms_Take(SharedPlayer *player, const void *pickup, s32 number) {
    const s32 place = Weapon_InPlace(player, KEY_POWER) < 0 ? KEY_POWER : KEY_POWER_SECOND;
    const Pack_Weapon *weapon = Pack_ArsenalByNumber(number);
    s16 kept[PACK_WEAPON_MODES] = {0};
    for (size_t m = 0; weapon != NULL && m < PACK_WEAPON_MODES; ++m)
        kept[m] = kept_rounds(player, weapon->spec.modes[m].pool);
    if (!PackArms_MayTake(player, number) || !PackArms_Give(player, number, place))
        return false;
    const Arm *arm = Arms_Of((int)number);
    const Pack_WeaponAmmo *ammo = &arm->spec->ammo;
    fill_pools(player, arm->spec, kept);
    if (ammo->pool == NULL && ammo->store != PACK_AMMO_NONE)
        (void)Player_AddAmmo(player, arm->shared[0].store, (int)ammo->pickup);
    note_taken(pickup);
    player->weaponWheel.m_DisplaySlot = place;
    if (player->view != NULL) {
        Gsky_StartFade(player->view, 128, 50, 50, 75, 0, 0, 2);
        (void)Camera_PostScreenMessage(g_gameSession.players, player->view, (u8 *)Com_Opaque(arm->title));
    }
    (void)Arms_HandCue(arm, "pickup", player);
    return true;
}
