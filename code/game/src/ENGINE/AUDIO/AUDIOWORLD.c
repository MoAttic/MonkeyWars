#include "COMMON/HOST_LIBC.H"
#include "COMMON/LISTNODE.H"
#include "AUDIO/LIST_AND_CHANNEL_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "TEXTURE/SOUND_UPDATEAUDIOCONTEXT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "ENGINE/AUDIO/AUDIOWORLD.H"
#include "VOICE/VOICE.H"


/* Starts a sound instance from a description: when the scene's free node list is not empty it takes the
 * first node under the audio lock (Sound_AcquireContextLock/Sound_ReleaseContextLock), unlinks it, gives it the next handle, the
 * volume, sample, priority, pan and pitch fields decoded from the description, full gain, the scene frame
 * and the position, prepares its channel through Audio_SetVoiceTrackId and Audio_InitializeVoiceParameters and inserts it into the
 * active list ahead of the first lower-priority node; returns the handle or -1 when no node is free. */











extern void Audio_InitializeVoiceParameters(void *, void *, s32);


extern int SoundInfo_GetPriority(void *);


extern unsigned int SoundInfo_GetPan(void *);

extern unsigned short SoundInfo_GetFlags(void *);


/* Services the pending glyph requests of a text cache: each request still counting down its delay is ticked and, when it reaches zero, stamped with the current frame and the next sequence number; a request older than sixteen frames is moved to the done list, otherwise it reserves a cell for its glyph and a texture for its bitmap, stopping when none is free, copies itself into the cell, uploads the cell through Sound_UpdateSoundSlot and moves to the done list. The slot address is written as the doubled slot plus the table address because the cartridge adds the scaled index first; array indexing puts the table first (1 word). */


















extern s16 alSndpAllocate(char *, void *);



extern void Sound_UpdateSoundSlot(SoundContext *, s32, s32, char *);

static inline void append(ListHead *head, EntryAudioWorldDispatchPendingSounds *entry) {
    entry->prev = head->prev;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(entry->next, (EntryAudioWorldDispatchPendingSounds *)head);
#else
#line 67
    entry->next = (EntryAudioWorldDispatchPendingSounds *)head;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(head->prev, struct ListNode *)->next, entry);
#else
#line 68
    head->prev->next = entry;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(head->prev, entry);
#else
#line 69
    head->prev = entry;
#endif
#line 70
}

