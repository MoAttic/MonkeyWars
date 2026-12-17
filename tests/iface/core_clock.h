/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IFACE_CORE_CLOCK_H
#define IFACE_CORE_CLOCK_H
#include <stdbool.h>
#include <stdint.h>
void Iface_ClockSet(uint64_t nanoseconds);
uint32_t Iface_ClockSleep(void);
uint64_t Iface_ClockInterval(void);
bool Iface_ClockTick(void);
#endif
