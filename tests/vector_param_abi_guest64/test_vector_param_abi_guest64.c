/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verifies that Playerai_FindNearestPlayer and Gdynlight_AccumulateLightDirections receive
   CVector3 arguments in XMM registers on 64 bit matching their callers. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/LOADOUT.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "RENDER/RANGENODE.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit path"
#endif

extern void *Playerai_FindNearestPlayer(void *world, CVector3 point);
extern void *Playerai_FindPlayerByController(char *object, void *controller);
extern void Gdynlight_AccumulateLightDirections(void *lightList, CVector3 position, CVector3 *left, f32 *remainingIntensity);
extern void Barrel_FillDamagePacket(void *packet, void *damageSource, s32 damage, f32 radius, s32 damageFlags, void *shield);

f32 g_playerDamageAndDistanceConstants[2] = { 0.0f, 1000000.0f };
f32 g_dynamicLightFalloffUnit = 1.0f;
f32 g_dynamicLightDirectionScale = 0.5f;
f32 gReactionReserveMaximum = 1.0f;

static CDamageInfo g_last_applied_damage;
static int g_apply_damage_calls;

void Playerai_ApplyDamagePacket(Shared_ReactionActor *actor, void *damageState, Shared_ReactionInteraction *packet) {
    (void)actor;
    (void)damageState;
    memcpy(&g_last_applied_damage, packet, sizeof(g_last_applied_damage));
    ++g_apply_damage_calls;
}

static const void *guest_table[16];
static unsigned guest_table_count;

void *n64c_guest_pointer(u32 word) {
    unsigned idx;
    if (word < 0x80010000u || (word & 3u)) return 0;
    idx = (word - 0x80010000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : 0;
}

u32 n64c_guest_word(const void *host) {
    unsigned i;
    if (!host) return 0u;
    for (i = 0; i < guest_table_count; ++i) {
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    }
    assert(guest_table_count < sizeof(guest_table) / sizeof(guest_table[0]));
    guest_table[guest_table_count] = host;
    return 0x80010000u + (guest_table_count++ << 2);
}

void Graphu64_NormalizeVec3(CVector3 *v) {
    f32 len = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    if (len > 0.0f) {
        v->x /= len;
        v->y /= len;
        v->z /= len;
    }
}

void Graphu64_ScaleVector(void *outp, void *inp, f32 scale) {
    CVector3 *out = (CVector3 *)outp;
    CVector3 *in = (CVector3 *)inp;
    out->x = in->x * scale;
    out->y = in->y * scale;
    out->z = in->z * scale;
}

void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}

int main(void) {
    static WorldPlayerHeadView world;
    static PlayerPositionListNode p1, p2;
    CVector3 query = { 100.0f, 50.0f, 200.0f };
    void *found;

    memset(&world, 0, sizeof(world));
    memset(&p1, 0, sizeof(p1));
    memset(&p2, 0, sizeof(p2));

    p1.positionX = 500.0f;
    p1.positionY = 500.0f;
    p1.positionZ = 500.0f;
    GUEST_SET(p1.next, &p2);

    p2.positionX = 105.0f;
    p2.positionY = 50.0f;
    p2.positionZ = 200.0f;
    GUEST_SET_WORD(p2.next, 0);

    GUEST_SET(world.players, &p1);

    found = Playerai_FindNearestPlayer(&world, query);
    assert(found == &p2 && "Playerai_FindNearestPlayer must find the nearest player using CVector3 in XMM");

    /* Distinct controller identities share the same low word. Neither is dereferenced. */
    {
        Round round = {0};
        Shared_ActorView actor = {0};
        void *controller = (void *)0x100001000ULL;
        void *other = (void *)0x200001000ULL;
        GUEST_SET(round.players, &actor);
        GUEST_SET(actor.controller, controller);
        assert(Playerai_FindPlayerByController((char *)&round, controller) == &actor);
        assert(Playerai_FindPlayerByController((char *)&round, other) == NULL);
    }

    /* Test Gdynlight_AccumulateLightDirections */
    {
        static N64cGuestPtr light_head;
        static RangeNode light;
        static u16 radius = 100;
        CVector3 pos = { 10.0f, 0.0f, 0.0f };
        CVector3 dir = { 0.0f, 0.0f, 0.0f };
        f32 intensity = 1.0f;

        memset(&light, 0, sizeof(light));
        light.active = 1;
        light.x = 30;
        light.y = 0;
        light.z = 0;
        GUEST_SET(light.radius, &radius);
        GUEST_SET_WORD(light.next, 0);
        GUEST_SET(light_head, &light);

        Gdynlight_AccumulateLightDirections(&light_head, pos, &dir, &intensity);
        assert(dir.x > 0.39f && dir.x < 0.41f && "light direction must accumulate along +x");
        assert(intensity > 0.59f && intensity < 0.61f && "remaining intensity must drop by 0.4");
    }

    /* Test Barrel_FillDamagePacket and Playerai_AddReactionReserve */
    {
        static int dummy_source;
        static int dummy_shield;
        CDamageInfo pkt;
        Shared_ReactionPlayer actor;

        memset(&pkt, 0, sizeof(pkt));
        Barrel_FillDamagePacket(&pkt, &dummy_source, 0x1234, 25.599998f, 128, &dummy_shield);
        assert(GUEST_GET(pkt.target, void *) == &dummy_source && "Barrel_FillDamagePacket must store guest pointer for source");
        assert(pkt.m_Hits == 0x1234);
        assert(fabsf(pkt.m_Radius - 25.599998f) < 1e-4f && "Barrel_FillDamagePacket must receive f32 radius in XMM");
        assert(pkt.flags == 128);
        assert(GUEST_GET(pkt.m_pNode, void *) == &dummy_shield && "Barrel_FillDamagePacket must store guest pointer for shield");

        memset(&actor, 0, sizeof(actor));
        memset(&g_last_applied_damage, 0, sizeof(g_last_applied_damage));
        g_apply_damage_calls = 0;
        actor.reserve = 0.9f;
        Playerai_AddReactionReserve(&actor, 0.25f, &dummy_source);
        assert(g_apply_damage_calls == 1);
        assert(GUEST_GET(g_last_applied_damage.target, void *) == &dummy_source && "Playerai_AddReactionReserve must preserve 64 bit source pointer");
        assert(fabsf(g_last_applied_damage.m_Radius - 25.599998f) < 1e-4f);
    }

    puts("vector param abi guest64: ok");
    return 0;
}
