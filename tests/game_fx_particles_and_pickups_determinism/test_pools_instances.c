/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scene effect, dynamic light and effect slot pools through alloc and release cycles from
 * poisoned memory, the animation bit reader, and the scale, fade and model variant transitions of
 * simple instances. */
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/WORLD.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "determinism.h"

extern void Ovlgame_InitializeSceneEffectPool(struct CAnimPool *pool);
extern void *Animpool_AcquireSceneEffect(struct CAnimPool *pool, s32 *referenceCount);
extern void AnimPool_ReleasePooledEffect(struct CAnimPool *pool, SceneActor *effect);
extern void Animpool_UpdateSceneEffects(struct CAnimPool *pool, void *world);
extern void Ovlgame_InitializeDynamicLightPool(struct CGameDynamicLight_t *lights);
extern void *Gdynlight_AllocateLightNode(void *lists, void *description);
extern void Gdynlight_ReleaseLight(IntrusiveList *lists, struct CDLight_t *light);
extern void Effect_InitEffectPool(EffectSlotPool *pool);
extern void AnimPool_InitializeBitReader(BitReader *reader, void *data);
extern s32 AnimPool_ReadSignedBits(BitReader *reader, s32 bitCount);
extern s32 CBitReader_ReadBits(BitReader *reader, s32 bitCount);
extern void Simpinst_UpdateScaleTransition(StaticObject *object);
extern void Simpinst_UpdateModelAndScale(void *object);
extern void Simpinst_BuildObjectTransform(void *object);
extern s32 g_lightingBufferIndex;

enum { ROUNDS = 40, TICKS = 64 };

static void scene_effects(const DetRun *run, Digest *digest) {
    static struct CAnimPool pool;
    static s32 references;

    memset(&pool, run->poison, sizeof pool);
    memset(&g_cameraVolumeBounds, 0, sizeof g_cameraVolumeBounds);
    references = 0;
    Ovlgame_InitializeSceneEffectPool(&pool);
    for (int round = 0; round < ROUNDS; ++round) {
        g_world.visibilityEnabled = (round / 8) % 2;
        const int wanted = (int)((run->width + (unsigned)round) % 9u) + 1;
        for (int i = 0; i < wanted; ++i) {
            SceneActor *effect = Animpool_AcquireSceneEffect(&pool, i % 2 != 0 ? &references : 0);
            Det_Int(digest, effect == 0 ? -1 : effect - pool.DynAnims);
            if (effect != 0) {
                effect->actor.flags = 0x200;
                effect->actor.behavior.health = 1;
                memset(&effect->actor.bounds, 0, sizeof effect->actor.bounds);
            }
        }
        if (round % 5 == 4) {
            /* Nothing overlaps an empty view box, so the update returns every effect. */
            Animpool_UpdateSceneEffects(&pool, &g_world);
        } else if (pool.UsedList.count > 0 && (round % 2 == 0 || pool.UsedList.count > 24)) {
            AnimPool_ReleasePooledEffect(&pool, pool.UsedList.head);
        }
        for (const SceneActor *effect = pool.UsedList.head; effect != 0; effect = effect->next) {
            Det_Int(digest, effect - pool.DynAnims);
        }
        for (const SceneActor *effect = pool.FreeList.head; effect != 0; effect = effect->next) {
            Det_Int(digest, effect - pool.DynAnims);
        }
        Det_Int(digest, references);
    }
    g_world.visibilityEnabled = 0;
}

static void lights(const DetRun *run, Digest *digest) {
    static struct CGameDynamicLight_t pool;
    static int descriptions[3];

    memset(&pool, run->poison, sizeof pool);
    Ovlgame_InitializeDynamicLightPool(&pool);
    for (int round = 0; round < ROUNDS; ++round) {
        struct CDLight_t *light = Gdynlight_AllocateLightNode(&pool, &descriptions[round % 3]);
        Det_Int(digest, light == 0 ? -1 : light - pool.m_DLights);
        if (light != 0) {
            light->m_bEnabled = 1;
            light->m_ColorFade = (f32)round * Det_Step(run);
        }
        if ((unsigned)round % (run->height % 4u + 2u) == 0 && pool.m_ActiveList.count > 0) {
            Gdynlight_ReleaseLight(&pool.m_ActiveList, pool.m_ActiveList.head);
        }
    }
    for (int i = 0; i < 8; ++i) {
        DET_ADD(digest, pool.m_DLights[i].m_ColorFade);
        DET_ADD(digest, pool.m_DLights[i].m_bEnabled);
        Det_Int(digest, pool.m_DLights[i].m_pROMLight == 0
                            ? -1
                            : (const int *)pool.m_DLights[i].m_pROMLight - descriptions);
    }
    Det_Int(digest, pool.m_ActiveList.count);
    Det_Int(digest, pool.m_FreeList.count);
}