s32 AudioWorld_QueuePrioritizedSound(AudioPriorityQueueManagerView *manager, void *desc, Vec3Words *position, s32 volume, s32 extra) {
    AudioQueuedSoundNode *node;
    AudioQueuedSoundNode *first;
    AudioQueuedSoundNode *at;
    s32 *scene;
    s32 priority;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(manager->free.next, AudioQueuedSoundNode *)!= (AudioQueuedSoundNode *)&manager->free) {
#else
#line 79
    if (manager->free.next != (AudioQueuedSoundNode *)&manager->free) {
#endif
#line 80
#if __SIZEOF_POINTER__ > 4
        Sound_AcquireContextLock(GUEST_GET(manager->scene, s32 *));
#else
#line 80
        Sound_AcquireContextLock(manager->scene);
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
        first = GUEST_GET(manager->free.next, AudioQueuedSoundNode *);
#else
#line 81
        first = manager->free.next;
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(first->prev, struct ListNode *)->next = first->next;
#else
#line 82
        first->prev->next = first->next;
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(first->next, struct ListNode *)->prev = first->prev;
#else
#line 83
        first->next->prev = first->prev;
#endif
#line 84
#if __SIZEOF_POINTER__ > 4
        scene = GUEST_GET(manager->scene, s32 *);
#else
#line 84
        scene = manager->scene;
#endif
#line 85
        node = first;
        node->handle = ((GameAudioContext *)scene)->soundCounter;
        ((GameAudioContext *)scene)->soundCounter = node->handle + 1;
        node->volume = volume;
        node->voice = -1;
        node->volume16 = volume;
        node->group = SoundInfo_GetGroup(desc);
        node->priority = SoundInfo_GetPriority(desc);
        node->sample = SoundInfo_GetSample(desc);
        node->pan = SoundInfo_GetPan(desc);
        node->flags = SoundInfo_GetFlags(desc);
        node->pitch = SoundInfo_GetPitch(desc);
        node->gainB = 32000;
        node->gainA = 32000;
        node->time = 0;
#if __SIZEOF_POINTER__ > 4
        node->frame = (GUEST_GET(manager->scene, GameAudioContext *))->frame;
#else
#line 100
        node->frame = ((GameAudioContext *)manager->scene)->frame;
#endif
#line 101
        node->position = *position;
        node->pad58 = 0;
        node->padB4 = 0;
#if __SIZEOF_POINTER__ > 4
        Audio_SetVoiceTrackId(node->channel, (GUEST_GET(manager->scene, struct GameAudioContext *))->selectedSound);
#else
#line 104
        Audio_SetVoiceTrackId(node->channel, ((struct GameAudioContext *)manager->scene)->selectedSound);
#endif
#line 105
#if __SIZEOF_POINTER__ > 4
        node->mix = (GUEST_GET(manager->scene, GameAudioContext *))->voiceMixValue;
#else
#line 105
        node->mix = ((GameAudioContext *)manager->scene)->voiceMixValue;
#endif
#line 106
        Audio_InitializeVoiceParameters(node->channel, desc, extra);
#if __SIZEOF_POINTER__ > 4
        at = GUEST_GET(manager->active.next, AudioQueuedSoundNode *);
#else
#line 107
        at = manager->active.next;
#endif
#line 108
        priority = node->priority;
        while (at != (AudioQueuedSoundNode *)&manager->active) {
            if (at->priority < priority) {
                break;
            }
#if __SIZEOF_POINTER__ > 4
            at = GUEST_GET(at->next, AudioQueuedSoundNode *);
#else
#line 113
            at = at->next;
#endif
#line 114
        }
        node->prev = at->prev;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(node->next, at);
#else
#line 116
        node->next = at;
#endif
#line 117
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(at->prev, struct ListNode *)->next, node);
#else
#line 117
        at->prev->next = node;
#endif
#line 118
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(at->prev, node);
#else
#line 118
        at->prev = node;
#endif
#line 119
#if __SIZEOF_POINTER__ > 4
        Sound_ReleaseContextLock(GUEST_GET(manager->scene, s32 *));
#else
#line 119
        Sound_ReleaseContextLock(manager->scene);
#endif
#line 120
        return node->handle;
    }
    return -1;
}

