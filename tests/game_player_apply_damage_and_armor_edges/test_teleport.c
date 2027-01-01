/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Teleportation power: a fighter whose health drops through a fraction of its maximum is carried off, and the place it
 * left shows that it did not die. */
#include "harness.h"

enum { TELEPORTATION = 0x100, THROUGH_HALF = 51 * POINT, SHORT_OF_HALF = 10 * POINT };

static const char MESSAGE[] = "Teleported to safety...(?)";

static void hit_with_power(s32 amount) {
    Harness_Reset(0);
    g_players[VICTIM].fxFlags = TELEPORTATION;
    g_players[VICTIM].actor.position0 = (CVector3){100.0f, 20.0f, -30.0f};
    Harness_Hit(VICTIM, amount, 0, -1);
}

static void jump_gives_one_cue(void) {
    hit_with_power(THROUGH_HALF);
    Test_Check(g_log.places == 1, "the power carries the fighter off");
    Test_Check(g_log.departure_sounds == 1, "one jump gives one sound 560");
    Test_Check(g_log.departure_sound_at.x == 100.0f && g_log.departure_sound_at.y == 20.0f &&
                   g_log.departure_sound_at.z == -30.0f,
               "the sound stands where the fighter left");
    Test_Check(g_log.sparks == 1, "one jump gives one flash");
    Test_Check(g_log.spark_at.x == 100.0f && g_log.spark_at.y > 20.0f && g_log.spark_at.y < 20.0f + ACTOR_HEIGHT &&
                   g_log.spark_at.z == -30.0f,
               "the flash stands at chest height where the fighter left");
    Test_Check(g_log.spark_size == (f32)ACTOR_HEIGHT, "the flash has the size of the fighter");
    Test_Check(g_log.teleport_messages == 1, "the saved player reads one message");
}

static void nothing_without_a_jump(void) {
    hit_with_power(SHORT_OF_HALF);
    Test_Check(g_log.places == 0 && g_log.departure_sounds == 0 && g_log.sparks == 0 && g_log.teleport_messages == 0,
               "a hit that crosses no fraction shows nothing");

    Harness_Reset(0);
    Harness_Hit(VICTIM, THROUGH_HALF, 0, -1);
    Test_Check(g_log.departure_sounds == 0 && g_log.sparks == 0 && g_log.teleport_messages == 0,
               "a fighter without the power shows nothing");
}

static void jump_without_a_view(void) {
    Harness_Reset(0);
    g_players[VICTIM].fxFlags = TELEPORTATION;
    g_players[VICTIM].view = 0;
    Harness_Hit(VICTIM, THROUGH_HALF, 0, -1);
    Test_Check(g_log.departure_sounds == 1 && g_log.sparks == 1, "others hear and see a bot leave");
    Test_Check(g_log.teleport_messages == 0, "a fighter without a view reads nothing");
}

void Test_Teleport(void) {
    g_teleport_message = MESSAGE;
    jump_gives_one_cue();
    nothing_without_a_jump();
    jump_without_a_view();
}
