/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A blood mark shows the widest blood sprite of the splatter in the effect pack, at the size of its record and whole where the
 * picture is stored as a half. Blood shows the texels of that picture in the palette of the match, and oil its cover alone, dark all
 * over. A hole and a scorch show the impact mark of the cartridge, and so does the red dot of a laser, which is red all over. BLOOD
 * at HIGH throws the blood of a shot onto the wall behind the fighter and the floor under it. The draws and the texture requests
 * are recorded, the rest is the real game library. */
#include "ANIM/ANIMATION_FRAME.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/GAME_FAIL.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "TEXTURE/TEXTURE_PALETTE.H"
#include "blood_pack.h"
#include "motech/status.h"
#include "renderer/r_model.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

#include <math.h>
#include <setjmp.h>

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern void Fx_DrawBoundedParticleQuads(RibbonWorld *world);
extern void Fx_DrawRedParticleQuad(const void *matrix);
extern void Particle_HitTarget(void *particle);
extern Box g_cameraVolumeBounds;

enum { SHIFT_S = 4, SHIFT_T = 6, MARKS = 12, FORMAT_COLORS = 1, FORMAT_UNKNOWN = 2, FORMAT_INTENSITY = 3 };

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
    int format, palettes[2]; /* how the texture is stored, and the palettes it was asked for in */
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
void Effect_SetSoft(float range) { Test_Check(range == 0.0f, "a mark lies on the surface and never fades before it"); }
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
    Test_Check(resource[0] == BLOOD_PACK_TEXTURE && variation == -1, "all of it");
    seen.palettes[seen.requests++ % 2] = palette;
    return seen.loaded ? &seen : NULL;
}
void Textload_ReadTextureAnimationInfo(void *resource, Shared_AnimInfo *info) {
    static struct Shared_AnimFrame format;
    format = (struct Shared_AnimFrame){.kind = (u8)seen.format, .shiftS = SHIFT_S, .shiftT = SHIFT_T};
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
    seen.format = FORMAT_COLORS;
    g_gameSettings.bloodMode = BLOOD_RED;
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
    Test_Check(seen.mix == R_MIX_TEXEL && seen.prim[3] == 255, "in the colours of the picture, with the cover of the mark");
    Test_Check(seen.palettes[0] == TEXTURE_PALETTE_STORED, "which are stored red");
}

/* Lays blood and oil and draws them in a match of a blood color. */
static void draw_both(BloodMode mode, int format) {
    reset();
    g_gameSettings.bloodMode = (u8)mode;
    seen.format = format;
    Test_Check(Fx_LayMark(&world, at, up, R_DECAL_OIL, 1.0f, oil) && Fx_LayMark(&world, at, up, R_DECAL_BLOOD, 1.0f, oil), "both");
    Fx_DrawBoundedParticleQuads(&world);
}

static void check_colors(void) {
    draw_both(BLOOD_GREEN, FORMAT_COLORS);
    Test_Check(seen.draws == 2 && seen.requests == 2 && seen.unlocks == 2, "blood and oil are drawn apart");
    Test_Check(seen.palettes[0] == TEXTURE_PALETTE_GREEN && seen.palettes[1] == TEXTURE_PALETTE_STORED,
               "GREEN asks for the green palette and oil for none");
    Test_Check(seen.mix == R_MIX_DUOTONE && seen.prim[0] == 51 && seen.prim[1] == 102 && seen.prim[2] == 153, "oil has its colour");
    Test_Check(memcmp(seen.prim, seen.env, 3) == 0 && seen.prim[3] == 255, "at both ends of the texture");

    draw_both(BLOOD_NONE, FORMAT_COLORS);
    Test_Check(seen.draws == 0 && seen.requests == 0, "a match with no blood hides what lay there");

    /* A picture of intensities runs between the two colours of its effect, as the sprite does. */
    static const struct {
        BloodMode mode;
        u8 white[3], black[3];
    } tints[] = {{BLOOD_RED, {200, 10, 20}, {40, 0, 5}}, {BLOOD_GREEN, {10, 200, 20}, {0, 40, 5}}};
    for (size_t i = 0; i < sizeof tints / sizeof tints[0]; ++i) {
        reset();
        g_gameSettings.bloodMode = (u8)tints[i].mode;
        seen.format = FORMAT_INTENSITY;
        Test_Check(Fx_LayMark(&world, at, up, R_DECAL_BLOOD, 1.0f, oil), "a mark");
        Fx_DrawBoundedParticleQuads(&world);
        Test_Check(seen.mix == R_MIX_DUOTONE && memcmp(seen.prim, tints[i].white, 3) == 0 &&
                       memcmp(seen.env, tints[i].black, 3) == 0,
                   "from the black end to the white one, in the palette");
    }
}