void AudioWorld_DispatchPendingSounds(Cache *cache) {
    s16 *slots;
    char *textures;
    Glyphs *glyphs;
    EntryAudioWorldDispatchPendingSounds *entry;
    EntryAudioWorldDispatchPendingSounds *next;
    s32 slot;
    s16 *cursor;
    s32 free;
    AudioSoundCell *cell;

#if __SIZEOF_POINTER__ > 4
    Sound_AcquireContextLock(GUEST_GET(cache->context, s32 *));
#else
#line 136
    Sound_AcquireContextLock(cache->context);
#endif
#line 137
#if __SIZEOF_POINTER__ > 4
    slots = GUEST_GET(cache->context, struct SoundContext *)->slots;
#else
#line 137
    slots = cache->context->slots;
#endif
#line 138
#if __SIZEOF_POINTER__ > 4
    textures = GUEST_GET(cache->context, struct SoundContext *)->textures;
#else
#line 138
    textures = cache->context->textures;
#endif
#line 139
#if __SIZEOF_POINTER__ > 4
#ifdef RAGE_NO_SDK_AUDIO
    glyphs = 0;
    (void)glyphs;
#else
    glyphs = GUEST_GET(GUEST_GET(GUEST_GET(cache->context, struct SoundContext *)->font, struct Font *)->glyphs, Glyphs *);
#endif
#else
#line 139
    glyphs = cache->context->font->glyphs;
#endif
#line 140
#if __SIZEOF_POINTER__ > 4
    for (entry = GUEST_GET(cache->pending.next, EntryAudioWorldDispatchPendingSounds *); entry != (EntryAudioWorldDispatchPendingSounds *)&cache->pending; entry = next) {
#else
#line 140
    for (entry = cache->pending.next; entry != (EntryAudioWorldDispatchPendingSounds *)&cache->pending; entry = next) {
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(entry->next, EntryAudioWorldDispatchPendingSounds *);
#else
#line 141
        next = entry->next;
#endif
#line 142
        if (entry->delay != 0) {
            if (--entry->delay == 0) {
#if __SIZEOF_POINTER__ > 4
                entry->frame = GUEST_GET(cache->context, struct SoundContext *)->frame;
#else
#line 144
                entry->frame = cache->context->frame;
#endif
#line 145
#if __SIZEOF_POINTER__ > 4
                entry->sequence = GUEST_GET(cache->context, struct SoundContext *)->sequence++;
#else
#line 145
                entry->sequence = cache->context->sequence++;
#endif
#line 146
                entry->reservedWordA8 = 0;
            }
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(cache->context, struct SoundContext *)->frame - entry->frame >= 16) {
#else
#line 150
        if (cache->context->frame - entry->frame >= 16) {
#endif
#line 151
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(entry->prev, struct ListNode *)->next, next);
#else
#line 151
            entry->prev->next = next;
#endif
#line 152
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(entry->next, struct ListNode *)->prev = entry->prev;
#else
#line 152
            entry->next->prev = entry->prev;
#endif
#line 153
            append(&cache->done, entry);
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        slot = Channel_SelectVoiceSlot((struct RecordD90 *)GUEST_GET(cache->context, struct SoundContext *)->cells, entry->style, entry->font, entry->glyph, 0);
#else
#line 156
        slot = Channel_SelectVoiceSlot((struct RecordD90 *)cache->context->cells, entry->style, entry->font, entry->glyph, 0);
#endif
#line 157
        if (slot == -1 || slot == 16) {
            break;
        }
#if __SIZEOF_POINTER__ > 4
        cursor = GUEST_PTR(((slot << 1) + GUEST_WORD(u32, slots)), s16 *);
#else
#line 160
        cursor = (s16 *)((slot << 1) + (u32)slots);
#endif
#line 161
        free = *cursor;
        if (free != -1) {
            break;
        }
#if defined(RAGE_NO_SDK_AUDIO) && __SIZEOF_POINTER__ > 4
        {
            extern u32 rw_audio_control_sound(u32, s32);
            *cursor = alSndpAllocate(textures, (s32)rw_audio_control_sound(GUEST_GET_WORD(GUEST_GET(cache->context, struct SoundContext *)->font), entry->font));
        }
#else
#line 165
        *cursor = alSndpAllocate(textures, GUEST_PTR(glyphs->bitmaps[entry->font], void *));
#endif
        if (*cursor == free) {
            break;
        }
#if __SIZEOF_POINTER__ > 4
        cell = (AudioSoundCell *)(GUEST_GET(cache->context, struct SoundContext *)->cells + 4 + slot * sizeof(AudioSoundCell));
#else
#line 169
        cell = (AudioSoundCell *)(cache->context->cells + 4 + slot * sizeof(AudioSoundCell));
#endif
#line 170
        Libc_CopyBytes(cell, entry->body, 204);
        cell->sequence = entry->sequence;
        cell->texture = *cursor;
#if __SIZEOF_POINTER__ > 4
        cell->frame = GUEST_GET(cache->context, struct SoundContext *)->frame;
#else
#line 173
        cell->frame = cache->context->frame;
#endif
#line 174
        cell->index = slot;
#if __SIZEOF_POINTER__ > 4
        Sound_UpdateSoundSlot(GUEST_GET(cache->context, SoundContext *), cell->sequence, 0, cell->data);
#else
#line 175
        Sound_UpdateSoundSlot(cache->context, cell->sequence, 0, cell->data);
#endif
#line 176
        entry->sequence = free;
        entry->glyph = free;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(entry->prev, struct ListNode *)->next = entry->next;
#else
#line 178
        entry->prev->next = entry->next;
#endif
#line 179
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(entry->next, struct ListNode *)->prev = entry->prev;
#else
#line 179
        entry->next->prev = entry->prev;
#endif
#line 180
        append(&cache->done, entry);
    }
#if __SIZEOF_POINTER__ > 4
    Sound_ReleaseContextLock(GUEST_GET(cache->context, s32 *));
#else
#line 182
    Sound_ReleaseContextLock(cache->context);
#endif
#line 183
}

void AudioWorld_InitializeVoiceListSentinel(void *sentinel, s32 owner) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct AudioVoiceListLinks *) ((s8 *) sentinel))->next), sentinel);
#else
#line 186
    (((struct AudioVoiceListLinks *) ((s8 *) sentinel))->next) = sentinel;
