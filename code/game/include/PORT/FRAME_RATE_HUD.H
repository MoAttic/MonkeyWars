#ifndef PORT_FRAME_RATE_HUD_H
#define PORT_FRAME_RATE_HUD_H
#include "TYPES.H"

/* Enhanced edition only (RAGE_NATIVE_SETTINGS). The frame counter is one item of the frame's own HUD pass, drawn once
   per frame in the top left corner of the whole screen. screenWidth and screenHeight are that screen's size in game
   pixels (g_hudReferenceViewportWidth and Height). The counter's size is the HUD reference scale of the screen, so it
   reads nothing from the video mode, the weapon class or a view. */

/* The corner margin, as a fraction of the screen: the title safe margin the HUD keeps clear of the edge. */
#define FRAME_RATE_MARGIN 0.04f
/* The counter's glyph height in HUD reference pixels (HUD_REF_H is 222), about 60 percent of the 11 pixel match timer. */
#define FRAME_RATE_HEIGHT_REF 7.0f
/* The pixel height of one glyph of the HUD text tile mode 1 font. */
#define FRAME_RATE_GLYPH_PX 12.0f

void Onscrn_FrameRateLayout(s32 rate, f32 screenWidth, f32 screenHeight, f32 *box);
void Onscrn_DrawFrameRate(s32 rate, f32 screenWidth, f32 screenHeight, s32 alpha);

/* The frame's HUD pass calls this once after its views are drawn, with the condition under which the match HUD is
   showing. The counter is the corner item of the whole screen, so it declares the left anchor. The 1:1 edition has no
   counter: the macro expands to nothing, so the call can sit on an existing source line. */
#if RAGE_NATIVE_SETTINGS
#include "PORT/HUD_ANCHOR.H"
#define HUD_DRAW_FRAME_RATE(showing) \
    do { \
        if (showing) { \
            HUD_SCREEN_ANCHOR_BEGIN(HUD_ANCHOR_LEFT); \
            Onscrn_DrawFrameRate(n64c_hud_frame_rate(), (f32)g_hudReferenceViewportWidth, \
                                 (f32)g_hudReferenceViewportHeight, g_gameSettings.hudFade); \
            HUD_ANCHOR_END(); \
        } \
    } while (0)
#else
#define HUD_DRAW_FRAME_RATE(showing) ((void)0)
#endif
#endif
