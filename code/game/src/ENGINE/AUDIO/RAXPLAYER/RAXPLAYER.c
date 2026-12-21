#include "COMMON/AUDIO_CONTEXT.H"
#include "include_asm.h"
#include "COMMON/EXTERNS.H"
#include "COMMON/LLDIVRESULT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "AUDIO/SONG_PLAYER_VIEWS.H"
#include "COMMON/AUDIO_LOADDECODEDSAMPLES.H"
#include "TYPES.H"
#include "AUDIO/ALSNDP.H"
#include "COMMON/SELF.H"
#include "AUDIO/RAXPLAYER.H"
#include "TEXTURE/SOUND_UPDATEAUDIOCONTEXT.H"
#include "AUDIO/AUDIO_CHOOSEWEIGHTEDSOUNDVARIANT.H"
#include "SYSTEM/DEFS.H"
#include "RENDER/GETPACKSECTION.H"

/* Starts a random song from a group on a music player: picks one of the group's songs with equal weight, returning -1 when the group has none, records the group and song and takes the next request id, repeats the pick for the queued group, sets the volume to 0x40 and the speed from the given scale, then either stops the current song so it restarts (while starting or playing) or requests a start, and returns the request id. The picker and restart are inline helpers; the pick for the queued group is repeated with its result unused, as in the cartridge. */

static inline s32 pick(BankAudioStartDialogGroup *bank, s32 group) {
    s32 first;
    s32 last;
    s32 i;
    s32 total;
    s32 roll;

    total = 0;
    if (Defs_FindSortedGroupRange(((u32 *)(bank->table)), bank->count, group, &first, &last) == 0) {
#line 29
        return -1;
    }
    if (first != last) {
        for (i = first; i <= last; i++) {
            total += 100;
        }
        roll = Graphu64_NextRandom() % total;
        total = 0;
        for (i = first; i < last; i++) {
            total += 100;
            if (roll <= total) {
                return i;
            }
        }
        return i;
    }
    return first;
}

static inline void restart(DialogGroupPlayer *player) {

    char *channel;

    if (player->state != 2 && player->state != 0) {
        player->state = 2;
        channel = Audio_GetSoundPlayer(((void *)(player->bank)));
#line 55
        rw_audio_snd_select(channel, player->id);
        rw_audio_snd_stop(channel);
    }
}

/* Initialises a resource record with the resource, -1 at 4 and 0xC, zero at 8 and 0x14, 0x40 at 0x18, and at 0x1C the halfword rw_audio_snd_alloc returns for Audio_GetSoundPlayer's result on the stored resource and g_dialogDefaultSample_Raxplayer. Adapted from Device_RequestAndSetActiveState with the two calls replaced by field stores and a nested call pair whose first argument is read back from the record. */

extern s16 rw_audio_snd_alloc(void *, void *);

s32 Audio_StartDialogGroup(DialogGroupPlayer *player, s32 group, f32 scale, int unused3) {
    s32 song;
    s32 request;

    song = pick(((BankAudioStartDialogGroup *)(player->bank)), (s16)group);
#line 69
    if (song == -1) {
        return -1;
    }
    Audio_GetSoundPlayer(((void *)(player->bank)));
#line 73
    Sound_AcquireContextLock(((s32 *)(player->bank)));
#line 74
    player->group = group;
    player->song = song;
    request = ++player->request;
    pick(((BankAudioStartDialogGroup *)(player->bank)), (s16)player->group);
#line 78
    player->speed = scale * g_dialogPlaybackTimingConstants[1];
    player->volume = 64;
    if (player->state == 3 || player->state == 1) {
        restart(player);
    } else {
        player->state = 1;
    }
    Sound_ReleaseContextLock(((s32 *)(player->bank)));
#line 86
    return request;
}

void Audio_InitializeDialogPlayer(struct DialogGroupPlayer *record, void *resource) {
    extern char g_dialogDefaultSample[];
    record->bank = resource;
    record->request = -1;
    record->group = -1;
    record->state = 0;
    record->speed = 0;
    record->volume = 64;
    /* the decoder feeds this sample, no bank holds it: the native sound player is told so here */
    extern s16 rw_audio_snd_alloc_streamed(void *, void *);
    record->id = rw_audio_snd_alloc_streamed(Audio_GetSoundPlayer(record->bank), g_dialogDefaultSample);
#line 98
}

