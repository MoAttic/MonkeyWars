/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the textures a level load registers (SCENE/MATCH_TEXTURES.H). The real walk, effect textures, frame
 * keys, font hand over and HUD decode run over a small world built here. The load must register the models of the level, the
 * fighters, the weapons, the pickups and the effects, the frames of the effects and sky layers and the HUD pictures. Then it
 * draws all of it with the draws of the game and counts what the renderer had to make: nothing. The boot must register all
 * but the level, so the load that follows makes the textures of the level and its sky alone. The resource cache, the
 * pack and the renderer are faked seams, and the fake renderer keeps one texture for equal pixels as the real one does.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/AIPROFILE.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/WORLD.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/QUICKMATCH.H"
#include "RENDER/EFFECT_MATERIAL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SCENE/MATCH_TEXTURES.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "assets/pack_texture.h"
#include "level/level_draw.h"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_font.h"
#include "renderer/r_hud.h"
#include "test_check.h"
#include "ui/hud.h"

/* The objects of the world, by their place in its directory. Object 0 is in the world and in no match. */
enum {
    OBJECT_UNUSED,
    OBJECT_ACTOR,
    OBJECT_PROP,
    OBJECT_ITEM,
    OBJECT_EFFECT,
    OBJECT_FIGHTER,
    OBJECT_FRAG_TAG,
    OBJECT_PICKUP,
    OBJECT_SCOPE,
    OBJECT_BUST,       /* one of the two busts of character select, which share an id */
    OBJECT_OTHER_BUST,
    OBJECT_HEAD,       /* the head over a chain of the arena page */
    OBJECT_WEAPONS /* one high and one low model for each weapon */
};
enum { OBJECTS = OBJECT_WEAPONS + 2 * WEAPON_COUNT };
enum { FIGHTER_VARIANTS = 24, OTHER_VARIANTS = 2, LOW_MODEL = 23, FIGHTER_ID = 1120, FRAG_TAG_ID = 1123, PICKUP_ID = 3033 };
/* What the fake cache answers by: the key spaces of the test. */
enum { KEY_OBJECT = 0x1000, KEY_MODELS = 0x2000, KEY_VARIANT = 0x3000, KEY_CELL = 0x4000, KEY_TEXTURE = 0x5000 };
enum { TEXTURES = 6, FRAMES = 3, EFFECTS = 4, SPRITE_SIDE = 8, SKY_LAYERS = 2 };
enum { TEXTURE_SPRITE = 1, TEXTURE_SKY = 3, TEXTURE_RIBBON = 4, TEXTURE_UNUSED = 5 };
enum { CELLS = 2, SETS = 8, IMAGES = 3, TILE_W = 8, TILE_H = 4, SET_BYTES = 4096, PACK_BYTES = 4096, MADE = 4096 };

static const u16 set_ids[SETS] = {2, 4, 520, 601, 730, 902, 3001, 3101};

Shared_World g_world;
GameSession g_gameSession;
int g_characterModelIds[CHARACTER_BODIES];
int g_fragTagModelId = FRAG_TAG_ID;
static WeaponRecord weapon_records[WEAPON_COUNT];
WeaponRecord *g_weaponInfoByType[WEAPON_COUNT];
u8 g_fontGlyphLookup[256];
u8 g_fontAlternateGlyphLookup[256];
FontStyle g_tutorialStatusBars;
s32 g_creditsTextDrawingEnabled;
s32 g_hudReferenceViewportWidth = 320;
s32 g_hudReferenceViewportHeight = 240;
const char s_simpObjectIndexText[18];
const char s_simpModelsIndexText[18];
const char s_gridSectionText[13];

static int locks;
static bool host_keeps = true, high_weapons = true, high_in_split = true;
static int models_loaded[OBJECTS][FIGHTER_VARIANTS];
static int images_read, masks, discs, clouds, menu_sets;
static size_t glyphs_known[2], glyphs_registered[2];
static bool glyph_known[2][256];

/**
 * The fatal seam: no test here expects a stop.
 * @param format The message, as printf takes it.
 */
_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    (void)fputc('\n', stderr);
    abort();
}

/* The renderer seam: a registry that keeps one texture for equal pixels and counts what it makes. */
static struct {
    uint32_t width, height;
    uint8_t *rgba;
} made[MADE];
static size_t made_count, asked_count;

static bool host_has_room = true;

/**
 * Tells whether the host of the test has room for the common part.
 * @param bytes What the game says the part takes.
 * @return What the test set.
 */
bool Sys_MemoryHolds(uint64_t bytes) {
    Test_Check(bytes >= (uint64_t)32 * 1024 * 1024 && bytes <= (uint64_t)128 * 1024 * 1024, "the common part has a sane size");
    return host_has_room;
}

/**
 * Tells whether the host of the test keeps textures.
 * @return What the test set.
 */
bool R_TexturesKept(void) {
    return host_keeps;
}

/**
 * Gives the one epoch of the fake registry.
 * @return 1.
 */
uint64_t R_RegistryEpoch(void) {
    return 1;
}

/**
 * Keeps one texture for equal pixels and counts what it had to make.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param rgba8 The pixels.
 * @return The texture.
 */
