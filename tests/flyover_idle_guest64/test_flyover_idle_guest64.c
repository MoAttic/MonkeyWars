/* SPDX-License-Identifier: GPL-3.0-or-later */
/* While the arena intro camera flies over (Cinema_IsSequenceActive) the players stand idle by default: the walk state is
   refused, so no run animation plays. With the option g_flyoverRun on they run in place as on the N64. The game's own
   state switch is linked, the cinema and the option are faked here. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

enum { STATE_STANDING = 2, STATE_WALKING = 3, STATE_JUMPING = 5 };

extern s32 Player_FlyoverHoldsIdle(void);

static int cinema_active, run_option;
static char guest_scratch[8192];
unsigned char g_gameSettings[1 << 16];

s32 Cinema_IsSequenceActive(void) { return cinema_active; }
int NativeOptions_FlyoverRun(void) { return run_option; }
s32 Playerai_IsRoundEndState(void *player) { (void)player; return 0; }
void *n64c_guest_pointer(u32 word) { (void)word; return guest_scratch; }
u32 n64c_guest_word(const void *host) { (void)host; return 0u; }
void (*n64c_callback_resolve(unsigned int token))(void) { (void)token; return 0; }

static SharedPlayer player;

static void reset(int cinema, int run) {
    memset(&player, 0, sizeof player);
    memset(guest_scratch, 0, sizeof guest_scratch);
    cinema_active = cinema;
    run_option = run;
    player.views5E8.view650_16.state = STATE_STANDING;
}

int main(void) {
    reset(0, 0);
    assert(!Player_FlyoverHoldsIdle() && "no flyover, no hold");
    reset(0, 1);
    assert(!Player_FlyoverHoldsIdle() && "no flyover with the option on, no hold");
    reset(1, 0);
    assert(Player_FlyoverHoldsIdle() && "the flyover with the option off holds the players idle");
    reset(1, 1);
    assert(!Player_FlyoverHoldsIdle() && "the flyover with the option on is the N64 run in place");

    reset(0, 0);
    assert(Player_SetPlayerState(&player, &player, STATE_WALKING) == 1 &&
           player.views5E8.view650_16.state == STATE_WALKING && "outside the flyover a player may walk");

    reset(1, 0);
    assert(Player_SetPlayerState(&player, &player, STATE_WALKING) == 0 &&
           player.views5E8.view650_16.state == STATE_STANDING && "the flyover refuses the walk state by default");
    assert(Player_SetPlayerState(&player, &player, STATE_STANDING) == 1 &&
           player.views5E8.view650_16.state == STATE_STANDING && "the flyover still takes the standing state");
    assert(Player_SetPlayerState(&player, &player, STATE_JUMPING) == 1 &&
           player.views5E8.view650_16.state == STATE_JUMPING && "the flyover leaves the other states alone");

    reset(1, 1);
    assert(Player_SetPlayerState(&player, &player, STATE_WALKING) == 1 &&
           player.views5E8.view650_16.state == STATE_WALKING && "with the option on the flyover walks as on the N64");

    printf("flyover_idle_guest64 ok\n");
    return 0;
}
