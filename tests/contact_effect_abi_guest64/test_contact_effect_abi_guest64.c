/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies that Events_DeliverContactEffect passes (void *, void *, s32, CVector3, ContactEffectStyle)
   with matching x86_64 SysV ABI to the g_effectCallbackFlags handlers. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/OBJRECAT5F14.H"
#include "SYSTEM/EVENT_DAMAGE_AND_IMPACT_VIEWS.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "RENDER/RANGENODE.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void Events_DeliverContactEffect(void *target, void *source, s32 effect, s32 unused, CVector3 position, ContactEffectStyle style);
extern void Events_SpawnActorEffect();
extern void Events_StopClipEvent();
extern void Events_SetActorLoopingSound();
extern void Events_StartEnabledCameraEmitter();
extern void Events_SpawnFilteredActorEffect();

Shared_World g_world;
GameSession g_gameSession;
MenuMatchGlobals g_frontendScreenStatus;
N64cGuestPtr g_transientPlayerList;
#undef g_effectCallbackFlags
unsigned int g_effectCallbackFlags[74];
#define g_effectCallbackFlags STORAGE_VIEW(g_effectCallbackFlags, ContactEffectEntry[])
f32 k_playerEventClipScale[2] = { 1.0f, 0.5f };
f32 k_eventEmitterAngleConstants[2] = { 1.0f, 1.0f };

static void (*callback_slots[16])(void);

void (*n64c_callback_resolve(unsigned int token))(void) {
    if (token >= 1 && token < 16) {
        return callback_slots[token];
    }
    return 0;
}

void *n64c_guest_pointer(u32 word) { (void)word; return 0; }
u32 n64c_guest_word(const void *host) { (void)host; return 0; }

/* Captured stub state */
static void *got_spawn_actor;
static s32 got_spawn_kind;
static CVector3 got_spawn_pos;
static int got_spawn_calls;

void Barrel_SpawnActorEffect(void *actor, s32 kind, Triple input, s32 unused0) {
    (void)unused0;
    got_spawn_actor = actor;
    got_spawn_kind = kind;
    memcpy(&got_spawn_pos, &input, sizeof(got_spawn_pos));
    ++got_spawn_calls;
}

static s32 got_dialog_group;
static int got_dialog_calls;
void SoundElement_PlayDialogGroup(s32 group) {
    got_dialog_group = group;
    ++got_dialog_calls;
}

static void *got_loop_obj;
static s32 got_loop_sound;
static int got_loop_calls;
void Barrel_SetLoopingSound(u8 *obj, u8 *state, s32 sound) {
    (void)state;
    got_loop_obj = obj;
    got_loop_sound = sound;
    ++got_loop_calls;
}

static f32 got_emit_ax, got_emit_ay, got_emit_az, got_emit_scale;
static s32 got_emit_val;
static CVector3 got_emit_pos;
static int got_emit_calls;
s32 Gsky_StartEmitter(void *obj, f32 ax, f32 ay, f32 az, f32 scale, s32 value, CVector3 pos) {
    (void)obj;
    got_emit_ax = ax;
    got_emit_ay = ay;
    got_emit_az = az;
    got_emit_scale = scale;
    got_emit_val = value;
    got_emit_pos = pos;
    ++got_emit_calls;
    return 0;
}

static ContactEffectStyle make_style_words(s32 first, s32 second) {
    struct IntPair pair;
    ContactEffectStyle style;
    pair.first = first;
    pair.second = second;
    memcpy(&style, &pair, sizeof(style));
    return style;
}

