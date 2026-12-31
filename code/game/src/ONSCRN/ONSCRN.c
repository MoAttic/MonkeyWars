#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "TYPES.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "abi.h"
#include "ONSCRN/HUD_DRAW.H"
#include "COMMON/WORLD.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "GFX/TEXT/ONSCREEN_GETFONTTEXTURE.H"
#include "include_asm.h"
#include "COMMON/FIXED_STEP.H"
#include "ONSCRN/ONSCRN_DECLARATIONS.H"

/* 802A6AC0_9.CPP */

/* Draws one of the two gauges of the head-up panel, the first at hud->bars[0] and the second at
   hud->bars[1]: steps the gauge's scripted mover, walks its shown amount toward the gauge's target
   count by eight a frame up or four a frame down without passing it, fills the bar from x+80 to the
   right margin in the gauge's own colour at the options fade g_gameSettings.hudFade times 180/255, and draws the
   gauge's label at the bar's left edge. The first gauge also draws its two end caps, at the screen
   edges, unit width and one and a half times the panel scale. */

extern s32 IsModeThirteen(void);

void OnScreen_UpdateMoverScript(COverlay *m);
extern void OnScreen_FillRectangle(s32 x0, s32 y0, s32 x1, s32 y1, unsigned char red, unsigned char green, unsigned char blue, u8 alpha);

void OnScreen_DrawStatusBar(Hud *hud, s32 which) {
    Bar *bar;
    f32 scale;
    f32 wide;
    s32 target;
    f32 shift;
    s32 red;
    s32 green;
    s32 blue;
    s32 offset;
    s32 x;
    s32 y;
    s32 left;
    s32 right;
    s32 inset;
    u8 *fade;
    s32 value;

    if (Cinema_IsSequenceInWindow() != 0) {
        return;
    }
    if (IsModeThirteen() == 0) {
        return;
    }
    if (g_gameSession.players->active.head == 0) {
        return; /* no view to scale the gauge to */
    }
    wide = Frontend_GetScreenMode() == 0 ? 0.75f : 1.0f;
    scale = ((struct GameplayCamera *)(g_gameSession.players->active.head))->viewHeight / (f32) g_hudReferenceViewportHeight;
#line 58
    scale = scale * wide;
    switch (which) {
    case 1:
        bar = &hud->bars[0];
        target = hud->bars[0].target;
        red = 29;
        green = 83;
        blue = 226;
        offset = 31;
        break;
    case 2:
        bar = &hud->bars[1];
        target = hud->bars[1].target;
        red = 139;
        green = 185;
        blue = 70;
        offset = 48;
        break;
    default:
        return;
    }
    x = (s32) bar->mover.x;
    y = (s32) (bar->mover.y + (f32) offset * scale);
    OnScreen_UpdateMoverScript(&bar->mover);
    if (bar->mover.state == 1 && Game_AuthoredFrameDue()) {
        value = bar->mover.handle;
        /* The distance is taken in 64 bits, so no count steps past the ends of its range. */
        if (value < target) {
            bar->mover.handle = (int64_t) target - value > 8 ? value + 8 : target;
        } else if (target < value) {
            bar->mover.handle = (int64_t) value - target > 4 ? value - 4 : target;
        }
    }
    left = x + 80;
    inset = x - 112;
    right = inset + g_hudReferenceViewportWidth;
    fade = &g_gameSettings.hudFade;
    OnScreen_FillRectangle(left, (s32) ((f32) y + scale * 9.0f),
                  (s32) (left + ((int64_t) (right - left) * bar->mover.handle) / 100),
                  (s32) ((f32) y + scale * 15.0f), (unsigned char)red, (unsigned char)green, (unsigned char)blue,
                  (u8) (*fade * 180 / 255));
    if (which == 1) {
        shift = scale * 27.0f;
        OnScreen_DrawSpriteResource(514, 0, (s16) (x + 70), (s16) (s32) (bar->mover.y + shift), 1.0f, scale * 1.5f, which, (0xffffff00u | (u8)(*fade)));
        OnScreen_DrawSpriteResource(515, 0, (s16) (g_hudReferenceViewportWidth + x - 109), (s16) (s32) (bar->mover.y + shift), 1.0f, scale * 1.5f, which, (0xffffff00u | (u8)(*fade)));
        OnScreen_SetupTextRendering();
        OnScreen_SetTextScale(0.4f, scale * 0.4f);
        OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
        Onscrn_DrawText(((void *)(hud->bars[0].label)), left, y - 2, *fade, 0, 0, 1.0f, 1.0f);
#line 116
    } else {
        OnScreen_SetupTextRendering();
        OnScreen_SetTextScale(0.4f, scale * 0.4f);
        OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
        Onscrn_DrawText(((void *)(hud->bars[1].label)), left, y - 2, *fade, 0, 0, 1.0f, 1.0f);
#line 121
    }
}

