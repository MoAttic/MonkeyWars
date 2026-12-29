/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Carries the fight against a pack boss out in the match of the game. See TRIALS/BOSS_MATCH.H.
 */
#include "TRIALS/BOSS_MATCH.H"

#include <math.h>
#include <stdio.h>

#include "COMMON/ACTOR_CALLS.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/WORLD.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/PLAYER_EYE.H"
#include "SYSTEM/LIST.H"
#include "assets/pack_cast.h"
#include "motech/status.h"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "qcommon/com_rng.h"
#include "renderer/r_interp.h"
#include "trials/boss_catalog.h"
#include "trials/boss_fight.h"

extern WeaponRecord *g_weaponInfoByType[];
extern CQuatern Graphu64_BuildDirectionQuaternion(f32 *direction);
extern f32 Gobjinst_GetActorHeight(LevelActor *actor);
extern void Playerai_EndRound(void *roundContext);
extern s32 Random_AddStageOpponent(u8 *request);

/** The session modes of the intro and of the match. */
enum { INTRO_MODE = 12, MATCH_MODE = 13 };
/** The teams of a boss match, and the rank of a seat that has none yet. */
enum { TEAM_PLAYERS = 0, TEAM_BOSS = 1, TEAM_NONE = 0xFF };
/** The two kinds of actor that hit: a fighter and a shot. */
enum { KIND_ACTOR = 1, KIND_SHOT = 2 };
/** The animation of a body that stands, for one whose own state has none. */
enum { STANCE_IDLE = 7000 };
/** The kind of death in a kill box, and the damage flag of a blow that comes from no weapon. */
enum { DEATH_KILL_BOX = 27, BLOW_FLAGS = 128 };
/** The fireball of the cartridge. */
enum { EFFECT_BLAST = 1001 };
/** Names the draw that seeds a fight. */
enum { SEED_TAG = 0x426F7373 };

static constexpr u32 PLAYER_ACTOR = 0x300000U; /* the body or the weapon of a player */
static constexpr f32 POINT = 256.0f;           /* the game counts health in 256ths of a point */
static constexpr f32 BLOW_RADIUS = 25.599998f; /* of a damage packet that reaches one player */
static constexpr f32 AIM_REACH = 4096.0f;      /* how far along its way a shot aims */

static struct {
    const BossSpec *spec; /* null without a fight */
    int seat, level, body, respawns; /* body is the character number */
    bool opened;          /* a round began */
    bool placed;          /* the boss stands on its place in this round, or in this intro */
    bool lost;            /* a kill box took it, so it goes back to its start */
    int falls;
    u32 down;             /* one bit for each seat that lies dead */
    int aimed;            /* the weak point the hit in progress met */
    BossFight fight;
} s_boss;

/**
 * Gives the record of the seat of the boss.
 * @return The record.
 */
static Shared_PlayerSettingsRecord *boss_record(void) {
    return &g_gameSettings.playerSettings[s_boss.seat];
}

/**
 * Tells whether the match that is set up is the one of the boss. Another match seats others or takes another arena.
 * @return True when it is.
 */
static bool live(void) {
    if (s_boss.spec == nullptr || g_selectedLevelId != s_boss.level) {
        return false;
    }
    const Shared_PlayerSettingsRecord *record = boss_record();
    return record->enabled == 1 && record->locked != 0 && Fighter_Number(record) == s_boss.body;
}

/**
 * Tells whether the fight of a round runs.
 * @return True when it does.
 */
static bool fighting(void) {
    return s_boss.opened && g_gameSession.mode == MATCH_MODE && live();
}

/**
 * Tells whether a player is the boss.
 * @param player The player.
 * @return True for the boss.
 */
static bool is_boss(const SharedPlayer *player) {
    return player != nullptr && player->record == boss_record();
}

/**
 * Gives the boss behind an actor, or nullptr for any other actor. The gun it holds is no part of it.
 * @param actor The actor.
 * @return The boss, or null.
 */
static const SharedPlayer *boss_of(const LevelActor *actor) {
    if (!fighting() || actor->kind != KIND_ACTOR || ((u32)actor->flags & PLAYER_ACTOR) == 0) {
        return nullptr;
    }
    const SharedPlayer *player = actor->behavior.animation;
    return is_boss(player) && actor == &player->actor ? player : nullptr;
}

