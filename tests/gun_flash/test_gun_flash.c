/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The flash and the bullet of a gun. An animation event of the gun in the hand spawns the effects through the game's own
 * path, and the game's own particle pass draws them: a flash of one tick is one opaque quad in the weapon pass, and a
 * bullet is a short faint streak in Dynamic lighting and the cartridge's sprite in Original. A pause leaves both whole.
 * What follows a fighter or a shot moves on every tick, also on those that no picture shows. */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MANAGER.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/PARTICLE_PASS.H"
#include "PORT/PAUSE_STATE.H"
#include "LISTS/LISTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SYSTEM/LIST.H"
#include "TEXTURE/TEXTURE_KEY.H"
#include "assets/tests/pack_fixture.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_threads.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "renderer/r_shots.h"
#include "test_check.h"
#include "test_combiner.h"
#include "test_text.h"

#include <float.h>
#include <math.h>

extern void Batch_InitSlotPool(SlotPool *pool, void *resource);
extern s32 g_lightingBufferIndex;
extern void Particle_StepAttachments(EffectSystem *system);
extern void Particle_UpdateSystem(EffectSystem *system);
extern void Particle_DrawRenderListPass(EffectSystem *system, GameplayCamera *view, ParticlePass pass);
extern void Gobjinst_DispatchAnimationIntervalEvents(char *object, void *animation, f32 from, f32 to);

enum { TARGET = 64, FRAMES = 3, SPAWN_EVENT = 1, MATCH_MODE = 4 };
enum { RECORD_FLASH, RECORD_BULLET, RECORD_LONG_BULLET, RECORD_IMPACT, RECORDS };
enum { ENTRIES = 8 };

/** The colour and fade records of an effect, as the pack holds them: every one black or zero but what a test reads. */
typedef struct Records {
    struct EffectParams general[RECORDS];
    u8 colour[16];
    u32 scale[6];
    u32 zero[8];
    u8 impact[152]; /* no event and no contact callback */
} Records;

/** The effect resource: its records, the sorted effect numbers and the effects. */
static struct {
    u32 head[5];
    Records records;
    struct {
        s32 header, count;
        u32 keys[ENTRIES];
    } groups;
    struct {
        s32 header, count;
        EffectEntry entries[ENTRIES];
    } effects;
} pack;

#define REF(member) ((u32)offsetof(Records, member))

/** A texture resource as the cache holds one: info, three frames of one CI4 texel, one palette of sixteen colours. */
static struct {
    s32 head[5];
    u8 info[8];
    s32 frames[5];
    u8 texels[FRAMES][4];
    s32 palettes[3];
    u8 colours[32];
} texture;
static struct CMemEntry texture_entry;

/** Stands in for the cache: every effect draws the one texture. */
s32 **Textload_RequestTextureVariation(s32 *resource, s32 variation, s32 palette)
{
    (void)resource, (void)variation, (void)palette;
    texture_entry.references++;
    return (s32 **)&texture_entry;
}

void **Textload_RequestTextureVariationSync(s32 *resource, s32 variation, s32 palette)
{
    return (void **)Textload_RequestTextureVariation(resource, variation, palette);
}

static uint32_t size_w, size_h;
static bool fake_size_set(uint32_t w, uint32_t h) { size_w = w, size_h = h; return true; }
static bool fake_size(uint32_t *w, uint32_t *h) { *w = size_w, *h = size_h; return true; }
static bool fake_resources(const R_Mesh *resources, size_t keep) { (void)resources, (void)keep; return true; }
static bool fake_render(const R_CommandList *commands) { return R_Validate(commands); }
static bool fake_present(void) { return true; }
static bool fake_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) { (void)rgb, (void)w, (void)h; return false; }
static void fake_capture_free(unsigned char *rgb) { (void)rgb; }

static int image_load(void *user, const char *path, Pack_Image *out)
{
    (void)user, (void)path;
    uint8_t *const rgba = malloc(4);
    if (!rgba)
        abort();
    *out = (Pack_Image){.width = 1, .height = 1, .rgba = rgba};
    memset(out->rgba, 255, 4);
    return MOTECH_OK;
}

static void image_release(void *user, Pack_Image *image)
{
    (void)user;
    free(image->rgba);
}

