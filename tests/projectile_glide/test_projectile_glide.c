/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Projectiles follow the frame step and glide between two built frames. A rocket, a homing shot and a gravity arc flown for
 * one second end at the same place at shorter steps. The game's own particle pass draws a rocket for the pictures of fast
 * displays at several rates of built frames, and each picture moves it by an even step. A slot taken again does not glide from the shot before it, and a
 * muzzle flash stays on the weapon. */
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MANAGER.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/PARTICLE_PASS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SYSTEM/LIST.H"
#include "TEXTURE/TEXTURE_KEY.H"
#include "assets/tests/pack_fixture.h"
#include "qcommon/com_rng.h"
#include "qcommon/com_threads.h"
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "test_check.h"
#include "test_text.h"

#include <math.h>

extern void Batch_InitSlotPool(SlotPool *pool, void *resource);
extern void Particle_DrawRenderListPass(EffectSystem *system, GameplayCamera *view, ParticlePass pass);
extern void Particle_Release(EffectSystem *system, Shared_Particle *particle);
extern void Particle_UpdateForcesAndMotion(Shared_Particle *particle, f32 frameStep);
extern void Particle_UpdateTargetedAcceleration(Shared_Particle *particle, f32 frameStep);
extern void CCollision_IntegrateGravityAndDrag(ActorMotion *motion, f32 frameStep);
extern void Gobjinst_DispatchAnimationIntervalEvents(char *object, void *animation, f32 from, f32 to);

enum { TARGET = 64, FRAMES = 3, SPAWN_EVENT = 1, MATCH_MODE = 4 };
enum { ROCKET = 1009, FLASH = 1065 };
enum { RECORD_ROCKET, RECORD_FLASH, RECORDS };
enum { ENTRIES = 2, SETTLE = 2 };

/** What the rocket flies in one second, and between two frames where a test counts frames, in world units. */
static constexpr f32 SPEED = 450.0f, FLIGHT = 15.0f;

/* ---- Flight at several frame steps ---- */

/** An effect pack of one section: the records the flying particles refer to. */
static struct {
    u32 sections, offset, end;
    u32 unused;
    struct EffectMotion still, powered;
    struct Shared_ParticleSineWave wave;
} flight;

static EffectEntry still_effect, powered_effect;

typedef enum Shot { SHOT_ROCKET, SHOT_HOMING, SHOT_ARC } Shot;

typedef struct Flown {
    CVector3 end;
    f32 path, top;
} Flown;

static f32 length_of(CVector3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }

static void flight_fill(void)
{
    const u32 base = offsetof(__typeof__(flight), unused);
    flight.sections = 1;
    flight.offset = base;
    flight.end = sizeof flight;
    flight.powered.acceleration = 0x3F80; /* 1.0 */
    flight.powered.speedLimit = 0x4100;   /* 8.0 */
    still_effect.physicsRef = offsetof(__typeof__(flight), still) - base;
    still_effect.sineWaveRef = offsetof(__typeof__(flight), wave) - base;
    powered_effect = still_effect;
    powered_effect.physicsRef = offsetof(__typeof__(flight), powered) - base;
    g_world.batchSlotPool.resource = &flight;
}

/** The course of a homing shot: the way it heads first and the place it homes on. */
typedef struct Course {
    CVector3 heading, goal;
} Course;

static const Course SIDE = {{1.0f, 0.0f, 0.0f}, {6000.0f, 0.0f, 6000.0f}};

