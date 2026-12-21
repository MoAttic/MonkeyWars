#include "PORT/STORAGE_VIEW.H"
#line 1
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "TEXTURE/CARTRIDGE_DMA_AND_AUDIO_TIMING_VIEWS.H"
#include "COMMON/BOOT_MEMORY_AND_THREAD_BOUNDARIES.H"
#include "TYPES.H"
#include "TYPES.H"
#include "COMMON/CARTRIDGEREADWORKER.H"
#include "n64c_guest_al.h"
#include "COMMON/NODERECAT1C.H"
#include "n64c_guest_os.h"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "RENDER/GETPACKSECTION.H"
#include "ENGINE/AUDIO/AUDIOWORLD.H"
#include "DEFS/DEFS.H"
#include "COMMON/AUDIO_CONTEXT.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/ALAUXBUS_S.H"
#include "COMMON/AUDIO_INITIALIZE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/OBJRECAT4V6.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LISTNODE.H"
#include "SYSTEM/DEFS.H"
#include "COMMON/OS_TIMER_INTERRUPT_INTERNALS.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/SELF.H"

/* 80256220_14.CPP */
/* Returns the physical address of a cached copy of a data block: finds the cache entry keyed by the
 * block's address and refreshes the copy (and flushes it from the data cache) when the size changed;
 * otherwise reuses a free entry or allocates and links a new 0x90-byte one, copies the block into it and
 * marks it in use. */



extern void Sound_LoadSoundAndSequenceTables(GameAudioContext *ctx);

extern void *rw_audio_heap_alloc(const char *, s32, ALHeap *, s32, s32);
/* The native bank answers (code/audio/s_game_players.c): guest words, 0 where the bank holds none. */
extern u32 rw_audio_control_word(u32);
extern uintptr_t rw_audio_control_font(void);
extern uintptr_t rw_audio_control_file(u32);
#line 45

/* Returns the physical address of a ROM offset through the 0x300-byte ROM window cache: a cached window
 * covering the offset and length is stamped with the current frame; otherwise a free window node is
 * linked in address order (or at the head), aligned to an even start, stamped, counted, filled from ROM
 * through Cartridge_SubmitReadChunks and its buffer address returned with the odd byte added back. */

extern struct CartridgeReadWorker g_cartridgeReadWorker;
#define g_cartridgeReadWorker STORAGE_VIEW(g_cartridgeReadWorker, char)

extern void Cartridge_SubmitReadChunks(void *, u32, s32, void *, void *, s32, s32);
#line 54

void Sound_RetireCompletedSampleWindows(void) {
    u32 i;
    OSMesg value;
#line 58
    Window *node;
    Window *next;

    value = 0;
    for (i = 0; i < g_audioDmaPendingReadCount; i++) {
        osRecvMesg(&g_audioDmaCompletionQueue, &value, 1);
    }

    node = ((Window *)(g_audioDmaUsedWindowHead[0]));
    if (node != 0) {
        do {
            next = ((Window *)(node->next));
#line 70
            if (node->frame + 1 < g_audioTaskFrameIndex) {
                if (((Window *)(g_audioDmaUsedWindowHead[0])) == node) {
                    ((g_audioDmaUsedWindowHead[0]) = (next));
                }
                rw_audio_unlink((ListLink *)node);
                if (((Window *)(g_audioDmaUsedWindowHead[1])) != 0) {
                    rw_audio_link(node, (void **)((Window *)(g_audioDmaUsedWindowHead[1])));
                } else {
                    ((g_audioDmaUsedWindowHead[1]) = (node));
                    ((node->next) = (void *)(0));
#line 80
                    ((node->prev) = (void *)(0));
#line 81
                }
            }
            node = next;
        } while (node != 0);
    }

    g_audioDmaPendingReadCount = 0;
    g_audioTaskFrameIndex++;
}

