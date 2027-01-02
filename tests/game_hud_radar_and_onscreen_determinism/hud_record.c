/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "hud_record.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "sys/sys_public.h"
#include "test_check.h"

#include "COMMON/ITEMRECAT20V1.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "GFX/TEXTURE_TILE_TYPES.H"

HudRecording g_hudRecording;
int g_hudOption;

static uint8_t s_poison;
static uint32_t s_targetWidth, s_targetHeight;
static int s_player;

enum {
    RESOURCE_SLOTS = 32,
    TILE_BYTES = HUD_TILE_SIDE * HUD_TILE_SIDE / 2,
    BLOCK_BYTES = 8 + TILE_BYTES,
    GRID_BYTES = 8 + BLOCK_BYTES,
    TABLE_BYTES = 8 + HUD_RESOURCE_ENTRIES * 8,
    RESOURCE_BYTES = TABLE_BYTES + HUD_RESOURCE_ENTRIES * GRID_BYTES
};

/** One on screen image resource: a table of one tile intensity grids, each with texels of its own.
 */
typedef struct FakeResource {
    void *table; /* first, as the game reads a resource handle */
    int id;
    bool named; /* its textures are in the table of this recording */
    _Alignas(8) uint8_t bytes[RESOURCE_BYTES];
} FakeResource;

static FakeResource s_resources[RESOURCE_SLOTS];
static int s_resourceCount;

/** Names the texels of a registered texture, to tell the records which resource entry they draw. */
typedef struct TextureName {
    uint32_t handle;
    int resource;
    int entry;
} TextureName;

enum { TEXTURE_SLOTS = 4096 };

/** Open addressed by handle. A handle of 0 marks a free slot. */
static TextureName s_textures[TEXTURE_SLOTS];
static size_t s_textureCount;

/** Gives the slot of a handle, or the free one it would take. */
static TextureName *textureSlot(uint32_t handle) {
    size_t at = handle % TEXTURE_SLOTS;
    while (s_textures[at].handle != 0 && s_textures[at].handle != handle) {
        at = (at + 1u) % TEXTURE_SLOTS;
    }
    return &s_textures[at];
}

uint64_t Hud_Hash(uint64_t digest, const void *data, size_t size) {
    const uint8_t *bytes = data;
    for (size_t i = 0; i < size; ++i) {
        digest = (digest ^ bytes[i]) * 0x100000001b3ULL;
    }
    return digest;
}

void Hud_RecordReset(uint8_t poison, uint32_t targetWidth, uint32_t targetHeight) {
    memset(&g_hudRecording, poison, sizeof g_hudRecording);
    g_hudRecording.count = 0;
    g_hudRecording.total = 0;
    g_hudRecording.locks = 0;
    g_hudRecording.digest = 0xcbf29ce484222325ULL;
    s_poison = poison;
    s_targetWidth = targetWidth;
    s_targetHeight = targetHeight;
    s_player = 0;
    R_FontClear();
    s_textureCount = 0;
    memset(s_textures, 0, sizeof s_textures);
    for (int i = 0; i < s_resourceCount; ++i) {
        s_resources[i].named = false;
    }
}

void Hud_RecordClear(void) {
    g_hudRecording.count = 0;
    g_hudRecording.total = 0;
}

/** Adds whole numbers to a digest, one step for each. */
static uint64_t hashWords(uint64_t digest, const uint32_t *words, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        digest = (digest ^ words[i]) * 0x100000001b3ULL;
    }
    return digest;
}

/** Hashes a record field by field, so padding never reaches the digest, and keeps it. */
static void keep(const HudRecord *record) {
    uint64_t d = g_hudRecording.digest;
    const uint32_t head[4] = {(uint32_t)record->kind, (uint32_t)record->player,
                              (uint32_t)record->resource, (uint32_t)record->entry};
    d = hashWords(d, head, 4);
    d = Hud_Hash(d, record->box, sizeof record->box);
    d = Hud_Hash(d, record->uv, sizeof record->uv);
    d = Hud_Hash(d, record->rgba, sizeof record->rgba);
    d = Hud_Hash(d, record->text, strlen(record->text));
    g_hudRecording.digest = d;
    ++g_hudRecording.total;
    if (g_hudRecording.count < HUD_RECORD_CAPACITY) {
        g_hudRecording.records[g_hudRecording.count++] = *record;
    }
}

