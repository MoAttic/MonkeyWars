/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_runner.h"

#include "in_players.h"

#include <SDL3/SDL_joystick.h>
#include <string.h>

#include "motech/status.h"

static const IN_VirtualMake makes[] = {
    {"xbox", "Virtual Xbox 360 pad", 0x045e, 0x028e},
    {"ps5", "Virtual DualSense pad", 0x054c, 0x0ce6},
    {"switch", "Virtual Switch Pro Controller", 0x057e, 0x2009},
};

static bool active;
static int named_seat = -1;
static const IN_VirtualMake *named_make;

const IN_VirtualMake *IN_RunnerMake(const char *kind)
{
    for (size_t i = 0; kind && i < sizeof makes / sizeof makes[0]; ++i)
        if (strcmp(kind, makes[i].kind) == 0)
            return &makes[i];
    return nullptr;
}

int IN_RunnerBegin(const char *vibration_pad)
{
    int seat = -1;
    const IN_VirtualMake *make = IN_RunnerMake(vibration_pad);
    if (vibration_pad && !make) {
        if (vibration_pad[0] < '1' || vibration_pad[0] >= '1' + IN_PLAYERS || vibration_pad[1] != '\0')
            return MOTECH_ERR_INVALID;
        seat = vibration_pad[0] - '1';
    }
    active = true;
    named_seat = seat;
    named_make = make;
    return MOTECH_OK;
}

bool IN_RunnerActive(void)
{
    return active;
}

bool IN_RunnerRefuses(uint32_t id)
{
    return active && !SDL_IsJoystickVirtual(id);
}

bool IN_RunnerNames(int seat, uint16_t vendor, uint16_t product)
{
    if (named_make)
        return vendor == named_make->vendor && product == named_make->product;
    return named_seat >= 0 && seat == named_seat;
}