/* 802A8A94.CPP */
static inline void rectangle(s32 x0,s32 y0,s32 x1,s32 y1,s32 r,s32 g,s32 b,s32 a) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    Hud_ArtFill((f32)x0, (f32)y0, (f32)x1, (f32)y1, (u8)r, (u8)g, (u8)b, (u8)a);
}

extern void *Scene_StartWorldEffect(void *world, s32 effectId, s32 flags, s32 extra);

extern void Text_DrawTileGridF(void *handle, s32 index, f32 initialX, f32 initialY, f32 scaleX, f32 scaleY, s32 scaled, u32, int, int);


/* Takes the next word of the mover's script. */
static s32 script_operand(COverlay *m) {
    return *((s32 *)ptr_postinc(&(m->script), (long)sizeof(s32)));
}

/* The next word of the script as a coordinate or a rate. */
static f32 script_number(COverlay *m) {
    const s32 value = script_operand(m);
    return (f32)value;
}

static void end_script(COverlay *m, s32 state) {
    m->state = state;
    m->script = (void *)(0);
}

/* Starts a glide to a point over a count of frames. A glide of no frames arrives in one. */
static void start_glide(COverlay *m) {
    m->active = 1;
    m->state = 4;
    m->targetX = script_number(m);
    m->targetY = script_number(m);
    const s32 frames = script_operand(m);
    m->rate = frames > 0 ? 1.0f / (f32)frames : 1.0f;
}

/* Runs one command of the script. Returns true when the next command runs at once. */
static bool run_script_command(COverlay *m) {
    if ((uintptr_t)(m->script) == 0) {
        m->state = 1;
        return false;
    }
    switch (script_operand(m)) {
    case 6:
        end_script(m, 0);
        return false;
    case 1:
        m->x = script_number(m);
        m->y = script_number(m);
        return true;
    case 2:
        m->state = 3;
        m->wait = script_operand(m);
        return false;
    case 3:
        start_glide(m);
        return false;
    case 4:
        m->active = 1;
        m->state = 5;
        m->velY = 0.0f;
        m->accelY = script_number(m) * (1.0f / 65536.0f);
        return false;
    case 5:
        m->active = 1;
        m->state = 6;
        m->velX = 0.0f;
        m->accelX = script_number(m) * (1.0f / 65536.0f);
        return false;
    default:
        end_script(m, 1);
        return false;
    }
}

static bool near_zero(f32 delta) {
    return (delta < 0.0f ? -delta : delta) < 0.25f;
}

/* Moves a gliding mover toward its target. Returns true once it arrives. */
static bool step_glide(COverlay *m) {
    const f32 dx = (m->targetX - m->x) * m->rate;
    const f32 dy = (m->targetY - m->y) * m->rate;

    m->x += dx;
    m->y += dy;
    if (!near_zero(dx) || !near_zero(dy)) {
        return false;
    }
    m->x = m->targetX;
    m->y = m->targetY;
    return true;
}

/* Lets a mover fall. Returns true once it left the screen. */
static bool step_fall(COverlay *m, s32 bottom) {
    m->y += m->velY;
    m->velY += m->accelY;
    if ((f32)bottom < m->y || m->y < -90.0f) {
        m->active = 0;
        return true;
    }
    return false;
}

/* Lets a mover slide. Returns true once it left the screen. */
static bool step_slide(COverlay *m, s32 right) {
    m->x += m->velX;
    m->velX += m->accelX;
    if ((f32)right < m->x || m->x < -90.0f) {
        m->active = 0;
        return true;
    }
    return false;
}

/* Advances the mover in its state. Returns true when its next script command is due. */
static bool step_mover(COverlay *m, s32 bottom, s32 right) {
    switch (m->state) {
    case 2:
        return run_script_command(m);
    case 3:
        return m->wait-- <= 0;
    case 4:
        return step_glide(m);
    case 5:
        return step_fall(m, bottom);
    case 6:
        return step_slide(m, right);
    default:
        return false;
    }
}

