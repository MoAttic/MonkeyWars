#include <math.h>
#include "include_asm.h"
#include <stddef.h>
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLD.H"
#include "COMMON/S1.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "RENDER/POOLRECAT28V1.H"
#include "TYPES.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "RENDER/RUMBLE.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "RENDER/CONTROL_CYCLEACTORSNAPSHOTMODE.H"
#include "SYSTEM/LIST.H"
#include "ENGINE/SCENE_DRAWTRANSITIONCOLOROVERLAY.H"

static inline f32 distanceToNode(RumbleEffectNode *node, CVector3 from) {
    f32 x = from.x - node->position.x;
    f32 y = from.y - node->position.y;
    f32 z = from.z - node->position.z;
    return sqrtf(x * x + y * y + z * z);
}
/* Sums the strength of every source in the pool at the given position (inverse-distance falloff scaled by each
 * source's two curves), clamped to 0..1; the pool is read with interrupts disabled. */
f32 Rumble_GetSpatialEffectLevel(RumbleNodePoolView *pool, CVector3 position) {
    f32 value;
    RumbleEffectNode *node;
    f32 distance, amount, first, second, limit;
    __builtin_memcpy(&value, &pool->baseLevel, sizeof(value));
    if (g_gameSettings.counters.transitionActive == 1 || Cinema_IsSequenceInWindow() != 0) {
        value = 0.0f;
    } else {
        node = ((RumbleEffectNode *)(pool->active.head));
        while (node != 0) {
            distance = distanceToNode(node, position);
            if (distance == 0.0f || node->value0 == 0.0f) {
                amount = 1.0f;
            } else if (distance < node->value0) {
                amount = 1.0f - distance / node->value0;
            } else {
                amount = 0.0f;
            }
            amount *= node->value1;
            first = Control_SampleEffectCurve(&node->amplitudeHandle);
            second = Control_SampleEffectCurve(&node->lifetimeHandle);
            value += amount * first * second;
            node = ((RumbleEffectNode *)(node->next));
        }
    }
    limit = 1.0f;
    if (!(limit < value) && value < 0.0f) {
        return 0.0f;
    }
    return limit < value ? limit : value;
}
#include "TYPES.H"
#include "RENDER/CONTROL_CYCLEACTORSNAPSHOTMODE.H"
#include "ENGINE/SCENE_DRAWTRANSITIONCOLOROVERLAY.H"

/* With interrupts masked, takes the first node of a pool's free list, moves it onto the pool's active list and initialises it with its key, position, two values and owner slot (storing the node there), then binds the two handles named by the key's identifiers, returning the node or null. */

static inline void bind(RumbleEffectNode *node, s32 offset, s32 id) {

    Control_InitializeCurvePlayer((char *)node + offset, ((unsigned int)(Scene_GetEffectCurveRecord(&g_world, id))));
#line 72
}

static inline void init(RumbleEffectNode *node, Clip *key, CVector3 position, f32 value0, f32 value1, RumbleEffectNode **owner) {
    ((node->key) = (key));
#line 76
    node->position = position;
    node->value0 = value0;
    node->value1 = value1;
    ((node->owner) = (owner));
    if (owner != 0) {
        ((*(void **)owner) = (node));
    }
    bind(node, (s32)offsetof(RumbleEffectNode, amplitudeHandle), key->mode);
    bind(node, (s32)offsetof(RumbleEffectNode, lifetimeHandle), key->frames);
}

static inline IntrusiveList *active_list(RumbleNodePoolView *pool) {
    return &pool->active;
}

void Rumble_InitEffectNode(RumbleEffectNode *effectNode, Clip *effectClip, CVector3 effectPosition,
                   f32 valueStart, f32 valueEnd, void **ownerSlot) {

    ((effectNode->key) = (effectClip));
#line 95
    effectNode->position = effectPosition;
    effectNode->value0 = valueStart;
    effectNode->value1 = valueEnd;
    ((effectNode->owner) = (ownerSlot));
    if (ownerSlot != 0) {
        ((*(void **)ownerSlot) = (effectNode));
    }
    Control_InitializeCurvePlayer(&effectNode->amplitudeHandle,
                  ((unsigned int)(Scene_GetEffectCurveRecord(&g_world, effectClip->mode))));
    Control_InitializeCurvePlayer(&effectNode->lifetimeHandle,
                  ((unsigned int)(Scene_GetEffectCurveRecord(&g_world, effectClip->frames))));
#line 106
}

/** Clear the target word when the pointer field is populated. */
void Rumble_ClearEffectOwnerSlot(char *object) {
    struct RumbleEffectNode *node = (void *)object;
    void **target = ((void **)(node->owner));
    if (target != 0) {
        ((*target) = (void *)(0));
    }
}

/** Store the supplied word at object offset 0x38. */
void Rumble_SetEffectOwnerSlot(void *effectNode, int ownerSlotAddress) {
    LevelActor *record = effectNode;
    record->motionState = ownerSlotAddress;
}