/** Flies one shot for one second of play in steps of one length. Only a homing shot has a course. */
static Flown fly(Shot shot, Course course, f32 step)
{
    static LevelActor target;
    static Shared_Particle particle;
    const int steps = (int)lroundf((f32)GAME_TIME_UNITS_PER_SECOND / step);
    Flown flown = {0};

    if (shot == SHOT_ARC) {
        CCollisionInfo2_t surface = {0};
        ActorMotion motion = {0};
        surface.GravityAcceleration = -30.0f;
        motion.motionSettings = &surface;
        motion.orientationActive = 1;
        motion.candidateIndex = 1;
        motion.orientation = (CVector3){12.0f, 25.0f, -7.0f};
        /* The launch is the fastest of this arc. */
        flown.top = length_of(motion.orientation);
        for (int i = 0; i < steps; ++i) {
            const CVector3 from = motion.end;
            CCollision_IntegrateGravityAndDrag(&motion, step);
            flown.path += length_of((CVector3){motion.end.x - from.x, motion.end.y - from.y, motion.end.z - from.z});
            flown.top = fmaxf(flown.top, length_of(motion.orientation));
        }
        flown.end = motion.end;
        return flown;
    }

    flight_fill();
    particle = (Shared_Particle){0};
    particle.direction = (CVector3){0.0f, 0.0f, 1.0f};
    if (shot == SHOT_ROCKET) {
        particle.desc = &powered_effect;
    } else {
        /* A homing shot that already flies, after a far target. */
        const f32 pace = 120.0f / length_of(course.heading);
        particle.desc = &still_effect;
        particle.direction = course.heading;
        particle.inst.velocity =
            (CVector3){course.heading.x * pace, course.heading.y * pace, course.heading.z * pace};
        target.position0 = course.goal;
        particle.target = &target;
        particle.time = 2.0f;
    }
    for (int i = 0; i < steps; ++i) {
        if (shot == SHOT_ROCKET)
            Particle_UpdateForcesAndMotion(&particle, step);
        else
            Particle_UpdateTargetedAcceleration(&particle, step);
        const CVector3 v = particle.inst.velocity;
        particle.inst.pos.x += v.x * step;
        particle.inst.pos.y += v.y * step;
        particle.inst.pos.z += v.z * step;
        particle.time += step;
        flown.path += length_of(v) * step;
        flown.top = fmaxf(flown.top, length_of(v));
    }
    flown.end = particle.inst.pos;
    return flown;
}

static void check_flight(void)
{
    static const Shot shots[] = {SHOT_ROCKET, SHOT_HOMING, SHOT_ARC};
    for (size_t i = 0; i < sizeof shots / sizeof *shots; ++i) {
        const Flown whole = fly(shots[i], SIDE, GAME_AUTHORED_STEP);
        for (int part = 2; part <= 4; part *= 2) {
            const Flown fine = fly(shots[i], SIDE, GAME_AUTHORED_STEP / (f32)part);
            const f32 apart = length_of(
                (CVector3){whole.end.x - fine.end.x, whole.end.y - fine.end.y, whole.end.z - fine.end.z});
            (void)printf("shot %zu at a step of 1/%d: ends %g apart over a path of %g, top speeds %g and %g\n", i, part,
                         apart, whole.path, whole.top, fine.top);
            Test_Check(whole.path > 1.0f && apart <= 0.02f * whole.path, "a shorter step ends a flight within 2 percent");
            Test_Check(fabsf(whole.top - fine.top) <= 0.001f * whole.top, "a shorter step keeps the top speed");
        }
    }
}

/** Homes on and close to the world's z axis, both ways, at 30, 60, 120 and 240 steps a second. */
static void check_homing_near_z(void)
{
    static const Course courses[] = {
        {{0.0f, 0.0f, 1.0f}, {6000.0f, 0.0f, 6000.0f}}, {{0.0f, 0.0f, 1.0f}, {2000.0f, 0.0f, 6000.0f}},
        {{0.0f, 0.0f, 1.0f}, {300.0f, 200.0f, 6000.0f}}, {{0.0f, 0.0f, 1.0f}, {100.0f, 0.0f, 6000.0f}},
        {{0.02f, 0.01f, 1.0f}, {1500.0f, -800.0f, 6000.0f}}, {{1.0f, 0.0f, 0.0f}, {300.0f, 0.0f, 6000.0f}},
    };
    static const int rates[] = {60, 120, 240};
    for (size_t i = 0; i < 2 * sizeof courses / sizeof *courses; ++i) {
        Course course = courses[i / 2];
        if (i % 2 == 1) {
            course.heading.z = -course.heading.z;
            course.goal.z = -course.goal.z;
        }
        const Flown whole = fly(SHOT_HOMING, course, GAME_AUTHORED_STEP);
        const CVector3 to_goal = {course.goal.x - whole.end.x, course.goal.y - whole.end.y, course.goal.z - whole.end.z};
        Test_Check(length_of(to_goal) < length_of(course.goal) - 0.5f * whole.path, "a homing shot closes on its target");
        for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
            const Flown fine = fly(SHOT_HOMING, course, (f32)GAME_TIME_UNITS_PER_SECOND / (f32)rates[r]);
            const f32 apart = length_of(
                (CVector3){whole.end.x - fine.end.x, whole.end.y - fine.end.y, whole.end.z - fine.end.z});
            (void)printf("homing course %zu at %d a second: ends %g apart over a path of %g\n", i, rates[r], apart,
                         whole.path);
            Test_Check(apart <= 0.02f * whole.path, "homing near the z axis ends within 2 percent at every rate");
        }
    }
}

/* ---- Pictures between built frames ---- */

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

static float shown_at[3]; /* where the last picture showed the one quad it had */
static bool shown_held;
static size_t shown_passes;