#endif
#line 187
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((struct AudioVoiceListLinks *) ((s8 *) sentinel))->prev), sentinel);
#else
#line 187
    (((struct AudioVoiceListLinks *) ((s8 *) sentinel))->prev) = sentinel;
#endif
#line 188
    Audio_InitializeVoiceRecord(sentinel + 8, owner, -1);
}

void *AudioWorld_UnlinkChannelNode(LinkPair *channelNode) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(channelNode->first, N64cGuestPtr *)[1], GUEST_GET(channelNode->second, void *));
#else
#line 192
    channelNode->first[1] = (void *) channelNode->second;
#endif
#line 193
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(channelNode->second, N64cGuestPtr *)[0], GUEST_GET(channelNode->first, void *));
#else
#line 193
    channelNode->second[0] = (void *) channelNode->first;
#endif
#line 194
    return channelNode;
}


static inline void AudioWorld_InitializeListLink(ListLink *link) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(link->prev, link);
#else
#line 199
    link->prev = link;
#endif
#line 200
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(link->next, link);
#else
#line 200
    link->next = link;
#endif
#line 201
}

static inline void AudioWorld_InsertLinkAfter(ListLink *at, ListLink *link) {
    link->next = at->next;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(link->prev, at);
#else
#line 205
    link->prev = at;
#endif
#line 206
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(at->next, ListLink *)->prev, link);
#else
#line 206
    at->next->prev = link;
#endif
#line 207
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(at->next, link);
#else
#line 207
    at->next = link;
#endif
#line 208
}

static inline void AudioWorld_InitializePoolVoice(AudioChannelVoiceNode *voice, s32 owner) {
    AudioWorld_InitializeListLink(&voice->link);
    Audio_InitializeVoiceRecord(&voice->header, owner, -1);
}

/* Starts a copy of a sound table entry when that entry is idle: takes the first node of the free list at
 * 0xD8, copies the 0xCC-byte entry into it, sets its owner value and position, clears its timer and
 * inserts it into the active list at 0x4 ahead of the first node with lower priority; the scene's
 * current selection fields are then reset. */














/* Initialises a channel set: records the owner, sets up its free and active lists with headers, and appends 32 initialised voices to the active list. */
void AudioWorld_InitializePendingSoundPool(ChannelSet *set, s32 owner) {
    s32 i;

    set->owner = owner;
    AudioWorld_InitializeListLink(&set->free);
    Audio_InitializeVoiceRecord(&set->freeHeader, owner, -1);
    AudioWorld_InitializeListLink(&set->active);
    Audio_InitializeVoiceRecord(&set->activeHeader, owner, -1);
    for (i = 0; i < 32; i++) {
        AudioWorld_InitializePoolVoice(&set->voices[i], owner);
#if __SIZEOF_POINTER__ > 4
        AudioWorld_InsertLinkAfter(GUEST_GET(set->active.prev, ListLink *), &set->voices[i].link);
#else
#line 244
        AudioWorld_InsertLinkAfter(set->active.prev, &set->voices[i].link);
#endif
#line 245
    }
}

