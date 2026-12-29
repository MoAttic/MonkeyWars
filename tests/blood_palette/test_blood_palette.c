/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The texture of an effect in the blood color of the match. A GREEN match reads it from its own address, keeps it apart from
 * the red one and swaps its red and green. The real ribbon, palette, request and decoder run over a faked resource cache
 * with one mapped section, which refuses a read outside of it as the real one does. */
#include "COMMON/MANAGER.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "LISTS/LISTS.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/RIBBON_SHAPES.H"
#include "TEXTURE/TEXTURE_PALETTE.H"
#include "test_check.h"

#include <setjmp.h>
#include <stdint.h>
#include <string.h>

enum {
    SECTION_ADDRESS = 0x10000,
    SECTION_BYTES = 0x400000,
    TEXTURE_ADDRESS = 0x301088,
    TEXTURE_BYTES = 30872,
    TEXTURE = 5,
    RIBBON = 6,
    BLOCK_WORDS = 15,
    COLOUR_WORD = 14,
    ENTRIES = 4
};

extern void Fx_AttachActorRibbon(RibbonWorld *world, Shared_Particle *actor, s32 resourceId);
extern s32 **Textload_RequestTextureVariation(s32 *resource, s32 variation, s32 palette);

/* The ribbon record of the pack: a life of two seconds, a texture and the first shape twice. */
static struct {
    f32 life;
    char reserved4[0xC];
    s16 texture;
    char reserved12[0xD];
    u8 first, second;
} definition = {.life = 2.0f, .texture = TEXTURE};
_Static_assert(sizeof definition == 36, "ribbon pack record");

Shared_World g_world;
struct Shared_Game g_gameSettings;
unsigned int g_texturePaletteOverrideEnabled;
s32 g_textureVariationBypassEnabled;
char s_textureText[] = "Texture";
static const RibbonCorner corner;
const RibbonCorner *const g_ribbonBlendResourceTable[RIBBON_SHAPES] = {&corner};

static RibbonWorld world;
static int ribbons;

/* A texture of one frame in one palette of two colours: the info, the frames and the palettes are pack tables. */
static const u32 stored[BLOCK_WORDS] = {3, 20, 28, 44, 60, 0, 0, 1, 12, 16, 0, 1, 12, 16, 0};

/* What the cache holds: one decoded texture for each key. */
static struct {
    void *data;
    u32 key;
    u32 block[BLOCK_WORDS];
} entries[ENTRIES];
static int kept;

ListLink *Lists_MoveHeadToInactiveList(Lists18 *lists)
{
    (void)lists;
    return (ListLink *)&world.shapes[ribbons++];
}
void Lists_ClearHeader(ListHeader *list) { (void)list; }
void *Scene_GetLinkedResourceSection(void *scene, s32 index)
{
    Test_Check(scene == (void *)&g_world && index == RIBBON, "the ribbon definition is the one asked for");
    return &definition;
}
void Scene_LocateTextureResource(void *scene, s32 section, s32 *address, s32 *size)
{
    Test_Check(scene == (void *)&g_world && section == TEXTURE, "the texture of the ribbon is located");
    *address = TEXTURE_ADDRESS;
    *size = TEXTURE_BYTES;
}
s32 Ppdecom_UnpackResource(void *request, s32 keep)
{
    (void)request;
    (void)keep;
    return 1;
}

/* Only a linked particle adds a segment, and only a single frame of a texture is copied to a block of its own. */
void Graphu64_IdentityMatrix(void *matrix)
{
    (void)matrix;
    Test_Check(false, "no particle here is linked");
}
void *Fx_AppendRibbonSegment(void *owner, void *ribbon, void *local)
{
    (void)owner, (void)ribbon, (void)local;
    Test_Check(false, "no particle here is linked");
    return NULL;
}
void **Cache_AllocResourceBlock(s32 unused, void *request, s32 size)
{
    (void)unused, (void)request, (void)size;
    Test_Check(false, "the whole texture is decoded in place");
    return NULL;
}
void Cache_ReplaceResourceBlock(s32 unused, void *request, void *block)
{
    (void)unused, (void)request, (void)block;
    Test_Check(false, "the whole texture is decoded in place");
}

static jmp_buf fatal;

_Noreturn void G_Fatal(const char *format, ...)
{
    (void)format;
    longjmp(fatal, 1);
}