static bool platform_present(void) { return true; }
static bool platform_size(uint32_t *w, uint32_t *h) { *w = TARGET, *h = TARGET; return true; }
static bool platform_set_size(uint32_t w, uint32_t h) { return w == TARGET && h == TARGET; }
static bool platform_update(const R_Mesh *resources, size_t keep) { (void)resources, (void)keep; return true; }
static bool platform_capture(unsigned char **rgb, uint32_t *w, uint32_t *h) { (void)rgb, (void)w, (void)h; return false; }
static void platform_capture_done(unsigned char *rgb) { (void)rgb; }

/* The view and the lens are the identity, so the shift of a pass's camera is how far the picture moves its quad. */
static bool platform_render(const R_CommandList *commands)
{
    shown_passes = 0;
    for (size_t i = 0; i < commands->pass_count; ++i) {
        const R_Pass *pass = &commands->passes[i];
        if (!pass->has_mesh || pass->mesh.vertex_count == 0)
            continue;
        ++shown_passes;
        shown_held = pass->held;
        for (int axis = 0; axis < 3; ++axis) {
            float sum = 0.0f;
            for (size_t v = 0; v < pass->mesh.vertex_count; ++v)
                sum += pass->mesh.vertices[v].position[axis];
            shown_at[axis] = sum / (float)pass->mesh.vertex_count + pass->projection.matrix[12 + axis];
        }
    }
    return R_Validate(commands);
}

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
    pack.head[0] = 3;
    pack.head[1] = offsetof(typeof(pack), records);
    pack.head[2] = offsetof(typeof(pack), groups);
    pack.head[3] = offsetof(typeof(pack), effects);
    pack.head[4] = sizeof pack;
    for (int i = 0; i < RECORDS; ++i)
        pack.records.general[i] = (struct EffectParams){.lifeBase = 30, .chance = 100, .countBase = 1, .listIndex = 1,
                                                        .pad9 = {-1, 0}};
    memset(pack.records.colour, 200, 6);
    /* one by one, and thirteen units */
    pack.records.scale[0] = pack.records.scale[2] = 0x3F800000u;
    pack.records.scale[4] = 0x41500000u;
    memset(pack.records.impact, 0xFF, sizeof pack.records.impact);
    effect_add(ROCKET, RECORD_ROCKET, LIT_BY_LIFE);
    effect_add(FLASH, RECORD_FLASH, LIT_BY_LIFE | HELD_BY_SHOOTER);
}

static GameplayCamera view;
static SharedPlayer player;
static LevelActor arms;
static alignas(u32) char split_matrices[64 * 8];

static SlotPool *pool(void) { return &g_world.batchSlotPool; }

/** Puts one player behind one view, with no effect in the world and nothing to glide from. */
static void reset(void)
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
    g_gameSession.players->active.count = 1;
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
    R_InterpGlobalReset();
}

/** Spawns an effect through an animation event of the gun in the hand, as the game does, and gives its particle. */
static Shared_Particle *fire(s32 number)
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
    arms.flags = (s32)((u32)arms.flags | ANY_TRACK);
    Gobjinst_DispatchAnimationIntervalEvents((char *)&arms, &animation, 2.0f, 3.0f);
    arms.flags = (s32)((u32)arms.flags & ~ANY_TRACK);
    for (Shared_Particle *p = pool()->lists[1].head; p != nullptr; p = p->next)
        if (p->inst.type == number)
            return p;
    Test_Check(false, "the event spawned the effect");
    return nullptr;
}

/** Builds one frame with a particle at a place across the view. The picture is still to be ended. */
static void build(Shared_Particle *particle, f32 x, ParticlePassKind kind)
{
    particle->inst.pos = particle->prevPos = (CVector3){x, 50.0f, 100.0f};
    particle->time = 1.0f;
    particle->flags = (s32)((u32)particle->flags & ~0x100000u); /* a new frame builds its matrix again */
    g_world.matrixPool.next = split_matrices;
    g_world.matrixPool.remaining = 8;
    R_InterpGlobalBeginTick();
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Particle_DrawRenderListPass(pool(), &view, (ParticlePass){kind, 47.5f});
}

/** Ends a picture of the frame that stands so far through it. */
static void picture(double phase)
{
    Test_Check(R_FramePhaseSet(phase) == MOTECH_OK, "a picture takes its phase");
    Test_Check(R_RendererApi()->end_frame(nullptr) == MOTECH_OK && shown_passes == 1, "a picture shows the one quad");
}

