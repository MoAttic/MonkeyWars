/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The trigger at every host rate. A press travels the real path: the pad record takes one sample a simulation step, the game
 * frame of that step commits it, the state of the weapon reads it, and the clip of the weapon fires its shots by its
 * events. The host rate only decides when a device event reaches the pad, and the tick rate how long a step is. The model pack is faked, so nothing here reads a
 * cartridge or a clock. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/PLAYER_TIME_SCALE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "CONTACTFX/INSTCOL_PROCESSENTITYCONTACTS.H"
#include "PORT/GAME_OPTIONS.H"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern s32 Actor_RequestActorState(void *actor, void *stateController, s32 action);
extern void Control_CommitProfileInput(void *pad);
extern void Control_UpdateControllerInput(ControllerProfile *pad, s8 x, s8 y, u32 buttons);
extern void Gobjinst_AdvanceActorRootMotion(void *actor, f32 frameStep);
extern void Playerai_DispatchWeaponFireEffect(SharedPlayer *player, s32 effect);
extern void Playerai_StopInactivePlayerSounds(char *pool);
extern ActorStateCallback Weaponai_UpdateCallbacksAndTimers;

enum { WEAPONS = 22, MAG60 = 3, SHOTGUN = 4, FULL = 200, LOCKED_ON = 2 };
enum { STATE_RAISE = 0, STATE_IDLE = 2, STATE_PRIMARY = 4, WORLD_RUNS = 4 };
enum : unsigned { FIRE = 0x2000u, MODE = 0x4000u };
enum : unsigned { STEPPED_ACTOR = 0x2000, LOADED_MODEL = 0x40000, PLAYER_ACTOR = 0x300000 };
enum { CUT = 3 /* the frames a fire state ends before its clip */, CLIP_RATE = 15, MAX_SHOTS = 6, MAX_VOLLEYS = 64 };
enum { REST = 20 /* the frames of a clip that fires nothing */ };
enum : int64_t { MILLISECOND = 1000, SECOND = 1000 * MILLISECOND };

/** One clip of a weapon model. */
typedef struct {
    int count, blend, shots; /* its frames, the frames it blends in over, the shots it fires */
    int at[MAX_SHOTS];       /* the clip frame of each shot */
} GunClip;

/** A weapon, what it must hold to fire and the clips of its two modes. */
typedef struct {
    int id, need;
    GunClip fire, alternate;
} Gun;

/* The clips hold the frames of the Nintendo 64 weapons: a burst of three, and six pellets over three frames. */
static const Gun guns[] = {
    {MAG60, 3, {.count = 16, .shots = 3, .at = {2, 4, 6}}, {.count = 25, .shots = 1, .at = {0}}},
    {SHOTGUN, 5, {.count = 11, .shots = 6, .at = {0, 0, 1, 1, 2, 2}}, {.count = 23, .shots = 4, .at = {1, 3, 5, 8}}},
};
static const int rates[] = {30, 60, 144, 165, 240, 360, 1000};
/* A clip that blends in holds the next clip back until the blend is over. */
static const int blends[] = {0, 4};
#define COUNT(list) (sizeof(list) / sizeof(list)[0])

/** One press of buttons on the device, in microseconds. */
typedef struct {
    int64_t down, up;
    unsigned buttons;
} Press;

static SharedPlayer player;
static CPlayerPool pool;
static Shared_PlayerSettingsRecord settings;
static ControllerProfile pad;
static _Alignas(16) u8 definition[1024]; /* a character record of zeros: its values shape no shot */
static struct Dest *const state = &player.weapon.behavior;
static const Gun *gun; /* the weapon under test, or none when every weapon is */
static int held;       /* the weapon the player holds */
static int rate, idle_blend;
static int sim_hz;             /* ticks in a second, each of which builds a game frame */
static int frame;              /* game frames built so far */
static int entered;            /* times the primary fire state was entered from another */
static int shots;              /* shots fired so far */
static int bullets;            /* effects those shots spawned */
static int fired[MAX_VOLLEYS]; /* the game frame of the first shot of each volley */