/* Whether a picture stored in no known way stops the game. */
static bool unknown_stops(void) {
    if (setjmp(fatal) != 0) return true;
    draw_both(BLOOD_RED, FORMAT_UNKNOWN);
    return false;
}

/* ---- the blood of a shot ---- */

static bool censored, machine;
static int level, children;

struct MoTechEngine *Sys_Engine(void) { return NULL; }
MoTechCvarRegistry *motech_engine_cvars(struct MoTechEngine *engine) {
    (void)engine;
    return NULL;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    Test_Check(strcmp(name, "g_blood") == 0, "the blood is all a hit reads");
    *value = level;
    return MOTECH_OK;
}
bool Fighter_BleedsOil(SharedPlayer *player) {
    Test_Check(player != NULL, "the fighter that was struck");
    return censored || machine;
}
void Particle_SpawnChildEffect(Shared_Particle *particle, s32 model, s32 mode, s32 flags) {
    (void)particle, (void)mode, (void)flags;
    Test_Check(model == EFFECT_SPLATTER, "the effect of flesh");
    children++;
}
/* A floor at height 0 and a wall that stands a metre along x and looks back. */
bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static const MoTechVec3 corners[8] = {{-90, 0, -90}, {-90, 0, 90}, {90, 0, 90}, {90, 0, -90},
                                          {1, -9, -9},   {1, -9, 9},   {1, 9, 9},   {1, 9, -9}};
    static const uint32_t indices[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
    static const uint16_t surfaces[4] = {0};
    (void)low, (void)high;
    *out = (MoTechLevelMesh){corners, indices, surfaces, 8, 4};
    return true;
}

static int marks_of(R_DecalKind kind) {
    int count = 0;
    for (uint32_t place = 0; place < R_DECAL_PLACES; ++place) {
        R_DecalMark mark;
        count += R_Decals_Get(place, &mark) && mark.kind == kind;
    }
    return count;
}

static bool lies_at(uint32_t place, float x, float y, float z) {
    R_DecalMark mark;
    return R_Decals_Get(place, &mark) && fabsf(mark.center[0] - x) < 0.1f && fabsf(mark.center[1] - y) < 0.1f &&
           fabsf(mark.center[2] - z) < 0.1f;
}

static void check_spatter(void) {
    static const CVector3 along = {5.0f, 0.0f, 0.0f}, still = {0.0f, 0.0f, 0.0f};
    reset();
    Fx_ResetImpactEffects();
    Fx_SpatterBlood(&world, (CVector3){0.0f, 130.0f, 0.0f}, along, false);
    Test_Check(marks_of(R_DECAL_BLOOD) == 2 && lies_at(0, 100.0f, 130.0f, 0.0f) && lies_at(1, 65.0f, 0.0f, 0.0f),
               "the blood flies on to the wall and falls behind the body");
    Fx_ResetImpactEffects();
    Fx_SpatterBlood(&world, (CVector3){-400.0f, 130.0f, 0.0f}, along, true);
    Test_Check(marks_of(R_DECAL_OIL) == 1 && marks_of(R_DECAL_BLOOD) == 0 && lies_at(0, -335.0f, 0.0f, 0.0f),
               "a wall out of reach stays clean, and a machine leaves oil");
    Fx_ResetImpactEffects();
    Fx_SpatterBlood(&world, (CVector3){200.0f, 130.0f, 0.0f}, (CVector3){-1.0f, 0.0f, 0.0f}, false);
    Test_Check(marks_of(R_DECAL_BLOOD) == 1, "the back of a wall takes none");
    Fx_ResetImpactEffects();
    Fx_SpatterBlood(&world, (CVector3){0.0f, 130.0f, 0.0f}, still, false);
    Test_Check(marks_of(R_DECAL_BLOOD) == 1 && lies_at(0, 0.0f, 0.0f, 0.0f), "a shot with no way bleeds straight down");
    Fx_ResetImpactEffects();
    Fx_SpatterBlood(&world, (CVector3){0.0f, 1200.0f, 0.0f}, along, false);
    Test_Check(marks_of(R_DECAL_BLOOD) == 0, "high over the level nothing is near");
}

