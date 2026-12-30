#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCREEN_SUBSTITUTION.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAME_SYSTEM_CALLS.H"
#include "CAMERA/GSKY/SKY_POSTSCALEDSCREENMESSAGE.H"
extern void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b);

/* Spawns an emitter record: takes the head of the free list at 0x11D8 into the active list at 0x11EC (or reuses the record at 0x11F0 when none is free) and fills its position, scale, shared value and three rates converted by k_cameraFadeResetValue. */



extern f32 k_cameraFadeResetValue[2];


/* The three axis rates share one mode. */
static inline void set_emitter(CShake *node, const CVector3 *rates, f32 scale, s32 mode, CVector3 pos)
{
    node->m_vPos = pos;
    node->m_Radius = scale;
    node->x.mode = mode;
    node->x.value = rates->x;
    node->y.mode = mode;
    node->y.value = rates->y;
    node->z.mode = mode;
    node->z.value = rates->z;
}

extern s32 Graphu64_LimitVectorLength(f32 *vectorComponents, f32 maximumLength);

#include <math.h>

/* Posts a text as on-screen messages, one per line: the text (or g_screenMessageSubstitutionReplacement when given g_screenMessageSubstitutionSource) is split
 * at newlines and for each non-empty line the oldest message node of the owner's list at 0xF24 is recycled
 * (cleared through Gsky_ClearScreenMessage, unlinked, and pushed onto the free list at 0xE40 of the pool) and set up
 * as a kind 2 message centred horizontally 80 pixels above the bottom of the screen, scaled by the given
 * size. Returns the last message node. */





extern ScreenMessageSubstitutionSource g_screenMessageSubstitutionSource;

extern s32 g_hudReferenceViewportWidth;


static inline CCameraText *recycle(void *owner, void *pool) {
    CCameraText *oldest;

    oldest = ((CCameraText *)(((struct ScreenMessageOwner *)owner)->activeMessages.head));
#line 60
    if (oldest != 0) {
        Gsky_ClearScreenMessage(oldest);
        List_RemoveIntrusive(&((struct ScreenMessageOwner *)owner)->activeMessages, oldest);
        List_AppendIntrusive(&((GameplayCamera *)pool)->objects, oldest);
    }
    return oldest;
}

static inline CCameraText *post_lines(void *owner, void *pool, u8 *text, s32 kind, f32 size, intptr_t target) {
    CCameraText *message;
    s32 height;
    u8 *line;
    u8 *p;

    message = 0;
    if (pool == 0) {
        return message;
    }
    if (ScreenMessage_UsesSubstitution(text, &g_screenMessageSubstitutionSource)) {
        text = ((u8 *)(g_screenMessageSubstitutionReplacement));
#line 80
    }
    line = text;
    /* Every newline ends a line, so a blank or leading line never joins the text that follows it. */
    for (p = text;; p++) {
        if (*p != '\n' && *p != 0) {
            continue;
        }
        if (line != p) {
            message = recycle(owner, pool);
            if (message != 0) {
                s32 half = g_hudReferenceViewportWidth / 2;
                message->kind = kind;
                ((message->text) = (line));
#line 92
                message->m_nAlpha = 0;
                message->alpha = 1.0f;
                message->target = target;
                message->pad20 = 0;
                message->m_ModeTime = 0;
                message->pad2C = 0;
                message->m_XScale = 1.0f;
                message->m_YScale = 1.0f;
                height = g_hudReferenceViewportHeight;
                message->x = (f32)half;
                message->y = (f32)(height - 80);
                message->m_DisplayTime = size * 15.0f;
            }
        }
        if (*p == 0) {
            break;
        }
        line = p + 1;
    }
    return message;
}

void Gsky_StartEmitter(char *obj, f32 a, f32 b, f32 c, f32 scale, s32 value, CVector3 pos)
{
    struct ScreenMessageOwner *state = (void *)obj;
    CShake *node = ((CShake *)(state->entryList.head));
    f32 k;

    if (node != 0) {
        List_RemoveIntrusive(&state->entryList, node);
        List_PrependIntrusive(&state->spareList, node);
    } else {
        node = ((CShake *)(state->spareList.tail));
    }
    if (node == 0) {
        return; /* a pool of no records has no emitter to reuse */
    }
    k =k_cameraFadeResetValue[1];
    const CVector3 rates = {.x = a * k, .y = b * k, .z = c * k};
    set_emitter(node, &rates, scale, value, pos);
}

void *Gsky_FindNearestCamera(struct ScreenMessageOwner *owner, CVector3 *zero) {
    CVector3 position;
    GameplayCamera *node;
    void *bestNode;
    f32 bestDist;
    f32 distSq;

    Graphu64_LimitVectorLength(&zero->x, 20000.0f);
    if (owner->state != 0) {
        return &owner->rendering;
    }
    node = ((GameplayCamera *)(owner->active.head));
    bestDist = k_screenMessageInitialNearestDistance;
    bestNode = 0;
    if (node != 0) {
        do {
            Graphu64_SubtractVectors(&position, zero, &node->position);
            distSq = (position.x * position.x) +
                     (position.y * position.y) +
                     (position.z * position.z);
            if (distSq < bestDist) {
                bestNode = node;
                bestDist = distSq;
            }
            node = ((GameplayCamera *)(node->next));
        } while (node != 0);
    }
    if (bestNode == 0) {
        return &owner->rendering;
    }
    return bestNode;
}

f32 Gsky_GetMeanViewDistance(struct ScreenMessageOwner *viewOwner, void *targetPosition) {
    CVector3 position;
    f32 sum;
    GameplayCamera *node;
    f64 divisor;
    s32 count;

    if (viewOwner->active.count == 0) {
        return 0.0f;
    }
    node = ((GameplayCamera *)(viewOwner->active.head));
    sum = 0.0f;
    if (node != 0) {
        do {
            Graphu64_SubtractVectors(&position, &((GameplayCamera *)node)->position, targetPosition);
            sum += sqrtf(
                (position.x * position.x) +
                (position.y * position.y) +
                (position.z * position.z));
            node = ((GameplayCamera *)(node->next));
        } while (node != 0);
    }
    count = viewOwner->active.count;
    divisor = (f64)count;
    if (count < 0) {
        divisor += k_screenMessageScaleDivisorStep;
    }
    return sum / (f32)divisor;
}

void *Gsky_PostFlaggedScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *pool, u8 *text) {
    struct CCameraText_t *message = Camera_PostScreenMessage(owner, pool, text);
    if (message != 0) {
        message->pad20 = 1;
    }
    return message;
}

CCameraText *Gsky_PostScaledScreenMessage(void *owner, void *pool, u8 *text, f32 size) {
    return post_lines(owner, pool, text, 2, size, -1);
}