/** Fails with the weapon and the host rate in the message. */
static void check(bool condition, const char *what)
{
    if (condition) return;
    (void)fprintf(stderr, "weapon %d at %d ticks and %d Hz, idle blend %d, frame %d, state %d, %d shots, %d entries: ", held, sim_hz, rate,
            idle_blend, frame, state->state, shots, entered);
    Test_Check(false, what);
}

/* The model pack: every clip is one resource with the sections the track reads. */
static const s32 kinds[] = {20000, 20010, 20100, 20110, 20200, 20210, 20249, 20550};
enum { CLIPS = sizeof kinds / sizeof kinds[0], CLIP_FIRE = 5, CLIP_ALTERNATE = 7 };
typedef struct {
    u16 header[4]; /* the frame count is the fourth word, the root angles follow */
    s16 angles[64];
    struct {
        u16 blend, loop;
        u8 pad[4];
        f32 rate;
    } root;
    struct {
        s32 stride, count;
        CROMEventEntry rows[MAX_SHOTS];
    } events;
} ClipPack;
static ClipPack pack[CLIPS];
static struct {
    s32 unused, count, kinds[CLIPS];
} variants;
static void *directory = &variants;

/* The link option --wrap sends the calls of the game here. */
#define WRAPPED(name) __asm__("__wrap_" #name)
void *request_resource(s32 cache, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare,
    u32 direct) WRAPPED(Cache_RequestResource);
void unlock_resource(void *cache, struct CacheResourceNode *resource) WRAPPED(Cache_UnlockResource);
int is_retained(void *resource) WRAPPED(Cache_IsResourceRetained);
s32 locate_section(void *table, s32 key, s32 index, s32 *size) WRAPPED(LocatePackSection);
void *get_section(void *table, s32 index) WRAPPED(GetPackSection);
void *get_resident(void *track) WRAPPED(Polytrak2_GetResidentResource);
void sample_root(void *track, s32 bone, f32 at, CVector3 *out) WRAPPED(Polytrak2_SampleVectorTrack);
void deliver_effect(void *target, void *source, s32 effect, s32 unused, CVector3 position, ContactEffectStyle style)
    WRAPPED(Events_DeliverContactEffect);
void update_model(SharedPlayer *owner) WRAPPED(Playerai_UpdateHeldWeaponModel);
void displace_root(LevelActor *actor, f32 step) WRAPPED(Gobjinst_UpdateActorRootDisplacement);
void move_sounds(const SharedPlayer *owner) WRAPPED(Playerai_MoveAttachedSounds);
s32 spawn_effect(struct EffectSystem *system, void *source, void *owner, s32 *count, void *target, s32 kind, CVector3 velocity,
    CQuatern rotation, CVector3 position, CVector3 *aim, s32 mode, s32 flags) WRAPPED(Particle_SpawnEffectGroup);

void *request_resource(s32 cache, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare,
    u32 direct)
{
    (void)cache, (void)source, (void)size, (void)mode, (void)tag, (void)spare, (void)direct;
    if (!owner) return (void *)&directory;
    Test_Check(key < CLIPS, "a track asks for a clip of the pack");
    return &pack[key];
}

void unlock_resource(void *cache, struct CacheResourceNode *resource) { (void)cache, (void)resource; }

int is_retained(void *resource) { return resource != nullptr; }

s32 locate_section(void *table, s32 key, s32 index, s32 *size)
{
    (void)table, (void)key;
    *size = 1;
    return index;
}

void *get_resident(void *track) { return ((struct Anim *)track)->resource; }

void *get_section(void *table, s32 index)
{
    for (int i = 0; i < CLIPS; ++i) {
        if (table != &pack[i]) continue;
        switch (index) {
        case 0: return pack[i].header;
        case 3: return &pack[i].root;
        case 4: return &pack[i].events;
        default: Test_Check(false, "a section the track has no use for");
        }
    }
    return table; /* the root section and the kinds of the pack hold their one record at their start */
}