static void texture_fill(const char *root)
{
    texture = (typeof(texture)){.head = {3, offsetof(typeof(texture), info), offsetof(typeof(texture), frames),
                                         offsetof(typeof(texture), palettes), sizeof texture},
                                .info = {3, 1},
                                .frames = {FRAMES, 20, 24, 28, 32},
                                .palettes = {1, 12, 44}};
    for (int i = 0; i < 32; ++i)
        texture.colours[i] = (u8)i;
    for (int i = 0; i < FRAMES; ++i) {
        u8 file[256];
        char path[80];
        const u8 scan[5] = {0, (u8)(10 + i), 255, 255, 255};
        texture.texels[i][0] = (u8)(16 * (i + 1));
        Test_Text(path, sizeof path, "textures/world/%016llx_%016llx.png",
                 (unsigned long long)Texture_FrameKey(texture.info, texture.texels[i], 4),
                 (unsigned long long)Texture_PaletteKey(texture.colours, sizeof texture.colours));
        fx_write(root, "base", path, file, fx_png(file, &(FxImage){1, 1, 8, 6, 0}, nullptr, 0, scan, sizeof scan));
    }
    texture_entry = (struct CMemEntry){.resource = &texture, .references = 1};
}

/** Adds one effect of a number to the pack, after those of lower numbers. */
static void effect_add(u32 number, int record, u32 flags)
{
    const int at = pack.effects.count++;
    pack.groups.keys[at] = number;
    pack.groups.count = pack.effects.count;
    pack.effects.entries[at] = (EffectEntry){.flags = flags, .ribbonId = -1, .lightId = -1, .alphaMode = 2, .playerMask = 3,
                                             .impactRef = REF(impact), .offsetRef = REF(zero), .rotationRef = REF(zero),
                                             .scaleRef = REF(scale), .directionRef = REF(zero), .sineWaveRef = REF(zero),
                                             .physicsRef = REF(zero), .colorRef = REF(colour),
                                             .generalRef = (u32)offsetof(Records, general[record])};
}

static void pack_fill(void)
{
    static const u32 LIT_BY_LIFE = 0x1u, HELD_BY_SHOOTER = 0x8000u;
    static const s16 lives[RECORDS] = {1, 15, 30, 2};
    static const s8 fades[RECORDS] = {2, 0, 0, 2};
    pack.head[0] = 3;
    pack.head[1] = offsetof(typeof(pack), records);
    pack.head[2] = offsetof(typeof(pack), groups);
    pack.head[3] = offsetof(typeof(pack), effects);
    pack.head[4] = sizeof pack;
    for (int i = 0; i < RECORDS; ++i)
        pack.records.general[i] = (struct EffectParams){.lifeBase = lives[i], .chance = 100, .countBase = 1, .listIndex = 1,
                                                        .pad9 = {-1, fades[i]}};
    memset(pack.records.colour, 200, 6);
    /* one by one, and thirteen units */
    pack.records.scale[0] = pack.records.scale[2] = 0x3F800000u;
    pack.records.scale[4] = 0x41500000u;
    memset(pack.records.impact, 0xFF, sizeof pack.records.impact);
    effect_add(1009, RECORD_BULLET, LIT_BY_LIFE);
    effect_add(1017, RECORD_FLASH, LIT_BY_LIFE | HELD_BY_SHOOTER);
    effect_add(1017, RECORD_LONG_BULLET, LIT_BY_LIFE);
    for (u32 number = 1065; number <= 1068; ++number)
        effect_add(number, RECORD_FLASH, LIT_BY_LIFE | HELD_BY_SHOOTER);
    effect_add(1283, RECORD_IMPACT, 0);
}

static GameplayCamera view;
static SharedPlayer player;
static LevelActor arms;
static alignas(u32) char split_matrices[64 * 8];

static SlotPool *pool(void) { return &g_world.batchSlotPool; }

