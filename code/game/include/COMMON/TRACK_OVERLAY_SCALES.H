#ifndef COMMON_TRACK_OVERLAY_SCALES_H
#define COMMON_TRACK_OVERLAY_SCALES_H

/* The values Track_DrawTrackOverlay turns the colour and the opacity of a track into bytes with, in the order the game
 * stores them. Each scale is followed by the limit of its conversion to an unsigned integer, 2^31. */
enum TrackOverlayScale {
    TRACK_OVERLAY_FULL_FADE,
    TRACK_OVERLAY_RED_SCALE,
    TRACK_OVERLAY_RED_LIMIT,
    TRACK_OVERLAY_GREEN_SCALE,
    TRACK_OVERLAY_GREEN_LIMIT,
    TRACK_OVERLAY_BLUE_SCALE,
    TRACK_OVERLAY_BLUE_LIMIT,
    TRACK_OVERLAY_ALPHA_SCALE,
    TRACK_OVERLAY_ALPHA_LIMIT,
    TRACK_OVERLAY_SCALE_COUNT
};

extern float g_trackOverlayAlphaAndColorScales[TRACK_OVERLAY_SCALE_COUNT];
#endif