void sample_root(void *track, s32 bone, f32 at, CVector3 *out)
{
    (void)track, (void)bone, (void)at;
    *out = (CVector3){0};
}

void update_model(SharedPlayer *owner) { (void)owner; }

/** Runs the clip of the held weapon by the step its update gives. The bounds of the model are left out. */
void displace_root(LevelActor *actor, f32 step)
{
    check(actor == &player.weapon, "the held weapon moves");
    Gobjinst_AdvanceActorRootMotion(actor, step);
}

void move_sounds(const SharedPlayer *owner) { (void)owner; }

s32 spawn_effect(struct EffectSystem *system, void *source, void *owner, s32 *count, void *target, s32 kind, CVector3 velocity,
    CQuatern rotation, CVector3 position, CVector3 *aim, s32 mode, s32 flags)
{
    (void)system, (void)source, (void)count, (void)target, (void)kind, (void)velocity;
    (void)rotation, (void)position, (void)aim, (void)mode, (void)flags;
    check(owner == &player, "the bullet belongs to the player who fired it");
    ++bullets;
    return 1;
}

/** Counts one shot of the running clip and takes its round as the game does. */
void deliver_effect(void *target, void *source, s32 effect, s32 unused, CVector3 position, ContactEffectStyle style)
{
    (void)source, (void)effect, (void)unused, (void)position, (void)style;
    check(target == &player.weapon, "the weapon fires the shot");
    if (!gun || player.selectedWeapon != gun->id) return; /* an empty weapon gives way to another */
    const bool primary = player.weapon.currentTrack.current == CLIP_FIRE;
    if (primary && shots % gun->fire.shots == 0) {
        check(shots / gun->fire.shots < MAX_VOLLEYS, "the volleys fit their record");
        fired[shots / gun->fire.shots] = frame;
    }
    ++shots;
    const WeaponRecordClasses *classes = &g_weaponInfoByType[gun->id]->classes;
    const bool own = use_hd_actor_weapon_models(0, 1) != 0;
    const s16 *mode = primary ? classes->weaponClass : classes->alternateClass;
    if (!own) mode = classes->computerClasses[primary ? 0 : 1];
    Playerai_DispatchWeaponFireEffect(&player, mode[2]);
    check(bullets == shots, "every shot spawns its bullet");
}

static void build_clip(int index, const GunClip *clip)
{
    ClipPack *to = &pack[index];
    *to = (ClipPack){.header[3] = (u16)clip->count,
                     .root = {.blend = (u16)clip->blend, .loop = UINT16_MAX, .rate = (f32)CLIP_RATE},
                     .events = {.stride = sizeof(CROMEventEntry), .count = clip->shots}};
    for (int i = 0; i < clip->shots; ++i) to->events.rows[i] = (CROMEventEntry){.frame = (u16)clip->at[i], .bone = -1};
}