void AudioWorld_StartSpatialVoice(AudioSpatialVoiceManagerView *manager, s32 index, s32 owner, CVector3 *position) {
    AudioDispatchBusySlot *entry;
    AudioPrioritizedSoundNode *node;
    AudioPrioritizedSoundNode *at;
    AudioPrioritizedSoundNode *first;
    s32 priority;

#if __SIZEOF_POINTER__ > 4
    entry = &GUEST_GET(manager->scene, struct AudioScene *)->entries[index];
#else
#line 255
    entry = &manager->scene->entries[index];
#endif
#line 256
    if (entry->busy != 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    first = GUEST_GET(manager->free.next, AudioPrioritizedSoundNode *);
#else
#line 259
    first = manager->free.next;
#endif
#line 260
    if (first != (AudioPrioritizedSoundNode *)&manager->free) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(first->prev, struct ListNode *)->next = first->next;
#else
#line 261
        first->prev->next = first->next;
#endif
#line 262
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(first->next, struct ListNode *)->prev = first->prev;
#else
#line 262
        first->next->prev = first->prev;
#endif
#line 263
        node = first;
        Libc_CopyBytes(node->pad8, entry, 204);
        node->owner = owner;
        node->position.x = position->x;
        node->position.y = position->y;
        node->position.z = position->z;
        node->timer = 0;
#if __SIZEOF_POINTER__ > 4
        at = GUEST_GET(manager->active.next, AudioPrioritizedSoundNode *);
#else
#line 270
        at = manager->active.next;
#endif
#line 271
        priority = node->priority;
        while (at != (AudioPrioritizedSoundNode *)&manager->active) {
            if (at->priority < priority) {
                break;
            }
#if __SIZEOF_POINTER__ > 4
            at = GUEST_GET(at->next, AudioPrioritizedSoundNode *);
#else
#line 276
            at = at->next;
#endif
#line 277
        }
        node->prev = at->prev;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(node->next, at);
#else
#line 279
        node->next = at;
#endif
#line 280
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(at->prev, struct ListNode *)->next, node);
#else
#line 280
        at->prev->next = node;
#endif
#line 281
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(at->prev, node);
#else
#line 281
        at->prev = node;
#endif
#line 282
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(manager->scene, struct AudioScene *)->activeSelection = 0;
#else
#line 283
    manager->scene->activeSelection = 0;
#endif
#line 284
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(manager->scene, struct AudioScene *)->pendingSelection = -1;
#else
#line 284
    manager->scene->pendingSelection = -1;
#endif
#line 285
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(manager->scene, struct AudioScene *)->previousSelection = -1;
#else
#line 285
    manager->scene->previousSelection = -1;
#endif
#line 286
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(manager->scene, struct AudioScene *)->selection = -1;
#else
#line 286
    manager->scene->selection = -1;
#endif
#line 287
}

