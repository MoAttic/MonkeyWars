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
#include "RENDER/SETN64_GETPACKSECTION.H"

/* Starts a random song from a group on a music player: picks one of the group's songs with equal weight, returning -1 when the group has none, records the group and song and takes the next request id, repeats the pick for the queued group, sets the volume to 0x40 and the speed from the given scale, then either stops the current song so it restarts (while starting or playing) or requests a start, and returns the request id. The picker and restart are inline helpers; the pick for the queued group is repeated with its result unused, as in the cartridge. */

static inline s32 pick(BankAudioStartDialogGroup *bank, s32 group) {
    s32 first;
    s32 last;
    s32 i;
    s32 total;
    s32 roll;

    total = 0;
#if __SIZEOF_POINTER__ > 4
    if (Defs_FindSortedGroupRange(GUEST_PTR(bank->table, u32 *), bank->count, group, &first, &last) == 0) {
#else
#line 28
    if (Defs_FindSortedGroupRange(GUEST_PTR(bank->table, void *), bank->count, group, &first, &last) == 0) {
#endif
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
#if __SIZEOF_POINTER__ > 4
        channel = Audio_GetSoundPlayer(GUEST_GET(player->bank, void *));
#else
#line 54
        channel = Audio_GetSoundPlayer(player->bank);
#endif
#line 55
        alSndpSetSound(channel, player->id);
        alSndpStop(channel);
    }
}

/* Initialises a resource record with the resource, -1 at 4 and 0xC, zero at 8 and 0x14, 0x40 at 0x18, and at 0x1C the halfword alSndpAllocate returns for Audio_GetSoundPlayer's result on the stored resource and g_dialogDefaultSample_Raxplayer. Adapted from Device_RequestAndSetActiveState with the two calls replaced by field stores and a nested call pair whose first argument is read back from the record. */

extern s16 alSndpAllocate(void *, void *);

s32 Audio_StartDialogGroup(DialogGroupPlayer *player, s32 group, f32 scale, int unused3) {
    s32 song;
    s32 request;

#if __SIZEOF_POINTER__ > 4
    song = pick(GUEST_GET(player->bank, BankAudioStartDialogGroup *), (s16)group);
#else
#line 68
    song = pick(player->bank, (s16)group);
#endif
#line 69
    if (song == -1) {
        return -1;
    }
#if __SIZEOF_POINTER__ > 4
    Audio_GetSoundPlayer(GUEST_GET(player->bank, void *));
#else
#line 72
    Audio_GetSoundPlayer(player->bank);
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
    Sound_AcquireContextLock(GUEST_GET(player->bank, s32 *));
#else
#line 73
    Sound_AcquireContextLock(player->bank);
#endif
#line 74
    player->group = group;
    player->song = song;
    request = ++player->request;
#if __SIZEOF_POINTER__ > 4
    pick(GUEST_GET(player->bank, BankAudioStartDialogGroup *), (s16)player->group);
#else
#line 77
    pick(player->bank, (s16)player->group);
#endif
#line 78
    player->speed = scale * g_dialogPlaybackTimingConstants[1];
    player->volume = 64;
    if (player->state == 3 || player->state == 1) {
        restart(player);
    } else {
        player->state = 1;
    }
#if __SIZEOF_POINTER__ > 4
    Sound_ReleaseContextLock(GUEST_GET(player->bank, s32 *));
#else
#line 85
    Sound_ReleaseContextLock(player->bank);
#endif
#line 86
    return request;
}

void Audio_InitializeDialogPlayer(struct DialogPlayerState *record, s32 resource) {
    extern char g_dialogDefaultSample[];
    record->resource = resource;
    record->request = -1;
    record->group = -1;
    record->state = 0;
    record->speed = 0;
    record->volume = 64;
#ifdef RAGE_NO_SDK_AUDIO
    /* the decoder feeds this sample, no bank holds it: the native sound player is told so here */
    extern s16 rw_audio_snd_alloc_streamed(void *, void *);
#if __SIZEOF_POINTER__ > 4
    record->soundId = rw_audio_snd_alloc_streamed(Audio_GetSoundPlayer(GUEST_PTR(record->resource, void *)), g_dialogDefaultSample);
#else
#line 97
    record->soundId = rw_audio_snd_alloc_streamed(Audio_GetSoundPlayer(record->resource), g_dialogDefaultSample);
#endif
#elif __SIZEOF_POINTER__ > 4
    record->soundId = alSndpAllocate(Audio_GetSoundPlayer(GUEST_PTR(record->resource, void *)), g_dialogDefaultSample);
#else
#line 97
    record->soundId = alSndpAllocate(Audio_GetSoundPlayer(GUEST_PTR(record->resource, void *)), g_dialogDefaultSample);
#endif
#line 98
}

void Audio_StopDialogPlayer(void *dialogPlayer) {

    DialogGroupPlayer *player = dialogPlayer;
    void *soundPlayer;
    s32 state;

#if __SIZEOF_POINTER__ > 4
    Sound_AcquireContextLock(GUEST_GET(player->bank, s32 *));
#else
#line 106
    Sound_AcquireContextLock((s32 *)player->bank);
#endif
#line 107
    state = player->state;
    if (state != 2 && state != 0) {
        player->state = 2;
#if __SIZEOF_POINTER__ > 4
        soundPlayer = Audio_GetSoundPlayer(GUEST_GET(player->bank, void *));
#else
#line 110
        soundPlayer = Audio_GetSoundPlayer(player->bank);
#endif
#line 111
        alSndpSetSound(soundPlayer, player->id);
        alSndpStop(soundPlayer);
    }
#if __SIZEOF_POINTER__ > 4
    Sound_ReleaseContextLock(GUEST_GET(player->bank, s32 *));
#else
#line 114
    Sound_ReleaseContextLock((s32 *)player->bank);
#endif
#line 115
}

s32 Audio_ChooseSequenceVariant(void **dialogPlayer, s16 id, s16 avoid) {
    s32 first;
    s32 last;
    s32 total;
    s32 entry;
    s32 draw;
    AudioPlaybackContextView *table;
    s32 result;

    total = 0;
#if __SIZEOF_POINTER__ > 4
    table = GUEST_GET(*(N64cGuestPtr *)dialogPlayer, AudioPlaybackContextView *);
#else
    table = *dialogPlayer;
#endif
#if __SIZEOF_POINTER__ > 4
    if (Defs_FindSortedGroupRange(GUEST_PTR(table->resourceIndexTable, u32 *), table->resourceIndexCount, id, &first, &last) == 0) {
#else
#line 128
    if (Defs_FindSortedGroupRange(GUEST_PTR(table->resourceIndexTable, void *), table->resourceIndexCount, id, &first, &last) == 0) {
#endif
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

#if __SIZEOF_POINTER__ > 4
    song = SetN64_GetPackSection(GUEST_GET(GUEST_GET(player->bank, struct Bank *)->songs, void *), songIndex * 2);
#else
#line 162
    song = SetN64_GetPackSection(player->bank->songs, songIndex * 2);
#endif
#line 163
    tempo = song->tempo;
    tempoValue = (f64) tempo;
    if (tempo < 0) {
        tempoValue += g_dialogUnsignedTimeCorrection;
    }
    player->tempoScale = (f32) tempoValue * g_dialogTempoScale;
    player->volume = (f32) song->volume;
#if __SIZEOF_POINTER__ > 4
    SetN64_GetPackSection(GUEST_GET(GUEST_GET(player->bank, struct Bank *)->songs, void *), (songIndex * 2) | 1);
#else
#line 170
    SetN64_GetPackSection(player->bank->songs, (songIndex * 2) | 1);
#endif
#line 171
}

void Audio_StopDialogPlayerUnlocked(void *dialogPlayer) {

    DialogGroupPlayer *player = dialogPlayer;
    void *soundPlayer;
    s32 state;

    state = player->state;
    if (state != 2 && state != 0) {
        player->state = 2;
#if __SIZEOF_POINTER__ > 4
        soundPlayer = Audio_GetSoundPlayer(GUEST_GET(player->bank, void *));
#else
#line 182
        soundPlayer = Audio_GetSoundPlayer(player->bank);
#endif
#line 183
        alSndpSetSound(soundPlayer, player->id);
        alSndpStop(soundPlayer);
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
