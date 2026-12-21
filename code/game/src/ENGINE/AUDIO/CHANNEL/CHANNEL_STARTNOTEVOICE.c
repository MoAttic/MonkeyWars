#include <stddef.h>
#include "COMMON/AUDIO_CONTEXT.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/OBJRECAT4V6.H"
#include "AUDIO/VOICE_AND_SPATIAL_SOURCE_VIEWS.H"
#include "COMMON/ALBANK_S.H"
#include "TYPES.H"
#include "AUDIO/EXTERNS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

/* Updates a playing view each frame: records the result of Gsky_FindNearestCamera_ChannelStartnotevoice for its position in the context, selects its channel and checks whether it still plays; a view past its end, finished once, or whose track changed is marked done, and a done view that still plays is stopped once per frame and loses its handle; a stopped view first waits out its hold count, then is released with its slot and state cleared unless it is fading, while a playing view copies its tracked position and runs its three per-frame updates. The first channel selection matches as an inline helper returning the channel. */









#include "COMMON/MENU_MATCH_GLOBALS.H"
struct ALSndPlayer;
extern void rw_audio_snd_priority(struct ALSndPlayer *player, short index, unsigned char value);
#include "TEXTURE/SOUND_UPDATEAUDIOCONTEXT.H"
#include "COMMON/LISTNODE.H"


extern void *Gsky_FindNearestCamera(MenuMatchGlobals *menuMatchGlobals, CVector3 *zero);
extern void rw_audio_snd_play(char *);
extern void rw_audio_snd_dealloc(char *, short);
extern void Channel_UpdateVoiceVolume(ViewChannelUpdateVoicePlayback *);
extern void Channel_UpdateVoicePan(ViewChannelUpdateVoicePlayback *);
extern void Channel_UpdateVoicePitch(ViewChannelUpdateVoicePlayback *);




static inline char *selectChannel(GameAudioContext *context, s32 slot) {
    rw_audio_snd_select((char *)context->list, context->handles[slot]);
    return (char *)context->list;
}

void Channel_UpdateVoicePlayback(ViewChannelUpdateVoicePlayback *view) {
    char *channel;
    GameAudioContext *context;

    s32 playing;

    ((GameAudioContext *)view->context)->listenerCamera = Gsky_FindNearestCamera(&g_frontendScreenStatus, (CVector3 *)&view->position);
#line 50
    playing = rw_audio_snd_state(selectChannel(((GameAudioContext *)(view->context)), view->slot));
#line 51
    if (view->time <= g_voicePlaybackTimeThreshold || ((view->flags & 4) && view->finished == 0)) {
        view->done = 1;
    }
    if (view->followTrack != 0 && ((struct GameAudioContext *)(view->context))->track != view->trackId) {
#line 55
        view->done = 1;
    }
    if (playing != 0) {
        if (view->done != 0) {
            view->done = 1;
            ((view->tracked) = (void *)(0));
#line 61
            context = ((GameAudioContext *)(view->context));
#line 62
            if (view->frame != context->frame) {
                channel = (char *)context->list;
                rw_audio_snd_select(channel, context->handles[view->slot]);
                if (rw_audio_snd_state(channel) != 0) {
                    rw_audio_snd_stop(channel);
                }
                view->handle = -1;
            }
            return;
        }
    } else if (view->hold > 0) {
        view->hold--;
        view->flags |= 0x10;
        return;
    }
    if ((view->flags & 0x18) == 0x10) {
        rw_audio_snd_play((char *)((GameAudioContext *)view->context)->list);
#line 79
        return;
    }
    if (playing == 0) {
        context = ((GameAudioContext *)(view->context));
#line 83

        rw_audio_snd_dealloc((char *)context->list, context->handles[view->slot]);
        context->handles[view->slot] = -1;
        view->reserved38 = 0;
        view->reservedC = -1;
        view->reserved8 = -1;
        view->trackId = -1;
        view->reserved3A = -1;
        view->reservedB4 = -1;
        return;
    }
    if (((uintptr_t)(view->tracked))!= 0) {
#line 95
        view->position = *((Triple *)(view->tracked));
#line 96
    }
    Channel_UpdateVoiceVolume(view);
    Channel_UpdateVoicePan(view);
    Channel_UpdateVoicePitch(view);
}

/* Picks the voice slot for a new sound of the given priority: the first of the sixteen slots with no sound, else the
 * lowest-priority voice below the new priority (priority 100 voices are never taken). A taken voice is released and the
 * call returns 16 (the spare voice) when that one is free, else -1. -1 also when no voice is low enough. */
extern void Audio_StopVoiceSlot(GameAudioContext *, s16);

s16 Channel_SelectVoiceSlot(RecordD90 *record, s32 variant, s32 count, s16 priority, s32 unused) {
    GameAudioContext *context = record->header;
    s32 best = priority;
    s32 selected = -1;
    for (s32 i = 0; i < 16; ++i) {
        if (context->handles[i] == -1) return i;
        s32 current = context->voices[i].priority;
        if (current < priority && best >= current && current != 100) {
            best = current;
            selected = i;
        }
    }
    if (selected == -1) return -1;
    Audio_StopVoiceSlot(context, selected);
    return context->voices[16].secondaryKey == -1 ? 16 : -1;
}



/* The native bank answers (code/audio/s_game_players.c): the first instrument's sound count, and the n-th sound
 * of it in address order, as guest words; 0 where the bank holds none. */
extern s32 rw_audio_control_sound_count(uintptr_t);
extern uintptr_t rw_audio_control_sound(uintptr_t, s32);