/**
 * Finds an active player by the seat of its record.
 * @param record The record of its seat.
 * @return The player, or null.
 */
static SharedPlayer *player_of(const Shared_PlayerSettingsRecord *record) {
    for (SharedPlayer *player = g_gameSession.menu[0].m_ActiveList.head; player != nullptr; player = player->next) {
        if (player->record == record) {
            return player;
        }
    }
    return nullptr;
}

/**
 * Puts a body on a place with no speed of its own.
 * @param player The player.
 * @param place The place.
 * @param cut True for a jump, which the pictures between two frames do not blend.
 */
static void hold(SharedPlayer *player, const BossPlace *place, bool cut) {
    CVector3 at = {place->position[0], place->position[1], place->position[2]};
    (void)Playerai_SetPositionAndFloor(player, &at);
    player->actor.yaw = player->weapon.yaw = place->yaw;
    player->movementSpeed = player->sideSpeed = player->verticalSpeed = player->lastVerticalSpeed = 0.0f;
    player->velocity = (CVector3){0.0f, 0.0f, 0.0f};
    if (cut) {
        Player_EyeReset(player);
        R_InterpGlobalCutOwner((uint64_t)(uintptr_t)player);
        R_InterpGlobalCutOwner((uint64_t)(uintptr_t)&player->weapon);
    }
}

/**
 * Gives the effect a weapon fires from the hands of a bot, or 0 for a weapon that fires none.
 * @param weapon The weapon id.
 * @return The effect, or 0.
 */
static s32 shot_effect(int weapon) {
    const s16 *mode = g_weaponInfoByType[weapon]->classes.computerClasses[0]; /* ammunition, tag, effect */
    return mode != nullptr ? mode[2] : 0;
}

/* ---- the launch ---- */

/**
 * Prepares a fight. TRIALS/BOSS_MATCH.H says more.
 * @param setup What the fight starts with.
 * @return MOTECH_OK or the refusal.
 */
int BossMatch_Begin(const BossMatchSetup *setup) {
    BossMatch_End();
    const BossSpec *spec = BossCatalog_Find(setup->name);
    if (spec == nullptr) {
        (void)fprintf(stderr, "boss: no pack has the boss %s\n", setup->name);
        return MOTECH_ERR_NOT_FOUND;
    }
    for (int i = 0; i < spec->attack_count; i++) {
        if (spec->attack[i].kind == BOSS_SHOT && shot_effect(spec->attack[i].weapon) == 0) {
            (void)fprintf(stderr, "boss: %s: the weapon of its attack %s fires nothing\n", spec->name, spec->attack[i].id);
            return MOTECH_ERR_FORMAT;
        }
    }
    const int number = Pack_CastFind(spec->body);
    if (!Fighter_Ready(number)) {
        (void)fprintf(stderr, "boss: %s: its body %s does not load\n", spec->name, spec->body);
        return MOTECH_ERR_FORMAT;
    }
    /* Who sits here already fights the boss, also a bot that Quickmatch gave a team of its own. */
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        record->rank = record->enabled == 1 ? TEAM_PLAYERS : record->rank;
    }
    /* A request names a cartridge character, so the boss joins as the body of a pack character and then takes its look. */
    u8 request[3] = {FIGHTER_BODY_CHARACTER + 1, (u8)setup->tier, TEAM_BOSS};
    const s32 seat = Random_AddStageOpponent(request);
    if (seat < 0) {
        (void)fprintf(stderr, "boss: %s: no seat is free\n", spec->name);
        return MOTECH_ERR_CONTRACT;
    }
    Fighter_Seat(&g_gameSettings.playerSettings[seat], number);
    s_boss.spec = spec;
    s_boss.seat = seat;
    s_boss.level = Pack_ArenaFind(spec->arena);
    s_boss.body = number;
    s_boss.respawns = setup->respawns;
    return MOTECH_OK;
}

/**
 * Ends the fight and forgets the boss.
 */
void BossMatch_End(void) {
    s_boss.spec = nullptr;
    s_boss.opened = false;
}

/* ---- the intro ---- */

