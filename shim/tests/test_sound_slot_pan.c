/* SPDX-License-Identifier: GPL-3.0-or-later */

/* The game unit is written for the game's own flags, which allow its pointer conversions. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wincompatible-pointer-types"
#include "../../code/game/src/ENGINE/AUDIO/SOUND/SOUND.c"
#pragma GCC diagnostic pop

_Static_assert(__builtin_offsetof(Voice, reserved10) + __builtin_offsetof(VoiceVolumeParameters, pan) == 0x28,
               "game voice pan is a halfword at +0x28");

static int pan_calls;
static u8 sent_pan;
static float sent_pitch;

/* The player takes the pitch as a float, as the release mixer does on every host. */
void alSndpSetPitch(void *player, f32 pitch) { (void)player; sent_pitch = pitch; }
void alSndpSetFXMix(void *player, u8 mix) { (void)player; (void)mix; }
void alSndpSetVol(void *player, s16 volume) { (void)player; (void)volume; }

void alSndpSetPan(void *player, u8 pan)
{
    (void)player;
    sent_pan = pan;
    pan_calls++;
}

s32 Audio_GetVoiceSoundState(AudioVoiceSoundSlotView *pool, s16 index)
{
    (void)pool;
    (void)index;
    return 0;
}

void Audio_PlayVoiceSound(AudioVoiceSoundSlotView *pool, s16 index)
{
    (void)pool;
    (void)index;
}

void AudioWorld_StartSpatialVoice(AudioSpatialVoiceManagerView *manager,
                                  s32 index, s32 owner, CVector3 *position)
{
    (void)manager;
    (void)index;
    (void)owner;
    (void)position;
}

int main(void)
{
    GameAudioContext context = {0};
    Voice *voice = &context.voices[0];
    static const s16 pans[] = {0, 31, 64, 96, 127};

    voice->secondaryKey = 1;
    voice->left = 1;
    for (unsigned i = 0; i < sizeof(pans) / sizeof(pans[0]); i++) {
        VoiceVolumeParameters parameters = {.pan = pans[i]};
        u8 *mix = (u8 *)voice + __builtin_offsetof(Voice, reserved10);
        __builtin_memcpy(mix + __builtin_offsetof(VoiceVolumeParameters, pan),
               &parameters.pan, sizeof(parameters.pan));
        if (Sound_UpdateSoundSlot(&context, 1, 0, 0) != 0) return 1;
        if (pan_calls != (int)i + 1) return 2;
        if (sent_pan != pans[i]) return 3;
    }
    /* A sound effect's pitch reaches the player as the float the mix block holds, on every host. */
    static const float pitches[] = {1.0f, 1.5f, 0.5f};
    for (unsigned i = 0; i < sizeof(pitches) / sizeof(pitches[0]); i++) {
        u8 *mix = (u8 *)voice + __builtin_offsetof(Voice, reserved10);
        __builtin_memcpy(mix + __builtin_offsetof(VoiceMix, pitch), &pitches[i], sizeof(pitches[i]));
        sent_pitch = -1.0f;
        if (Sound_UpdateSoundSlot(&context, 1, 0, 0) != 0) return 4;
        if (sent_pitch != pitches[i]) return 5;
    }
    return 0;
}
