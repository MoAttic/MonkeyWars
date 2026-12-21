/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The console shade math (MonkeyWarsMenuAspectScaling Rev 4): the obsidian backdrop, the amber scanline glass, the
 * gunmetal sheen and the medallion pulse. Pure C. Every function takes the window shape or the time as an argument and
 * holds no state, so a 60 Hz or an unlimited rate frame shades alike: the scanline pitch follows the glass height, never
 * a frame count. */
#ifndef SHADE_H
#define SHADE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Soft centre vignette weight at normalized screen coordinates xx and yy in -1.0 to 1.0. */
double shade_vignette(double xx, double yy);

/* The obsidian backdrop colour there, each channel 0.0 to 1.0. */
void shade_backdrop(double xx, double yy, double rgb[3]);

/* The number of scanline bands over a glass pane glass_h pixels tall, held between 24 and the pane's own limit. */
double shade_scan_bands(double glass_h);

/* The amber glass over one healed rock texel. v is 0.0 at the top of the glass to 1.0 at its bottom, vig the vignette
 * weight there. rock and out are 0.0 to 1.0. */
void shade_amber_glass(double v, double glass_h, double vig, const double rock[3], double out[3]);

/* The diagonal brushed gunmetal sheen weight at u, v, with dt_phase advancing by frame time. */
double shade_sheen(double u, double v, double dt_phase);

/* The breathing pulse of the medallion and the active node, 0.10 to 1.0, from seconds of wall time. */
double shade_pulse(double t_sec);

#ifdef __cplusplus
}
#endif

#endif