/**
 * Tells whether the boss of this match has a pan of its own. A mini-boss without one waits in its arena.
 * @return True when it has.
 */
static bool has_intro(void) {
    return live() && s_boss.spec->tour != nullptr;
}

/**
 * Gives the pan of the boss.
 * @return The pan, or null.
 */
const LevelTour *BossMatch_Tour(void) {
    return live() ? s_boss.spec->tour : nullptr;
}

/**
 * Gives the number of players the intro loads.
 * @return Their count.
 */
s32 BossMatch_IntroSeats(void) {
    return has_intro() ? s_boss.seat + 1 : 1;
}

/**
 * Leaves player 1 and the boss in the intro.
 * @param session The session in the intro.
 */
void BossMatch_IntroCast(GameSession *session) {
    if (!has_intro()) {
        return;
    }
    s_boss.opened = false;
    s_boss.placed = false;
    CPlayerPool *pool = &session->menu[0];
    SharedPlayer *next = nullptr;
    for (SharedPlayer *player = pool->m_ActiveList.head; player != nullptr; player = next) {
        next = player->next;
        if (player->record != &g_gameSettings.playerSettings[0] && !is_boss(player)) {
            List_RemoveIntrusive(&pool->m_ActiveList, player);
            List_AppendIntrusive(&pool->m_FreeList, player);
        }
    }
    (void)printf("boss: %s intro, %s stands in for the hero\n", s_boss.spec->name,
                 Fighter_Label(&g_gameSettings.playerSettings[0]));
}

/**
 * Tells whether the pan of a boss plays.
 * @return True while it plays.
 */
bool BossMatch_ShowsIntro(void) {
    return g_gameSession.mode == INTRO_MODE && has_intro();
}

/**
 * Stands a body on its mark and moves its idle animation on. No other code moves a player in an intro.
 * @param player The player.
 * @param mark Its mark.
 */
static void stand(SharedPlayer *player, const BossPlace *mark) {
    LevelActor *body = &player->actor;
    if (!s_boss.placed && Gobjinst_RequestAnimationKind(body, player->animationId, 0) == 0) {
        (void)Gobjinst_RequestAnimationKind(body, STANCE_IDLE, 0);
    }
    Gobjinst_UpdateActorRootDisplacement(body, g_frameElapsedTime);
    hold(player, mark, !s_boss.placed);
}

/**
 * Holds both bodies on their marks.
 */
void BossMatch_IntroFrame(void) {
    if (!has_intro() || g_world.frozen != 0) {
        return;
    }
    SharedPlayer *hero = player_of(&g_gameSettings.playerSettings[0]);
    SharedPlayer *boss = player_of(boss_record());
    if (hero != nullptr) {
        stand(hero, &s_boss.spec->hero);
    }
    if (boss != nullptr) {
        stand(boss, &s_boss.spec->entrance);
    }
    s_boss.placed = true;
}

/* ---- the round ---- */

/**
 * Opens the fight as a round starts.
 */
void BossMatch_RoundStart(void) {
    s_boss.opened = false;
    if (!live()) {
        return;
    }
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        if (record->enabled == 1 && record->rank == TEAM_NONE) {
            record->rank = TEAM_PLAYERS;
        }
    }
    boss_record()->rank = TEAM_BOSS;
    boss_record()->controlMode = 1;
    g_gameSettings.counters.enabled = 1;
    MoTechRng draw = Com_RngSharedKeyed(Com_RngSharedStep(), (uint32_t)s_boss.seat, SEED_TAG);
    const uint64_t high = motech_rng_next_u32(&draw);
    BossFight_Start(&s_boss.fight, s_boss.spec, high << 32U | motech_rng_next_u32(&draw));
    s_boss.opened = true;
    s_boss.placed = false;
    s_boss.lost = false;
    s_boss.falls = 0;
    s_boss.down = 0;
    s_boss.aimed = BOSS_NOWHERE;
    (void)printf("boss: %s %s fight, %d points, phase %s\n", s_boss.spec->name,
                 s_boss.spec->rank == BOSS_MINI ? "mini-boss" : "story boss", (int)s_boss.spec->health,
                 s_boss.spec->phase[0].id);
}

/**
 * Collects what the fight sees.
 * @param boss The boss.
 * @param sight Receives what the fight sees.
 */
