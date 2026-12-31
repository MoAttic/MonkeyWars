#ifndef COMMON_HUD_REFERENCE_H
#define COMMON_HUD_REFERENCE_H

/* The cartridge's 4:3 HUD area in pixels. The HUD and the menu text are laid out in these units and scaled by the
   output size over them, so every HUD scale factor is written against these two numbers. */
#define HUD_REF_W 284
#define HUD_REF_H 222

/* One reference pixel as a fraction of the output size: output size times this is the scale of one reference unit. */
#define HUD_PER_REF_W (1.0f / HUD_REF_W)
#define HUD_PER_REF_H (1.0f / HUD_REF_H)

/* The credits text is laid out on a grid 5/4 as wide as the reference width. */
#define HUD_CREDITS_GRID_W 355
_Static_assert(HUD_CREDITS_GRID_W == HUD_REF_W * 5 / 4, "the credits grid is 5/4 of the reference width");
#define HUD_PER_CREDITS_GRID_W (1.0f / HUD_CREDITS_GRID_W)

/* The credits text keeps this margin from the left, in reference pixels. */
#define HUD_CREDITS_LEFT_MARGIN 14

#endif