R_TextureHandle R_RegisterTexture(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    const size_t bytes = (size_t)width * height * 4u;
    Test_Check(host_keeps, "a host that keeps no texture is handed none");
    Test_Check(width && height && rgba8, "a registered texture has pixels");
    ++asked_count;
    for (size_t i = 0; i < made_count; ++i)
        if (made[i].width == width && made[i].height == height && memcmp(made[i].rgba, rgba8, bytes) == 0)
            return (R_TextureHandle)i;
    Test_Check(made_count < MADE, "the fake registry has room");
    made[made_count].width = width;
    made[made_count].height = height;
    made[made_count].rgba = malloc(bytes);
    Test_Check(made[made_count].rgba != nullptr, "memory of the fake registry");
    memcpy(made[made_count].rgba, rgba8, bytes);
    return (R_TextureHandle)made_count++;
}

/**
 * Gives a plain material of a texture.
 * @param texture The texture.
 * @return The material.
 */
R_MaterialSpec R_MaterialDefault(R_TextureHandle texture) {
    return (R_MaterialSpec){.texture = texture};
}

/**
 * Names a material by its texture.
 * @param def The material.
 * @return The number of its texture.
 */
R_MaterialHandle R_RegisterMaterial(const R_MaterialSpec *def) {
    return def->texture;
}

/**
 * Draws nothing.
 * @param texture The texture.
 * @param quad Not read.
 * @param rgba Not read.
 * @param blend Not read.
 * @return MOTECH_OK for a registered texture, else MOTECH_ERR_INVALID.
 */
int R_HudImage(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4], R_BlendMode blend) {
    (void)quad, (void)rgba, (void)blend;
    return texture < made_count ? MOTECH_OK : MOTECH_ERR_INVALID;
}

/**
 * Draws nothing, as R_HudImage.
 * @param texture The texture.
 * @param quad Not read.
 * @param rgba Not read.
 * @return MOTECH_OK for a registered texture, else MOTECH_ERR_INVALID.
 */
int R_HudPicture(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4]) {
    return R_HudImage(texture, quad, rgba, R_BLEND_ALPHA);
}

/**
 * Draws nothing, as R_HudImage.
 * @param texture The texture.
 * @param play Not read.
 * @param quad Not read.
 * @param rgba Not read.
 * @return MOTECH_OK for a registered texture, else MOTECH_ERR_INVALID.
 */
int R_HudPicturePlay(R_TextureHandle texture, const R_ImagePlay *play, const R_Quad *quad, const uint8_t rgba[4]) {
    (void)play;
    return R_HudImage(texture, quad, rgba, R_BLEND_ALPHA);
}

/**
 * Tells whether the font cache holds a glyph.
 * @param language The text language.
 * @param code The character.
 * @param out Receives an empty glyph, when given.
 * @return 1 when it does.
 */
int R_FontLookup(int language, unsigned code, R_FontGlyph *out) {
    if (out)
        *out = (R_FontGlyph){0};
    return glyph_known[language][code];
}

/**
 * The font cache of the test is never cleared.
 * @return 0.
 */
unsigned R_FontGeneration(void) {
    return 0;
}

/**
 * Takes a glyph over, once.
 * @param language The text language.
 * @param code The character.
 * @param texels Its texels.
 * @param width Their width.
 * @param height Their height.
 * @param cell_width The width of its cell.
 */
void R_FontRememberCell(int language, unsigned code, const uint8_t *texels, int width, int height, int cell_width) {
    Test_Check(texels && width == TILE_W && height == TILE_H && cell_width > 0, "a glyph comes with its texels and its cell");
    Test_Check(!glyph_known[language][code], "a glyph is handed over once");
    glyph_known[language][code] = true;
    ++glyphs_known[language];
}

/**
 * Stops the test. Only the draw of a glyph image with a language hands one over this way, and no
 * draw here names one.
 * @param language Not read.
 * @param code Not read.
 * @param texels Not read.
 * @param width Not read.
 * @param height Not read.
 */
void R_FontRemember(int language, unsigned code, const uint8_t *texels, int width, int height) {
    (void)language, (void)code, (void)texels, (void)width, (void)height;
    Test_Check(false, "no picture of the HUD is a glyph");
}

/**
 * Counts a registered glyph, which the font cache has to hold.
 * @param language The text language.
 * @param code The character.
 * @return MOTECH_OK.
 */
int R_HudGlyphRegister(int language, unsigned code) {
    Test_Check(glyph_known[language][code], "a glyph is registered once the font cache holds it");
    ++glyphs_registered[language];
    return MOTECH_OK;
}

/**
 * Gives every glyph the same width.
 * @param c Not read.
 * @param next Not read.
 * @param sx The scale along x.
 * @param sy Not read.
 * @return The scale.
 */
float Menu_GetGlyphAdvance(int c, unsigned char next, float sx, float sy) {
    (void)c, (void)next, (void)sy;
    return sx;
}

/**
 * The pack seam: a picture for each pair of keys, with pixels of its own.
 * @param vfs Not read.
 * @param frame_key The key of the frame.
 * @param palette_key The key of the palette.
 * @param out Receives the picture.
 * @return MOTECH_OK.
 */
int Pack_TextureLoad(MoTechVfs *vfs, uint64_t frame_key, uint64_t palette_key, Pack_Image *out) {
    (void)vfs;
    ++images_read;
    uint8_t *pixels = calloc((size_t)SPRITE_SIDE * SPRITE_SIDE, 4u);
    Test_Check(pixels != nullptr, "memory of a picture");
    *out = (Pack_Image){SPRITE_SIDE, SPRITE_SIDE, pixels};
    memcpy(out->rgba, &frame_key, sizeof frame_key);
    memcpy(out->rgba + sizeof frame_key, &palette_key, sizeof palette_key);
    return MOTECH_OK;
}