static HudRecord blank(HudRecordKind kind) {
    HudRecord record = {0};
    record.kind = kind;
    record.player = s_player;
    record.resource = -1;
    record.entry = -1;
    return record;
}

void *real_malloc(size_t size) __asm__("__real_malloc");
void *wrap_malloc(size_t size) __asm__("__wrap_malloc");
void *wrap_malloc(size_t size) {
    void *block = real_malloc(size);
    if (block != NULL) {
        memset(block, s_poison, size);
    }
    return block;
}

bool wrap_Sys_SetRenderSize(uint32_t width, uint32_t height) __asm__("__wrap_Sys_SetRenderSize");
bool wrap_Sys_SetRenderSize(uint32_t width, uint32_t height) {
    return width == 0 && height == 0;
}

bool wrap_Sys_RenderTargetSize(uint32_t *width,
                               uint32_t *height) __asm__("__wrap_Sys_RenderTargetSize");
bool wrap_Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    *width = s_targetWidth;
    *height = s_targetHeight;
    return true;
}

void *wrap_Sys_Engine(void) __asm__("__wrap_Sys_Engine");
void *wrap_Sys_Engine(void) {
    return NULL;
}

void *wrap_motech_engine_cvars(void *engine) __asm__("__wrap_motech_engine_cvars");
void *wrap_motech_engine_cvars(void *engine) {
    return engine;
}

int wrap_Sys_CvarInt(const void *registry, const char *name,
                     int *value) __asm__("__wrap_Sys_CvarInt");
int wrap_Sys_CvarInt(const void *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = g_hudOption;
    return MOTECH_OK;
}

int wrap_R_FrameBegin(uint32_t width, uint32_t height) __asm__("__wrap_R_FrameBegin");
int wrap_R_FrameBegin(uint32_t width, uint32_t height) {
    Test_Check(width == s_targetWidth && height == s_targetHeight,
               "the frame opens at the target size");
    return MOTECH_OK;
}

int wrap_R_FrameDrop(void) __asm__("__wrap_R_FrameDrop");
int wrap_R_FrameDrop(void) {
    return MOTECH_OK;
}

R_TextureHandle wrap_R_RegisterTexture(uint32_t width, uint32_t height,
                                       const uint8_t *rgba8) __asm__("__wrap_R_RegisterTexture");
R_TextureHandle wrap_R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    const uint32_t size[2] = {width, height};
    uint64_t d = hashWords(0xcbf29ce484222325ULL, size, 2);
    d = Hud_Hash(d, rgba8, (size_t)width * height * 4u);
    g_hudRecording.digest = Hud_Hash(g_hudRecording.digest, &d, sizeof d);
    return (R_TextureHandle)(d >> 32u) | 1u;
}

int wrap_R_HudBegin(int player, const R_Viewport *view) __asm__("__wrap_R_HudBegin");
int wrap_R_HudBegin(int player, const R_Viewport *view) {
    s_player = player;
    HudRecord record = blank(HUD_RECORD_PASS);
    record.box[0] = (float)view->x;
    record.box[1] = (float)view->y;
    record.box[2] = (float)view->width;
    record.box[3] = (float)view->height;
    keep(&record);
    return MOTECH_OK;
}

int wrap_R_HudEnd(void) __asm__("__wrap_R_HudEnd");
int wrap_R_HudEnd(void) {
    return MOTECH_OK;
}

int wrap_R_HudDepthClear(void) __asm__("__wrap_R_HudDepthClear");
int wrap_R_HudDepthClear(void) {
    const HudRecord record = blank(HUD_RECORD_DEPTH);
    keep(&record);
    return MOTECH_OK;
}

