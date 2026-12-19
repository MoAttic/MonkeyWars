/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The monkey assignment icon (sprite 507) is a HUD element. Player_UpdateFragTagSelection runs in the world update,
 * and a sprite draw there breaks the frame's 3D world span (a mid frame target seal on the native renderer and lost
 * enhanced lighting state). This runs the real update in every state that draws the icon (3, 4, 5 and 6) against
 * stubbed draw calls and checks it emits no sprite setup and no draw. It then checks the HUD pass of the view draws
 * the queued icon once, and only for that view. */
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/GAME_SESSION.H"
#include "../test_check.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void Player_UpdateFragTagSelection(s8 *world);
/* Weak, so the test also builds and fails on the code before the HUD pass owned the icon. */
extern void Player_DrawFragTagAssignmentIcon(const void *view) __attribute__((weak));
#define HUD_DRAW(view) do { if (Player_DrawFragTagAssignmentIcon) Player_DrawFragTagAssignmentIcon(view); } while (0)

/* Guest words: every object the update reaches through a guest pointer is registered here. */
enum { MAX_OBJECTS = 16 };
static const void *objects[MAX_OBJECTS];
static int object_count;
static unsigned int register_object(const void *host) {
    objects[object_count] = host;
    return 0x80100000u + (unsigned int)(object_count++) * 0x10000u;
}
void *n64c_guest_pointer(unsigned int word) {
    if (word < 0x80100000u || (word - 0x80100000u) / 0x10000u >= (unsigned)object_count) return NULL;
    return (void *)objects[(word - 0x80100000u) / 0x10000u];
}
unsigned int n64c_guest_word(const void *host) {
    int i;
    for (i = 0; i < object_count; ++i)
        if (objects[i] == host) return 0x80100000u + (unsigned int)i * 0x10000u;
    return 0x80000000u;
}

/* The draw model: the update must leave all of these at zero. */
static int sprite_setups;
static int sprite_draws;
static int drawn_resource;
void Onscrn_SetupSpriteMode(s32 mode) {
    (void)mode;
    ++sprite_setups;
}
s32 OnScreen_DrawSpriteResource(s32 resource, s32 index, s16 x, s16 y, f32 sx, f32 sy, s32 scaled) {
    (void)index; (void)x; (void)y; (void)sx; (void)sy; (void)scaled;
    drawn_resource = resource;
    ++sprite_draws;
    return 0;
}

/* The game state the update reads. */
struct Shared_Game g_gameSettings;
s32 g_fragTagSelectionState;
int g_fragTagSelectionClearedFlag;
s32 g_fragTagSelectSoundVariant;
s32 g_selectedProfileHealthOptionEnabled;
s32 g_pickupSavedMusicPlaybackEnabled;
s32 g_hudReferenceViewportWidth = 640;
s32 g_hudReferenceViewportHeight = 480;
u8 g_gameControllerMode;
u8 g_playerHudSpriteMode;
Entry190 g_characterHealthBonuses[8];
f32 g_fragTagRotatingBannerHalfWidth = 0.5f;
f32 g_fragTagRotatingBannerSize = 16.0f;
f32 g_fragTagRotatingViewCenterScale = 0.5f;
f32 g_fragTagRotatingViewIconOffset = 16.0f;
f32 g_fragTagChosenBannerHalfWidth = 0.5f;
f32 g_fragTagChosenBannerSize = 16.0f;
f32 g_fragTagChosenViewCenterScale = 0.5f;
f32 g_fragTagChosenViewIconOffset = 16.0f;

/* Two players, each with a view, a profile and a model. */
enum { PLAYERS = 2 };
static FragTagPlayerStateView players[PLAYERS];
static FragTagCameraStateView views[PLAYERS];
static struct { char pad[0x98]; } profiles[PLAYERS];
static struct { char pad[0x40]; } models[PLAYERS];