/**
 * Frees a picture.
 * @param image The picture, empty afterwards.
 */
void Pack_ImageFree(Pack_Image *image) {
    free(image->rgba);
    *image = (Pack_Image){0};
}

/**
 * Has no files behind the pack.
 * @return Null.
 */
MoTechVfs *Geometry_ModelsVfs(void) {
    return nullptr;
}

/* A pack in memory: a count, an offset for each section and the sections. */
typedef struct TestPack {
    _Alignas(16) u8 bytes[PACK_BYTES];
    size_t used;
} TestPack;

/**
 * Starts a pack.
 * @param pack The pack.
 * @param sections How many sections it gets.
 */
static void pack_begin(TestPack *pack, s32 sections) {
    *pack = (TestPack){.used = ((size_t)sections + 1u) * sizeof(s32)};
    memcpy(pack->bytes, &sections, sizeof sections);
}

/**
 * Adds a section to a pack, on a boundary of 16 bytes.
 * @param pack The pack.
 * @param index The number of the section.
 * @param size Its bytes.
 * @return The section, cleared.
 */
static void *pack_section(TestPack *pack, s32 index, size_t size) {
    pack->used = (pack->used + 15u) & ~(size_t)15u;
    Test_Check(pack->used + size <= PACK_BYTES, "the pack of the test has room");
    const s32 offset = (s32)pack->used;
    memcpy(pack->bytes + ((size_t)index + 1u) * sizeof(s32), &offset, sizeof offset);
    pack->used += size;
    return pack->bytes + offset;
}

/**
 * Finds a section of a pack.
 * @param table The pack.
 * @param index The number of the section.
 * @return The section.
 */
void *GetPackSection(void *table, s32 index) {
    const s32 *words = table;
    Test_Check(index >= 0 && index < words[0], "a section of the pack");
    return (u8 *)table + words[1 + index];
}

/**
 * Finds a section of a pack and its size.
 * @param table The pack.
 * @param index The number of the section.
 * @param size Receives its bytes, 0 for the last one.
 * @return The section.
 */
void *GetSizedPackSection(void *table, s32 index, s32 *size) {
    const s32 *words = table;
    *size = index + 1 < words[0] ? words[2 + index] - words[1 + index] : 0;
    return GetPackSection(table, index);
}

static TestPack cells[CELLS], textures[TEXTURES], effects, grid;
static unsigned palettes_asked[TEXTURES]; /* one bit for each palette a texture was asked for in */
static s32 object_directory[1] = {OBJECTS}, texture_directory[1] = {TEXTURES}, scene_index[1] = {CELLS};
static s32 variant_tables[OBJECTS];
static _Alignas(16) u8 sets[SETS][SET_BYTES];

/**
 * Gives the key of an object, or of the models of one.
 * @param directory The object directory, or the variants of an object.
 * @param bank Not read.
 * @param entry The place in it.
 * @return The key.
 */
s32 GetDirectoryEntry(s32 *directory, s32 bank, s32 entry) {
    (void)bank;
    if (directory == object_directory)
        return KEY_OBJECT + entry;
    Test_Check(entry == 1, "an object names its models in section 1");
    return KEY_MODELS + (s32)(directory - variant_tables);
}

/**
 * Gives the key of a cell, or of a variant of an object.
 * @param directory The scene index, or the variants of an object.
 * @param bank The key of the models of the object.
 * @param section The place in it.
 * @param size Receives a size.
 * @return The key.
 */
s32 LocatePackSection(void *directory, s32 bank, s32 section, s32 *size) {
    *size = 64;
    if (directory == scene_index)
        return KEY_CELL + section;
    const ptrdiff_t object = (s32 *)directory - variant_tables;
    Test_Check(object >= 0 && object < OBJECTS && bank == KEY_MODELS + object, "a variant of an object");
    return KEY_VARIANT + (s32)object * FIGHTER_VARIANTS + section;
}

/* The cache seam: every handle it gives is one lock, which the caller gives back. */
static void *handles[SETS + TEXTURES + CELLS + OBJECTS];

/**
 * The cache seam: every handle it gives is one lock, which the caller gives back.
 * @param slot The place of the handle.
 * @param data What it holds.
 * @return The handle.
 */
static void *lock(size_t slot, void *data) {
    ++locks;
    handles[slot] = data;
    return (void *)&handles[slot];
}

/**
 * Takes a lock back.
 * @param cache Not read.
 * @param resource The handle.
 */
void Cache_UnlockResource(void *cache, void *resource) {
    (void)cache;
    Test_Check(resource != nullptr && locks > 0, "a handle is given back once");
    --locks;
}

/**
 * Has no age of a resource to keep.
 * @param heap Not read.
 * @param resource Not read.
 */
void Cache_MarkResourceInUse(s32 heap, void **resource) {
    (void)heap, (void)resource;
}

/**
 * Gives a cell or an object of the test.
 * @param unused Not read.
 * @param key The key asked for.
 * @param source The same key.
 * @param size Not read.
 * @param mode Not read.
 * @param owner Not read.
 * @param tag Not read.
 * @param spare Not read.
 * @param direct Whether the caller waits, which a load does.
 * @return The handle.
 */