int wrap_R_HudFill(float x0, float y0, float x1, float y1,
                   const uint8_t rgba[4]) __asm__("__wrap_R_HudFill");
int wrap_R_HudFill(float x0, float y0, float x1, float y1, const uint8_t rgba[4]) {
    HudRecord record = blank(HUD_RECORD_FILL);
    record.box[0] = x0;
    record.box[1] = y0;
    record.box[2] = x1;
    record.box[3] = y1;
    memcpy(record.rgba, rgba, sizeof record.rgba);
    keep(&record);
    return MOTECH_OK;
}

int wrap_R_HudImage(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4],
                    R_BlendMode blend) __asm__("__wrap_R_HudImage");
int wrap_R_HudImage(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4],
                    R_BlendMode blend) {
    HudRecord record = blank(HUD_RECORD_IMAGE);
    Test_Check(blend == R_BLEND_ALPHA, "a HUD image is alpha blended");
    /* R_Quad is the rectangle then the texture coordinates, eight floats. */
    _Static_assert(sizeof(R_Quad) == 8 * sizeof(float), "a quad is eight floats");
    memcpy(record.box, quad, sizeof record.box);
    memcpy(record.uv, (const uint8_t *)quad + sizeof record.box, sizeof record.uv);
    memcpy(record.rgba, rgba, sizeof record.rgba);
    const TextureName *name = textureSlot(texture);
    if (name->handle == texture) {
        record.resource = name->resource;
        record.entry = name->entry;
    }
    g_hudRecording.digest = Hud_Hash(g_hudRecording.digest, &texture, sizeof texture);
    keep(&record);
    return MOTECH_OK;
}

/* A whole picture is recorded as the alpha blended image it is. */
int wrap_R_HudPicture(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4]) __asm__("__wrap_R_HudPicture");
int wrap_R_HudPicture(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4]) {
    return wrap_R_HudImage(texture, quad, rgba, R_BLEND_ALPHA);
}

/* An icon that turns is the picture it stands on, with the entries it runs through beside it. */
int wrap_R_HudPicturePlay(R_TextureHandle texture, const R_ImagePlay *play, const R_Quad *quad,
                          const uint8_t rgba[4]) __asm__("__wrap_R_HudPicturePlay");
int wrap_R_HudPicturePlay(R_TextureHandle texture, const R_ImagePlay *play, const R_Quad *quad,
                          const uint8_t rgba[4]) {
    const int status = wrap_R_HudImage(texture, quad, rgba, R_BLEND_ALPHA);
    HudRecord *record = &g_hudRecording.records[g_hudRecording.count - 1u];
    record->play = *play;
    for (int i = 0; i < 3; ++i) {
        const TextureName *name = textureSlot(play->images[i]);
        Test_Check(name->handle == play->images[i] && name->resource == record->resource,
                   "an icon runs through pictures of its own set");
        record->play.images[i] = (uint32_t)name->entry;
    }
    return status;
}

int wrap_R_HudTextXY(const char *utf8, float x, float y, float scaleX, float scaleY,
                     const uint8_t rgba[4]) __asm__("__wrap_R_HudTextXY");
int wrap_R_HudTextXY(const char *utf8, float x, float y, float scaleX, float scaleY,
                     const uint8_t rgba[4]) {
    HudRecord record = blank(HUD_RECORD_TEXT);
    record.box[0] = x;
    record.box[1] = y;
    record.box[2] = scaleX;
    record.box[3] = scaleY;
    memcpy(record.rgba, rgba, sizeof record.rgba);
    Test_Check(strlen(utf8) < sizeof record.text, "a recorded line fits");
    memcpy(record.text, utf8, strlen(utf8) + 1u);
    keep(&record);
    return MOTECH_OK;
}

void wrap_R_FontLanguageSet(int language) __asm__("__wrap_R_FontLanguageSet");
void wrap_R_FontLanguageSet(int language) {
    const uint32_t word = (uint32_t)language;
    g_hudRecording.digest = hashWords(g_hudRecording.digest, &word, 1);
}