void *Sound_GetCachedAudioBlockAddress(void *block, s32 size) {
    CacheEntry *entry;
    CacheEntry *unused;

    unused = 0;
    for (entry = ((CacheEntry *)(g_audioCacheCountdownHead)); entry != 0; entry = ((CacheEntry *)(entry->next))) {
#line 97
        if (((void *)(entry->key))== block) {
#line 98
            entry->state = 3;
            if (entry->size != size) {
                entry->size = size;
                native_copy_bytes(entry->data, block, size);
            }
            return entry->data;
#line 105
        }
        if (entry->state == 0) {
            unused = entry;
        }
    }
    if (unused == 0) {
        unused = rw_audio_heap_alloc(0, 0, ((void *)(g_audioHeap)), 1, sizeof(*unused));
        if (!unused) return 0;
#line 112
        ((unused->next) = (((CacheEntry *)(g_audioCacheCountdownHead))));
#line 113
        ((g_audioCacheCountdownHead) = (unused));
        g_audioCacheEntryAllocCount++;
    }
    ((unused->key) = (block));
#line 117
    unused->state = 3;
    unused->size = size;
    native_copy_bytes(unused->data, block, size);
    return unused->data;
#line 121
}

void *Sound_GetSampleDmaWindowAddress(s32 offset, s32 length) {
    Window *window;
    Window *after;
    Window **pool;
    u32 address;
    s32 end;
    s32 top;
    s32 odd;
    s32 word;

    after = 0;
    address = offset + g_audioSampleRomBase;
    end = address + length;
    for (window = ((Window *)(g_audioDmaState.firstUsed)); window != 0; window = ((Window *)(window->next))) {
#line 137
        top = window->base + 0x300;
        word = window->base;
        if (address < word) {
            break;
        }
        after = window;
        if (top >= end) {
            window->frame = g_audioTaskFrameIndex;
            u8 *buffer = ((void *)(uintptr_t)(window->buffer));
            return buffer ? buffer + (address - window->base) : 0;
#line 146
        }
    }
    window = ((Window *)(g_audioDmaState.firstFree));
    g_audioDmaState.firstFree = window->next;
    rw_audio_unlink((ListLink *)window);
    if (after != 0) {
        rw_audio_link(window, (void **)after);
    } else if (((uintptr_t)(g_audioDmaState.firstUsed)) != 0) {
        after = ((Window *)(g_audioDmaState.firstUsed));
        ((g_audioDmaState.firstUsed) = (window));
        ((window->next) = (after));
        ((window->prev) = (void *)(0));
        ((after->prev) = (window));
    } else {
        ((g_audioDmaState.firstUsed) = (window));
        ((window->next) = (void *)(0));
        ((window->prev) = (void *)(0));
    }
#line 164
    odd = address & 1;
    address -= odd;
    window->base = address;
    window->frame = g_audioTaskFrameIndex;
    {
        void *buffer = ((void *)(uintptr_t)(window->buffer));
        if (!buffer) return 0;
        g_audioDmaPendingReadCount++;
        Cartridge_SubmitReadChunks(&g_cartridgeReadWorker, address, 768, buffer, &g_audioDmaCompletionQueue, 0, 1);
        return (u8 *)buffer + odd;
    }
#line 173
}

extern void *g_audioContextHeapBuffer;
extern int g_audioContextHeapBytes;
extern float g_soundContextVolumePercentScale, g_soundContextInitialPlaybackScale;
typedef struct AudioBankHeader {
    s32 reserved0;
    s32 table;
    s32 reserved8;
    void *bankFile;
} AudioBankHeader;
extern void Mutex_InitializeQueueLock(MenuRules *lock);
extern void rw_audio_start_worker(ALSynConfig *, s32, AudioInitializeTiming *);
extern void rw_audio_snd_new(void *, void *);
extern void Audio_InitializeMusicPlayer(Track *, GameAudioContext *);
extern void AudioWorld_InitializePendingSoundPool(ChannelSet *set, void *owner);
extern void Audio_InitializeVoicePool(GameAudioContext *ctx);
extern void Audio_InitializeDialogPlayer(struct DialogGroupPlayer *record, void *resource);
extern s32 g_audioWorkerThreadPriority;
extern s32 g_audioFxConfigParams;
#include "SCENE/CACHE_REQUESTRESOURCE.H"

