/* SPDX-License-Identifier: GPL-3.0-or-later */
/* While the arena intro camera flies over (Cinema_IsSequenceActive) the players stand idle by default and run in place only
   when the option g_flyoverRun is on (the N64 behaviour). The game's own standing and walking state objects are linked. The
   cinema, the option, the state switch and the movement helpers are faked here. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

enum { RUN_ANIMATION = 2010, STAND_ANIMATION = 1, STATE_STANDING = 2, STATE_WALKING = 3 };

extern void Player_UpdateStandingState(SharedPlayer *player, void *body);
extern void Playerai_UpdateWalkingMovement(void *player, void *body);
extern s32 Player_FlyoverHoldsIdle(void);

int g_fragTagModelId = 7777;
s32 g_playerSpecialModelIds[4] = {7001, 7002, 7003, 7004};
unsigned char g_playerSpecialAnimationTable[16];
float g_frameElapsedTime = 1.0f;
float g_playerWalkingJumpDelayLimit, g_playerWalkingStepSpeedThreshold, g_playerWalkingStepInterval = 1.0f,
      g_playerWalkAnimationSwapTime, g_playerWalkFireFA0Duration, g_playerWalkFire1004Duration,
      g_playerWalkFire5E5BDuration, g_playerWalkFire5E56Duration, g_playerWalkFire5E5CDuration,
      g_playerWalkFire5E57Duration, g_playerWalkFire5E59Duration, g_playerWalkFire5E54Duration,
      g_playerWalkFire5E5ADuration, g_playerWalkFire5E55Duration;

static int cinema_active, run_option;
static int state_requests, last_state, thrust_calls;
static char guest_scratch[8192];

s32 Cinema_IsSequenceActive(void) { return cinema_active; }
int NativeOptions_FlyoverRun(void) { return run_option; }
void *n64c_guest_pointer(u32 word) { (void)word; return guest_scratch; }
u32 n64c_guest_word(const void *host) { (void)host; return 0u; }
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state) {
    (void)player; (void)body;
    ++state_requests;
    last_state = state;
    return 1;
}
void Player_UpdateWeaponSwayAndBob(SharedPlayer *player, void *body) { (void)player; (void)body; }
void Player_UpdateViewAngles(SharedPlayer *player, void *body, char *tuning) { (void)player; (void)body; (void)tuning; }
f32 Player_TurnForAnimation(SharedPlayer *player, f32 heading) { (void)player; return heading; }
void Player_EaseOwnerHeightEffect(struct EffectOwnerObject *object) { (void)object; }
void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate) { (void)value; (void)target; (void)rate; }
void Player_UpdateGroundThrustAndBoost(SharedPlayer *player, PlayerBodyPositionYawView *body, SharedMovement *tuning) {
    (void)player; (void)body; (void)tuning;
    ++thrust_calls;
}

static SharedPlayer player;
static char body[1024];

static void reset(int cinema, int run, f32 lift) {
    memset(&player, 0, sizeof player);
    memset(body, 0, sizeof body);
    memset(guest_scratch, 0, sizeof guest_scratch);
    cinema_active = cinema;
    run_option = run;
    state_requests = last_state = thrust_calls = 0;
    player.views5E8.view6A8_44.lift = lift;
    player.views5E8.view86C_127.animation = STAND_ANIMATION;
}

int main(void) {
    /* the hold itself: only the flyover with the option off holds the players idle */
    reset(0, 0, 0.0f);
    assert(!Player_FlyoverHoldsIdle() && "no flyover, no hold");
    reset(0, 1, 0.0f);
    assert(!Player_FlyoverHoldsIdle() && "no flyover, option on, no hold");
    reset(1, 0, 0.0f);
    assert(Player_FlyoverHoldsIdle() && "flyover with the option off holds the players idle");
    reset(1, 1, 0.0f);
    assert(!Player_FlyoverHoldsIdle() && "flyover with the option on is the N64 run in place");

    /* a standing player with the stick held starts to walk, except while the flyover holds idle */
    reset(0, 0, 1.0f);
    Player_UpdateStandingState(&player, body);
    assert(state_requests == 1 && last_state == STATE_WALKING && "outside the flyover the stick starts the walk");
    reset(1, 0, 1.0f);
    Player_UpdateStandingState(&player, body);
    assert(state_requests == 0 && "during the flyover with the option off the stick does not start the walk");
    reset(1, 1, 1.0f);
    Player_UpdateStandingState(&player, body);
    assert(state_requests == 1 && last_state == STATE_WALKING && "during the flyover with the option on the walk starts");

    /* a player already walking when the flyover starts goes back to standing and keeps its idle animation */
    reset(1, 0, 1.0f);
    player.views5E8.view86C_125.animationId = STAND_ANIMATION;
    Playerai_UpdateWalkingMovement(&player, body);
    assert(state_requests == 1 && last_state == STATE_STANDING && "the flyover returns a walker to standing");
    assert(player.views5E8.view86C_125.animationId == STAND_ANIMATION && thrust_calls == 0 &&
           "the held walker plays no run animation and takes no thrust");
    reset(1, 1, 1.0f);
    Playerai_UpdateWalkingMovement(&player, body);
    assert(thrust_calls == 1 && player.views5E8.view86C_125.animationId == RUN_ANIMATION &&
           "with the option on the walker runs in place as on the N64");
    reset(0, 0, 1.0f);
    Playerai_UpdateWalkingMovement(&player, body);
    assert(thrust_calls == 1 && player.views5E8.view86C_125.animationId == RUN_ANIMATION &&
           "outside the flyover the walker is unchanged");

    printf("flyover_idle_guest64 ok\n");
    return 0;
}