int main(void) {
    static union { LevelActor a; char raw[0x400]; } actor_u;
    LevelActor *actor_p = &actor_u.a;
    static Filter filter;
    CVector3 pos = { 12.5f, -34.25f, 56.75f };
    ContactEffectStyle style;

    memset(&g_world, 0, sizeof(g_world));
    g_world.mode = 4;
    memset(&g_gameSession, 0, sizeof(g_gameSession));
    memset(&actor_u, 0, sizeof(actor_u));
    memset(&filter, 0, sizeof(filter));

    /* Register handlers in g_effectCallbackFlags */
    callback_slots[1] = (void (*)(void))Events_SpawnActorEffect;
    GUEST_SET_WORD(g_effectCallbackFlags[1].handler, 1);

    callback_slots[2] = (void (*)(void))Events_StopClipEvent;
    GUEST_SET_WORD(g_effectCallbackFlags[2].handler, 2);

    callback_slots[3] = (void (*)(void))Events_SetActorLoopingSound;
    GUEST_SET_WORD(g_effectCallbackFlags[3].handler, 3);

    callback_slots[4] = (void (*)(void))Events_SetActorEffectMode;
    GUEST_SET_WORD(g_effectCallbackFlags[4].handler, 4);

    callback_slots[5] = (void (*)(void))Events_StartEnabledCameraEmitter;
    GUEST_SET_WORD(g_effectCallbackFlags[5].handler, 5);

    callback_slots[6] = (void (*)(void))Events_SetActorEventBit;
    GUEST_SET_WORD(g_effectCallbackFlags[6].handler, 6);

    callback_slots[7] = (void (*)(void))Events_ClearActorEventBit;
    GUEST_SET_WORD(g_effectCallbackFlags[7].handler, 7);

    callback_slots[8] = (void (*)(void))Events_SpawnFilteredActorEffect;
    GUEST_SET_WORD(g_effectCallbackFlags[8].handler, 8);

    /* 1. Events_SpawnActorEffect: must receive kind 0x503 and exact CVector3 pos */
    style = make_style_words(0x503, 0);
    Events_DeliverContactEffect(actor_p, actor_p, 1, -1, pos, style);
    assert(got_spawn_calls == 1);
    assert(got_spawn_actor == actor_p);
    assert(got_spawn_kind == 0x503);
    assert(got_spawn_pos.x == 12.5f && got_spawn_pos.y == -34.25f && got_spawn_pos.z == 56.75f);

    /* 2. Events_StopClipEvent: must receive dialog group from style.first */
    style = make_style_words(0x42, 0);
    Events_DeliverContactEffect(actor_p, actor_p, 2, -1, pos, style);
    assert(got_dialog_calls == 1 && got_dialog_group == 0x42);

    /* 3. Events_SetActorLoopingSound: must receive sound id from style.first */
    ((u8 *)actor_p)[0] = 1;
    style = make_style_words(0x77, 0);
    Events_DeliverContactEffect(actor_p, actor_p, 3, -1, pos, style);
    assert(got_loop_calls == 1 && got_loop_obj == actor_p && got_loop_sound == 0x77);

    /* 4. Events_SetActorEffectMode: must write mode from style.first */
    style = make_style_words(5, 0);
    Events_DeliverContactEffect(actor_p, actor_p, 4, -1, pos, style);
    assert(actor_p->effectMode == 5);

    /* 5. Events_StartEnabledCameraEmitter: must receive Vec4s from style and CVector3 pos */
    {
        Vec4s v = { 10, 20, 30, 40 };
        memcpy(&style, &v, sizeof(style));
        Events_DeliverContactEffect(actor_p, actor_p, 5, -1, pos, style);
        assert(got_emit_calls == 1);
        assert(got_emit_ax == 10.0f && got_emit_ay == 20.0f && got_emit_az == 30.0f);
        assert(got_emit_scale == 20.0f && got_emit_val == 1);
        assert(got_emit_pos.x == 12.5f && got_emit_pos.y == -34.25f && got_emit_pos.z == 56.75f);
    }

    /* 6 & 7. Events_SetActorEventBit / Events_ClearActorEventBit */
    *(s32 *)(actor_u.raw + 0x2E0) = 0;
    style = make_style_words(3, 0);
    Events_DeliverContactEffect(actor_p, actor_p, 6, -1, pos, style);
    assert(*(s32 *)(actor_u.raw + 0x2E0) == (1 << 3));
    Events_DeliverContactEffect(actor_p, actor_p, 7, -1, pos, style);
    assert(*(s32 *)(actor_u.raw + 0x2E0) == 0);

    /* 8. Events_SpawnFilteredActorEffect */
    filter.type = 1;
    filter.mask = (1 << 2);
    got_spawn_calls = 0;
    style = make_style_words(0x82, 2);
    Events_DeliverContactEffect(actor_p, &filter, 8, -1, pos, style);
    assert(got_spawn_calls == 1 && got_spawn_kind == 0x82);
    assert(got_spawn_pos.x == 12.5f && got_spawn_pos.y == -34.25f && got_spawn_pos.z == 56.75f);

    puts("contact effect abi guest64: ok");
    return 0;
}