/* Both banks remain pinned for the lifetime of the audio context. */
static void *Sound_LoadBank(s32 size, u32 source)
{
    void **bank = Cache_RequestResource(0, source, source, size, 16, 0, 0, "Audio bank", 1);
    if (!bank || !*bank) __builtin_trap();
    return *bank;
}
static inline void LockEnter(MenuRules *lock) {
    if (++lock->locked != 1) {
        osRecvMesg(lock, 0, 1);
    } else {
    }
}
static inline void LockLeave(MenuRules *lock) {
    if (--lock->locked != 0) {
        osSendMesg(lock, 0, 1);
    } else {
    }
}

/* Initialises the audio context: creates and takes its lock, sets up the frame heap and the synthesizer,
 * loads the sound bank and sorts the first instrument sounds by address, creates the sound player, clears the
 * voice handles and seeds the mix volumes from the saved settings bytes, then releases the lock. */
void Sound_InitializeContext(GameAudioContext *ctx) {
    ALSynConfig config;
    AudioInitializeTiming timing;
    AudioBankHeader *loaded;
    ALInstrument *instrument;
    ALSound_s *swap;
#line 222
    s32 size;
    s32 j, i;
    s32 n;

    Mutex_InitializeQueueLock(&ctx->lock);
    LockEnter(&ctx->lock);
    ctx->soundState = 0;
    rw_audio_heap_init(ctx->frames, ((u8 *)(g_audioContextHeapBuffer)), g_audioContextHeapBytes);
    config.maxVVoices = 37;
    config.maxPVoices = 37;
    config.maxUpdates = 256;
    config.fxType = 6;
    ((config.params) = (&g_audioFxConfigParams));
#line 235
    timing.frequency = 22050;
    timing.frameTime = 1;
    ((config.dmaproc) = (void *)(0));
#line 238
    ((config.heap) = (ctx->frames));
#line 239
    timing.samples = 2048;
    rw_audio_start_worker(&config, g_audioWorkerThreadPriority, &timing);
    g_audioSampleRomBase = Defs_ReadResourceWord(8);
    size = Defs_ReadResourceWord(4) - Defs_ReadResourceWord(0);
    loaded = Sound_LoadBank(size, Defs_ReadResourceWord(0));
#ifdef RAGE_NATIVE_RELEASE_AUDIO
    {
        extern void S_AudioRegisterControl(const void *, int);
        S_AudioRegisterControl(loaded, size);
    }
#endif
    ctx->panel.sequenceTable = (void *)rw_audio_control_file(1);
    ((ctx->resource) = (void *)(rw_audio_control_file(3)));
#line 252
    ((ctx->font) = (void *)(rw_audio_control_font()));
#line 253
    Sound_LoadSoundAndSequenceTables(ctx);
    Audio_InitializeMusicPlayer(&ctx->panel, ctx);
    (void)instrument;
    (void)swap;
    (void)i;
    (void)j;
#line 265
    ctx->maximumSoundCount = 17;
    ctx->eventCount = 192;
    ((ctx->soundHeap) = (ctx->frames));
#line 268
    rw_audio_snd_new(ctx->list, &ctx->maximumSoundCount);
    {
        s16 noHandle = -1;

        for (n = 15; n >= 0; n--) {
            ctx->handles[n] = noHandle;
        }
    }
    ctx->selectedHandle = -1;
    ctx->selectedSound = -1;
    ctx->soundCounter = 0;
    ctx->frame = 0;
    ((ctx->selectedEntry) = (void *)(0));
#line 281
    ctx->randomPan = 64;
    ((ctx->listenerCamera) = (void *)(0));
#line 283
    ctx->dialogEnabled = 0;
    ctx->effectMixOffset = 0;
    AudioWorld_InitializePendingSoundPool(ctx->view, ctx);
    Audio_InitializeVoicePool(ctx);
#line 287
    ctx->red = g_gameSettings.volume[1] * g_soundContextVolumePercentScale;
    ctx->green = g_gameSettings.volume[0] * g_soundContextVolumePercentScale;
    ctx->blue = g_gameSettings.volume[2] * g_soundContextVolumePercentScale;
    ctx->voiceMixValue = 0;
    ctx->spatialPanMode = g_gameSettings.stereo;
    ctx->spatialAudioEnabled = 1;
    ctx->alpha = g_soundContextInitialPlaybackScale;
    Audio_InitializeDialogPlayer(ctx->dialog, ctx);
#line 295
    g_audioContextInitialized = 1;
    LockLeave(&ctx->lock);
}

