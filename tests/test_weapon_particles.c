/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify first-person weapon-attached particles (flag 0x400000
 * owned by the active first-person view camera's player) are excluded from the wide world FOV
 * pass (pass 1) and drawn in the weapon FOV pass (pass 2) with the weapon lens fovY, while
 * world particles, third-person particles, and other-player particles stay in the world pass. */
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "gbi.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct DrawParticle {
    Shared_Particle particle;
    char reserved1DC[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
    struct DrawParticle *next;
#endif
} DrawParticle;

typedef struct ParticleDrawWorld {
    char reserved[0xFC00];
    IntrusiveList free;
    IntrusiveList render;
} ParticleDrawWorld;

#include "PORT/PARTICLE_PASS.H"
extern void Particle_DrawRenderListPass(ParticleDrawWorld *world, GameplayCamera *view, ParticlePass pass);
extern void Particle_DrawRenderList(ParticleDrawWorld *world, GameplayCamera *view);

static struct {
    Gfx dl_buf[256];
    ParticleDrawWorld world;
    GameplayCamera view1, view2;
    struct Player player1, player2;
    Shared_ParticleOwner owner1, owner2;
    struct Shared_ParticleDesc desc_sprite;
    DrawParticle muzzle_p1, world_p1, muzzle_p2;
} arena;
#define dl_buf (arena.dl_buf)
#define world (arena.world)
#define view1 (arena.view1)
#define view2 (arena.view2)
#define player1 (arena.player1)
#define player2 (arena.player2)
#define owner1 (arena.owner1)
#define owner2 (arena.owner2)
#define desc_sprite (arena.desc_sprite)
#define muzzle_p1 (arena.muzzle_p1)
#define world_p1 (arena.world_p1)
#define muzzle_p2 (arena.muzzle_p2)

#if __SIZEOF_POINTER__ > 4
u32 n64c_guest_word(const void *host)
{
    uintptr_t a = (uintptr_t)host, b = (uintptr_t)&arena;
    if (!host) return 0;
    if (a >= b && a < b + sizeof(arena)) return 0x80100000u + (u32)(a - b);
    return (u32)a;
}
void *n64c_guest_pointer(u32 word)
{
    if (!word) return NULL;
    if (word >= 0x80100000u && word < 0x80100000u + (u32)sizeof(arena))
        return (void *)((uintptr_t)&arena + (word - 0x80100000u));
    return (void *)(uintptr_t)word;
}
N64cGuestPtr g_displayListCursor;
#else
Gfx *g_displayListCursor = dl_buf;
#endif
GlobalsMenuSetOptionsSceneSelection g_gameplayCameraList;
s32 g_playerWeaponClassMode = 1;
s32 g_lightingBufferIndex = 0;
float g_particleRibbonHeightScale = 1.0f;
float g_particleOwnerImpactRadiusAndStrength[2] = {1.0f, 1.0f};
char g_actorParticleScene;

static const Shared_Particle *drawn[16];
static float built_fov[16];
static int drawn_count;
static int built_count;

void Geometry_SetColorDither(s32 ditherMode) { (void)ditherMode; }
s32 Visdata_TestBoxAgainstFrustum(CQuatern *planes, Box *box) { (void)planes; (void)box; return 1; }
void Graphu64_TransformPoint(void *mtx, CVector3 *in, CVector3 *out) { (void)mtx; *out = *in; }
void Particle_BuildMatrixFov(Shared_Particle *particle, PackedMatrixWords *out, GameplayCamera *camera, f32 depth, f32 fovY)
{
    (void)particle; (void)out; (void)depth; (void)camera;
    if (built_count < 16) built_fov[built_count++] = fovY;
}
void Particle_BuildMatrix(Shared_Particle *particle, PackedMatrixWords *out, GameplayCamera *camera, f32 depth)
{
    Particle_BuildMatrixFov(particle, out, camera, depth, camera ? camera->fovY : -1.0f);
}
void Particle_DrawSprite(Shared_Particle *particle, GameplayCamera *view)
{
    (void)view;
    if (drawn_count < 16) drawn[drawn_count++] = particle;
}
void Particle_DrawModel(Shared_Particle *particle, GameplayCamera *view)
{
    (void)view;
    if (drawn_count < 16) drawn[drawn_count++] = particle;
}
void n64c_lights_add(float x, float y, float z, float radius,
                     float r, float g, float b, float intensity, unsigned flags)
{
    (void)x; (void)y; (void)z; (void)radius; (void)r; (void)g; (void)b; (void)intensity; (void)flags;
}
/* The light seam: which sidecar adds and handle upgrades the draw makes. */
static int lights_added;
static int viewmodel_lights_added;
static int lights_upgraded;
static unsigned upgraded_source;
static float upgraded_intensity;
static int lights_dropped;
static unsigned dropped_source;
void n64c_lights_add_ex(float x, float y, float z, float radius,
                        float r, float g, float b, float intensity,
                        float falloff, float wrap, float spec_scale, unsigned flags)
{
    (void)x; (void)y; (void)z; (void)radius; (void)r; (void)g; (void)b; (void)intensity;
    (void)falloff; (void)wrap; (void)spec_scale;
    ++lights_added;
    if (flags & (1u << 9)) /* N64C_LIGHT_VIEWMODEL */
        ++viewmodel_lights_added;
}
void n64c_lights_drop_source(unsigned source)
{
    ++lights_dropped;
    dropped_source = source;
}
void n64c_lights_upgrade_source(unsigned source, float x, float y, float z, float radius,
                                float r, float g, float b, float intensity,
                                float falloff, float wrap, float spec_scale, unsigned flags)
{
    (void)x; (void)y; (void)z; (void)radius; (void)r; (void)g; (void)b;
    (void)falloff; (void)wrap; (void)spec_scale; (void)flags;
    ++lights_upgraded;
    upgraded_source = source;
    upgraded_intensity = intensity;
}
#include "gfx/n64c_lights.h"
#include "gfx/n64c_particle_lights.h"
/* One effect that upgrades its own pool light and decays as a flare. Every other effect shines no light. */
enum { OWN_FLARE_TYPE = 1027 };
static const N64cParticleLight own_flare = {OWN_FLARE_TYPE, 300.0f, 2.0f, 1.3f, 0.6f, 0.6f, {0.6f, 1.0f, 0.3f}, 0.6f,
                                            N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW, 1};
const N64cParticleLight *n64c_particle_light(unsigned type) { return type == OWN_FLARE_TYPE ? &own_flare : 0; }
/* A deployed PFM mine is dark. The Mag 60 shot has a gun flash. */
enum { DARK_MINE_TYPE = 1034, MAG60_TYPE = 1009 };
int n64c_particle_light_dark(unsigned type) { return type == DARK_MINE_TYPE; }
static const N64cParticleLight mag60_flash = {MAG60_TYPE, 150.0f, 3.2f, 1.4f, 0.4f, 1.1f, {1.0f, 0.86f, 0.58f}, 0.8f,
                                              N64C_LIGHT_MUZZLE | N64C_LIGHT_VIEWMODEL, 0};
const N64cParticleLight *n64c_viewmodel_flash_light(unsigned type) { return type == MAG60_TYPE ? &mag60_flash : 0; }
void n64c_flare_lifetime_decay(float elapsed, float total, float *intensity_scale, float *radius_scale)
{
    (void)elapsed; (void)total;
    if (intensity_scale) *intensity_scale = 0.5f;
    if (radius_scale) *radius_scale = 1.0f;
}
void Particle_DrawGroundShadow(Shared_Particle *particle, GameplayCamera *view) { (void)particle; (void)view; }
void Fx_AddParticleRibbonSamples(void *effectWorld, Shared_Particle *particle, PackedMatrixWords *matrix)
{
    (void)effectWorld; (void)particle; (void)matrix;
}
__attribute__((no_instrument_function)) void __cyg_profile_func_enter(void *fn, void *site) { (void)fn; (void)site; }
__attribute__((no_instrument_function)) void __cyg_profile_func_exit(void *fn, void *site) { (void)fn; (void)site; }

static int failures;
static void check(const char *name, int ok)
{
    printf("%s: %s\n", name, ok ? "passed" : "FAILED");
    failures |= !ok;
}

static void reset_list(void)
{
    memset(&world, 0, sizeof world);
    memset(&muzzle_p1, 0, sizeof muzzle_p1);
    memset(&world_p1, 0, sizeof world_p1);
    memset(&muzzle_p2, 0, sizeof muzzle_p2);
    GUEST_SET(g_displayListCursor, dl_buf);
    drawn_count = built_count = 0;

    desc_sprite.renderModel = 0;
    desc_sprite.flags = 0;

    GUEST_SET(player1.camera, &view1);
    GUEST_SET(player2.camera, &view2);
    owner1.flags = 0x300000;
    GUEST_SET(owner1.player, &player1);
    owner2.flags = 0x300000;
    GUEST_SET(owner2.player, &player2);

    /* 1. First-person weapon muzzle flash owned by player 1 (flag 0x400000). */
    muzzle_p1.particle.flags = 0x400000;
    GUEST_SET(muzzle_p1.particle.owner, &owner1);
    GUEST_SET(muzzle_p1.particle.desc, &desc_sprite);
    GUEST_SET(muzzle_p1.next, &world_p1);

    /* 2. Free-flying world projectile/smoke owned by player 1 (no 0x400000). */
    world_p1.particle.flags = 0;
    GUEST_SET(world_p1.particle.owner, &owner1);
    GUEST_SET(world_p1.particle.desc, &desc_sprite);
    world_p1.particle.size = (CVector3){1.0f, 1.0f, 1.0f};
    GUEST_SET(world_p1.next, &muzzle_p2);

    /* 3. Another player's muzzle flash (owned by player 2, seen in world FOV from view1). */
    muzzle_p2.particle.flags = 0x400000;
    GUEST_SET(muzzle_p2.particle.owner, &owner2);
    GUEST_SET(muzzle_p2.particle.desc, &desc_sprite);
    GUEST_SET(muzzle_p2.next, 0);

    GUEST_SET(world.render.head, &muzzle_p1);
}

int main(void)
{
    const float fovs[3] = {60.0f, 80.0f, 100.0f};
    const float weapon_fov = 47.5f;
    for (int i = 0; i < 3; ++i) {
        memset(&view1, 0, sizeof view1);
        memset(&view2, 0, sizeof view2);
        view1.mode = 0;
        view1.fovY = fovs[i];
        view1.clipBounds[0] = (CVector3){-100.0f, -100.0f, -100.0f};
        view1.clipBounds[1] = (CVector3){100.0f, 100.0f, 100.0f};
        GUEST_SET(g_gameplayCameraList.camera, &view1);

        /* World pass (pass 1): skips player 1's first-person muzzle flash, draws world + player 2 effects. */
        reset_list();
        const ParticlePass worldPass = {PARTICLE_PASS_WORLD, 0.0f};
        const ParticlePass weaponPass = {PARTICLE_PASS_WEAPON, weapon_fov};
        Particle_DrawRenderListPass(&world, &view1, worldPass);
        check("world_pass_draws_world_and_other_player",
              drawn_count == 2 && drawn[0] == &world_p1.particle && drawn[1] == &muzzle_p2.particle);
        check("world_pass_leaves_weapon_muzzle_unbuilt", (muzzle_p1.particle.flags & 0x100000) == 0);
        check("world_pass_uses_world_fov", built_count == 2 && built_fov[0] == fovs[i] && built_fov[1] == fovs[i]);

        /* Weapon pass (pass 2): draws only player 1's first-person muzzle flash with weapon lens fovY. */
        drawn_count = built_count = 0;
        Particle_DrawRenderListPass(&world, &view1, weaponPass);
        check("weapon_pass_draws_only_view_muzzle", drawn_count == 1 && drawn[0] == &muzzle_p1.particle);
        check("weapon_pass_uses_weapon_fov", built_count == 1 && built_fov[0] == weapon_fov);
        check("weapon_pass_leaves_the_view_lens_alone", view1.fovY == fovs[i]);
    }

    /* Third-person mode (view->mode == 1): player 1's 0x400000 particle stays in world pass. */
    memset(&view1, 0, sizeof view1);
    view1.mode = 1;
    view1.fovY = 100.0f;
    view1.clipBounds[0] = (CVector3){-100.0f, -100.0f, -100.0f};
    view1.clipBounds[1] = (CVector3){100.0f, 100.0f, 100.0f};
    GUEST_SET(g_gameplayCameraList.camera, &view1);
    reset_list();
    Particle_DrawRenderListPass(&world, &view1, (ParticlePass){PARTICLE_PASS_WORLD, 0.0f});
    check("third_person_keeps_attached_in_world_pass", drawn_count == 3);

    /* Default pass 0 (Original / default FOV): all particles draw together. */
    view1.mode = 0;
    reset_list();
    Particle_DrawRenderList(&world, &view1);
    check("default_pass_draws_all", drawn_count == 3);

    /* A particle that owns pool light 0x80201234 and upgrades it reaches that light by its handle, with its flare
     * decay applied. A particle that owns a pool light and has no profile leaves it alone, however long it lives. */
    reset_list();
    world_p1.particle.inst.type = OWN_FLARE_TYPE;
    world_p1.particle.handle = (s32)0x80201234u;
    world_p1.particle.opacity = 255;
    world_p1.particle.life = 120;
    muzzle_p2.particle.handle = (s32)0x80205678u;
    muzzle_p2.particle.life = 600;
    lights_added = lights_upgraded = 0;
    upgraded_source = 0;
    Particle_DrawRenderListPass(&world, &view1, (ParticlePass){PARTICLE_PASS_WORLD, 0.0f});
    check("owned_light_upgrades_by_handle", lights_upgraded == 1 && upgraded_source == 0x80201234u);
    check("owned_flare_light_decays", upgraded_intensity > 0.99f && upgraded_intensity < 1.01f);
    check("unprofiled_owned_light_is_left_alone", lights_added == 0);
    check("lit_owned_lights_are_not_dropped", lights_dropped == 0);

    /* A deployed mine that holds pool light 0x80209abc drops it from the frame in either pass, even when the pass does
     * not draw it. The other particles' lights stay. */
    reset_list();
    muzzle_p1.particle.inst.type = DARK_MINE_TYPE;
    muzzle_p1.particle.handle = (s32)0x80209abcu;
    muzzle_p2.particle.handle = (s32)0x80205678u;
    lights_dropped = 0;
    dropped_source = 0;
    Particle_DrawRenderListPass(&world, &view1, (ParticlePass){PARTICLE_PASS_WORLD, 0.0f});
    check("dark_mine_pool_light_dropped_even_unseen", lights_dropped == 1 && dropped_source == 0x80209abcu);
    muzzle_p1.particle.handle = 0;
    lights_dropped = 0;
    Particle_DrawRenderListPass(&world, &view1, (ParticlePass){PARTICLE_PASS_WEAPON, weapon_fov});
    check("dark_mine_without_pool_light_drops_nothing", lights_dropped == 0);

    /* The Mag 60 gun flash lights the shooter's own first person gun alone: player 1's shot in player 1's view adds
     * one viewmodel light, player 2's shot seen from player 1's view adds none, and a third person view adds none. */
    reset_list();
    muzzle_p1.particle.inst.type = MAG60_TYPE;
    muzzle_p1.particle.opacity = 255;
    muzzle_p2.particle.inst.type = MAG60_TYPE;
    muzzle_p2.particle.opacity = 255;
    viewmodel_lights_added = 0;
    Particle_DrawRenderListPass(&world, &view1, (ParticlePass){PARTICLE_PASS_WEAPON, weapon_fov});
    check("mag60_flash_lights_own_gun", viewmodel_lights_added == 1);
    viewmodel_lights_added = 0;
    Particle_DrawRenderListPass(&world, &view1, (ParticlePass){PARTICLE_PASS_WORLD, 0.0f});
    check("mag60_flash_skips_other_players_shot", viewmodel_lights_added == 0);
    view1.mode = 1;
    reset_list();
    muzzle_p1.particle.inst.type = MAG60_TYPE;
    muzzle_p1.particle.opacity = 255;
    viewmodel_lights_added = 0;
    Particle_DrawRenderList(&world, &view1);
    check("mag60_flash_skips_third_person", viewmodel_lights_added == 0);
    view1.mode = 0;

    return failures;
}
