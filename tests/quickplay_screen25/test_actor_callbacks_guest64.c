/* SPDX-License-Identifier: GPL-3.0-or-later */
/* DamageAI, Turret, and team-masked Gobjinst actors store host callback functions in guest pointer fields.
 * On 64-bit native builds those fields must go through n64c_callback_register (GUEST_SET_CB), never n64c_guest_word
 * (GUEST_SET), which stops with callback-unregistered on host code addresses. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJ.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/WORLD.H"
#include "AI/ENEMIES/TURRETAI.H"

extern void Gobjinst_InitializeActor(char *obj, s32 model, s32 kind, s32 unused, void *info, s32 effect, s32 owner,
                                     f32 heading, CVector3 pos, s32 flags, CVector3 extent, CVector3 offset);

/* Globals referenced by DAMAGEAI.c, TURRET_TRACKTARGET.c, and GOBJINST.c. */
char g_damageDispatchTable;
char g_damageUpdateRomEntry;
char g_deviceDrawRomEntry;
char g_damageHitRomEntry;

char g_turretDispatchTable[64];
f32 k_turretInitialRange = 100.0f;
f32 k_turretInitialSpeeds[2] = { 10.0f, 20.0f };
void Turret_AdvanceRomEntry(void) {}
void Turret_DecreaseHealthRomEntry(void) {}
void Turret_CalcOrientMtxRomEntry(void) {}
void Turret_SpecialEffectsRomEntry(void) {}

void g_Gobjinst_DrawTeamMaskedModelAddress(void) {}
Shared_World g_world;
N64cGuestPtr g_gamePlayerAndMenuState;
N64cGuestPtr g_actorTypeOperations[16];
char g_actorDefinitionTable;
s32 g_playerCount;
Shared_ParticleLighting g_defaultParticleLighting;

static struct {
    u8 def[64];
} test_def;

static int is_callback_symbol(const void *host)
{
    return host == (const void *)&g_damageUpdateRomEntry ||
           host == (const void *)&g_deviceDrawRomEntry ||
           host == (const void *)&g_damageHitRomEntry ||
           host == (const void *)(uintptr_t)Turret_AdvanceRomEntry ||
           host == (const void *)(uintptr_t)Turret_DecreaseHealthRomEntry ||
           host == (const void *)(uintptr_t)Turret_CalcOrientMtxRomEntry ||
           host == (const void *)(uintptr_t)Turret_SpecialEffectsRomEntry ||
           host == (const void *)(uintptr_t)g_Gobjinst_DrawTeamMaskedModelAddress;
}

static const void *guest_table[32];
static unsigned guest_table_count;

void *n64c_guest_pointer(unsigned int word)
{
    if (word < 0x80100000u || (word & 3u)) return NULL;
    unsigned idx = (word - 0x80100000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}

unsigned int n64c_guest_word(const void *host)
{
    /* Storing any callback symbol through GUEST_SET (n64c_guest_word) triggers callback-unregistered at runtime. */
    assert(!is_callback_symbol(host) && "callback symbol passed to n64c_guest_word instead of n64c_callback_register");
    if (!host) return 0u;
    for (unsigned i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80100000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return 0x80100000u + (guest_table_count++ << 2);
}

unsigned int n64c_callback_register(void (*fn)(void))
{
    if (fn == (void (*)(void))&g_damageUpdateRomEntry) return 0xCA000001u;
    if (fn == (void (*)(void))&g_deviceDrawRomEntry) return 0xCA000002u;
    if (fn == (void (*)(void))&g_damageHitRomEntry) return 0xCA000003u;
    if (fn == Turret_AdvanceRomEntry) return 0xCA000004u;
    if (fn == Turret_DecreaseHealthRomEntry) return 0xCA000005u;
    if (fn == Turret_CalcOrientMtxRomEntry) return 0xCA000006u;
    if (fn == Turret_SpecialEffectsRomEntry) return 0xCA000007u;
    if (fn == g_Gobjinst_DrawTeamMaskedModelAddress) return 0xCA000008u;
    assert(!"unexpected callback passed to n64c_callback_register");
    return 0u;
}

void (*n64c_callback_resolve(unsigned int token))(void)
{
    (void)token;
    return NULL;
}

/* Stubs for Gobjinst_InitializeActor collaborators. */
s32 Scene_FindModelIdIndex(void *world, s32 kind) { (void)world; (void)kind; return 1; }
void GameObject_ResetActorMotion(char *obj) { (void)obj; }
CQuatern Insthdr_BuildActorGroundRotation(char *obj) { CQuatern q = {0, 0, 0, 1}; (void)obj; return q; }
void Gastate_ResetAnimationReference(char *ref) { (void)ref; }
void Gobjinst_QueueAnimation(char *obj, s32 anim) { (void)obj; (void)anim; }
void Graphu64_IdentityMatrix(char *mtx) { (void)mtx; }
void Actor_InitSpawnedActor(char *obj, char *flags, void *ops) { (void)obj; (void)flags; (void)ops; }
void Playerai_InitializeRouteCursor(void *cursor, s32 effect, CVector3 *pos) { (void)cursor; (void)effect; (void)pos; }
void Gobjinst_LoadModel(char *obj, s32 dir, s32 bank, s32 lean) { (void)obj; (void)dir; (void)bank; (void)lean; }
s32 Statinst_AdvanceResourceKey(void) { return 1; }

int main(void)
{
    /* 1. DamageAI_InitializeDispatch registers update, draw, and hit as callbacks. */
    LevelActor damage_src;
    SpawnDispatchOwner damage_dst;
    memset(&damage_src, 0, sizeof damage_src);
    memset(&damage_dst, 0, sizeof damage_dst);
    damage_src.renderPass = 7;
    DamageAI_InitializeDispatch(&damage_src, &damage_dst);
    assert(damage_dst.callbacks.gword != 0u);
    assert(damage_dst.update.gword == 0xCA000001u);
    assert(damage_dst.draw.gword == 0xCA000002u);
    assert(damage_dst.hit.gword == 0xCA000003u);

    /* 2. Turret_Construct registers all 4 callbacks (normal and id == 1036 paths). */
    struct ItemMenuSelectionView turret_owner;
    struct TurretSetupState turret_rec;
    memset(&turret_owner, 0, sizeof turret_owner);
    memset(&turret_rec, 0, sizeof turret_rec);
    turret_owner.id = 1036;
    Turret_Construct(&turret_owner, &turret_rec);
    assert(turret_rec.table.gword != 0u);
    assert(turret_rec.first.gword == 0xCA000004u);
    assert(turret_rec.second.gword == 0xCA000005u);
    assert(turret_rec.third.gword == 0xCA000006u);
    assert(turret_rec.fourth.gword == 0xCA000007u);

    /* 3. Gobjinst_InitializeActor registers g_Gobjinst_DrawTeamMaskedModelAddress when flags & 8. */
    LevelActor actor;
    CVector3 zero = { 0.0f, 0.0f, 0.0f };
    memset(&actor, 0, sizeof actor);
    memset(&test_def, 0, sizeof test_def);
    Gobjinst_InitializeActor((char *)&actor, 1, 0, 0, &test_def, -1, 0, 0.0f, zero, 8, zero, zero);
    assert(actor.update.gword == 0xCA000008u);

    puts("test_actor_callbacks_guest64: ok");
    return 0;
}
