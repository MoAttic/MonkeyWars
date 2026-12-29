/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fight against a pack boss in the match of the game. The rules are in code/trials/boss_fight.h, and this carries
 * them out.
 *
 * The boss is a bot seat with the body of a pack character, on the team against the players. It is the boss of the cartridge to
 * the rest of the game: controlMode 1 gives it the status bar, and its fall ends the round as a win. With no pack boss in the
 * match every call here answers as if this file was not there.
 */
#ifndef TRIALS_BOSS_MATCH_H
#define TRIALS_BOSS_MATCH_H

#include <stdbool.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "level/level_tour.h"

/** What a fight starts with. */
typedef struct BossMatchSetup {
    const char *name; /* "<pack>:<boss>" */
    int tier;         /* 0 easy to 2 hard, as every bot has it. It scales the damage the boss does */
    int respawns;     /* the falls of the players that lose the match, 0 when another rule counts them or none does */
} BossMatchSetup;

/**
 * Prepares a fight: seats the boss against everyone who is seated already, players and their bots. The bots of the boss sit down
 * after it. Call it before Stage_StartConfiguredMatch.
 * @return MOTECH_OK, or the refusal with its reason on stderr, which seats nobody.
 */
int BossMatch_Begin(const BossMatchSetup *setup);

/** Ends the fight and forgets the boss. */
void BossMatch_End(void);

/** The camera pan of the boss in place of the tour of its arena, or nullptr without a boss or for a mini-boss without a pan. */
const LevelTour *BossMatch_Tour(void);

/** The players the intro loads: up to the seat of the boss, or 1 when no boss has a pan. */
s32 BossMatch_IntroSeats(void);

/**
 * Leaves two bodies in the intro: the fighter of player 1, who takes the place of the hero, and the boss.
 * @param session The session in the intro, with its players made.
 */
void BossMatch_IntroCast(GameSession *session);

/** Holds both bodies on their places in a frame of the intro. */
void BossMatch_IntroFrame(void);

/** Tells whether the pan of a boss plays, which draws and poses its two bodies. No other intro shows a player. */
bool BossMatch_ShowsIntro(void);

/** Gives the title of the boss for its bar, or nullptr for anyone else. */
const char *BossMatch_Title(const SharedPlayer *player);

/** Opens the fight. Called as a round starts, before its players are made. */
void BossMatch_RoundStart(void);

/**
 * Runs the fight for one frame.
 * @param world The players of the match.
 * @return True when the players just lost by their falls, and the round is over.
 */
bool BossMatch_Frame(struct CPlayerPool_t *world);

/** Tells whether a bot may not act now: in the intro, and a boss that is stunned or that its fight moves. */
bool BossMatch_HoldsInput(const SharedPlayer *player);

/** The most health of the boss in 256ths of a point, or 0 for anyone else. */
s32 BossMatch_MaxHealth(const SharedPlayer *player);

/** Puts the box around the hull and the weak points into the bounds of a boss. Leaves anyone else alone. */
void BossMatch_Bounds(LevelActor *actor);

/** The boxes that a shot meets. */
enum { BOSS_MATCH_BOXES = 17 };

/**
 * Gives the boxes of a boss in place of those of its base body.
 * @return Their count, or 0 for anyone else.
 */
int BossMatch_Boxes(const LevelActor *actor, Box out[BOSS_MATCH_BOXES]);

/**
 * Notes where a hit met the boss, for the damage that follows. The parts of the base body count for nothing on a boss.
 * @param victim Who is hit.
 * @param source The shot or the fighter that hits.
 * @param place Where.
 * @return True for a boss.
 */
bool BossMatch_NoteHit(const LevelActor *victim, const LevelActor *source, CVector3 place);

/**
 * Scales damage to a boss by the weak point it met.
 * @param amount In 256ths of a point.
 * @param kind The kind of death of Player_ApplyPlayerDamage.
 * @return The damage that counts, which is amount for anyone else.
 */
s32 BossMatch_Damage(const SharedPlayer *player, s32 amount, s32 kind);

#endif
