/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A blood mark shows the widest blood sprite of the splatter in the effect pack, at the size of its record and whole where the
 * picture is stored as a half. The mark gives the colour and the texture the cover. A hole and a scorch show the impact mark
 * of the cartridge, and so does the red dot of a laser, which is red all over. The draws and the texture requests are recorded, the rest is the real game library. */
#include "ANIM/ANIMATION_FRAME.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_FAIL.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "TEXTURE/TEXTURE_PALETTE.H"
#include "blood_pack.h"
#include "renderer/r_model.h"
#include "test_check.h"

#include <math.h>
#include <setjmp.h>

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void Fx_DrawBoundedParticleQuads(RibbonWorld *world);
extern void Fx_DrawRedParticleQuad(const void *matrix);
extern Box g_cameraVolumeBounds;

enum { SHIFT_S = 4, SHIFT_T = 6, MARKS = 12 };

typedef struct Record {
    s16 x, y, z;
    u16 flag;
    s16 s, t;
    u8 color[4];
} Record;

static RibbonWorld world;
static BloodPack pack;
static jmp_buf fatal;

/* What the draws asked for. */
static struct {
    bool loaded; /* the cache has the texture */
    int requests, unlocks, binds, impacts, draws, quads;
    unsigned scale_s, scale_t, wrap;
    R_ColorMix mix;
    u8 prim[4], env[4];
    s16 low, high; /* of the texture coordinates */
} seen;

_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(fatal, 1);
}
void Effect_Begin(void) {}
void Effect_SetBlend(R_BlendMode blend) { Test_Check(blend == R_BLEND_ALPHA, "a mark covers what is under it"); }
void Effect_SetMix(R_ColorMix mix) { seen.mix = mix; }
void Effect_SetPrim(unsigned r, unsigned g, unsigned b, unsigned a) {
    const u8 color[4] = {(u8)r, (u8)g, (u8)b, (u8)a};
    memcpy(seen.prim, color, sizeof color);
}
void Effect_SetEnv(unsigned r, unsigned g, unsigned b, unsigned a) {
    const u8 color[4] = {(u8)r, (u8)g, (u8)b, (u8)a};
    memcpy(seen.env, color, sizeof color);
}
void Effect_SetModelview(const void *matrix) { (void)matrix; }
void Effect_SetUvScale(unsigned scale_s, unsigned scale_t) {
    seen.scale_s = scale_s;
    seen.scale_t = scale_t;
}
int Effect_DrawQuad(const void *records) {
    Test_Check(records == g_particleQuadVertices, "the quad of the impact mark");
    seen.quads++;
    return 0;
}
void Effect_SetIntensity(const uint8_t *texels, uint32_t width, uint32_t height) {
    Test_Check(texels == g_materialIntensityMaskTexture && width == 16 && height == 16, "the impact mark of the cartridge");
    seen.impacts++;
}
int Effect_DrawTriangles(const void *records, uint32_t count, const uint16_t *indices, uint32_t index_count) {
    const Record *corners = records;
    Test_Check(count == index_count && count % 3 == 0 && indices[count - 1] == count - 1, "a list of triangles");
    for (uint32_t i = 0; i < count; ++i) {
        seen.low = corners[i].s < seen.low ? corners[i].s : seen.low;
        seen.high = corners[i].s > seen.high ? corners[i].s : seen.high;
    }
    seen.draws++;
    return 0;
}
void Textload_LocateTextureResource(s32 *resource, s32 texture) {
    Test_Check(texture == BLOOD_PACK_TEXTURE, "the texture of the wide blood sprite");
    resource[0] = texture;
    resource[1] = 0;
}
void *Textload_RequestTextureVariation(s32 *resource, s32 variation, s32 palette) {
    Test_Check(resource[0] == BLOOD_PACK_TEXTURE && variation == -1 && palette == TEXTURE_PALETTE_STORED, "in its stored colours");
    seen.requests++;
    return seen.loaded ? &seen : NULL;
}
void Textload_ReadTextureAnimationInfo(void *resource, Shared_AnimInfo *info) {
    static struct Shared_AnimFrame format = {.kind = 3, .shiftS = SHIFT_S, .shiftT = SHIFT_T};
    Test_Check(resource == &seen, "the texture the cache gave");
    *info = (Shared_AnimInfo){.count = 1, .variationCount = 1, .frame = &format};
}
void Textload_BindEffectFrame(void *resource, unsigned frame, unsigned scale_s, unsigned scale_t, unsigned wrap) {
    Test_Check(resource == &seen && frame == 0, "the one frame of the texture");
    seen.binds++;
    seen.scale_s = scale_s;
    seen.scale_t = scale_t;
    seen.wrap = wrap;
}
void Cache_UnlockResource(void *cache, void *resource) {
    (void)cache;
    Test_Check(resource == &seen, "the texture goes back to the cache");
    seen.unlocks++;
}

