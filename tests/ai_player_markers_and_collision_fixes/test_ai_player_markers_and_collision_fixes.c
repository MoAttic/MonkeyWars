/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge inputs of the player markers, the ammo counters, the cinema reset and the collision helpers.
 * Every check runs and reports, except the weapon indices, which run last because a bad one faults.
 */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "PORT/HUD_VIEW.H"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern f32 CCollision_DistanceToSegment(CVector3 *a, CVector3 *b, CVector3 *p);
extern void CCollision_ExpandBoxCoordinates(float *s, float *d);
extern void CCinema_ResetSequenceContext(void);
extern void *Playerai_FindNearestForceMarker(CPlayerPool *players, void *position);
extern int Playerai_HasForceMarker(char *player);
extern void Playerai_StartDamageTimer(void *player, float target, float rate, void *source,
                                      int tag);
extern void Playerai_ClearDamageTimers(void *player);
extern void Playerai_DrawAmmoCounters(SharedPlayer *player, GameplayCamera *view);
extern void Player_DrawRedMarkerPrism(SharedPlayer *player);

static int failures;

static void check(bool condition, const char *description) {
    if (!condition) {
        (void)fprintf(stderr, "FAIL: %s\n", description);
        ++failures;
    }
}

static bool near_to(float value, float expected) {
    return fabsf(value - expected) <= fabsf(expected) * 1e-5f + 1e-5f;
}

static float distance(float ax, float bx, float px, float py) {
    CVector3 a = {ax, 0.0f, 0.0f}, b = {bx, 0.0f, 0.0f}, p = {px, py, 0.0f};
    return CCollision_DistanceToSegment(&a, &b, &p);
}

static void check_distance(void) {
    check(near_to(distance(0.0f, 10.0f, 5.0f, 3.0f), 3.0f), "distance to the middle of a segment");
    check(near_to(distance(0.0f, 10.0f, -3.0f, 4.0f), 5.0f), "distance before the first end");
    check(near_to(distance(0.0f, 10.0f, 13.0f, 4.0f), 5.0f), "distance past the second end");
    check(near_to(distance(2.0f, 2.0f, 5.0f, 4.0f), 5.0f), "a segment of no length is a point");
    check(near_to(distance(0.0f, 1e30f, 5e29f, 1.0f), 1.0f),
          "distance to the middle of a huge segment");
    check(near_to(distance(0.0f, 1e30f, 0.0f, 7.0f), 7.0f),
          "distance to the first end of a huge segment");
    check(near_to(distance(0.0f, 1.0f, 1e30f, 0.0f), 1e30f), "distance to a huge point");
    check(near_to(distance(1e30f, 1e30f, 0.0f, 0.0f), 1e30f),
          "distance to a huge segment of no length");
    check(!isfinite(distance(0.0f, 1.0f, NAN, 0.0f)),
          "a point that is not a number has no finite distance");
}

static void check_expand(void) {
    float in[6] = {1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f};
    static const float pattern[24] = {1, 2, 3, 4, 2, 3, 4, 2, 6, 1, 2, 6,
                                      1, 5, 3, 4, 5, 3, 4, 5, 6, 1, 5, 6};
    float out[24];
    CCollision_ExpandBoxCoordinates(in, out);
    for (int i = 0; i < 24; ++i) {
        check(out[i] == pattern[i], "the box expands to its 24 words");
    }
}

static void check_cinema_reset(void) {
    Shared_MenuContext *context = g_cinemaSequenceState;
    memset(context, 0xA5, sizeof *context);
    CCinema_ResetSequenceContext();
    check(context->owner == NULL && context->target == NULL && context->callbackE4 == NULL,
          "the reset clears pointers");
    check(context->time == 0.0f && context->fade == 0.0f && context->position.x == 0.0f &&
              context->yaw == 0.0f,
          "the reset clears scalars");
    check(context->elementCursor[0] == -1 && context->elementCursor[1] == -1 &&
              context->targetD8 == -1 && context->resourceDC == -1 && context->requestE0 == -1,
          "the reset sets the empty markers");
    check(context->messageCount == 0 && context->loopBounds[0] == 0,
          "the reset clears messages and the loop mode");
}

static SharedPlayer first, second;
static CPlayerPool pool;