void Sound_LoadSoundAndSequenceTables(GameAudioContext *ctx) {
    s32 total;
    s32 *index;
    s32 *rest;
    s32 *tables;
    s32 *names;
    s32 *refs;
    s32 *sounds;
    s32 *seq;
    s32 *group;
    void *section;

    total = Defs_ReadResourceWord(20) - Defs_ReadResourceWord(16);
    ((ctx->soundData) = (Sound_LoadBank(total, Defs_ReadResourceWord(16))));
#line 313
    section = GetPackSection(((void *)(ctx->soundData)), 0);
#line 314
    GetPackSection(((void *)(ctx->soundData)), 1);
#line 315
    tables = GetPackSection(section, 0);
    names = GetPackSection(section, 1);
    index = GetPackSection(section, 2);
    ((ctx->instrumentIndex) = (index));
#line 319
    ctx->instrumentCount = *index;
    ((ctx->instrumentData) = (tables + 2));
#line 321
    ((ctx->envelopeData) = (names + 2));
#line 322
    rest = GetPackSection(section, 3);
    refs = GetPackSection(section, 4);
    sounds = GetPackSection(section, 5);
    ctx->tableCount2B7C = rest[1];
    ((ctx->table2B70) = (rest + 2));
#line 327
    ctx->tableCount2B80 = refs[1];
    ((ctx->table2B74) = (refs + 2));
#line 329
    ctx->tableCount2B84 = sounds[1];
    ((ctx->table2B78) = (sounds + 2));
#line 331
    group = GetPackSection(((void *)(ctx->soundData)), 1);
#line 332
    seq = GetPackSection(group, 0);
    ((ctx->sequenceData) = (seq + 2));
#line 334
    ctx->sequenceCount = seq[1];
    ((ctx->sequenceIndex) = (GetPackSection(group, 1)));
#line 336
}

/* Refreshes the voice playing sound id: an unknown id returns -1, slot 16 is handed to the spatial voice
 * update with the passed-through position, a finished voice is flagged and the selection cleared; otherwise
 * pitch, volume, pan and gain are pushed to the player. The not-found path has a dead conditional store:
 * flow deletes it but its label stays until jump2, so the -1 return value is hoisted above the test. */
/* The voice mix block at +0x10 of each Voice (Channel_InitializeVoiceMix views it the same way). */
typedef struct VoiceMix {
    s32 frame, reserved4;
    s32 left, right;
    s16 volume;
    u8 reserved12[2];
    s32 pitch;
    s16 pan; /* Written as a native halfword by the voice initializers. */
    u8 reserved1A[2];
    f32 attenuation;
} VoiceMix;
/* The mix block keeps the pitch as a float's bits. A 64 bit host passes a float in a float register and an integer
 * in an integer register, so the player gets the float itself there. */
extern void rw_audio_snd_pitch(void *, f32);
static inline f32 voiceMixPitch(const VoiceMix *mix) {
    f32 pitch;
    __builtin_memcpy(&pitch, &mix->pitch, sizeof(pitch));
    return pitch;
}
extern void rw_audio_snd_fx(void *, u8);
extern void rw_audio_snd_pan(void *, u8);
extern void rw_audio_snd_vol(void *, s16);
static inline s32 findVoiceById(GameAudioContext *context, s32 id) {
    s32 i;
    Voice *voice = context->voices;
    for (i = 0; i < 17; i++, voice++) {
        if (voice->secondaryKey == id) {
            return i;
        }
    }
    return -1;
}
s32 Sound_UpdateSoundSlot(GameAudioContext *context, s32 id, s32 unused, CVector3 *position) {
    s16 index;
    VoiceMix *mix;
    ALSndPlayer *player;
    f32 gain;
    if (id == -1) {
        return -1;
    }
    index = findVoiceById(context, id);
    if (index == -1) {
        if (id != 0) {
            mix = 0;
        }
        return -1;
    }
    if (index == 16) {
        AudioWorld_StartSpatialVoice((AudioSpatialVoiceManagerView *)context->view, index, id, position);
        return -1;
    }
    mix = (VoiceMix *)context->voices[index].reserved10;
    player = context->list;
    if (mix->left == 0 && !(context->voices[index].flags & 4)) {
        context->voices[index].flags |= 8;
        context->selectedHandle = -1;
        return 0;
    }
    if (!Audio_GetVoiceSoundState((AudioVoiceSoundSlotView *)context->menu, index)) {
        rw_audio_snd_pitch(player, voiceMixPitch(mix));
        rw_audio_snd_fx(player, (mix->volume + context->effectMixOffset < 128) ? (u8)mix->volume + (u8)context->effectMixOffset : 127);
        rw_audio_snd_pan(player, (u8)mix->pan);
        if (context->voices[index].flags & 0x200) {
            gain = context->blue;
        } else {
            gain = context->red;
            if (context->voices[index].musicGainScalingEnabled && context->dialogEnabled) {
                gain *= 0.5f;
            }
        }
        rw_audio_snd_vol(player, (s16)(s32)((f32)mix->left * gain * mix->attenuation));
        if (!context->voices[index].pending) {
            Audio_PlayVoiceSound((AudioVoiceSoundSlotView *)context->menu, index);
        }
    }
    context->selectedHandle = -1;
    return 0;
}

