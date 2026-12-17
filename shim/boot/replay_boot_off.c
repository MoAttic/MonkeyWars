/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The replay hook (replay_boot.c) in a build with RAGE_DEBUG_SWITCHES off: no replay is asked for, the game boots. */
int n64c_replay_boot(int *result)
{
    (void)result;
    return 0;
}