/** Puts a player behind one view of a match of so many players, with no effect in the world. */
static void reset(s32 players)
{
    memset(&g_world, 0, sizeof g_world);
    g_world.mode = MATCH_MODE;
    memset(pool(), 0, sizeof *pool());
    Batch_InitSlotPool(pool(), &pack);
    pool()->resource = &pack;
    static struct {
        u32 count, offset, total;
        u8 data[4];
    } textures = {1, 12, 16, {0}};
    g_world.textureDirectory = (__typeof__(g_world.textureDirectory))&textures;
    g_world.matrixPool.next = split_matrices;
    g_world.matrixPool.remaining = 8;
    g_gameSession.players->active.count = players;
    g_gameSession.players->active.head = &view;

    memset(&view, 0, sizeof view);
    for (size_t i = 0; i < 4; ++i)
        view.worldToView[i * 5] = view.viewOrient[i * 5] = view.faceScreen[i * 5] = 1.0f;
    view.position = (CVector3){100.0f, 0.0f, 0.0f};
    view.spriteFovY = 47.5f;
    view.orientation.w = 1.0f;
    view.clipBounds[0] = (CVector3){-1.0e6f, -1.0e6f, -1.0e6f};
    view.clipBounds[1] = (CVector3){1.0e6f, 1.0e6f, 1.0e6f};

    memset(&player, 0, sizeof player);
    player.view = &view;
    memset(&arms, 0, sizeof arms);
    arms.kind = 1;
    arms.flags = 0x100000;
    arms.team = -1;
    arms.behavior.animation = &player;
    for (size_t i = 0; i < 4; ++i)
        arms.transform[i * 5] = 1.0f;
}

/** Plays two ticks of the animation of the gun in the hand over one event that spawns an effect, as the game does. */
static void fire(s32 number)
{
    static struct {
        u32 head[7];
        struct {
            s32 header, count;
            CROMEventEntry events[1];
        } section;
    } clip;
    static void *resident;
    static struct Anim animation;
    static const u32 ANY_TRACK = 0x4000000u;
    clip.head[0] = 5;
    for (int i = 1; i <= 5; ++i)
        clip.head[i] = offsetof(typeof(clip), section);
    clip.head[6] = sizeof clip;
    clip.section.count = 1;
    clip.section.events[0] = (CROMEventEntry){.frame = 2, .effect = SPAWN_EVENT, .bone = -1, .local = {0.0f, 50.0f, 0.0f},
                                              .params = {number, 0}};
    resident = &clip;
    animation.resource = (struct AnimationResourceHeader *)&resident;
    /* the dispatch plays only the animation of the actor's own track, or any of an actor flagged for it */
    arms.flags = (s32)((u32)arms.flags | ANY_TRACK);
    Gobjinst_DispatchAnimationIntervalEvents((char *)&arms, &animation, 0.0f, 2.0f);
    Test_Check(pool()->lists[1].count == 0, "the event waits for its frame");
    Gobjinst_DispatchAnimationIntervalEvents((char *)&arms, &animation, 2.0f, 3.0f);
    arms.flags = (s32)((u32)arms.flags & ~ANY_TRACK);
}

static Shared_Particle *particle_of(u32 number, s32 life)
{
    for (Shared_Particle *p = pool()->lists[1].head; p != nullptr; p = p->next)
        if (p->inst.type == number && p->life == life)
            return p;
    Test_Check(false, "the event spawned the effect");
    return nullptr;
}

static R_FramePacket packet;

/** Draws one particle pass of the view and gives it, or null when it drew nothing. */
static const R_Pass *draw(ParticlePassKind kind)
{
    g_world.matrixPool.next = split_matrices;
    g_world.matrixPool.remaining = 8;
    for (Shared_Particle *p = pool()->lists[1].head; p != nullptr; p = p->next)
        p->flags = (s32)((u32)p->flags & ~0x100000u); /* a new frame builds its matrix again */
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Particle_DrawRenderListPass(pool(), &view, (ParticlePass){kind, 47.5f});
    R_FramePacketFree(&packet);
    packet = (R_FramePacket){0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count <= 1, "the frame closes");
    return packet.list.pass_count == 1 && packet.list.passes[0].mesh.batch_count != 0 ? &packet.list.passes[0] : nullptr;
}

/** The least and the most of one axis of the corners of a pass, and the alpha of its corners at each end. */
typedef struct Extent {
    float min, max, alpha_at_min, alpha_at_max;
} Extent;

static Extent extent(const R_Pass *pass, int axis)
{
    Extent e = {FLT_MAX, -FLT_MAX, 0.0f, 0.0f};
    for (size_t i = 0; i < pass->mesh.vertex_count; ++i) {
        const float at = pass->mesh.vertices[i].position[axis];
        if (at < e.min)
            e.min = at, e.alpha_at_min = pass->mesh.vertices[i].color[3];
        if (at > e.max)
            e.max = at, e.alpha_at_max = pass->mesh.vertices[i].color[3];
    }
    return e;
}