void Audio_StopDialogPlayer(void *dialogPlayer) {

    DialogGroupPlayer *player = dialogPlayer;
    void *soundPlayer;
    s32 state;

    Sound_AcquireContextLock(((s32 *)(player->bank)));
#line 107
    state = player->state;
    if (state != 2 && state != 0) {
        player->state = 2;
        soundPlayer = Audio_GetSoundPlayer(((void *)(player->bank)));
#line 111
        rw_audio_snd_select(soundPlayer, player->id);
        rw_audio_snd_stop(soundPlayer);
    }
    Sound_ReleaseContextLock(((s32 *)(player->bank)));
#line 115
}

s32 Audio_ChooseSequenceVariant(void **dialogPlayer, s16 id, s16 avoid) {
    s32 first;
    s32 last;
    s32 total;
    s32 entry;
    s32 draw;
    GameAudioContext *table;
    s32 result;

    total = 0;
    table = ((GameAudioContext *)(*(void **)dialogPlayer));
    if (Defs_FindSortedGroupRange(((u32 *)(table->sequenceData)), table->sequenceCount, id, &first, &last) == 0) {
#line 129
        return -1;
    }
    result = first;
    if (result != last) {
        for (entry = first; entry <= last; entry++) {
            total += 100;
        }
        draw = Graphu64_NextRandom() % total;
        total = 0;
        for (entry = first; entry < last; entry++) {
            total += 100;
            if (total >= draw) {
                break;
            }
        }
        if (avoid != 0 && entry == avoid) {
            if (entry == last) {
                entry--;
            } else {
                entry++;
            }
        }
        result = entry;
    }
    return result;
}

void Audio_LoadDialogMetadata(void *dialogPlayer, s32 songIndex) {
    DialogPlaybackPlayer *player = dialogPlayer;
    f64 tempoValue;
    s32 tempo;
    SongHeader *song;

    song = GetPackSection(((void *)(((GameAudioContext *)player->bank)->sequenceIndex)), songIndex * 2);
#line 163
    tempo = song->tempo;
    tempoValue = (f64) tempo;
    if (tempo < 0) {
        tempoValue += g_dialogUnsignedTimeCorrection;
    }
    player->tempoScale = (f32) tempoValue * g_dialogTempoScale;
    player->volume = (f32) song->volume;
    GetPackSection(((void *)(((GameAudioContext *)player->bank)->sequenceIndex)), (songIndex * 2) | 1);
#line 171
}

void Audio_StopDialogPlayerUnlocked(void *dialogPlayer) {

    DialogGroupPlayer *player = dialogPlayer;
    void *soundPlayer;
    s32 state;

    state = player->state;
    if (state != 2 && state != 0) {
        player->state = 2;
        soundPlayer = Audio_GetSoundPlayer(((void *)(player->bank)));
#line 183
        rw_audio_snd_select(soundPlayer, player->id);
        rw_audio_snd_stop(soundPlayer);
    }
}

#if defined(VERSION_US)
char s_RaxplayerEHAVIORText[8] =
    "EHAVIOR_";
#endif

/* ROM-grounded data: src/g_audio_LoadDialogMetadataConstantWords_Raxplayer.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_dialogUnsignedTimeCorrection = 41F0000000000000 = 4294967296.0
   The float ends at the next cartridge symbol. Keep four-byte field alignment to omit host tail padding. */
const struct {
    double d0[1] __attribute__((packed, aligned(4)));
    float w1[1];
} g_audio_LoadDialogMetadataConstantWords = {
    { 4294967296.0 },
    { 0.01f },
};

#if defined(VERSION_EU)
unsigned int k_RaxplayerEncodedWordsBlock1[3] = {
    0x8E740020, 0x186000DD, 0x02A08821,
};
#endif

#if defined(VERSION_DE)
float k_RaxplayerEncodedWords[3] = {
    0.01f, 32767.0f, 0.01f,
};
#endif
