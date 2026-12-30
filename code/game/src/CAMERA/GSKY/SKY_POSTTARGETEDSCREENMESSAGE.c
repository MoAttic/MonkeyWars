#include "COMMON/RUNTIME_GLOBALS.H"
#include <math.h>
#include "COMMON/SCREEN_SUBSTITUTION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/S1.H"
#include "TYPES.H"
#include "SYSTEM/LIST.H"
#include "SYSTEM/LIST.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "CAMERA/GSKY/SKY_POSTTARGETEDSCREENMESSAGE.H"

/* Posts a text as on-screen messages for a target: the target's messages still in the pool's list at 0xE40
 * are unlinked and returned to the owner's list at 0xF24, then the text (or g_screenMessageSubstitutionReplacement when given g_screenMessageSubstitutionSource)
 * is split at newlines and for each non-empty line the oldest message node of the owner's list is recycled
 * and set up as a kind 2 message for the target, centred horizontally 80 pixels above the bottom of the
 * screen and scaled by the given size. Returns the last message node. */





extern ScreenMessageSubstitutionSource g_screenMessageSubstitutionSource;

extern s32 g_hudReferenceViewportWidth;


static inline CCameraText *recycle(void *owner, void *pool) {
    CCameraText *oldest;

    oldest = ((CCameraText *)(((struct ScreenMessageOwner *)owner)->activeMessages.head));
#line 35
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
#line 55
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
                message->kind = kind;
                ((message->text) = (line));
#line 66
                message->m_nAlpha = 0;
                message->alpha = 1.0f;
                message->target = target;
                message->pad20 = 0;
                message->m_ModeTime = 0;
                message->pad2C = 0;
                message->m_XScale = 1.0f;
                message->m_YScale = 1.0f;
                height = g_hudReferenceViewportHeight;
                const s32 centre = g_hudReferenceViewportWidth / 2;
                message->x = (f32)centre;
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


extern void Pool_InitEntryPool(void *a);

extern u32 Weapon_UpdateShakeAxis(void *);

CCameraText *Gsky_PostTargetedScreenMessage(void *owner, void *pool, u8 *text, intptr_t target, f32 size) {
    CCameraText *pending;
    CCameraText *next;

    if (pool == 0) {
        return 0;
    }
    for (pending = ((CCameraText *)(((GameplayCamera *)pool)->objects.head)); pending != 0; pending = next) {
#line 100
        next = ((CCameraText *)(pending->next));
#line 101
        if (pending->target == target) {
            List_RemoveIntrusive(&((GameplayCamera *)pool)->objects, pending);
            List_PrependIntrusive(&((struct ScreenMessageOwner *)owner)->activeMessages, pending);
        }
    }
    pending = post_lines(owner, pool, text, 2, size, target);
    return pending;
}

void Gsky_ActivateMessagePool(struct ScreenMessageOwner *owner, GameplayCamera *pool) {
    NodeGskyActivateMessagePool *message;
    NodeGskyActivateMessagePool *nextMessage;
    void *freeList;

    if (pool != 0) {
        message = ((NodeGskyActivateMessagePool *)(pool->objects.tail));
#line 117
        freeList = &pool->objects;
        if (message != 0) {
            do {
                nextMessage = ((NodeGskyActivateMessagePool *)(message->next));
#line 121
                List_RemoveIntrusive(freeList, message);
                List_PrependIntrusive(&owner->activeMessages, message);
                message = nextMessage;
                freeList = &pool->objects;
            } while (message != 0);
        }
    }
}

void Gsky_ActivateAllMessagePools(struct ScreenMessageOwner *owner) {
    Gsky_ActivateMessagePool(owner, (GameplayCamera *)&owner->rendering);
    for (GameplayCamera *camera = owner->active.head; camera; camera = camera->next) {
        Gsky_ActivateMessagePool(owner, (GameplayCamera *)camera);
    }
}

/** Thin wrapper forwarding an offset argument to Pool_InitEntryPool_SkyPosttargetedscreenmessage. */
void Gsky_InitializeMessageEntryPool(void *viewAddress) {
    Pool_InitEntryPool((char *)&((GameplayCamera *)viewAddress)->sceneEffects);
}

void *Gsky_RecycleFirstScreenMessage(void *screenMessageOwner, GameplayCamera *screenMessagePool) {
    struct ScreenMessageOwner *owner = screenMessageOwner;
    GameplayCamera *pool = screenMessagePool;
    void *message;

    message = ((void *)(owner->activeMessages.head));
#line 179
    if (message != 0) {
        Gsky_ClearScreenMessage(message);
        List_RemoveIntrusive(&owner->activeMessages, message);
        List_AppendIntrusive(&pool->objects, message);
    }
    return message;
}

void Gsky_ClearScreenMessage(void *screenMessage) {
    struct CCameraText_t *message = screenMessage;
    message->kind = 0;
    message->target = 0;
}

/** Clear four consecutive object words beginning at offset 4. */
void Gsky_InitializeShakeChannel(void *channelStorage) {
    struct Channel *channel = channelStorage;
    channel->level = 0.0f;
    channel->state[0] = 0;
    channel->state[1] = 0;
    channel->state[2] = 0;
}

/** Stores the float argument scaled by k_screenMessageWaveLevelScale at 0x4 of the object and the int argument at 0x0. */




void Gsky_SetShakeChannel(struct Channel *channel, float inputLevel, int waveMode) {
    channel->level = inputLevel * (k_screenMessageWaveLevelScale);
    channel->mode = waveMode;
}