static const R_DrawState *state_of(const R_Pass *pass)
{
    return &pass->draw_states[pass->mesh.batches[0].draw_state_index];
}

/** Whether a pass is one quad whose white texel shows an alpha, of 255. */
static bool one_quad(const R_Pass *pass, R_BlendMode blend, float alpha)
{
    static const float white[4] = {1, 1, 1, 1};
    float shown[4];
    if (pass == nullptr || pass->mesh.batch_count != 1 || state_of(pass)->blend_mode != blend)
        return false;
    combiner_color(state_of(pass), white, pass->mesh.vertices[0].color, shown);
    return fabsf(shown[3] * 255.0f - alpha) < 1.5f;
}

static void check_flashes(void)
{
    static const s32 flashes[] = {1065, 1066, 1067, 1068, 1017};
    static const s32 counts[] = {1, 2, 4};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; ++c)
        for (size_t i = 0; i < sizeof flashes / sizeof flashes[0]; ++i) {
            reset(counts[c]);
            /* the game steps its particles before the hand moves, so a flash of one tick is drawn before its first step */
            Particle_UpdateSystem((EffectSystem *)pool());
            fire(flashes[i]);
            (void)particle_of((u32)flashes[i], 1);
            const R_Pass *pass = draw(PARTICLE_PASS_WEAPON);
            Test_Check(one_quad(pass, R_BLEND_ADDITIVE, 254.0f), "a flash is one opaque quad that adds its light");
            const Extent x = extent(pass, 0), y = extent(pass, 1);
            Test_Check(x.max - x.min > 1.0f && y.max - y.min > 1.0f, "the flash has a size in every view");
            const R_Pass *world = draw(PARTICLE_PASS_WORLD);
            if (flashes[i] == 1017)
                Test_Check(world != nullptr && world->mesh.batch_count == 1, "the world pass holds the minigun bullet alone");
            else
                Test_Check(world == nullptr, "a flash is not in the world pass");
            Particle_UpdateSystem((EffectSystem *)pool());
            Test_Check(draw(PARTICLE_PASS_WEAPON) == nullptr, "a flash lasts one tick");
        }
}

/** A bullet of the Mag 60 after one tick in the open, which took it some way along z. */
static Shared_Particle *bullet_after_a_tick(f32 way)
{
    reset(1);
    fire(1009);
    Shared_Particle *bullet = particle_of(1009, 15);
    bullet->prevPos = bullet->inst.pos;
    bullet->inst.pos.z += way;
    bullet->time = 1.0f;
    return bullet;
}

static void check_bullet(void)
{
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    const Shared_Particle *bullet = bullet_after_a_tick(682.0f);
    Test_Check(draw(PARTICLE_PASS_WEAPON) == nullptr, "a bullet is not in the weapon pass");
    const R_Pass *pass = draw(PARTICLE_PASS_WORLD);
    Test_Check(pass != nullptr && pass->mesh.batch_count == 1 && state_of(pass)->blend_mode == R_BLEND_ALPHA,
               "a bullet is one quad that blends");
    Extent z = extent(pass, 2);
    Test_Check(fabsf(z.max - bullet->inst.pos.z) < 0.5f && fabsf(z.max - z.min - R_SHOT_TRACER_LENGTH) < 0.5f,
               "the streak ends on the bullet and is 200 units long");
    Test_Check(z.alpha_at_min == 0.0f && z.alpha_at_max > 0.3f && z.alpha_at_max < 0.6f,
               "its head is faint and its tail is clear");
    const Extent y = extent(pass, 1);
    Test_Check(y.max - y.min > 1.0f && y.max - y.min < 2.0f * 13.0f * 0.75f, "it is thinner than the sprite of the bullet");

    bullet = bullet_after_a_tick(150.0f);
    z = extent(draw(PARTICLE_PASS_WORLD), 2);
    Test_Check(fabsf(z.min - bullet->prevPos.z) < 0.5f && fabsf(z.max - bullet->inst.pos.z) < 0.5f,
               "a short step is streaked from where it began");

    bullet = bullet_after_a_tick(10.0f);
    z = extent(draw(PARTICLE_PASS_WORLD), 2);
    Test_Check(z.max - z.min < 0.5f, "a slow particle of a bullet's effect stays a sprite");

    Test_Check(fabsf(z.max - bullet->inst.pos.z) < 0.5f, "and it stands on the particle");

    Shared_Particle *old = bullet_after_a_tick(682.0f);
    old->time = R_SHOT_TRACER_TIME;
    z = extent(draw(PARTICLE_PASS_WORLD), 2);
    Test_Check(z.max - z.min < 0.5f, "the streak is soon gone");

    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    bullet = bullet_after_a_tick(682.0f);
    z = extent(draw(PARTICLE_PASS_WORLD), 2);
    Test_Check(z.max - z.min < 0.5f && fabsf(z.max - bullet->inst.pos.z) < 0.5f, "Original lighting shows the sprite alone");
}

