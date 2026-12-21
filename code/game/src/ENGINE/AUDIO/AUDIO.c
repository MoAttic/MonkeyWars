#include "COMMON/AUDIO_CONTEXT.H"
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
#include "RENDER/GETPACKSECTION.H"

/* Runs a music player's state machine on its channel: a start request loads the song's header and sequence from the song bank, records its tempo scale and volume, sets the sequence, clears the player queue, starts the sequence through Audio_InitDecodeStream, then sets the channel's sample rate from the sequence rate over 22050, its tempo, priority, channel volume, master volume and plays it; a playing song that has ended is stopped and returns to idle or to the start state when it loops, and a stop request stops the sequencer. The state is unsigned with an empty case 0, and the rate and tempo factors are literals so the resident rodata keeps its order. */












extern void Audio_GetDecodeFramesRemaining(void);

extern s32 Audio_InitDecodeStream(void *, s32, s32 *);

extern s32 rw_audio_snd_state(char *);

extern void rw_audio_snd_pitch(char *, f32);

extern void rw_audio_snd_vol(char *, short);

extern void rw_audio_snd_pan(char *, unsigned char);



extern void rw_audio_snd_play(char *);

void Audio_UpdateDialogPlayer(DialogPlaybackPlayer *player) {
    extern void rw_audio_snd_select(char *, short);
    extern ALSound_s g_dialogDefaultSample;
    s32 rate;
    char *channel;
    s32 index;
    SongHeader *header;
    void *sequence;

    Sound_AcquireContextLock(((s32 *)(player->bank)));
#line 54
    channel = Audio_GetSoundPlayer(((void *)(player->bank)));
#line 55
    switch (player->state) {
        case 0:
            break;
        case 3:
            Audio_GetDecodeFramesRemaining();
            break;
        case 2:
            rw_audio_snd_select(channel, player->id);
            if (rw_audio_snd_state(channel) == 0) {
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
            header = GetPackSection(((void *)(((GameAudioContext *)player->bank)->sequenceIndex)), index);
#line 78
            player->tempoScale = header->tempo * 0.01f;
            player->volume = header->volume;
            sequence = GetPackSection(((void *)(((GameAudioContext *)player->bank)->sequenceIndex)), index | 1);
#line 81
            ((g_dialogDecodeStreamRecord.sequence) = (sequence));
#line 82
            ((ALEnvelope *)g_dialogDefaultSample.envelope)->decayTime = Audio_InitDecodeStream(sequence, 22050, &rate);
            player->state = 3;
            rw_audio_snd_select(channel, player->id);
            rw_audio_snd_pitch(channel, rate * 4.5351473e-05f);
            rw_audio_snd_vol(channel, (s16)(player->speed * player->tempoScale));
            rw_audio_snd_pan(channel, player->priority);
            rw_audio_snd_priority(channel, player->id, 0x7F);
            rw_audio_snd_fx(channel, (u8)(u32)player->volume);
            rw_audio_snd_play(channel);
            player->loop = -1;
            break;
    }
    Sound_ReleaseContextLock(((s32 *)(player->bank)));
#line 95
}