typedef struct SoundVoiceParameters {
    s32 effect;
    char pad4[4];
    s32 reach;
    s32 reachCopy;
    s16 pitchOffset;
    char pad12[2];
    s32 zero24;
    s16 pan;
    char pad1A[0xA];
    f32 gain;
    s16 priority;
    s16 note;
    s16 variant;
    char pad2E[0x12];
    void *zero50;
    u8 mode;
} SoundVoiceParameters;
typedef struct SoundVoice {
    char pad0[4];
    s32 userData;
    s32 slot;
    s32 serial;
    SoundVoiceParameters parameters;
    char pad60[0x44];
    s32 noteLength;
    s32 noteWord;
    s32 f_A8;
    s32 zeroAC;
    void *context;
    s32 f_B4;
    f32 f_B8;
    s32 flagBC;
    s32 f_C0;
    s32 flagC4;
    f32 volumeScale;
} SoundVoice;
typedef struct SoundPlayer {
    void *engine;
} SoundPlayer;
extern s32 g_noteVoicePrimaryKeyTable[];
extern s32 g_noteVoiceSecondaryKeyTable[];
extern s32 SoundInfo_GetPriority(void *);
extern s32 SoundInfo_GetMode(void *);
extern unsigned int SoundInfo_GetPan(void *);
extern unsigned short SoundInfo_GetFlags(void *);
extern s16 rw_audio_snd_alloc(void *, void *);
/* Starts a note on a free voice: picks the voice with Channel_SelectVoiceSlot, asks the sound set for its sample, and
 * fills in the voice record (volume, pan, pitch, which categories its effect belongs to). Returns the voice, or
 * 0 when the note's set is too small, the chance roll fails, or no voice or sample is available. */
SoundVoice *Channel_StartNoteVoice(SoundPlayer *player, SoundDescriptor *note, s32 variant, s32 userData) {
    GameAudioContext *engine;
    SoundVoice *voice;
    s16 *slots;
    s16 index;
    s16 slot;
    s16 priority;
    s32 count;
    s32 roll;
    s32 i;
    f32 pitch;
    u32 pitchByte;
    s8 notePitch;

    SoundVoiceParameters *parameters;
    char *pool;

    count = SoundInfo_GetGroup(note);
    priority = (s8)SoundInfo_GetPriority(note);
    engine = ((GameAudioContext *)(player->engine));
    slots = engine->handles;
    if (rw_audio_control_sound_count(((uintptr_t)(engine->font))) < count) {
#line 245
        return 0;
    }
    Sound_AcquireContextLock((s32 *)engine);
    if ((s8)SoundInfo_GetMode(note) != 100) {
        roll = Graphu64_NextRandomValue();
        roll %= 100;
        roll = roll < (s8)SoundInfo_GetMode(note);
        if (!roll) {
            goto fail;
        }
    }
    index = Channel_SelectVoiceSlot((RecordD90 *)player, (s16)variant, count, priority, (s16)SoundInfo_GetFlags(note));
    if (index == -1) {
        goto fail;
    }
    _Static_assert(offsetof(SoundVoice, parameters.zero50) == offsetof(Voice, tracked), "voice tracking");
    _Static_assert(offsetof(SoundVoice, context) == offsetof(Voice, context), "voice context");
    _Static_assert(offsetof(SoundVoice, f_A8) == offsetof(Voice, soundId), "voice sound id");
    _Static_assert(sizeof(SoundVoice) == sizeof(Voice), "note voice stride");
    voice = (SoundVoice *)&engine->voices[index];
    if (index == 16) {
        voice->userData = userData;
        voice->serial = engine->soundCounter++;
        voice->slot = 99;
    } else {
        engine->selectedHandle = index;
        pool = (char *)engine->list;
        slot = rw_audio_snd_alloc(pool, (void *)rw_audio_control_sound(((uintptr_t)(engine->font)), count));
#line 270
        slots[index] = slot;
        if (slot == -1) {
            voice->serial = -1;
            voice->slot = -1;
            voice->parameters.priority = 0;
            engine->selectedHandle = -1;
fail:
            Sound_ReleaseContextLock((s32 *)((GameAudioContext *)(player->engine)));
            return 0;
        }
        pitch = (f32)priority * 1.27f;
        ++engine->allocatedSounds;
        voice->userData = userData;
        voice->serial = engine->soundCounter++;
        voice->slot = slots[index];
        voice->noteLength = note->sample;
        pitchByte = (u32)pitch;
        rw_audio_snd_priority(pool, slots[index], pitchByte & 0xFF);
    }
    voice->f_A8 = engine->selectedSound;
    voice->f_C0 = engine->spatialPanMode;
    voice->flagBC = 0;
    for (i = 0; i < 4; i++) {
        if (voice->f_A8 == g_noteVoicePrimaryKeyTable[i]) {
            voice->flagBC = 1;
            break;
        }
    }
    voice->flagC4 = 1;
    for (i = 0; i < 6; i++) {
        if (voice->f_A8 == g_noteVoiceSecondaryKeyTable[i]) {
            voice->flagC4 = 0;
            break;
        }
    }
    voice->f_B4 = engine->selectedOwner;
    voice->zeroAC = 0;
    voice->f_B8 = engine->alpha;
    parameters = &voice->parameters;
    parameters->priority = priority;
    parameters->reachCopy = 32000;
    parameters->reach = 32000;
    parameters->zero24 = 0;
    notePitch = note->pitch;
    parameters->pan = 64;
    parameters->note = count;
    parameters->variant = variant;
    parameters->pitchOffset = notePitch;
    voice->parameters.effect = engine->frame;
    parameters->gain = 1.0f;
    parameters->mode = SoundInfo_GetPan(note);
    voice->noteWord = (s16)SoundInfo_GetFlags(note);
    parameters->zero50 = 0;
    Sound_ReleaseContextLock((s32 *)((GameAudioContext *)(player->engine)));
    return voice;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
