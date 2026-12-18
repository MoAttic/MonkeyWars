/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Host tags the game writes into its own display list as a tagged no-op (gDPNoOpTag): the RSP skips the command and the
 * display list walker reads it. Only the Enhanced edition writes them, so the 1:1 edition's lists stay as the cartridge's. */
#ifndef N64C_DL_TAGS_H
#define N64C_DL_TAGS_H

/* The held weapon's commands lie between a begin tag and the next end tag, whatever address the list sits at. */
enum { N64C_DL_TAG_WEAPON_BEGIN = 0x4E575001, N64C_DL_TAG_WEAPON_END = 0x4E575002 };

/* A native draw the game queued (native_render.h) lands at this place in the list. The walker turns a run of adjacent
 * tags into one marker that names the run's length, so the renderer draws the run in one batch, in list order. */
enum { N64C_DL_TAG_NATIVE_DRAW = 0x4E440001 };

#endif
