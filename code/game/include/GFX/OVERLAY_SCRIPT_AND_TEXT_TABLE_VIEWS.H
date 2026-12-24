#include "PORT/PTR_OPS.H"
#line 1
#ifndef GFX_OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS_H
#define GFX_OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
typedef struct COverlay COverlay;
struct COverlay {
    s32 active;
    void *script;
#line 25
    s32 state;
    s32 wait;
    f32 x;
    f32 y;
    f32 targetX;
    f32 targetY;
    f32 velX;
    f32 velY;
    f32 accelX;
    f32 accelY;
    f32 rate;
    f32 fade; /* 0x34: alpha of the HUD element this mover places, 0 to 255 */
    s32 handle; /* 0x38: resource handle initialized by the mover constructor */
};
struct OnScreenImageTableView {
    s16 count;
    u8 pad2[6];
    ImageTableEntry entries[1];
};
/* The on screen image table header and its first row (image table pack section): 8 + 8 = 16 bytes. */
_Static_assert(sizeof(struct OnScreenImageTableView) == 16, "on screen image table record");
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
