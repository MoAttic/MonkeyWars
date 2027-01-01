/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the view of a player shows when it kills, falls or is stunned. A watched bot gets what a person gets, in every match type and
 * in every seat, and a player with no view gets nothing. */
#include <stdint.h>
#include <string.h>

#include "TYPES.H"
#include "AI/PLAYER/PLAYERAI_RESETPLAYERAFTERDEATH.H"
#include "AI/PLAYERAI/PLAYERAI.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/PLAYER_OVERLAY.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "match_roles.h"
#include "test_check.h"

enum { KILLER, VICTIM, PLAYERS };
enum { LINES = 8, LINE_SIZE = 32, LAST_SEAT = COM_SEAT_MAX - 1 };

/** Who plays a player, and whether the player has a view. */
typedef enum Watch { PERSON, WATCHED_BOT, UNSEEN_BOT, WATCHES } Watch;

static SharedPlayer s_players[PLAYERS];
static GameplayCamera s_cameras[PLAYERS];
static _Alignas(16) unsigned char s_definition[1024];

static struct {
    int overlays;
    const GameplayCamera *camera;
    PlayerOverlayKind kind;
    const SharedPlayer *player;
    int lines;
    const void *views[LINES];
    char text[LINES][LINE_SIZE];
    int draws;
    int fill;
    float tint[5];
} s_seen;

void PlayerOverlay_Open(GameplayCamera *camera, PlayerOverlayKind kind, SharedPlayer *player) {
    s_seen.overlays++;
    s_seen.camera = camera;
    s_seen.kind = kind;
    s_seen.player = player;
}

void Gsky_PostScaledScreenMessage(void *owner, void *view, char *text, f32 size) {
    (void)owner, (void)size;
    Test_Check(view != NULL && s_seen.lines < LINES, "a line goes to a view");
    Test_Check(strlen(text) < LINE_SIZE, "the line fits");
    memcpy(s_seen.text[s_seen.lines], text, strlen(text) + 1U);
    s_seen.views[s_seen.lines++] = view;
}

void Player_ReleaseObjectHandles(void *player) {
    (void)player;
}

bool Fighter_HasFallen(const SharedPlayer *player) {
    (void)player;
    return false;
}

bool Fighter_BodyOf(SharedPlayer *player, FighterBody *out) {
    (void)player, (void)out;
    return false;
}

void Geometry_DrawActorModelParts(void **resource, void *owner, void *matrix, s32 segment, void *lights, void *textures,
                                  s32 variation) {
    (void)resource, (void)owner, (void)matrix, (void)segment, (void)lights, (void)textures, (void)variation;
    s_seen.draws++;
    s_seen.fill = g_menuModelFillEnabled;
    memcpy(s_seen.tint, g_menuModelFillColor, sizeof s_seen.tint);
}

/** Seats a killer and a victim in a local match of a type. Both are played and seen the same way. */
static void seat(int roles, Watch watch) {
    static const char *const names[PLAYERS] = {"MO", "ADON"};
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(s_players, 0, sizeof s_players);
    memset(s_cameras, 0, sizeof s_cameras);
    memset(&s_seen, 0, sizeof s_seen);
    g_gameSettings.local = 1;
    for (int i = 0; i < PLAYERS; i++) {
        SharedPlayer *const player = &s_players[i];
        Shared_PlayerSettingsRecord *const record = &g_gameSettings.playerSettings[i];
        memcpy(record->name, names[i], strlen(names[i]) + 1U);
        record->enabled = 1;
        record->locked = watch != PERSON;
        record->watched = watch == WATCHED_BOT;
        player->record = record;
        player->playerIndex = i;
        player->computerControlled = watch != PERSON;
        player->actor.behavior.animation = player;
        player->actor.definition = (void *)s_definition;
        s_cameras[i].index = i;
        player->view = watch != UNSEEN_BOT ? (void *)&s_cameras[i] : NULL;
    }
    Test_Roles(roles);
}