/** Draws a rocket for one second at one rate of built frames and one rate of pictures. */
static void glide_rocket(int built_hz, int hz)
{
    reset();
    Shared_Particle *rocket = fire(ROCKET);
    int built = -1, steps = 0;
    float last = 0.0f, most = 0.0f, sum = 0.0f;
    for (int shown = 0; shown <= hz; ++shown) {
        const int frame = shown * built_hz / hz;
        if (frame != built) {
            built = frame;
            build(rocket, (f32)frame * SPEED / (f32)built_hz, PARTICLE_PASS_WORLD);
        } else {
            Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK, "a frame is shown again");
        }
        picture((double)(shown * built_hz % hz) / hz);
        if (frame >= SETTLE) {
            if (steps > 0) {
                most = fmaxf(most, fabsf(shown_at[0] - last));
                sum += fabsf(shown_at[0] - last);
            }
            ++steps;
            last = shown_at[0];
        }
    }
    const float mean = sum / (float)(steps - 1);
    (void)printf("rocket at %d frames and %d pictures a second: mean step %g, largest %g\n", built_hz, hz, mean, most);
    Test_Check(fabsf(mean - SPEED / (float)hz) < 0.1f * mean, "the rocket keeps its speed");
    Test_Check(most <= 1.1f * mean, "no step of the rocket is larger than 1.1 times the mean");
}

static void check_rocket(void)
{
    static const int frames[] = {30, 60, 120}, rates[] = {60, 120, 144, 240};
    for (size_t f = 0; f < sizeof frames / sizeof *frames; ++f)
        for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r)
            /* A picture shows at most one new frame. */
            if (rates[r] >= frames[f])
                glide_rocket(frames[f], rates[r]);
}

/** Gives how far the pictures of the frame just built move the quad from its start to its end. */
static float glide_of_frame(void)
{
    picture(0.0);
    const float start = shown_at[0];
    Test_Check(R_FrameReplay(TARGET, TARGET) == MOTECH_OK, "a frame is shown again");
    picture(1.0);
    return shown_at[0] - start;
}

static void check_reused_slot(void)
{
    reset();
    Shared_Particle *old = fire(ROCKET);
    float glide = 0.0f;
    for (int frame = 0; frame < 3; ++frame) {
        build(old, (f32)frame * FLIGHT, PARTICLE_PASS_WORLD);
        glide = glide_of_frame();
    }
    Test_Check(fabsf(glide - FLIGHT) < 0.1f, "a rocket in flight glides the way it flew");
    Particle_Release((EffectSystem *)pool(), old);
    Shared_Particle *next = fire(ROCKET);
    Test_Check(next == old, "the next shot takes the slot of the last");
    build(next, 10.0f * FLIGHT, PARTICLE_PASS_WORLD);
    Test_Check(fabsf(glide_of_frame()) < 0.1f, "a slot taken again starts with a zero step");
}

static void check_flash(void)
{
    reset();
    Shared_Particle *flash = fire(FLASH);
    for (int frame = 0; frame < 3; ++frame) {
        build(flash, (f32)frame * FLIGHT, PARTICLE_PASS_WEAPON);
        Test_Check(fabsf(glide_of_frame()) < 0.1f && shown_held, "a muzzle flash stays on the weapon");
    }
}

int main(void)
{
    check_flight();
    check_homing_near_z();

    char root[64];
    fx_tree(root, sizeof root);
    texture_fill(root);
    pack_fill();
    MoTechVfs *vfs = fx_mount(root, nullptr);

    const R_HostSys sys = {.present = platform_present, .capture_to_memory = platform_capture,
                           .free_capture = platform_capture_done, .render_target_size = platform_size,
                           .update_resources = platform_update, .render = platform_render,
                           .set_render_size = platform_set_size};
    Com_RngReseed(7);
    Test_Check(R_PluginBind(&sys, false) == MOTECH_OK, "the fake platform binds");
    Test_Check(R_ModelBindImages(&(R_ModelImageSource){.load = image_load, .release = image_release, .user = nullptr}) ==
                   MOTECH_OK, "images bind");
    Test_Check(Com_ThreadsStart(&(Com_ThreadingSettings){.worker_threads = 0}), "the job pool starts");
    Geometry_ModelsBind(vfs);
    List_InitializeIntrusive(&g_resourceRecencyList, offsetof(struct CMemEntry, next), offsetof(struct CMemEntry, key));
    List_PrependIntrusive(&g_resourceRecencyList, &texture_entry);
    float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Test_Check(R_ViewSet(0, identity, identity) == MOTECH_OK, "a view is set");
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);

    check_rocket();
    check_reused_slot();
    check_flash();

    Geometry_ModelsRelease();
    R_ModelShutdown();
    R_PluginShutdown();
    Com_ThreadsShutdown();
    motech_vfs_destroy(vfs);
    fx_drop(root);
    (void)puts("projectile_glide: ok");
    return 0;
}