void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare,
                            u32 direct) {
    (void)unused, (void)size, (void)mode, (void)owner, (void)tag, (void)spare;
    Test_Check(key == source && direct, "a load waits for what it asks for");
    if (key >= KEY_CELL)
        return lock(SETS + TEXTURES + key - KEY_CELL, cells[key - KEY_CELL].bytes);
    return lock(SETS + TEXTURES + CELLS + key - KEY_OBJECT, &variant_tables[key - KEY_OBJECT]);
}

/**
 * Gives the variants of an object.
 * @param unused Not read.
 * @param data Receives them.
 * @param key The key of the models of the object.
 * @param tag Not read.
 * @param direct Not read.
 * @return The handle.
 */
void **Cache_RequestWordCountedResource(s32 unused, void **data, s32 key, const void *tag, s32 direct) {
    (void)unused, (void)tag, (void)direct;
    *data = &variant_tables[key - KEY_MODELS];
    return (void **)lock(SETS + TEXTURES + CELLS + (size_t)(key - KEY_MODELS), *data);
}

/**
 * Builds nothing. The walk hands it to the cache alone.
 * @param argument Not read.
 * @param request Not read.
 */
void Scene_BuildPlacedInstances(uintptr_t argument, struct ResourceLoadRequest *request) {
    (void)argument, (void)request;
}

/**
 * Gives the key of a texture.
 * @param world Not read.
 * @param section The texture number.
 * @param address Receives the key.
 * @param size Receives a size.
 */
void Scene_LocateTextureResource(void *world, s32 section, s32 *address, s32 *size) {
    (void)world;
    *address = KEY_TEXTURE + section;
    *size = PACK_BYTES;
}

/**
 * Gives a texture of the world. One that no effect names stops the test.
 * @param resource The key and the size of the texture.
 * @param variation -1, for all of it.
 * @param palette The palette it is asked for in, which is noted.
 * @return The handle.
 */
void **Textload_RequestTextureVariationSync(s32 *resource, s32 variation, s32 palette) {
    const s32 texture = resource[0] - KEY_TEXTURE;
    Test_Check(texture >= 0 && texture < TEXTURES && variation == -1, "a texture of the world");
    Test_Check(texture != TEXTURE_UNUSED, "a texture no effect names is not read");
    palettes_asked[texture] |= 1u << (unsigned)palette;
    return (void **)lock(SETS + (size_t)texture, textures[texture].bytes);
}

/**
 * Gives an image set of the world and counts the sets of the menus.
 * @param world Not read.
 * @param id The resource id.
 * @param flags Not read.
 * @param extra Not read.
 * @return The handle, or null for an id the world has not.
 */
void *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra) {
    (void)world, (void)flags, (void)extra;
    for (size_t i = 0; i < SETS; ++i)
        if (set_ids[i] == id) {
            menu_sets += id == 902;
            return lock(i, sets[i]);
        }
    return id == 1 ? lock(0, sets[0]) : nullptr;
}

/**
 * Finds an image of a set.
 * @param handle The handle of the set.
 * @param index The number of the image.
 * @param out Receives the image.
 * @param tag Receives 1 for an image of intensity.
 */
void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag) {
    const OnScreenImageTableView *table = *handle;
    const ImageTableEntry *entry = &table->entries[index % table->count];
    *out = (u8 *)table + entry->offset;
    *tag = entry->tag;
}

/**
 * Finds the object of a model id.
 * @param world Not read.
 * @param id The model id.
 * @return The object, or -1 for an id without one.
 */
s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 id) {
    (void)world;
    if (id == FIGHTER_ID || id == FRAG_TAG_ID)
        return id == FIGHTER_ID ? OBJECT_FIGHTER : OBJECT_FRAG_TAG;
    if (id >= 3750 && id < 3754)
        return OBJECT_HEAD;
    if (id == PICKUP_ID || id == 3204)
        return id == PICKUP_ID ? OBJECT_PICKUP : OBJECT_SCOPE;
    for (s32 i = 0; i < WEAPON_COUNT; ++i)
        for (s32 low = 0; low < 2; ++low)
            if (id == weapon_records[i].fields.model + low * LOW_MODEL)
                return OBJECT_WEAPONS + 2 * i + low;
    return -1;
}

/**
 * Finds the object of a key.
 * @param world Not read.
 * @param key The key.
 * @return The object.
 */
s32 Scene_FindIndexedModelObject(const Shared_World *world, s32 key) {
    (void)world;
    return key - KEY_OBJECT;
}

/**
 * The model seam: checks that a key names its object and its variant.
 * @param key The key.
 * @param object The object.
 * @param variant The variant.
 */
void Geometry_ModelKeyRegisterVariant(uint32_t key, uint32_t object, uint32_t variant) {
    Test_Check(key == KEY_VARIANT + object * FIGHTER_VARIANTS + variant, "a key names its object and its variant");
}

/**
 * Registers the image of a variant once, as the game does.
 * @param key The key of the variant.
 */
void Geometry_ModelLoad(uint32_t key) {
    const uint32_t at = key - KEY_VARIANT;
    int *const loaded = &models_loaded[at / FIGHTER_VARIANTS][at % FIGHTER_VARIANTS];
    if ((*loaded)++ != 0)
        return;
    uint8_t image[16 * 16 * 4] = {1};
    memcpy(image + 4, &key, sizeof key);
    R_RegisterTexture(16, 16, image);
}