/** Puts a weapon in the idle hand of the first player. */
static void take(int weapon, int rounds)
{
    const GunClip rest = {.count = REST, .blend = idle_blend};
    held = weapon;
    frame = shots = entered = bullets = 0;
    Com_RngReseed(1); /* a weapon draws its clip among those of a kind */
    memset(&player, 0, sizeof player);
    memset(&settings, 0, sizeof settings);
    memset(&pad, 0, sizeof pad);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_world, 0, sizeof g_world);
    g_gameSession.players[0].active.count = 1;
    g_world.mode = WORLD_RUNS;
    variants.count = CLIPS;
    memcpy(variants.kinds, kinds, sizeof kinds);
    for (int i = 0; i < CLIPS; ++i) build_clip(i, &rest);
    if (gun) {
        build_clip(CLIP_FIRE, &gun->fire);
        build_clip(CLIP_ALTERNATE, &gun->alternate);
    }
    pad.connected = 1;
    player.record = &settings;
    player.controller = &pad;
    player.character = g_playerActionStateHandlers;
    player.actionState = 5;
    player.runType = 3; /* in the match */
    pool.m_ActiveList.head = (void *)&player;
    player.health = 100;
    player.spin = 1.0f;
    player.selectedWeapon = -1;
    player.requestedWeapon = (s16)weapon;
    for (int i = 0; i < AMMO_CLASS_COUNT; ++i) player.ammo[i] = (s16)rounds;
    player.actor.definition = player.weapon.definition = definition;
    player.weapon.kind = 1;
    player.weapon.flags = (s32)(PLAYER_ACTOR | LOADED_MODEL | STEPPED_ACTOR);
    player.weapon.stateE6 = CLIPS;
    player.weapon.currentTrack.current = player.weapon.currentTrack.next = player.weapon.previousTrack.current = -1;
    state->animation = &player;
    state->table = g_weaponInfoByType[weapon]->states;
    state->enter = Weaponai_UpdateCallbacksAndTimers;
    state->scale = 1.0f;
    state->old_state = state->state_result = -1;
    check(Actor_RequestActorState(&player.weapon, state, STATE_RAISE) && player.selectedWeapon == weapon, "the weapon is raised");
    check(Actor_RequestActorState(&player.weapon, state, STATE_IDLE), "the weapon is in the hand");
    player.icons = LOCKED_ON;
}

/** Builds one game frame: the input record of the player, the state of the weapon and its clip. */
static void build_frame(void)
{
    const bool firing = state->state == STATE_PRIMARY;
    Control_CommitProfileInput(&pad);
    player.inputFlags = pad.buttons;
    player.actionFlags = (s32)pad.pressedButtons;
    g_frameElapsedTime = Game_StepUnits(1.0 / sim_hz);
    Playerai_StopInactivePlayerSounds((char *)&pool); /* steps the held weapon of each player */
    if (!firing && state->state == STATE_PRIMARY) ++entered;
    ++frame;
}

/** Plays the presses of a device for a time. Each host frame takes the events since the last one, then runs the steps that
 *  are due. A press let go before the next step still reaches that one step, as the pad reader hands it over. */
static void play(const Press *presses, int count, int64_t length)
{
    unsigned waiting = 0;
    int64_t steps = 0, seen = -1;
    for (int64_t host = 1; host * SECOND / rate <= length; ++host) {
        const int64_t now = host * SECOND / rate;
        unsigned down = 0;
        for (int i = 0; i < count; ++i) {
            if (presses[i].down <= now && now < presses[i].up) down |= presses[i].buttons;
            if (seen < presses[i].down && presses[i].down <= now) waiting |= presses[i].buttons;
        }
        seen = now;
        for (; steps < host * (int64_t)sim_hz / rate; ++steps) {
            Control_UpdateControllerInput(&pad, 0, 0, down | waiting);
            waiting = 0;
            build_frame();
        }
    }
}

/** The game frames from one volley of a held trigger to the next: the clip up to its cut and the frame that starts it. */
static int pace(void) { return (gun->fire.count - CUT) * sim_hz / CLIP_RATE + 1; }

/** The game frames after which a tapped weapon can start its next volley: the volley and the blend back to rest. */
static int cycle(void) { return pace() + idle_blend * sim_hz / CLIP_RATE + 1; }

/** The game frames from the start of the clip to the frame that passes its first shot. */
static int first_shot(void) { return gun->fire.at[0] * sim_hz / CLIP_RATE; }

/** The steps a host frame can run at once: a press it brings belongs to the first of them, up to so many before its time. */
static int late_steps(void) { return sim_hz / rate + 1; }

/** A time after which a weapon is at rest again whatever it fired. */
static int64_t recovery(void)
{
    const int longest = gun && gun->alternate.count > REST ? gun->alternate.count : REST;
    return (int64_t)(longest + idle_blend + 2) * SECOND / CLIP_RATE;
}