/* 80256220_15.CPP */
/* Stops every voice playing a sound id while holding the manager's recursive lock at 0x110: tells
 * AudioWorld_RecyclePendingSoundsByIdentifier about the id, then for each of the 17 voice records whose sound matches it counts the voice
 * and either resets the spare record 16 or clears the voice's pending flag and stops its channel through
 * Audio_StopVoiceSlot when it has a handle; returns the number of voices found (0 for id -1). Lock handling
 * adapted from Audio_StopAudioBySecondaryValue; the voice records are addressed by offset from the manager.
 */

extern void Audio_StopVoiceSlot(GameAudioContext *context, s16 slotIndex);

s32 Sound_StopSoundsByIdentifier(void *context, s32 id) {
    void *contextLock;
    void *channelSet;
    s32 lockClaimCount;
    s32 found;
    s32 i;
    Voice *voice;

    found = 0;
    if (id == -1) {
        return found;
    }
    contextLock = &((GameAudioContext *)(context))->lock;
    lockClaimCount = ((MenuRules *)(contextLock))->locked + 1;
    ((MenuRules *)(contextLock))->locked = lockClaimCount;
    if (lockClaimCount != 1) {
        osRecvMesg(contextLock, 0, 1);
        channelSet = &((GameAudioContext *)(context))->view[0];
    } else {
        channelSet = &((GameAudioContext *)(context))->view[0];
    }
    AudioWorld_RecyclePendingSoundsByIdentifier(channelSet, id);
    for (i = 0; i < 17; i++) {
        if (((GameAudioContext *)context)->voices[i].sound == id) {
            found++;
            voice = &((GameAudioContext *)context)->voices[i];
            if (i == 16) {
                voice->sound = -1;
                voice->priority = 0;
                voice->channel = -1;
                voice->secondaryKey = -1;
                voice->primaryKey = -1;
            } else {
                if (voice->pending > 0) {
                    voice->pending = 0;
                    voice->flags &= ~0x10;
                }
                if ((&((AudioVoiceContextView *)context)->slots)[0].ids[i] != -1) {
                    Audio_StopVoiceSlot(context, i);
#line 468
                }
            }
        }
    }
    contextLock = &((GameAudioContext *)(context))->lock;
    lockClaimCount = ((MenuRules *)(contextLock))->locked - 1;
    ((MenuRules *)(contextLock))->locked = lockClaimCount;
    if (lockClaimCount != 0) {
        osSendMesg(contextLock, 0, 1);
    } else {
    }
    return found;
}

extern void *Gsky_FindNearestCamera(MenuMatchGlobals *, CVector3 *);
extern s32 Audio_HasVoiceWithKey(void *, s32);
extern f32 Audio_ComputeDistanceAttenuation(CVector3 *, void *);
extern s32 Audio_FindVoiceByKeyPair(void *, s32, s32);
extern s32 AudioWorld_QueuePrioritizedSound(void *, Item57BD4 *, CVector3 *, s32, s32);

extern void *Channel_StartNoteVoice(void *, Item57BD4 *, s32, s32);
extern void Audio_SetVoicePositionTracking(void *, CVector3 *, void *);