/**
 * Gives the texture of the one ribbon that has one.
 * @param ribbon The ribbon.
 * @return The texture number, or -1.
 */
s32 Fx_RibbonTexture(s32 ribbon) {
    return ribbon == 7 ? TEXTURE_RIBBON : -1;
}

/** Counts the call. */
void Fx_RegisterMasks(void) {
    ++masks;
}

/** Counts the call. */
void Geometry_RegisterSoftDisc(void) {
    ++discs;
}

/** Counts the call. */
void Sky_RegisterPackClouds(void) {
    ++clouds;
}

/**
 * Has no pack arena in play.
 * @return Null.
 */
const Level *Level_InPlay(void) {
    return nullptr;
}

/**
 * Gives a level as its arena. No level is in play here.
 * @param level The level.
 * @return The same address.
 */
const Pack_Arena *Level_ArenaOf(const Level *level) {
    return (const Pack_Arena *)level;
}

/**
 * Registers a level.
 * @param level The level.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID without one.
 */
int LevelDraw_Register(const Level *level) {
    return level ? MOTECH_OK : MOTECH_ERR_INVALID;
}

/**
 * Tells which weapon models the views draw.
 * @param mode The number of views.
 * @return What the test set.
 */
int use_hd_weapon_models(int mode) {
    return mode > 1 ? high_in_split : high_weapons;
}

/**
 * Tells which weapon models the views draw in the hands of a bot.
 * @param computer Not read.
 * @param mode The number of views.
 * @return What the test set.
 */
int use_hd_actor_weapon_models(int computer, int mode) {
    (void)computer;
    return use_hd_weapon_models(mode);
}

/**
 * Asks for the material of an effect by the keys of the frame it bound, as its draw does.
 * @param frame_key The key of the frame.
 * @param palette_key The key of the palette.
 * @param wrap_s How the texture repeats along s.
 * @param wrap_t How it repeats along t.
 * @param scale_s Not read.
 * @param scale_t Not read.
 */
void Effect_SetTextureKeys(uint64_t frame_key, uint64_t palette_key, unsigned int wrap_s, unsigned int wrap_t,
                           unsigned int scale_s, unsigned int scale_t) {
    uint32_t width = 0, height = 0;
    (void)scale_s, (void)scale_t;
    Effect_MaterialTexture(frame_key, palette_key, wrap_s, wrap_t, &width, &height);
    Test_Check(width == SPRITE_SIDE && height == SPRITE_SIDE, "a material tells the size of its image");
}

/**
 * Builds an image set: three images of two tiles side by side, the last one in colour.
 * @param set The number of the set.
 */
static void build_set(size_t set) {
    OnScreenImageTableView *table = (OnScreenImageTableView *)sets[set];
    size_t at = 64;
    table->count = IMAGES;
    for (int i = 0; i < IMAGES; ++i) {
        const bool intensity = set_ids[set] == 601 || i + 1 < IMAGES;
        const size_t area = (size_t)TILE_W * TILE_H, bytes = area / 2 + (intensity ? 0 : area * 2);
        TextureTileGrid *image = (TextureTileGrid *)(sets[set] + at);
        table->entries[i] = (ImageTableEntry){.offset = (s32)at, .tag = intensity};
        *image = (TextureTileGrid){.columns = 2, .rows = 1};
        at += offsetof(TextureTileGrid, blocks);
        for (int tile = 0; tile < 2; ++tile) {
            TextureTileBlock *block = (TextureTileBlock *)(sets[set] + at);
            block->width = TILE_W;
            block->height = TILE_H;
            for (size_t b = 0; b < bytes; ++b)
                block->pixels[b] = (u8)(set * 37u + (size_t)i * 11u + (size_t)tile * 5u + b * 3u + 1u);
            at += sizeof *block + bytes;
        }
        at = (at + 7u) & ~(size_t)7u;
    }
    Test_Check(at <= SET_BYTES, "the set fits");
}

/**
 * Builds a texture resource of three frames, each with pixels of its own.
 * @param index The texture number.
 */
static void build_texture(size_t index) {
    static const u8 info[4] = {2, 1, 2, 2}; /* 32 bit colour, 4 by 4 texels */
    TestPack frames;
    pack_begin(&textures[index], 3);
    memcpy(pack_section(&textures[index], 0, sizeof info), info, sizeof info);
    pack_begin(&frames, FRAMES);
    for (s32 f = 0; f < FRAMES; ++f)
        memset(pack_section(&frames, f, 64), (int)(index * 16u + (size_t)f + 1u), 64);
    memcpy(pack_section(&textures[index], 1, frames.used), frames.bytes, frames.used);
    memset(pack_section(&textures[index], 2, sizeof(s32)), 0, sizeof(s32));
}

/**
 * Builds a cell with one prop and one thing that stands in it.
 * @param index The number of the cell.
 * @param prop The object of the prop.
 * @param item The object of the thing.
 */
