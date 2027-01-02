/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge and hostile inputs of the HUD, the on screen draws, the item menu and the data units. */
#include <stdarg.h>
#include <stdbool.h>
#include <string.h>

#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "renderer/r_plugin.h"
#include "sys/sys_public.h"

#include "../test_text.h"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "test_edges.h"

Recording g_record;
uint32_t g_targetWidth, g_targetHeight;
void *g_resourceTable;
jmp_buf g_fatalJump;
int g_fatalArmed;

extern int32_t g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;

_Noreturn void G_Fatal(const char *format, ...) {
    if (g_fatalArmed) {
        g_fatalArmed = 0;
        ++g_record.fatals;
        longjmp(g_fatalJump, 1);
    }
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    (void)fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

bool Sys_SetRenderSize(uint32_t width, uint32_t height) {
    (void)width;
    (void)height;
    return true;
}

bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    *width = g_targetWidth;
    *height = g_targetHeight;
    return true;
}

int g_unseenFrames;
int g_presentedFrames;
static bool s_recordingUnseen;

int R_FrameBegin(uint32_t width, uint32_t height) {
    (void)width;
    (void)height;
    s_recordingUnseen = false;
    return MOTECH_OK;
}

int R_FrameReplay(uint32_t width, uint32_t height) {
    (void)width;
    (void)height;
    return MOTECH_OK;
}

bool R_FrameReplayable(void) {
    return true;
}

int R_FrameUnseen(void) {
    s_recordingUnseen = true;
    ++g_unseenFrames;
    return MOTECH_OK;
}

int R_FrameDrop(void) {
    return MOTECH_OK;
}

/* As the renderer does, the fake refuses to finish a frame that no picture shows. */
static int end_frame(void *self) {
    (void)self;
    if (s_recordingUnseen) {
        return MOTECH_ERR_CONTRACT;
    }
    ++g_presentedFrames;
    return MOTECH_OK;
}

const MoTechRendererApi *R_RendererApi(void) {
    static const MoTechRendererApi api = {.end_frame = end_frame};
    return &api;
}

int R_HudBegin(int player, const R_Viewport *view) {
    (void)player;
    ++g_record.begins;
    g_record.viewX = view->x;
    g_record.viewY = view->y;
    g_record.viewWidth = view->width;
    g_record.viewHeight = view->height;
    return MOTECH_OK;
}

int R_HudEnd(void) {
    ++g_record.ends;
    return MOTECH_OK;
}

int R_HudDepthClear(void) {
    return MOTECH_OK;
}

int R_HudFill(float x0, float y0, float x1, float y1, const uint8_t rgba[4]) {
    ++g_record.fills;
    g_record.fill[0] = x0;
    g_record.fill[1] = y0;
    g_record.fill[2] = x1;
    g_record.fill[3] = y1;
    memcpy(g_record.color, rgba, 4);
    return MOTECH_OK;
}

R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    /* Read every texel, so a short buffer is a sanitizer finding. */
    volatile unsigned sum = 0;
    for (size_t i = 0; i < (size_t)width * height * 4u; ++i) {
        sum = sum + rgba8[i];
    }
    ++g_record.textures;
    g_record.textureWidth = width;
    g_record.textureHeight = height;
    const size_t bytes = (size_t)width * height * 4u;
    memcpy(g_record.texels, rgba8, bytes < sizeof g_record.texels ? bytes : sizeof g_record.texels);
    return 1;
}

int R_HudImage(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4],
               R_BlendMode blend) {
    (void)texture;
    (void)blend;
    ++g_record.images;
    g_record.quad[0] = quad->x0;
    g_record.quad[1] = quad->y0;
    g_record.quad[2] = quad->x1;
    g_record.quad[3] = quad->y1;
    g_record.uv[0] = quad->u0;
    g_record.uv[1] = quad->v0;
    g_record.uv[2] = quad->u1;
    g_record.uv[3] = quad->v1;
    memcpy(g_record.color, rgba, 4);
    return MOTECH_OK;
}

int R_HudPicture(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4]) {
    ++g_record.pictures;
    return R_HudImage(texture, quad, rgba, R_BLEND_ALPHA);
}

int R_HudPicturePlay(R_TextureHandle texture, const R_ImagePlay *play, const R_Quad *quad, const uint8_t rgba[4]) {
    (void)play;
    return R_HudPicture(texture, quad, rgba);
}

int R_HudTextXY(const char *utf8, float x, float y, float scale_x, float scale_y,
                const uint8_t rgba[4]) {
    ++g_record.texts;
    Test_Text(g_record.text, sizeof g_record.text, "%s", utf8);
    g_record.textX = x;
    g_record.textY = y;
    g_record.textScaleX = scale_x;
    g_record.textScaleY = scale_y;
    memcpy(g_record.color, rgba, 4);
    return MOTECH_OK;
}

void R_FontRemember(int language, unsigned code, const uint8_t *texels, int width, int height) {
    (void)language;
    (void)code;
    (void)texels;
    (void)width;
    (void)height;
    ++g_record.remembered;
}

void R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width, int height,
                        int cell_width) {
    (void)language;
    (void)code;
    (void)texels;
    (void)width;
    (void)height;
    (void)cell_width;
    ++g_record.cells;
}

int R_FontLookup(int language, unsigned code, R_FontGlyph *out) {
    (void)language;
    (void)code;
    (void)out;
    return 1;
}

unsigned R_FontGeneration(void) {
    return 0;
}

void R_FontLanguageSet(int language) {
    (void)language;
}

int R_FontLanguage(void) {
    return 0;
}

int R_FontLayoutXY(int language, const char *utf8, float x, float y, float scale_x, float scale_y, MoTechGlyphPlace *out,
                   size_t capacity, size_t *count) {
    (void)language;
    (void)utf8;
    (void)x;
    (void)y;
    (void)scale_x;
    (void)scale_y;
    (void)out;
    (void)capacity;
    *count = 0;
    return MOTECH_OK;
}

void Test_Reset(void) {
    memset(&g_record, 0, sizeof g_record);
}

void Test_Frame(uint32_t width, uint32_t height) {
    g_targetWidth = width;
    g_targetHeight = height;
    g_hudReferenceViewportWidth = 480;
    g_hudReferenceViewportHeight = 360;
    Hud_FrameOpen();
    Test_Reset();
}

void Test_FrameEnd(void) {
    Hud_FrameDiscard();
}

int main(void) {
    Test_Hud();
    Test_Onscrn();
    Test_ItemMenu();
    Test_Data();
    puts("gamecore, onscrn, itemmenu and system edges passed");
    return 0;
}