extern void Audio_InitializeVoiceParameters(void *, Item57BD4 *, s32);

s32 Sound_StartSoundRecord(void *context, Item57BD4 *soundRecord, CVector3 *position, s32 playbackValue,
                  s32 voiceUserData, s32 extra, void *trackedPosition) {
    void *node;

    ((((GameAudioContext *)(context))->listenerCamera) = (Gsky_FindNearestCamera(&g_frontendScreenStatus, position)));
#line 501
    if (soundRecord->flags & 1) {
        if (Audio_HasVoiceWithKey(&((GameAudioContext *)(context))->menu[0], ((GameAudioContext *)(context))->selectedSound) != 0) {
            return -1;
        }
        if (Audio_ComputeDistanceAttenuation(position, &((struct GameplayCamera *)(((GameAudioContext *)context)->listenerCamera))->position) == 0.0f) {
#line 506
            return -1;
        }
    }
    if ((soundRecord->flags & 0x1000) && ((GameAudioContext *)(context))->selectedOwner != -1) {
        if (Audio_FindVoiceByKeyPair(&((GameAudioContext *)(context))->menu[0], ((GameAudioContext *)(context))->selectedSound,
                         ((GameAudioContext *)(context))->selectedOwner) != -1) {
            return -1;
        }
    }
    if (soundRecord->priority != 0) {
        return AudioWorld_QueuePrioritizedSound(&((GameAudioContext *)(context))->view[0], soundRecord, position, playbackValue, extra);
    }
    if (soundRecord->flags & 0x40) {
        Audio_ReleaseMatchingExclusiveVoice(&((GameAudioContext *)(context))->menu[0], ((GameAudioContext *)(context))->selectedSound, soundRecord->exclusiveKey);
    }
    node = Channel_StartNoteVoice(&((GameAudioContext *)(context))->menu[0], soundRecord, playbackValue, voiceUserData);
    if (node == 0) {
        return -1;
    }
    Audio_SetVoicePositionTracking(node, position, trackedPosition);
    Audio_SetVoiceTrackId(node, ((GameAudioContext *)(context))->selectedSound);
    Audio_InitializeVoiceParameters(node, soundRecord, extra);

    {
        char *queue = &((GameAudioContext *)(context))->lock;
        s32 count = ((MenuRules *)(queue))->locked + 1;
        ((MenuRules *)(queue))->locked = count;
        if (count != 1) {
            osRecvMesg(queue, 0, 1);
        } else {
        }
    }
    Sound_UpdateSoundSlot(context, ((Voice *)node)->soundHandleIndex, 0, position);
#line 542
    {
        char *queue = &((GameAudioContext *)(context))->lock;
        s32 count = ((MenuRules *)(queue))->locked - 1;
        ((MenuRules *)(queue))->locked = count;
        if (count != 0) {
            osSendMesg(queue, 0, 1);
        } else {
        }
    }
    return 0;
}

static inline void soundAcquireLock(MenuRules *lock) {
    s32 held = lock->locked + 1;
    lock->locked = held;
    if (held != 1) {
        osRecvMesg((OSMesgQueue *)lock, 0, 1);
    } else {
    }
}

static inline void soundReleaseLock(MenuRules *lock) {
    s32 held = lock->locked - 1;
    lock->locked = held;
    if (held != 0) {
        osSendMesg((OSMesgQueue *)lock, 0, 1);
    } else {
    }
}

typedef struct SoundVoiceGroup {
    s32 stride;
    u32 count;
} SoundVoiceGroup;

