#include "COMMON/EXTERNS.H"
#include "COMMON/LLDIVRESULT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SOUNDVOICEPOOL.H"
#include "AUDIO/SONG_PLAYER_VIEWS.H"
#include "COMMON/AUDIO_LOADDECODEDSAMPLES.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "AUDIO/audio_nextdecodedsampleblock.H"
#include "TEXTURE/SOUND_UPDATEAUDIOCONTEXT.H"
#include "AUDIO/AUDIO_CHOOSEWEIGHTEDSOUNDVARIANT.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

/* Runs a music player's state machine on its channel: a start request loads the song's header and sequence from the song bank, records its tempo scale and volume, sets the sequence, clears the player queue, starts the sequence through Audio_InitDecodeStream, then sets the channel's sample rate from the sequence rate over 22050, its tempo, priority, channel volume, master volume and plays it; a playing song that has ended is stopped and returns to idle or to the start state when it loops, and a stop request stops the sequencer. The state is unsigned with an empty case 0, and the rate and tempo factors are literals so the resident rodata keeps its order. */












extern void Audio_GetDecodeFramesRemaining(void);

extern s32 Audio_InitDecodeStream(void *, s32, s32 *);

extern s32 alSndpGetState(char *);

extern void alSndpSetPitch(char *, f32);

extern void alSndpSetVol(char *, short);

extern void alSndpSetPan(char *, unsigned char);



extern void alSndpPlay(char *);

void Audio_UpdateDialogPlayer(DialogPlaybackPlayer *player) {
    extern void alSndpSetSound(char *, short);
#if __SIZEOF_POINTER__ > 4
    extern N64cGuestPtr g_dialogDefaultSample;
#else
#line 46
    extern ResourceKeyView *g_dialogDefaultSample;
#endif
    s32 rate;
    char *channel;
    s32 index;
    SongHeader *header;
    void *sequence;

#if __SIZEOF_POINTER__ > 4
    Sound_AcquireContextLock(GUEST_GET(player->bank, s32 *));
#else
#line 53
    Sound_AcquireContextLock(player->bank);
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
    channel = Audio_GetSoundPlayer(GUEST_GET(player->bank, void *));
#else
#line 54
    channel = Audio_GetSoundPlayer(player->bank);
#endif
#line 55
    switch (player->state) {
        case 0:
            break;
        case 3:
            Audio_GetDecodeFramesRemaining();
            break;
        case 2:
            alSndpSetSound(channel, player->id);
            if (alSndpGetState(channel) == 0) {
                Audio_ClearDecodeFramesRemaining();
                if (player->loop >= 0) {
                    player->state = 1;
                } else {
                    player->state = 0;
                }
            }
            break;
        case 1:
            g_dialogDecodeStreamRecord.head = 0;
            g_dialogDecodeStreamRecord.kind = 2;
            g_dialogDecodeStreamRecord.tail = 0;
            index = player->song * 2;
#if __SIZEOF_POINTER__ > 4
            header = SetN64_GetPackSection(GUEST_GET(GUEST_GET(player->bank, struct Bank *)->songs, void *), index);
#else
#line 77
            header = SetN64_GetPackSection(player->bank->songs, index);
#endif
#line 78
            player->tempoScale = header->tempo * 0.01f;
            player->volume = header->volume;
#if __SIZEOF_POINTER__ > 4
            sequence = SetN64_GetPackSection(GUEST_GET(GUEST_GET(player->bank, struct Bank *)->songs, void *), index | 1);
#else
#line 80
            sequence = SetN64_GetPackSection(player->bank->songs, index | 1);
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_dialogDecodeStreamRecord.sequence, sequence);
#else
#line 81
            g_dialogDecodeStreamRecord.sequence = sequence;
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_dialogDefaultSample, ResourceKeyView *)->key = Audio_InitDecodeStream(sequence, 22050, &rate);
#else
#line 82
            g_dialogDefaultSample->key = Audio_InitDecodeStream(sequence, 22050, &rate);
#endif
            player->state = 3;
            alSndpSetSound(channel, player->id);
            alSndpSetPitch(channel, rate * 4.5351473e-05f);
            alSndpSetVol(channel, (s16)(player->speed * player->tempoScale));
            alSndpSetPan(channel, player->priority);
            alSndpSetPriority(channel, player->id, 0x7F);
            alSndpSetFXMix(channel, (u8)(u32)player->volume);
            alSndpPlay(channel);
            player->loop = -1;
            break;
    }
#if __SIZEOF_POINTER__ > 4
    Sound_ReleaseContextLock(GUEST_GET(player->bank, s32 *));
#else
#line 94
    Sound_ReleaseContextLock(player->bank);
#endif
#line 95
}