/** A button counts as held in the game frame of a step it is down at. No press is lost, whatever its length and step, and
 *  none outlasts the frames it touched. Every pattern of eight steps is tried on every button. */
static void test_commit(void)
{
    enum : unsigned { STEPS = 8 };
    for (unsigned bit = 1; bit <= 0x8000u; bit <<= 1u)
        for (unsigned pattern = 0; pattern < 1u << STEPS; ++pattern) {
            memset(&pad, 0, sizeof pad);
            pad.connected = 1;
            bool last = false;
            for (unsigned step = 0; step < STEPS; ++step) {
                const bool down = pattern >> step & 1u;
                const bool pressed = down && !last;
                last = down;
                Control_UpdateControllerInput(&pad, 0, 0, down ? bit : 0u);
                Control_CommitProfileInput(&pad);
                Test_Check((unsigned)pad.buttons == (down ? bit : 0u), "a button is held in the frame it is pressed in");
                Test_Check(pad.pressedButtons == (pressed ? bit : 0u), "a press is told once");
            }
        }
}

/** A tap of any length fires every weapon once: it enters its fire state, leaves it by itself and comes to rest. */
static void test_every_weapon(void)
{
    static const int lengths[] = {1, 12, 30};
    gun = nullptr;
    for (int weapon = 0; weapon < WEAPONS; ++weapon)
        for (size_t l = 0; l < COUNT(lengths); ++l)
            for (int64_t phase = 0; phase < SECOND / sim_hz; phase += 4 * MILLISECOND) {
                take(weapon, FULL);
                const int64_t down = 100 * MILLISECOND + phase;
                const Press tap = {down, down + lengths[l] * MILLISECOND, FIRE};
                play(&tap, 1, down + 3 * recovery());
                check(entered == 1, "one tap fires once");
                check(state->state == STATE_IDLE, "a weapon let go comes to rest");
            }
}

/** One tap of any length at any moment between two game frames fires one volley. */
static void test_tap(void)
{
    static const int lengths[] = {1, 4, 9, 17, 25, 34, 60};
    for (size_t l = 0; l < COUNT(lengths); ++l)
        for (int64_t phase = 0; phase < SECOND / sim_hz; phase += 3 * MILLISECOND) {
            take(gun->id, FULL);
            const int64_t down = 100 * MILLISECOND + phase;
            const Press tap = {down, down + lengths[l] * MILLISECOND, FIRE};
            play(&tap, 1, down + recovery());
            check(shots == gun->fire.shots, "one tap fires one volley");
            check(player.ammo[0] == FULL - gun->fire.shots, "a volley takes its rounds once");
            check(state->state == STATE_IDLE, "the weapon comes to rest");
            /* The frame that ends at or after the press. A host frame that comes late hands its press to the one before. */
            const int64_t due = (down * sim_hz + SECOND - 1) / SECOND - 1 + first_shot();
            check(fired[0] >= due - late_steps() && fired[0] <= due, "the tap fires at once");
        }
}

/** Quick taps, each as soon as the weapon can fire again, fire one volley each whatever part of a game frame they fall in. */
static void test_rapid(void)
{
    enum { TAPS = 20 };
    Press taps[TAPS];
    take(gun->id, FULL);
    const int64_t apart = (int64_t)cycle() * SECOND / sim_hz + 2 * SECOND / GAME_AUTHORED_HZ + 7 * MILLISECOND;
    for (int i = 0; i < TAPS; ++i) taps[i] = (Press){apart * (i + 1), apart * (i + 1) + 8 * MILLISECOND, FIRE};
    play(taps, TAPS, apart * (TAPS + 2));
    check(shots == TAPS * gun->fire.shots, "every quick tap fires");
}