/** A paused match spawns no effect, and every shot after the resume has its flash and its bullet again. */
static void check_pause(void)
{
    static const s32 flashes[] = {1065, 1066, 1067, 1068, 1017};
    G_PauseStateReset();
    for (int pauses = 0; pauses < 2; ++pauses) {
        reset(1);
        G_PauseReason(MOTECH_PAUSE_MENU, true);
        fire(1065);
        fire(1009);
        Test_Check(pool()->lists[1].count == 0, "a paused match spawns nothing");
        G_PauseReason(MOTECH_PAUSE_MENU, false);
        G_PauseWorldHold(false);
        for (size_t i = 0; i < sizeof flashes / sizeof flashes[0]; ++i) {
            reset(1);
            fire(flashes[i]);
            Test_Check(one_quad(draw(PARTICLE_PASS_WEAPON), R_BLEND_ADDITIVE, 254.0f), "a gun flashes after a pause");
        }
        reset(1);
        fire(1009);
        (void)particle_of(1009, 15);
        Test_Check(draw(PARTICLE_PASS_WORLD) != nullptr, "a bullet flies after a pause");
    }
}

static void check_other_fades(void)
{
    reset(1);
    fire(1283);
    particle_of(1283, 2)->time = 1.0f;
    Test_Check(one_quad(draw(PARTICLE_PASS_WORLD), R_BLEND_ALPHA, 84.0f), "an impact spark keeps its fade");

    reset(1);
    fire(1065);
    Shared_Particle *smoke = particle_of(1065, 1);
    smoke->life = 90;
    smoke->time = 45.0f;
    Test_Check(one_quad(draw(PARTICLE_PASS_WEAPON), R_BLEND_ALPHA, 126.0f), "a sprite of 90 keeps its fade and gets no lift");
}

/** The ribbon world with one ribbon and a few free points, and the pack record of the ribbon: it lives 30 units, as its points. */
static ItemMenuRenderNode *ribbon_reset(u32 flags, void *object)
{
    static union {
        struct CROMSwoosh_t swoosh;
        DefC lives;
    } record;
    memset(&record, 0, sizeof record);
    record.lives = (DefC){.initialLifetime = 30.0f, .segmentLifetime = 30.0f};
    memset(&g_actorParticleScene, 0, sizeof g_actorParticleScene);
    for (size_t i = 0; i < 8; ++i)
        Lists_Append(&g_actorParticleScene.actorList, &g_actorParticleScene.actors[i]);
    ItemMenuRenderNode *const ribbon = &g_actorParticleScene.shapes[0];
    ribbon->node = &record;
    ribbon->object = object;
    ribbon->value = 30.0f;
    ribbon->flags = flags;
    g_actorParticleScene.lists.inactive.head = (__typeof__(g_actorParticleScene.lists.inactive.head))ribbon;
    return ribbon;
}

/** Runs the end of a tick, which no picture shows, after the particle moved along z. */
static void unseen_tick(Shared_Particle *particle, f32 way)
{
    g_lightingBufferIndex = 1 - g_lightingBufferIndex;
    particle->flags = (s32)((u32)particle->flags & ~(u32)PARTICLE_FLAG_MATRIX_BUILT);
    particle->inst.pos.z += way;
    Particle_StepAttachments((EffectSystem *)pool());
}