typedef struct Shot {
    int level, mode;  /* BLOOD and BLOOD COLOR */
    s32 bone;         /* what the struck bone is made of */
    u32 actor, state; /* flags of the actor, and of its behavior */
    bool machine;
    int blood, oil; /* the marks it leaves */
    const char *what;
} Shot;

static void check_shots(void) {
    enum { FIGHTER = 0x300000, ARMOR = 1, FLESH = 4, MACHINE = 5, SPARED = 2, BULLET = 1009 };
    static const Shot shots[] = {
        {BLOOD_LEVEL_HIGH, BLOOD_RED, FLESH, FIGHTER, 0, false, 2, 0, "HIGH marks the wall and the floor"},
        {BLOOD_LEVEL_HIGH, BLOOD_GREEN, FLESH, FIGHTER, 0, false, 2, 0, "in either color"},
        {BLOOD_LEVEL_HIGH, BLOOD_RED, FLESH, FIGHTER, 0, true, 0, 2, "with oil for a machine"},
        {BLOOD_LEVEL_HIGH, BLOOD_RED, MACHINE, FIGHTER, 0, false, 0, 2, "and for a bone of machine blood"},
        {BLOOD_LEVEL_HIGH, BLOOD_NONE, FLESH, FIGHTER, 0, false, 0, 0, "no blood leaves no mark"},
        {BLOOD_LEVEL_ORIGINAL, BLOOD_RED, FLESH, FIGHTER, 0, false, 0, 0, "ORIGINAL marks nothing"},
        {BLOOD_LEVEL_HIGH, BLOOD_RED, ARMOR, FIGHTER, 0, false, 0, 0, "a bone that is no flesh bleeds nothing"},
        {BLOOD_LEVEL_HIGH, BLOOD_RED, FLESH, FIGHTER, SPARED, false, 0, 0, "nor does one whom the hit spares"},
        {BLOOD_LEVEL_HIGH, BLOOD_RED, FLESH, 0, 0, false, 0, 0, "nor an actor that is no fighter"},
    };
    static struct ActorDefinitionFlagsView character = {.kind = 11};
    static SharedPlayer struck;
    static PackedMatrixWords bone;
    static Shared_Particle bullet;
    static EffectEntry entry;
    for (size_t i = 0; i < sizeof shots / sizeof shots[0]; ++i) {
        const Shot *shot = &shots[i];
        reset();
        Fx_ResetImpactEffects();
        pack.events.particles[FLESH] = EFFECT_SPLATTER;
        entry = (EffectEntry){.impactRef = offsetof(BloodPack, events) - offsetof(BloodPack, scales)};
        level = shot->level;
        machine = shot->machine;
        children = 0;
        g_gameSettings.bloodMode = (u8)shot->mode;
        memset(&struck, 0, sizeof struck);
        struck.actor.kind = 1;
        struck.actor.flags = (__typeof__(struck.actor.flags))shot->actor;
        struck.actor.definition = &character;
        struck.actor.alternateAnimationMatrices = &bone;
        struck.actor.behavior.animation = &struck;
        struck.actor.behavior.flags = (__typeof__(struck.actor.behavior.flags))shot->state;
        memset(&g_currentActorInstance, 0, sizeof g_currentActorInstance);
        g_currentActorInstance.actor = &struck.actor;
        g_currentActorInstance.origin = (CVector3){0.0f, 130.0f, 0.0f};
        g_currentActorInstance.direction = (CVector3){5.0f, 0.0f, 0.0f};
        g_currentActorInstance.bounds.effectKind = (__typeof__(g_currentActorInstance.bounds.effectKind))shot->bone;
        g_collisionCurrentActor = &g_currentActorInstance;
        memset(&bullet, 0, sizeof bullet);
        bullet.inst.type = BULLET;
        bullet.desc = &entry;
        Particle_HitTarget(&bullet);
        Test_Check(children == (shot->bone != ARMOR), "flesh shows its effect at every level");
        Test_Check(marks_of(R_DECAL_BLOOD) == shot->blood && marks_of(R_DECAL_OIL) == shot->oil, shot->what);
    }
    machine = false;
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
    check_colors();
    check_spatter();
    check_shots();
    check_waits_and_hides();
    check_impacts();
    check_laser_dot();
    Test_Check(unknown_stops(), "a picture stored in no known way");
    check_missing();
    return 0;
}
