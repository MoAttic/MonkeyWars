/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file ui_boot.c
 * @brief The UI plugin lifecycle, live VFS hot-reload, and per-frame draw with backdrop progress overlay.
 */
#include "ui_boot.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "qcommon/com_format.h"
#include "renderer/r_text_shadow.h"
#include "steel_pack.h"
#include "sys/sys_boot_bar.h"
#include "sys/sys_extract_paint.h"
#include "ui_assets.h"
#include "ui_boot_notice.h"
#include "ui_console.h"
#include "ui_cursor.h"
#include "ui_fade.h"
#include "ui_message.h"
#include "ui_scene.h"
#include "ui_screen.h"
#include "ui_text.h"

static UI_Assets *g_assets;

static struct {
    bool active;
    float fraction;
    /* At most what the boot bar lays out, so a caption never takes the bar down with it. */
    char stage[SYS_BOOT_TEXT_MAX + 1];
    char activity[SYS_BOOT_TEXT_MAX + 1];
    uint64_t milliseconds;
} g_overlay;

/* The held extraction screen of a start that extracted a ROM (ui_unpack_hold.h). */
static const MoTechExtractScreen *g_extract;
static const SysBootFont *g_extract_font;

/**
 * Copies a caption into what the boot font sets: capitals, a character outside the atlas as a question mark, cut to the
 * most the bar lays out. A caption with no ink is left empty.
 * @param out receives the caption
 * @param stage the caption asked for
 */
static void caption_copy(char out[SYS_BOOT_TEXT_MAX + 1], const char *stage)
{
    size_t length = 0;
    bool inked = false;
    for (; length < SYS_BOOT_TEXT_MAX && stage[length]; ++length) {
        unsigned char c = (unsigned char)stage[length];
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - 'a' + 'A');
        const bool held = c >= SYS_BOOT_FONT_FIRST && c < SYS_BOOT_FONT_FIRST + SYS_BOOT_FONT_COUNT;
        out[length] = held ? (char)c : '?';
        inked = inked || out[length] != ' ';
    }
    out[inked ? length : 0] = '\0';
}

int UI_Boot(MoTechVfs *vfs)
{
    UI_Shutdown();
    int status = UI_AssetsLoad(vfs, mwui_theme_shared(), &g_assets);
    if (status == MOTECH_OK)
        status = SteelPack_Load(vfs);
    if (status == MOTECH_OK)
        status = UI_ScreenBind(g_assets, vfs);
    if (status == MOTECH_OK)
        status = UI_CursorLoad(vfs);
    if (status != MOTECH_OK)
        UI_Shutdown();
    return status;
}

int UI_Reload(MoTechVfs *vfs)
{
    if (!vfs)
        return MOTECH_ERR_INVALID;
    UI_Assets *fresh = nullptr;
    int status = UI_AssetsLoad(vfs, mwui_theme_shared(), &fresh);
    if (status != MOTECH_OK)
        return status;
    status = SteelPack_Load(vfs);
    if (status != MOTECH_OK) {
        UI_AssetsFree(fresh);
        return status;
    }
    UI_Assets *old = g_assets;
    g_assets = fresh;
    status = UI_ScreenBind(g_assets, vfs);
    if (status != MOTECH_OK) {
        g_assets = old;
        UI_AssetsFree(fresh);
        return status;
    }
    UI_AssetsFree(old);
    /* The fresh set holds no screen images: every layer's top screen loads its own again. */
    for (int layer = 0; layer < UI_LAYER_COUNT; ++layer) {
        const int top = UI_ScreenTop(layer);
        if (top >= 0)
            (void)UI_ScreenRefresh(top);
    }
    return MOTECH_OK;
}

void UI_ProgressOverlaySet(bool active, float fraction, const char *stage)
{
    g_overlay.active = active;
    g_overlay.fraction = sys_progress_clamp(fraction);
    if (stage && stage[0])
        caption_copy(g_overlay.stage, stage);
    else if (!active)
        g_overlay.stage[0] = '\0';
    if (!active)
        g_overlay.activity[0] = '\0';
}

