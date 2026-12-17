/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Player_EaseOwnerHeightEffect eases the eye base height at player offset 0x740 toward the height of the owner model
   (struct ModelBlend, height at 0xF4) times 0.9. The 64 bit branch read the owner as struct BarrelAnchorActorView, whose
   height member is elsewhere, so the target was a stray float and the view dropped to the 40.96 floor of the view
   transform on every step of a walk. The owner here carries 184.32 at 0xF4, so the eye base must reach 165.888. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/ACTOR_HEADER.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void Player_EaseOwnerHeightEffect(struct EffectOwnerObject *object);

#define GUEST_BASE 0x1000u

static struct {
    char low[0x100];
    unsigned char owner[0x200];
    unsigned char player[0x800];
} arena;

f32 g_frameElapsedTime = 1.0f;
f32 g_playerOwnerHeightEffectTuning[2] = {0.9f, 82.94399f};
f32 g_boundedIntegrationAndEaseConstants[2] = {0.0f, 0.5f};

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    assert((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena);
    return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
}

/* the easing of the game: the value moves to the target and the 0.5 rate takes it there at once */
void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate) {
    (void)rate;
    *value = target;
}

int main(void) {
    struct EffectOwnerObject *player = (struct EffectOwnerObject *)arena.player;
    f32 stray = 1.0f;
    f32 height = 184.32f;
    f32 eye;
    memset(&arena, 0, sizeof arena);
    assert(offsetof(struct ModelBlend, height) == 0xF4);
    memcpy(arena.owner + 0xF4, &height, sizeof height);
    /* the float a view of another record would read as the height */
    memcpy(arena.owner + offsetof(struct BarrelAnchorActorView, height), &stray, sizeof stray);
    GUEST_SET(player->owner, arena.owner);
    Player_EaseOwnerHeightEffect(player);
    memcpy(&eye, arena.player + 0x740, sizeof eye);
    assert(fabsf(eye - 165.888f) < 0.01f && "the eye base height is the owner height times 0.9");
    puts("owner_height_guest64 ok");
    return 0;
}