static void effect_slots(const DetRun *run, Digest *digest) {
    static EffectSlotPool pool;

    memset(&pool, run->poison, sizeof pool);
    Effect_InitEffectPool(&pool);
    for (const struct EffectSlot *slot = (const void *)pool.free; slot != 0; slot = slot->next) {
        const struct EffectSlot *previous = slot->prev;
        Det_Int(digest, slot - pool.slots);
        Det_Int(digest, previous == 0 ? -1 : previous - pool.slots);
        DET_ADD(digest, slot->active);
        DET_ADD(digest, slot->state);
    }
    Det_Int(digest, pool.head == 0 && pool.tail == 0);
    Det_Int(digest, run->width);
}

static void bit_reader(const DetRun *run, Digest *digest) {
    unsigned char data[1024];
    BitReader reader;

    for (size_t i = 0; i < sizeof data; ++i) {
        data[i] = (unsigned char)(i * run->width + run->height + (i / 8u));
    }
    memset(&reader, run->poison, sizeof reader);
    AnimPool_InitializeBitReader(&reader, data);
    for (int width = 1; width < 32; ++width) {
        Det_Int(digest, AnimPool_ReadSignedBits(&reader, width));
        Det_Int(digest, CBitReader_ReadBits(&reader, width));
        DET_ADD(digest, reader.bitPos);
    }
}

static void instances(const DetRun *run, Digest *digest) {
    static StaticObject object;
    static struct PropGeometry geometry;
    static u16 modelIds[16];
    static const u16 variants[] = {1704, 1705, 1706, 1707};

    memset(modelIds, 0, sizeof modelIds);
    memcpy(&modelIds[4], variants, sizeof variants);
    g_world.modelIds = modelIds;
    g_world.elapsed = 0.0f;
    g_gameSession.clockPaused = 0;
    g_frameElapsedTime = Det_Step(run);
    g_lightingBufferIndex = 0;
    for (int kind = 8; kind <= 12; kind += 2) {
        for (int variant = 0; variant < 4; ++variant) {
            memset(&object, run->poison, sizeof object);
            memset(&geometry, 0, sizeof geometry);
            geometry.kind = kind;
            geometry.variant = 3;
            geometry.material = (u8)variant;
            geometry.speed = (f32)run->width / 419.0f;
            object.type = &geometry;
            object.id = (u16)variant;
            object.room = 0;
            object.flags = 0x10;
            object.scaleTime = 0.0f;
            object.scale = 1.0f;
            object.frameDelta = 0.0f;
            object.angle = (f32)run->height;
            object.height = 2.0f;
            object.position = (CVector3){(f32)run->width, (f32)run->height, -(f32)run->width};
            g_gameSettings.flags = variant % 2 != 0 ? 0x800 : 0x1000;
            for (int tick = 0; tick < TICKS; ++tick) {
                if (variant >= 2) {
                    Simpinst_UpdateScaleTransition(&object);
                }
                Simpinst_UpdateModelAndScale(&object);
                Simpinst_BuildObjectTransform(&object);
                DET_ADD(digest, object.model);
                DET_ADD(digest, object.material);
                DET_ADD(digest, object.flags);
                DET_ADD(digest, object.scale);
                DET_ADD(digest, object.scaleTime);
                DET_ADD(digest, object.scene);
                if (kind == 12) {
                    DET_ADD(digest, object.frameDelta);
                }
                DET_ADD(digest, object.position);
                DET_ADD(digest, object.matrices[0]);
            }
        }
    }
    g_gameSettings.flags = 0;
}

int main(void) {
    Det_Check("scene effect pool", scene_effects);
    Det_Check("dynamic light pool", lights);
    Det_Check("effect slot pool", effect_slots);
    Det_Check("animation bit reader", bit_reader);
    Det_Check("simple instances", instances);
    puts("determinism pools_instances: ok");
    return 0;
}
