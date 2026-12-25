/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module One whole scene, drawn twice on poisoned memory across odd target sizes and tick rates:
 * the two runs match bit for bit and two different inputs never do.
 */
#include "harness.h"

#include <math.h>
#include <string.h>

enum { BONES = 4, OWNER = 31, PICTURES = 3 };

/* The moment the first picture shows, in seconds, between two ticks at every rate here. */
static const double FIRST_PICTURE = 0.2371;

typedef struct Input {
    uint32_t width, height, hz;
} Input;

/* The local transform of a bone at a time. The motion is curved, so each tick rate interpolates it
 * differently. */
static void bone_local(float m[16], uint32_t bone, double time) {
    const float angle = (float)(time * time) * 3.0f + (float)bone * 0.4f;
    translation(m, bone ? 1.5f : (float)(time * time) * 10.0f, (float)bone * 0.125f, 0.0f);
    m[0] = m[5] = cosf(angle);
    m[1] = sinf(angle);
    m[4] = -m[1];
}

static void publish(uint64_t tick, uint32_t hz) {
    R_InterpGlobalBeginTick();
    float world[BONES][16];
    for (uint32_t bone = 0; bone < BONES; ++bone) {
        float local[16];
        bone_local(local, bone, (double)tick / hz);
        if (bone)
            R_MatrixMultiply(world[bone], world[bone - 1], local);
        else
            memcpy(world[bone], local, sizeof local);
        R_InterpGlobalRecord(OWNER, R_INTERP_ACTOR_BONE, bone, 1, 0, world[bone],
                             R_INTERP_FLAG_NONE);
    }
}

typedef struct Scene {
    R_ModelHandle chain, skin, animated;
    R_TextureHandle sky;
    R_MaterialHandle ribbon;
} Scene;

static Scene scene_load(void) {
    Rig rig;
    rig_init(&rig, BONES);
    rig_images(&rig, 1, (const char *const[]){"arm"}, 1, 0);
    rig.parts[2].flags = PACK_PART_CPU_LIT;
    float authored[RIG_VERTICES][3] = {{0}};
    for (int i = 0; i < BONES * 3; ++i)
        authored[i][i / 3 == 3 ? 0 : 2] = 1.0f;
    rig.model.normals = authored;
    Scene scene = {.chain = R_ModelRegister(&rig.model)};

    rig_init(&rig, 2);
    uint16_t vbones[6] = {0, 1, 2, 3, 2, 1};
    rig.model.vertex_bones = vbones;
    rig.model.bone_count = BONES;
    scene.skin = R_ModelRegister(&rig.model);

    rig_init(&rig, 1);
    rig_images(&rig, 0, (const char *const[]){"fire0", "fire1", "fire2", "arm"}, 4, 3);
    scene.animated = R_ModelRegister(&rig.model);

    const uint8_t texels[16] = {9, 8, 7, 255, 6, 5, 4, 255, 3, 2, 1, 255, 0, 1, 2, 255};
    scene.sky = R_RegisterTexture(2, 2, texels);
    R_MaterialSpec spec = R_MaterialDefault(scene.sky);
    spec.state.blend_mode = R_BLEND_ALPHA;
    scene.ribbon = R_RegisterMaterial(&spec);
    Test_Check(scene.chain && scene.skin && scene.animated && scene.sky != R_TEXTURE_NONE &&
                   scene.ribbon != R_MATERIAL_NONE,
               "the scene loads");
    return scene;
}

static void perspective_view(int player, const Input *in) {
    float projection[16], modelview[16];
    R_MatrixIdentity(projection);
    projection[0] = (float)in->height / (float)in->width;
    projection[11] = -1.0f;
    projection[15] = 0.0f;
    translation(modelview, (float)player * 0.5f, -1.0f, -20.0f);
    Test_Check(R_ViewSet(player, projection, modelview) == MOTECH_OK, "a player view is set");
}