/* A floor through the middle of the box asked for, that looks up. */
static bool floor_ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[4];
    static uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    static uint16_t surfaces[2];
    const float y = 0.5f * (low[1] + high[1]);
    corners[0] = motech_vec3(low[0], y, low[2]);
    corners[1] = motech_vec3(low[0], y, high[2]);
    corners[2] = motech_vec3(high[0], y, high[2]);
    corners[3] = motech_vec3(high[0], y, low[2]);
    *out = (MoTechLevelMesh){corners, indices, surfaces, 4, 2};
    return true;
}

static const CVector3 at = {1.0f, 2.0f, 3.0f}, up = {0.0f, 1.0f, 0.0f};
static const float oil[4] = {0.2f, 0.4f, 0.6f, 1.0f};

static void reset(void) {
    memset(&world, 0, sizeof world);
    memset(&seen, 0, sizeof seen);
    seen.loaded = true;
    pack = BloodPack_Make();
    g_world.batchSlotPool.resource = &pack;
    Hud_InitializeWorldActorPools(&world);
    R_Decals_Reset(floor_ground);
    g_cameraVolumeBounds = (Box){{-500.0f, -500.0f, -500.0f}, {500.0f, 500.0f, 500.0f}};
}

/* How far the mark of a place goes from its hit, which is the half diagonal of its picture. */
static float reach_of(uint32_t place) {
    R_DecalMark mark;
    float reach = 0.0f;
    Test_Check(R_Decals_Get(place, &mark), "a mark");
    for (size_t i = 0; i < mark.vertex_count; ++i)
        reach = fmaxf(reach, hypotf(mark.vertices[i].position.x - at.x, mark.vertices[i].position.z - at.z));
    return reach;
}

static bool near(float value, float expected) {
    return fabsf(value - expected) < 0.01f * expected;
}

static void check_picture(void) {
    reset();
    const FxBloodPicture picture = Fx_BloodPictureOf(&pack);
    Test_Check(picture.entry == &pack.records[BLOOD_PACK_WIDE], "the widest blood sprite of the splatter");
    Test_Check(picture.half_width == BLOOD_PACK_HALF_WIDTH && picture.half_height == BLOOD_PACK_HALF_HEIGHT,
               "at the middle of the sizes of its record");
    const float diagonal = hypotf(BLOOD_PACK_HALF_WIDTH, BLOOD_PACK_HALF_HEIGHT);
    Test_Check(Fx_LayMark(&world, at, up, R_DECAL_BLOOD, 1.0f, oil) && near(reach_of(0), diagonal), "a mark of that size");
    Test_Check(Fx_LayMark(&world, at, up, R_DECAL_BLOOD, 1.4f, oil) && near(reach_of(1), 1.4f * diagonal), "and a larger one");
    Test_Check(Fx_LayMark(&world, at, up, R_DECAL_BULLET, 1.0f, oil) &&
                   near(reach_of(2), hypotf(g_impactMarkScaleConstants[0], g_impactMarkScaleConstants[0])),
               "a hole has the size of the cartridge's impact mark");
}