void AudioWorld_RecyclePendingSoundsByIdentifier(ChannelSet *channelSet, s32 soundId) {
    NodeAudioWorldRecyclePendingSoundsByIdentifier *node;
    NodeAudioWorldRecyclePendingSoundsByIdentifier *next;
    NodeAudioWorldRecyclePendingSoundsByIdentifier *end;
    NodeAudioWorldRecyclePendingSoundsByIdentifier *initial_end;
    NodeAudioWorldRecyclePendingSoundsByIdentifier *tail_end;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(channelSet->free.prev, NodeAudioWorldRecyclePendingSoundsByIdentifier *);
#else
#line 296
    node = (NodeAudioWorldRecyclePendingSoundsByIdentifier *)channelSet->free.prev;
#endif
#line 297
    tail_end = (NodeAudioWorldRecyclePendingSoundsByIdentifier *)&channelSet->active;
    initial_end = (NodeAudioWorldRecyclePendingSoundsByIdentifier *)&channelSet->free;
    if (node != initial_end) {
        end = initial_end;
        do {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(node->next, NodeAudioWorldRecyclePendingSoundsByIdentifier *);
#else
#line 302
            next = node->next;
#endif
#line 303
            if (node->value == soundId) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(node->prev, struct ListNode *)->next, next);
#else
#line 304
                node->prev->next = next;
#endif
#line 305
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(node->next, struct ListNode *)->prev = node->prev;
#else
#line 305
                node->next->prev = node->prev;
#endif
#line 306
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->prev, GUEST_GET(channelSet->active.next, NodeAudioWorldRecyclePendingSoundsByIdentifier *));
#else
#line 306
                node->prev = (NodeAudioWorldRecyclePendingSoundsByIdentifier *)channelSet->active.next;
#endif
#line 307
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->next, tail_end);
#else
#line 307
                node->next = tail_end;
#endif
#line 308
#if __SIZEOF_POINTER__ > 4
                GUEST_SET((GUEST_GET(channelSet->active.next, NodeAudioWorldRecyclePendingSoundsByIdentifier *))->next, node);
#else
#line 308
                ((NodeAudioWorldRecyclePendingSoundsByIdentifier *)channelSet->active.next)->next = node;
#endif
#line 309
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(channelSet->active.next, (ListLink *)node);
#else
#line 309
                channelSet->active.next = (ListLink *)node;
#endif
#line 310
            }
            node = next;
        } while (node != end);
    }
}

/* Moves nodes whose key differs from retainedKey (or every node when retainedKey is -1) from the active list to the tail of the list rooted at offset 0xD8. Adapted from AudioWorld_RecyclePendingSoundsByKey, with the match test inverted, a -1 wildcard added, and the tail insertion written as a do-while(0) list macro. */


void AudioWorld_RecyclePendingSoundsExceptKey(AudioPendingSoundListOwner *channelOwner, s32 retainedKey) {
    NodeAudioWorldRecyclePendingSoundsExceptKey *node;
    NodeAudioWorldRecyclePendingSoundsExceptKey *next;
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(channelOwner->activeNext, NodeAudioWorldRecyclePendingSoundsExceptKey *);
#else
#line 322
    node = channelOwner->activeNext;
#endif
#line 323
    while (node != (NodeAudioWorldRecyclePendingSoundsExceptKey *) &channelOwner->activePrev) {
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(node->next, NodeAudioWorldRecyclePendingSoundsExceptKey *);
#else
#line 324
        next = node->next;
#endif
#line 325
        if (retainedKey == -1 || node->key != retainedKey) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(node->prev, struct ListNode *)->next, next);
#else
#line 326
            node->prev->next = next;
#endif
#line 327
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(node->next, struct ListNode *)->prev = node->prev;
#else
#line 327
            node->next->prev = node->prev;
#endif
#line 328
#if __SIZEOF_POINTER__ > 4
            do { NodeAudioWorldRecyclePendingSoundsExceptKey *tail_ = GUEST_GET((channelOwner)->otherPrev, NodeAudioWorldRecyclePendingSoundsExceptKey *); GUEST_SET((node)->next, (NodeAudioWorldRecyclePendingSoundsExceptKey *) &(channelOwner)->otherPrev); GUEST_SET((node)->prev, tail_); GUEST_SET(GUEST_GET((channelOwner)->otherPrev, struct NodeAudioWorldRecyclePendingSoundsExceptKey *)->next, (node)); GUEST_SET((channelOwner)->otherPrev, (node)); } while (0);
#else
#line 328
            do { NodeAudioWorldRecyclePendingSoundsExceptKey *tail_ = (channelOwner)->otherPrev; (node)->next = (NodeAudioWorldRecyclePendingSoundsExceptKey *) &(channelOwner)->otherPrev; (node)->prev = tail_; (channelOwner)->otherPrev->next = (node); (channelOwner)->otherPrev = (node); } while (0);
#endif
#line 329
        }
        node = next;
    }
}