/** Mashing the trigger faster than the weapon recovers never leaves it silent for longer than its recovery and one tap. */
static void test_mash(void)
{
    enum { TAPS = 80 };
    const int64_t apart = 121 * MILLISECOND;
    static const int lengths[] = {5, 20, 60};
    for (size_t l = 0; l < COUNT(lengths); ++l) {
        Press taps[TAPS];
        take(gun->id, FULL);
        for (int i = 0; i < TAPS; ++i)
            taps[i] = (Press){apart * (i + 1), apart * (i + 1) + lengths[l] * MILLISECOND, FIRE};
        play(taps, TAPS, apart * TAPS + recovery());
        const int volleys = shots / gun->fire.shots;
        check(shots % gun->fire.shots == 0 && volleys > 1, "every volley is whole");
        for (int i = 1; i < volleys; ++i) {
            const int gap = fired[i] - fired[i - 1];
            check(gap >= pace() && gap <= cycle() + apart * sim_hz / SECOND + 1 + late_steps(), "the next tap after the recovery fires");
        }
    }
}

/** A held trigger repeats at one pace, the pace of its clip, at every host rate. */
static void test_held(void)
{
    take(gun->id, FULL);
    const int64_t length = 10 * SECOND;
    const Press hold = {100 * MILLISECOND, length, FIRE};
    play(&hold, 1, length + 2 * recovery());
    const int volleys = shots / gun->fire.shots;
    check(shots % gun->fire.shots == 0, "a released trigger lets the volley end");
    for (int i = 1; i < volleys; ++i) check(fired[i] - fired[i - 1] == pace(), "no volley of a held trigger is dropped");
    check(volleys >= 10 * sim_hz / pace() - 1 && volleys <= 10 * sim_hz / pace() + 1, "a held trigger fires all along");
    /* What the cartridge fires at its thirty frames a second: one volley at the press, then one for each pace of the frames
     * the trigger is still down. */
    const int down = (int)((hold.up - hold.down) * GAME_AUTHORED_HZ / SECOND);
    const int authored = 1 + (down - 1) / ((gun->fire.count - CUT) * (int)GAME_AUTHORED_HZ / CLIP_RATE + 1);
    check(volleys >= authored - 1 && volleys <= authored + 1, "a held trigger fires as often at any tick rate");
    check(entered == 1 && state->state == STATE_IDLE, "a held trigger keeps the weapon in its fire state until it is let go");
}

/** Slow motion stretches the clip of a held trigger to four times its length, so the weapon fires a quarter as often. */
static void test_slowed(void)
{
    enum { SLOW = 4 };
    const int64_t length = 10 * SECOND;
    const Press hold = {100 * MILLISECOND, length, FIRE};
    take(gun->id, FULL);
    play(&hold, 1, length + 2 * recovery());
    const int usual = shots / gun->fire.shots;
    take(gun->id, FULL);
    player.fxFlags = PLAYER_FX_SLOWMO;
    play(&hold, 1, length + 2 * SLOW * recovery());
    const int volleys = shots / gun->fire.shots;
    check(shots % gun->fire.shots == 0, "a slowed volley is whole");
    for (int i = 1; i < volleys; ++i)
        check(fired[i] - fired[i - 1] == SLOW * (pace() - 1) + 1, "a slowed clip takes four times as long");
    check(volleys > 1 && SLOW * (volleys - 1) <= usual && usual <= SLOW * volleys, "a slowed weapon fires a quarter as often");
    check(g_frameElapsedTime == Game_StepUnits(1.0 / sim_hz), "and leaves the step of the world alone");
}

/** As on the Nintendo 64, a tap while the weapon recovers asks for nothing: it fires no volley then and none later. */
static void test_recovery(void)
{
    take(gun->id, FULL);
    const int64_t first = 100 * MILLISECOND, second = first + (int64_t)(pace() / 2) * SECOND / sim_hz;
    const Press taps[] = {{first, first + 8 * MILLISECOND, FIRE}, {second, second + 8 * MILLISECOND, FIRE}};
    play(taps, 2, 4 * recovery());
    check(shots == gun->fire.shots, "a tap in the recovery fires nothing");
}

