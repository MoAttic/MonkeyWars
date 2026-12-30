/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Every symbol of s_out_sdl.c is defined here, so the linker never takes the real one from
 * rw_audio. */
#include "fake_out.h"

#include <stdio.h>
#include <stdlib.h>

#include "../test_text.h"
#include "motech/status.h"

struct S_OutSdl {
    int channels;
};

FakeOut fake_out;
static const char *last_error = "";

int S_OutSdlOpen(S_OutSdl **out, uint32_t sample_rate, const S_OutSdlConfig *config,
                 S_OutPullFn pull, void *context) {
    *out = nullptr;
    last_error = "";
    fake_out.opens++;
    fake_out.rate = sample_rate;
    Test_Text(fake_out.device, sizeof fake_out.device, "%s", config->device);
    fake_out.channels = config->channels;
    fake_out.spatial = config->spatial;
    fake_out.frames = config->frames;
    fake_out.gain = config->muted ? 0.0f : 1.0f;
    fake_out.stopped = config->stopped;
    if (fake_out.refuse) {
        fake_out.refuse--;
        last_error = fake_out.error ? fake_out.error : "";
        return MOTECH_ERR_IO;
    }
    S_OutSdl *device = calloc(1, sizeof *device);
    if (!device)
        return MOTECH_ERR_NOMEM;
    device->channels = config->channels ? config->channels : 2;
    fake_out.live++;
    fake_out.pull = pull;
    fake_out.context = context;
    *out = device;
    return MOTECH_OK;
}

void S_OutSdlClose(S_OutSdl *device) {
    if (!device)
        return;
    fake_out.closes++;
    fake_out.live--;
    free(device);
}

int S_OutSdlStop(S_OutSdl *device) {
    if (!device)
        return MOTECH_ERR_INVALID;
    if (fake_out.refuse_stop)
        return MOTECH_ERR_IO;
    fake_out.stopped = true;
    return MOTECH_OK;
}

const char *S_OutSdlError(void) {
    return last_error;
}

int S_OutSdlDevices(char names[][S_OUT_DEVICE_NAME], int capacity) {
    (void)names;
    (void)capacity;
    return 0;
}

int S_OutSdlStatus(S_OutSdl *device) {
    if (!device)
        return MOTECH_ERR_INVALID;
    const int status = fake_out.status;
    fake_out.status = MOTECH_OK;
    return status;
}

int S_OutSdlNativeChannels(const S_OutSdl *device) {
    if (!device)
        return 0;
    return fake_out.native ? fake_out.native : 2;
}

int S_OutSdlSetGain(S_OutSdl *device, float gain) {
    if (!device)
        return MOTECH_ERR_INVALID;
    fake_out.gain = gain;
    return MOTECH_OK;
}
