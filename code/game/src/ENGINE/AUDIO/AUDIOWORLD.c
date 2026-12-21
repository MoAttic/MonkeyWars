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


















extern s16 rw_audio_snd_alloc(char *, void *);



extern void Sound_UpdateSoundSlot(SoundContext *, s32, s32, char *);

static inline void append(ListHead *head, EntryAudioWorldDispatchPendingSounds *entry) {
    entry->prev = head->prev;
    ((entry->next) = ((EntryAudioWorldDispatchPendingSounds *)head));
#line 68
    ((((struct ListNode *)(head->prev))->next) = (entry));
#line 69
    ((head->prev) = (entry));
#line 70
}

s32 AudioWorld_QueuePrioritizedSound(AudioPriorityQueueManagerView *manager, void *desc, Vec3Words *position, s32 volume, s32 extra) {
    AudioQueuedSoundNode *node;
    AudioQueuedSoundNode *first;
    AudioQueuedSoundNode *at;
    s32 *scene;
    s32 priority;

    if (((AudioQueuedSoundNode *)(manager->free.next))!= (AudioQueuedSoundNode *)&manager->free) {
#line 80
        Sound_AcquireContextLock(((s32 *)(manager->scene)));
#line 81
        first = ((AudioQueuedSoundNode *)(manager->free.next));
#line 82
        ((struct ListNode *)(first->prev))->next = first->next;
#line 83
        ((struct ListNode *)(first->next))->prev = first->prev;
#line 84
        scene = ((s32 *)(manager->scene));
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
        node->frame = (((GameAudioContext *)(manager->scene)))->frame;
#line 101
        node->position = *position;
        node->pad58 = 0;
        node->padB4 = 0;
        Audio_SetVoiceTrackId(node->channel, (((struct GameAudioContext *)(manager->scene)))->selectedSound);
#line 105
        node->mix = (((GameAudioContext *)(manager->scene)))->voiceMixValue;
#line 106
        Audio_InitializeVoiceParameters(node->channel, desc, extra);
        at = ((AudioQueuedSoundNode *)(manager->active.next));
#line 108
        priority = node->priority;
        while (at != (AudioQueuedSoundNode *)&manager->active) {
            if (at->priority < priority) {
                break;
            }
            at = ((AudioQueuedSoundNode *)(at->next));
#line 114
        }
        node->prev = at->prev;
        ((node->next) = (at));
#line 117
        ((((struct ListNode *)(at->prev))->next) = (node));
#line 118
        ((at->prev) = (node));
#line 119
        Sound_ReleaseContextLock(((s32 *)(manager->scene)));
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

    Sound_AcquireContextLock(((s32 *)(cache->context)));
#line 137
    slots = ((struct SoundContext *)(cache->context))->slots;
#line 138
    textures = ((struct SoundContext *)(cache->context))->textures;
#line 139
    glyphs = 0;
    (void)glyphs;
#line 140
    for (entry = ((EntryAudioWorldDispatchPendingSounds *)(cache->pending.next)); entry != (EntryAudioWorldDispatchPendingSounds *)&cache->pending; entry = next) {
#line 141
        next = ((EntryAudioWorldDispatchPendingSounds *)(entry->next));
#line 142
        if (entry->delay != 0) {
            if (--entry->delay == 0) {
                entry->frame = ((struct SoundContext *)(cache->context))->frame;
#line 145
                entry->sequence = ((struct SoundContext *)(cache->context))->sequence++;
#line 146
                entry->reservedWordA8 = 0;
            }
            continue;
        }
        if (((struct SoundContext *)(cache->context))->frame - entry->frame >= 16) {
#line 151
            ((((struct ListNode *)(entry->prev))->next) = (next));
#line 152
            ((struct ListNode *)(entry->next))->prev = entry->prev;
#line 153
            append(&cache->done, entry);
            continue;
        }
        slot = Channel_SelectVoiceSlot((struct RecordD90 *)((struct SoundContext *)(cache->context))->cells, entry->style, entry->font, entry->glyph, 0);
#line 157
        if (slot == -1 || slot == 16) {
            break;
        }
        cursor = ((s16 *)(((slot << 1) + ((u32)(slots)))));
#line 161
        free = *cursor;
        if (free != -1) {
            break;
        }
        {
            extern uintptr_t rw_audio_control_sound(uintptr_t, s32);
            *cursor = rw_audio_snd_alloc(textures, (void *)rw_audio_control_sound(((uintptr_t)(((struct SoundContext *)(cache->context))->font)), entry->font));
        }
        if (*cursor == free) {
            break;
        }
        cell = (AudioSoundCell *)(((struct SoundContext *)(cache->context))->cells + 4 + slot * sizeof(AudioSoundCell));
#line 170
        native_copy_bytes(cell, entry->body, 204);
        cell->sequence = entry->sequence;
        cell->texture = *cursor;
        cell->frame = ((struct SoundContext *)(cache->context))->frame;
#line 174
        cell->index = slot;
        Sound_UpdateSoundSlot(((SoundContext *)(cache->context)), cell->sequence, 0, cell->data);
#line 176
        entry->sequence = free;
        entry->glyph = free;
        ((struct ListNode *)(entry->prev))->next = entry->next;
#line 179
        ((struct ListNode *)(entry->next))->prev = entry->prev;
#line 180
        append(&cache->done, entry);
    }
    Sound_ReleaseContextLock(((s32 *)(cache->context)));
#line 183
}

void AudioWorld_InitializeVoiceListSentinel(void *sentinel, void *owner) {
    (((((struct AudioVoiceListLinks *) ((s8 *) sentinel))->next)) = (sentinel));
#line 187
    (((((struct AudioVoiceListLinks *) ((s8 *) sentinel))->prev)) = (sentinel));
#line 188
    Audio_InitializeVoiceRecord((ListLink *)sentinel + 1, owner, -1);
}

void *AudioWorld_UnlinkChannelNode(LinkPair *channelNode) {
    ((((void **)(channelNode->first))[1]) = (((void *)(channelNode->second))));
#line 193
    ((((void **)(channelNode->second))[0]) = (((void *)(channelNode->first))));
#line 194
    return channelNode;
}


static inline void AudioWorld_InitializeListLink(ListLink *link) {
    ((link->prev) = (link));
#line 200
    ((link->next) = (link));
#line 201
}

static inline void AudioWorld_InsertLinkAfter(ListLink *at, ListLink *link) {
    link->next = at->next;
    ((link->prev) = (at));
#line 206
    ((((ListLink *)(at->next))->prev) = (link));
#line 207
    ((at->next) = (link));
#line 208
}

static inline void AudioWorld_InitializePoolVoice(AudioChannelVoiceNode *voice, void *owner) {
    AudioWorld_InitializeListLink(&voice->link);
    Audio_InitializeVoiceRecord(&voice->header, owner, -1);
}

/* Starts a copy of a sound table entry when that entry is idle: takes the first node of the free list at
 * 0xD8, copies the 0xCC-byte entry into it, sets its owner value and position, clears its timer and
 * inserts it into the active list at 0x4 ahead of the first node with lower priority; the scene's
 * current selection fields are then reset. */














/* Initialises a channel set: records the owner, sets up its free and active lists with headers, and appends 32 initialised voices to the active list. */
void AudioWorld_InitializePendingSoundPool(ChannelSet *set, void *owner) {
    s32 i;

    set->owner = owner;
    AudioWorld_InitializeListLink(&set->free);
    Audio_InitializeVoiceRecord(&set->freeHeader, owner, -1);
    AudioWorld_InitializeListLink(&set->active);
    Audio_InitializeVoiceRecord(&set->activeHeader, owner, -1);
    for (i = 0; i < 32; i++) {
        AudioWorld_InitializePoolVoice(&set->voices[i], owner);
        AudioWorld_InsertLinkAfter(((ListLink *)(set->active.prev)), &set->voices[i].link);
#line 245
    }
}

void AudioWorld_StartSpatialVoice(AudioSpatialVoiceManagerView *manager, s32 index, s32 owner, CVector3 *position) {
    AudioDispatchBusySlot *entry;
    AudioPrioritizedSoundNode *node;
    AudioPrioritizedSoundNode *at;
    AudioPrioritizedSoundNode *first;
    s32 priority;

    entry = &((struct AudioScene *)(manager->scene))->entries[index];
#line 256
    if (entry->busy != 0) {
        return;
    }
    first = ((AudioPrioritizedSoundNode *)(manager->free.next));
#line 260
    if (first != (AudioPrioritizedSoundNode *)&manager->free) {
        ((struct ListNode *)(first->prev))->next = first->next;
#line 262
        ((struct ListNode *)(first->next))->prev = first->prev;
#line 263
        node = first;
        native_copy_bytes(node->pad8, entry, 204);
        node->owner = owner;
        node->position.x = position->x;
        node->position.y = position->y;
        node->position.z = position->z;
        node->timer = 0;
        at = ((AudioPrioritizedSoundNode *)(manager->active.next));
#line 271
        priority = node->priority;
        while (at != (AudioPrioritizedSoundNode *)&manager->active) {
            if (at->priority < priority) {
                break;
            }
            at = ((AudioPrioritizedSoundNode *)(at->next));
#line 277
        }
        node->prev = at->prev;
        ((node->next) = (at));
#line 280
        ((((struct ListNode *)(at->prev))->next) = (node));
#line 281
        ((at->prev) = (node));
#line 282
    }
    ((struct AudioScene *)(manager->scene))->activeSelection = 0;
#line 284
    ((struct AudioScene *)(manager->scene))->pendingSelection = -1;
#line 285
    ((struct AudioScene *)(manager->scene))->previousSelection = -1;
#line 286
    ((struct AudioScene *)(manager->scene))->selection = -1;
#line 287
}

void AudioWorld_RecyclePendingSoundsByIdentifier(ChannelSet *channelSet, s32 soundId) {
    NodeAudioWorldRecyclePendingSoundsByIdentifier *node;
    NodeAudioWorldRecyclePendingSoundsByIdentifier *next;
    NodeAudioWorldRecyclePendingSoundsByIdentifier *end;
    NodeAudioWorldRecyclePendingSoundsByIdentifier *initial_end;
    NodeAudioWorldRecyclePendingSoundsByIdentifier *tail_end;

    node = ((NodeAudioWorldRecyclePendingSoundsByIdentifier *)(channelSet->free.prev));
#line 297
    tail_end = (NodeAudioWorldRecyclePendingSoundsByIdentifier *)&channelSet->active;
    initial_end = (NodeAudioWorldRecyclePendingSoundsByIdentifier *)&channelSet->free;
    if (node != initial_end) {
        end = initial_end;
        do {
            next = ((NodeAudioWorldRecyclePendingSoundsByIdentifier *)(node->next));
#line 303
            if (node->value == soundId) {
                ((((struct ListNode *)(node->prev))->next) = (next));
#line 305
                ((struct ListNode *)(node->next))->prev = node->prev;
#line 306
                ((node->prev) = (((NodeAudioWorldRecyclePendingSoundsByIdentifier *)(channelSet->active.next))));
#line 307
                ((node->next) = (tail_end));
#line 308
                (((((NodeAudioWorldRecyclePendingSoundsByIdentifier *)(channelSet->active.next)))->next) = (node));
#line 309
                ((channelSet->active.next) = ((ListLink *)node));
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
    node = ((NodeAudioWorldRecyclePendingSoundsExceptKey *)(channelOwner->activeNext));
#line 323
    while (node != (NodeAudioWorldRecyclePendingSoundsExceptKey *) &channelOwner->activePrev) {
        next = ((NodeAudioWorldRecyclePendingSoundsExceptKey *)(node->next));
#line 325
        if (retainedKey == -1 || node->key != retainedKey) {
            ((((struct ListNode *)(node->prev))->next) = (next));
#line 327
            ((struct ListNode *)(node->next))->prev = node->prev;
#line 328
            do { NodeAudioWorldRecyclePendingSoundsExceptKey *tail_ = ((NodeAudioWorldRecyclePendingSoundsExceptKey *)((channelOwner)->otherPrev)); (((node)->next) = ((NodeAudioWorldRecyclePendingSoundsExceptKey *) &(channelOwner)->otherPrev)); (((node)->prev) = (tail_)); ((((struct NodeAudioWorldRecyclePendingSoundsExceptKey *)((channelOwner)->otherPrev))->next) = ((node))); (((channelOwner)->otherPrev) = ((node))); } while (0);
#line 329
        }
        node = next;
    }
}

/* Move nodes with the requested key from the active list to the other list. */
void AudioWorld_RecyclePendingSoundsByKey(void *channelOwner, s32 matchingKey)
{
    AudioPendingSoundListOwner *owner = channelOwner;
    NodeAudioWorldRecyclePendingSoundsExceptKey *node = ((NodeAudioWorldRecyclePendingSoundsExceptKey *)(owner->activeNext));
#line 339
    NodeAudioWorldRecyclePendingSoundsExceptKey *head = (NodeAudioWorldRecyclePendingSoundsExceptKey *)&owner->activePrev;
    NodeAudioWorldRecyclePendingSoundsExceptKey *other = (NodeAudioWorldRecyclePendingSoundsExceptKey *)&owner->otherPrev;

    if (node != head) {
        NodeAudioWorldRecyclePendingSoundsExceptKey *sentinel = head;
        do {
            NodeAudioWorldRecyclePendingSoundsExceptKey *next = ((NodeAudioWorldRecyclePendingSoundsExceptKey *)(node->next));
#line 346
            if (node->key == matchingKey) {
                NodeAudioWorldRecyclePendingSoundsExceptKey *tail;
                ((((struct ListNode *)(node->prev))->next) = (next));
#line 349
                ((struct ListNode *)(node->next))->prev = node->prev;
#line 350
                tail = ((NodeAudioWorldRecyclePendingSoundsExceptKey *)(owner->otherPrev));
#line 351
                ((node->next) = (other));
#line 352
                ((node->prev) = (tail));
#line 353
                ((((struct NodeAudioWorldRecyclePendingSoundsExceptKey *)(owner->otherPrev))->next) = (node));
#line 354
                ((owner->otherPrev) = (node));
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

    node = ((ListNode *)(listNode->activeNext));
#line 370
    sentinel = (ListNode *)&listNode->activePrev;
    append_sentinel = (ListNode *)&listNode->otherPrev;
    if (node != sentinel) {
        loop_sentinel = sentinel;
        do {
            next = ((ListNode *)(node->next));
#line 376
            if (node->valueBC == matchingValue) {
                ((((struct ListNode *)(node->prev))->next) = (next));
#line 378
                ((struct ListNode *)(node->next))->prev = node->prev;
#line 379
                tail = ((ListNode *)(listNode->otherPrev));
#line 380
                ((node->next) = (append_sentinel));
#line 381
                ((node->prev) = (tail));
#line 382
                (((((ListNode *)(listNode->otherPrev)))->next) = (node));
#line 383
                ((listNode->otherPrev) = ((NodeAudioWorldRecyclePendingSoundsExceptKey *)node));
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

    channelCursor = ((AudioPendingFlagsNode *)(lists->first.next));
#line 398
    sourceSentinel = &lists->first;
    if (channelCursor != sourceSentinel) {
        destinationSentinel = &lists->second;
        iterationSentinel = sourceSentinel;
        do {
            next = ((AudioPendingFlagsNode *)(channelCursor->next));
#line 404
            if ((channelCursor->flags & matchingFlags) != 0) {
                AudioPendingFlagsNode *prev;

                ((((struct ListNode *)(channelCursor->prev))->next) = (next));
#line 408
                ((struct ListNode *)(channelCursor->next))->prev = channelCursor->prev;
#line 409
                prev = ((AudioPendingFlagsNode *)(lists->second.prev));
#line 410
                ((channelCursor->next) = (destinationSentinel));
#line 411
                ((channelCursor->prev) = (prev));
#line 412
                ((((struct ListNode *)(lists->second.prev))->next) = (channelCursor));
#line 413
                ((lists->second.prev) = (channelCursor));
#line 414
            }
            channelCursor = next;
        } while (channelCursor != iterationSentinel);
    }
}

int AudioWorld_HasPendingSoundWithKey(void *channelOwner, int wantedKey) {
    struct AudioPendingSoundListOwner *owner = channelOwner;
    struct NodeAudioWorldRecyclePendingSoundsExceptKey *node = ((struct NodeAudioWorldRecyclePendingSoundsExceptKey *)(owner->activeNext));
#line 423
    void *sentinel = &owner->activePrev;
    if (node != sentinel) {
        do {
            int value = node->key;
            node = ((struct NodeAudioWorldRecyclePendingSoundsExceptKey *)(node->next));
#line 428
            if (value == wantedKey) {
                return 1;
            }
        } while (node != sentinel);
    }
    return 0;
}
