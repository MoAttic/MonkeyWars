/* SPDX-License-Identifier: GPL-3.0-or-later */
/* FIGHTER_FALLEN.H of a match where nobody left a body, for tests of game units that link a caller of it. Weak, so a test
 * that looks at one of the calls has its own. */
#include <stddef.h>

#include "PORT/FIGHTER_FALLEN.H"

__attribute__((weak)) void Fighter_LevelLeft(void) {
}

__attribute__((weak)) void Fighter_FallenStep(void) {
}

__attribute__((weak)) bool Fighter_HasFallen(const struct SharedPlayer *player) {
    (void)player;
    return false;
}

__attribute__((weak)) void Fighter_NoteHit(struct SharedPlayer *victim, const FighterHit *hit) {
    (void)victim;
    (void)hit;
}

__attribute__((weak)) void Fighter_PushFallen(const FighterHit *hit) {
    (void)hit;
}

__attribute__((weak)) bool Fighter_FallenStops(const struct Shared_Particle *shot, CVector3 from, CVector3 to,
                                               CVector3 *place) {
    (void)shot;
    (void)from;
    (void)to;
    (void)place;
    return false;
}

__attribute__((weak)) void Fighter_DrawFallen(struct GameplayCamera *view) {
    (void)view;
}
__attribute__((weak)) void Fighter_WoundFallen(const struct Shared_Particle *shot, CVector3 place, float health) {
    (void)shot, (void)place, (void)health;
}