static void build_cell(size_t index, u16 prop, u16 item) {
    struct {
        s32 kind, count;
        PlacedProp items[1];
    } props = {.count = 1, .items = {{.id = prop}}};
    struct {
        s32 kind, count;
        StaticObject items[1];
    } objects = {.count = 1, .items = {{.id = item}}};
    pack_begin(&cells[index], 2);
    memcpy(pack_section(&cells[index], 0, sizeof props), &props, sizeof props);
    memcpy(pack_section(&cells[index], 1, sizeof objects), &objects, sizeof objects);
}

/** Builds the grid of the level, one row of cells. */
static void build_grid(void) {
    static const s32 counts[] = {CELLS, 0, 1, 0};
    pack_begin(&grid, 5);
    for (s32 i = 0; i < 4; ++i)
        *(DraftStreamTable *)pack_section(&grid, i, sizeof(DraftStreamTable)) = (DraftStreamTable){.count = counts[i]};
    (void)memset(pack_section(&grid, 4, sizeof(DraftStreamTable) + sizeof(DraftStreamCell) * CELLS), 0,
                 sizeof(DraftStreamTable) + sizeof(DraftStreamCell) * CELLS);
}

/** Builds the effects: two sprites, a ribbon with a texture, and one without that shows a model. */
static void build_effects(void) {
    static const EffectEntry entries[EFFECTS] = {
        {.textureId = TEXTURE_SPRITE, .ribbonId = -1},
        {.textureId = -1, .ribbonId = 7},
        {.textureId = -1, .ribbonId = 3, .rangeModeFlag = KEY_OBJECT + OBJECT_EFFECT},
        {.flags = EFFECT_BLOOD_COLORS, .textureId = TEXTURE_SPRITE + 1, .ribbonId = -1},
    };
    pack_begin(&effects, 3);
    (void)pack_section(&effects, 0, 4);
    (void)pack_section(&effects, 1, 4);
    EffectBlock *block = pack_section(&effects, 2, offsetof(EffectBlock, entries) + sizeof entries);
    block->count = EFFECTS;
    memcpy(block->entries, entries, sizeof entries);
}

/** Builds the world, the weapons and the fonts, with a fighter in the match. */
static void build_world(void) {
    static LevelActor actors[1] = {{.modelIndex = OBJECT_ACTOR}};
    static _Alignas(8) u8 table[8 + sizeof set_ids];
    static SharedPlayer fighter;
    static CROMSkyLayer sky[SKY_LAYERS] = {{.texture = TEXTURE_SKY}, {.texture = 0}};
    g_world.resources.skyLayerEntries = sky;
    g_world.resources.skyLayerCount = SKY_LAYERS;
    for (size_t i = 0; i < CHARACTER_BODIES; ++i)
        g_characterModelIds[i] = i == FRAG_TAG_CHARACTER ? FRAG_TAG_ID : FIGHTER_ID;
    for (size_t i = 0; i < WEAPON_COUNT; ++i) {
        weapon_records[i].fields.model = (u16)(1219 + i);
        g_weaponInfoByType[i] = &weapon_records[i];
    }
    for (size_t i = 0; i < OBJECTS; ++i)
        variant_tables[i] = i == OBJECT_FIGHTER ? FIGHTER_VARIANTS : OTHER_VARIANTS;
    for (size_t i = 0; i < 256; ++i) {
        const bool drawn = i >= 'A' && i <= 'Z';
        g_fontGlyphLookup[i] = g_fontAlternateGlyphLookup[i] = drawn ? (u8)(i % 2u) : 255;
    }
    for (size_t i = 0; i < SETS; ++i)
        build_set(i);
    for (size_t i = 0; i < TEXTURES; ++i)
        build_texture(i);
    build_cell(0, OBJECT_PROP, OBJECT_ITEM);
    build_cell(1, OBJECT_PROP, OBJECT_ITEM);
    build_grid();
    build_effects();
    SceneModelIdTable *const ids = (SceneModelIdTable *)table;
    ids->count = SETS;
    memcpy(ids->entries, set_ids, sizeof set_ids);
    g_world.indexedDirectory = object_directory;
    g_world.textureDirectory = texture_directory;
    g_world.sceneIndexData = scene_index;
    g_world.resourceKindTable = ids;
    static _Alignas(8) u8 model_table[8 + 2 * OBJECTS];
    SceneModelIdTable *const models = (SceneModelIdTable *)model_table;
    models->count = OBJECTS;
    models->entries[OBJECT_BUST] = models->entries[OBJECT_OTHER_BUST] = 75;
    g_world.modelIds = models;
    g_world.gridBoundsAndSections = grid.bytes;
    g_world.batchSlotPool.resource = (void *)effects.bytes;
    g_world.actors = actors;
    g_world.actorCount = 1;
    g_gameSession.menu->m_ActiveList.head = (void *)&fighter;
}

/**
 * Tells whether every variant of an object was loaded.
 * @param object The object.
 * @return True when it was.
 */
static bool loaded_whole(size_t object) {
    for (s32 v = 0; v < variant_tables[object]; ++v)
        if (models_loaded[object][v] == 0)
            return false;
    return true;
}

/** Without a fighter, and on a host that keeps no texture, the load registers nothing. */
static void test_a_menu_and_a_server_register_nothing(void) {
    void *const fighter = g_gameSession.menu->m_ActiveList.head;
    g_gameSession.menu->m_ActiveList.head = nullptr;
    Scene_RegisterMatchTextures(&g_world);
    g_gameSession.menu->m_ActiveList.head = fighter;
    host_keeps = false;
    Scene_RegisterCommonTextures(&g_world);
    Scene_RegisterMatchTextures(&g_world);
    host_keeps = true;
    Test_Check(made_count == 0 && images_read == 0 && glyphs_known[0] == 0, "no fighter or no renderer, no texture");
}