static void picture_draw(const Scene *scene, const Input *in, uint32_t tick) {
    float given[BONES][16];
    for (int i = 0; i < BONES; ++i)
        translation(given[i], (float)i, 0.0f, 0.0f);
    R_ModelState s = state_of(in->width, in->height);
    s.lights = (R_LightState){.enabled = true,
                              .ambient = {0.2f, 0.3f, 0.4f},
                              .diffuse_color = {0.7f, 0.6f, 0.5f},
                              .diffuse_direction = {0.0f, 0.6f, 0.8f}};
    s.clock = tick;
    s.variation = R_VARIATION_CYCLE;
    R_Vertex strip[5];
    memset(strip, 0, sizeof strip);
    for (int i = 0; i < 5; ++i) {
        strip[i].position[0] = (float)i;
        strip[i].position[1] = (float)(i % 2);
        for (int c = 0; c < 4; ++c)
            strip[i].color[c] = 1.0f;
    }
    perspective_view(0, in);
    Test_Check(R_SkyDraw(strip, 5, scene->sky, &s) == MOTECH_OK, "the sky draws");
    for (int player = 0; player < 2; ++player) {
        perspective_view(player, in);
        s.owner = OWNER;
        for (uint32_t part = 0; part < BONES; ++part)
            Test_Check(R_ModelDraw(scene->chain, part, given, BONES, &s) == MOTECH_OK,
                       "a chain part draws");
        for (uint32_t part = 0; part < 2; ++part)
            Test_Check(R_ModelDraw(scene->skin, part, given, BONES, &s) == MOTECH_OK,
                       "a skinned part draws");
        s.owner = 0;
        for (int i = 0; i < 4; ++i) {
            float world[16];
            translation(world, (float)i * 2.0f, 3.0f, 0.0f);
            world[0] = i % 2 ? -1.0f : 1.0f;
            Test_Check(R_ModelDrawStatic(scene->animated, world, &s) == MOTECH_OK,
                       "an animated model draws");
        }
        Test_Check(R_RibbonDraw(strip, 5, scene->ribbon, &s) == MOTECH_OK, "the ribbon draws");
        R_ModelWeaponSet(true);
        Test_Check(R_ModelDraw(scene->chain, 0, given, BONES, &s) == MOTECH_OK, "the weapon draws");
        R_ModelWeaponSet(false);
    }
}

/* Runs the scene from nothing with every new heap byte and the stack below holding the poison. */
static uint64_t run_scene(const Input *in, uint8_t poison) {
    heap_fill(poison);
    stack_fill(poison);
    stage_open(false);
    const Scene scene = scene_load();
    uint64_t digest = 0;
    for (int picture = 0; picture < PICTURES; ++picture) {
        const double moment = FIRST_PICTURE + picture * 0.05;
        const double ticks = moment * in->hz;
        const uint32_t tick = (uint32_t)ticks;
        R_InterpGlobalReset();
        publish(tick, in->hz);
        publish((uint64_t)tick + 1u, in->hz);
        Test_Check(R_ModelAlphaSet((float)(ticks - tick)) == MOTECH_OK, "alpha is set");
        R_LightsBeginFrame();
        R_LightsSetCamera((const float[3]){0, 1, 20}, (const float[3]){0, 0, -1});
        R_LightsAdd((float)moment * 20.0f, 1.0f, 2.0f, 200.0f, 1.0f, 0.5f, 0.2f, 1.0f,
                    R_LIGHT_ROCKET | R_LIGHT_SHADOW);
        if (picture == 0)
            R_LightsAdd(0.0f, 0.0f, 3.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                        R_LIGHT_VIEWMODEL | R_LIGHT_MUZZLE);
        R_LightsAddCaster(0.5f, 0.5f, 0.0f, 32.0f);
        R_LightsCommitFrame();
        stack_fill(poison);
        frame_open(in->width, in->height);
        picture_draw(&scene, in, tick);
        R_FramePacket packet = frame_close();
        Test_Check(packet.list.pass_count > 4, "the picture holds its passes");
        digest = digest * 1099511628211ull ^ packet_digest(&packet);
        R_FramePacketFree(&packet);
    }
    stage_close();
    return digest;
}

/* The fill rides on the wrapped malloc, so a fault that reaches a plain malloc proves the wrap. */
static void test_poison_takes(void) {
    void *(*volatile allocate)(size_t) = malloc; /* or the optimizer drops the unused allocation */
    fault_arm(0);
    void *probe = allocate(64);
    Test_Check(fault_fired() && !probe, "the heap wrapper takes the place of malloc");
    free(probe);
}

void test_determinism(void) {
    static const uint32_t sizes[4][2] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};
    static const uint32_t rates[4] = {37, 60, 144, 984};
    test_poison_takes();
    uint64_t seen[16] = {0};
    for (size_t i = 0; i < 16; ++i) {
        const Input in = {sizes[i / 4][0], sizes[i / 4][1], rates[i % 4]};
        seen[i] = run_scene(&in, 0xA5);
        Test_Check(run_scene(&in, 0x5A) == seen[i], "poisoned fresh runs draw the same bits");
        for (size_t j = 0; j < i; ++j)
            Test_Check(seen[j] != seen[i], "distinct inputs draw distinct pictures");
    }
}