void UI_ProgressOverlayLive(const char *activity, uint64_t milliseconds)
{
    Com_Text(g_overlay.activity, sizeof g_overlay.activity, "%.*s", (int)SYS_BOOT_TEXT_MAX, activity ? activity : "");
    g_overlay.milliseconds = milliseconds;
}

void UI_BootExtractSet(const MoTechExtractScreen *screen, const SysBootFont *font)
{
    g_extract = font ? screen : nullptr;
    g_extract_font = screen ? font : nullptr;
}

void UI_Shutdown(void)
{
    UI_BootExtractSet(nullptr, nullptr);
    UI_BootNoticeSet(false);
    g_overlay.active = false;
    g_overlay.stage[0] = '\0';
    g_overlay.activity[0] = '\0';
    UI_FadeReset();
    UI_ScreenReset();
    UI_SceneClearAll();
    (void)UI_ScreenBind(nullptr, nullptr);
    SteelPack_Unload();
    UI_CursorUnload();
    UI_AssetsFree(g_assets);
    g_assets = nullptr;
}

/**
 * Binds a font of the assets as a boot font: Sprite 2 for the boot bar, Font 1 for the port notice. It is bound on every
 * frame that shows it and never kept, so it cannot outlive the atlas it borrows.
 * @param font the font of the assets
 * @param out receives the boot font
 * @return false when the atlas is not a 16 by 6 grid of cells the boot bar takes
 */
static bool boot_font(const UI_Font *font, SysBootFont *out)
{
    const MoTechImage *bank = font ? font->banks[0] : nullptr;
    if (!bank || !bank->rgba)
        return false;
    uint8_t widths[SYS_BOOT_FONT_COUNT];
    for (unsigned i = 0; i < SYS_BOOT_FONT_COUNT; i++)
        widths[i] = font->metrics.widths[i] > 0 ? (uint8_t)font->metrics.widths[i] : 0;
    if (!sys_boot_font_init(out, bank->rgba, bank->width, bank->height, UI_FONT_GUTTER, widths,
                            font->metrics.letter_spacing))
        return false;
    out->smooth = true;
    return true;
}

/**
 * Draws a laid out line of the boot font through the renderer table: a dark shadow, then the glyphs in the given color.
 * @param renderer the renderer
 * @param atlas the image of the font's atlas
 * @param font the font whose atlas the glyphs show
 * @param text the line
 * @param color the glyph color
 * @param target_h the target height, which sets the shadow offset
 * @return MOTECH_OK or the first status the renderer refused with
 */