/* Move nodes with the requested key from the active list to the other list. */
void AudioWorld_RecyclePendingSoundsByKey(void *channelOwner, s32 matchingKey)
{
    AudioPendingSoundListOwner *owner = channelOwner;
#if __SIZEOF_POINTER__ > 4
    NodeAudioWorldRecyclePendingSoundsExceptKey *node = GUEST_GET(owner->activeNext, NodeAudioWorldRecyclePendingSoundsExceptKey *);
#else
#line 338
    NodeAudioWorldRecyclePendingSoundsExceptKey *node = owner->activeNext;
#endif
#line 339
    NodeAudioWorldRecyclePendingSoundsExceptKey *head = (NodeAudioWorldRecyclePendingSoundsExceptKey *)&owner->activePrev;
    NodeAudioWorldRecyclePendingSoundsExceptKey *other = (NodeAudioWorldRecyclePendingSoundsExceptKey *)&owner->otherPrev;

    if (node != head) {
        NodeAudioWorldRecyclePendingSoundsExceptKey *sentinel = head;
        do {
#if __SIZEOF_POINTER__ > 4
            NodeAudioWorldRecyclePendingSoundsExceptKey *next = GUEST_GET(node->next, NodeAudioWorldRecyclePendingSoundsExceptKey *);
#else
#line 345
            NodeAudioWorldRecyclePendingSoundsExceptKey *next = node->next;
#endif
#line 346
            if (node->key == matchingKey) {
                NodeAudioWorldRecyclePendingSoundsExceptKey *tail;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(node->prev, struct ListNode *)->next, next);
#else
#line 348
                node->prev->next = next;
#endif
#line 349
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(node->next, struct ListNode *)->prev = node->prev;
#else
#line 349
                node->next->prev = node->prev;
#endif
#line 350
#if __SIZEOF_POINTER__ > 4
                tail = GUEST_GET(owner->otherPrev, NodeAudioWorldRecyclePendingSoundsExceptKey *);
#else
#line 350
                tail = owner->otherPrev;
#endif
#line 351
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->next, other);
#else
#line 351
                node->next = other;
#endif
#line 352
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->prev, tail);
#else
#line 352
                node->prev = tail;
#endif
#line 353
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(owner->otherPrev, struct NodeAudioWorldRecyclePendingSoundsExceptKey *)->next, node);
#else
#line 353
                owner->otherPrev->next = node;
#endif
#line 354
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(owner->otherPrev, node);
#else
#line 354
                owner->otherPrev = node;
#endif
#line 355
            }
            node = next;
        } while (node != sentinel);
    }
}

void AudioWorld_RecyclePendingSoundsByTrack(AudioPendingSoundListOwner *listNode, s32 matchingValue) {
    ListNode *node;
    ListNode *next;
    ListNode *sentinel;
    ListNode *loop_sentinel;
    ListNode *append_sentinel;
    ListNode *tail;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(listNode->activeNext, ListNode *);
#else
#line 369
    node = (ListNode *)listNode->activeNext;
#endif
#line 370
    sentinel = (ListNode *)&listNode->activePrev;
    append_sentinel = (ListNode *)&listNode->otherPrev;
    if (node != sentinel) {
        loop_sentinel = sentinel;
        do {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(node->next, ListNode *);
#else
#line 375
            next = node->next;
#endif
#line 376
            if (node->valueBC == matchingValue) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(node->prev, struct ListNode *)->next, next);
#else
#line 377
                node->prev->next = next;
#endif
#line 378
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(node->next, struct ListNode *)->prev = node->prev;
#else
#line 378
                node->next->prev = node->prev;
#endif
#line 379
#if __SIZEOF_POINTER__ > 4
                tail = GUEST_GET(listNode->otherPrev, ListNode *);
#else
#line 379
                tail = (ListNode *)listNode->otherPrev;
#endif
#line 380
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->next, append_sentinel);
#else
#line 380
                node->next = append_sentinel;
#endif
#line 381
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->prev, tail);
#else
#line 381
                node->prev = tail;
