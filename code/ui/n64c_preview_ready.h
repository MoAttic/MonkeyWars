/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_PREVIEW_READY_H
#define N64C_PREVIEW_READY_H
/* When the Trial Catalog's two 3D previews (the bust and the arena bay) are drawn and asked for.
 *
 * The cartridge drew the bust only while the page sat in state 3, 8 or 9 and left it out for the frames in states 2 and 4
 * to 7, so the bust came and went as the page slid and settled. The arena bay was asked for on the page's first frame in
 * one of those states, so a page that began in a state outside them showed loading dots until it settled. Both previews
 * are alive from the first state the page has its panels in (2) through the last (9), and the arena is asked for on the
 * first frame either of them is drawn. Pure C: the page's state and its frame count are arguments. */

#ifdef __cplusplus
extern "C" {
#endif

/* The page's first state with its panels built, and its last. */
#define N64C_TRIAL_PREVIEW_STATE_FIRST 2
#define N64C_TRIAL_PREVIEW_STATE_LAST 9

/* True when the bust and the arena bay are drawn for a page in this state. */
static inline int n64c_trial_preview_drawn(int state)
{
    return state >= N64C_TRIAL_PREVIEW_STATE_FIRST && state <= N64C_TRIAL_PREVIEW_STATE_LAST;
}

/* True on the one frame the arena is asked for: the first frame the previews are drawn (frames counts the frames drawn
 * since the page opened). */
static inline int n64c_trial_preview_arena_due(int state, int frames)
{
    return n64c_trial_preview_drawn(state) && frames == 0;
}

#ifdef __cplusplus
}
#endif

#endif
