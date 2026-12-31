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
#include "../CAMERA_MESSAGE_LINES.H"

/* Posts a text as on-screen messages for a target: the target's messages still in the pool's list at 0xE40
 * are unlinked and returned to the owner's list at 0xF24, then the text (or g_screenMessageSubstitutionReplacement when given g_screenMessageSubstitutionSource)
 * is split at newlines and for each non-empty line the oldest message node of the owner's list is recycled
 * and set up as a kind 2 message for the target, centred horizontally 80 pixels above the bottom of the
 * screen and scaled by the given size. Returns the last message node. */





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
    const CameraMessageStyle style = {.kind = 2, .size = size, .target = target};
    return camera_post_lines(owner, pool, text, &style);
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
    return camera_recycle_message(screenMessageOwner, screenMessagePool);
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

