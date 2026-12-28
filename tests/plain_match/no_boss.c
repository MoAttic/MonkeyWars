/* SPDX-License-Identifier: GPL-3.0-or-later */
/* TRIALS/BOSS_MATCH.H with no pack boss in the match, for the slice tests that take single units of the game. tests/boss_match
 * runs the real one. */
#include "TRIALS/BOSS_MATCH.H"

#include "motech/status.h"

int BossMatch_Begin(const BossMatchSetup *setup) {
    (void)setup;
    return MOTECH_ERR_NOT_FOUND;
}
void BossMatch_End(void) {}
const LevelTour *BossMatch_Tour(void) {
    return nullptr;
}
s32 BossMatch_IntroSeats(void) {
    return 1;
}
void BossMatch_IntroCast(GameSession *session) {
    (void)session;
}
void BossMatch_IntroFrame(void) {}
bool BossMatch_ShowsIntro(void) {
    return false;
}
const char *BossMatch_Title(const SharedPlayer *player) {
    (void)player;
    return nullptr;
}
void BossMatch_RoundStart(void) {}
bool BossMatch_Frame(struct CPlayerPool_t *world) {
    (void)world;
    return false;
}
bool BossMatch_HoldsInput(const SharedPlayer *player) {
    (void)player;
    return false;
}
s32 BossMatch_MaxHealth(const SharedPlayer *player) {
    (void)player;
    return 0;
}
void BossMatch_Bounds(LevelActor *actor) {
    (void)actor;
}
int BossMatch_Boxes(const LevelActor *actor, Box out[BOSS_MATCH_BOXES]) {
    (void)actor, (void)out;
    return 0;
}
bool BossMatch_NoteHit(const LevelActor *victim, const LevelActor *source, CVector3 place) {
    (void)victim, (void)source, (void)place;
    return false;
}
s32 BossMatch_Damage(const SharedPlayer *player, s32 amount, s32 kind) {
    (void)player, (void)kind;
    return amount;
}