/** The boot, with no fighter yet, registers all but the level. */
static void test_the_boot_covers_all_but_the_level(void) {
    void *const fighter = g_gameSession.menu->m_ActiveList.head;
    g_gameSession.menu->m_ActiveList.head = nullptr;
    Scene_RegisterCommonTextures(&g_world);
    g_gameSession.menu->m_ActiveList.head = fighter;
    Test_Check(models_loaded[OBJECT_ACTOR][0] == 0 && models_loaded[OBJECT_PROP][0] == 0 && models_loaded[OBJECT_ITEM][0] == 0 &&
                   clouds == 0,
               "the boot leaves the level alone");
    Test_Check(loaded_whole(OBJECT_FIGHTER) && loaded_whole(OBJECT_FRAG_TAG) && loaded_whole(OBJECT_WEAPONS) &&
                   loaded_whole(OBJECT_PICKUP) && loaded_whole(OBJECT_SCOPE) && loaded_whole(OBJECT_EFFECT),
               "the boot takes the models of every match");
    Test_Check(loaded_whole(OBJECT_BUST) && loaded_whole(OBJECT_OTHER_BUST) && loaded_whole(OBJECT_HEAD),
               "and those that turn on the select pages, so a flick over them makes none");
    Test_Check(images_read == 3 * FRAMES && glyphs_registered[0] == 26 && locks == 0, "and the effects and the HUD");
}

/** The load registers what a match can show, reads each image once and gives every handle back. */
static void test_a_load_covers_the_match(void) {
    const size_t after_boot = made_count;
    Scene_RegisterMatchTextures(&g_world);
    Test_Check(made_count == after_boot + (size_t)3 * OTHER_VARIANTS + FRAMES,
               "the load makes the textures of the level and its sky and no other");
    Test_Check(loaded_whole(OBJECT_ACTOR) && loaded_whole(OBJECT_PROP) && loaded_whole(OBJECT_ITEM), "the level");
    Test_Check(loaded_whole(OBJECT_FIGHTER) && loaded_whole(OBJECT_FRAG_TAG), "the fighters with every weapon in their hands");
    for (size_t i = 0; i < WEAPON_COUNT; ++i) {
        Test_Check(loaded_whole(OBJECT_WEAPONS + 2 * i), "the weapons as the view shows them");
        Test_Check(models_loaded[OBJECT_WEAPONS + 2 * i + 1][0] == 0, "no weapon in the detail nobody sees");
    }
    Test_Check(loaded_whole(OBJECT_PICKUP) && loaded_whole(OBJECT_SCOPE), "a pickup that lies in no cell and the scope");
    Test_Check(loaded_whole(OBJECT_EFFECT), "the model of an effect");
    Test_Check(models_loaded[OBJECT_UNUSED][0] == 0, "a model no match shows is left alone");
    Test_Check(images_read == 4 * FRAMES,
               "every frame of the sprites, the ribbon and the sky layer, each read once");
    Test_Check(palettes_asked[TEXTURE_SPRITE] == 1u && palettes_asked[TEXTURE_SPRITE + 1] == 7u,
               "an effect in the blood color takes every palette and any other its own");
    Test_Check(masks == 2 && discs == 2 && clouds == 1, "the masks, the disc and the clouds");
    Test_Check(menu_sets == 0, "a picture of the menus is left alone");
    Test_Check(glyphs_known[0] == 26 && glyphs_known[1] == 26, "the glyphs both match fonts have");
    Test_Check(glyphs_registered[0] == 52 && glyphs_registered[1] == 52, "each of the 26 glyphs asked for at the boot and here");
    Test_Check(locks == 0, "every handle went back");
}

/** Draws everything the load registered, as a match does. */
static void draw_the_match(void) {
    const HudCorner corner = {.x = 0, .y = 0, .sx = 1, .sy = 1, .left = 0, .top = 0, .right = 320, .bottom = 240};
    extern void Textload_BindMaterialFrame(void *, u32, u32, u32, u32, u32, u32);
    extern void Text_DrawTileGridF(void *, s32, f32, f32, f32, f32, s32, u32, int, int);
    extern void OnScreen_DrawFlashGrid(void *, s32, const HudCorner *, u32);
    static const s32 drawn[] = {TEXTURE_SPRITE, TEXTURE_SPRITE + 1, TEXTURE_RIBBON};
    for (size_t t = 0; t < sizeof drawn / sizeof drawn[0]; ++t) {
        void *pack = textures[drawn[t]].bytes;
        for (u32 frame = 0; frame < FRAMES; ++frame)
            for (u32 wrap = 0; wrap < 3; ++wrap)
                Textload_BindMaterialFrame((void *)&pack, frame, 0, 65535, 65535, wrap, wrap);
    }
    void *sky = textures[TEXTURE_SKY].bytes;
    for (u32 frame = 0; frame < FRAMES; ++frame)
        (void)Textload_FrameTexture((void *)&sky, frame);
    for (size_t set = 0; set < SETS; ++set) {
        void *table = sets[set];
        const HudImageUse use = Scene_MatchImageUse(set_ids[set]);
        for (s32 i = 0; i < IMAGES && use != HUD_IMAGE_NONE; ++i) {
            void *image = nullptr;
            u8 intensity = 0;
            OnScreen_GetImageEntry((OnScreenImageTableView **)&table, i, &image, &intensity);
            const TextureTileBlock *tile = (const TextureTileBlock *)((TextureTileGrid *)image)->blocks;
            if (use == HUD_IMAGE_PICTURE)
                Text_DrawTileGridF((void *)&table, i, 1, 1, 2, 2, 1, 0xff8040ffu, -1, 0);
            else if (use == HUD_IMAGE_FLASH)
                OnScreen_DrawFlashGrid((void *)&table, i, &corner, 0xff0000ffu);
            else
                Hud_Tile(tile->pixels, NULL, TILE_W, TILE_H, 1, 1, 8, 8, 0xffffffffu);
        }
    }
}