/** What follows a fighter or a shot is placed by the tick, so ticks that no picture shows lose none of it, and a draw adds none. */
static void check_unseen_ticks(void)
{
    enum { TICKS = 6, SHARED = 8, LINKED_EFFECT = 0x10000, CARRIED = 0x400000 };
    reset(1);
    fire(1009);
    Shared_Particle *bullet = particle_of(1009, 15);
    ItemMenuRenderNode *ribbon = ribbon_reset(2, bullet);
    bullet->activeSwooshes = 1;
    for (int tick = 0; tick < TICKS; ++tick)
        unseen_tick(bullet, 100.0f);
    Test_Check(ribbon->vertexCount == TICKS, "a trail gets one point on each tick that no picture shows");
    for (const RibbonSegment *at = ribbon->vertices; at != nullptr && at->next != nullptr; at = at->next)
        Test_Check(fabsf(at->next->position.z - at->position.z - 100.0f) < 1.0f, "each where the shot was on its tick");
    (void)draw(PARTICLE_PASS_WORLD);
    (void)draw(PARTICLE_PASS_WORLD);
    Test_Check(ribbon->vertexCount == TICKS, "and a draw adds no point");

    static EffectEntry linked;
    linked = *bullet->desc;
    linked.flags = (__typeof__(linked.flags))((u32)linked.flags | LINKED_EFFECT);
    bullet->desc = &linked;
    ribbon = ribbon_reset(SHARED, &arms);
    RibbonSegment *const point = &g_actorParticleScene.actors[0];
    Lists_Remove((struct ListLinkHeader *)&g_actorParticleScene.actorList, (ListLink *)point);
    Lists_Append(&ribbon->vertices, point);
    point->attachedEntity = bullet;
    unseen_tick(bullet, 0.0f);
    const f32 before = point->position.z;
    point->value = ribbon->value = 1.0f;
    unseen_tick(bullet, 100.0f);
    Test_Check(ribbon->vertexCount == 1 && fabsf(point->position.z - before - 100.0f) < 1.0f,
               "the point of a shared trail follows its shot on a tick that no picture shows");
    Test_Check(point->value == 30.0f && ribbon->value == 30.0f, "and it lives on as long as the shot");

    static LevelActor carrier;
    memset(&carrier, 0, sizeof carrier);
    for (size_t i = 0; i < 4; ++i)
        carrier.transform[i * 5] = 1.0f;
    reset(1);
    fire(1009);
    bullet = particle_of(1009, 15);
    bullet->flags = (s32)((u32)bullet->flags | CARRIED);
    bullet->owner = (__typeof__(bullet->owner))&carrier;
    bullet->attachmentPosition = (CVector3){1.0f, 2.0f, 3.0f};
    for (int tick = 1; tick <= TICKS; ++tick) {
        carrier.transform[12] = 50.0f * (f32)tick;
        unseen_tick(bullet, 0.0f);
        Test_Check(fabsf(bullet->inst.pos.x - carrier.transform[12] - 1.0f) < 0.01f && fabsf(bullet->inst.pos.z - 3.0f) < 0.01f,
                   "a shot that rides a fighter moves with it on every tick");
    }
}

int main(void)
{
    char root[64];
    fx_tree(root, sizeof root);
    texture_fill(root);
    pack_fill();
    MoTechVfs *vfs = fx_mount(root, nullptr);

    const R_HostSys sys = {.present = fake_present, .capture_to_memory = fake_capture, .free_capture = fake_capture_free,
                           .render_target_size = fake_size, .update_resources = fake_resources, .render = fake_render,
                           .set_render_size = fake_size_set};
    Com_RngReseed(7);
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    Test_Check(R_ModelBindImages(&(R_ModelImageSource){.load = image_load, .release = image_release, .user = nullptr}) == MOTECH_OK, "images bind");
    Test_Check(Com_ThreadsStart(&(Com_ThreadingSettings){.worker_threads = 0}), "the job pool starts");
    Geometry_ModelsBind(vfs);
    List_InitializeIntrusive(&g_resourceRecencyList, offsetof(struct CMemEntry, next), offsetof(struct CMemEntry, key));
    List_PrependIntrusive(&g_resourceRecencyList, &texture_entry);
    float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Test_Check(R_ViewSet(0, identity, identity) == MOTECH_OK, "a view is set");

    check_flashes();
    check_bullet();
    check_other_fades();
    check_pause();
    check_unseen_ticks();

    R_FramePacketFree(&packet);
    Geometry_ModelsRelease();
    R_ModelShutdown();
    R_PluginShutdown();
    Com_ThreadsShutdown();
    motech_vfs_destroy(vfs);
    fx_drop(root);
    return 0;
}