static void look(const SharedPlayer *boss, BossSight *sight) {
    *sight = (BossSight){.health = (f32)boss->health / POINT,
                         .at = {{boss->actor.position0.x, boss->actor.position0.y, boss->actor.position0.z}, boss->actor.yaw}};
    for (SharedPlayer *player = g_gameSession.menu[0].m_ActiveList.head; player != nullptr; player = player->next) {
        if (player->record->rank == TEAM_BOSS || player->health <= 0 || sight->enemies == BOSS_ENEMIES_MOST) {
            continue;
        }
        float *feet = sight->floor[sight->enemies], *middle = sight->enemy[sight->enemies];
        feet[0] = middle[0] = player->actor.position0.x;
        feet[1] = middle[1] = player->actor.position0.y;
        feet[2] = middle[2] = player->actor.position0.z;
        middle[1] += Gobjinst_GetActorHeight(&player->actor) * 0.5f;
        sight->enemies++;
    }
}

/**
 * Shows a blast that hurts nobody by itself. It has no owner, so no fighter carries it.
 * @param at Its middle.
 */
static void show_blast(const float at[3]) {
    static LevelActor place;
    f32 up[3] = {0.0f, 1.0f, 0.0f};
    const CVector3 still = {0.0f, 0.0f, 0.0f};
    place.position0 = (CVector3){at[0], at[1], at[2]};
    (void)Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, &place, NULL, 0, NULL, EFFECT_BLAST, still,
                                    Graphu64_BuildDirectionQuaternion(up), place.position0, 0, -1, 0);
}

/**
 * Hurts every enemy around a place, less the farther out it stands.
 * @param boss The boss.
 * @param event What the fight asked for.
 */
static void do_burst(SharedPlayer *boss, const BossEvent *event) {
    show_blast(event->at);
    SharedPlayer *next = nullptr;
    for (SharedPlayer *player = g_gameSession.menu[0].m_ActiveList.head; player != nullptr; player = next) {
        next = player->next;
        if (player->record->rank == TEAM_BOSS || player->health <= 0) {
            continue;
        }
        /* The distance to the nearest part of the body, which stands upright on its feet. */
        const CVector3 feet = player->actor.position0;
        const f32 y = fminf(fmaxf(event->at[1], feet.y), feet.y + Gobjinst_GetActorHeight(&player->actor));
        const f32 x = event->at[0] - feet.x, z = event->at[2] - feet.z;
        const f32 away = sqrtf(x * x + z * z + (event->at[1] - y) * (event->at[1] - y));
        if (away >= event->radius) {
            continue;
        }
        CDamageInfo blow;
        Barrel_FillDamagePacket(&blow, &boss->actor, (s32)(event->damage * (1.0f - away / event->radius) * POINT), BLOW_RADIUS,
                                BLOW_FLAGS, NULL);
        Playerai_ApplyDamagePacket(&player->actor, &player->actor.behavior, &blow);
    }
}

/**
 * Fires a weapon of the game from the body of the boss.
 * @param boss The boss.
 * @param event What the fight asked for.
 */
static void do_shot(SharedPlayer *boss, const BossEvent *event) {
    f32 way[3] = {event->way[0], event->way[1], event->way[2]};
    const CVector3 still = {0.0f, 0.0f, 0.0f};
    const CVector3 from = {event->at[0], event->at[1], event->at[2]};
    CVector3 aim = {from.x + way[0] * AIM_REACH, from.y + way[1] * AIM_REACH, from.z + way[2] * AIM_REACH};
    (void)Particle_SpawnEffectGroup((struct EffectSystem *)&g_world.batchSlotPool, boss, boss, 0, NULL,
                                    shot_effect(s_boss.spec->attack[event->number].weapon), still,
                                    Graphu64_BuildDirectionQuaternion(way), from, &aim, -1, 1);
}

/**
 * Carries out what a step of the fight asked for.
 * @param boss The boss.
 * @return True when the boss jumped.
 */