/* Whether the search of the pack stops the game. */
static bool stops(void *resource) {
    if (setjmp(fatal) != 0) return true;
    (void)Fx_BloodPictureOf(resource);
    return false;
}

static void check_missing(void) {
    reset();
    Test_Check(!stops(&pack), "a pack with a splatter");
    Test_Check(stops(NULL), "no pack");
    for (int i = 0; i < BLOOD_PACK_RECORDS; ++i) pack.records[i].flags = 0;
    Test_Check(stops(&pack), "a splatter with no blood");
    reset();
    pack.key_count = 1;
    Test_Check(stops(&pack), "a pack with no splatter");
}

static void check_draw(void) {
    reset();
    for (int i = 0; i < MARKS; ++i) Test_Check(Fx_LayMark(&world, at, up, R_DECAL_BLOOD, 1.0f, oil), "a mark");
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(seen.draws == MARKS && seen.requests == 1 && seen.unlocks == 1, "one request draws every mark");
    Test_Check(seen.binds == 1, "in one texture");
    Test_Check(seen.impacts == 0, "and no blood shows the impact mark");
    Test_Check(seen.scale_s == 0x800U && seen.scale_t == 0x1000U && seen.wrap == 1,
               "the half picture is mirrored to a whole one, on its axis alone");
    Test_Check(seen.low == -32768 && seen.high == 0, "over the corners of the sprite quad");
    Test_Check(seen.mix == R_MIX_DUOTONE && seen.prim[0] == 51 && seen.prim[1] == 102 && seen.prim[2] == 153, "in its colour");
    Test_Check(memcmp(seen.prim, seen.env, 3) == 0 && seen.prim[3] == 255, "at both ends of the texture");
}

static void check_waits_and_hides(void) {
    reset();
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(seen.requests == 0, "a level with no blood asks for no texture");
    Test_Check(Fx_LayMark(&world, at, up, R_DECAL_BLOOD, 1.0f, oil), "a mark");
    seen.loaded = false;
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(seen.requests == 1 && seen.draws == 0 && seen.unlocks == 0, "nothing shows before the texture is read");
    seen.loaded = true;
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(seen.draws == 1, "then the mark does");
    g_cameraVolumeBounds.max.x = at.x;
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(seen.requests == 2 && seen.draws == 1, "a mark out of view asks for nothing");
}

static void check_impacts(void) {
    reset();
    Test_Check(Fx_LayMark(&world, at, up, R_DECAL_BULLET, 1.0f, oil) && Fx_LayMark(&world, at, up, R_DECAL_SCORCH, 1.0f, oil),
               "a hole and a scorch");
    Fx_DrawBoundedParticleQuads(&world);
    Test_Check(seen.draws == 2 && seen.impacts == 1 && seen.requests == 0, "both show the impact mark");
    Test_Check(seen.low == 0 && seen.high == 16 * 32, "whole");
}

static void check_laser_dot(void) {
    static const u8 red[4] = {200, 0, 0, 150};
    static const PackedMatrixWords place;
    reset();
    Fx_DrawRedParticleQuad(NULL);
    Test_Check(seen.quads == 0, "a dot with no place");
    Fx_DrawRedParticleQuad(&place);
    Test_Check(seen.quads == 1 && seen.impacts == 1 && seen.scale_s == 0x8000U && seen.scale_t == 0x8000U, "the impact mark, whole");
    Test_Check(seen.mix == R_MIX_DUOTONE && memcmp(seen.prim, red, 4) == 0 && memcmp(seen.env, red, 3) == 0,
               "red at both ends of the texture, with no black in it");
}

int main(void) {
    if (setjmp(fatal) != 0) Test_Check(false, "a blood mark stops the game");
    check_picture();
    check_draw();
    check_waits_and_hides();
    check_impacts();
    check_laser_dot();
    check_missing();
    return 0;
}