/* The definition range is inclusive; weights are signed 32-bit entries. */
static inline s32 selectSoundVariant(GameAudioContext *context, s32 sound, s16 avoidPrevious) {
    s32 first;
    s32 last;
    s32 total;
    s32 index;
    s32 i;
    s32 threshold;
    total = 0;
    if (context->instrumentCount != 0) {
        if (!Defs_FindSortedGroupRange(((u32 *)(context->instrumentData)), context->instrumentCount, (s16)sound, &first, &last)) {
#line 597
            return -1;
        }
        index = first;
        if (index != last) {
            for (i = first; i <= last; i++) {
                total += ((s32 *)(context->envelopeData))[i] * 10;
#line 603
            }
            threshold = Graphu64_NextRandom() % total;
            total = 0;
            for (index = first; index < last; index++) {
                total += ((s32 *)(context->envelopeData))[index] * 10;
#line 608
                if (total >= threshold) {
                    break;
                }
            }
            if (avoidPrevious && index == context->lastInstrument) {
                if (index == last) {
                    index--;
                } else {
                    index++;
                }
            }
        }
        return index;
    }
    return -1;
}
static inline s32 soundVoiceLimitReached(GameAudioContext *context, s32 sound) {
    s32 count;
    s32 i;
    if (context->selectedHandle != -1) {
        return 1;
    }
    count = 0;
    if (sound < 256) {
        for (i = 0; i < 17; i++) {
            if (context->voices[i].soundId == sound) {
                count++;
            }
        }
        if (count >= 6) {
            return 1;
        }
    }
    return 0;
}

/* Plays sound-bank entry `sound` at `position`: refuses while a handle is selected or when six voices
 * already play the same sound effect, picks a weighted random variant of the entry (sound effects below
 * 0x100 avoid repeating the previous variant and get a random pan), records the entry, sound and owner as
 * the current selection, hands out a play id under the recursive lock and starts every voice record of the
 * variant; returns the play id, or -1 when nothing was started. */
s32 Sound_PlaySoundAtPosition(GameAudioContext *context, s32 sound, CVector3 position, void *trackedPosition, s32 owner) {
    SoundVoiceGroup *group;
    u32 count;
    u32 i;
    s32 index;
    s32 playId;

    if (soundVoiceLimitReached(context, sound)) {
        return -1;
    }
    if (sound < 256) {
        index = selectSoundVariant(context, sound, context->lastInstrument);
        context->randomPan = (s32)Graphu64_RandomFloat(127.0f);
    } else {
        index = selectSoundVariant(context, sound, 0);
    }
    if (index != -1) {
        ((context->selectedEntry) = (GetPackSection(GetPackSection(((void *)(context->instrumentIndex)), (s16)index), 0)));
#line 667
        context->selectedSound = sound;
        context->selectedOwner = owner;
        group = GetPackSection(GetPackSection(((void *)(context->instrumentIndex)), (s16)index), 1);
#line 670
        count = group->count;
        if (count != 0) {
            soundAcquireLock(&context->lock);
            playId = ++context->playIdCounter;
            soundReleaseLock(&context->lock);
            if (sound < 256) {
                context->lastInstrument = index;
            }
        } else {
            playId = -1;
        }
        for (i = 0; i < count; i++) {
            Sound_StartSoundRecord(context, (Item57BD4 *)((u8 *)(group + 1) + i * group->stride), &position, index,
                                     playId, 0, trackedPosition);
        }
        context->selectedOwner = -1;
        return playId;
    }
    return -1;
}

/* Starts a sound-bank entry: looks up the entry's record in the bank table at 0x2B4C, resets the current
 * selection (0x2B88/0x2B8C/0x2B90), takes the recursive lock at 0x110 to hand out a new play id (counter
 * at 0x10C), then starts every voice record of the entry through Sound_StartSoundRecord at the given position;
 * returns the play id, or -1 for an out-of-range index or an empty entry. */
s32 Sound_PlayInstrumentAtPosition(GameAudioContext *self, s32 index, CVector3 position, void *trackedPosition) {
    SoundVoiceGroup *group;
    u32 count;
    u32 i;
    s32 playId;
    if (index >= self->instrumentCount) {
        return -1;
    }
    ((self->selectedEntry) = (GetPackSection(GetPackSection(((void *)(self->instrumentIndex)), (s16)index), 0)));
#line 704
    self->selectedSound = 256;
    self->selectedOwner = -1;
    group = GetPackSection(GetPackSection(((void *)(self->instrumentIndex)), (s16)index), 1);
#line 707
    count = group->count;
    if (count != 0) {
        soundAcquireLock(&self->lock);
        playId = ++self->playIdCounter;
        soundReleaseLock(&self->lock);
    } else {
        playId = -1;
    }
    for (i = 0; i < count; i++) {
        Sound_StartSoundRecord(self, (Item57BD4 *)((u8 *)(group + 1) + i * group->stride), &position, index, playId, 0, trackedPosition);
    }
    return playId;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