void OnScreen_UpdateMoverScript(COverlay *m) {
    /* A script, its waits and its glides count authored frames. */
    if (!Game_AuthoredFrameDue()) {
        return;
    }
    const s32 bottom = g_hudReferenceViewportHeight + 96;
    const s32 right = g_hudReferenceViewportWidth + 96;
    while (step_mover(m, bottom, right)) {
        m->state = 2;
    }
}

void OnScreen_DrawBevelBox(s32 x0,s32 y0,s32 x1,s32 y1,s32 border,s32 invert,s32 red,s32 green,s32 blue,s32 alpha) {
    const u8 color[4] = {(u8)red, (u8)green, (u8)blue, (u8)alpha};
    const u8 r=color[0],g=color[1],b=color[2],a=color[3];
    const s32 lightR=(s32)(invert ? (u32)r>>1U : (u32)r<<1U);
    const s32 lightG=(s32)(invert ? (u32)g>>1U : (u32)g<<1U);
    const s32 lightB=(s32)(invert ? (u32)b>>1U : (u32)b<<1U);
    const s32 darkR=(s32)(invert ? (u32)r<<1U : (u32)r>>1U);
    const s32 darkG=(s32)(invert ? (u32)g<<1U : (u32)g>>1U);
    const s32 darkB=(s32)(invert ? (u32)b<<1U : (u32)b>>1U);
    rectangle(x0,y0,x1,y1,r,g,b,a);
    rectangle(x0,y0,x1,y0+border,lightR,lightG,lightB,a);
    rectangle(x1-border,y0,x1,y1,lightR,lightG,lightB,a);
    rectangle(x0,y1-border,x1,y1,darkR,darkG,darkB,a);
    rectangle(x0,y0,x0+border,y1,darkR,darkG,darkB,a);
}

/* Writes the decimal digits of a number, lowest first and the sign as digit 10 last. Returns their count. */
static s32 split_digits(s32 value, s32 minDigits, s32 digits[5]) {
    s32 count = 0;
    s32 magnitude = value < 0 ? -value : value;

    do {
        digits[count++] = magnitude % 10;
        magnitude /= 10;
    } while (magnitude || count < minDigits);
    if (value < 0) {
        digits[count++] = 10;
    }
    return count;
}

void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32 scaled, s32 rightAlign, s32 minDigits, u32 rgba) {
    const struct {
        bool rightAlign;
        s32 minDigits;
    } layout = {rightAlign != 0, minDigits};
    const bool badWidth = layout.minDigits < 0 || layout.minDigits > 4;
    const bool badValue = value < -9999 || value > 9999;
    if (badWidth || badValue)
        return;
    if (!scaled)
        size = scaleY = 1.0f;
    if (size <= 0 || scaleY <= 0)
        return;
    void *sprites = Scene_StartWorldEffect(&g_world, 4, 16, 1);
    if (!sprites)
        return;

    /* Store the sign in the same run as the digits so either edge anchors the whole number. */
    s32 digits[5];
    const s32 count = split_digits(value, layout.minDigits, digits);

    struct CacheResourceNode *font = sprites;
    for (s32 i = 0; i < count; ++i) {
        const s32 digit = digits[layout.rightAlign ? i : count - 1 - i];
        const f32 advance = (digit == 1 ? 0.7f : 1.0f) * (size * 13.0f) * Hud_TextAspectScale();
        if (layout.rightAlign)
            x -= advance;
        Text_DrawTileGridF(font, digit, x, y, size, scaleY, 1, rgba, -1, 0);
        if (!layout.rightAlign)
            x += advance;
    }
    Cache_UnlockResource(0, font);
}

void OnScreen_SetupTextRendering(void) {
    g_creditsTextDrawingEnabled = 0;
    OnScreen_SetTextColors(140, 140, 140, 140, 140, 140);
    OnScreen_SetTextScale(g_onscreenDefaultTextScale, g_onscreenDefaultTextScale);
}

void OnScreen_LoadTextTileModeOne(void) {
    g_creditsTextDrawingEnabled = 1;
}

void OnScreen_LoadTextTileModeTwo(void) {
    g_creditsTextDrawingEnabled = 2;
}
