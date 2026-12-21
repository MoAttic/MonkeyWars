/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef S_GAME_PLAYERS_H
#define S_GAME_PLAYERS_H
#include "s_players.h"

void S_GamePlayersInit(MixerSynth *synth, MixerHandles *handles, unsigned rate);
/* False when the bank has no decoded tree to answer from. */
bool S_GamePlayersControl(const MixerBank *bank, const void *base, size_t size);
/* Queries the game's sound context start and note start make of the bank instead of reading it from RDRAM (native 64
 * bit only). Words are guest words. head word n of the container (0 to 3); the first bank; the sound count of its first
 * instrument for that bank word; the n-th sound record of that instrument in address order. 0 where there is none. */
uint32_t rw_audio_control_word(uint32_t n);
uint32_t rw_audio_control_file_bank(uint32_t file);
uint32_t rw_audio_control_font(void);
int32_t rw_audio_control_sound_count(uint32_t bank);
uint32_t rw_audio_control_sound(uint32_t bank, int32_t index);
/* Asks for the pages the 32 bit guest's own reads of the container take (step 0 before the table load, step 1 after it). */
void rw_audio_touch_container(unsigned step);
void S_GamePlayersRender(float *pcm, size_t frames);
void S_GamePlayersStep(float *pcm, size_t frames);
/* The frame count that tells a step a page the worker asked the pager for is mapped: whatever waited for it goes on. */
#define AUDIO_PLAYERS_RESUME ((size_t)UINT32_MAX)
/* True while the game's audio update waits for a page: no tick is taken until the resume. */
bool S_GamePlayersBlocked(void);
void S_GamePlayersClose(void);
#endif