static bool carry_out(SharedPlayer *boss) {
    const BossFight *fight = &s_boss.fight;
    const BossSpec *spec = s_boss.spec;
    bool jumped = false;
    for (int i = 0; i < fight->events; i++) {
        const BossEvent *event = &fight->event[i];
        float place[3];
        switch (event->kind) {
        case BOSS_EVENT_PHASE:
            (void)printf("boss: %s phase %s at %d points\n", spec->name, spec->phase[event->number].id,
                         (int)((f32)boss->health / POINT));
            break;
        case BOSS_EVENT_BROKEN:
            (void)printf("boss: %s weak point %s is broken\n", spec->name, spec->weak[event->number].id);
            BossFight_Place(fight, spec->weak[event->number].at, place);
            show_blast(place);
            break;
        case BOSS_EVENT_STUN:
            (void)printf("boss: %s is stunned\n", spec->name);
            break;
        case BOSS_EVENT_WAKE:
            (void)printf("boss: %s wakes\n", spec->name);
            break;
        case BOSS_EVENT_WARN:
            if (spec->attack[event->number].cue[0] != '\0') {
                (void)Fighter_PlayCue(boss, spec->attack[event->number].cue);
            }
            break;
        case BOSS_EVENT_SHOT:
            do_shot(boss, event);
            break;
        case BOSS_EVENT_BURST:
            do_burst(boss, event);
            break;
        case BOSS_EVENT_JUMP:
            jumped = true;
            break;
        }
    }
    return jumped;
}

/**
 * Counts the falls of the players.
 * @return True once they lose the match.
 */
static bool count_falls(void) {
    for (SharedPlayer *player = g_gameSession.menu[0].m_ActiveList.head; player != nullptr; player = player->next) {
        const u32 bit = 1U << (u32)(player->record - g_gameSettings.playerSettings);
        if (player->record->rank == TEAM_BOSS || player->health > 0) {
            s_boss.down &= ~bit;
        } else if ((s_boss.down & bit) == 0) {
            s_boss.down |= bit;
            s_boss.falls++;
        }
    }
    return s_boss.respawns > 0 && s_boss.falls >= s_boss.respawns;
}
static_assert(COM_SEAT_MAX <= 32, "each seat has a bit");

/**
 * Runs the fight for one frame.
 * @param world The players of the match.
 * @return True when the players just lost.
 */
bool BossMatch_Frame(CPlayerPool *world) {
    const bool frozen = g_gameSession.simFrozen != 0 || g_world.frozen != 0;
    /* The end of a round sets elapsed. The results then clear it and set state. */
    const bool over = g_gameSettings.counters.elapsed != 0 || g_gameSettings.counters.state != 0;
    if (!fighting() || over || frozen) {
        return false;
    }
    SharedPlayer *boss = player_of(boss_record());
    if (boss == nullptr) {
        return false;
    }
    const bool back = !s_boss.placed || s_boss.lost;
    if (back) {
        hold(boss, &s_boss.spec->start, true);
        s_boss.fight.at = s_boss.spec->start;
        s_boss.placed = true;
        s_boss.lost = false;
    }
    if (boss->health <= 0) {
        (void)printf("boss: %s is down after %d falls of the players\n", s_boss.spec->name, s_boss.falls);
        return false; /* Playerai_UpdateRoundLimits ends the round as a win in this frame */
    }
    BossSight sight;
    look(boss, &sight);
    BossFight_Step(&s_boss.fight, &sight, g_frameElapsedTime / g_gameClockTicksPerSecond);
    const bool jumped = carry_out(boss);
    if (BossFight_Drives(&s_boss.fight)) {
        hold(boss, &s_boss.fight.at, jumped);
    }
    if (!count_falls()) {
        return false;
    }
    (void)printf("boss: %s wins after %d falls of the players\n", s_boss.spec->name, s_boss.falls);
    g_gameSettings.counters.humanWon = 0;
    Playerai_EndRound(world);
    return true;
}

/**
 * Tells whether a bot may not act now.
 * @param player The player.
 * @return True when it may not.
 */
bool BossMatch_HoldsInput(const SharedPlayer *player) {
    if (g_gameSession.mode == INTRO_MODE) {
        return live();
    }
    return fighting() && is_boss(player) && !BossFight_Hunts(&s_boss.fight);
}

/* ---- the body ---- */

/**
 * Gives the most health of the boss.
 * @param player The player.
 * @return It in 256ths of a point, or 0 for anyone else.
 */