/** The draws of a match find every texture made. */
static void test_a_match_makes_no_texture(void) {
    const size_t after_load = made_count, asked = asked_count;
    const int read = images_read;
    draw_the_match();
    Test_Check(asked_count > asked, "the draws ask the registry");
    Test_Check(made_count == after_load, "no draw of the match makes a texture");
    Test_Check(images_read == read, "no draw of the match reads the pack");
}

/** A second load makes no texture again, and no two textures are equal. */
static void test_the_next_round_makes_none_again(void) {
    const size_t after_load = made_count, glyphs = glyphs_known[0];
    const int read = images_read;
    Scene_RegisterMatchTextures(&g_world);
    Test_Check(made_count == after_load && images_read == read && glyphs_known[0] == glyphs, "a second load adds nothing");
    for (size_t i = 0; i < made_count; ++i)
        for (size_t j = i + 1; j < made_count; ++j)
            Test_Check(made[i].width != made[j].width || made[i].height != made[j].height ||
                           memcmp(made[i].rgba, made[j].rgba, (size_t)made[i].width * made[i].height * 4u) != 0,
                       "no texture is made twice");
}

/** The boot and the load take the low weapon models when the option asks for them, the boot also for a split screen. */
static void test_low_weapons(void) {
    high_in_split = false;
    Scene_RegisterCommonTextures(&g_world);
    high_in_split = true;
    const int at_boot = models_loaded[OBJECT_WEAPONS + 1][0];
    Test_Check(loaded_whole(OBJECT_WEAPONS + 1), "the boot takes the low models of a split screen");
    high_weapons = false;
    Scene_RegisterMatchTextures(&g_world);
    high_weapons = true;
    Test_Check(models_loaded[OBJECT_WEAPONS + 1][0] > at_boot, "the load asks for the low models when the option does");
}

/** Each image set has the use its draw asks for, and the fonts and the menus have none. */
static void test_image_uses(void) {
    Test_Check(Scene_MatchImageUse(4) == HUD_IMAGE_PICTURE && Scene_MatchImageUse(520) == HUD_IMAGE_FLASH &&
                   Scene_MatchImageUse(600) == HUD_IMAGE_TILES && Scene_MatchImageUse(3199) == HUD_IMAGE_PICTURE,
               "the sets of the HUD");
    Test_Check(Scene_MatchImageUse(1) == HUD_IMAGE_NONE && Scene_MatchImageUse(902) == HUD_IMAGE_NONE &&
                   Scene_MatchImageUse(3200) == HUD_IMAGE_NONE,
               "a font and the menus are none of them");
}

/** A board with no room for every fighter and weapon asks for nothing at the boot, and for the level and its sky with a match. */
static void test_a_small_board_registers_the_level_alone(void) {
    memset(models_loaded, 0, sizeof models_loaded);
    const size_t glyphs = glyphs_registered[0];
    const int skies = clouds;
    host_has_room = false;
    Scene_RegisterCommonTextures(&g_world);
    Test_Check(!loaded_whole(OBJECT_FIGHTER) && !loaded_whole(OBJECT_WEAPONS) && !loaded_whole(OBJECT_BUST) &&
                   glyphs_registered[0] == glyphs,
               "its boot asks for no model and no glyph");
    Scene_RegisterMatchTextures(&g_world);
    host_has_room = true;
    Test_Check(loaded_whole(OBJECT_ACTOR) && loaded_whole(OBJECT_PROP) && loaded_whole(OBJECT_ITEM) && clouds == skies + 1,
               "a match asks for its level and its sky");
    Test_Check(!loaded_whole(OBJECT_FIGHTER) && !loaded_whole(OBJECT_WEAPONS) && !loaded_whole(OBJECT_PICKUP) &&
                   glyphs_registered[0] == glyphs,
               "and leaves the rest to the draws that ask for it");
    Test_Check(locks == 0, "every handle went back");
}

/**
 * Runs the tests.
 * @return EXIT_SUCCESS. A failed check stops the program.
 */
int main(void) {
    build_world();
    test_image_uses();
    test_a_menu_and_a_server_register_nothing();
    test_the_boot_covers_all_but_the_level();
    test_a_load_covers_the_match();
    test_a_match_makes_no_texture();
    test_the_next_round_makes_none_again();
    test_low_weapons();
    test_a_small_board_registers_the_level_alone();
    for (size_t i = 0; i < made_count; ++i)
        free(made[i].rgba);
    puts("match_textures: ok");
    return EXIT_SUCCESS;
}