/** Lets the victim fall to the killer and checks the lines of the two views. */
static void kill(const char *const *killer_lines, const char *const *victim_lines, Watch watch, const char *what) {
    int seen[PLAYERS] = {0};
    const char *const *const want[PLAYERS] = {killer_lines, victim_lines};
    Player_PostKillMessages(&s_players[VICTIM], &s_players[KILLER], NULL);
    for (int i = 0; i < s_seen.lines; i++) {
        const int who = s_seen.views[i] == &s_cameras[KILLER] ? KILLER : VICTIM;
        Test_Check(s_seen.views[i] == &s_cameras[who], "a line goes to the view of the killer or of the victim");
        const char *const line = want[who][seen[who]++];
        Test_Check(line != NULL && strcmp(line, s_seen.text[i]) == 0, what);
    }
    for (int who = 0; who < PLAYERS; who++) {
        Test_Check(watch == UNSEEN_BOT ? seen[who] == 0 : want[who][seen[who]] == NULL, what);
    }
}

/** The lines of a kill. A fall without a role has none for anyone: the names under the score and the killed by overlay tell of it. */
static void check_kill_lines(Watch watch) {
    static const char *const none[] = {NULL};
    static const char *const tagged[] = {"tagged by MO", NULL};
    static const char *const tags[] = {"you tagged ADON", NULL};
    static const char *const lost[] = {"killed by MO", "you lost the flag!!!", NULL};
    static const char *const took[] = {"you tagged ADON", "He dropped the flag!!!", NULL};

    seat(ROLES_FRAG_TAG, watch);
    G_MonkeyMark(s_players[VICTIM].record);
    kill(tags, tagged, watch, "both players of a tag read of it");
    seat(ROLES_CAPTURE_THE_FLAG, watch);
    Test_Check(G_FlagClaim(s_players[VICTIM].record), "the victim has the flag");
    kill(took, lost, watch, "both players of a lost flag read of it");
    for (int roles = ROLES_CAPTURE_THE_FLAG; roles <= ROLES_TEAM; roles++) {
        seat(roles, watch);
        kill(none, none, watch, "a fall without a role has no line");
    }
}

/** The killed by overlay opens in the view of the player that fell, whatever its seat. */
static void check_death(Watch watch, int index) {
    LevelActor body = {0};
    seat(ROLES_NONE, watch);
    s_players[VICTIM].playerIndex = index;
    Playerai_ResetPlayerAfterDeath(&s_players[VICTIM], &body);
    if (watch == UNSEEN_BOT) {
        Test_Check(s_seen.overlays == 0, "a bot nobody watches opens no overlay");
        return;
    }
    Test_Check(s_seen.overlays == 1 && s_seen.kind == PLAYER_OVERLAY_KILLED, "the killed by overlay opens once");
    Test_Check(s_seen.camera == &s_cameras[VICTIM] && s_seen.player == &s_players[VICTIM], "it opens in the view of the player that fell");
    for (int lives = 0; lives < 2; lives++) {
        g_gameSettings.local = 0;
        s_players[VICTIM].runType = (s16)lives;
        Playerai_ResetPlayerAfterDeath(&s_players[VICTIM], &body);
        Test_Check(s_seen.overlays == 2 + lives && s_seen.kind == (lives ? PLAYER_OVERLAY_CONTINUE : PLAYER_OVERLAY_GAME_OVER),
                   "a match with lives asks a player who has one to continue and ends for any other");
    }
}

/** The tint of a stunned body: blue, or green for the other stun, and as strong for everyone. */
static void check_stun(Watch watch, bool green) {
    enum { GREEN_STUN = 0x4000, TINT = 70, FILL = 3 };
    const float full = 150.0f;
    Lookup lookup = {0};
    seat(ROLES_NONE, watch);
    s_players[VICTIM].jumpCooldown = 1.0f;
    s_players[VICTIM].fxFlags = green ? GREEN_STUN : 0;
    Player_DrawPlayerBodyAndWeapon(&s_players[VICTIM].actor, NULL, (struct ActorRenderSettings *)&lookup);
    Test_Check(s_seen.draws == 1 && s_seen.fill == FILL, "a stunned body is drawn once with a tint");
    Test_Check(s_seen.tint[0] == 0.0f && s_seen.tint[1] == (green ? full : 0.0f) && s_seen.tint[2] == (green ? 0.0f : full),
               "the tint has the colour of the stun");
    Test_Check(s_seen.tint[3] == TINT, "the tint can be seen on a person, a watched bot and any other bot");
    Test_Check(g_menuModelFillEnabled == 0, "the tint ends with the body");
}

int main(void) {
    for (Watch watch = PERSON; watch < WATCHES; watch++) {
        check_kill_lines(watch);
        for (int index = 0; index <= LAST_SEAT; index++) {
            check_death(watch, index);
        }
        check_stun(watch, false);
        check_stun(watch, true);
    }
    return 0;
}