int wrap_R_FontLookup(int language, unsigned code, void *out) __asm__("__wrap_R_FontLookup");
int wrap_R_FontLookup(int language, unsigned code, void *out) {
    (void)language;
    (void)code;
    (void)out;
    return 0;
}

/* The wrapped lookup knows no glyph, so each draw of a line hands its glyphs over again. */
unsigned wrap_R_FontGeneration(void) __asm__("__wrap_R_FontGeneration");
unsigned wrap_R_FontGeneration(void) {
    static unsigned generation;
    return ++generation;
}

/* The font store stays real, so the split screen fit of a line lays out with the glyphs the game remembered. */
static void remember(int language, unsigned code, const uint8_t *texels, int width, int height,
                     int cell) {
    const uint32_t head[5] = {(uint32_t)language, code, (uint32_t)width, (uint32_t)height,
                              (uint32_t)cell};
    g_hudRecording.digest = hashWords(g_hudRecording.digest, head, 5);
    g_hudRecording.digest =
        Hud_Hash(g_hudRecording.digest, texels, (size_t)width * (size_t)height / 2u);
}

void real_R_FontRemember(int language, unsigned code, const uint8_t *texels, int width,
                         int height) __asm__("__real_R_FontRemember");
void wrap_R_FontRemember(int language, unsigned code, const uint8_t *texels, int width,
                         int height) __asm__("__wrap_R_FontRemember");
void wrap_R_FontRemember(int language, unsigned code, const uint8_t *texels, int width,
                         int height) {
    remember(language, code, texels, width, height, 0);
    real_R_FontRemember(language, code, texels, width, height);
}

void real_R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width,
                             int height, int cell) __asm__("__real_R_FontRememberCell");
void wrap_R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width,
                             int height, int cell) __asm__("__wrap_R_FontRememberCell");
void wrap_R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width,
                             int height, int cell) {
    remember(language, code, texels, width, height, cell);
    real_R_FontRememberCell(language, code, texels, width, height, cell);
}

/** Builds the table of a resource: entry N of resource id holds texels that depend on both. */
static void resourceBuild(FakeResource *resource, int id) {
    memset(resource->bytes, 0, sizeof resource->bytes);
    resource->table = resource->bytes;
    resource->id = id;
    struct OnScreenImageTableView *table = (void *)resource->bytes;
    table->count = HUD_RESOURCE_ENTRIES;
    ImageTableEntry *entries = (void *)(resource->bytes + 8);
    for (int n = 0; n < HUD_RESOURCE_ENTRIES; ++n) {
        const int offset = TABLE_BYTES + n * GRID_BYTES;
        entries[n].offset = offset;
        entries[n].tag = 1;
        TextureTileGrid *grid = (void *)(resource->bytes + offset);
        grid->columns = 1;
        grid->rows = 1;
        TextureTileBlock *tile = (void *)grid->blocks;
        tile->width = HUD_TILE_SIDE;
        tile->height = HUD_TILE_SIDE;
        /* The first three bytes name the resource and the entry, so no two tiles hold the same
         * texels. */
        for (int i = 0; i < TILE_BYTES; ++i) {
            tile->pixels[i] = (uint8_t)(i == 0   ? id
                                        : i == 1 ? (int)((unsigned)id >> 8u)
                                        : i == 2 ? n
                                                 : n * 13 + i * 29);
        }
    }
}

/** Notes which texture handle each tile of a resource registers, by the texels Hud_Tile expands. */
static void resourceName(FakeResource *resource) {
    resource->named = true;
    for (int n = 0; n < HUD_RESOURCE_ENTRIES && s_textureCount < TEXTURE_SLOTS / 2; ++n) {
        const uint8_t *pixels = resource->bytes + TABLE_BYTES + (size_t)n * GRID_BYTES + 16;
        uint8_t rgba[HUD_TILE_SIDE * HUD_TILE_SIDE * 4] = {0};
        for (size_t i = 0; i < sizeof rgba / 4u; ++i) {
            const unsigned pair = pixels[i >> 1u];
            const uint8_t level = (uint8_t)(((i & 1u) ? (pair & 15u) : (pair >> 4u)) * 17u);
            memset(rgba + i * 4, level, 4);
        }
        const uint32_t size[2] = {HUD_TILE_SIDE, HUD_TILE_SIDE};
        uint64_t d = hashWords(0xcbf29ce484222325ULL, size, 2);
        d = Hud_Hash(d, rgba, sizeof rgba);
        const uint32_t handle = (uint32_t)(d >> 32u) | 1u;
        *textureSlot(handle) = (TextureName){handle, resource->id, n};
        ++s_textureCount;
    }
}

