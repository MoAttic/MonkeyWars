/* SPDX-License-Identifier: GPL-3.0-or-later */
/* FIGHTER_BODY.H with no look, for tests of game units that link a caller of it. */
#include <stddef.h>

#include "PORT/FIGHTER_BODY.H"

void Fighter_Bind(const MoTechAnimationApi *animation, const MoTechPhysicsApi *physics) {
    (void)animation;
    (void)physics;
}

void Fighter_Shutdown(void) {
}

void Fighter_Placed(struct SharedPlayer *player) {
    (void)player;
}

bool Fighter_BodyOf(struct SharedPlayer *player, FighterBody *out) {
    (void)player;
    (void)out;
    return false;
}

void Fighter_Fired(struct SharedPlayer *player, int mode) {
    (void)player;
    (void)mode;
}

CVector3 Fighter_GunPlace(const struct LevelActor *actor, int bone, CVector3 place) {
    (void)actor;
    (void)bone;
    return place;
}

__attribute__((weak)) bool Fighter_KeepsGibBurst(const struct SharedPlayer *player) {
    (void)player;
    return true;
}

/* Weak, so a test of a character that does not load has its own answer. */
__attribute__((weak)) bool Fighter_Ready(int number) {
    (void)number;
    return true;
}

bool Fighter_PortraitReady(int number, int seat) {
    (void)number;
    (void)seat;
    return true;
}

bool Fighter_WheelReady(int number) {
    return Fighter_Ready(number);
}

void Fighter_LeavePortrait(int seat) {
    (void)seat;
}

void Fighter_DrawPortrait(int number, int seat, float turn) {
    (void)number;
    (void)seat;
    (void)turn;
}

bool Fighter_PlayCue(struct SharedPlayer *player, const char *cue) {
    (void)player;
    (void)cue;
    return false;
}

bool Fighter_PlayContact(struct SharedPlayer *player, const char *cue) {
    return Fighter_PlayCue(player, cue);
}

bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    (void)low;
    (void)high;
    *out = (MoTechLevelMesh){0};
    return false;
}
