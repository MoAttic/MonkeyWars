/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_VI_RATE_H
#define N64C_VI_RATE_H

/* Guest retraces per guest second: the rate of the guest's virtual clock (core/n64c_vi.c), which the game's frame
 * timing, the scheduler's spin budget and the audio's per tick frames all count in. It is the one definition of that
 * number. The wall clock paces the retraces at 60000/1001 Hz (OS_VI_NTSC_HZ_NUM/DEN in n64c_os.h), never at this rate.
 * No dependencies, so a header that cannot take the OS layer (audio/snd_dma.h) includes it too. */
#define OS_VI_GUEST_HZ 60u
#endif