void *wrap_Scene_StartWorldEffect(void *world, int32_t id, int32_t flags,
                                  int32_t extra) __asm__("__wrap_Scene_StartWorldEffect");
void *wrap_Scene_StartWorldEffect(void *world, int32_t id, int32_t flags, int32_t extra) {
    (void)world;
    (void)flags;
    (void)extra;
    ++g_hudRecording.locks;
    for (int i = 0; i < s_resourceCount; ++i) {
        if (s_resources[i].id == id) {
            if (!s_resources[i].named) {
                resourceName(&s_resources[i]);
            }
            return &s_resources[i];
        }
    }
    Test_Check(s_resourceCount < RESOURCE_SLOTS, "a free resource slot");
    FakeResource *resource = &s_resources[s_resourceCount++];
    resourceBuild(resource, id);
    resourceName(resource);
    return resource;
}

void wrap_Cache_UnlockResource(void *cache, void *resource) __asm__("__wrap_Cache_UnlockResource");
void wrap_Cache_UnlockResource(void *cache, void *resource) {
    (void)cache;
    Test_Check(resource != NULL && g_hudRecording.locks > 0, "only a taken resource is given back");
    --g_hudRecording.locks;
}

int wrap_Camera_PlayerOf(const void *camera) __asm__("__wrap_Camera_PlayerOf");
int wrap_Camera_PlayerOf(const void *camera) {
    (void)camera;
    return 0;
}

int wrap_Cinema_IsSequenceActive(void) __asm__("__wrap_Cinema_IsSequenceActive");
int wrap_Cinema_IsSequenceActive(void) {
    return 0;
}

int wrap_Cinema_IsSequenceInWindow(void) __asm__("__wrap_Cinema_IsSequenceInWindow");
int wrap_Cinema_IsSequenceInWindow(void) {
    return 0;
}

int wrap_IsModeThirteen(void) __asm__("__wrap_IsModeThirteen");
int wrap_IsModeThirteen(void) {
    return 1;
}

int wrap_Frontend_GetScreenMode(void) __asm__("__wrap_Frontend_GetScreenMode");
int wrap_Frontend_GetScreenMode(void) {
    return 0;
}

bool wrap_G_FrontendActive(void) __asm__("__wrap_G_FrontendActive");
bool wrap_G_FrontendActive(void) {
    return false;
}

int wrap_Playerai_GetSelectedAmmoIcon(void *player) __asm__("__wrap_Playerai_GetSelectedAmmoIcon");
int wrap_Playerai_GetSelectedAmmoIcon(void *player) {
    (void)player;
    return 1;
}

int wrap_Particle_CountOwnerListOneEffects(void *pool, void *player) __asm__(
    "__wrap_Particle_CountOwnerListOneEffects");
int wrap_Particle_CountOwnerListOneEffects(void *pool, void *player) {
    (void)pool;
    (void)player;
    return 1;
}

void wrap_TeamSelect_DrawWeaponWheelSprites(void *menu, void *view, void *player) __asm__(
    "__wrap_TeamSelect_DrawWeaponWheelSprites");
void wrap_TeamSelect_DrawWeaponWheelSprites(void *menu, void *view, void *player) {
    (void)menu;
    (void)view;
    (void)player;
}


void wrap_ItemMenu_DrawEntries(void *menu, void *player) __asm__("__wrap_ItemMenu_DrawEntries");
void wrap_ItemMenu_DrawEntries(void *menu, void *player) {
    (void)menu;
    (void)player;
}
