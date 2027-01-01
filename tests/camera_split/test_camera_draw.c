/* SPDX-License-Identifier: GPL-3.0-or-later */
/* 65 players, one more than there are seats, each with a view: the real Camera_DrawActiveViews draws every one. */
#include <stddef.h>

#include "TYPES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "CAMERA/CAMERA.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "qcommon/com_seat.h"
#include "test_check.h"

enum { VIEWS = 65 };

extern int camera_draw_worlds, camera_draw_clears, camera_draw_lights, camera_draw_panels, camera_draw_overlays;

static GameplayCamera s_cameras[VIEWS];
static SharedPlayer s_players[VIEWS];

int main(void) {
    struct ScreenMessageOwner *const views = g_gameSession.players;
    g_gameSettings.state = 8; /* a menu state, which shows no frame rate */
    for (int i = 0; i < VIEWS; i++) {
        s_cameras[i].next = i + 1 < VIEWS ? &s_cameras[i + 1] : NULL;
        s_cameras[i].viewLeft = (float)(i % 13) * 20.0f;
        s_cameras[i].viewTop = (float)(i / 13) * 40.0f;
        s_cameras[i].viewWidth = 20.0f;
        s_cameras[i].viewHeight = 40.0f;
        s_players[i].view = &s_cameras[i];
        s_players[i].next = i + 1 < VIEWS ? &s_players[i + 1] : NULL;
    }
    views->active.head = (void *)&s_cameras[0];
    views->active.count = VIEWS;
    g_gameSession.menu->m_ActiveList.head = (void *)&s_players[0];
    g_gameSession.menu->m_ActiveList.count = VIEWS;

    for (int frame = 1; frame <= 3; frame++) {
        Camera_DrawActiveViews(views, NULL);
        Test_Check(camera_draw_worlds == frame * VIEWS, "every view draws the world");
        Test_Check(camera_draw_clears == frame * VIEWS, "every view clears its own part");
        Test_Check(camera_draw_lights == frame * VIEWS, "every player view takes its lights");
        Test_Check(camera_draw_overlays == frame * VIEWS, "every view shows its overlay");
        Test_Check(camera_draw_panels == frame * 2 * VIEWS, "every view opens its panel and its divider");
    }
    return 0;
}