s32 Rumble_TestEffectHandleCompletion(RumbleEffectNode *effectNode) {
    s32 result;

    result = 0;
    if (Control_AdvanceEffectCurve(&effectNode->amplitudeHandle) != 0) {
        result = 1;
    } else if (Control_AdvanceEffectCurve(&effectNode->lifetimeHandle) != 0) {
        result = 1;
    }
    return result;
}

f32 Rumble_EvaluateSpatialEffectNode(f32 *effectNode, u32 positionXBits, u32 positionYBits, u32 positionZBits) {
    f32 magnitude;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 limit;
    f32 factor;
    f32 first;

    dx = *(f32 *)&positionXBits - effectNode[3];
    dy = *(f32 *)&positionYBits - effectNode[4];
    dz = *(f32 *)&positionZBits - effectNode[5];
    magnitude = sqrtf((dx * dx) + (dy * dy) + (dz * dz));
    if ((magnitude == 0.0f) || ((limit = effectNode[6]) == 0.0f)) {
        factor = g_spatialEffectCenterGain;
    } else {
        factor = 0.0f;
        if (magnitude < limit) {
            factor = g_spatialEffectFalloffUnitGain - (magnitude / limit);
        }
    }
    factor *= effectNode[7];
    first = Control_SampleEffectCurve(&effectNode[8]);
    return factor * first * Control_SampleEffectCurve(&effectNode[11]);
}

void Rumble_InitPoolNodes(void *effectPool, void *nodeStorage, s32 nodeCount) {

    s32 i;
    RumbleEffectNode *p;

    p = nodeStorage;
    List_InitializeIntrusive(effectPool, (s32)offsetof(RumbleEffectNode, previous), (s32)offsetof(RumbleEffectNode, next));
    List_InitializeIntrusive(&((RumbleNodePoolView *)effectPool)->active, (s32)offsetof(RumbleEffectNode, previous), (s32)offsetof(RumbleEffectNode, next));
    i = 0;
    if (nodeCount > 0) {
        do {
            List_AppendIntrusive(effectPool, p);
            i += 1;
            p++;
        } while (i < nodeCount);
    }
    ((RumbleNodePoolView *)effectPool)->baseLevel = 0;
}

RumbleEffectNode *Rumble_AllocatePoolNode(RumbleNodePoolView *pool, Clip *key, CVector3 position, f32 value0, f32 value1, RumbleEffectNode **owner) {

    RumbleEffectNode *node;

    node = ((RumbleEffectNode *)(pool->free.head));
#line 190
    if (node != 0) {
        List_RemoveIntrusive(&pool->free, node);
        List_AppendIntrusive(&pool->active, node);
        init(node, key, position, value0, value1, owner);
    }
    return node;
}

void Rumble_RecycleFinishedEffectNodes(void *pool) {

    RumbleEffectNode *node;
    RumbleEffectNode *next;
    s32 flag;
    RumbleEffectNode **inner;

    for (node = ((RumbleEffectNode *)((*active_list(pool)).head)); node != 0; node = next) {
#line 209
        next = ((RumbleEffectNode *)(node->next));
#line 210
        flag = 0;
        if (Control_AdvanceEffectCurve(&node->amplitudeHandle) != 0 || Control_AdvanceEffectCurve(&node->lifetimeHandle) != 0) {
            flag = 1;
        }
        if (flag == 0) {
            continue;
        }
        {
            void **inner64 = ((void **)(node->owner));
            if (inner64 != 0) {
                ((*inner64) = (void *)(0));
            }
        }
        List_RemoveIntrusive(&(*active_list(pool)), node);
        List_AppendIntrusive(pool, node);
    }
}

void Rumble_FreeAllPoolNodes(void *effectPool) {

    void *node;
    void *next;

    node = ((void *)(((RumbleNodePoolView *)effectPool)->active.head));
#line 235
    if (node != 0) {
        do {
            next = ((void *)(((RumbleEffectNode *)node)->next));
#line 238
            List_RemoveIntrusive(&((RumbleNodePoolView *)effectPool)->active, node);
            List_AppendIntrusive(effectPool, node);
            node = next;
        } while (node != 0);
    }
    ((RumbleNodePoolView *)effectPool)->baseLevel = 0;
}


/* ROM-grounded data: src/g_rumble_EvaluateSpatialEffectNodeConstantWords_Rumble.c */
const float g_rumble_EvaluateSpatialEffectNodeConstantWords[2] = {
    1.0f, 1.0f,
};

#if defined(VERSION_US)
unsigned int k_RumbleEncodedWords[3] = {
    0x000B0000, 0x00000012, 0x43414D45,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_RumbleEncodedWordsBlock2[3] = {
    0x3F000000, 0x3B088889, 0x4F000000,
};
#endif

#if defined(VERSION_EU)
unsigned int k_RumbleEncodedWordsBlock1[3] = {
    0xAC450000, 0x01201821, 0x28620002,
};
#endif

#if defined(VERSION_DE)
char s_RumbleNeConstrucText[12] =
    "ne__Construc";
#endif
