/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SND_EMITTERS_H
#define SND_EMITTERS_H
#include "qcommon/com_list.h"
#include <stdint.h>
enum { S_GAME_EMITTERS = 32 };
typedef struct {
    Com_Link link;
    int32_t key;
    uint32_t mask;
} S_Emitter;
typedef struct {
    Com_List active, available;
    S_Emitter records[S_GAME_EMITTERS];
} S_Emitters;
void S_ConstructEmitters(S_Emitters *emitters);
size_t S_StopEmittersExcept(S_Emitters *emitters, int key);
size_t S_StopEmittersMasked(S_Emitters *emitters, uint32_t mask);
#endif
