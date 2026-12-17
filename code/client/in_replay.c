/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_replay.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
bool In_ReplayParse(In_Replay *replay, const char *text) {
    if (!replay || !text)
        return false;
    *replay = (In_Replay){0};
    while (*text) {
        const char *end = strchr(text, '\n');
        size_t length = end ? (size_t)(end - text) : strlen(text);
        char line[192];
        if (length >= sizeof(line))
            return false;
        memcpy(line, text, length);
        line[length] = '\0';
        text += length + (end != NULL);
        char *start = line;
        while (isspace((unsigned char)*start))
            ++start;
        if (!*start || *start == '#')
            continue;
        double values[7];
        int consumed = 0;
        if (sscanf(start, "%lf %lf %lf %lf %lf %lf %lf %n", &values[0], &values[1], &values[2],
                   &values[3], &values[4], &values[5], &values[6], &consumed) != 7)
            return false;
        if (start[consumed] && start[consumed] != '#')
            return false;
        for (size_t i = 0; i < 7; ++i)
            if (!isfinite(values[i]))
                return false;
        if (values[0] < 0 || values[0] > 10000000 || values[1] < -1 || values[1] > 1 ||
            values[2] < -1 || values[2] > 1 || fabs(values[3]) > 10000 || fabs(values[4]) > 10000 ||
            values[5] < 0 || values[5] > 1 || values[6] < 0 || values[6] > 1 ||
            replay->count == IN_REPLAY_SAMPLES)
            return false;
        In_ReplaySample sample = {.tick = (uint64_t)values[0],
                                  .forward = (int)values[1],
                                  .strafe = (int)values[2],
                                  .look_x = (float)values[3],
                                  .look_y = (float)values[4],
                                  .jump = values[5] == 1,
                                  .fire = values[6] == 1};
        if (values[0] != (double)sample.tick || values[1] != sample.forward ||
            values[2] != sample.strafe || values[5] != (int)values[5] ||
            values[6] != (int)values[6] || (replay->count == 0 && sample.tick != 0) ||
            (replay->count && sample.tick <= replay->samples[replay->count - 1].tick))
            return false;
        replay->samples[replay->count++] = sample;
    }
    return replay->count != 0;
}
void In_ReplayInput(In_Replay *replay, uint64_t tick, Sys_Input *input) {
    *input = (Sys_Input){0};
    if (replay->next < replay->count && replay->samples[replay->next].tick == tick) {
        replay->current = replay->samples[replay->next++];
        input->mouse_x = replay->current.look_x;
        input->mouse_y = replay->current.look_y;
    }
    input->keys[SYS_KEY_W] = replay->current.forward > 0;
    input->keys[SYS_KEY_S] = replay->current.forward < 0;
    input->keys[SYS_KEY_D] = replay->current.strafe > 0;
    input->keys[SYS_KEY_A] = replay->current.strafe < 0;
    input->keys[SYS_KEY_SPACE] = replay->current.jump;
    input->mouse[0] = replay->current.fire;
}