static void *nearest(float firstX, float secondX) {
    CVector3 origin = {0.0f, 0.0f, 0.0f};
    memset(&first, 0, sizeof first);
    memset(&second, 0, sizeof second);
    memset(&pool, 0, sizeof pool);
    first.controlKind = second.controlKind = 1;
    first.zoom = second.zoom = 1.0f;
    first.aimPosition.x = firstX;
    second.aimPosition.x = secondX;
    first.next = &second;
    pool.m_ActiveList.head = &first;
    return Playerai_FindNearestForceMarker(&pool, &origin);
}

static void check_nearest_marker(void) {
    check(nearest(1.0f, 2.0f) == &first && nearest(2.0f, 1.0f) == &second,
          "the nearer marker wins");
    check(nearest(NAN, 1.0f) == &second, "a marker that is not a number does not win");
    check(nearest(1.0f, NAN) == &first, "a later marker that is not a number does not win");
    check(nearest(NAN, NAN) == NULL, "no marker has a place");
    check(nearest(3e30f, 1e30f) == &second, "the nearer of two huge markers wins");
    pool.m_ActiveList.head = NULL;
    CVector3 origin = {0.0f, 0.0f, 0.0f};
    check(Playerai_FindNearestForceMarker(&pool, &origin) == NULL, "an empty list has no marker");
    first.zoom = NAN;
    check(!Playerai_HasForceMarker((char *)&first), "a time that is not a number is no marker");
}

static void check_damage_timers(void) {
    static const float bad[][2] = {{10.0f, 0.0f},     {10.0f, -1.0f},   {10.0f, NAN},
                                   {10.0f, INFINITY}, {10.0f, FLT_MAX}, {NAN, 2.0f},
                                   {INFINITY, 2.0f},  {-INFINITY, 2.0f}};
    static SharedPlayer player;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        memset(&player, 0, sizeof player);
        Playerai_StartDamageTimer(&player, bad[i][0], bad[i][1], NULL, 1);
        const PlayerDamageTimer *slot = &player.damageTimers[0];
        check(slot->m_FramesRemaining == 0.0f && slot->m_DamagePerFrame == 0.0f &&
                  slot->m_TotalDamage == 0.0f && slot->m_bIsInflator == 0,
              "a timer that cannot run takes no slot");
    }
    memset(&player, 0, sizeof player);
    Playerai_StartDamageTimer(&player, 30.0f, 3.0f, NULL, 1);
    const PlayerDamageTimer *timer = &player.damageTimers[0];
    check(timer->m_FramesRemaining > 0.0f &&
              near_to(timer->m_DamagePerFrame * timer->m_FramesRemaining, 30.0f),
          "a sound timer takes the first slot");
    Playerai_ClearDamageTimers(&player);
    check(timer->m_FramesRemaining == 0.0f, "clearing frees the slot");
}

static void check_viewports(void) {
    static const float sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}};
    const HudAmmoMetrics metrics = {4.0f, 8.0f, 8.0f, 12.0f, 12.0f};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const HudCounterView view = {0.0f,        0.0f,        sizes[i][0], sizes[i][1],
                                     sizes[i][0], sizes[i][1], 1.0f};
        const HudAmmoPlace place = Hud_AmmoPlace(&view, &metrics, 40.0f, -40.0f);
        check(isfinite(place.iconX) && isfinite(place.iconY) && isfinite(place.numberX) &&
                  isfinite(place.numberY) && place.scale > 0.0f,
              "the ammo counter has a finite place");
    }
}

static void check_marker_off(void) {
    static SharedPlayer player;
    player.markerState = 0;
    Player_DrawRedMarkerPrism(&player);
}

/** A weapon index outside the weapons that show ammo must not reach the weapon table. */
static void check_weapon_indices(void) {
    static const s16 indices[] = {0, 17, 18, 21, 22, -1, INT16_MAX, INT16_MIN};
    static SharedPlayer player;
    static GameplayCamera view;
    view.viewWidth = view.viewHeight = 1.0f;
    for (size_t i = 0; i < sizeof indices / sizeof indices[0]; ++i) {
        memset(&player, 0, sizeof player);
        player.selectedWeapon = indices[i];
        Playerai_DrawAmmoCounters(&player, &view);
    }
}

/**
 * Runs the edge checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    check_distance();
    check_expand();
    check_cinema_reset();
    check_nearest_marker();
    check_damage_timers();
    check_viewports();
    check_marker_off();
    check_weapon_indices();
    return failures == 0 ? 0 : 1;
}