/** A tap fires nothing with too few rounds or while the player is stunned, and is forgotten after. */
static void test_refused(void)
{
    const Press tap = {100 * MILLISECOND, 108 * MILLISECOND, FIRE};
    take(gun->id, gun->need - 1);
    play(&tap, 1, recovery());
    check(shots == 0 && player.ammo[0] == gun->need - 1, "too few rounds fire nothing");
    take(gun->id, gun->need);
    play(&tap, 1, recovery());
    check(shots == gun->fire.shots, "the least rounds fire a volley");
    take(gun->id, FULL);
    player.jumpCooldown = 1.0f;
    play(&tap, 1, recovery());
    player.jumpCooldown = 0.0f;
    play(nullptr, 0, recovery());
    check(shots == 0, "a stunned player fires nothing, also not after");
}

/** A tap of the trigger lets the readied alternate shot go. */
static void test_alternate(void)
{
    for (int64_t phase = 0; phase < SECOND / sim_hz; phase += 3 * MILLISECOND) {
        const int64_t mode = 100 * MILLISECOND, tap = mode + 2 * SECOND + phase;
        const Press presses[] = {{mode, gun->id == MAG60 ? tap + SECOND / 5 : mode + 8 * MILLISECOND, MODE},
                                 {tap, tap + 8 * MILLISECOND, FIRE}};
        take(gun->id, FULL);
        play(presses, 1, tap);
        check(shots == 0 && state->fireMode == 2, "the mode button readies the alternate shot");
        take(gun->id, FULL);
        play(presses, 2, tap + 2 * recovery());
        check(shots == gun->alternate.shots, "a tap lets the alternate shot go once");
        check(state->state == STATE_IDLE && player.marker == 0, "the weapon comes to rest");
    }
}

/** How often a behaviour runs. */
typedef enum { ONCE, EACH_RATE, EACH_GUN } Scope;
static const struct {
    const char *name;
    void (*run)(void);
    Scope scope;
} behaviours[] = {
    {"commit", test_commit, ONCE},         {"every_weapon", test_every_weapon, EACH_RATE},
    {"tap", test_tap, EACH_GUN},           {"rapid", test_rapid, EACH_GUN},
    {"mash", test_mash, EACH_GUN},         {"held", test_held, EACH_GUN},
    {"slowed", test_slowed, EACH_GUN},
    {"recovery", test_recovery, EACH_GUN}, {"refused", test_refused, EACH_GUN},
    {"alternate", test_alternate, EACH_GUN},
};

int main(int argc, char **argv)
{
    Test_Check(argc == 3, "one behaviour and the tick rate are named");
    const long asked = strtol(argv[2], nullptr, 10);
    for (int hz = SYS_SIM_HZ_MIN; hz <= SYS_SIM_HZ_MAX; ++hz)
        if (hz == asked) sim_hz = hz;
    Test_Check(sim_hz == asked, "a tick rate the game takes");
    if (sim_hz == 0) return EXIT_FAILURE;
    g_tickSeconds = 1.0 / sim_hz;
    size_t at = 0;
    while (at < COUNT(behaviours) && strcmp(argv[1], behaviours[at].name) != 0) ++at;
    Test_Check(at < COUNT(behaviours), "no behaviour of that name");
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options the weapons read");
    Sys_EngineBind(engine);
    const Scope scope = behaviours[at].scope;
    for (size_t b = 0; b < (scope == ONCE ? 1 : COUNT(blends)); ++b)
        for (size_t r = 0; r < (scope == ONCE ? 1 : COUNT(rates)); ++r)
            for (size_t g = 0; g < (scope == EACH_GUN ? COUNT(guns) : 1); ++g) {
                idle_blend = blends[b];
                rate = rates[r];
                gun = &guns[g];
                behaviours[at].run();
            }
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