/** Stands in for the cache: reads a texture the first time its key is asked for and decodes it. */
void *Cache_RequestResource(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare,
                            u32 direct)
{
    (void)unused, (void)mode, (void)spare;
    for (int i = 0; i < kept; ++i) {
        if (entries[i].key == key) return (void *)&entries[i].data;
    }
    if (source < SECTION_ADDRESS || source + size > SECTION_ADDRESS + SECTION_BYTES) {
        (void)fprintf(stderr, "read of %u bytes at resource 0x%x\n", (unsigned)size, (unsigned)source);
    }
    Test_Check(source == TEXTURE_ADDRESS && size == TEXTURE_BYTES, "a texture is read from its own address");
    Test_Check(direct == 0, "a draw does not wait for a read");
    Test_Check(kept < ENTRIES, "no key is new twice");
    entries[kept].key = key;
    entries[kept].data = entries[kept].block;
    memcpy(entries[kept].block, stored, sizeof stored);
    const u8 colours[4] = {0xF8, 0x01, 0x07, 0xC0}; /* opaque red and clear green */
    memcpy(&entries[kept].block[COLOUR_WORD], colours, sizeof colours);
    struct ResourceLoadRequest request = {.node = (void *)&entries[kept].data, .key = (s32)key};
    ((void (*)(uintptr_t, struct ResourceLoadRequest *))tag)(owner, &request);
    return (void *)&entries[kept++].data;
}

/** Attaches a ribbon to a particle, asks for its texture and gives the first colour of its palette. */
static unsigned ribbon_colour(u32 effect_flags, s32 particle_flags, BloodMode blood)
{
    static struct EffectEntry effect;
    Shared_Particle particle = {.desc = &effect, .flags = particle_flags};
    effect.flags = effect_flags;
    g_gameSettings.bloodMode = (u8)blood;
    ItemMenuRenderNode *ribbon = &world.shapes[ribbons];
    Fx_AttachActorRibbon(&world, &particle, RIBBON);
    Test_Check(ribbon->model == TEXTURE_ADDRESS && ribbon->modelSecond == TEXTURE_BYTES, "a ribbon holds a plain address");
    void **texture = (void **)Textload_RequestTextureVariation(&ribbon->model, -1, ribbon->palette);
    const u8 *colour = (const u8 *)*texture + (size_t)COLOUR_WORD * 4;
    return (unsigned)colour[0] << 8U | colour[1];
}

/** Tells whether a key and a palette stop the game. */
static bool key_stops_the_game(u32 key, s32 palette)
{
    if (setjmp(fatal) != 0) return true;
    (void)Texture_PaletteCacheKey(key, palette);
    return false;
}

static void check_keys(void)
{
    for (s32 palette = 0; palette < TEXTURE_PALETTES; ++palette) {
        Test_Check(Texture_PaletteOfCacheKey(Texture_PaletteCacheKey(TEXTURE_ADDRESS, palette)) == palette,
                   "a key gives its palette back");
    }
    Test_Check(Texture_PaletteCacheKey(0x7FFFFFF0U, 0) == 0x7FFFFFF0U && Texture_PaletteOfCacheKey(0x7FFFFFF0U) == 0,
               "the last address of the resource space is no palette");
    Test_Check(key_stops_the_game(TEXTURE_ADDRESS, TEXTURE_PALETTES) && key_stops_the_game(TEXTURE_ADDRESS, -1),
               "a palette the decoder has not");
    Test_Check(key_stops_the_game(0x40000000U, TEXTURE_PALETTE_GREEN), "an address that would read as another palette");
}

int main(void)
{
    if (setjmp(fatal) != 0) Test_Check(false, "a ribbon in the blood color stops the game");
    Test_Check(ribbon_colour(EFFECT_BLOOD_COLORS, 0, BLOOD_GREEN) == 0x07C1U, "GREEN blood swaps red and green");
    Test_Check(ribbon_colour(EFFECT_BLOOD_COLORS, 0, BLOOD_RED) == 0xF801U, "RED blood keeps the stored colours");
    Test_Check(ribbon_colour(EFFECT_BLOOD_COLORS, 2, BLOOD_RED) == 0xFFC1U, "a particle with yellow blood takes red for green");
    Test_Check(kept == 3, "each palette is a texture of its own");
    Test_Check(ribbon_colour(0, 2, BLOOD_GREEN) == 0xF801U && kept == 3, "an effect with no blood shares the stored texture");
    check_keys();
    return 0;
}