#endif
#line 382
#if __SIZEOF_POINTER__ > 4
                GUEST_SET((GUEST_GET(listNode->otherPrev, ListNode *))->next, node);
#else
#line 382
                ((ListNode *)listNode->otherPrev)->next = node;
#endif
#line 383
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(listNode->otherPrev, (NodeAudioWorldRecyclePendingSoundsExceptKey *)node);
#else
#line 383
                listNode->otherPrev = (NodeAudioWorldRecyclePendingSoundsExceptKey *)node;
#endif
#line 384
            }
            node = next;
        } while (node != loop_sentinel);
    }
}

void AudioWorld_RecyclePendingSoundsByFlags(Lists *lists, s32 matchingFlags) {
    AudioPendingFlagsNode *channelCursor;
    AudioPendingFlagsNode *next;
    AudioPendingFlagsNode *sourceSentinel;
    AudioPendingFlagsNode *iterationSentinel;
    AudioPendingFlagsNode *destinationSentinel;

#if __SIZEOF_POINTER__ > 4
    channelCursor = GUEST_GET(lists->first.next, AudioPendingFlagsNode *);
#else
#line 397
    channelCursor = lists->first.next;
#endif
#line 398
    sourceSentinel = &lists->first;
    if (channelCursor != sourceSentinel) {
        destinationSentinel = &lists->second;
        iterationSentinel = sourceSentinel;
        do {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(channelCursor->next, AudioPendingFlagsNode *);
#else
#line 403
            next = channelCursor->next;
#endif
#line 404
            if ((channelCursor->flags & matchingFlags) != 0) {
                AudioPendingFlagsNode *prev;

#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(channelCursor->prev, struct ListNode *)->next, next);
#else
#line 407
                channelCursor->prev->next = next;
#endif
#line 408
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(channelCursor->next, struct ListNode *)->prev = channelCursor->prev;
#else
#line 408
                channelCursor->next->prev = channelCursor->prev;
#endif
#line 409
#if __SIZEOF_POINTER__ > 4
                prev = GUEST_GET(lists->second.prev, AudioPendingFlagsNode *);
#else
#line 409
                prev = lists->second.prev;
#endif
#line 410
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(channelCursor->next, destinationSentinel);
#else
#line 410
                channelCursor->next = destinationSentinel;
#endif
#line 411
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(channelCursor->prev, prev);
#else
#line 411
                channelCursor->prev = prev;
#endif
#line 412
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(lists->second.prev, struct ListNode *)->next, channelCursor);
#else
#line 412
                lists->second.prev->next = channelCursor;
#endif
#line 413
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(lists->second.prev, channelCursor);
#else
#line 413
                lists->second.prev = channelCursor;
#endif
#line 414
            }
            channelCursor = next;
        } while (channelCursor != iterationSentinel);
    }
}

int AudioWorld_HasPendingSoundWithKey(void *channelOwner, int wantedKey) {
    struct AudioPendingSoundListOwner *owner = channelOwner;
#if __SIZEOF_POINTER__ > 4
    struct NodeAudioWorldRecyclePendingSoundsExceptKey *node = GUEST_GET(owner->activeNext, struct NodeAudioWorldRecyclePendingSoundsExceptKey *);
#else
#line 422
    struct NodeAudioWorldRecyclePendingSoundsExceptKey *node = owner->activeNext;
#endif
#line 423
    void *sentinel = &owner->activePrev;
    if (node != sentinel) {
        do {
            int value = node->key;
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, struct NodeAudioWorldRecyclePendingSoundsExceptKey *);
#else
#line 427
            node = node->next;
#endif
#line 428
            if (value == wantedKey) {
                return 1;
            }
        } while (node != sentinel);
    }
    return 0;
}
