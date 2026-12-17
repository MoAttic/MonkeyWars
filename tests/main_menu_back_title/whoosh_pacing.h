/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef WHOOSH_PACING_H
#define WHOOSH_PACING_H
/* Pictures at hz a second on the frame loop's simulation clock, the fourth picture late by stall_ns. */
void WhooshPacing_Start(unsigned hz, unsigned long long stall_ns);
/* The game ticks due when the next picture is presented (0 for a picture interpolated between two ticks). */
unsigned WhooshPacing_NextPicture(void);
#endif