static int eligible_count = PLAYERS;
int Cinema_IsSequenceActive(void) { return 0; }
int Cinema_IsSequenceInWindow(void) { return 0; }
void Playerai_EndRound(void *world) { (void)world; }
s32 Playerai_CountEligiblePlayers(char *world) { (void)world; return eligible_count; }
void *Playerai_GetPlayerByIndex(void *world, u32 index) { (void)world; return index < PLAYERS ? &players[index] : NULL; }
void *Playerai_GetEligiblePlayerByIndex(void *world, u32 index) { (void)world; return &players[index % PLAYERS]; }
void Playerai_ClearPlayerResetFlags(char *world) { (void)world; }
void Playerai_ResetAllPlayerHealth(void *world) { (void)world; }
void Playerai_InitializePlayerHealth(void *player) { (void)player; }
void TeamSelect_EmptyWeaponWheelHook(void) {}
void Player_PlacePlayerAtSpawnPoint(void *player, s32 spawn, s32 a, s32 b) { (void)player; (void)spawn; (void)a; (void)b; }
void Actor_RequestActorState(void *body, void *weapon, s32 state) { (void)body; (void)weapon; (void)state; }
void SoundElement_PlaySoundAtPosition(s32 id, CVector3 position, s32 positionWord, s32 flags) {
    (void)id; (void)position; (void)positionWord; (void)flags;
}
s32 Graphu64_NextRandom(void) { return 0; }
s32 Player_GetPlayerIndex(void *a, void *b) { (void)a; (void)b; return 0; }
/* Player_CheckTotalScoreWin reads the match rules: a zero total score target ends its check at once. */
GameSession g_gameSession;
int g_playerRespawnHealth = 0x19000;
void SoundElement_SetMusicPlaybackEnabled(s32 enabled) { (void)enabled; }

static void reset_world(s32 state) {
    int i;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(players, 0, sizeof players);
    memset(views, 0, sizeof views);
    memset(profiles, 0, sizeof profiles);
    memset(models, 0, sizeof models);
    object_count = 0;
    /* Register the objects before any guest word is made from their address. */
    for (i = 0; i < PLAYERS; ++i) {
        register_object(&views[i]);
        register_object(&profiles[i]);
        register_object(&models[i]);
    }
    for (i = 0; i < PLAYERS; ++i) {
        views[i].viewportWidth = 320.0f;
        views[i].viewportHeight = 240.0f;
        views[i].viewportX = (f32)(i * 320);
        views[i].viewportY = 0.0f;
        players[i].playerIndex = i;
        GUEST_SET(players[i].view, &views[i]);
        GUEST_SET(players[i].profile, &profiles[i]);
        GUEST_SET(players[i].model, &models[i]);
    }
    memset(&g_gameSession, 0, sizeof g_gameSession);
    g_gameSettings.counters.m_bFragTagOn = 1;
    g_gameSettings.counters.elapsed = 1;
    g_gameSettings.counters.m_FragTagFlipTimer = 1;
    g_fragTagSelectionState = state;
    sprite_setups = 0;
    sprite_draws = 0;
}

int main(void) {
    static const s32 icon_states[] = { 3, 4, 5, 6 };
    size_t s;
    int hud_draws;

    for (s = 0; s < sizeof(icon_states) / sizeof(icon_states[0]); ++s) {
        reset_world(icon_states[s]);
        Player_UpdateFragTagSelection((s8 *)&g_gameSettings);
        Test_Check(sprite_setups == 0, "the world update sets up no sprite mode");
        Test_Check(sprite_draws == 0, "the world update draws no sprite");
        HUD_DRAW(NULL);
        Test_Check(sprite_draws == 0, "a HUD pass with no view draws nothing");
        /* Drain what the update queued, so the next state starts clean. */
        HUD_DRAW(&views[0]);
        HUD_DRAW(&views[1]);
    }

    /* The icon is not lost: the HUD pass of the view the update chose draws it once. */
    reset_world(3);
    Player_UpdateFragTagSelection((s8 *)&g_gameSettings);
    Test_Check(sprite_draws == 0, "the update still draws nothing");
    HUD_DRAW(&views[1]);
    Test_Check(sprite_draws == 0, "another view's HUD pass does not draw it");
    HUD_DRAW(&views[0]);
    Test_Check(sprite_draws == 1 && drawn_resource == 507, "the chosen view's HUD pass draws sprite 507 once");
    Test_Check(sprite_setups == 1, "the HUD pass sets up the sprite mode for its own draw");
    hud_draws = sprite_draws;
    HUD_DRAW(&views[0]);
    Test_Check(sprite_draws == hud_draws, "a drawn icon is dropped, the next HUD pass draws nothing");

    puts("fragtag_icon: ok");
    return 0;
}