static int emit_boot_text(const MoTechRendererApi *renderer, const MoTechImage *atlas, const SysBootFont *font,
                          const SysBootText *text, MoTechColor color, float target_h)
{
    const float shadow = R_TextShadowOffset(target_h);
    for (int pass = 0; pass < 2; pass++) {
        const float offset = pass == 0 ? shadow : 0.0f;
        for (uint32_t i = 0; i < text->count; i++) {
            const SysBootGlyph *g = &text->glyphs[i];
            const MoTechQuad quad = {
                .dst = {g->x + offset, g->y + offset, g->w, g->h},
                .src = {g->u0 * (float)font->width, g->v0 * (float)font->height, (g->u1 - g->u0) * (float)font->width,
                        (g->v1 - g->v0) * (float)font->height},
                .image = atlas,
                .color = pass == 0 ? (MoTechColor){0, 0, 0, 200} : color,
            };
            const int status = renderer->draw_quad(renderer->self, &quad);
            if (status != MOTECH_OK)
                return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Draws one rectangle of the boot bar, nothing for an empty one.
 * @param renderer the renderer
 * @param rect the rectangle
 * @param color its color
 * @return MOTECH_OK or the status the renderer refused with
 */
static int emit_bar_rect(const MoTechRendererApi *renderer, SysBarRect rect, MoTechColor color)
{
    if (rect.width == 0 || rect.height == 0)
        return MOTECH_OK;
    const MoTechQuad quad = {
        .dst = {(float)rect.x, (float)rect.y, (float)rect.width, (float)rect.height},
        .color = color,
    };
    return renderer->draw_quad(renderer->self, &quad);
}

/**
 * Draws the loading screen: the same bar and log the start draws (sys_boot_bar.h).
 * @param assets the assets whose menu font the lines are set in
 * @param renderer the renderer
 * @param target_w the target width, checked by the caller
 * @param target_h the target height, checked by the caller
 * @param veil the alpha of the black under the bar: the rock shows through part of it, the held bar is opaque
 * @param log the lines and the fill
 * @return MOTECH_OK or the status the renderer refused with
 */
static int draw_progress_overlay(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w,
                                 float target_h, uint8_t veil, const SysBootLog *log)
{
    const MoTechQuad under = {
        .dst = {0.0f, 0.0f, target_w, target_h},
        .color = {0, 0, 0, veil},
    };
    int status = renderer->draw_quad(renderer->self, &under);
    if (status != MOTECH_OK)
        return status;

    SysBootFont font;
    static SysBootScene scene;
    if (!boot_font(UI_AssetsHudFont(assets), &font) ||
        !sys_boot_scene(&font, (uint32_t)target_w, (uint32_t)target_h, log, &scene)) {
        static bool reported;
        if (!reported)
            (void)fprintf(stderr, "ui: the boot bar overlay cannot lay out its text\n");
        reported = true;
        return MOTECH_OK;
    }
    const MoTechImage *atlas = UI_AssetsHudFont(assets)->banks[0];
    SysBarQuad quads[SYS_BAR_QUADS];
    const uint32_t count = sys_progress_quads(&scene.bar, quads);
    for (uint32_t i = 0; status == MOTECH_OK && i < count; ++i)
        status = emit_bar_rect(renderer, quads[i].rect, (MoTechColor){quads[i].rgb[0], quads[i].rgb[1], quads[i].rgb[2], 255});
    for (uint32_t i = 0; status == MOTECH_OK && i < scene.count; ++i) {
        const SysBootRow *row = &scene.rows[i];
        uint8_t name[3], state[3];
        sys_boot_color(row->step, false, name);
        sys_boot_color(row->step, true, state);
        status = emit_boot_text(renderer, atlas, &font, &row->name, (MoTechColor){name[0], name[1], name[2], 255}, target_h);
        if (status == MOTECH_OK)
            status = emit_boot_text(renderer, atlas, &font, &row->state, (MoTechColor){state[0], state[1], state[2], 255},
                                    target_h);
    }
    uint8_t white[3];
    sys_boot_color(SYS_BOOT_STEP_RUNNING, false, white);
    const SysBootText *const texts[] = {&scene.percent, &scene.activity};
    for (size_t i = 0; status == MOTECH_OK && i < sizeof texts / sizeof texts[0]; ++i)
        status = emit_boot_text(renderer, atlas, &font, texts[i], (MoTechColor){white[0], white[1], white[2], 255}, target_h);
    return status;
}

/** The color of the screen as the renderer takes it. */
static MoTechColor extract_color(MoTechExtractColor color)
{
    return (MoTechColor){(uint8_t)(color.r * 255.0f + 0.5f), (uint8_t)(color.g * 255.0f + 0.5f),
                         (uint8_t)(color.b * 255.0f + 0.5f), (uint8_t)(color.a * 255.0f + 0.5f)};
}

/**
 * Draws the held extraction screen: the rectangles of sys_extract_paint.h.
 * @param renderer the renderer
 * @param target_w the target width, checked by the caller
 * @param target_h the target height, checked by the caller
 * @return MOTECH_OK or the status the screen or the renderer refused with
 */
static int draw_extract(const MoTechRendererApi *renderer, float target_w, float target_h)
{
    static MoTechExtractFrame frame;
    static SysExtractPaint paint;
    static uint8_t wordmark[4u * SYS_EXTRACT_WORDMARK_MAX_W * SYS_EXTRACT_WORDMARK_MAX_H];
    static uint8_t checked[4u * SYS_EXTRACT_CHECK_MAX * SYS_EXTRACT_CHECK_MAX];
    static MoTechImage atlas, mark, check;
    int status = motech_extract_screen_frame(g_extract, target_w, target_h, &frame);
    if (status != MOTECH_OK)
        return status;
    uint32_t wide = 0, high = 0;
    sys_extract_wordmark_size(&frame, &wide, &high);
    if (mark.width != wide) {
        sys_extract_wordmark_draw(wordmark, wide, high);
        mark = (MoTechImage){.width = wide, .height = high, .rgba = wordmark};
    }
    sys_extract_check_size(&frame, &wide, &high);
    if (check.width != wide || check.height != high) {
        sys_extract_check_draw(checked, wide, high);
        check = (MoTechImage){.width = wide, .height = high, .rgba = checked};
    }
    atlas = (MoTechImage){.width = g_extract_font->width, .height = g_extract_font->height, .rgba = g_extract_font->rgba};
    const MoTechImage *const images[SYS_EXTRACT_SKINS] = {
        [SYS_EXTRACT_TEXT] = &atlas, [SYS_EXTRACT_WORDMARK] = &mark, [SYS_EXTRACT_CHECK] = &check};
    sys_extract_paint(&frame, g_extract_font, (uint32_t)target_w, (uint32_t)target_h, &paint);
    for (uint32_t i = 0; status == MOTECH_OK && i < paint.count; ++i) {
        const SysExtractQuad *q = &paint.quad[i];
        const MoTechImage *image = images[q->skin];
        MoTechQuad quad = {.dst = {q->x, q->y, q->w, q->h}, .image = image, .color = extract_color(q->color)};
        if (image) {
            /* Sizes are the distance of the edges in pixels: a rounded part of 1 would pass the edge of the image. */
            const float left = q->u0 * (float)image->width, top = q->v0 * (float)image->height;
            quad.src = (MoTechRect){left, top, q->u1 * (float)image->width - left, q->v1 * (float)image->height - top};
        }
        status = renderer->draw_quad(renderer->self, &quad);
    }
    return status;
}

/** The bar over the menus: one line naming the work, and its live text under the bar. */
static int draw_work(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h)
{
    SysBootLog log = {.fraction = g_overlay.fraction};
    sys_boot_log_live(&log, g_overlay.activity, g_overlay.milliseconds);
    if (g_overlay.stage[0])
        sys_boot_log_add(&log, g_overlay.stage, SYS_BOOT_STEP_RUNNING);
    return draw_progress_overlay(assets, renderer, target_w, target_h, 153, &log);
}

/* The letters of the copyright screen, the first original screen: capitals 6 rows tall in a picture 222 rows tall that
 * fills a 4:3 frame of the target. */
static constexpr float COPYRIGHT_CAPITAL_ROWS = 6.0f, COPYRIGHT_SCREEN_ROWS = 222.0f;

/**
 * Lays out the port notice: the sentences at the middle of the target, in the letter size of the copyright screen. They
 * shrink together when the widest one, or all of them stacked, would not fit.
 * @param font the boot font
 * @param notice the lines
 * @param count how many lines
 * @param target_w the target width
 * @param target_h the target height
 * @param out receives the lines
 * @return false when the font cannot set a line
 */
static bool port_notice_layout(const SysBootFont *font, const UI_BootNoticeLine *notice, int count, float target_w,
                                  float target_h, SysBootText out[UI_BOOT_NOTICE_LINES_MAX])
{
    float widest = 0.0f, tall = 0.0f; /* in heights of a line */
    for (int i = 0; i < count; ++i) {
        if (!sys_boot_capital_layout(font, notice[i].text, 0.0f, 0.0f, 1.0f, INFINITY, &out[i]))
            return false;
        widest = fmaxf(widest, out[i].right - out[i].left);
        tall += notice[i].gap + 1.0f;
    }
    const float frame_h = fminf(target_h, target_w * 0.75f);
    const float line_h = fminf(frame_h * COPYRIGHT_CAPITAL_ROWS / COPYRIGHT_SCREEN_ROWS,
                               fminf(target_w * 0.9f / widest, target_h * 0.6f / tall));
    float top = (target_h - tall * line_h) * 0.5f;
    for (int i = 0; i < count; ++i) {
        top += notice[i].gap * line_h;
        if (!sys_boot_capital_layout(font, notice[i].text, target_w * 0.5f, top, line_h, INFINITY, &out[i]))
            return false;
        top += line_h;
    }
    return true;
}

/**
 * Draws the port notice on black in Font 1, the font of the copyright screen, in the atlas's own shades.
 * @param assets the assets whose Font 1 the lines are set in
 * @param renderer the renderer
 * @param target_w the target width, checked by the caller
 * @param target_h the target height, checked by the caller
 * @return MOTECH_OK or the status the renderer refused with
 */
static int draw_port_notice(const UI_Assets *assets, const MoTechRendererApi *renderer, float target_w, float target_h)
{
    const MoTechQuad under = {.dst = {0.0f, 0.0f, target_w, target_h}, .color = {0, 0, 0, 255}};
    int status = renderer->draw_quad(renderer->self, &under);
    if (status != MOTECH_OK)
        return status;
    UI_BootNoticeLine notice[UI_BOOT_NOTICE_LINES_MAX];
    const int count = UI_BootNoticeLines(notice);
    SysBootFont font;
    SysBootText lines[UI_BOOT_NOTICE_LINES_MAX];
    const UI_Font *copyright = UI_AssetsPromptFont(assets);
    if (count == 0 || !boot_font(copyright, &font) ||
        !port_notice_layout(&font, notice, count, target_w, target_h, lines)) {
        static bool reported;
        if (!reported)
            (void)fprintf(stderr, "ui: the port notice cannot be laid out\n");
        reported = true;
        return MOTECH_OK;
    }
    for (int i = 0; status == MOTECH_OK && i < count; ++i)
        status = emit_boot_text(renderer, copyright->banks[0], &font, &lines[i], (MoTechColor){255, 255, 255, 255},
                                target_h);
    return status;
}

/** True for a target side a frame can be drawn at: above zero and no larger than the renderer takes. */
static bool frame_side(float side)
{
    return side > 0.0f && side <= (float)MOTECH_RENDER_MAX_DIMENSION;
}

int UI_FrameEmit(const UI_Assets *assets, const MoTechRendererApi *renderer, const MoTechConsole *console, float target_w,
                 float target_h, float design_h)
{
    if (!frame_side(target_w) || !frame_side(target_h))
        return MOTECH_ERR_INVALID;
    /* The held extraction screen lies under the scenes. The port notice follows it. */
    int status = MOTECH_OK;
    if (g_extract)
        status = draw_extract(renderer, target_w, target_h);
    else if (UI_BootNoticeShown())
        status = draw_port_notice(assets, renderer, target_w, target_h);
    if (status == MOTECH_OK)
        status = UI_SceneEmit(assets, renderer, target_w, target_h);
    /* The session veil covers the whole frame the scenes drew, the title and every menu screen, and lies under the
     * startup bar and the console, as the cartridge fades the whole frame it built. */
    if (status == MOTECH_OK)
        status = UI_FadeEmit(renderer, target_w, target_h);
    if (status == MOTECH_OK)
        status = UI_MessageEmit(assets, renderer, target_w, target_h);
    if (status == MOTECH_OK && g_overlay.active)
        status = draw_work(assets, renderer, target_w, target_h);
    if (status == MOTECH_OK && console)
        status = UI_ConsoleEmit(assets, renderer, console, target_w, target_h, design_h);
    return status;
}

int UI_Draw(const MoTechRendererApi *renderer, MoTechConsole *console, float target_w, float target_h, float design_h)
{
    if (!g_assets)
        return MOTECH_ERR_CONTRACT;
    int status = console ? UI_ConsoleFit(g_assets, console, target_w, target_h, design_h) : MOTECH_OK;
    if (status == MOTECH_OK)
        status = UI_FrameEmit(g_assets, renderer, console, target_w, target_h, design_h);
    if (status == MOTECH_OK)
        status = UI_CursorSync(nullptr);
    if (status == MOTECH_OK) {
        float px, py;
        bool hovering = false;
        if (UI_CursorPointerGet(&px, &py) && target_w > 0.0f && target_h > 0.0f)
            hovering = UI_SceneHitAt(px / target_w, py / target_h) != 0;
        status = UI_CursorApply(design_h, hovering);
    }
    return status;
}