s32 BossMatch_MaxHealth(const SharedPlayer *player) {
    return live() && is_boss(player) ? (s32)(s_boss.spec->health * POINT) : 0;
}

/**
 * Gives the title of the boss.
 * @param player The player.
 * @return The title, or null for anyone else.
 */
const char *BossMatch_Title(const SharedPlayer *player) {
    return live() && is_boss(player) ? s_boss.spec->title : nullptr;
}

/**
 * Gives the boxes a shot meets.
 * @param actor The actor.
 * @param out Receives the boxes.
 * @return Their count, or 0 for anyone else.
 */
int BossMatch_Boxes(const LevelActor *actor, Box out[BOSS_MATCH_BOXES]) {
    static_assert(BOSS_MATCH_BOXES == BOSS_WEAK_MOST + 1, "the hull and every weak point");
    if (boss_of(actor) == nullptr) {
        return 0;
    }
    const BossSpec *spec = s_boss.spec;
    const CVector3 feet = actor->position0;
    int count = 1;
    out[0] = (Box){{feet.x - spec->radius, feet.y, feet.z - spec->radius},
                   {feet.x + spec->radius, feet.y + spec->height, feet.z + spec->radius}};
    for (int i = 0; i < spec->weak_count; i++) {
        if ((s_boss.fight.broken >> (unsigned)i & 1U) != 0) {
            continue;
        }
        float at[3];
        const float reach = spec->weak[i].radius;
        BossFight_Place(&s_boss.fight, spec->weak[i].at, at);
        out[count++] = (Box){{at[0] - reach, at[1] - reach, at[2] - reach}, {at[0] + reach, at[1] + reach, at[2] + reach}};
    }
    return count;
}

/**
 * Puts the box around all parts into the bounds of a boss.
 * @param actor The actor.
 */
void BossMatch_Bounds(LevelActor *actor) {
    Box box[BOSS_MATCH_BOXES];
    const int count = BossMatch_Boxes(actor, box);
    if (count == 0) {
        return;
    }
    Box all = box[0];
    for (int i = 1; i < count; i++) {
        all.min.x = fminf(all.min.x, box[i].min.x);
        all.min.y = fminf(all.min.y, box[i].min.y);
        all.min.z = fminf(all.min.z, box[i].min.z);
        all.max.x = fmaxf(all.max.x, box[i].max.x);
        all.max.y = fmaxf(all.max.y, box[i].max.y);
        all.max.z = fmaxf(all.max.z, box[i].max.z);
    }
    actor->bounds = all;
}

/**
 * Notes where a hit met the boss.
 * @param victim Who is hit.
 * @param source The shot or the fighter that hits.
 * @param place Where.
 * @return True for a boss.
 */
bool BossMatch_NoteHit(const LevelActor *victim, const LevelActor *source, CVector3 place) {
    if (boss_of(victim) == nullptr) {
        return false;
    }
    const float at[3] = {place.x, place.y, place.z};
    float way[3] = {0.0f, 0.0f, 0.0f};
    if (source->kind == KIND_SHOT) {
        const CVector3 speed = ((const Shared_Particle *)source)->inst.velocity;
        way[0] = speed.x, way[1] = speed.y, way[2] = speed.z;
    } else if (source->kind == KIND_ACTOR) {
        way[0] = place.x - source->position0.x;
        way[2] = place.z - source->position0.z; /* a blow goes level from the body that strikes */
    }
    s_boss.aimed = BossFight_Aim(&s_boss.fight, at, way);
    return true;
}

/**
 * Scales damage to a boss.
 * @param player The player.
 * @param amount The damage in 256ths of a point.
 * @param kind The kind of death.
 * @return The damage that counts.
 */
s32 BossMatch_Damage(const SharedPlayer *player, s32 amount, s32 kind) {
    if (!fighting() || !is_boss(player)) {
        return amount;
    }
    const int weak = s_boss.aimed;
    s_boss.aimed = BOSS_NOWHERE;
    if (kind == DEATH_KILL_BOX) {
        s_boss.lost = true; /* no arena wins the fight for the players */
        return 0;
    }
    return (s32)(BossFight_Hit(&s_boss.fight, weak, (f32)amount / POINT) * POINT);
}
